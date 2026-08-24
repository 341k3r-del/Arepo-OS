#include "arepo_ir.h"
#include "arepo_board.h"
#include "arepo_storage.h"
#include <SD.h>
#include <FS.h>

// Validated external IR emitter: GPIO1.
// Keep IRremote's feedback LED disabled.
#define IR_SEND_PIN 1
#define NO_LED_SEND_FEEDBACK_CODE
#include <IRremote.hpp>

static_assert(
    IR_SEND_PIN == arepo::board::IR_TX,
    "IR_SEND_PIN must match arepo::board::IR_TX (GPIO1)"
);
static_assert(
    arepo::board::IR_RX != arepo::board::IR_TX,
    "IR RX and TX pins must be different"
);

namespace
{
arepo::ir::State g_state;
arepo::ir::ReceiverState g_receiver;
IRData g_captured_data{};
uint8_t g_captured_raw[RAW_BUFFER_LENGTH] = {0};
uint16_t g_captured_raw_length = 0;

bool g_learning_storage_ready = false;
bool g_learned_cache[6][32] = {{false}};
char g_custom_labels[arepo::ir::CUSTOM_ACTION_COUNT][13] = {{0}};

constexpr uint32_t LEARN_MAGIC = 0x41524952UL;
constexpr uint16_t LEARN_VERSION = 1;

struct LearnedHeader
{
    uint32_t magic;
    uint16_t version;
    uint8_t profile;
    uint8_t action;
    uint16_t protocol;
    uint16_t address;
    uint16_t command;
    uint16_t extra;
    uint16_t bits;
    uint16_t raw_length;
    uint8_t raw_mode;
    uint8_t flags;
    uint64_t raw_data;
};

void learned_path(char* out, size_t size, arepo::ir::RemoteProfile profile, int action)
{
    snprintf(out, size, "/MiniOS/IR/P%u_A%02d.BIN", static_cast<unsigned>(profile), action);
}
void custom_name_path(char* out, size_t size, int action)
{
    snprintf(out, size, "/MiniOS/IR/P5_A%02d.TXT", action);
}

void refresh_learned_cache()
{
    memset(g_learned_cache, 0, sizeof(g_learned_cache));
    if (!arepo::storage::ready())
        return;

    char path[24];
    for (int profile = 0; profile < 6; ++profile)
    {
        for (int action = 0; action < 32; ++action)
        {
            learned_path(path, sizeof(path), static_cast<arepo::ir::RemoteProfile>(profile), action);
            g_learned_cache[profile][action] = SD.exists(path);
        }
    }
}

void load_custom_labels()
{
    for (int i = 0; i < arepo::ir::CUSTOM_ACTION_COUNT; ++i)
    {
        snprintf(g_custom_labels[i], sizeof(g_custom_labels[i]), "BOTAO %d", i + 1);
        if (!arepo::storage::ready()) continue;
        char path[24];
        custom_name_path(path, sizeof(path), i);
        File file = SD.open(path, FILE_READ);
        if (!file) continue;
        String value = file.readStringUntil('\n');
        file.close();
        value.trim();
        value.toUpperCase();
        if (value.length() > 0)
            snprintf(g_custom_labels[i], sizeof(g_custom_labels[i]), "%s", value.substring(0, 12).c_str());
    }
}

constexpr uint8_t SAMSUNG_ADDRESS = 0x07;

struct CommandDef
{
    arepo::ir::SamsungCommand command;
    uint8_t code;
    const char* label;
};

constexpr CommandDef COMMANDS[] =
{
    { arepo::ir::SamsungCommand::Power,       0x02, "POWER" },
    { arepo::ir::SamsungCommand::VolumeUp,    0x07, "VOL+" },
    { arepo::ir::SamsungCommand::Mute,        0x0F, "MUTE" },
    { arepo::ir::SamsungCommand::ChannelUp,   0x12, "CH+" },
    { arepo::ir::SamsungCommand::VolumeDown,  0x0B, "VOL-" },
    { arepo::ir::SamsungCommand::Up,          0x60, "UP" },
    { arepo::ir::SamsungCommand::ChannelDown, 0x10, "CH-" },
    { arepo::ir::SamsungCommand::Left,        0x65, "LEFT" },
    { arepo::ir::SamsungCommand::Ok,          0x68, "OK" },
    { arepo::ir::SamsungCommand::Right,       0x62, "RIGHT" },
    { arepo::ir::SamsungCommand::Back,        0x58, "BACK" },
    { arepo::ir::SamsungCommand::Down,        0x61, "DOWN" },
    { arepo::ir::SamsungCommand::Menu,        0x1A, "MENU" },
};

static_assert(
    sizeof(COMMANDS) / sizeof(COMMANDS[0]) ==
    static_cast<size_t>(
        arepo::ir::SamsungCommand::Count
    ),
    "Samsung command table must match UI"
);

const CommandDef* find_command(
    arepo::ir::SamsungCommand command
)
{
    for (const auto& item : COMMANDS)
    {
        if (item.command == command)
            return &item;
    }

    return nullptr;
}

// ------------------------------------------------------------------
// Multilaser TL032 candidate profile
//
// Evidence chain:
// - TL032 has been reported to work with the Caixun IR profile.
// - This command set is decoded from the Caixun_2085 xm_1_1131
//   Mi Remote database entry.
// - The frames decode as Extended NEC: address 0x7F00 and an
//   8-bit command with inverted command parity.
//
// This table is intentionally separate from the physically validated
// Samsung table above.
// ------------------------------------------------------------------

constexpr uint16_t MULTILASER_TL032_CAIXUN_ADDRESS =
    0x7F00;

constexpr CommandDef MULTILASER_COMMANDS[] =
{
    { arepo::ir::SamsungCommand::Power,       0x15, "POWER" },
    { arepo::ir::SamsungCommand::VolumeUp,    0x1B, "VOL+" },
    { arepo::ir::SamsungCommand::Mute,        0x16, "MUTE" },
    { arepo::ir::SamsungCommand::ChannelUp,   0x19, "CH+" },
    { arepo::ir::SamsungCommand::VolumeDown,  0x1A, "VOL-" },
    { arepo::ir::SamsungCommand::Up,          0x0C, "UP" },
    { arepo::ir::SamsungCommand::ChannelDown, 0x18, "CH-" },
    { arepo::ir::SamsungCommand::Left,        0x0F, "LEFT" },
    { arepo::ir::SamsungCommand::Ok,          0x10, "OK" },
    { arepo::ir::SamsungCommand::Right,       0x0E, "RIGHT" },
    { arepo::ir::SamsungCommand::Back,        0x13, "BACK" },
    { arepo::ir::SamsungCommand::Down,        0x0D, "DOWN" },
    { arepo::ir::SamsungCommand::Menu,        0x11, "MENU" },
};

static_assert(
    sizeof(MULTILASER_COMMANDS) /
        sizeof(MULTILASER_COMMANDS[0]) ==
    static_cast<size_t>(
        arepo::ir::SamsungCommand::Count
    ),
    "Multilaser TL032 command table must match UI"
);

const CommandDef* find_multilaser_command(
    arepo::ir::SamsungCommand command
)
{
    for (const auto& item : MULTILASER_COMMANDS)
    {
        if (item.command == command)
            return &item;
    }

    return nullptr;
}

// ------------------------------------------------------------------
// LG A/C AKB75215401 family candidate.
//
// LG officially lists AKB76038401 as a replacement for both
// AKB75215401 and AKB75215403. The latter is documented as LG2,
// 28-bit. We implement that state format directly using Arduino-IRremote
// raw timings so no second IR library is introduced.
//
// LG2 timings and state constants are from IRremoteESP8266's documented
// LG implementation.
// ------------------------------------------------------------------

arepo::ir::LgAcState g_lg_ac;

constexpr uint16_t LG2_HDR_MARK = 3200;
constexpr uint16_t LG2_HDR_SPACE = 9900;
constexpr uint16_t LG2_BIT_MARK = 480;
constexpr uint16_t LG2_ONE_SPACE = 1600;
constexpr uint16_t LG2_ZERO_SPACE = 550;
constexpr uint8_t LG2_FREQUENCY_KHZ = 38;

constexpr uint32_t LG_AC_SIGNATURE = 0x8800000;
constexpr uint32_t LG_AC_OFF = 0x88C0051;
constexpr uint32_t LG_AC_LIGHT_TOGGLE = 0x88C00A6;
constexpr uint32_t LG_AC_SWING_V_ON = 0x8813149;
constexpr uint32_t LG_AC_SWING_V_OFF = 0x881315A;
constexpr uint32_t LG_AC_SWING_H_ON = 0x881316B;
constexpr uint32_t LG_AC_SWING_H_OFF = 0x881317C;

constexpr uint8_t LG_AC_TEMP_MIN = 16;
constexpr uint8_t LG_AC_TEMP_MAX = 30;
constexpr uint8_t LG_AC_TEMP_ADJUST = 15;

constexpr uint8_t LG_FAN_LOW = 1;
constexpr uint8_t LG_FAN_MEDIUM = 2;
constexpr uint8_t LG_FAN_MAX = 4;
constexpr uint8_t LG_FAN_AUTO = 5;

uint8_t lg_checksum(
    uint32_t state_without_checksum
)
{
    uint32_t value =
        state_without_checksum >> 4;

    uint8_t sum = 0;

    // Reference implementation sums four nibbles.
    for (uint8_t i = 0; i < 4; ++i)
    {
        sum +=
            static_cast<uint8_t>(
                value & 0x0F
            );

        value >>= 4;
    }

    return sum & 0x0F;
}

uint32_t lg_normal_state_code()
{
    const uint8_t temp_field =
        static_cast<uint8_t>(
            constrain(
                g_lg_ac.temperature,
                LG_AC_TEMP_MIN,
                LG_AC_TEMP_MAX
            ) -
            LG_AC_TEMP_ADJUST
        );

    const uint32_t body =
        LG_AC_SIGNATURE |
        (
            static_cast<uint32_t>(
                g_lg_ac.mode
            ) << 12
        ) |
        (
            static_cast<uint32_t>(
                temp_field
            ) << 8
        ) |
        (
            static_cast<uint32_t>(
                g_lg_ac.fan & 0x0F
            ) << 4
        );

    return
        body |
        lg_checksum(body);
}

void send_lg2_raw(
    uint32_t code
)
{
    // 2 header entries + 28*(mark+space) + final mark = 59 entries.
    uint16_t raw[59];
    uint_fast8_t index = 0;

    raw[index++] = LG2_HDR_MARK;
    raw[index++] = LG2_HDR_SPACE;

    for (int bit = 27; bit >= 0; --bit)
    {
        raw[index++] = LG2_BIT_MARK;

        raw[index++] =
            (
                code &
                (static_cast<uint32_t>(1) << bit)
            )
            ? LG2_ONE_SPACE
            : LG2_ZERO_SPACE;
    }

    raw[index++] = LG2_BIT_MARK;

    IrSender.sendRaw(
        raw,
        index,
        LG2_FREQUENCY_KHZ
    );
}

void register_lg_tx(
    arepo::ir::LgAcAction action
)
{
    g_lg_ac.last_action = action;
    ++g_lg_ac.tx_count;
    g_lg_ac.last_tx_ms = millis();
}

void send_lg_normal(
    arepo::ir::LgAcAction action
)
{
    const uint32_t code =
        lg_normal_state_code();

    send_lg2_raw(code);
    register_lg_tx(action);

    Serial.printf(
        "[IR] LG AC LG2 state=0x%07lX power=%d temp=%u mode=%u fan=%u GPIO%d #%lu\n",
        static_cast<unsigned long>(code),
        g_lg_ac.power ? 1 : 0,
        g_lg_ac.temperature,
        static_cast<unsigned>(
            g_lg_ac.mode
        ),
        g_lg_ac.fan,
        IR_SEND_PIN,
        static_cast<unsigned long>(
            g_lg_ac.tx_count
        )
    );
}

void send_lg_special(
    uint32_t code,
    arepo::ir::LgAcAction action
)
{
    send_lg2_raw(code);
    register_lg_tx(action);

    Serial.printf(
        "[IR] LG AC LG2 special=0x%07lX action=%u GPIO%d #%lu\n",
        static_cast<unsigned long>(code),
        static_cast<unsigned>(action),
        IR_SEND_PIN,
        static_cast<unsigned long>(
            g_lg_ac.tx_count
        )
    );
}


static const uint16_t SKY_ON[] = { 6050, 1150, 1250, 1150, 650, 500, 1250, 550, 650, 550, 650, 550, 650, 550, 1250, 1150, 1250, 550, 600 };
static const uint16_t SKY_OFF[] = { 6000, 1150, 1250, 1150, 650, 550, 1250, 500, 650, 550, 650, 550, 650, 1150, 1250, 1150, 1250, 1150, 600 };
static const uint16_t SKY_GUIDE[] = { 6050, 1150, 1250, 1100, 700, 500, 650, 550, 1250, 550, 1250, 550, 650, 550, 650, 550, 650, 550, 600 };
static const uint16_t SKY_MENU[] = { 6050, 1150, 1250, 1100, 650, 550, 650, 550, 1250, 550, 650, 550, 650, 550, 1250, 550, 1200, 600, 600 };
static const uint16_t SKY_LIST[] = { 6050, 1100, 1250, 1150, 650, 550, 650, 550, 1250, 550, 1250, 550, 1200, 600, 600, 550, 1250, 550, 650 };
static const uint16_t SKY_RED[] = { 6000, 1150, 1250, 1150, 650, 550, 650, 1150, 650, 500, 650, 550, 650, 1150, 1250, 550, 650, 550, 650 };
static const uint16_t SKY_EXIT[] = { 6050, 1150, 1250, 1150, 650, 500, 650, 550, 1250, 550, 650, 1150, 1250, 550, 1250, 1150, 1200, 1150, 650 };
static const uint16_t SKY_UP[] = { 6000, 1150, 1250, 1150, 650, 550, 650, 550, 1250, 550, 650, 550, 600, 1150, 1250, 550, 1250, 1150, 650 };
static const uint16_t SKY_DOWN[] = { 6050, 1150, 1250, 1150, 650, 500, 650, 550, 1250, 550, 650, 550, 1250, 550, 1250, 1150, 650, 550, 600 };
static const uint16_t SKY_LEFT[] = { 6050, 1100, 1300, 1100, 650, 550, 650, 550, 1250, 550, 650, 550, 1250, 1150, 1200, 1150, 650, 1150, 650 };
static const uint16_t SKY_RIGHT[] = { 6050, 1100, 1250, 1150, 650, 550, 650, 550, 1250, 550, 650, 1150, 650, 550, 1200, 1150, 650, 1150, 650 };
static const uint16_t SKY_OK[] = { 6050, 1100, 1250, 1150, 650, 550, 650, 550, 1250, 550, 650, 1150, 650, 1150, 1200, 1150, 1250, 550, 650 };
static const uint16_t SKY_BACK[] = { 6050, 1150, 1250, 1150, 650, 500, 700, 500, 1250, 550, 650, 1150, 1250, 1150, 650, 550, 650, 550, 600 };
static const uint16_t SKY_INFO[] = { 6050, 1100, 1250, 1150, 650, 550, 650, 550, 1250, 550, 1250, 1150, 1200, 550, 650, 1150, 650, 1150, 650 };
static const uint16_t SKY_CH_UP[] = { 6050, 1150, 1250, 1100, 650, 550, 650, 550, 650, 550, 1250, 1150, 650, 1150, 1250, 550, 1200, 550, 650 };
static const uint16_t SKY_CH_DOWN[] = { 6050, 1150, 1250, 1150, 650, 500, 650, 550, 650, 550, 1250, 1150, 1250, 550, 1250, 550, 1250, 1150, 600 };
static const uint16_t SKY_1[] = { 6050, 1100, 1250, 1150, 650, 550, 650, 550, 650, 550, 650, 550, 650, 1150, 600, 550, 650, 1150, 650 };
static const uint16_t SKY_2[] = { 6050, 1150, 1250, 1150, 650, 550, 650, 500, 650, 550, 650, 550, 1250, 550, 650, 550, 1250, 550, 650 };
static const uint16_t SKY_3[] = { 6000, 1150, 1250, 1150, 650, 550, 650, 550, 650, 500, 650, 550, 1250, 1150, 650, 550, 1250, 1150, 650 };
static const uint16_t SKY_4[] = { 6000, 1150, 1250, 1150, 650, 550, 650, 550, 650, 550, 650, 1100, 650, 550, 650, 550, 1250, 1150, 650 };
static const uint16_t SKY_5[] = { 6050, 1150, 1250, 1150, 650, 550, 650, 500, 650, 550, 650, 1150, 650, 1150, 650, 1150, 650, 550, 650 };
static const uint16_t SKY_6[] = { 6050, 1150, 1250, 1100, 700, 500, 650, 550, 650, 550, 650, 1150, 1250, 550, 650, 1150, 650, 1150, 600 };
static const uint16_t SKY_7[] = { 6000, 1150, 1250, 1150, 650, 550, 650, 550, 650, 550, 600, 1150, 1250, 1150, 650, 1150, 1250, 550, 650 };
static const uint16_t SKY_8[] = { 6000, 1150, 1250, 1150, 650, 550, 650, 550, 650, 550, 1200, 550, 650, 550, 650, 1150, 1250, 550, 650 };
static const uint16_t SKY_9[] = { 6050, 1100, 1300, 1100, 650, 550, 650, 550, 650, 550, 1250, 550, 650, 1150, 600, 1200, 1200, 1150, 650 };
static const uint16_t SKY_0[] = { 6000, 1150, 1250, 1150, 650, 550, 650, 550, 650, 1150, 650, 550, 650, 1150, 600, 1150, 1250, 550, 650 };


struct ProfileButtonDef
{
    const char* label;
    int8_t row;
    int8_t col;
    int8_t legacy_index;
    const uint16_t* raw;
    uint8_t raw_len;
};

#define RAWREF(name) name, static_cast<uint8_t>(sizeof(name) / sizeof(name[0]))
#define NORAW nullptr, 0

constexpr ProfileButtonDef SAMSUNG_UI[] =
{
    {"POWER",0,2, 0,NORAW},
    {"VOL+", 1,0, 1,NORAW},
    {"MUTE", 1,2, 2,NORAW},
    {"CH+",  1,4, 3,NORAW},
    {"VOL-", 2,0, 4,NORAW},
    {"UP",   2,2, 5,NORAW},
    {"CH-",  2,4, 6,NORAW},
    {"LEFT", 3,1, 7,NORAW},
    {"OK",   3,2, 8,NORAW},
    {"RIGHT",3,3, 9,NORAW},
    {"BACK", 4,0,10,NORAW},
    {"DOWN", 4,2,11,NORAW},
    {"MENU", 4,4,12,NORAW},
};

constexpr ProfileButtonDef MULTILASER_UI[] =
{
    {"POWER",0,0, 0,NORAW},
    {"MUTE", 0,4, 2,NORAW},
    {"EPG",  1,0,-1,NORAW},
    {"HOME", 1,2,-1,NORAW},
    {"INFO", 1,4,-1,NORAW},
    {"VOL+", 2,0, 1,NORAW},
    {"UP",   2,2, 5,NORAW},
    {"CH+",  2,4, 3,NORAW},
    {"LEFT", 3,1, 7,NORAW},
    {"OK",   3,2, 8,NORAW},
    {"RIGHT",3,3, 9,NORAW},
    {"VOL-", 4,0, 4,NORAW},
    {"DOWN", 4,2,11,NORAW},
    {"CH-",  4,4, 6,NORAW},
    {"BACK", 5,0,10,NORAW},
    {"MENU", 5,2,12,NORAW},
    {"EXIT", 5,4,-1,NORAW},
};

static const ProfileButtonDef SKY_UI[] =
{
    {"ON",   0,0,-1,RAWREF(SKY_ON)},
    {"OFF",  0,4,-1,RAWREF(SKY_OFF)},
    {"GUIDE",1,0,-1,RAWREF(SKY_GUIDE)},
    {"MENU", 1,2,-1,RAWREF(SKY_MENU)},
    {"LIST", 1,4,-1,RAWREF(SKY_LIST)},
    {"RED",  2,0,-1,RAWREF(SKY_RED)},
    {"UP",   2,2,-1,RAWREF(SKY_UP)},
    {"EXIT", 2,4,-1,RAWREF(SKY_EXIT)},
    {"LEFT", 3,1,-1,RAWREF(SKY_LEFT)},
    {"OK",   3,2,-1,RAWREF(SKY_OK)},
    {"RIGHT",3,3,-1,RAWREF(SKY_RIGHT)},
    {"BACK", 4,0,-1,RAWREF(SKY_BACK)},
    {"DOWN", 4,2,-1,RAWREF(SKY_DOWN)},
    {"INFO", 4,4,-1,RAWREF(SKY_INFO)},
    {"CH+",  5,0,-1,RAWREF(SKY_CH_UP)},
    {"CH-",  5,4,-1,RAWREF(SKY_CH_DOWN)},
    {"1",    6,0,-1,RAWREF(SKY_1)},
    {"2",    6,1,-1,RAWREF(SKY_2)},
    {"3",    6,2,-1,RAWREF(SKY_3)},
    {"4",    6,3,-1,RAWREF(SKY_4)},
    {"5",    6,4,-1,RAWREF(SKY_5)},
    {"6",    7,0,-1,RAWREF(SKY_6)},
    {"7",    7,1,-1,RAWREF(SKY_7)},
    {"8",    7,2,-1,RAWREF(SKY_8)},
    {"9",    7,3,-1,RAWREF(SKY_9)},
    {"0",    7,4,-1,RAWREF(SKY_0)},
};

constexpr ProfileButtonDef HBUSTER_UI[] =
{
    {"POWER",0,0,-1,NORAW},
    {"INPUT",0,2,-1,NORAW},
    {"MUTE", 0,4,-1,NORAW},
    {"GUIDE",1,0,-1,NORAW},
    {"MENU", 1,2,-1,NORAW},
    {"INFO", 1,4,-1,NORAW},
    {"VOL+", 2,0,-1,NORAW},
    {"UP",   2,2,-1,NORAW},
    {"CH+",  2,4,-1,NORAW},
    {"LEFT", 3,1,-1,NORAW},
    {"OK",   3,2,-1,NORAW},
    {"RIGHT",3,3,-1,NORAW},
    {"VOL-", 4,0,-1,NORAW},
    {"DOWN", 4,2,-1,NORAW},
    {"CH-",  4,4,-1,NORAW},
    {"EXIT", 5,2,-1,NORAW},
};

ProfileButtonDef CUSTOM_UI[] =
{
    {g_custom_labels[0],0,0,-1,NORAW}, {g_custom_labels[1],0,2,-1,NORAW}, {g_custom_labels[2],0,4,-1,NORAW},
    {g_custom_labels[3],1,0,-1,NORAW}, {g_custom_labels[4],1,2,-1,NORAW}, {g_custom_labels[5],1,4,-1,NORAW},
    {g_custom_labels[6],2,0,-1,NORAW}, {g_custom_labels[7],2,2,-1,NORAW}, {g_custom_labels[8],2,4,-1,NORAW},
    {g_custom_labels[9],3,0,-1,NORAW}, {g_custom_labels[10],3,2,-1,NORAW}, {g_custom_labels[11],3,4,-1,NORAW},
};

#undef RAWREF
#undef NORAW

const ProfileButtonDef* profile_table(
    arepo::ir::RemoteProfile profile,
    int& count
)
{
    switch (profile)
    {
        case arepo::ir::RemoteProfile::Samsung:
            count = sizeof(SAMSUNG_UI) / sizeof(SAMSUNG_UI[0]);
            return SAMSUNG_UI;
        case arepo::ir::RemoteProfile::Multilaser:
            count = sizeof(MULTILASER_UI) / sizeof(MULTILASER_UI[0]);
            return MULTILASER_UI;
        case arepo::ir::RemoteProfile::Sky:
            count = sizeof(SKY_UI) / sizeof(SKY_UI[0]);
            return SKY_UI;
        case arepo::ir::RemoteProfile::HBuster:
            count = sizeof(HBUSTER_UI) / sizeof(HBUSTER_UI[0]);
            return HBUSTER_UI;
        case arepo::ir::RemoteProfile::Custom:
            count = arepo::ir::CUSTOM_ACTION_COUNT;
            return CUSTOM_UI;
        default:
            count = 0;
            return nullptr;
    }
}

bool read_learned(
    arepo::ir::RemoteProfile profile,
    int action,
    LearnedHeader& header,
    uint8_t* raw
)
{
    if (!arepo::storage::ready() || action < 0)
        return false;

    char path[24];
    learned_path(path, sizeof(path), profile, action);
    File file = SD.open(path, FILE_READ);
    if (!file)
        return false;

    const bool header_ok =
        file.read(reinterpret_cast<uint8_t*>(&header), sizeof(header)) == sizeof(header) &&
        header.magic == LEARN_MAGIC &&
        header.version == LEARN_VERSION &&
        header.profile == static_cast<uint8_t>(profile) &&
        header.action == static_cast<uint8_t>(action) &&
        header.raw_length > 0 &&
        header.raw_length <= RAW_BUFFER_LENGTH;

    if (!header_ok)
    {
        file.close();
        return false;
    }

    if (
        raw &&
        file.read(raw, header.raw_length) != header.raw_length
    )
    {
        file.close();
        return false;
    }

    file.close();
    return true;
}

bool send_learned_code(
    arepo::ir::RemoteProfile profile,
    int action,
    const char* label
)
{
    LearnedHeader header{};
    uint8_t raw[RAW_BUFFER_LENGTH];
    if (!read_learned(profile, action, header, raw))
        return false;

    const bool resume_receiver = g_receiver.listening;
    if (resume_receiver)
        IrReceiver.stop();

    if (header.raw_mode)
    {
        IrSender.sendRaw(raw, header.raw_length, 38);
    }
    else
    {
        IRData data{};
        data.protocol = static_cast<decode_type_t>(header.protocol);
        data.address = header.address;
        data.command = header.command;
        data.extra = header.extra;
        data.numberOfBits = header.bits;
        data.decodedRawData = header.raw_data;
        data.flags = header.flags;
        IrSender.write(&data);
    }

    if (resume_receiver)
    {
        IrReceiver.start();
        IrReceiver.resume();
    }

    g_state.last_label = label ? label : "LEARNED";
    g_state.last_send_ok = true;
    g_state.last_tx_ms = millis();
    ++g_state.tx_count;

    Serial.printf(
        "[IR-LEARN] TX profile=%u action=%d %s GPIO%d #%lu\n",
        static_cast<unsigned>(profile), action,
        header.raw_mode ? "RAW38" : "decoded",
        IR_SEND_PIN,
        static_cast<unsigned long>(g_state.tx_count)
    );
    return true;
}

}

