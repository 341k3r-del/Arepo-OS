#include "arepo_hid.h"

#include <Arduino.h>
#include <BLEHIDDevice.h>
#include <BLEServer.h>
#include <BLECharacteristic.h>
#include <Preferences.h>

#include "arepo_input.h"
#include "arepo_phone.h"

namespace
{

arepo::hid::State g;

BLEHIDDevice* hid_device = nullptr;
BLECharacteristic* mouse_input = nullptr;
BLECharacteristic* media_input = nullptr;

Preferences prefs;

constexpr uint32_t MOUSE_INTERVAL_MS = 18UL;
constexpr int MOUSE_DEADZONE = 140;

constexpr int LOW_MAX = 2;
constexpr int MEDIUM_MAX = 3;
constexpr int HIGH_MAX = 6;

static const uint8_t HID_MOUSE_REPORT_MAP[] =
{
    // REPORT ID 1 - MOUSE
    0x05, 0x01,
    0x09, 0x02,
    0xA1, 0x01,
    0x85, 0x01,

    0x09, 0x01,
    0xA1, 0x00,

    0x05, 0x09,
    0x19, 0x01,
    0x29, 0x03,
    0x15, 0x00,
    0x25, 0x01,
    0x95, 0x03,
    0x75, 0x01,
    0x81, 0x02,

    0x95, 0x01,
    0x75, 0x05,
    0x81, 0x03,

    0x05, 0x01,
    0x09, 0x30,
    0x09, 0x31,
    0x09, 0x38,
    0x15, 0x81,
    0x25, 0x7F,
    0x75, 0x08,
    0x95, 0x03,
    0x81, 0x06,

    0xC0,
    0xC0,

    // REPORT ID 2 - CONSUMER CONTROL
    0x05, 0x0C,
    0x09, 0x01,
    0xA1, 0x01,
    0x85, 0x02,

    0x15, 0x00,
    0x26, 0xFF, 0x03,
    0x19, 0x00,
    0x2A, 0xFF, 0x03,
    0x75, 0x10,
    0x95, 0x01,
    0x81, 0x00,

    0xC0
};

void load_sensitivity()
{
    prefs.begin(
        "hidmouse",
        true
    );

    g.sensitivity =
        prefs.getInt(
            "sens",
            1
        );

    prefs.end();

    g.sensitivity =
        constrain(
            g.sensitivity,
            0,
            2
        );
}

void save_sensitivity()
{
    prefs.begin(
        "hidmouse",
        false
    );

    prefs.putInt(
        "sens",
        g.sensitivity
    );

    prefs.end();
}

bool can_send()
{
    return
        g.created &&
        arepo::phone::state()
            .link_connected;
}

void send_mouse_report(
    uint8_t buttons,
    int8_t dx,
    int8_t dy,
    int8_t wheel
)
{
    if (
        !g.enabled ||
        !can_send() ||
        mouse_input == nullptr
    )
    {
        return;
    }

    uint8_t report[4] =
    {
        buttons,
        static_cast<uint8_t>(dx),
        static_cast<uint8_t>(dy),
        static_cast<uint8_t>(wheel)
    };

    mouse_input->setValue(
        report,
        sizeof(report)
    );

    mouse_input->notify();

    ++g.reports_sent;
}

int axis_to_speed(
    int value
)
{
    const int magnitude =
        abs(value);

    if (
        magnitude <=
        MOUSE_DEADZONE
    )
    {
        return 0;
    }

    const int max_speed =
        arepo::hid::sensitivity_max_speed();

    int speed = 1;

    if (magnitude <= 420)
    {
        speed = 1;
    }
    else if (magnitude <= 720)
    {
        speed =
            map(
                magnitude,
                421,
                720,
                1,
                max(
                    1,
                    max_speed - 1
                )
            );
    }
    else
    {
        speed =
            map(
                magnitude,
                721,
                1000,
                max(
                    1,
                    max_speed - 1
                ),
                max_speed
            );
    }

    speed =
        constrain(
            speed,
            1,
            max_speed
        );

    return
        value < 0
        ? -speed
        : speed;
}

void consumer_press(
    uint16_t usage
)
{
    if (
        !can_send() ||
        media_input == nullptr
    )
    {
        return;
    }

    uint8_t report[2] =
    {
        static_cast<uint8_t>(
            usage & 0xFF
        ),
        static_cast<uint8_t>(
            (usage >> 8) & 0xFF
        )
    };

    media_input->setValue(
        report,
        sizeof(report)
    );

    media_input->notify();

    delay(22);

    uint8_t release[2] =
    {
        0,
        0
    };

    media_input->setValue(
        release,
        sizeof(release)
    );

    media_input->notify();
}

} // namespace

