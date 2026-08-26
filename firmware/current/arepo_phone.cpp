#include "arepo_phone.h"

#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLESecurity.h>
#include <sys/time.h>
#include <time.h>

#include "arepo_wifi.h"
#include "arepo_files.h"
#include "arepo_storage.h"

namespace
{

constexpr const char* PHONE_SERVICE_UUID =
    "6E400001-B5A3-F393-E0A9-E50E24DCCA9E";

constexpr const char* PHONE_RX_UUID =
    "6E400002-B5A3-F393-E0A9-E50E24DCCA9E";

constexpr const char* PHONE_TX_UUID =
    "6E400003-B5A3-F393-E0A9-E50E24DCCA9E";

arepo::phone::State g_state;
arepo::phone::Notification notifications[
    arepo::phone::MAX_NOTIFICATIONS
];

BLEServer* server = nullptr;
BLEService* service = nullptr;
BLECharacteristic* rx_characteristic = nullptr;
BLECharacteristic* tx_characteristic = nullptr;
BLESecurity* ble_security = nullptr;

volatile bool connect_event = false;
volatile bool disconnect_event = false;

// Fixed callback->loop packet queue.
// BLE callback never parses protocol and never touches TFT.
constexpr int RX_QUEUE_CAPACITY = 8;
constexpr int RX_PACKET_MAX = 384;

char rx_queue[RX_QUEUE_CAPACITY][RX_PACKET_MAX];
volatile uint8_t rx_head = 0;
volatile uint8_t rx_tail = 0;

portMUX_TYPE rx_mux =
    portMUX_INITIALIZER_UNLOCKED;

bool wifi_scan_requested_by_phone = false;
uint32_t last_wifi_scan_generation_seen = 0;

String protocol_field(
    const String& packet,
    int field_index
)
{
    int start = 0;
    int current = 0;

    for (
        int i = 0;
        i <= packet.length();
        ++i
    )
    {
        if (
            i == packet.length() ||
            packet[i] == '|'
        )
        {
            if (current == field_index)
                return packet.substring(start, i);

            ++current;
            start = i + 1;
        }
    }

    return "";
}

String protocol_rest(
    const String& packet,
    int field_index
)
{
    int start = 0;
    int current = 0;

    for (
        int i = 0;
        i < packet.length();
        ++i
    )
    {
        if (current == field_index)
            return packet.substring(start);

        if (packet[i] == '|')
        {
            ++current;
            start = i + 1;
        }
    }

    if (current == field_index)
        return packet.substring(start);

    return "";
}

void enqueue_rx(
    const String& value
)
{
    portENTER_CRITICAL(&rx_mux);

    const uint8_t next =
        static_cast<uint8_t>(
            (rx_head + 1) %
            RX_QUEUE_CAPACITY
        );

    if (next != rx_tail)
    {
        if (value.length() >= RX_PACKET_MAX)
            ++g_state.rx_truncated;

        const size_t n =
            min(
                static_cast<size_t>(
                    value.length()
                ),
                static_cast<size_t>(
                    RX_PACKET_MAX - 1
                )
            );

        memcpy(
            rx_queue[rx_head],
            value.c_str(),
            n
        );

        rx_queue[rx_head][n] = '\0';

        rx_head = next;
    }
    else
    {
        ++g_state.rx_dropped;
    }

    portEXIT_CRITICAL(&rx_mux);
}

bool dequeue_rx(
    String& out
)
{
    char local[RX_PACKET_MAX];

    bool have = false;

    portENTER_CRITICAL(&rx_mux);

    if (rx_tail != rx_head)
    {
        strncpy(
            local,
            rx_queue[rx_tail],
            sizeof(local) - 1
        );

        local[sizeof(local) - 1] =
            '\0';

        rx_tail =
            static_cast<uint8_t>(
                (rx_tail + 1) %
                RX_QUEUE_CAPACITY
            );

        have = true;
    }

    portEXIT_CRITICAL(&rx_mux);

    if (have)
        out = String(local);

    return have;
}

class ServerCallbacks :
    public BLEServerCallbacks
{
    void onConnect(BLEServer*) override
    {
        connect_event = true;
    }

    void onDisconnect(BLEServer*) override
    {
        disconnect_event = true;
    }
};

class RxCallbacks :
    public BLECharacteristicCallbacks
{
    void onWrite(
        BLECharacteristic* characteristic
    ) override
    {
        const String value =
            characteristic->getValue();

        if (value.length() == 0)
            return;

        enqueue_rx(value);
    }
};

void start_advertising()
{
    if (!server)
        return;

    BLEAdvertising* advertising =
        server->getAdvertising();

    static bool configured = false;

    if (!configured)
    {
        // Golden R5.1 advertising profile.
        advertising->addServiceUUID(
            BLEUUID(
                static_cast<uint16_t>(
                    0x1812
                )
            )
        );

        advertising->setAppearance(
            0x03C0
        );

        advertising->setScanResponse(
            true
        );

        advertising->setMinPreferred(
            0x06
        );

        advertising->setMinPreferred(
            0x12
        );

        configured = true;
    }

    // Important: this is intentionally legal even while a HID client
    // is already connected. The golden R5.1 did the same when entering
    // Phone Link, allowing the Android app to establish its GATT path.
    advertising->start();

    g_state.advertising = true;

    Serial.println(
        "[PHONE] Advertising open for Phone Link / HID"
    );
}

void add_notification(
    const String& app,
    const String& sender,
    const String& message
)
{
    if (
        g_state.notification_count >=
        arepo::phone::MAX_NOTIFICATIONS
    )
    {
        for (
            int i = 1;
            i < arepo::phone::MAX_NOTIFICATIONS;
            ++i
        )
        {
            notifications[i - 1] =
                notifications[i];
        }

        g_state.notification_count =
            arepo::phone::MAX_NOTIFICATIONS - 1;
    }

    auto& n =
        notifications[
            g_state.notification_count
        ];

    n.app = app;
    n.sender = sender;
    n.message = message;
    n.received_time = g_state.time;
    n.unread = true;

    ++g_state.notification_count;
    ++g_state.notification_generation;
}

bool set_system_time_from_phone(
    const String& hhmm,
    const String& date
)
{
    // Golden protocol date example: 2026-08-10
    if (
        hhmm.length() < 5 ||
        date.length() < 10
    )
    {
        return false;
    }

    struct tm info = {};

    info.tm_hour =
        hhmm.substring(0, 2).toInt();

    info.tm_min =
        hhmm.substring(3, 5).toInt();

    info.tm_sec =
        hhmm.length() >= 8
        ? hhmm.substring(6, 8).toInt()
        : 0;

    info.tm_year =
        date.substring(0, 4).toInt() -
        1900;

    info.tm_mon =
        date.substring(5, 7).toInt() -
        1;

    info.tm_mday =
        date.substring(8, 10).toInt();

    if (
        info.tm_hour < 0 ||
        info.tm_hour > 23 ||
        info.tm_min < 0 ||
        info.tm_min > 59 ||
        info.tm_year + 1900 < 2024 ||
        info.tm_mon < 0 ||
        info.tm_mon > 11 ||
        info.tm_mday < 1 ||
        info.tm_mday > 31
    )
    {
        return false;
    }

    // mktime interprets using the TZ configured by NTP if available.
    // Set Brasilia TZ explicitly for the Phone Link fallback too.
    setenv("TZ", "BRT3", 1);
    tzset();

    const time_t epoch =
        mktime(&info);

    if (epoch <= 0)
        return false;

    timeval tv = {};
    tv.tv_sec = epoch;

    settimeofday(&tv, nullptr);

    return true;
}

void send_wifi_scan_results()
{
    const auto& wifi =
        arepo::wifi_service::state();

    arepo::phone::send_response(
        "WIFISCAN_BEGIN|" +
        String(wifi.scan_count)
    );

    for (
        int i = 0;
        i < wifi.scan_count;
        ++i
    )
    {
        const auto& ap =
            arepo::wifi_service::scan_result(i);

        String ssid =
            ap.ssid;

        ssid.replace("|", "/");

        arepo::phone::send_response(
            "WIFIAP|" +
            ssid +
            "|" +
            String(ap.rssi) +
            "|" +
            String(ap.channel) +
            "|" +
            arepo::wifi_service::auth_short_name(
                ap.auth
            )
        );
    }

    arepo::phone::send_response(
        "WIFISCAN_END"
    );
}

void process_packet(
    String packet
)
{
    packet.trim();

    if (packet.length() == 0)
        return;

    g_state.last_message = packet;
    ++g_state.rx_count;
    g_state.last_rx_ms = millis();

    g_state.app_active = true;

    String type =
        protocol_field(packet, 0);

    type.toUpperCase();

    g_state.last_packet_type = type;

    if (type == "PING")
    {
        arepo::phone::send_response("PONG");
        return;
    }

    if (type == "HELLO")
    {
        arepo::phone::send_response(
            "HELLO PHONE"
        );
        return;
    }

    if (type == "INFO")
    {
        arepo::phone::send_response(
            "ESP32-S3|MINIOS|11D3"
        );
        return;
    }

    if (type == "PHOTORECEIVE")
    {
        const auto& wifi =
            arepo::wifi_service::state();

        if (!wifi.connected)
        {
            arepo::phone::send_response(
                "PHOTO SHARE|ERROR|NO WIFI"
            );
            return;
        }

        if (!arepo::storage::ready())
        {
            arepo::phone::send_response(
                "PHOTO SHARE|ERROR|NO SD"
            );
            return;
        }

        arepo::files::start_share();

        arepo::phone::send_response(
            "PHOTO SHARE|READY|" +
            wifi.ip +
            "|" +
            arepo::files::state().share_pin
        );
        return;
    }

    if (type == "WIFISCAN")
    {
        wifi_scan_requested_by_phone = true;

        last_wifi_scan_generation_seen =
            arepo::wifi_service::state()
                .scan_generation;

        if (
            !arepo::wifi_service::request_scan()
        )
        {
            // If a scan was already running, wait for its generation change.
        }

        // Keep the wire protocol identical to the golden app.
        // Results arrive asynchronously as:
        // WIFISCAN_BEGIN / WIFIAP / WIFISCAN_END.
        return;
    }

    if (type == "WIFISET")
    {
        const String ssid =
            protocol_field(packet, 1);

        const String password =
            protocol_rest(packet, 2);

        if (ssid.length() == 0)
        {
            arepo::phone::send_response(
                "WIFI ERROR|NO SSID"
            );
            return;
        }

        arepo::wifi_service::start_connection(
            ssid,
            password,
            true
        );

        // Compatibility: golden app expects the final CONNECTED/FAILED
        // response, not an intermediate protocol variant.
        return;
    }

    if (type == "WIFICONNECT")
    {
        if (
            !arepo::wifi_service::start_saved_connection()
        )
        {
            arepo::phone::send_response(
                "WIFI ERROR|NO SAVED NETWORK"
            );
        }

        return;
    }

    if (type == "WIFISTATUS")
    {
        const auto& w =
            arepo::wifi_service::state();

        arepo::phone::send_response(
            "WIFI STATUS|" +
            String(
                w.connected
                ? "CONNECTED"
                : "OFFLINE"
            ) +
            "|" +
            (
                w.connected
                ? w.connected_ssid
                : w.saved_ssid
            ) +
            "|" +
            (
                w.connected
                ? w.ip
                : "0.0.0.0"
            )
        );
        return;
    }

    if (type == "WIFIFORGET")
    {
        arepo::wifi_service::forget();

        arepo::phone::send_response(
            "WIFI FORGOTTEN"
        );
        return;
    }

    if (type == "PHONE")
    {
        String online =
            protocol_field(packet, 1);

        online.toUpperCase();

        g_state.device_name =
            protocol_field(packet, 2);

        g_state.app_active =
            online == "CONNECTED";

        arepo::phone::send_response(
            "PHONE OK"
        );
        return;
    }

    if (type == "BATTERY")
    {
        g_state.battery =
            constrain(
                protocol_field(
                    packet,
                    1
                ).toInt(),
                0,
                100
            );

        g_state.charging_state =
            protocol_field(packet, 2);

        arepo::phone::send_response(
            "BATTERY OK"
        );
        return;
    }

    if (type == "TIME")
    {
        g_state.time =
            protocol_field(packet, 1);

        g_state.date =
            protocol_field(packet, 2);

        set_system_time_from_phone(
            g_state.time,
            g_state.date
        );

        arepo::phone::send_response(
            "TIME OK"
        );
        return;
    }

    if (type == "MEDIA")
    {
        g_state.artist =
            protocol_field(packet, 1);

        g_state.track =
            protocol_field(packet, 2);

        g_state.album =
            protocol_field(packet, 3);

        g_state.playback_state =
            protocol_field(packet, 4);

        if (
            g_state.playback_state.length() ==
            0
        )
        {
            g_state.playback_state =
                "UNKNOWN";
        }

        const String position =
            protocol_field(packet, 5);

        const String duration =
            protocol_field(packet, 6);

        g_state.position_ms =
            position.length() > 0
            ? max(
                0L,
                position.toInt()
            )
            : -1;

        g_state.duration_ms =
            duration.length() > 0
            ? max(
                0L,
                duration.toInt()
            )
            : -1;

        ++g_state.media_generation;

        arepo::phone::send_response(
            "MEDIA OK"
        );
        return;
    }

    if (type == "VOLUME")
    {
        g_state.volume =
            constrain(
                protocol_field(
                    packet,
                    1
                ).toInt(),
                0,
                100
            );

        ++g_state.media_generation;

        arepo::phone::send_response(
            "VOLUME OK"
        );
        return;
    }

    if (type == "CALL")
    {
        g_state.call_state =
            protocol_field(packet, 1);

        g_state.caller =
            protocol_field(packet, 2);

        if (g_state.call_state == "ENDED")
            g_state.caller = "";

        arepo::phone::send_response(
            "CALL OK"
        );
        return;
    }

    if (type == "NOTIFY")
    {
        add_notification(
            protocol_field(packet, 1),
            protocol_field(packet, 2),
            protocol_rest(packet, 3)
        );

        arepo::phone::send_response(
            "NOTIFY OK"
        );
        return;
    }

    if (type == "MSG")
    {
        String text =
            protocol_rest(packet, 1);

        if (
            text.length() == 0 &&
            packet.startsWith("MSG ")
        )
        {
            text = packet.substring(4);
        }

        g_state.last_message = text;

        arepo::phone::send_response(
            "MSG OK"
        );
        return;
    }

    if (type == "ECHO")
    {
        arepo::phone::send_response(
            protocol_rest(packet, 1)
        );
        return;
    }

    if (type == "CLEAR")
    {
        g_state.last_message = "NONE";

        arepo::phone::send_response(
            "CLEARED"
        );
        return;
    }

    if (type == "CMD_RESULT")
    {
        g_state.last_response =
            protocol_rest(packet, 1);

        ++g_state.media_generation;
        return;
    }

    arepo::phone::send_response(
        "UNKNOWN|" + type
    );
}

} // namespace

