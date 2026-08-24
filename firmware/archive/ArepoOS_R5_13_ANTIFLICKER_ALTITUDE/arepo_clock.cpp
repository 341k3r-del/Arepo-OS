#include "arepo_clock.h"

#include <Arduino.h>
#include <Preferences.h>
#include <time.h>

#include "arepo_sound.h"

namespace
{

arepo::clock_app::State g_state;

Preferences prefs;

uint32_t stopwatch_started_at = 0;

uint32_t timer_run_start_seconds = 300;
uint32_t timer_started_at = 0;

bool alarm_minute_latched = false;
uint32_t last_runtime_update = 0;

bool attention_request = false;

String last_main = "";
String last_secondary = "";
String last_source = "";

const char* TAB_NAMES[] =
{
    "CLOCK",
    "STOPWATCH",
    "TIMER",
    "ALARM"
};

constexpr int BACK_SENTINEL = 100;

bool get_wall_clock_tm(struct tm& info)
{
    const time_t now = time(nullptr);

    // Reject the normal unsynchronized Unix epoch range.
    // Once a future Wi-Fi/NTP or Phone Link service sets system time,
    // this clock begins using it automatically.
    if (now < 1700000000)
        return false;

    localtime_r(&now, &info);

    return
        info.tm_year + 1900 >= 2024;
}

uint32_t stopwatch_elapsed_ms()
{
    if (!g_state.stopwatch_running)
        return g_state.stopwatch_accumulated_ms;

    return
        g_state.stopwatch_accumulated_ms +
        (millis() - stopwatch_started_at);
}

uint32_t timer_remaining_seconds()
{
    if (!g_state.timer_running)
        return g_state.timer_remaining_seconds;

    const uint32_t elapsed =
        (millis() - timer_started_at) /
        1000UL;

    if (elapsed >= timer_run_start_seconds)
        return 0;

    return
        timer_run_start_seconds -
        elapsed;
}

String format_duration(
    uint32_t milliseconds,
    bool tenths
)
{
    const uint32_t total_seconds =
        milliseconds / 1000UL;

    const uint32_t hours =
        total_seconds / 3600UL;

    const uint32_t minutes =
        (total_seconds / 60UL) % 60UL;

    const uint32_t seconds =
        total_seconds % 60UL;

    char buffer[20];

    if (tenths)
    {
        const uint32_t tenth =
            (milliseconds / 100UL) % 10UL;

        snprintf(
            buffer,
            sizeof(buffer),
            "%02lu:%02lu:%02lu.%01lu",
            static_cast<unsigned long>(hours),
            static_cast<unsigned long>(minutes),
            static_cast<unsigned long>(seconds),
            static_cast<unsigned long>(tenth)
        );
    }
    else
    {
        snprintf(
            buffer,
            sizeof(buffer),
            "%02lu:%02lu:%02lu",
            static_cast<unsigned long>(hours),
            static_cast<unsigned long>(minutes),
            static_cast<unsigned long>(seconds)
        );
    }

    return String(buffer);
}

void save_settings()
{
    prefs.begin("clockapp", false);

    prefs.putUChar(
        "alarm_h",
        static_cast<uint8_t>(
            g_state.alarm_hour
        )
    );

    prefs.putUChar(
        "alarm_m",
        static_cast<uint8_t>(
            g_state.alarm_minute
        )
    );

    prefs.putBool(
        "alarm_on",
        g_state.alarm_enabled
    );

    prefs.putUInt(
        "timer_s",
        g_state.timer_duration_seconds
    );

    prefs.end();
}

void load_settings()
{
    prefs.begin("clockapp", true);

    g_state.alarm_hour =
        prefs.getUChar(
            "alarm_h",
            7
        );

    g_state.alarm_minute =
        prefs.getUChar(
            "alarm_m",
            0
        );

    g_state.alarm_enabled =
        prefs.getBool(
            "alarm_on",
            false
        );

    g_state.timer_duration_seconds =
        prefs.getUInt(
            "timer_s",
            300
        );

    prefs.end();

    g_state.alarm_hour =
        constrain(
            g_state.alarm_hour,
            0,
            23
        );

    g_state.alarm_minute =
        constrain(
            g_state.alarm_minute,
            0,
            59
        );

    g_state.timer_duration_seconds =
        constrain(
            g_state.timer_duration_seconds,
            60UL,
            359940UL
        );

    g_state.timer_remaining_seconds =
        g_state.timer_duration_seconds;
}

void invalidate_all()
{
    g_state.full_dirty = true;
    g_state.tabs_dirty = true;
    g_state.controls_dirty = true;
    g_state.dynamic_dirty = true;

    last_main = "";
    last_secondary = "";
    last_source = "";
}

void invalidate_tab_content()
{
    g_state.tabs_dirty = true;
    g_state.controls_dirty = true;
    g_state.dynamic_dirty = true;

    last_main = "";
    last_secondary = "";
    last_source = "";
}

void invalidate_controls()
{
    g_state.controls_dirty = true;
}

void invalidate_dynamic()
{
    g_state.dynamic_dirty = true;
}

void set_visual_alert(
    const char* text,
    arepo::clock_app::Tab tab
)
{
    g_state.visual_alert = true;

    strncpy(
        g_state.visual_alert_text,
        text,
        sizeof(g_state.visual_alert_text) - 1
    );

    g_state.visual_alert_text[
        sizeof(g_state.visual_alert_text) - 1
    ] = '\0';

    g_state.tab = tab;
    g_state.control_selected = 0;

    attention_request = true;

    invalidate_all();
}

int max_selectable_for_tab(
    arepo::clock_app::Tab tab
)
{
    // Each tab gets one extra Arepo shell selection: BACK.
    // TIME therefore has exactly one selectable target: BACK.
    return
        arepo::clock_app::action_count(tab);
}

bool selected_is_back()
{
    return
        g_state.control_selected ==
        arepo::clock_app::action_count(
            g_state.tab
        );
}

arepo::clock_app::ActivateResult
activate_action_index(int index)
{
    using namespace arepo::clock_app;

    const int actions =
        action_count(g_state.tab);

    if (index == actions)
        return ActivateResult::BackRequested;

    if (
        index < 0 ||
        index >= actions
    )
    {
        return ActivateResult::None;
    }

    switch (g_state.tab)
    {
        case Tab::Time:
            break;

        case Tab::Stopwatch:
            if (index == 0)
            {
                if (g_state.stopwatch_running)
                {
                    g_state.stopwatch_accumulated_ms =
                        stopwatch_elapsed_ms();

                    g_state.stopwatch_running =
                        false;
                }
                else
                {
                    stopwatch_started_at =
                        millis();

                    g_state.stopwatch_running =
                        true;
                }
            }
            else
            {
                g_state.stopwatch_running =
                    false;

                g_state.stopwatch_accumulated_ms =
                    0;
            }
            break;

        case Tab::Timer:
            if (index == 0 || index == 2)
            {
                const uint32_t remaining =
                    timer_remaining_seconds();

                int32_t adjusted =
                    static_cast<int32_t>(
                        remaining
                    ) +
                    (
                        index == 0
                        ? -60
                        : +60
                    );

                adjusted =
                    constrain(
                        adjusted,
                        60,
                        359940
                    );

                g_state.timer_duration_seconds =
                    static_cast<uint32_t>(
                        adjusted
                    );

                g_state.timer_remaining_seconds =
                    g_state.timer_duration_seconds;

                if (g_state.timer_running)
                {
                    timer_run_start_seconds =
                        g_state.timer_remaining_seconds;

                    timer_started_at =
                        millis();
                }

                g_state.visual_alert =
                    false;

                g_state.visual_alert_text[0] =
                    '\0';

                save_settings();
            }
            else if (index == 1)
            {
                if (g_state.timer_running)
                {
                    g_state.timer_remaining_seconds =
                        timer_remaining_seconds();

                    g_state.timer_running =
                        false;
                }
                else
                {
                    if (
                        g_state.timer_remaining_seconds ==
                        0
                    )
                    {
                        g_state.timer_remaining_seconds =
                            g_state.timer_duration_seconds;
                    }

                    timer_run_start_seconds =
                        g_state.timer_remaining_seconds;

                    timer_started_at =
                        millis();

                    g_state.timer_running =
                        true;

                    g_state.visual_alert =
                        false;

                    g_state.visual_alert_text[0] =
                        '\0';
                }
            }
            else
            {
                g_state.timer_running =
                    false;

                g_state.timer_remaining_seconds =
                    g_state.timer_duration_seconds;

                g_state.visual_alert =
                    false;

                g_state.visual_alert_text[0] =
                    '\0';
            }
            break;

        case Tab::Alarm:
            if (index == 0)
            {
                g_state.alarm_hour =
                    (g_state.alarm_hour + 1) %
                    24;
            }
            else if (index == 1)
            {
                g_state.alarm_minute += 5;

                if (
                    g_state.alarm_minute >=
                    60
                )
                {
                    g_state.alarm_minute = 0;

                    g_state.alarm_hour =
                        (g_state.alarm_hour + 1) %
                        24;
                }
            }
            else if (index == 2)
            {
                g_state.alarm_enabled =
                    !g_state.alarm_enabled;

                alarm_minute_latched =
                    false;

                if (!g_state.alarm_enabled)
                {
                    g_state.visual_alert =
                        false;

                    g_state.visual_alert_text[0] =
                        '\0';
                }
            }
            else
            {
                if (g_state.visual_alert)
                {
                    g_state.visual_alert =
                        false;

                    g_state.visual_alert_text[0] =
                        '\0';
                }
                else
                {
                    set_visual_alert(
                        "ALARM",
                        Tab::Alarm
                    );
                }
            }

            save_settings();
            break;

        default:
            break;
    }

    invalidate_controls();
    invalidate_dynamic();

    return ActivateResult::None;
}

} // namespace