namespace arepo::hid
{

void begin()
{
    load_sensitivity();

    BLEServer* server =
        arepo::phone::server_handle();

    if (!server)
    {
        Serial.println(
            "[HID] No shared BLE server."
        );
        return;
    }

    hid_device =
        new BLEHIDDevice(
            server
        );

    mouse_input =
        hid_device->inputReport(1);

    media_input =
        hid_device->inputReport(2);

    hid_device->manufacturer()
        ->setValue("MiniOS");

    hid_device->pnp(
        0x02,
        0x303A,
        0x1001,
        0x0100
    );

    hid_device->hidInfo(
        0x00,
        0x01
    );

    hid_device->reportMap(
        const_cast<uint8_t*>(
            HID_MOUSE_REPORT_MAP
        ),
        sizeof(
            HID_MOUSE_REPORT_MAP
        )
    );

    hid_device->startServices();

    hid_device->setBatteryLevel(
        100
    );

    g.created = true;

    arepo::phone::
        enable_hid_advertising();

    Serial.println(
        "[HID] Mouse + Consumer Control READY"
    );

    Serial.println(
        "[HID] Android should pair this as a Bluetooth HID Mouse."
    );
}

void update()
{
    if (
        !g.enabled ||
        !g.created
    )
    {
        return;
    }

    if (
        millis() -
        g.last_move_ms <
        MOUSE_INTERVAL_MS
    )
    {
        return;
    }

    g.last_move_ms =
        millis();

    const auto& joystick =
        arepo::input::state()
            .joystick;

    if (!joystick.calibration_loaded)
        return;

    int dx =
        axis_to_speed(
            joystick.logical_x
        );

    int dy =
        -axis_to_speed(
            joystick.logical_y
        );

    if (
        dx == 0 &&
        dy == 0
    )
    {
        return;
    }

    send_mouse_report(
        0,
        static_cast<int8_t>(
            constrain(
                dx,
                -127,
                127
            )
        ),
        static_cast<int8_t>(
            constrain(
                dy,
                -127,
                127
            )
        ),
        0
    );
}

const State& state()
{
    return g;
}

void set_enabled(
    bool enabled
)
{
    if (
        enabled &&
        !g.created
    )
    {
        return;
    }

    if (
        !enabled &&
        g.enabled
    )
    {
        send_mouse_report(
            0,
            0,
            0,
            0
        );
    }

    g.enabled = enabled;
}

void left_click()
{
    send_mouse_report(
        0x01,
        0,
        0,
        0
    );

    delay(18);

    send_mouse_report(
        0,
        0,
        0,
        0
    );
}

void right_click()
{
    send_mouse_report(
        0x02,
        0,
        0,
        0
    );

    delay(18);

    send_mouse_report(
        0,
        0,
        0,
        0
    );
}

void scroll(
    int direction
)
{
    send_mouse_report(
        0,
        0,
        0,
        direction > 0
        ? -1
        : +1
    );
}

void set_sensitivity(
    int mode
)
{
    mode =
        constrain(
            mode,
            0,
            2
        );

    if (mode == g.sensitivity)
        return;

    g.sensitivity = mode;

    save_sensitivity();
}

const char* sensitivity_name()
{
    switch (g.sensitivity)
    {
        case 0:
            return "LOW";

        case 2:
            return "HIGH";

        default:
            return "MEDIUM";
    }
}

int sensitivity_max_speed()
{
    switch (g.sensitivity)
    {
        case 0:
            return LOW_MAX;

        case 2:
            return HIGH_MAX;

        default:
            return MEDIUM_MAX;
    }
}

bool send_consumer_command(
    const char* command
)
{
    if (
        !command ||
        !can_send()
    )
    {
        return false;
    }

    uint16_t usage = 0;

    if (
        strcmp(
            command,
            "MEDIA_PLAY_PAUSE"
        ) == 0
    )
    {
        usage = 0x00CD;
    }
    else if (
        strcmp(
            command,
            "MEDIA_NEXT"
        ) == 0
    )
    {
        usage = 0x00B5;
    }
    else if (
        strcmp(
            command,
            "MEDIA_PREVIOUS"
        ) == 0
    )
    {
        usage = 0x00B6;
    }
    else if (
        strcmp(
            command,
            "VOLUME_UP"
        ) == 0
    )
    {
        usage = 0x00E9;
    }
    else if (
        strcmp(
            command,
            "VOLUME_DOWN"
        ) == 0
    )
    {
        usage = 0x00EA;
    }
    else
    {
        return false;
    }

    consumer_press(usage);
    return true;
}

} // namespace arepo::hid
