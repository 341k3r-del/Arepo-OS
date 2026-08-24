#pragma once

#include <Arduino.h>

namespace arepo::music
{

struct State
{
    bool cover_server_active = false;
    bool last_upload_ok = false;
    size_t last_upload_bytes = 0;
    String last_status = "OFF";
    uint32_t cover_generation = 0;
};

void begin();
void update();

const State& state();

void send_previous();
void send_play_pause();
void send_next();
void send_volume_up();
void send_volume_down();
void request_status();

} // namespace arepo::music
