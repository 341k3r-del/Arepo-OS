#pragma once

#include <Arduino.h>
#include <stdint.h>

namespace arepo::clock_app
{

enum class Tab : uint8_t
{
    Time = 0,
    Stopwatch,
    Timer,
    Alarm,
    Count
};

enum class ActivateResult : uint8_t
{
    None = 0,
    BackRequested
};

struct State
{
    Tab tab = Tab::Time;
    int control_selected = 0;

    bool stopwatch_running = false;
    uint32_t stopwatch_accumulated_ms = 0;

    uint32_t timer_duration_seconds = 300;
    uint32_t timer_remaining_seconds = 300;
    bool timer_running = false;

    int alarm_hour = 7;
    int alarm_minute = 0;
    bool alarm_enabled = false;

    bool visual_alert = false;
    char visual_alert_text[24] = "";

    bool wall_clock_valid = false;

    // Rendering invalidation flags.
    bool full_dirty = true;
    bool tabs_dirty = true;
    bool controls_dirty = true;
    bool dynamic_dirty = true;
};

void begin();
void enter();
void update();

const State& state();

const char* tab_name(Tab tab);

// TIME has 0 app actions; STOPWATCH 2; TIMER/ALARM 4.
// The renderer also exposes an AREPO shell BACK target separately.
int action_count(Tab tab);

void move_tab_sequential(int direction);   // encoder: top tabs only
void move_control_left();                  // joystick: lower controls
void move_control_right();
void move_control_up();
void move_control_down();

void select_tab_direct(int index);         // touch
void select_control_direct(int index);     // touch

ActivateResult activate_selected();
ActivateResult activate_control_direct(int index);

bool back_selected();

String main_text();
String secondary_text();
String source_text();

uint16_t suggested_main_color();
uint8_t suggested_main_scale();

bool consume_attention_request();

void clear_full_dirty();
void clear_tabs_dirty();
void clear_controls_dirty();
void clear_dynamic_dirty();

} // namespace arepo::clock_app
