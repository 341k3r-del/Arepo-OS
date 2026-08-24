#include "arepo_events.h"

#include <Arduino.h>

namespace
{

constexpr size_t QUEUE_CAPACITY = 24;

arepo::events::Event queue_buffer[QUEUE_CAPACITY];

size_t queue_head = 0;
size_t queue_tail = 0;
size_t queue_count = 0;

uint32_t queue_dropped = 0;

// Previous states used only for edge detection.
// The input driver itself remains the source of physical state.
bool previous_encoder_button = false;
uint32_t encoder_press_started_ms = 0;
bool encoder_long_emitted = false;
bool previous_joystick_button = false;

bool previous_touch_pressed = false;

// Joystick navigation follows the same policy already validated in R5.1.
bool joystick_latched = false;
uint32_t joystick_last_event_ms = 0;

constexpr int JOY_NAV_THRESHOLD = 550;
constexpr int JOY_NAV_RELEASE = 250;
constexpr uint32_t JOY_NAV_REPEAT_MS = 220;
constexpr uint32_t ENCODER_LONG_PRESS_MS = 800UL;

void push_event(
    arepo::events::Type type,
    int16_t x = -1,
    int16_t y = -1
)
{
    if (type == arepo::events::Type::None)
        return;

    if (queue_count >= QUEUE_CAPACITY)
    {
        ++queue_dropped;
        return;
    }

    auto& e = queue_buffer[queue_tail];

    e.type = type;
    e.x = x;
    e.y = y;
    e.timestamp_ms = millis();

    queue_tail =
        (queue_tail + 1) % QUEUE_CAPACITY;

    ++queue_count;
}

void capture_encoder(
    const arepo::input::InputState& input
)
{
    if (input.encoder.last_step > 0)
    {
        push_event(
            arepo::events::Type::EncoderNext
        );
    }
    else if (input.encoder.last_step < 0)
    {
        push_event(
            arepo::events::Type::EncoderPrevious
        );
    }

    const bool pressed =
        input.encoder.button_pressed;

    const uint32_t now =
        millis();

    if (
        pressed &&
        !previous_encoder_button
    )
    {
        encoder_press_started_ms =
            now;

        encoder_long_emitted =
            false;
    }

    if (
        pressed &&
        previous_encoder_button &&
        !encoder_long_emitted &&
        now - encoder_press_started_ms >=
            ENCODER_LONG_PRESS_MS
    )
    {
        encoder_long_emitted =
            true;

        push_event(
            arepo::events::Type::EncoderLongPress
        );
    }

    if (
        !pressed &&
        previous_encoder_button
    )
    {
        if (!encoder_long_emitted)
        {
            push_event(
                arepo::events::Type::EncoderPress
            );
        }

        encoder_press_started_ms = 0;
        encoder_long_emitted = false;
    }

    previous_encoder_button = pressed;
}

void capture_joystick(
    const arepo::input::InputState& input
)
{
    const int x =
        input.joystick.logical_x;

    const int y =
        input.joystick.logical_y;

    const int strongest =
        max(abs(x), abs(y));

    const uint32_t now = millis();

    if (strongest < JOY_NAV_RELEASE)
    {
        joystick_latched = false;
    }
    else if (
        strongest >= JOY_NAV_THRESHOLD &&
        (
            !joystick_latched ||
            now - joystick_last_event_ms >=
                JOY_NAV_REPEAT_MS
        )
    )
    {
        joystick_latched = true;
        joystick_last_event_ms = now;

        if (abs(x) > abs(y))
        {
            push_event(
                x > 0
                    ? arepo::events::Type::JoystickRight
                    : arepo::events::Type::JoystickLeft
            );
        }
        else
        {
            // Golden baseline convention:
            // +Y logical = UP
            push_event(
                y > 0
                    ? arepo::events::Type::JoystickUp
                    : arepo::events::Type::JoystickDown
            );
        }
    }

    const bool pressed =
        input.joystick.button_pressed;

    if (pressed && !previous_joystick_button)
    {
        push_event(
            arepo::events::Type::JoystickPress
        );
    }

    previous_joystick_button = pressed;
}

void capture_touch(
    const arepo::input::InputState& input
)
{
    // The input layer already performs 35 ms confirmation and
    // 5-sample stabilization. Emit only confirmed contacts.
    if (
        input.touch.confirmed &&
        !previous_touch_pressed
    )
    {
        push_event(
            arepo::events::Type::TouchPress,
            input.touch.x,
            input.touch.y
        );
    }

    previous_touch_pressed =
        input.touch.confirmed;

    if (!input.touch.pressed)
        previous_touch_pressed = false;
}

} // namespace

namespace arepo::events
{

void begin()
{
    queue_head = 0;
    queue_tail = 0;
    queue_count = 0;
    queue_dropped = 0;

    previous_encoder_button = false;
    encoder_press_started_ms = 0;
    encoder_long_emitted = false;
    previous_joystick_button = false;
    previous_touch_pressed = false;

    joystick_latched = false;
    joystick_last_event_ms = 0;

    Serial.println("[EVENTS] Fixed ring queue READY");
}

void capture_input(
    const arepo::input::InputState& input
)
{
    capture_encoder(input);
    capture_joystick(input);
    capture_touch(input);
}

bool pop(Event& event)
{
    if (queue_count == 0)
        return false;

    event = queue_buffer[queue_head];

    queue_head =
        (queue_head + 1) % QUEUE_CAPACITY;

    --queue_count;

    return true;
}

size_t pending_count()
{
    return queue_count;
}

uint32_t dropped_count()
{
    return queue_dropped;
}

} // namespace arepo::events
