#include "arepo_wifi.h"

#include <Arduino.h>
#include <Preferences.h>
#include <time.h>
#include <esp_sntp.h>

namespace
{

arepo::wifi_service::State g_state;
arepo::wifi_service::AccessPoint g_scan[
    arepo::wifi_service::MAX_SCAN_RESULTS
];

Preferences prefs;

String saved_password = "";

String pending_ssid = "";
String pending_password = "";
bool persist_pending_on_success = false;

uint32_t connection_started_ms = 0;
uint32_t last_reconnect_attempt_ms = 0;
uint32_t last_ntp_check_ms = 0;
volatile bool ntp_callback_seen = false;

constexpr uint32_t CONNECT_TIMEOUT_MS = 12000UL;
constexpr uint32_t RECONNECT_INTERVAL_MS = 5000UL;

constexpr const char* TZ_BRAZIL =
    "BRT3";

void on_ntp_time_sync(struct timeval*)
{
    ntp_callback_seen = true;
}

void set_connection_state(
    arepo::wifi_service::ConnectionState state
)
{
    if (g_state.connection != state)
    {
        g_state.connection = state;
        g_state.last_state_change_ms = millis();
    }
}

void load_saved()
{
    prefs.begin("wifi", true);

    g_state.saved_ssid =
        prefs.getString("ssid", "");

    saved_password =
        prefs.getString("pass", "");

    prefs.end();

    g_state.has_saved_network =
        g_state.saved_ssid.length() > 0;

    if (!g_state.has_saved_network)
        set_connection_state(
            arepo::wifi_service::ConnectionState::NoSaved
        );
}

void persist_saved(
    const String& ssid,
    const String& password
)
{
    prefs.begin("wifi", false);

    prefs.putString("ssid", ssid);
    prefs.putString("pass", password);

    prefs.end();

    g_state.saved_ssid = ssid;
    saved_password = password;
    g_state.has_saved_network =
        ssid.length() > 0;
}

void configure_ntp_if_needed()
{
    if (
        !g_state.connected ||
        g_state.ntp_configured
    )
    {
        return;
    }

    ntp_callback_seen = false;
    sntp_set_time_sync_notification_cb(
        on_ntp_time_sync
    );

    configTzTime(
        TZ_BRAZIL,
        "pool.ntp.org",
        "time.google.com",
        "time.cloudflare.com"
    );

    g_state.ntp_configured = true;
    g_state.ntp_synchronized = false;
    g_state.ntp_status = "SYNCING";
    last_ntp_check_ms = 0;

    Serial.println("[NTP] Service configured.");
}

void update_ntp()
{
    if (!g_state.connected)
    {
        g_state.ntp_synchronized = false;
        g_state.ntp_status = "NO WIFI";
        g_state.ntp_configured = false;
        return;
    }

    configure_ntp_if_needed();

    if (
        millis() - last_ntp_check_ms <
        1000UL
    )
    {
        return;
    }

    last_ntp_check_ms = millis();

    struct tm info;

    // getLocalTime() alone is not proof of a new NTP packet because the
    // system clock may already be valid from the DS3231. Only the SNTP
    // callback authorizes writing a correction back to the RTC.
    if (
        ntp_callback_seen &&
        getLocalTime(&info, 10)
    )
    {
        if (info.tm_year + 1900 >= 2025)
        {
            g_state.ntp_synchronized = true;
            g_state.ntp_status = "SYNCED";
        }
    }
}

void consume_scan_result()
{
    if (!g_state.scan_running)
        return;

    const int result =
        WiFi.scanComplete();

    if (result == WIFI_SCAN_RUNNING)
        return;

    g_state.scan_running = false;
    g_state.scan_ready = true;
    g_state.scan_count = 0;

    if (result >= 0)
    {
        const int count =
            min(
                result,
                arepo::wifi_service::MAX_SCAN_RESULTS
            );

        for (int i = 0; i < count; ++i)
        {
            auto& ap = g_scan[i];

            ap.ssid =
                WiFi.SSID(i);

            ap.rssi =
                WiFi.RSSI(i);

            ap.channel =
                static_cast<uint8_t>(
                    WiFi.channel(i)
                );

            ap.auth =
                WiFi.encryptionType(i);

            ap.bssid =
                WiFi.BSSIDstr(i);
        }

        g_state.scan_count = count;
    }

    WiFi.scanDelete();

    ++g_state.scan_generation;

    Serial.print("[WI-FI] Async scan complete: ");
    Serial.println(g_state.scan_count);
}

void update_connection()
{
    const bool now_connected =
        WiFi.status() == WL_CONNECTED;

    if (now_connected)
    {
        g_state.connected = true;

        g_state.connected_ssid =
            WiFi.SSID();

        g_state.ip =
            WiFi.localIP().toString();

        if (
            g_state.connection !=
            arepo::wifi_service::ConnectionState::Connected
        )
        {
            set_connection_state(
                arepo::wifi_service::ConnectionState::Connected
            );

            if (
                persist_pending_on_success &&
                pending_ssid.length() > 0
            )
            {
                persist_saved(
                    pending_ssid,
                    pending_password
                );
            }

            persist_pending_on_success = false;

            Serial.print("[WI-FI] Connected: ");
            Serial.print(g_state.connected_ssid);
            Serial.print(" IP: ");
            Serial.println(g_state.ip);
        }

        return;
    }

    g_state.connected = false;
    g_state.connected_ssid = "";
    g_state.ip = "0.0.0.0";

    const auto state =
        g_state.connection;

    if (
        state ==
            arepo::wifi_service::ConnectionState::Connecting ||
        state ==
            arepo::wifi_service::ConnectionState::Reconnecting
    )
    {
        if (
            millis() - connection_started_ms >=
            CONNECT_TIMEOUT_MS
        )
        {
            set_connection_state(
                arepo::wifi_service::ConnectionState::Failed
            );

            persist_pending_on_success = false;

            Serial.println(
                "[WI-FI] Connection attempt timed out."
            );
        }

        return;
    }

    if (
        g_state.has_saved_network &&
        WiFi.getMode() != WIFI_OFF &&
        millis() - last_reconnect_attempt_ms >=
            RECONNECT_INTERVAL_MS
    )
    {
        last_reconnect_attempt_ms =
            millis();

        pending_ssid =
            g_state.saved_ssid;

        pending_password =
            saved_password;

        persist_pending_on_success =
            false;

        WiFi.mode(WIFI_STA);
        WiFi.setSleep(true);
        WiFi.setAutoReconnect(true);

        WiFi.begin(
            pending_ssid.c_str(),
            pending_password.c_str()
        );

        connection_started_ms = millis();

        set_connection_state(
            arepo::wifi_service::ConnectionState::Reconnecting
        );

        Serial.println(
            "[WI-FI] Cooperative reconnect attempt."
        );
    }
}

} // namespace

