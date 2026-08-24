#pragma once
#include <Arduino.h>

namespace arepo::ir
{

enum class RemoteProfile : uint8_t
{
    Samsung = 0,
    Multilaser,
    Sky,
    HBuster,
    LgAc,
    Custom,
    Count
};

enum class SamsungCommand : uint8_t
{
    Power = 0,
    VolumeUp,
    Mute,
    ChannelUp,
    VolumeDown,
    Up,
    ChannelDown,
    Left,
    Ok,
    Right,
    Back,
    Down,
    Menu,
    Count
};

enum class LgAcAction : uint8_t
{
    Power = 0,
    Mode,
    Fan,
    TempDown,
    TempUp,
    Jet,
    SwingV,
    SwingH,
    Light,
    Count
};

enum class LgAcMode : uint8_t
{
    Cool = 0,
    Dry = 1,
    Fan = 2,
    Auto = 3
};

struct LgAcState
{
    bool power = false;
    uint8_t temperature = 24;
    LgAcMode mode = LgAcMode::Cool;
    uint8_t fan = 5;
    bool swing_v = false;
    bool swing_h = false;
    bool light = true;
    LgAcAction last_action = LgAcAction::Power;
    uint32_t tx_count = 0;
    uint32_t last_tx_ms = 0;
};

struct ButtonMeta
{
    const char* label;
    int8_t row;
    int8_t col;
    bool tx_ready;
};

struct State
{
    bool ready = false;
    uint32_t tx_count = 0;
    uint32_t last_tx_ms = 0;
    SamsungCommand last_command = SamsungCommand::Power;
    const char* last_label = "-";
    bool last_send_ok = false;
};

struct ReceiverState
{
    bool initialized = false;
    bool listening = false;
    bool has_signal = false;
    bool repeat = false;
    bool overflow = false;
    bool capture_available = false;
    bool last_replay_ok = false;
    bool captured_as_raw = false;
    uint32_t count = 0;
    uint32_t replay_count = 0;
    uint32_t generation = 0;
    uint32_t last_rx_ms = 0;
    uint16_t address = 0;
    uint16_t command = 0;
    uint16_t bits = 0;
    uint16_t raw_length = 0;
    uint64_t raw_data = 0;
    char protocol[20] = "---";
};

bool begin();
void update();
void set_receiver_enabled(bool enabled);
void clear_receiver();
bool replay_captured();
bool begin_learning(RemoteProfile profile, int action);
void cancel_learning();
bool save_learning(RemoteProfile profile, int action);
bool clear_learned(RemoteProfile profile, int action);
bool action_learned(RemoteProfile profile, int action);
constexpr int CUSTOM_ACTION_COUNT = 12;
const char* custom_action_label(int action);
bool rename_custom_action(int action, const char* name);
const ReceiverState& receiver_state();

// Physically validated legacy APIs.
bool send_samsung(SamsungCommand command);
bool send_command(RemoteProfile profile, SamsungCommand command);

// Generic profile-aware UI/sender API.
int action_count(RemoteProfile profile);
bool action_meta(RemoteProfile profile, int action, ButtonMeta& out);
bool action_ready(RemoteProfile profile, int action);
bool send_action(RemoteProfile profile, int action);

bool profile_ready(RemoteProfile profile);
const char* profile_label(RemoteProfile profile);

// LG A/C AKB75215401 family candidate (LG2 / 28-bit).
bool lg_ac_apply_action(LgAcAction action);
const LgAcState& lg_ac_state();
const char* lg_ac_action_label(LgAcAction action);
const char* lg_ac_mode_label(LgAcMode mode);
const char* lg_ac_fan_label(uint8_t fan);

// Backward-compatible IR5 API.
void send_samsung_power();

const char* command_label(SamsungCommand command);
uint8_t command_code(SamsungCommand command);
const State& state();

} // namespace arepo::ir
