#pragma once

#include <Arduino.h>
#include <stdint.h>

namespace arepo::sound
{

enum class Pattern : uint8_t
{
    None = 0,
    Startup,
    Navigate,
    Confirm,
    Back,
    Error,
    Alarm
};

struct State
{
    bool initialized = false;
    bool enabled = true;
    bool alarm_enabled = true;
    bool playing = false;
    bool alarm_active = false;
    Pattern pattern = Pattern::None;
    uint32_t generation = 0;
};

void begin();
void update();

const State& state();

void set_enabled(bool enabled);
void set_alarm_enabled(bool enabled);
void set_alarm_active(bool active);

void startup();
void navigate();
void confirm();
void back();
void error();
void test_alarm();
void stop();

} // namespace arepo::sound
