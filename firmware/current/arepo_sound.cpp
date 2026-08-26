#include "arepo_sound.h"

#include <Preferences.h>

#include "arepo_board.h"

namespace
{

struct ToneStep
{
    uint16_t frequency;
    uint16_t on_ms;
    uint16_t gap_ms;
};

constexpr ToneStep STARTUP_STEPS[] =
{
    {880, 45, 25},
    {1320, 55, 25},
    {1760, 75, 0}
};

constexpr ToneStep NAVIGATE_STEPS[] =
{
    {1500, 18, 0}
};

constexpr ToneStep CONFIRM_STEPS[] =
{
    {1100, 35, 22},
    {1750, 55, 0}
};

constexpr ToneStep BACK_STEPS[] =
{
    {1050, 35, 20},
    {700, 55, 0}
};

constexpr ToneStep ERROR_STEPS[] =
{
    {330, 110, 45},
    {260, 170, 0}
};

constexpr ToneStep ALARM_STEPS[] =
{
    {1900, 220, 120},
    {1900, 220, 120},
    {2300, 260, 700}
};

arepo::sound::State g_state;
Preferences prefs;

const ToneStep* active_steps = nullptr;
size_t active_step_count = 0;
size_t active_step_index = 0;
bool tone_phase = false;
uint32_t phase_deadline_ms = 0;

void silence_pin()
{
    if (g_state.initialized)
        ledcWriteTone(arepo::board::PIEZO, 0);
}

void select_pattern(
    arepo::sound::Pattern pattern,
    const ToneStep* steps,
    size_t count
)
{
    if (!g_state.initialized)
        return;

    const bool allowed =
        pattern == arepo::sound::Pattern::Alarm
            ? g_state.alarm_enabled
            : g_state.enabled;

    if (!allowed)
        return;

    if (
        g_state.alarm_active &&
        pattern != arepo::sound::Pattern::Alarm
    )
    {
        return;
    }

    silence_pin();

    g_state.pattern = pattern;
    g_state.playing = true;
    active_steps = steps;
    active_step_count = count;
    active_step_index = 0;
    tone_phase = false;
    phase_deadline_ms = 0;
    ++g_state.generation;
}

void start_current_tone()
{
    if (
        active_steps == nullptr ||
        active_step_index >= active_step_count
    )
    {
        return;
    }

    const ToneStep& step =
        active_steps[active_step_index];

    ledcWriteTone(
        arepo::board::PIEZO,
        step.frequency
    );

    tone_phase = true;
    phase_deadline_ms = millis() + step.on_ms;
}

void persist_enabled()
{
    prefs.begin("arepo_sound", false);
    prefs.putBool("enabled", g_state.enabled);
    prefs.putBool("alarm", g_state.alarm_enabled);
    prefs.end();
}

} // namespace

namespace arepo::sound
{

void begin()
{
    g_state = State{};

    prefs.begin("arepo_sound", true);
    g_state.enabled = prefs.getBool("enabled", true);
    g_state.alarm_enabled = prefs.getBool("alarm", true);
    prefs.end();

    g_state.initialized = ledcAttach(
        arepo::board::PIEZO,
        2000,
        10
    );

    silence_pin();

    Serial.printf(
        "[SOUND] Piezo GPIO%d %s, feedback %s.\n",
        arepo::board::PIEZO,
        g_state.initialized ? "READY" : "FAILED",
        g_state.enabled ? "ON" : "OFF"
    );
}

void update()
{
    if (!g_state.initialized)
        return;

    if (g_state.alarm_active && g_state.pattern != Pattern::Alarm)
    {
        select_pattern(
            Pattern::Alarm,
            ALARM_STEPS,
            sizeof(ALARM_STEPS) /
                sizeof(ALARM_STEPS[0])
        );
    }

    if (!g_state.playing)
        return;

    const uint32_t now = millis();

    if (phase_deadline_ms == 0)
    {
        start_current_tone();
        return;
    }

    if (static_cast<int32_t>(now - phase_deadline_ms) < 0)
        return;

    const ToneStep& step = active_steps[active_step_index];

    if (tone_phase)
    {
        silence_pin();
        tone_phase = false;

        if (step.gap_ms > 0)
        {
            phase_deadline_ms = now + step.gap_ms;
            return;
        }
    }

    ++active_step_index;

    if (active_step_index >= active_step_count)
    {
        if (g_state.pattern == Pattern::Alarm && g_state.alarm_active)
        {
            active_step_index = 0;
            phase_deadline_ms = 0;
            return;
        }

        stop();
        return;
    }

    phase_deadline_ms = 0;
}

const State& state()
{
    return g_state;
}

void set_enabled(bool enabled)
{
    if (g_state.enabled == enabled)
        return;

    g_state.enabled = enabled;
    persist_enabled();

    if (!enabled && g_state.pattern != Pattern::Alarm)
        stop();

    ++g_state.generation;
}

void set_alarm_enabled(bool enabled)
{
    if (g_state.alarm_enabled == enabled)
        return;

    g_state.alarm_enabled = enabled;
    persist_enabled();

    if (!enabled && g_state.pattern == Pattern::Alarm)
        stop();

    ++g_state.generation;
}

void set_alarm_active(bool active)
{
    if (g_state.alarm_active == active)
        return;

    g_state.alarm_active = active;

    if (!active && g_state.pattern == Pattern::Alarm)
        stop();

    ++g_state.generation;
}

void startup()
{
    select_pattern(
        Pattern::Startup,
        STARTUP_STEPS,
        sizeof(STARTUP_STEPS) /
            sizeof(STARTUP_STEPS[0])
    );
}

void navigate()
{
    select_pattern(
        Pattern::Navigate,
        NAVIGATE_STEPS,
        sizeof(NAVIGATE_STEPS) /
            sizeof(NAVIGATE_STEPS[0])
    );
}

void confirm()
{
    select_pattern(
        Pattern::Confirm,
        CONFIRM_STEPS,
        sizeof(CONFIRM_STEPS) /
            sizeof(CONFIRM_STEPS[0])
    );
}

void back()
{
    select_pattern(
        Pattern::Back,
        BACK_STEPS,
        sizeof(BACK_STEPS) /
            sizeof(BACK_STEPS[0])
    );
}

void error()
{
    select_pattern(
        Pattern::Error,
        ERROR_STEPS,
        sizeof(ERROR_STEPS) /
            sizeof(ERROR_STEPS[0])
    );
}

void test_alarm()
{
    if (g_state.alarm_active)
        return;

    select_pattern(
        Pattern::Alarm,
        ALARM_STEPS,
        sizeof(ALARM_STEPS) /
            sizeof(ALARM_STEPS[0])
    );
}

void stop()
{
    silence_pin();
    g_state.playing = false;
    g_state.pattern = Pattern::None;
    active_steps = nullptr;
    active_step_count = 0;
    active_step_index = 0;
    tone_phase = false;
    phase_deadline_ms = 0;
    ++g_state.generation;
}

} // namespace arepo::sound
