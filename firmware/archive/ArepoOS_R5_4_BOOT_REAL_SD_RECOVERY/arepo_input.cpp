#include "arepo_input.h"

#include <Arduino.h>
#include <Preferences.h>
#include <SPI.h>

#include "arepo_board.h"
#include "arepo_display.h"
#include "arepo_spi.h"

namespace
{

arepo::input::InputState g_state;

// ============================================================
// R5.1 GOLDEN BASELINE CONSTANTS
// ============================================================

// Touch calibration copied from the validated R5.1.
constexpr uint16_t TOUCH_MIN_Z = 180;

constexpr float TOUCH_RAW_LEFT   = 533.5f;
constexpr float TOUCH_RAW_RIGHT  = 3617.0f;
constexpr float TOUCH_RAW_TOP    = 617.5f;
constexpr float TOUCH_RAW_BOTTOM = 3351.0f;

constexpr uint32_t TOUCH_CONFIRM_MS = 35UL;

constexpr uint16_t FILES_TOUCH_MIN_Z = 140;
constexpr uint32_t FILES_TOUCH_CONFIRM_MS = 25UL;
constexpr int FILES_TOUCH_MIN_VALID = 2;

bool files_touch_profile = false;
constexpr int TOUCH_STABLE_SAMPLES = 5;

// Joystick behavior copied from the validated R5.1.
constexpr const char* JOY_CAL_NAMESPACE = "joycal";
constexpr uint8_t JOY_CAL_VERSION = 1;

constexpr int JOY_LIVE_SAMPLES = 6;
constexpr int JOY_NAV_THRESHOLD = 550;
constexpr int JOY_NAV_RELEASE = 250;
constexpr uint32_t JOY_NAV_REPEAT_MS = 220UL;

constexpr uint32_t BUTTON_DEBOUNCE_MS = 25UL;

// Touch SPI. This is intentionally conservative.
constexpr uint32_t TOUCH_SPI_HZ = 2000000;

// XPT2046-compatible commands.
constexpr uint8_t TOUCH_CMD_X  = 0xD0;
constexpr uint8_t TOUCH_CMD_Y  = 0x90;
constexpr uint8_t TOUCH_CMD_Z1 = 0xB0;
constexpr uint8_t TOUCH_CMD_Z2 = 0xC0;

// ============================================================
// ENCODER — SAME TRANSITION POLARITY AS R5.1
// ============================================================

uint8_t last_encoder_state = 0;
int8_t encoder_step_accumulator = 0;

bool encoder_button_last_raw = false;
bool encoder_button_stable = false;
uint32_t encoder_button_last_change_ms = 0;

// ============================================================
// JOYSTICK
// ============================================================

Preferences joy_prefs;

bool joystick_button_last_raw = false;
bool joystick_button_stable = false;
uint32_t joystick_button_last_change_ms = 0;

// Navigation latch is included now so the validation code uses the same
// thresholds/timing as R5.1 even though this diagnostic screen does not
// yet navigate a menu.
bool joystick_latched = false;
uint32_t joystick_last_move_ms = 0;

// ============================================================
// TOUCH
// ============================================================

uint32_t touch_press_start_ms = 0;
bool touch_latched = false;

// ------------------------------------------------------------
// Helpers
// ------------------------------------------------------------

int joy_read_average(int pin, int samples)
{
    uint32_t total = 0;

    for (int i = 0; i < samples; ++i)
    {
        total += analogRead(pin);
        delayMicroseconds(150);
    }

    return static_cast<int>(total / samples);
}

int joy_normalize(
    int value,
    int center,
    int minimum,
    int maximum,
    int deadzone
)
{
    if (abs(value - center) <= deadzone)
        return 0;

    if (value < center)
    {
        long v = map(
            value,
            minimum,
            center - deadzone,
            -1000,
            0
        );

        return constrain(v, -1000L, 0L);
    }

    long v = map(
        value,
        center + deadzone,
        maximum,
        0,
        1000
    );

    return constrain(v, 0L, 1000L);
}

bool validate_joystick_calibration()
{
    const auto& j = g_state.joystick;

    if (
        j.center_a < 100 || j.center_a > 3995 ||
        j.center_b < 100 || j.center_b > 3995
    )
        return false;

    if (
        j.min_a >= j.center_a || j.max_a <= j.center_a ||
        j.min_b >= j.center_b || j.max_b <= j.center_b
    )
        return false;

    if (
        j.horizontal_axis < 0 || j.horizontal_axis > 1 ||
        j.vertical_axis < 0 || j.vertical_axis > 1 ||
        j.horizontal_axis == j.vertical_axis
    )
        return false;

    if (
        (j.horizontal_sign != 1 && j.horizontal_sign != -1) ||
        (j.vertical_sign != 1 && j.vertical_sign != -1)
    )
        return false;

    return true;
}

bool load_joystick_calibration()
{
    auto& j = g_state.joystick;

    joy_prefs.begin(JOY_CAL_NAMESPACE, true);

    const uint8_t version =
        joy_prefs.getUChar("ver", 0);

    if (version != JOY_CAL_VERSION)
    {
        joy_prefs.end();
        j.calibration_loaded = false;
        return false;
    }

    j.center_a = joy_prefs.getInt("centerA", 2048);
    j.center_b = joy_prefs.getInt("centerB", 2048);

    j.min_a = joy_prefs.getInt("minA", 0);
    j.max_a = joy_prefs.getInt("maxA", 4095);

    j.min_b = joy_prefs.getInt("minB", 0);
    j.max_b = joy_prefs.getInt("maxB", 4095);

    j.deadzone_a = joy_prefs.getInt("deadA", 150);
    j.deadzone_b = joy_prefs.getInt("deadB", 150);

    j.horizontal_axis = joy_prefs.getInt("hAxis", -1);
    j.vertical_axis = joy_prefs.getInt("vAxis", -1);

    j.horizontal_sign = joy_prefs.getInt("hSign", 1);
    j.vertical_sign = joy_prefs.getInt("vSign", 1);

    joy_prefs.end();

    j.calibration_loaded =
        validate_joystick_calibration();

    return j.calibration_loaded;
}

void read_logical_joystick(int& logical_x, int& logical_y)
{
    auto& j = g_state.joystick;

    const int raw_a =
        joy_read_average(arepo::board::JOY_A, JOY_LIVE_SAMPLES);

    const int raw_b =
        joy_read_average(arepo::board::JOY_B, JOY_LIVE_SAMPLES);

    j.raw_a = static_cast<uint16_t>(raw_a);
    j.raw_b = static_cast<uint16_t>(raw_b);

    if (!j.calibration_loaded)
    {
        logical_x = 0;
        logical_y = 0;
        return;
    }

    const int norm_a =
        joy_normalize(
            raw_a,
            j.center_a,
            j.min_a,
            j.max_a,
            j.deadzone_a
        );

    const int norm_b =
        joy_normalize(
            raw_b,
            j.center_b,
            j.min_b,
            j.max_b,
            j.deadzone_b
        );

    logical_x =
        (
            j.horizontal_axis == 0
            ? norm_a
            : norm_b
        ) * j.horizontal_sign;

    logical_y =
        (
            j.vertical_axis == 0
            ? norm_a
            : norm_b
        ) * j.vertical_sign;

    logical_x = constrain(logical_x, -1000, 1000);
    logical_y = constrain(logical_y, -1000, 1000);
}

uint16_t touch_read12(uint8_t command)
{
    auto& spi = arepo::spi_bus::instance();

    spi.transfer(command);

    const uint16_t hi = spi.transfer(0x00);
    const uint16_t lo = spi.transfer(0x00);

    return static_cast<uint16_t>(
        (((hi << 8) | lo) >> 3) & 0x0FFF
    );
}

bool read_touch_raw(
    uint16_t& raw_x,
    uint16_t& raw_y,
    uint16_t& pressure
)
{
    // IRQ is a useful early reject; pressure is still verified below.
    if (digitalRead(arepo::board::TOUCH_IRQ) != LOW)
    {
        pressure = 0;
        return false;
    }

    digitalWrite(arepo::board::TFT_CS, HIGH);
    digitalWrite(arepo::board::SD_CS, HIGH);

    auto& spi = arepo::spi_bus::instance();

    spi.beginTransaction(
        SPISettings(TOUCH_SPI_HZ, MSBFIRST, SPI_MODE0)
    );

    digitalWrite(arepo::board::TOUCH_CS, LOW);

    raw_x = touch_read12(TOUCH_CMD_X);
    raw_y = touch_read12(TOUCH_CMD_Y);

    const uint16_t z1 = touch_read12(TOUCH_CMD_Z1);
    const uint16_t z2 = touch_read12(TOUCH_CMD_Z2);

    digitalWrite(arepo::board::TOUCH_CS, HIGH);

    spi.endTransaction();

    if (z1 == 0 || z2 < z1)
    {
        pressure = 0;
        return false;
    }

    pressure =
        static_cast<uint16_t>(
            constrain(
                static_cast<int>(z1) + 4095 - static_cast<int>(z2),
                0,
                4095
            )
        );

    const uint16_t min_pressure =
        files_touch_profile
        ? FILES_TOUCH_MIN_Z
        : TOUCH_MIN_Z;

    return pressure > min_pressure;
}

void sort_u16(uint16_t* values, int count)
{
    for (int i = 1; i < count; ++i)
    {
        const uint16_t key = values[i];
        int j = i - 1;

        while (j >= 0 && values[j] > key)
        {
            values[j + 1] = values[j];
            --j;
        }

        values[j + 1] = key;
    }
}

void map_touch_like_r5_1(
    uint16_t raw_x,
    uint16_t raw_y,
    int& x,
    int& y
)
{
    // IMPORTANT:
    // This axis swap is exactly the behavior of the validated R5.1:
    //
    // logical X comes from raw Y
    // logical Y comes from raw X

    const float nx =
        (
            static_cast<float>(raw_y) -
            TOUCH_RAW_LEFT
        ) /
        (
            TOUCH_RAW_RIGHT -
            TOUCH_RAW_LEFT
        );

    const float ny =
        (
            static_cast<float>(raw_x) -
            TOUCH_RAW_TOP
        ) /
        (
            TOUCH_RAW_BOTTOM -
            TOUCH_RAW_TOP
        );

    x = constrain(
        static_cast<int>(
            nx * (arepo::display::WIDTH - 1)
        ),
        0,
        arepo::display::WIDTH - 1
    );

    y = constrain(
        static_cast<int>(
            ny * (arepo::display::HEIGHT - 1)
        ),
        0,
        arepo::display::HEIGHT - 1
    );
}

bool read_touch_stable(
    int& x,
    int& y,
    uint16_t& median_raw_x,
    uint16_t& median_raw_y,
    uint16_t& median_pressure
)
{
    uint16_t raw_xs[TOUCH_STABLE_SAMPLES] = {};
    uint16_t raw_ys[TOUCH_STABLE_SAMPLES] = {};
    uint16_t pressures[TOUCH_STABLE_SAMPLES] = {};

    int valid = 0;

    for (int i = 0; i < TOUCH_STABLE_SAMPLES; ++i)
    {
        uint16_t rx = 0;
        uint16_t ry = 0;
        uint16_t z = 0;

        if (read_touch_raw(rx, ry, z))
        {
            raw_xs[valid] = rx;
            raw_ys[valid] = ry;
            pressures[valid] = z;
            ++valid;
        }

        delay(2);
    }

    const int min_valid =
        files_touch_profile
        ? FILES_TOUCH_MIN_VALID
        : 3;

    if (valid < min_valid)
        return false;

    sort_u16(raw_xs, valid);
    sort_u16(raw_ys, valid);
    sort_u16(pressures, valid);

    median_raw_x = raw_xs[valid / 2];
    median_raw_y = raw_ys[valid / 2];
    median_pressure = pressures[valid / 2];

    map_touch_like_r5_1(
        median_raw_x,
        median_raw_y,
        x,
        y
    );

    return true;
}

// ============================================================
// UPDATE FUNCTIONS
// ============================================================

void update_encoder()
{
    const uint8_t clk =
        digitalRead(arepo::board::ENC_CLK);

    const uint8_t dt =
        digitalRead(arepo::board::ENC_DT);

    const uint8_t current_state =
        static_cast<uint8_t>((clk << 1) | dt);

    if (current_state != last_encoder_state)
    {
        const uint8_t transition =
            static_cast<uint8_t>(
                (last_encoder_state << 2) |
                current_state
            );

        int8_t movement = 0;

        switch (transition)
        {
            // DIREITA — exact R5.1 polarity
            case 0b0010:
            case 0b1011:
            case 0b1101:
            case 0b0100:
                movement = +1;
                break;

            // ESQUERDA — exact R5.1 polarity
            case 0b0001:
            case 0b0111:
            case 0b1110:
            case 0b1000:
                movement = -1;
                break;

            default:
                break;
        }

        last_encoder_state = current_state;

        if (movement != 0)
        {
            encoder_step_accumulator += movement;

            // R5.1 uses +/-2, not +/-4.
            if (encoder_step_accumulator >= 2)
            {
                encoder_step_accumulator = 0;
                ++g_state.encoder.position;
                g_state.encoder.last_step = +1;

                Serial.print("[ENC] RIGHT +1 -> ");
                Serial.println(g_state.encoder.position);
            }
            else if (encoder_step_accumulator <= -2)
            {
                encoder_step_accumulator = 0;
                --g_state.encoder.position;
                g_state.encoder.last_step = -1;

                Serial.print("[ENC] LEFT -1 -> ");
                Serial.println(g_state.encoder.position);
            }
        }
    }

    const bool raw_pressed =
        digitalRead(arepo::board::ENC_SW) == LOW;

    const uint32_t now = millis();

    if (raw_pressed != encoder_button_last_raw)
    {
        encoder_button_last_raw = raw_pressed;
        encoder_button_last_change_ms = now;
    }

    g_state.encoder.button_clicked = false;

    if (
        now - encoder_button_last_change_ms >= BUTTON_DEBOUNCE_MS &&
        encoder_button_stable != raw_pressed
    )
    {
        encoder_button_stable = raw_pressed;
        g_state.encoder.button_pressed = raw_pressed;

        if (raw_pressed)
        {
            g_state.encoder.button_clicked = true;
            Serial.println("[ENC] BUTTON CLICK");
        }
    }
}

void update_joystick()
{
    int logical_x = 0;
    int logical_y = 0;

    read_logical_joystick(logical_x, logical_y);

    g_state.joystick.logical_x =
        static_cast<int16_t>(logical_x);

    g_state.joystick.logical_y =
        static_cast<int16_t>(logical_y);

    // Keep the exact R5.1 threshold model alive in this validation build.
    const int strongest =
        max(abs(logical_x), abs(logical_y));

    if (strongest < JOY_NAV_RELEASE)
    {
        joystick_latched = false;
    }
    else if (
        strongest >= JOY_NAV_THRESHOLD &&
        (
            !joystick_latched ||
            millis() - joystick_last_move_ms >= JOY_NAV_REPEAT_MS
        )
    )
    {
        joystick_latched = true;
        joystick_last_move_ms = millis();

        Serial.print("[JOY] X=");
        Serial.print(logical_x);
        Serial.print(" Y=");
        Serial.println(logical_y);
    }

    const bool raw_pressed =
        digitalRead(arepo::board::JOY_SW) == LOW;

    const uint32_t now = millis();

    if (raw_pressed != joystick_button_last_raw)
    {
        joystick_button_last_raw = raw_pressed;
        joystick_button_last_change_ms = now;
    }

    g_state.joystick.button_clicked = false;

    if (
        now - joystick_button_last_change_ms >= BUTTON_DEBOUNCE_MS &&
        joystick_button_stable != raw_pressed
    )
    {
        joystick_button_stable = raw_pressed;
        g_state.joystick.button_pressed = raw_pressed;

        if (raw_pressed)
        {
            g_state.joystick.button_clicked = true;
            Serial.println("[JOY] BUTTON CLICK");
        }
    }
}

void update_touch()
{
    uint16_t raw_x = 0;
    uint16_t raw_y = 0;
    uint16_t pressure = 0;

    const bool touched_now =
        read_touch_raw(raw_x, raw_y, pressure);

    g_state.touch.raw_x = raw_x;
    g_state.touch.raw_y = raw_y;
    g_state.touch.pressure = pressure;

    if (!touched_now)
    {
        g_state.touch.pressed = false;
        g_state.touch.confirmed = false;
        g_state.touch.x = -1;
        g_state.touch.y = -1;

        touch_latched = false;
        touch_press_start_ms = 0;
        return;
    }

    g_state.touch.pressed = true;

    if (touch_latched)
        return;

    // R5.1 ignores the unstable first contact for 35 ms.
    if (touch_press_start_ms == 0)
    {
        touch_press_start_ms = millis();
        return;
    }

    const uint32_t confirm_ms =
        files_touch_profile
        ? FILES_TOUCH_CONFIRM_MS
        : TOUCH_CONFIRM_MS;

    if (millis() - touch_press_start_ms < confirm_ms)
        return;

    int x = 0;
    int y = 0;
    uint16_t stable_raw_x = 0;
    uint16_t stable_raw_y = 0;
    uint16_t stable_pressure = 0;

    if (
        !read_touch_stable(
            x,
            y,
            stable_raw_x,
            stable_raw_y,
            stable_pressure
        )
    )
    {
        return;
    }

    touch_press_start_ms = 0;
    touch_latched = true;

    g_state.touch.confirmed = true;
    g_state.touch.raw_x = stable_raw_x;
    g_state.touch.raw_y = stable_raw_y;
    g_state.touch.pressure = stable_pressure;
    g_state.touch.x = static_cast<int16_t>(x);
    g_state.touch.y = static_cast<int16_t>(y);

    Serial.print("[TOUCH] RAW=");
    Serial.print(stable_raw_x);
    Serial.print(",");
    Serial.print(stable_raw_y);
    Serial.print(" XY=");
    Serial.print(x);
    Serial.print(",");
    Serial.println(y);
}

} // namespace