namespace arepo::clock_app
{

void begin()
{
    g_state = State{};

    load_settings();

    g_state.tab = Tab::Time;
    g_state.control_selected = 0;

    invalidate_all();

    Serial.println(
        "[CLOCK] Runtime + NVS READY"
    );
}

void enter()
{
    g_state.control_selected = 0;
    invalidate_all();

    Serial.println("[CLOCK] Enter");
}

void update()
{
    if (
        millis() -
        last_runtime_update <
        100UL
    )
    {
        return;
    }

    last_runtime_update =
        millis();

    if (g_state.timer_running)
    {
        const uint32_t remaining =
            timer_remaining_seconds();

        if (remaining == 0)
        {
            g_state.timer_running =
                false;

            g_state.timer_remaining_seconds =
                0;

            set_visual_alert(
                "TIMER COMPLETE",
                Tab::Timer
            );
        }
    }

    struct tm info;
    const bool time_valid =
        get_wall_clock_tm(info);

    g_state.wall_clock_valid =
        time_valid;

    bool alarm_matches =
        false;

    if (
        time_valid &&
        g_state.alarm_enabled
    )
    {
        alarm_matches =
            info.tm_hour ==
                g_state.alarm_hour &&
            info.tm_min ==
                g_state.alarm_minute;
    }

    if (!alarm_matches)
    {
        alarm_minute_latched =
            false;
    }
    else if (!alarm_minute_latched)
    {
        alarm_minute_latched =
            true;

        set_visual_alert(
            "ALARM",
            Tab::Alarm
        );
    }

    // The piezo follows both alarm and timer alerts. It is non-blocking and
    // stops immediately when the visual alert is dismissed.
    arepo::sound::set_alarm_active(
        g_state.visual_alert
    );

    // Dirty only when rendered strings actually change.
    const String main_now =
        main_text();

    const String secondary_now =
        secondary_text();

    const String source_now =
        source_text();

    if (
        main_now != last_main ||
        secondary_now != last_secondary ||
        source_now != last_source
    )
    {
        last_main = main_now;
        last_secondary = secondary_now;
        last_source = source_now;

        invalidate_dynamic();
    }
}

const State& state()
{
    return g_state;
}

const char* tab_name(Tab tab)
{
    const int index =
        static_cast<int>(tab);

    if (
        index < 0 ||
        index >=
            static_cast<int>(
                Tab::Count
            )
    )
    {
        return "";
    }

    return TAB_NAMES[index];
}

int action_count(Tab tab)
{
    switch (tab)
    {
        case Tab::Stopwatch:
            return 2;

        case Tab::Timer:
        case Tab::Alarm:
            return 4;

        default:
            return 0;
    }
}


void move_tab_sequential(
    int direction
)
{
    int index =
        static_cast<int>(
            g_state.tab
        );

    const int count =
        static_cast<int>(
            Tab::Count
        );

    index +=
        direction > 0
        ? 1
        : -1;

    // Encoder is sequential: it cycles the top tab strip.
    if (index >= count)
        index = 0;

    if (index < 0)
        index = count - 1;

    g_state.tab =
        static_cast<Tab>(
            index
        );

    // Every tab starts focused on its first lower action.
    g_state.control_selected = 0;

    invalidate_tab_content();
}

void move_control_left()
{
    switch (g_state.tab)
    {
        case Tab::Time:
            // TIME has only the shell BACK target.
            g_state.control_selected = 0;
            break;

        case Tab::Stopwatch:
            // [START] [RESET]
            if (g_state.control_selected == 1)
                g_state.control_selected = 0;
            break;

        case Tab::Timer:
        case Tab::Alarm:
            // 2x2 action grid:
            // 0 1
            // 2 3
            // plus BACK below.
            if (g_state.control_selected == 1)
                g_state.control_selected = 0;
            else if (g_state.control_selected == 3)
                g_state.control_selected = 2;
            break;

        default:
            break;
    }

    invalidate_controls();
}

void move_control_right()
{
    switch (g_state.tab)
    {
        case Tab::Time:
            g_state.control_selected = 0;
            break;

        case Tab::Stopwatch:
            if (g_state.control_selected == 0)
                g_state.control_selected = 1;
            break;

        case Tab::Timer:
        case Tab::Alarm:
            if (g_state.control_selected == 0)
                g_state.control_selected = 1;
            else if (g_state.control_selected == 2)
                g_state.control_selected = 3;
            break;

        default:
            break;
    }

    invalidate_controls();
}

void move_control_up()
{
    const int back_index =
        action_count(
            g_state.tab
        );

    switch (g_state.tab)
    {
        case Tab::Time:
            // Only BACK exists.
            g_state.control_selected = 0;
            break;

        case Tab::Stopwatch:
            // BACK -> nearest upper action: RESET.
            if (g_state.control_selected == back_index)
                g_state.control_selected = 1;
            break;

        case Tab::Timer:
        case Tab::Alarm:
            // lower row -> upper row
            if (g_state.control_selected == 2)
                g_state.control_selected = 0;
            else if (g_state.control_selected == 3)
                g_state.control_selected = 1;
            else if (g_state.control_selected == back_index)
                g_state.control_selected = 3;
            break;

        default:
            break;
    }

    invalidate_controls();
}

void move_control_down()
{
    const int back_index =
        action_count(
            g_state.tab
        );

    switch (g_state.tab)
    {
        case Tab::Time:
            // TIME lower area is BACK.
            g_state.control_selected = 0;
            break;

        case Tab::Stopwatch:
            // Either top action -> BACK.
            if (
                g_state.control_selected == 0 ||
                g_state.control_selected == 1
            )
            {
                g_state.control_selected = back_index;
            }
            break;

        case Tab::Timer:
        case Tab::Alarm:
            // upper row -> lower row
            if (g_state.control_selected == 0)
                g_state.control_selected = 2;
            else if (g_state.control_selected == 1)
                g_state.control_selected = 3;
            else if (
                g_state.control_selected == 2 ||
                g_state.control_selected == 3
            )
            {
                g_state.control_selected = back_index;
            }
            break;

        default:
            break;
    }

    invalidate_controls();
}

void select_tab_direct(
    int index
)
{
    if (
        index < 0 ||
        index >=
            static_cast<int>(
                Tab::Count
            )
    )
    {
        return;
    }

    g_state.tab =
        static_cast<Tab>(index);

    g_state.control_selected = 0;

    invalidate_tab_content();
}

void select_control_direct(
    int index
)
{
    const int max_index =
        max_selectable_for_tab(
            g_state.tab
        );

    if (
        index < 0 ||
        index > max_index
    )
    {
        return;
    }

    g_state.control_selected =
        index;

    invalidate_controls();
}

ActivateResult activate_selected()
{
    return
        activate_action_index(
            g_state.control_selected
        );
}

ActivateResult activate_control_direct(
    int index
)
{
    const int max_index =
        max_selectable_for_tab(
            g_state.tab
        );

    if (
        index < 0 ||
        index > max_index
    )
    {
        return ActivateResult::None;
    }

    g_state.control_selected = index;

    return
        activate_action_index(
            index
        );
}

bool back_selected()
{
    return selected_is_back();
}

String main_text()
{
    switch (g_state.tab)
    {
        case Tab::Time:
        {
            struct tm info;

            if (!get_wall_clock_tm(info))
                return "--:--:--";

            char buffer[10];

            strftime(
                buffer,
                sizeof(buffer),
                "%H:%M:%S",
                &info
            );

            return String(buffer);
        }

        case Tab::Stopwatch:
            return
                format_duration(
                    stopwatch_elapsed_ms(),
                    true
                );

        case Tab::Timer:
            return
                format_duration(
                    timer_remaining_seconds() *
                        1000UL,
                    false
                );

        case Tab::Alarm:
        {
            char buffer[8];

            snprintf(
                buffer,
                sizeof(buffer),
                "%02d:%02d",
                g_state.alarm_hour,
                g_state.alarm_minute
            );

            return String(buffer);
        }

        default:
            return "";
    }
}

String secondary_text()
{
    switch (g_state.tab)
    {
        case Tab::Time:
        {
            struct tm info;

            if (!get_wall_clock_tm(info))
                return "TIME SOURCE NOT AVAILABLE";

            static const char* weekdays[] =
            {
                "SUNDAY",
                "MONDAY",
                "TUESDAY",
                "WEDNESDAY",
                "THURSDAY",
                "FRIDAY",
                "SATURDAY"
            };

            char date_buffer[16];

            strftime(
                date_buffer,
                sizeof(date_buffer),
                "%d/%m/%Y",
                &info
            );

            return
                String(
                    weekdays[
                        constrain(
                            info.tm_wday,
                            0,
                            6
                        )
                    ]
                ) +
                " | " +
                date_buffer;
        }

        case Tab::Stopwatch:
            if (g_state.stopwatch_running)
                return "RUNNING";

            return
                stopwatch_elapsed_ms() > 0
                ? "PAUSED"
                : "READY";

        case Tab::Timer:
            if (
                g_state.visual_alert &&
                strcmp(
                    g_state.visual_alert_text,
                    "TIMER COMPLETE"
                ) == 0
            )
            {
                return "TIME COMPLETE";
            }

            return
                g_state.timer_running
                ? "COUNTING DOWN"
                : "READY";

        case Tab::Alarm:
            if (
                g_state.visual_alert &&
                strcmp(
                    g_state.visual_alert_text,
                    "ALARM"
                ) == 0
            )
            {
                return "ALARM - DISMISS";
            }

            return
                g_state.alarm_enabled
                ? "ARMED"
                : "DISABLED";

        default:
            return "";
    }
}

String source_text()
{
    switch (g_state.tab)
    {
        case Tab::Time:
            return
                g_state.wall_clock_valid
                ? "SYSTEM CLOCK"
                : "WAITING FOR WI-FI / PHONE TIME";

        case Tab::Stopwatch:
            return "START / PAUSE / RESET";

        case Tab::Timer:
            return "RANGE 1 MIN TO 99H 59MIN";

        case Tab::Alarm:
            return
                g_state.alarm_enabled
                ? "VISUAL ALARM ENABLED"
                : "ENABLE WHEN READY";

        default:
            return "";
    }
}

uint16_t suggested_main_color()
{
    // Color values are RGB565 and intentionally service-level hints only.
    constexpr uint16_t WHITE = 0xFFFF;
    constexpr uint16_t GREEN = 0x07E0;
    constexpr uint16_t RED = 0xF800;

    switch (g_state.tab)
    {
        case Tab::Time:
            return
                g_state.wall_clock_valid
                ? GREEN
                : WHITE;

        case Tab::Stopwatch:
            return
                g_state.stopwatch_running
                ? GREEN
                : WHITE;

        case Tab::Timer:
            if (
                g_state.visual_alert &&
                strcmp(
                    g_state.visual_alert_text,
                    "TIMER COMPLETE"
                ) == 0
            )
            {
                return RED;
            }

            return
                g_state.timer_running
                ? GREEN
                : WHITE;

        case Tab::Alarm:
            if (g_state.visual_alert)
                return RED;

            return
                g_state.alarm_enabled
                ? GREEN
                : WHITE;

        default:
            return WHITE;
    }
}

uint8_t suggested_main_scale()
{
    switch (g_state.tab)
    {
        case Tab::Time:
            return 6;

        case Tab::Stopwatch:
            return 4;

        case Tab::Timer:
            return 5;

        case Tab::Alarm:
            return 7;

        default:
            return 4;
    }
}

bool consume_attention_request()
{
    const bool value =
        attention_request;

    attention_request =
        false;

    return value;
}

void clear_full_dirty()
{
    g_state.full_dirty = false;
}

void clear_tabs_dirty()
{
    g_state.tabs_dirty = false;
}

void clear_controls_dirty()
{
    g_state.controls_dirty = false;
}

void clear_dynamic_dirty()
{
    g_state.dynamic_dirty = false;
}

} // namespace arepo::clock_app
