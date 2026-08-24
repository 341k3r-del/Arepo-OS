#pragma once

#include <Arduino.h>
#include <stdint.h>

namespace arepo::input
{

struct EncoderState
{
    int32_t position = 0;
    bool button_pressed = false;
    bool button_clicked = false;
    int8_t last_step = 0;
};

struct JoystickState
{
    uint16_t raw_a = 0;
    uint16_t raw_b = 0;

    int16_t logical_x = 0;
    int16_t logical_y = 0;

    bool button_pressed = false;
    bool button_clicked = false;

    bool calibration_loaded = false;

    int center_a = 2048;
    int center_b = 2048;
    int min_a = 0;
    int max_a = 4095;
    int min_b = 0;
    int max_b = 4095;
    int deadzone_a = 150;
    int deadzone_b = 150;

    int horizontal_axis = -1;
    int vertical_axis = -1;
    int horizontal_sign = 1;
    int vertical_sign = 1;
};

struct TouchState
{
    bool pressed = false;
    bool confirmed = false;

    uint16_t raw_x = 0;
    uint16_t raw_y = 0;
    uint16_t pressure = 0;

    int16_t x = -1;
    int16_t y = -1;
};

struct InputState
{
    EncoderState encoder;
    JoystickState joystick;
    TouchState touch;
};

bool begin();
void update();

// Files-only relaxed touch profile. All other screens keep the
// validated R5.1 thresholds unchanged.
void set_files_touch_profile(bool enabled);

const InputState& state();

} // namespace arepo::input