namespace arepo::input
{

bool begin()
{
    Serial.println("[INPUT] Initializing R5.1-compatible input layer...");

    analogReadResolution(12);

    pinMode(arepo::board::JOY_A, INPUT);
    pinMode(arepo::board::JOY_B, INPUT);
    pinMode(arepo::board::JOY_SW, INPUT_PULLUP);

    pinMode(arepo::board::ENC_CLK, INPUT_PULLUP);
    pinMode(arepo::board::ENC_DT, INPUT_PULLUP);
    pinMode(arepo::board::ENC_SW, INPUT_PULLUP);

    pinMode(arepo::board::TOUCH_IRQ, INPUT_PULLUP);
    pinMode(arepo::board::TOUCH_CS, OUTPUT);

    digitalWrite(arepo::board::TOUCH_CS, HIGH);
    digitalWrite(arepo::board::TFT_CS, HIGH);
    digitalWrite(arepo::board::SD_CS, HIGH);

    // Same encoder initial state representation used by R5.1.
    const uint8_t clk =
        digitalRead(arepo::board::ENC_CLK);

    const uint8_t dt =
        digitalRead(arepo::board::ENC_DT);

    last_encoder_state =
        static_cast<uint8_t>((clk << 1) | dt);

    encoder_button_last_raw =
        digitalRead(arepo::board::ENC_SW) == LOW;

    encoder_button_stable =
        encoder_button_last_raw;

    g_state.encoder.button_pressed =
        encoder_button_stable;

    joystick_button_last_raw =
        digitalRead(arepo::board::JOY_SW) == LOW;

    joystick_button_stable =
        joystick_button_last_raw;

    g_state.joystick.button_pressed =
        joystick_button_stable;

    const bool calibration_ok =
        load_joystick_calibration();

    if (calibration_ok)
    {
        Serial.println("[JOY] R5.1 calibration loaded from NVS.");

        Serial.print("[JOY] center A/B: ");
        Serial.print(g_state.joystick.center_a);
        Serial.print(" / ");
        Serial.println(g_state.joystick.center_b);

        Serial.print("[JOY] H axis/sign: ");
        Serial.print(g_state.joystick.horizontal_axis);
        Serial.print(" / ");
        Serial.println(g_state.joystick.horizontal_sign);

        Serial.print("[JOY] V axis/sign: ");
        Serial.print(g_state.joystick.vertical_axis);
        Serial.print(" / ");
        Serial.println(g_state.joystick.vertical_sign);
    }
    else
    {
        Serial.println(
            "[JOY] WARNING: no valid R5.1 joycal NVS calibration found."
        );
        Serial.println(
            "[JOY] Raw values remain visible; logical X/Y stays neutral."
        );
    }

    update_joystick();

    Serial.println("[INPUT] Encoder R5.1 decoder: READY");
    Serial.println("[INPUT] Joystick R5.1 mapping: READY");
    Serial.println("[INPUT] Touch R5.1 axis/calibration: READY");
    Serial.println("[INPUT] Input layer READY");

    return true;
}

void set_files_touch_profile(
    bool enabled
)
{
    files_touch_profile = enabled;
}

void update()
{
    g_state.encoder.last_step = 0;

    update_encoder();
    update_joystick();
    update_touch();
}

const InputState& state()
{
    return g_state;
}

} // namespace arepo::input
