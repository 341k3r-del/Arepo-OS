#pragma once

#include <Arduino.h>
#include <stdint.h>

#include "arepo_events.h"

namespace arepo::app
{

enum class Screen : uint8_t
{
    Home = 0,
    Placeholder,
    Storage,
    ImageLab,
    Clock,
    Environment,
    EnvironmentCalibration,
    Sound,
    Calendar,
    Phone,
    Wifi,
    WifiNetworks,
    WifiApDetails,
    Media,
    Inbox,
    InboxDetail,
    Files,
    FileDetail,
    FileRename,
    FileMove,
    ImageViewer,
    FileShare,
    SystemMenu,
    SystemInfo,
    IrMenu,
    IrReceiver,
    IrLearn,
    IrRename,
    IrRemote,
    HidMouse
};

constexpr int HOME_COLUMNS = 4;
constexpr int HOME_ROWS = 2;
constexpr int HOME_ITEMS_PER_PAGE = 8;
constexpr int HOME_PAGE_COUNT = 2;
constexpr int HOME_ITEM_COUNT = HOME_ITEMS_PER_PAGE * HOME_PAGE_COUNT;

struct State
{
    Screen screen = Screen::Home;

    int home_selected = 0;
    int placeholder_item = -1;
    // Climate reference editor: movement only changes focus. A reference is
    // committed exclusively through the explicit APPLY action.
    int environment_cal_action = 0;
    int previous_environment_cal_action = -1;
    uint8_t pending_environment_mode = 0;
    int8_t previous_pending_environment_mode = -1;
    float environment_known_altitude_m = 0.0f;
    bool environment_altitude_edit = false;
    int sound_action = 0;
    int previous_sound_action = -1;
    int calendar_year = 2026;
    int calendar_month = 1;
    int calendar_selected_day = 1;
    char calendar_status[32] = "ENC: MARCAR LEMBRETE";

    // Storage:
    // 0 = RETEST, 1 = BACK
    int storage_action = 0;

    // Image Lab:
    // 0 = PNG, 1 = JPEG, 2 = BACK
    int image_action = 0;

    int phone_action = 0;
    int system_selected = 0;
    int ir_menu_selected = 0;
    int previous_ir_menu_selected = -1;
    int ir_receiver_action = 0;
    int previous_ir_receiver_action = -1;
    int ir_learn_profile = 0;
    int ir_learn_action = 0;
    int ir_learn_menu_action = 0;
    int previous_ir_learn_menu_action = -1;
    char ir_rename_text[13] = {0};
    int ir_rename_char = 0;
    int ir_action = 0;
    int previous_ir_action = -1;
    int ir_profile = 0;
    int previous_ir_profile = -1;
    bool ir_profile_focus = false;
    char sky_channel_buffer[5] = {0};
    uint8_t sky_channel_len = 0;
    bool sky_channel_sending = false;
    int lg_ac_action = 0;
    int previous_lg_ac_action = -1;
    int previous_system_selected = -1;
    int wifi_action = 0;

    // Wi-Fi Analyzer Stage 1:
    // scan list + rich AP details. No OUI/vendor database yet.
    int wifi_network_selected = 0;
    int previous_wifi_network_selected = -1;
    int wifi_network_first_visible = 0;

    int media_action = 1;
    bool media_volume_mode = false;
    int inbox_selected = 0;
    int previous_files_selected = -1;
    int previous_file_move_selected = -1;
    int previous_rename_key = -1;

    bool full_redraw = true;
    bool selection_dirty = true;
    bool content_dirty = true;
    bool footer_dirty = true;

    int previous_home_selected = -1;
};

void begin();

void update_runtime();

void handle_event(
    const arepo::events::Event& event
);

const State& state();

void clear_render_flags();

const char* home_item_name(int index);

} // namespace arepo::app
