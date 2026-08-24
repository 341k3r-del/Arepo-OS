#pragma once

#include <Arduino.h>
#include <stdint.h>

namespace arepo::hid
{

struct State
{
    bool created = false;
    bool enabled = false;

    int sensitivity = 1;

    uint32_t reports_sent = 0;
    uint32_t last_move_ms = 0;
};

void begin();
void update();

const State& state();

void set_enabled(bool enabled);

void left_click();
void right_click();
void scroll(int direction);

void set_sensitivity(int mode);
const char* sensitivity_name();
int sensitivity_max_speed();

bool send_consumer_command(
    const char* command
);

} // namespace arepo::hid