namespace arepo::ir
{

bool begin()
{
    IrSender.begin();

    g_state.ready = true;

    Serial.printf(
        "[IR] External TX ready on GPIO%d (feedback LED disabled)\n",
        IR_SEND_PIN
    );

    Serial.printf(
        "[IR] Receiver available on GPIO%d (starts only inside RECEPTOR IR)\n",
        arepo::board::IR_RX
    );

    g_learning_storage_ready = arepo::storage::ready();
    if (g_learning_storage_ready)
    {
        if (!SD.exists("/MiniOS/IR"))
            g_learning_storage_ready = SD.mkdir("/MiniOS/IR");
    }

    if (g_learning_storage_ready)
        refresh_learned_cache();
    load_custom_labels();

    Serial.printf(
        "[IR-LEARN] SD storage /MiniOS/IR %s\n",
        g_learning_storage_ready ? "READY" : "UNAVAILABLE"
    );

    return true;
}

void set_receiver_enabled(bool enabled)
{
    if (enabled)
    {
        if (!g_receiver.initialized)
        {
            IrReceiver.begin(
                arepo::board::IR_RX,
                DISABLE_LED_FEEDBACK
            );
            g_receiver.initialized = true;
        }
        else
        {
            IrReceiver.start();
            IrReceiver.resume();
        }

        g_receiver.listening = true;
        Serial.printf("[IR-RX] Listening on GPIO%d\n", arepo::board::IR_RX);
        return;
    }

    if (g_receiver.initialized && g_receiver.listening)
        IrReceiver.stop();

    g_receiver.listening = false;
}

void clear_receiver()
{
    const bool initialized = g_receiver.initialized;
    const bool listening = g_receiver.listening;
    const uint32_t next_generation = g_receiver.generation + 1;

    g_receiver = ReceiverState{};
    g_receiver.initialized = initialized;
    g_receiver.listening = listening;
    g_receiver.generation = next_generation;
    g_captured_data = IRData{};
    g_captured_raw_length = 0;
    memset(g_captured_raw, 0, sizeof(g_captured_raw));
}

void update()
{
    if (!g_receiver.listening || !IrReceiver.decode())
        return;

    const auto& data = IrReceiver.decodedIRData;
    const char* protocol_name = getProtocolString(data.protocol);

    g_receiver.has_signal = true;
    g_receiver.repeat = (data.flags & IRDATA_FLAGS_IS_REPEAT) != 0;
    g_receiver.overflow = (data.flags & IRDATA_FLAGS_WAS_OVERFLOW) != 0;
    g_receiver.address = data.address;
    g_receiver.command = data.command;
    g_receiver.bits = data.numberOfBits;
    g_receiver.raw_length = data.rawlen;
    g_receiver.raw_data = static_cast<uint64_t>(data.decodedRawData);
    g_receiver.last_rx_ms = millis();
    ++g_receiver.count;
    ++g_receiver.generation;

    const bool valid_capture =
        data.rawlen >= 4 &&
        (data.flags & IRDATA_FLAGS_IS_REPEAT) == 0 &&
        (data.flags & IRDATA_FLAGS_IS_AUTO_REPEAT) == 0 &&
        (data.flags & IRDATA_FLAGS_PARITY_FAILED) == 0 &&
        (data.flags & IRDATA_FLAGS_WAS_OVERFLOW) == 0;

    if (valid_capture)
    {
        g_captured_data = data;
        g_captured_data.flags = IRDATA_FLAGS_EMPTY;
        g_captured_raw_length = data.rawlen - 1;
        IrReceiver.compensateAndStoreIRResultInArray(g_captured_raw);

        g_receiver.capture_available = true;
        g_receiver.last_replay_ok = false;
        g_receiver.captured_as_raw =
            data.protocol == UNKNOWN ||
            data.protocol == PULSE_WIDTH ||
            data.protocol == PULSE_DISTANCE;

        Serial.printf(
            "[IR-RX] Capture ready: %s, %u timings%s\n",
            protocol_name ? protocol_name : "UNKNOWN",
            g_captured_raw_length,
            g_receiver.captured_as_raw ? " RAW38" : " decoded"
        );
    }

    snprintf(
        g_receiver.protocol,
        sizeof(g_receiver.protocol),
        "%s",
        protocol_name ? protocol_name : "UNKNOWN"
    );

    Serial.printf(
        "[IR-RX] #%lu protocol=%s address=0x%04X command=0x%04X bits=%u raw=0x%llX%s%s\n",
        static_cast<unsigned long>(g_receiver.count),
        g_receiver.protocol,
        g_receiver.address,
        g_receiver.command,
        g_receiver.bits,
        static_cast<unsigned long long>(g_receiver.raw_data),
        g_receiver.repeat ? " REPEAT" : "",
        g_receiver.overflow ? " OVERFLOW" : ""
    );

    IrReceiver.resume();
}

bool replay_captured()
{
    if (
        !g_receiver.capture_available ||
        g_captured_raw_length == 0
    )
    {
        g_receiver.last_replay_ok = false;
        ++g_receiver.generation;
        return false;
    }

    const bool resume_receiver = g_receiver.listening;
    if (resume_receiver)
        IrReceiver.stop();

    if (g_receiver.captured_as_raw)
    {
        // PULSE_DISTANCE/PULSE_WIDTH/UNKNOWN have no generic write()
        // support in IRremote 4.7.1. Replay the compensated timings.
        IrSender.sendRaw(
            g_captured_raw,
            g_captured_raw_length,
            38
        );
    }
    else
    {
        // Known protocols (RC6, NEC, Samsung, etc.) retain their protocol
        // carrier and framing through the library dispatcher.
        IrSender.write(&g_captured_data);
    }

    g_receiver.last_replay_ok = true;
    ++g_receiver.replay_count;
    ++g_receiver.generation;

    Serial.printf(
        "[IR-TX] Replayed capture #%lu (%s) on GPIO%d\n",
        static_cast<unsigned long>(g_receiver.replay_count),
        g_receiver.captured_as_raw ? "RAW38" : g_receiver.protocol,
        IR_SEND_PIN
    );

    if (resume_receiver)
    {
        IrReceiver.start();
        IrReceiver.resume();
    }

    return true;
}

bool begin_learning(RemoteProfile profile, int action)
{
    g_learning_storage_ready = arepo::storage::ready();
    if (g_learning_storage_ready && !SD.exists("/MiniOS/IR"))
        g_learning_storage_ready = SD.mkdir("/MiniOS/IR");

    if (!g_learning_storage_ready || action < 0)
        return false;

    clear_receiver();
    set_receiver_enabled(true);
    Serial.printf(
        "[IR-LEARN] Waiting profile=%u action=%d on GPIO%d\n",
        static_cast<unsigned>(profile), action, arepo::board::IR_RX
    );
    return true;
}

void cancel_learning()
{
    set_receiver_enabled(false);
}

bool save_learning(RemoteProfile profile, int action)
{
    if (
        !g_learning_storage_ready ||
        !g_receiver.capture_available ||
        g_captured_raw_length == 0 ||
        action < 0
    )
    {
        return false;
    }

    LearnedHeader header{};
    header.magic = LEARN_MAGIC;
    header.version = LEARN_VERSION;
    header.profile = static_cast<uint8_t>(profile);
    header.action = static_cast<uint8_t>(action);
    header.protocol = static_cast<uint16_t>(g_captured_data.protocol);
    header.address = g_captured_data.address;
    header.command = g_captured_data.command;
    header.extra = g_captured_data.extra;
    header.bits = g_captured_data.numberOfBits;
    header.raw_length = g_captured_raw_length;
    header.raw_mode = g_receiver.captured_as_raw ? 1 : 0;
    header.flags = g_captured_data.flags;
    header.raw_data = static_cast<uint64_t>(g_captured_data.decodedRawData);

    char path[24];
    learned_path(path, sizeof(path), profile, action);
    File file = SD.open(path, FILE_WRITE);
    if (!file)
        return false;

    const bool ok =
        file.write(reinterpret_cast<const uint8_t*>(&header), sizeof(header)) == sizeof(header) &&
        file.write(g_captured_raw, g_captured_raw_length) == g_captured_raw_length;
    file.close();

    if (ok)
    {
        const int p = static_cast<int>(profile);
        if (p >= 0 && p < 6 && action < 32)
            g_learned_cache[p][action] = true;

        Serial.printf(
            "[IR-LEARN] Saved profile=%u action=%d bytes=%u\n",
            static_cast<unsigned>(profile), action,
            static_cast<unsigned>(sizeof(header) + g_captured_raw_length)
        );
    }
    return ok;
}

bool clear_learned(RemoteProfile profile, int action)
{
    if (!arepo::storage::ready() || action < 0)
        return false;

    char path[24];
    learned_path(path, sizeof(path), profile, action);
    const bool ok = !SD.exists(path) || SD.remove(path);
    if (ok)
    {
        const int p = static_cast<int>(profile);
        if (p >= 0 && p < 6 && action < 32)
            g_learned_cache[p][action] = false;
    }
    return ok;
}

bool action_learned(RemoteProfile profile, int action)
{
    const int p = static_cast<int>(profile);
    return
        p >= 0 && p < 6 &&
        action >= 0 && action < 32 &&
        g_learned_cache[p][action];
}

const ReceiverState& receiver_state()
{
    return g_receiver;
}

bool send_samsung(
    SamsungCommand command
)
{
    if (!g_state.ready)
        return false;

    const CommandDef* def =
        find_command(command);

    if (!def)
        return false;

    // Preserve the short single-command behavior validated in IR5.
    IrSender.sendSamsung(
        SAMSUNG_ADDRESS,
        def->code,
        0
    );

    g_state.last_command = command;
    ++g_state.tx_count;
    g_state.last_tx_ms = millis();

    Serial.printf(
        "[IR] Samsung %s addr=0x%02X cmd=0x%02X GPIO%d #%lu\n",
        def->label,
        SAMSUNG_ADDRESS,
        def->code,
        IR_SEND_PIN,
        static_cast<unsigned long>(
            g_state.tx_count
        )
    );

    return true;
}

bool send_multilaser_tl032(
    SamsungCommand command
)
{
    if (!g_state.ready)
        return false;

    const CommandDef* def =
        find_multilaser_command(
            command
        );

    if (!def)
        return false;

    // Arduino-IRremote accepts a 16-bit NEC address.
    // Zero repeats mirrors the validated short-press behavior used
    // by the Samsung profile.
    IrSender.sendNEC(
        MULTILASER_TL032_CAIXUN_ADDRESS,
        def->code,
        0
    );

    g_state.last_command = command;
    ++g_state.tx_count;
    g_state.last_tx_ms = millis();

    Serial.printf(
        "[IR] Multilaser TL032/Caixun %s NEC addr=0x%04X cmd=0x%02X GPIO%d #%lu\n",
        def->label,
        MULTILASER_TL032_CAIXUN_ADDRESS,
        def->code,
        IR_SEND_PIN,
        static_cast<unsigned long>(
            g_state.tx_count
        )
    );

    return true;
}

void send_samsung_power()
{
    (void)send_samsung(
        SamsungCommand::Power
    );
}

const char* command_label(
    SamsungCommand command
)
{
    const CommandDef* def =
        find_command(command);

    return
        def
        ? def->label
        : "";
}

uint8_t command_code(
    SamsungCommand command
)
{
    const CommandDef* def =
        find_command(command);

    return
        def
        ? def->code
        : 0;
}

bool lg_ac_apply_action(
    LgAcAction action
)
{
    if (!g_state.ready)
        return false;

    if (send_learned_code(
        RemoteProfile::LgAc,
        static_cast<int>(action),
        lg_ac_action_label(action)
    ))
        return true;

    switch (action)
    {
        case LgAcAction::Power:
            g_lg_ac.power =
                !g_lg_ac.power;

            if (g_lg_ac.power)
            {
                send_lg_normal(action);
            }
            else
            {
                send_lg_special(
                    LG_AC_OFF,
                    action
                );
            }
            return true;

        case LgAcAction::Mode:
        {
            uint8_t next =
                static_cast<uint8_t>(
                    g_lg_ac.mode
                );

            next =
                static_cast<uint8_t>(
                    (next + 1) % 4
                );

            g_lg_ac.mode =
                static_cast<LgAcMode>(
                    next
                );

            if (g_lg_ac.power)
                send_lg_normal(action);

            return true;
        }

        case LgAcAction::Fan:
            switch (g_lg_ac.fan)
            {
                case LG_FAN_AUTO:
                    g_lg_ac.fan =
                        LG_FAN_LOW;
                    break;

                case LG_FAN_LOW:
                    g_lg_ac.fan =
                        LG_FAN_MEDIUM;
                    break;

                case LG_FAN_MEDIUM:
                    g_lg_ac.fan =
                        LG_FAN_MAX;
                    break;

                default:
                    g_lg_ac.fan =
                        LG_FAN_AUTO;
                    break;
            }

            if (g_lg_ac.power)
                send_lg_normal(action);

            return true;

        case LgAcAction::TempDown:
            if (
                g_lg_ac.temperature >
                LG_AC_TEMP_MIN
            )
            {
                --g_lg_ac.temperature;
            }

            if (g_lg_ac.power)
                send_lg_normal(action);

            return true;

        case LgAcAction::TempUp:
            if (
                g_lg_ac.temperature <
                LG_AC_TEMP_MAX
            )
            {
                ++g_lg_ac.temperature;
            }

            if (g_lg_ac.power)
                send_lg_normal(action);

            return true;

        case LgAcAction::Jet:
            // Conservative JET preset using known normal LG2 state fields.
            // It intentionally avoids an undocumented proprietary raw command.
            g_lg_ac.power = true;
            g_lg_ac.mode =
                LgAcMode::Cool;
            g_lg_ac.temperature = 18;
            g_lg_ac.fan =
                LG_FAN_MAX;

            send_lg_normal(action);
            return true;

        case LgAcAction::SwingV:
            g_lg_ac.swing_v =
                !g_lg_ac.swing_v;

            send_lg_special(
                g_lg_ac.swing_v
                ? LG_AC_SWING_V_ON
                : LG_AC_SWING_V_OFF,
                action
            );

            return true;

        case LgAcAction::SwingH:
            g_lg_ac.swing_h =
                !g_lg_ac.swing_h;

            send_lg_special(
                g_lg_ac.swing_h
                ? LG_AC_SWING_H_ON
                : LG_AC_SWING_H_OFF,
                action
            );

            return true;

        case LgAcAction::Light:
            g_lg_ac.light =
                !g_lg_ac.light;

            send_lg_special(
                LG_AC_LIGHT_TOGGLE,
                action
            );

            return true;

        default:
            return false;
    }
}

const LgAcState& lg_ac_state()
{
    return g_lg_ac;
}

const char* lg_ac_action_label(
    LgAcAction action
)
{
    switch (action)
    {
        case LgAcAction::Power:
            return "POWER";
        case LgAcAction::Mode:
            return "MODE";
        case LgAcAction::Fan:
            return "FAN";
        case LgAcAction::TempDown:
            return "TEMP-";
        case LgAcAction::TempUp:
            return "TEMP+";
        case LgAcAction::Jet:
            return "JET";
        case LgAcAction::SwingV:
            return "SWING V";
        case LgAcAction::SwingH:
            return "SWING H";
        case LgAcAction::Light:
            return "LIGHT";
        default:
            return "";
    }
}

const char* lg_ac_mode_label(
    LgAcMode mode
)
{
    switch (mode)
    {
        case LgAcMode::Cool:
            return "COOL";
        case LgAcMode::Dry:
            return "DRY";
        case LgAcMode::Fan:
            return "FAN";
        case LgAcMode::Auto:
            return "AUTO";
        default:
            return "?";
    }
}

const char* lg_ac_fan_label(
    uint8_t fan
)
{
    switch (fan)
    {
        case LG_FAN_LOW:
            return "LOW";
        case LG_FAN_MEDIUM:
            return "MED";
        case LG_FAN_MAX:
            return "MAX";
        case LG_FAN_AUTO:
            return "AUTO";
        default:
            return "?";
    }
}

bool profile_ready(
    RemoteProfile profile
)
{
    switch (profile)
    {
        case RemoteProfile::Samsung:
        case RemoteProfile::Multilaser:
        case RemoteProfile::Sky:
        case RemoteProfile::LgAc:
        case RemoteProfile::Custom:
            return true;

        case RemoteProfile::HBuster:
            // UI implemented from the exact HBTV-32D03HD manual,
            // but TX stays blocked until a trustworthy HTR-D19 signal
            // table is captured/verified. Never fabricate IR codes.
            return false;

        default:
            return false;
    }
}

const char* profile_label(
    RemoteProfile profile
)
{
    switch (profile)
    {
        case RemoteProfile::Samsung:
            return "SAMSUNG";
        case RemoteProfile::Multilaser:
            return "MULTILASER";
        case RemoteProfile::Sky:
            return "SKY";
        case RemoteProfile::HBuster:
            return "H-BUSTER";
        case RemoteProfile::LgAc:
            return "LG AC";
        case RemoteProfile::Custom:
            return "PERSONAL";
        default:
            return "UNKNOWN";
    }
}

int action_count(
    RemoteProfile profile
)
{
    if (profile == RemoteProfile::LgAc)
        return static_cast<int>(LgAcAction::Count);

    int count = 0;
    (void)profile_table(profile, count);
    return count;
}

const char* custom_action_label(int action)
{
    if (action < 0 || action >= CUSTOM_ACTION_COUNT)
        return "";

    return g_custom_labels[action];
}

bool rename_custom_action(int action, const char* name)
{
    if (
        !arepo::storage::ready() ||
        action < 0 ||
        action >= CUSTOM_ACTION_COUNT ||
        !name
    )
    {
        return false;
    }

    String value(name);
    value.trim();
    value.toUpperCase();
    if (value.length() == 0)
        return false;
    if (value.length() > 12)
        value.remove(12);

    char path[24];
    custom_name_path(path, sizeof(path), action);
    if (SD.exists(path))
        SD.remove(path);

    File file = SD.open(path, FILE_WRITE);
    if (!file)
        return false;

    const bool ok = file.print(value) == value.length();
    file.close();
    if (ok)
        snprintf(g_custom_labels[action], sizeof(g_custom_labels[action]), "%s", value.c_str());

    return ok;
}

bool action_meta(
    RemoteProfile profile,
    int action,
    ButtonMeta& out
)
{
    if (profile == RemoteProfile::LgAc)
        return false;

    int count = 0;
    const ProfileButtonDef* table =
        profile_table(profile, count);

    if (!table || action < 0 || action >= count)
        return false;

    const auto& def = table[action];

    out.label = def.label;
    out.row = def.row;
    out.col = def.col;
    out.tx_ready =
        (
            def.legacy_index >= 0 ||
            (def.raw && def.raw_len > 0) ||
            action_learned(profile, action)
        );

    return true;
}

bool action_ready(
    RemoteProfile profile,
    int action
)
{
    ButtonMeta meta;
    return action_meta(profile, action, meta) && meta.tx_ready;
}

bool send_action(
    RemoteProfile profile,
    int action
)
{
    if (!g_state.ready)
        return false;

    int count = 0;
    const ProfileButtonDef* table =
        profile_table(profile, count);

    if (!table || action < 0 || action >= count)
        return false;

    const auto& def = table[action];

    if (send_learned_code(profile, action, def.label))
        return true;

    g_state.last_label = def.label;
    g_state.last_send_ok = false;

    if (def.legacy_index >= 0)
    {
        const auto legacy =
            static_cast<SamsungCommand>(
                def.legacy_index
            );

        bool ok = false;

        if (profile == RemoteProfile::Samsung)
            ok = send_samsung(legacy);
        else if (profile == RemoteProfile::Multilaser)
            ok = send_multilaser_tl032(legacy);

        g_state.last_send_ok = ok;
        if (ok)
            g_state.last_label = def.label;
        return ok;
    }

    if (def.raw && def.raw_len > 0)
    {
        // SKY profile: raw capture compatible with DirecTV RC64/65/66
        // family. This is intentionally isolated from Samsung/Multilaser.
        IrSender.sendRaw(
            def.raw,
            def.raw_len,
            38
        );

        ++g_state.tx_count;
        g_state.last_tx_ms = millis();
        g_state.last_send_ok = true;

        Serial.printf(
            "[IR] %s %s RAW38 GPIO%d #%lu\n",
            profile_label(profile),
            def.label,
            IR_SEND_PIN,
            static_cast<unsigned long>(
                g_state.tx_count
            )
        );

        return true;
    }

    Serial.printf(
        "[IR] %s %s blocked: no verified TX data\n",
        profile_label(profile),
        def.label
    );

    return false;
}

bool send_command(
    RemoteProfile profile,
    SamsungCommand command
)
{
    if (
        profile == RemoteProfile::Samsung
    )
    {
        return send_samsung(command);
    }

    if (
        profile == RemoteProfile::Multilaser
    )
    {
        return send_multilaser_tl032(command);
    }

    return false;
}

const State& state()
{
    return g_state;
}

} // namespace arepo::ir