namespace arepo::wifi_service
{

void begin()
{
    // Golden startup semantics: the OS does not depend on Wi-Fi,
    // but a saved network begins reconnecting immediately in background.
    WiFi.mode(WIFI_OFF);

    load_saved();

    if (g_state.has_saved_network)
    {
        start_saved_connection();
    }
    else
    {
        Serial.println(
            "[WI-FI] No saved network in NVS."
        );
    }

    Serial.println("[WI-FI] Service READY");
}

void update()
{
    update_connection();
    consume_scan_result();
    update_ntp();
}

const State& state()
{
    return g_state;
}

void save_credentials(
    const String& ssid,
    const String& password
)
{
    if (ssid.length() == 0)
        return;

    persist_saved(ssid, password);
}

bool start_saved_connection()
{
    if (!g_state.has_saved_network)
    {
        set_connection_state(
            ConnectionState::NoSaved
        );
        return false;
    }

    pending_ssid =
        g_state.saved_ssid;

    pending_password =
        saved_password;

    g_state.connecting_ssid =
        pending_ssid;

    persist_pending_on_success =
        false;

    WiFi.mode(WIFI_STA);
    WiFi.setSleep(true);
    WiFi.setAutoReconnect(true);

    // Do not disconnect first. The proven golden path went directly
    // into WiFi.begin() for a saved network.
    WiFi.begin(
        pending_ssid.c_str(),
        pending_password.c_str()
    );

    connection_started_ms =
        millis();

    last_reconnect_attempt_ms =
        millis();

    set_connection_state(
        ConnectionState::Connecting
    );

    Serial.print(
        "[WI-FI] Auto connect: "
    );
    Serial.println(
        pending_ssid
    );

    return true;
}

bool start_connection(
    const String& ssid,
    const String& password,
    bool persist_on_success
)
{
    if (ssid.length() == 0)
        return false;

    pending_ssid = ssid;
    pending_password = password;
    g_state.connecting_ssid = ssid;
    persist_pending_on_success =
        persist_on_success;

    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);

    WiFi.disconnect();
    delay(5);

    WiFi.begin(
        ssid.c_str(),
        password.c_str()
    );

    connection_started_ms =
        millis();

    last_reconnect_attempt_ms =
        millis();

    set_connection_state(
        ConnectionState::Connecting
    );

    Serial.print("[WI-FI] Begin: ");
    Serial.println(ssid);

    return true;
}

void forget()
{
    WiFi.disconnect(true);

    prefs.begin("wifi", false);
    prefs.clear();
    prefs.end();

    g_state.has_saved_network = false;
    g_state.saved_ssid = "";
    saved_password = "";

    g_state.connected = false;
    g_state.connected_ssid = "";
    g_state.ip = "0.0.0.0";

    pending_ssid = "";
    pending_password = "";
    persist_pending_on_success = false;

    set_connection_state(
        ConnectionState::Forgotten
    );
}

bool request_scan()
{
    if (g_state.scan_running)
        return false;

    WiFi.mode(WIFI_STA);
    WiFi.scanDelete();

    const int result =
        WiFi.scanNetworks(
            true,   // asynchronous
            true    // show hidden
        );

    if (result == WIFI_SCAN_FAILED)
    {
        g_state.scan_running = false;
        g_state.scan_ready = true;
        g_state.scan_count = 0;
        ++g_state.scan_generation;
        return false;
    }

    g_state.scan_running = true;
    g_state.scan_ready = false;

    Serial.println("[WI-FI] Async scan started.");

    return true;
}

const AccessPoint& scan_result(
    int index
)
{
    static AccessPoint empty;

    if (
        index < 0 ||
        index >= g_state.scan_count
    )
    {
        return empty;
    }

    return g_scan[index];
}

const char* auth_short_name(
    wifi_auth_mode_t auth
)
{
    switch (auth)
    {
        case WIFI_AUTH_OPEN:
            return "OPEN";

        case WIFI_AUTH_WEP:
            return "WEP";

        case WIFI_AUTH_WPA_PSK:
            return "WPA";

        case WIFI_AUTH_WPA2_PSK:
            return "WPA2";

        case WIFI_AUTH_WPA_WPA2_PSK:
            return "WPA/WPA2";

        case WIFI_AUTH_WPA2_ENTERPRISE:
            return "WPA2-ENT";

        case WIFI_AUTH_WPA3_PSK:
            return "WPA3";

        case WIFI_AUTH_WPA2_WPA3_PSK:
            return "WPA2/WPA3";

        default:
            return "OTHER";
    }
}

bool time_synchronized()
{
    return g_state.ntp_synchronized;
}

} // namespace arepo::wifi_service