namespace arepo::phone
{

void begin()
{
    BLEDevice::init(
        "ESP32-PHONE-LINK"
    );

    // Golden R5.1 profile: Android "Just Works" bonding.
    ble_security =
        new BLESecurity();

    ble_security->setAuthenticationMode(
        true,
        false,
        false
    );

    ble_security->setCapability(
        ESP_IO_CAP_NONE
    );

    ble_security->setInitEncryptionKey(
        ESP_BLE_ENC_KEY_MASK |
        ESP_BLE_ID_KEY_MASK
    );

    ble_security->setRespEncryptionKey(
        ESP_BLE_ENC_KEY_MASK |
        ESP_BLE_ID_KEY_MASK
    );

    g_state.ble_initialized = true;

    server =
        BLEDevice::createServer();

    server->setCallbacks(
        new ServerCallbacks()
    );

    service =
        server->createService(
            PHONE_SERVICE_UUID
        );

    tx_characteristic =
        service->createCharacteristic(
            PHONE_TX_UUID,
            BLECharacteristic::PROPERTY_NOTIFY
        );

rx_characteristic =
        service->createCharacteristic(
            PHONE_RX_UUID,
            BLECharacteristic::PROPERTY_WRITE
        );

    rx_characteristic->setCallbacks(
        new RxCallbacks()
    );

    service->start();

    // Golden R5.1 ordering:
    // Phone Link service is created first, HID is attached next,
    // and advertising starts only after both services exist.
    Serial.println(
        "[PHONE] Nordic UART service READY; waiting HID attach."
    );
}

void update()
{
    // The callback happens before Arduino-ESP32 has necessarily updated
    // BLEServer::getConnectedCount(). As in the golden R5.1, callbacks
    // only signal a link event and the real state is resolved here.
    if (
        connect_event ||
        disconnect_event
    )
    {
        connect_event = false;
        disconnect_event = false;

        // Give the BLE stack a short cooperative window to settle.
        delay(8);

        const uint32_t actual_clients =
            server
            ? server->getConnectedCount()
            : 0;

        const bool now_connected =
            actual_clients > 0;

        const bool changed =
            now_connected !=
            g_state.link_connected;

        g_state.link_connected =
            now_connected;

        if (now_connected)
        {
            g_state.advertising = false;
        }
        else
        {
            g_state.app_active = false;

            delay(35);

            if (
                server &&
                server->getConnectedCount() == 0
            )
            {
                start_advertising();
            }
        }

        if (changed)
        {
            Serial.print(
                "[PHONE] BLE connected clients: "
            );
            Serial.println(actual_clients);
        }
    }

    String packet;

    while (dequeue_rx(packet))
        process_packet(packet);

    if (wifi_scan_requested_by_phone)
    {
        const auto& w =
            arepo::wifi_service::state();

        if (
            w.scan_generation !=
            last_wifi_scan_generation_seen
        )
        {
            last_wifi_scan_generation_seen =
                w.scan_generation;

            wifi_scan_requested_by_phone =
                false;

            send_wifi_scan_results();
        }
    }

    // Send final connection result asynchronously.
    static auto previous_wifi_state =
        arepo::wifi_service::state()
            .connection;

    const auto current_wifi_state =
        arepo::wifi_service::state()
            .connection;

    if (
        current_wifi_state !=
        previous_wifi_state
    )
    {
        previous_wifi_state =
            current_wifi_state;

        if (
            current_wifi_state ==
            arepo::wifi_service::ConnectionState::Connected
        )
        {
            const auto& w =
                arepo::wifi_service::state();

            send_response(
                "WIFI CONNECTED|" +
                w.connected_ssid +
                "|" +
                w.ip
            );
        }
        else if (
            current_wifi_state ==
            arepo::wifi_service::ConnectionState::Failed
        )
        {
            send_response(
                "WIFI FAILED|" +
                arepo::wifi_service::state()
                    .connecting_ssid
            );
        }
    }

    // Resident Phone Link:
    // keep the Android GATT path discoverable in background even when HID
    // has connected first. This removes the dependency on opening PHONE.
    static uint32_t last_background_advertising_ms = 0;

    if (
        !g_state.app_active &&
        !g_state.advertising &&
        millis() -
            last_background_advertising_ms >=
            1200
    )
    {
        last_background_advertising_ms =
            millis();

        start_advertising();
    }

}

const State& state()
{
    return g_state;
}

bool send_response(
    const String& message
)
{
    if (
        !g_state.link_connected ||
        tx_characteristic == nullptr
    )
    {
        return false;
    }

    tx_characteristic->setValue(
        message
    );

    tx_characteristic->notify();

    ++g_state.tx_count;
    g_state.last_response = message;

    return true;
}

bool send_command(
    const String& command
)
{
    return
        send_response(
            "CMD|" + command
        );
}

void request_media_status()
{
    send_command(
        "MEDIA_STATUS"
    );
}

const Notification& notification(
    int index
)
{
    static Notification empty;

    if (
        index < 0 ||
        index >= g_state.notification_count
    )
    {
        return empty;
    }

    return notifications[index];
}

void mark_read(int index)
{
    if (
        index < 0 ||
        index >= g_state.notification_count
    )
    {
        return;
    }

    notifications[index].unread =
        false;

    ++g_state.notification_generation;
}

int unread_count()
{
    int count = 0;

    for (
        int i = 0;
        i < g_state.notification_count;
        ++i
    )
    {
        if (notifications[i].unread)
            ++count;
    }

    return count;
}


BLEServer* server_handle()
{
    return server;
}

void enable_hid_advertising()
{
    if (!server)
        return;

    if (
        server->getConnectedCount() == 0
    )
    {
        start_advertising();
    }
}


void request_app_connection()
{
    if (!server)
        return;

    // R5.1 parity: entering Phone Link re-opens advertising even if
    // Android is already connected as HID Mouse.
    if (!g_state.app_active)
    {
        start_advertising();
    }
}

} // namespace arepo::phone
