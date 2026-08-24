#pragma once

#include <Arduino.h>
#include <stdint.h>

#include "arepo_input.h"

namespace arepo::events
{

enum class Type : uint8_t
{
    None = 0,

    EncoderNext,
    EncoderPrevious,
    EncoderPress,
    EncoderLongPress,

    JoystickLeft,
    JoystickRight,
    JoystickUp,
    JoystickDown,
    JoystickPress,

    TouchPress
};

struct Event
{
    Type type = Type::None;

    int16_t x = -1;
    int16_t y = -1;

    uint32_t timestamp_ms = 0;
};

void begin();

void capture_input(
    const arepo::input::InputState& input
);

bool pop(Event& event);

size_t pending_count();
uint32_t dropped_count();

} // namespace arepo::events
