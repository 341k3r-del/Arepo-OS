#include "arepo_ui.h"

#include <Arduino.h>

#include "arepo_app_state.h"
#include "arepo_clock.h"
#include "arepo_display.h"
#include "arepo_music.h"
#include "arepo_phone.h"
#include "arepo_wifi.h"
#include "arepo_wifi_vendor.h"
#include "arepo_events.h"
#include "arepo_images.h"
#include "arepo_files.h"
#include "arepo_hid.h"
#include "arepo_storage.h"
#include "arepo_ir.h"
#include "arepo_hardware.h"
#include "arepo_sound.h"
#include "arepo_system_state.h"

namespace
{

void draw_home_rounded_border_3(
    int x,
    int y,
    int w,
    int h,
    int radius,
    uint16_t color
);


void draw_media_volume_tile(
    bool selected
);


void draw_system_row(
    int i,
    bool active
);

void draw_hid_sensitivity();

void draw_ir_menu();
void draw_ir_menu_option(int index, bool selected);
void draw_ir_menu_focus(int index, bool selected);
void draw_ir_receiver();
void draw_ir_receiver_dynamic();
void draw_ir_receiver_actions();
void draw_ir_learn();
void draw_ir_learn_dynamic();
void draw_ir_learn_actions();
void draw_ir_rename();
void draw_ir_remote();

struct IrVisualButton
{
    int16_t x;
    int16_t y;
    int16_t w;
    int16_t h;
};

bool ir_visual_button_rect(
    arepo::ir::RemoteProfile profile,
    int action,
    IrVisualButton& out
)
{
    // Dedicated 480x320 layouts.
    // Header: 0..52
    // Profile bar: 60..88
    // Subtitle: ~96
    // Remote controls: 112..302

    static const IrVisualButton samsung[] =
    {
        {191,112,98,28},   // POWER
        {18,148,88,28},    // VOL+
        {196,148,88,28},   // MUTE
        {374,148,88,28},   // CH+
        {18,184,88,28},    // VOL-
        {196,184,88,28},   // UP
        {374,184,88,28},   // CH-
        {104,220,88,28},   // LEFT
        {196,220,88,28},   // OK
        {288,220,88,28},   // RIGHT
        {18,256,88,28},    // BACK
        {196,256,88,28},   // DOWN
        {374,256,88,28},   // MENU
    };

    static const IrVisualButton multilaser[] =
    {
        {18,112,88,26},    // POWER
        {374,112,88,26},   // MUTE
        {18,144,88,26},    // EPG
        {196,144,88,26},   // HOME
        {374,144,88,26},   // INFO
        {18,176,88,26},    // VOL+
        {196,176,88,26},   // UP
        {374,176,88,26},   // CH+
        {104,208,88,26},   // LEFT
        {196,208,88,26},   // OK
        {288,208,88,26},   // RIGHT
        {18,240,88,26},    // VOL-
        {196,240,88,26},   // DOWN
        {374,240,88,26},   // CH-
        {18,272,88,26},    // BACK
        {196,272,88,26},   // MENU
        {374,272,88,26},   // EXIT
    };

    static const IrVisualButton sky[] =
    {
        {18,108,78,24},    // ON
        {384,108,78,24},   // OFF
        {18,136,88,24},    // GUIDE
        {196,136,88,24},   // MENU
        {374,136,88,24},   // LIST
        {18,164,88,24},    // RED
        {196,164,88,24},   // UP
        {374,164,88,24},   // EXIT
        {104,192,88,24},   // LEFT
        {196,192,88,24},   // OK
        {288,192,88,24},   // RIGHT
        {18,220,88,24},    // BACK
        {196,220,88,24},   // DOWN
        {374,220,88,24},   // INFO
        {18,248,78,24},    // CH+
        {384,248,78,24},   // CH-
        {112,248,46,24},   // 1
        {162,248,46,24},   // 2
        {212,248,46,24},   // 3
        {262,248,46,24},   // 4
        {312,248,46,24},   // 5
        {112,276,46,24},   // 6
        {162,276,46,24},   // 7
        {212,276,46,24},   // 8
        {262,276,46,24},   // 9
        {312,276,46,24},   // 0
    };

    static const IrVisualButton hbuster[] =
    {
        {18,112,88,26},    // POWER
        {196,112,88,26},   // INPUT
        {374,112,88,26},   // MUTE
        {18,148,88,26},    // GUIDE
        {196,148,88,26},   // MENU
        {374,148,88,26},   // INFO
        {18,184,88,26},    // VOL+
        {196,184,88,26},   // UP
        {374,184,88,26},   // CH+
        {104,220,88,26},   // LEFT
        {196,220,88,26},   // OK
        {288,220,88,26},   // RIGHT
        {18,256,88,26},    // VOL-
        {196,256,88,26},   // DOWN
        {374,256,88,26},   // CH-
        {196,288,88,20},   // EXIT
    };

    static const IrVisualButton custom[] =
    {
        {18,112,136,34}, {172,112,136,34}, {326,112,136,34},
        {18,154,136,34}, {172,154,136,34}, {326,154,136,34},
        {18,196,136,34}, {172,196,136,34}, {326,196,136,34},
        {18,238,136,34}, {172,238,136,34}, {326,238,136,34},
    };

    const IrVisualButton* table = nullptr;
    int count = 0;

    switch (profile)
    {
        case arepo::ir::RemoteProfile::Samsung:
            table = samsung;
            count = sizeof(samsung) / sizeof(samsung[0]);
            break;

        case arepo::ir::RemoteProfile::Multilaser:
            table = multilaser;
            count = sizeof(multilaser) / sizeof(multilaser[0]);
            break;

        case arepo::ir::RemoteProfile::Sky:
            table = sky;
            count = sizeof(sky) / sizeof(sky[0]);
            break;

        case arepo::ir::RemoteProfile::HBuster:
            table = hbuster;
            count = sizeof(hbuster) / sizeof(hbuster[0]);
            break;

        case arepo::ir::RemoteProfile::Custom:
            table = custom;
            count = sizeof(custom) / sizeof(custom[0]);
            break;

        default:
            return false;
    }

    if (
        action < 0 ||
        action >= count
    )
    {
        return false;
    }

    out = table[action];
    return true;
}

void draw_ir_button(int action, bool selected);
void draw_ir_profile_selector();
void draw_sky_channel_buffer();
[[maybe_unused]] void draw_ir_status();
void draw_lg_ac_button(int action, bool selected);
void draw_lg_ac_status();
void draw_lg_ac_remote();


constexpr uint16_t C_BG =
    arepo::display::BLACK;

constexpr uint16_t C_TEXT =
    arepo::display::WHITE;

constexpr uint16_t C_MUTED =
    0x8410;

constexpr uint16_t C_LINE =
    0x4208;

constexpr uint16_t C_SELECT =
    arepo::display::CYAN;

constexpr uint16_t C_GOOD =
    arepo::display::GREEN;

constexpr uint16_t C_WARN =
    arepo::display::YELLOW;

constexpr int CARD_W = 106;
constexpr int CARD_H = 96;
constexpr int GAP_X = 10;
constexpr int START_X = 13;

constexpr int ROW_Y[2] =
{
    61,
    170
};


[[maybe_unused]] const char* current_title()
{
    using Screen =
        arepo::app::Screen;

    switch (
        arepo::app::state()
            .screen
    )
    {
        case Screen::Phone:
            return "PHONE";

        case Screen::Wifi:
            return "WI-FI";

        case Screen::WifiNetworks:
            return "WI-FI NETWORKS";

        case Screen::WifiApDetails:
            return "AP DETAILS";

        case Screen::Storage:
            return "SD CARD";

        case Screen::Media:
            return "MEDIA";

        case Screen::Inbox:
            return "INBOX";

        case Screen::InboxDetail:
            return "NOTIFICATION";

        case Screen::Clock:
            return "CLOCK";

        case Screen::Environment:
            return "CLIMA";

        case Screen::EnvironmentCalibration:
            return "CALIBRAR ALTITUDE";

        case Screen::Sound:
            return "SONS";

        case Screen::Calendar:
            return "CALENDARIO";

        case Screen::Files:
            return "FILES";

        case Screen::FileDetail:
            return "FILE";

        case Screen::FileRename:
            return "RENAME";

        case Screen::FileMove:
            return "MOVE";

        case Screen::ImageViewer:
            return "IMAGE";

        case Screen::FileShare:
            return "RECEBER FOTO";

        case Screen::SystemMenu:
            return "SYSTEM";

        case Screen::SystemInfo:
            return "SYSTEM INFO";

        case Screen::HidMouse:
            return "HID MOUSE";

        case Screen::IrMenu:
            return "INFRAVERMELHO";

        case Screen::IrReceiver:
            return "RECEPTOR IR";

        case Screen::IrLearn:
            return "EDITAR IR";

        case Screen::IrRename:
            return "NOME DO BOTAO";

        case Screen::IrRemote:
            return "IR REMOTE";

        case Screen::ImageLab:
            return "IMAGE LAB";

        case Screen::Placeholder:
            return "SYSTEM";

        default:
            return "AREPO OS";
    }
}

void system_time_text(
    char* time_out,
    size_t time_size,
    char* date_out,
    size_t date_size
)
{
    strcpy(time_out, "--:--");
    strcpy(date_out, "--/--/----");

    struct tm info;

    if (
        getLocalTime(
            &info,
            5
        ) &&
        info.tm_year + 1900 >= 2024
    )
    {
        strftime(
            time_out,
            time_size,
            "%H:%M",
            &info
        );

        strftime(
            date_out,
            date_size,
            "%d/%m/%Y",
            &info
        );

        return;
    }

    const auto& p =
        arepo::phone::state();

    if (p.time.length() >= 5)
    {
        strncpy(
            time_out,
            p.time.substring(0, 5).c_str(),
            time_size - 1
        );

        time_out[time_size - 1] = '\0';
    }

    if (p.date.length() >= 10)
    {
        // Phone protocol date is YYYY-MM-DD.
        String d = p.date;

        if (
            d.length() >= 10 &&
            d[4] == '-' &&
            d[7] == '-'
        )
        {
            d =
                d.substring(8, 10) +
                "/" +
                d.substring(5, 7) +
                "/" +
                d.substring(0, 4);
        }

        strncpy(
            date_out,
            d.c_str(),
            date_size - 1
        );

        date_out[date_size - 1] = '\0';
    }
}

char header_temperature_cache[12] = "";
bool header_temperature_cache_valid = false;
bool header_temperature_cache_home = false;
bool header_temperature_cache_hot = false;

void draw_header_temperature(bool force = false)
{
    using namespace arepo::display;

    constexpr uint16_t bar = 0x2104;
    constexpr uint16_t chip = 0x1082;
    // The full Home status chip is now part of the permanent Arepo shell.
    const bool home = true;
    const auto& hardware = arepo::hardware::state();
    const bool hot =
        hardware.bmp_valid && hardware.temperature_c >= 30.0f;
    const uint16_t value_color =
        !hardware.bmp_valid
            ? C_MUTED
            : (hot ? arepo::display::RED : C_GOOD);

    char temperature[12];
    snprintf(
        temperature,
        sizeof(temperature),
        hardware.bmp_valid ? "%5.1f C" : " --.- C",
        hardware.temperature_c
    );
    if (char* decimal = strchr(temperature, '.'))
        *decimal = ',';

    if (
        !force &&
        header_temperature_cache_valid &&
        header_temperature_cache_home == home &&
        header_temperature_cache_hot == hot &&
        strcmp(temperature, header_temperature_cache) == 0
    )
    {
        return;
    }

    if (home)
    {
        // Right of the centered clock/date: white outer line, black inner line
        // and the original dark Arepo fill. Only this rectangle is repainted.
        constexpr int x = 278;
        constexpr int y = 9;
        constexpr int w = 70;
        constexpr int h = 32;

        fill_rect(x, y, w, h, bar);
        fill_round_rect(x, y, w, h, 8, C_TEXT);
        fill_round_rect(x + 1, y + 1, w - 2, h - 2, 7, C_BG);
        fill_round_rect(x + 3, y + 3, w - 6, h - 6, 6, chip);

        char number[8];
        snprintf(
            number,
            sizeof(number),
            hardware.bmp_valid ? "%4.1f" : "--.-",
            hardware.temperature_c
        );
        if (char* decimal = strchr(number, '.'))
            *decimal = ',';
        draw_text(x + 6, y + 8, number, value_color, chip, 2);
        draw_text(x + 58, y + 16, "C", C_TEXT, chip, 1);
    }
    else
    {
        // App headers stay compact so their content coordinates never move.
        constexpr int x = 291;
        constexpr int y = 4;
        constexpr int w = 56;
        constexpr int h = 24;

        fill_rect(x, y, w, h, bar);
        fill_round_rect(x, y, w, h, 6, C_TEXT);
        fill_round_rect(x + 1, y + 1, w - 2, h - 2, 5, C_BG);
        fill_round_rect(x + 3, y + 3, w - 6, h - 6, 4, chip);
        draw_text(x + 7, y + 8, temperature, value_color, chip, 1);
    }

    snprintf(
        header_temperature_cache,
        sizeof(header_temperature_cache),
        "%s",
        temperature
    );
    header_temperature_cache_home = home;
    header_temperature_cache_hot = hot;
    header_temperature_cache_valid = true;
}
void draw_home_status_bar()
{
    using namespace arepo::display;
    using arepo::images::StatusIcon;

    constexpr uint16_t bar =
        0x2104;

    constexpr uint16_t online =
        0x049F;

    constexpr uint16_t offline =
        0xE208;

    constexpr uint16_t sd_ok =
        0x364D;

    fill_rect(
        0,
        0,
        WIDTH,
        52,
        C_BG
    );

    fill_rect(
        8,
        7,
        464,
        40,
        bar
    );

    const auto& phone =
        arepo::phone::state();

    const bool wifi =
        arepo::wifi_service::state()
            .connected;

    const bool ble =
        phone.link_connected;

    const bool app =
        phone.app_active;

    const bool sd =
        arepo::storage::ready();

    const bool hid =
        arepo::hid::state()
            .enabled;

    String playback =
        phone.playback_state;

    playback.toUpperCase();

    const bool music_playing =
        playback == "PLAYING";

    const bool alarm =
        arepo::clock_app::state()
            .alarm_enabled;

    const int unread =
        arepo::phone::unread_count();

    // --------------------------------------------------------
    // Left side: persistent connectivity/storage states.
    // --------------------------------------------------------

    if (
        !arepo::images::draw_status_icon(
            wifi
            ? StatusIcon::Wifi
            : StatusIcon::WifiOff,
            18,
            15
        )
    )
    {
        fill_rect(
            20, 17, 16, 12,
            wifi ? online : offline
        );

        draw_text(
            22, 18,
            "W",
            C_TEXT,
            wifi ? online : offline,
            1
        );
    }

    if (
        !arepo::images::draw_status_icon(
            ble
            ? StatusIcon::Ble
            : StatusIcon::BleOff,
            48,
            15
        )
    )
    {
        fill_rect(
            50, 17, 16, 12,
            ble ? online : offline
        );

        draw_text(
            55, 18,
            "B",
            C_TEXT,
            ble ? online : offline,
            1
        );
    }

    if (
        !arepo::images::draw_status_icon(
            app
            ? StatusIcon::Phone
            : StatusIcon::PhoneOff,
            78,
            15
        )
    )
    {
        fill_rect(
            80, 17, 16, 12,
            app ? sd_ok : offline
        );

        draw_text(
            85, 18,
            "P",
            C_TEXT,
            app ? sd_ok : offline,
            1
        );
    }

    if (
        !arepo::images::draw_status_icon(
            sd
            ? StatusIcon::Sd
            : StatusIcon::SdOff,
            108,
            15
        )
    )
    {
        fill_rect(
            110, 17, 24, 12,
            sd ? sd_ok : offline
        );

        draw_text(
            114, 18,
            "SD",
            C_TEXT,
            sd ? sd_ok : offline,
            1
        );
    }

    // --------------------------------------------------------
    // Center: unchanged clock/date.
    // --------------------------------------------------------

    char time_text[10];
    char date_text[16];

    system_time_text(
        time_text,
        sizeof(time_text),
        date_text,
        sizeof(date_text)
    );

    draw_text(
        205,
        10,
        time_text,
        C_TEXT,
        bar,
        2
    );

    draw_text(
        209,
        31,
        date_text,
        C_MUTED,
        bar,
        1
    );

    // --------------------------------------------------------
    // Right side: conditional activity icons.
    // Empty slots remain clean bar background.
    // --------------------------------------------------------

    fill_rect(
        350,
        11,
        122,
        32,
        bar
    );

    if (music_playing)
    {
        arepo::images::draw_status_icon(
            StatusIcon::Music,
            352,
            15
        );
    }
    else if (hid)
    {
        arepo::images::draw_status_icon(
            StatusIcon::Mouse,
            352,
            15
        );
    }

    if (unread > 0)
    {
        arepo::images::draw_status_icon(
            StatusIcon::Notification,
            376,
            15
        );
    }

    if (alarm)
    {
        arepo::images::draw_status_icon(
            StatusIcon::Alarm,
            400,
            15
        );
    }

    bool charging = false;

    {
        String c =
            phone.charging_state;

        c.toUpperCase();

        charging =
            c == "CHARGING" ||
            c == "TRUE" ||
            c == "1" ||
            c == "YES";
    }

    if (
        ble &&
        phone.battery >= 0
    )
    {
        arepo::images::draw_status_icon(
            charging
            ? StatusIcon::BatteryCharging
            : StatusIcon::Battery,
            424,
            15
        );

        char battery[8];

        snprintf(
            battery,
            sizeof(battery),
            "%d%%",
            phone.battery
        );

        draw_text(
            450,
            20,
            battery,
            C_TEXT,
            bar,
            1
        );
    }

    draw_header_temperature(true);
}

void draw_header()
{
    // Every application receives the exact same persistent shell bar. App
    // titles and BACK no longer replace real system information.
    draw_home_status_bar();
}


int rounded_inset_for_row(
    int local_y,
    int h,
    int radius
)
{
    if (
        local_y >= radius &&
        local_y < h - radius
    )
    {
        return 0;
    }

    int py =
        local_y < radius
        ? local_y
        : h - 1 - local_y;

    const int cy =
        radius - 1 - py;

    const int rr =
        radius * radius;

    const int dx =
        static_cast<int>(
            sqrtf(
                static_cast<float>(
                    max(
                        0,
                        rr - cy * cy
                    )
                )
            )
        );

    return
        radius - dx;
}

void draw_home_rounded_border_3(
    int x,
    int y,
    int w,
    int h,
    int radius,
    uint16_t color
)
{
    using namespace arepo::display;

    constexpr int thickness = 3;

    // Draw the border as horizontal spans, never as a full-card
    // colored fill. This makes the rounded frame continuous and
    // eliminates both the old blue flash and the broken-corner dots.
    for (
        int row = 0;
        row < h;
        ++row
    )
    {
        const int outer_inset =
            rounded_inset_for_row(
                row,
                h,
                radius
            );

        const int outer_left =
            x + outer_inset;

        const int outer_right =
            x + w - 1 - outer_inset;

        const bool has_inner =
            row >= thickness &&
            row < h - thickness;

        if (!has_inner)
        {
            fill_rect(
                outer_left,
                y + row,
                outer_right -
                    outer_left + 1,
                1,
                color
            );

            continue;
        }

        const int inner_h =
            h - thickness * 2;

        const int inner_radius =
            max(
                1,
                radius - thickness
            );

        const int inner_row =
            row - thickness;

        const int inner_inset =
            rounded_inset_for_row(
                inner_row,
                inner_h,
                inner_radius
            );

        const int inner_left =
            x +
            thickness +
            inner_inset;

        const int inner_right =
            x +
            w -
            thickness -
            1 -
            inner_inset;

        if (inner_left > outer_left)
        {
            fill_rect(
                outer_left,
                y + row,
                inner_left -
                    outer_left,
                1,
                color
            );
        }

        if (outer_right > inner_right)
        {
            fill_rect(
                inner_right + 1,
                y + row,
                outer_right -
                    inner_right,
                1,
                color
            );
        }
    }
}

void draw_home_card(
    int index,
    bool selected
)
{
    using namespace arepo::display;

    const int local_index =
        index %
        arepo::app::HOME_ITEMS_PER_PAGE;

    const int col =
        local_index %
        arepo::app::HOME_COLUMNS;

    const int row =
        local_index /
        arepo::app::HOME_COLUMNS;

    const int x =
        START_X +
        col * (CARD_W + GAP_X);

    const int y =
        ROW_Y[row];

    const uint16_t border =
        selected
            ? C_SELECT
            : C_LINE;

    const bool future_slot =
        index >= arepo::images::LAUNCHER_ICON_COUNT;

    const uint16_t card_bg =
        future_slot ? C_BG : 0x1082;

    // Anti-flicker Home card:
    // paint the card background first, then draw only the border strokes.
    fill_round_rect(
        x,
        y,
        CARD_W,
        CARD_H,
        12,
        card_bg
    );

    draw_home_rounded_border_3(
        x,
        y,
        CARD_W,
        CARD_H,
        12,
        border
    );

    if (future_slot)
        return;

    bool drew_asset = false;

    drew_asset =
        arepo::images::draw_launcher_icon(
            index,
            x + (CARD_W - arepo::images::LAUNCHER_ICON_W) / 2,
            y + 5
        );

    if (!drew_asset)
    {
        uint16_t icon_color =
            selected
                ? C_GOOD
                : C_MUTED;

        fill_rect(
            x + 37,
            y + 14,
            32,
            24,
            icon_color
        );
    }

    const char* name =
        arepo::app::home_item_name(
            index
        );

    int text_w = 0;

    for (
        const char* p = name;
        *p;
        ++p
    )
    {
        text_w += 6;
    }

    draw_text(
        x + (CARD_W - text_w) / 2,
        y + 68,
        name,
        C_TEXT,
        card_bg,
        1
    );
}


void draw_footer()
{
    using namespace arepo::display;

    fill_rect(
        0,
        276,
        WIDTH,
        HEIGHT - 276,
        C_BG
    );

    const int page =
        arepo::app::state().home_selected /
        arepo::app::HOME_ITEMS_PER_PAGE;

    for (int i = 0; i < arepo::app::HOME_PAGE_COUNT; ++i)
    {
        fill_round_rect(
            221 + i * 24,
            291,
            14,
            7,
            3,
            i == page ? C_SELECT : C_LINE
        );
    }
}

void draw_home_full()
{
    using namespace arepo::display;

    fill_screen(C_BG);
    draw_header();

    const int first =
        (arepo::app::state().home_selected /
         arepo::app::HOME_ITEMS_PER_PAGE) *
        arepo::app::HOME_ITEMS_PER_PAGE;

    for (
        int i = first;
        i < first + arepo::app::HOME_ITEMS_PER_PAGE;
        ++i
    )
    {
        draw_home_card(
            i,
            i ==
                arepo::app::state()
                    .home_selected
        );
    }

    draw_footer();
}

void draw_home_selection_only()
{
    const auto& s =
        arepo::app::state();

    if (
        s.previous_home_selected >= 0 &&
        s.previous_home_selected <
            arepo::app::HOME_ITEM_COUNT
    )
    {
        draw_home_card(
            s.previous_home_selected,
            false
        );
    }

    draw_home_card(
        s.home_selected,
        true
    );
}

void draw_placeholder()
{
    using namespace arepo::display;

    fill_screen(C_BG);
    draw_header();

    const auto& s =
        arepo::app::state();

    draw_text(
        28,
        105,
        arepo::app::home_item_name(
            s.placeholder_item
        ),
        C_SELECT,
        C_BG,
        4
    );

    draw_text(
        28,
        170,
        "PLACEHOLDER",
        C_TEXT,
        C_BG,
        3
    );

    draw_text(
        28,
        220,
        "",
        C_MUTED,
        C_BG,
        2
    );
}

void format_mib(
    uint64_t bytes,
    char* out,
    size_t out_size
)
{
    const double mib =
        static_cast<double>(bytes) /
        (1024.0 * 1024.0);

    snprintf(
        out,
        out_size,
        "%.1f MiB",
        mib
    );
}

void draw_button(
    int x,
    int y,
    int w,
    int h,
    const char* text,
    bool selected
)
{
    using namespace arepo::display;

    const uint16_t border =
        selected
            ? C_SELECT
            : C_LINE;

    fill_rect(x, y, w, h, 0x1082);

    fill_rect(x, y, w, 3, border);
    fill_rect(x, y + h - 3, w, 3, border);
    fill_rect(x, y, 3, h, border);
    fill_rect(x + w - 3, y, 3, h, border);

    int control = -1;
    if (strcmp(text, "POWER") == 0) control = static_cast<int>(arepo::images::ControlIcon::Power);
    else if (strcmp(text, "MUTE") == 0) control = static_cast<int>(arepo::images::ControlIcon::Mute);
    else if (strcmp(text, "UP") == 0 || strcmp(text, "VOL+") == 0) control = static_cast<int>(arepo::images::ControlIcon::VolumeUp);
    else if (strcmp(text, "DOWN") == 0 || strcmp(text, "VOL-") == 0) control = static_cast<int>(arepo::images::ControlIcon::VolumeDown);
    else if (strcmp(text, "LEFT") == 0) control = static_cast<int>(arepo::images::ControlIcon::Previous);
    else if (strcmp(text, "RIGHT") == 0) control = static_cast<int>(arepo::images::ControlIcon::Next);
    else if (strcmp(text, "OK") == 0) control = static_cast<int>(arepo::images::ControlIcon::Ok);
    else if (strcmp(text, "BACK") == 0) control = static_cast<int>(arepo::images::ControlIcon::Back);
    if (control >= 0 && h >= 32 && w >= 32 &&
        arepo::images::draw_control_icon(static_cast<arepo::images::ControlIcon>(control),
            x + (w - 32) / 2, y + (h - 32) / 2))
        return;
    draw_text(x + 18, y + 15, text, selected ? C_GOOD : C_TEXT, 0x1082, 2);
}

constexpr uint16_t ENV_CARD = 0x1082;

char env_cache_temperature[16] = "";
char env_cache_pressure[20] = "";
char env_cache_reference[20] = "";
char env_cache_altitude[20] = "";
char env_cache_now[16] = "";
char env_cache_minimum[16] = "";
char env_cache_maximum[16] = "";
char env_cache_mode[48] = "";
char env_cache_history[72] = "";
bool env_cache_valid = false;

char cal_cache_sensor[72] = "";
char cal_cache_edit_value[20] = "";
int cal_cache_pending_mode = -1;
int cal_cache_known_altitude = -10000;
bool cal_cache_valid = false;

void use_decimal_comma(char* text)
{
    for (char* cursor = text; cursor != nullptr; )
    {
        cursor = strchr(cursor, '.');
        if (cursor == nullptr)
            break;
        *cursor = ',';
        ++cursor;
    }
}

void draw_environment_card(
    int x,
    int y,
    int w,
    int h,
    const char* label,
    uint16_t accent
)
{
    using namespace arepo::display;
    fill_round_rect(x, y, w, h, 10, ENV_CARD);
    draw_home_rounded_border_3(x, y, w, h, 10, C_LINE);
    fill_round_rect(x + 12, y + 9, 26, 3, 2, accent);
    draw_text(x + 12, y + 18, label, C_MUTED, ENV_CARD, 1);
}

void draw_environment_field(
    int x,
    int y,
    int w,
    int h,
    const char* value,
    char* cache,
    size_t cache_size,
    uint16_t color,
    uint8_t scale,
    uint16_t background,
    bool force
)
{
    if (!force && strcmp(value, cache) == 0)
        return;

    arepo::display::fill_rect(x, y, w, h, background);
    arepo::display::draw_text(
        x,
        y,
        value,
        color,
        background,
        scale
    );
    snprintf(cache, cache_size, "%s", value);
}

void draw_environment_static()
{
    using namespace arepo::display;

    draw_environment_card(18, 54, 140, 58, "TEMPERATURA", C_GOOD);
    draw_environment_card(170, 54, 140, 58, "PRESSAO REAL", C_SELECT);
    draw_environment_card(322, 54, 140, 58, "REF. MAR", C_WARN);

    fill_round_rect(18, 114, 444, 118, 12, ENV_CARD);
    draw_home_rounded_border_3(18, 114, 444, 118, 12, C_LINE);
    fill_round_rect(32, 127, 34, 4, 2, C_SELECT);
    draw_text(32, 138, "ALTIMETRO BAROMETRICO", C_MUTED, ENV_CARD, 1);
    draw_text(32, 157, "VARIACAO AGORA", C_TEXT, ENV_CARD, 1);
    draw_text(254, 138, "FAIXA DOS ULTIMOS 5 MIN", C_MUTED, ENV_CARD, 1);
    draw_text(254, 164, "MIN", C_TEXT, ENV_CARD, 1);
    draw_text(254, 194, "MAX", C_TEXT, ENV_CARD, 1);

    draw_button(258, 272, 204, 36, "ALTERAR MODO", true);
    draw_text(18, 284, "ENC/JOY: ABRIR", C_MUTED, C_BG, 1);
}

void draw_environment_dynamic(bool force = false)
{
    using namespace arepo::display;
    const auto& h = arepo::hardware::state();
    force = force || !env_cache_valid;

    char temperature[16];
    char pressure[20];
    char reference[20];
    char altitude[20];
    char variation_now[16];
    char minimum[16];
    char maximum[16];

    snprintf(
        temperature,
        sizeof(temperature),
        h.bmp_valid ? "%5.1f C" : " --,- C",
        h.temperature_c
    );
    snprintf(
        pressure,
        sizeof(pressure),
        h.bmp_valid ? "%6.1f" : "  --,-",
        h.pressure_hpa
    );
    snprintf(reference, sizeof(reference), "%6.1f", h.sea_level_hpa);
    snprintf(
        altitude,
        sizeof(altitude),
        h.bmp_valid ? "ALT. EST. %+.0f m" : "ALT. EST. ---- m",
        h.altitude_m
    );
    snprintf(
        variation_now,
        sizeof(variation_now),
        h.bmp_valid ? "%+4.0f m" : "  -- m",
        h.variation_now_m
    );
    snprintf(
        minimum,
        sizeof(minimum),
        h.bmp_valid ? "%+4.0f m" : "  -- m",
        h.variation_min_m
    );
    snprintf(
        maximum,
        sizeof(maximum),
        h.bmp_valid ? "%+4.0f m" : "  -- m",
        h.variation_max_m
    );

    use_decimal_comma(temperature);
    use_decimal_comma(pressure);
    use_decimal_comma(reference);

    draw_environment_field(
        30, 82, 116, 22,
        temperature,
        env_cache_temperature,
        sizeof(env_cache_temperature),
        h.bmp_valid ? C_GOOD : C_WARN,
        2, ENV_CARD, force
    );
    draw_environment_field(
        182, 82, 116, 22,
        pressure,
        env_cache_pressure,
        sizeof(env_cache_pressure),
        h.bmp_valid ? C_TEXT : C_WARN,
        2, ENV_CARD, force
    );
    draw_environment_field(
        334, 82, 116, 22,
        reference,
        env_cache_reference,
        sizeof(env_cache_reference),
        C_WARN,
        2, ENV_CARD, force
    );

    draw_environment_field(
        32, 178, 190, 32,
        variation_now,
        env_cache_now,
        sizeof(env_cache_now),
        h.bmp_valid ? C_GOOD : C_WARN,
        3, ENV_CARD, force
    );
    draw_environment_field(
        292, 160, 150, 23,
        minimum,
        env_cache_minimum,
        sizeof(env_cache_minimum),
        h.bmp_valid ? C_SELECT : C_WARN,
        2, ENV_CARD, force
    );
    draw_environment_field(
        292, 190, 150, 23,
        maximum,
        env_cache_maximum,
        sizeof(env_cache_maximum),
        h.bmp_valid ? C_GOOD : C_WARN,
        2, ENV_CARD, force
    );

    char mode_line[48];
    snprintf(
        mode_line,
        sizeof(mode_line),
        "MODO: %s  |  %s",
        arepo::hardware::environment_reference_mode_text(
            h.reference_mode
        ),
        altitude
    );
    draw_environment_field(
        18, 238, 444, 13,
        mode_line,
        env_cache_mode,
        sizeof(env_cache_mode),
        C_TEXT,
        1, C_BG, force
    );

    char history_line[72];
    const char* sd_text =
        arepo::storage::ready()
            ? (
                h.history_log_attempted && !h.history_log_ok
                    ? "LOG SD FALHOU"
                    : "LOG SD PRONTO"
            )
            : "SEM SD - RAM ATIVA";

    if (h.history_window_ready)
    {
        snprintf(
            history_line,
            sizeof(history_line),
            "JANELA 5 MIN COMPLETA  |  %s",
            sd_text
        );
    }
    else
    {
        snprintf(
            history_line,
            sizeof(history_line),
            "COLETANDO %u/5 MIN  |  %s",
            static_cast<unsigned>(h.history_minutes),
            sd_text
        );
    }

    draw_environment_field(
        18, 253, 444, 13,
        history_line,
        env_cache_history,
        sizeof(env_cache_history),
        h.bmp_valid ? C_MUTED : C_WARN,
        1, C_BG, force
    );

    env_cache_valid = true;
}

void draw_environment_screen()
{
    using namespace arepo::display;
    fill_screen(C_BG);
    draw_header();
    draw_environment_static();
    env_cache_valid = false;
    draw_environment_dynamic(true);
}

void environment_mode_button_label(
    int index,
    char* label,
    size_t label_size
)
{
    const auto& a = arepo::app::state();
    const bool pending =
        a.pending_environment_mode == static_cast<uint8_t>(index);
    const char* marker = pending ? "> " : "  ";

    if (index == 0)
    {
        snprintf(label, label_size, "%sPADRAO ISA  1013,25 hPa", marker);
    }
    else if (index == 1)
    {
        snprintf(label, label_size, "%sZERO LOCAL  PRESSAO ATUAL", marker);
    }
    else
    {
        snprintf(
            label,
            label_size,
            "%sALTITUDE CONHECIDA  %.0f m",
            marker,
            a.environment_known_altitude_m
        );
    }
}

void draw_environment_calibration_button(int index, bool selected)
{
    char label[52];

    if (index >= 0 && index <= 2)
    {
        environment_mode_button_label(index, label, sizeof(label));
        draw_button(32, 88 + index * 40, 416, 34, label, selected);
    }
    else if (index == 3)
    {
        draw_button(32, 266, 196, 38, "APLICAR MODO", selected);
    }
    else if (index == 4)
    {
        draw_button(252, 266, 196, 38, "CANCELAR", selected);
    }
}

void draw_environment_calibration_buttons()
{
    const auto& a = arepo::app::state();
    for (int i = 0; i < 5; ++i)
        draw_environment_calibration_button(i, a.environment_cal_action == i);
}

void draw_environment_calibration_selection()
{
    const auto& a = arepo::app::state();

    if (a.environment_altitude_edit)
        return;

    if (
        a.previous_environment_cal_action >= 0 &&
        a.previous_environment_cal_action < 5
    )
    {
        draw_environment_calibration_button(
            a.previous_environment_cal_action,
            false
        );
    }

    draw_environment_calibration_button(
        a.environment_cal_action,
        true
    );
}

void draw_environment_calibration_dynamic(bool force = false)
{
    using namespace arepo::display;
    const auto& a = arepo::app::state();
    const auto& h = arepo::hardware::state();
    force = force || !cal_cache_valid;

    if (a.environment_altitude_edit)
    {
        char value[20];
        snprintf(
            value,
            sizeof(value),
            "%+6.0f m",
            a.environment_known_altitude_m
        );
        draw_environment_field(
            126, 126, 250, 42,
            value,
            cal_cache_edit_value,
            sizeof(cal_cache_edit_value),
            C_GOOD,
            4, ENV_CARD, force
        );
        cal_cache_valid = true;
        return;
    }

    const int known_altitude =
        static_cast<int>(lroundf(a.environment_known_altitude_m));
    if (
        force ||
        cal_cache_pending_mode != a.pending_environment_mode ||
        cal_cache_known_altitude != known_altitude
    )
    {
        if (cal_cache_pending_mode >= 0 && cal_cache_pending_mode <= 2)
        {
            draw_environment_calibration_button(
                cal_cache_pending_mode,
                a.environment_cal_action == cal_cache_pending_mode
            );
        }
        draw_environment_calibration_button(
            a.pending_environment_mode,
            a.environment_cal_action == a.pending_environment_mode
        );
        cal_cache_pending_mode = a.pending_environment_mode;
        cal_cache_known_altitude = known_altitude;
    }

    char sensor[72];
    if (h.bmp_valid)
    {
        snprintf(
            sensor,
            sizeof(sensor),
            "PRESSAO %.1f hPa  |  TEMP %.1f C  |  REF %.2f hPa",
            h.pressure_hpa,
            h.temperature_c,
            h.sea_level_hpa
        );
        use_decimal_comma(sensor);
    }
    else
    {
        snprintf(sensor, sizeof(sensor), "BMP280 INDISPONIVEL");
    }

    draw_environment_field(
        32, 222, 416, 14,
        sensor,
        cal_cache_sensor,
        sizeof(cal_cache_sensor),
        h.bmp_valid ? C_GOOD : C_WARN,
        1, C_BG, force
    );

    draw_environment_field(
        32, 240, 416, 14,
        "ESCOLHER NAO ALTERA: USE APLICAR",
        env_cache_altitude,
        sizeof(env_cache_altitude),
        C_WARN,
        1, C_BG, force
    );

    cal_cache_valid = true;
}

void draw_environment_altitude_editor()
{
    using namespace arepo::display;
    fill_screen(C_BG);
    draw_header();

    fill_round_rect(32, 56, 416, 166, 12, ENV_CARD);
    draw_home_rounded_border_3(32, 56, 416, 166, 12, C_LINE);
    fill_round_rect(48, 70, 36, 4, 2, C_SELECT);
    draw_text(48, 84, "INFORME A ALTITUDE CONHECIDA", C_TEXT, ENV_CARD, 2);
    draw_text(48, 176, "GIRO: +/-1 m   JOY CIMA/BAIXO: +/-10 m", C_MUTED, ENV_CARD, 1);
    draw_text(48, 194, "PRESSIONE PARA CONFIRMAR", C_GOOD, ENV_CARD, 1);

    draw_button(32, 260, 116, 42, "-10 m", false);
    draw_button(158, 260, 164, 42, "CONFIRMAR", true);
    draw_button(332, 260, 116, 42, "+10 m", false);

    cal_cache_edit_value[0] = '\0';
    cal_cache_valid = false;
    draw_environment_calibration_dynamic(true);
}

void draw_environment_calibration_screen()
{
    using namespace arepo::display;
    const auto& a = arepo::app::state();

    if (a.environment_altitude_edit)
    {
        draw_environment_altitude_editor();
        return;
    }

    fill_screen(C_BG);
    draw_header();

    fill_round_rect(32, 54, 416, 24, 8, ENV_CARD);
    draw_home_rounded_border_3(32, 54, 416, 24, 8, C_LINE);
    draw_text(78, 62, "MODO DE REFERENCIA BAROMETRICA", C_TEXT, ENV_CARD, 1);

    draw_environment_calibration_buttons();
    draw_text(32, 210, "MOVIMENTO SO NAVEGA; NAO MUDA O MODO", C_MUTED, C_BG, 1);

    cal_cache_sensor[0] = '\0';
    cal_cache_pending_mode = -1;
    cal_cache_known_altitude = -10000;
    cal_cache_valid = false;
    draw_environment_calibration_dynamic(true);
}
const char* sound_button_label(int index)
{
    static const char* labels[5] =
        {"", "", "TESTE COMANDO", "TESTE ERRO", "TESTE ALARME"};
    if (index == 0)
        return arepo::sound::state().enabled ? "INTERFACE: LIGADA" : "INTERFACE: SILENCIOSA";
    if (index == 1)
        return arepo::sound::state().alarm_enabled ? "ALARME: SONORO" : "ALARME: SILENCIOSO";
    return labels[index];
}

void draw_sound_button(int index, bool selected)
{
    draw_button(42, 58 + index * 43, 396, 35, sound_button_label(index), selected);
}

void draw_sound_status()
{
    using namespace arepo::display;
    const bool playing = arepo::sound::state().playing;
    fill_rect(42, 278, 396, 26, C_BG);
    draw_text(42, 284,
        playing ? "REPRODUZINDO..." : "ALARME E INTERFACE SAO INDEPENDENTES",
        playing ? C_GOOD : C_MUTED, C_BG, 1);
}

void draw_sound_selection()
{
    const auto& a = arepo::app::state();
    if (a.previous_sound_action >= 0 && a.previous_sound_action < 5)
        draw_sound_button(a.previous_sound_action, false);
    draw_sound_button(a.sound_action, true);
    draw_sound_status();
}

void draw_sound_dynamic()
{
    const auto& a = arepo::app::state();
    draw_sound_button(0, a.sound_action == 0);
    draw_sound_button(1, a.sound_action == 1);
    draw_sound_status();
}

void draw_sound_screen()
{
    using namespace arepo::display;
    fill_screen(C_BG);
    draw_header();
    for (int i = 0; i < 5; ++i)
        draw_sound_button(i, arepo::app::state().sound_action == i);
    draw_sound_status();
}
bool calendar_leap_year(int year)
{
    return (year % 4 == 0 && year % 100 != 0) ||
           (year % 400 == 0);
}

int calendar_days_in_month(int year, int month)
{
    static const uint8_t days[12] =
        {31,28,31,30,31,30,31,31,30,31,30,31};
    if (month == 2 && calendar_leap_year(year))
        return 29;
    return days[month - 1];
}

int calendar_first_weekday(int year, int month)
{
    if (month < 3)
    {
        month += 12;
        --year;
    }
    const int k = year % 100;
    const int j = year / 100;
    const int h = (1 + (13 * (month + 1)) / 5 + k + k / 4 + j / 4 + 5 * j) % 7;
    return (h + 6) % 7;
}

void draw_calendar_body()
{
    using namespace arepo::display;
    fill_rect(0, 52, WIDTH, HEIGHT - 52, C_BG);

    const auto& a = arepo::app::state();
    static const char* months[12] =
    {
        "JANEIRO", "FEVEREIRO", "MARCO", "ABRIL", "MAIO", "JUNHO",
        "JULHO", "AGOSTO", "SETEMBRO", "OUTUBRO", "NOVEMBRO", "DEZEMBRO"
    };
    static const char* week[7] = {"DOM", "SEG", "TER", "QUA", "QUI", "SEX", "SAB"};

    draw_text(28, 57, "<", C_SELECT, C_BG, 2);
    draw_text(438, 57, ">", C_SELECT, C_BG, 2);

    char heading[28];
    snprintf(heading, sizeof(heading), "%s %04d", months[a.calendar_month - 1], a.calendar_year);
    const int heading_x = max(70, (WIDTH - static_cast<int>(strlen(heading)) * 12) / 2);
    draw_text(heading_x, 57, heading, C_TEXT, C_BG, 2);

    constexpr int GRID_X = 18;
    constexpr int CELL_W = 63;
    constexpr int GRID_Y = 111;
    constexpr int CELL_H = 25;

    for (int col = 0; col < 7; ++col)
        draw_text(GRID_X + col * CELL_W + 18, 91, week[col], col == 0 ? C_WARN : C_MUTED, C_BG, 1);

    time_t now = time(nullptr);
    struct tm today_info = {};
    bool time_valid = now >= 1700000000;
    if (time_valid)
        localtime_r(&now, &today_info);

    const int first = calendar_first_weekday(a.calendar_year, a.calendar_month);
    const int days = calendar_days_in_month(a.calendar_year, a.calendar_month);

    for (int day = 1; day <= days; ++day)
    {
        const int slot = first + day - 1;
        const int col = slot % 7;
        const int row = slot / 7;
        const int x = GRID_X + col * CELL_W;
        const int y = GRID_Y + row * CELL_H;
        const bool today =
            time_valid &&
            a.calendar_year == today_info.tm_year + 1900 &&
            a.calendar_month == today_info.tm_mon + 1 &&
            day == today_info.tm_mday;

        const bool selected = day == a.calendar_selected_day;
        const bool reminder = arepo::storage::calendar_event_exists(a.calendar_year, a.calendar_month, day);

        if (today)
            fill_round_rect(x + 9, y - 4, 38, 22, 5, C_SELECT);
        if (selected)
            draw_round_rect(x + 7, y - 6, 42, 25, 5, today ? C_TEXT : C_WARN);
        if (reminder)
            fill_rect(x + 50, y + 9, 5, 5, C_GOOD);

        char number[4];
        snprintf(number, sizeof(number), "%d", day);
        draw_text(
            x + (day < 10 ? 25 : 21), y,
            number,
            today ? C_BG : (col == 0 ? C_WARN : C_TEXT),
            today ? C_SELECT : C_BG,
            1
        );
    }

    draw_text(18, 266, a.calendar_status, C_GOOD, C_BG, 1);
    draw_text(18, 287, "JOY: MES/ANO  ENC: DIA/MARCAR  TOQUE: HOJE/MARCAR", C_MUTED, C_BG, 1);
}

void draw_calendar_screen()
{
    using namespace arepo::display;
    fill_screen(C_BG);
    draw_header();
    draw_calendar_body();
}

void draw_storage_actions()
{
    using namespace arepo::display;

    const auto& app =
        arepo::app::state();

    draw_button(
        54,
        247,
        172,
        51,
        "RETEST",
        app.storage_action == 0
    );

    draw_button(
        254,
        247,
        172,
        51,
        "BACK",
        app.storage_action == 1
    );
}

void draw_storage_screen()
{
    using namespace arepo::display;

    fill_screen(C_BG);
    draw_header();

    const auto& storage =
        arepo::storage::state();

    const auto& app =
        arepo::app::state();

    const bool good =
        arepo::storage::ready();

    draw_text(
        20,
        66,
        "MICROSD / SHARED SPI",
        C_TEXT,
        C_BG,
        2
    );

    draw_text(
        20,
        96,
        "STATUS:",
        C_MUTED,
        C_BG,
        2
    );

    draw_text(
        144,
        96,
        storage.last_result,
        good
            ? C_GOOD
            : C_WARN,
        C_BG,
        2
    );

    draw_text(
        20,
        124,
        "TYPE:",
        C_MUTED,
        C_BG,
        2
    );

    draw_text(
        144,
        124,
        arepo::storage::card_type_text(),
        C_TEXT,
        C_BG,
        2
    );

    char card_size[24];
    char total_size[24];
    char used_size[24];

    format_mib(
        storage.card_size_bytes,
        card_size,
        sizeof(card_size)
    );

    format_mib(
        storage.total_bytes,
        total_size,
        sizeof(total_size)
    );

    format_mib(
        storage.used_bytes,
        used_size,
        sizeof(used_size)
    );

    draw_text(20, 152, "CARD:", C_MUTED, C_BG, 2);
    draw_text(144, 152, card_size, C_TEXT, C_BG, 2);

    draw_text(20, 180, "TOTAL:", C_MUTED, C_BG, 2);
    draw_text(144, 180, total_size, C_TEXT, C_BG, 2);

    draw_text(20, 208, "USED:", C_MUTED, C_BG, 2);
    draw_text(144, 208, used_size, C_TEXT, C_BG, 2);

    draw_text(
        310,
        124,
        storage.read_write_ok
            ? "R/W OK"
            : "R/W --",
        storage.read_write_ok
            ? C_GOOD
            : C_WARN,
        C_BG,
        2
    );

    draw_text(
        310,
        152,
        storage.structure_ready
            ? "DIRS OK"
            : "DIRS --",
        storage.structure_ready
            ? C_GOOD
            : C_WARN,
        C_BG,
        2
    );

    draw_text(
        310,
        180,
        "CS GPIO21",
        C_MUTED,
        C_BG,
        1
    );

    draw_text(
        310,
        198,
        "SPI 16MHZ",
        C_MUTED,
        C_BG,
        1
    );

    draw_button(
        54,
        247,
        172,
        51,
        "RETEST",
        app.storage_action == 0
    );

    draw_button(
        254,
        247,
        172,
        51,
        "BACK",
        app.storage_action == 1
    );
}

void draw_image_lab()
{
    using namespace arepo::display;

    fill_screen(C_BG);
    draw_header();

    const auto& images =
        arepo::images::state();

    const auto& app =
        arepo::app::state();

    draw_text(
        16,
        58,
        "IMAGE ENGINE / PSRAM CACHE",
        C_TEXT,
        C_BG,
        2
    );

    // Preview rectangle is always fixed. A missing image shows an empty panel.
    fill_rect(
        80,
        78,
        arepo::images::THUMBNAIL_W,
        arepo::images::THUMBNAIL_H,
        0x0841
    );

    if (!arepo::images::draw_preview_thumbnail(80, 78))
    {
        draw_text(
            124,
            145,
            "NO PREVIEW CACHE",
            C_WARN,
            0x0841,
            2
        );

        draw_text(
            112,
            178,
            "COPY TEST FILES TO SD",
            C_MUTED,
            0x0841,
            1
        );
    }

    char meta[128];

    snprintf(
        meta,
        sizeof(meta),
        "%s  SRC:%ux%u  CACHE:%uKB",
        images.last_result,
        images.preview_source_w,
        images.preview_source_h,
        static_cast<unsigned>(
            arepo::images::total_cache_bytes() /
            1024
        )
    );

    fill_rect(
        12,
        238,
        456,
        16,
        C_BG
    );

    draw_text(
        16,
        240,
        meta,
        images.preview_loaded
            ? C_GOOD
            : C_WARN,
        C_BG,
        1
    );

    draw_button(
        39,
        258,
        126,
        46,
        "PNG",
        app.image_action == 0
    );

    draw_button(
        177,
        258,
        126,
        46,
        "JPEG",
        app.image_action == 1
    );

    draw_button(
        315,
        258,
        126,
        46,
        "BACK",
        app.image_action == 2
    );
}


constexpr uint16_t CLOCK_PANEL =
    0x08E7;

constexpr uint16_t CLOCK_PANEL_SOFT =
    0x1169;

constexpr uint16_t CLOCK_ACCENT =
    0x063F;

constexpr uint16_t CLOCK_ACCENT_DARK =
    0x02DC;

constexpr uint16_t CLOCK_ALERT =
    0xFA68;

void draw_centered_text(
    const String& text,
    int y,
    uint8_t scale,
    uint16_t color,
    uint16_t background
)
{
    const int width =
        text.length() *
        6 *
        scale;

    const int x =
        max(
            0,
            (
                arepo::display::WIDTH -
                width
            ) / 2
        );

    arepo::display::draw_text(
        x,
        y,
        text.c_str(),
        color,
        background,
        scale
    );
}

void draw_clock_back()
{
    // BACK lives in the Clock control area; the status bar is never reused.
}

void draw_clock_tabs()
{
    using namespace arepo::display;
    using namespace arepo::clock_app;

    constexpr int START_X = 8;
    constexpr int TAB_Y = 54;
    constexpr int TAB_W = 112;
    constexpr int TAB_H = 26;
    constexpr int GAP = 5;

    const auto& c =
        state();

    for (int i = 0; i < 4; ++i)
    {
        const int x =
            START_X +
            i * (TAB_W + GAP);

        const bool selected =
            i ==
            static_cast<int>(
                c.tab
            );

        const uint16_t bg =
            selected
            ? CLOCK_ACCENT_DARK
            : CLOCK_PANEL_SOFT;

        fill_rect(
            x,
            TAB_Y,
            TAB_W,
            TAB_H,
            bg
        );

        const uint16_t border =
            selected
            ? CLOCK_ACCENT
            : C_LINE;

        fill_rect(x, TAB_Y, TAB_W, 2, border);
        fill_rect(x, TAB_Y + TAB_H - 2, TAB_W, 2, border);
        fill_rect(x, TAB_Y, 2, TAB_H, border);
        fill_rect(x + TAB_W - 2, TAB_Y, 2, TAB_H, border);

        const char* label =
            tab_name(
                static_cast<Tab>(i)
            );

        int chars = 0;
        for (const char* p = label; *p; ++p)
            ++chars;

        draw_text(
            x + (TAB_W - chars * 6) / 2,
            TAB_Y + 9,
            label,
            selected
            ? C_TEXT
            : C_MUTED,
            bg,
            1
        );
    }

    draw_clock_back();

    clear_tabs_dirty();
}

void draw_clock_main_panel_static()
{
    using namespace arepo::display;
    using namespace arepo::clock_app;

    fill_rect(
        18,
        84,
        444,
        109,
        CLOCK_PANEL
    );

    fill_rect(
        18,
        84,
        444,
        2,
        CLOCK_ACCENT_DARK
    );

    const char* caption = "";

    switch (state().tab)
    {
        case Tab::Time:
            caption = "DIGITAL CLOCK";
            break;

        case Tab::Stopwatch:
            caption = "PRECISION STOPWATCH";
            break;

        case Tab::Timer:
            caption = "COUNTDOWN TIMER";
            break;

        case Tab::Alarm:
            caption = "VISUAL ALARM - NO BUZZER";
            break;

        default:
            break;
    }

    draw_text(
        31,
        88,
        caption,
        C_MUTED,
        CLOCK_PANEL,
        1
    );
}

void draw_clock_action_button(
    int index,
    int x,
    int y,
    int w,
    const char* label,
    uint16_t active_color
)
{
    using namespace arepo::display;
    using namespace arepo::clock_app;

    const bool selected =
        index ==
        state().control_selected;

    const uint16_t bg =
        selected
        ? active_color
        : CLOCK_PANEL_SOFT;

    fill_rect(
        x,
        y,
        w,
        32,
        bg
    );

    const uint16_t border =
        selected
        ? C_TEXT
        : C_LINE;

    fill_rect(x, y, w, 2, border);
    fill_rect(x, y + 30, w, 2, border);
    fill_rect(x, y, 2, 32, border);
    fill_rect(x + w - 2, y, 2, 32, border);

    int chars = 0;
    for (const char* p = label; *p; ++p)
        ++chars;

    draw_text(
        x + (w - chars * 6) / 2,
        y + 12,
        label,
        selected
        ? C_TEXT
        : C_MUTED,
        bg,
        1
    );
}

void draw_clock_controls()
{
    using namespace arepo::display;
    using namespace arepo::clock_app;

    // Clear only lower control area.
    fill_rect(
        0,
        194,
        WIDTH,
        HEIGHT - 194,
        C_BG
    );

    const auto& c =
        state();

    switch (c.tab)
    {
        case Tab::Time:
            draw_text(
                30,
                224,
                "",
                C_MUTED,
                C_BG,
                1
            );
            break;

        case Tab::Stopwatch:
            draw_clock_action_button(
                0,
                70,
                224,
                160,
                c.stopwatch_running
                ? "PAUSE"
                : "START",
                CLOCK_ACCENT_DARK
            );

            draw_clock_action_button(
                1,
                250,
                224,
                160,
                "RESET",
                0x79E6
            );
            break;

        case Tab::Timer:
            draw_clock_action_button(
                0,
                24,
                207,
                210,
                "- 1 MIN",
                CLOCK_ACCENT_DARK
            );

            draw_clock_action_button(
                1,
                246,
                207,
                210,
                c.timer_running
                ? "PAUSE"
                : "START",
                CLOCK_ACCENT_DARK
            );

            draw_clock_action_button(
                2,
                24,
                245,
                210,
                "+ 1 MIN",
                CLOCK_ACCENT_DARK
            );

            draw_clock_action_button(
                3,
                246,
                245,
                210,
                "RESET",
                0x79E6
            );
            break;

        case Tab::Alarm:
            draw_clock_action_button(
                0,
                24,
                207,
                210,
                "HOUR +",
                CLOCK_ACCENT_DARK
            );

            draw_clock_action_button(
                1,
                246,
                207,
                210,
                "MIN + 5",
                CLOCK_ACCENT_DARK
            );

            draw_clock_action_button(
                2,
                24,
                245,
                210,
                c.alarm_enabled
                ? "ALARM ON"
                : "ALARM OFF",
                c.alarm_enabled
                ? 0x23E9
                : CLOCK_ACCENT_DARK
            );

            draw_clock_action_button(
                3,
                246,
                245,
                210,
                c.visual_alert
                ? "DISMISS"
                : "TEST ALERT",
                c.visual_alert
                ? CLOCK_ALERT
                : CLOCK_ACCENT_DARK
            );
            break;

        default:
            break;
    }

    // Arepo shell BACK target for encoder/joystick users.
    const int back_index =
        action_count(c.tab);

    const bool back_selected =
        c.control_selected ==
        back_index;

    fill_rect(
        386,
        286,
        80,
        24,
        back_selected
        ? CLOCK_ACCENT_DARK
        : 0x1082
    );

    draw_text(
        402,
        294,
        "BACK",
        back_selected
        ? C_TEXT
        : C_MUTED,
        back_selected
        ? CLOCK_ACCENT_DARK
        : 0x1082,
        1
    );

    draw_text(
        14,
        294,
        "",
        C_MUTED,
        C_BG,
        1
    );

    clear_controls_dirty();
}

void draw_clock_dynamic()
{
    using namespace arepo::display;
    using namespace arepo::clock_app;

    const String main =
        main_text();

    const String secondary =
        secondary_text();

    const String source =
        source_text();

    fill_rect(
        30,
        104,
        420,
        50,
        CLOCK_PANEL
    );

    draw_centered_text(
        main,
        suggested_main_scale() >= 6
        ? 107
        : 114,
        suggested_main_scale(),
        suggested_main_color(),
        CLOCK_PANEL
    );

    fill_rect(
        30,
        160,
        420,
        17,
        CLOCK_PANEL
    );

    draw_centered_text(
        secondary,
        163,
        1,
        C_MUTED,
        CLOCK_PANEL
    );

    fill_rect(
        30,
        181,
        420,
        10,
        CLOCK_PANEL
    );

    draw_centered_text(
        source,
        181,
        1,
        C_MUTED,
        CLOCK_PANEL
    );

    clear_dynamic_dirty();
}

void draw_clock_full()
{
    using namespace arepo::display;

    fill_screen(C_BG);

    draw_header();
    draw_clock_tabs();
    draw_clock_main_panel_static();
    draw_clock_controls();
    draw_clock_dynamic();

    arepo::clock_app::clear_full_dirty();
}

void update_clock_regions()
{
    const auto& c =
        arepo::clock_app::state();

    if (c.full_dirty)
    {
        draw_clock_full();
        return;
    }

    if (c.tabs_dirty)
    {
        draw_clock_tabs();

        // Tab change changes caption, controls and dynamic content.
        draw_clock_main_panel_static();
    }

    if (c.controls_dirty)
        draw_clock_controls();

    if (c.dynamic_dirty)
        draw_clock_dynamic();
}


bool screen_uses_bottom_back()
{
    using Screen = arepo::app::Screen;

    switch (arepo::app::state().screen)
    {
        case Screen::Phone:
        case Screen::WifiNetworks:
        case Screen::WifiApDetails:
        case Screen::Media:
        case Screen::Inbox:
        case Screen::InboxDetail:
        case Screen::IrMenu:
            return true;

        default:
            return false;
    }
}

void draw_top_back()
{
    if (!screen_uses_bottom_back())
        return;

    using namespace arepo::display;
    constexpr int x = 384;
    constexpr int y = 286;
    constexpr int w = 88;
    constexpr int h = 26;
    constexpr uint16_t bg = 0x1082;

    fill_round_rect(x, y, w, h, 7, bg);
    draw_round_rect(x, y, w, h, 7, C_LINE);
    draw_text(x + 19, y + 10, "VOLTAR", C_TEXT, bg, 1);
}

void draw_status_button(
    int x,
    int y,
    int w,
    int h,
    const char* label,
    bool selected
)
{
    using namespace arepo::display;

    const uint16_t bg =
        selected
        ? 0x02DC
        : 0x1082;

    fill_rect(x, y, w, h, bg);

    const uint16_t border =
        selected
        ? C_SELECT
        : C_LINE;

    fill_rect(x, y, w, 2, border);
    fill_rect(x, y + h - 2, w, 2, border);
    fill_rect(x, y, 2, h, border);
    fill_rect(x + w - 2, y, 2, h, border);

    int chars = 0;
    for (const char* p = label; *p; ++p)
        ++chars;

    int control = -1;
    if (strcmp(label, "PREV") == 0) control = static_cast<int>(arepo::images::ControlIcon::Previous);
    else if (strcmp(label, "NEXT") == 0) control = static_cast<int>(arepo::images::ControlIcon::Next);
    else if (strcmp(label, "PLAY/PAUSE") == 0) control = static_cast<int>(arepo::images::ControlIcon::Play);
    if (control >= 0 && h >= 32 && w >= 32 &&
        arepo::images::draw_control_icon(static_cast<arepo::images::ControlIcon>(control),
            x + (w - 32) / 2, y + (h - 32) / 2))
        return;

    draw_text(
        x + max(4, (w - chars * 6) / 2),
        y + (h - 8) / 2,
        label,
        selected ? C_TEXT : C_MUTED,
        bg,
        1
    );
}

void draw_phone_screen()
{
    using namespace arepo::display;

    fill_screen(C_BG);
    draw_header();
    draw_top_back();

    const auto& p =
        arepo::phone::state();

    draw_text(
        18, 60,
        "PHONE LINK / BLE UART",
        C_TEXT, C_BG, 2
    );

    draw_text(
        18, 92,
        "BLE LINK",
        C_MUTED, C_BG, 1
    );

    draw_text(
        150, 88,
        p.link_connected ? "CONNECTED" : "ADVERTISING",
        p.link_connected ? C_GOOD : C_WARN,
        C_BG, 2
    );

    draw_text(
        18, 122,
        "APP",
        C_MUTED, C_BG, 1
    );

    draw_text(
        150, 118,
        p.app_active ? "ACTIVE" : "WAITING",
        p.app_active ? C_GOOD : C_WARN,
        C_BG, 2
    );

    draw_text(
        18, 152,
        "DEVICE",
        C_MUTED, C_BG, 1
    );

    draw_text(
        150, 148,
        p.device_name.length()
            ? p.device_name.c_str()
            : "--",
        C_TEXT, C_BG, 2
    );

    char battery[32];

    snprintf(
        battery,
        sizeof(battery),
        "%d%% %s",
        p.battery,
        p.charging_state.c_str()
    );

    draw_text(
        18, 182,
        "BATTERY",
        C_MUTED, C_BG, 1
    );

    draw_text(
        150, 178,
        battery,
        C_TEXT, C_BG, 2
    );

    char counters[80];

    snprintf(
        counters,
        sizeof(counters),
        "RX:%lu TX:%lu LAST:%s",
        static_cast<unsigned long>(p.rx_count),
        static_cast<unsigned long>(p.tx_count),
        p.last_packet_type.c_str()
    );

    draw_text(
        18, 215,
        counters,
        C_MUTED, C_BG, 1
    );

    draw_text(
        18,
        260,
        p.link_connected
        ? "PHONE LINK READY"
        : "OPEN THE ANDROID APP TO CONNECT",
        p.link_connected
        ? C_GOOD
        : C_MUTED,
        C_BG,
        1
    );
}

const char* wifi_state_text()
{
    using S =
        arepo::wifi_service::ConnectionState;

    switch (
        arepo::wifi_service::state()
            .connection
    )
    {
        case S::NoSaved:
            return "NO SAVED";

        case S::Connecting:
            return "CONNECTING";

        case S::Connected:
            return "CONNECTED";

        case S::Failed:
            return "FAILED";

        case S::Reconnecting:
            return "RECONNECTING";

        case S::Forgotten:
            return "FORGOTTEN";

        default:
            return "OFFLINE";
    }
}

void draw_wifi_screen()
{
    using namespace arepo::display;

    fill_screen(C_BG);
    draw_header();
    draw_top_back();

    const auto& w =
        arepo::wifi_service::state();

    draw_text(
        18, 55,
        "WI-FI / COOPERATIVE SERVICE",
        C_TEXT, C_BG, 2
    );

    draw_text(
        18, 88,
        "STATUS",
        C_MUTED, C_BG, 1
    );

    draw_text(
        130, 84,
        wifi_state_text(),
        w.connected ? C_GOOD : C_WARN,
        C_BG, 2
    );

    draw_text(
        18, 116,
        "SSID",
        C_MUTED, C_BG, 1
    );

    draw_text(
        130, 112,
        (
            w.connected
            ? w.connected_ssid
            : w.saved_ssid
        ).c_str(),
        C_TEXT, C_BG, 2
    );

    draw_text(
        18, 144,
        "IP",
        C_MUTED, C_BG, 1
    );

    draw_text(
        130, 140,
        w.ip.c_str(),
        C_TEXT, C_BG, 2
    );

    draw_text(
        18, 172,
        "NTP",
        C_MUTED, C_BG, 1
    );

    draw_text(
        130, 168,
        w.ntp_status.c_str(),
        w.ntp_synchronized ? C_GOOD : C_WARN,
        C_BG, 2
    );

    char scan[64];

    snprintf(
        scan,
        sizeof(scan),
        "SCAN: %s / %d AP",
        w.scan_running ? "RUNNING" : "READY",
        w.scan_count
    );

    draw_text(
        18, 205,
        scan,
        C_MUTED, C_BG, 1
    );

    const char* labels[] =
    {
        (
            w.scan_ready &&
            !w.scan_running &&
            w.scan_count > 0
        )
        ? "NETWORKS"
        : "SCAN",
        "CONNECT",
        "FORGET",
        "BACK"
    };

    for (int i = 0; i < 4; ++i)
    {
        draw_status_button(
            4 + i * 119,
            252,
            113,
            48,
            labels[i],
            arepo::app::state()
                .wifi_action == i
        );
    }
}



constexpr int WIFI_ANALYZER_VISIBLE_ROWS = 5;

String wifi_ap_display_ssid(
    const arepo::wifi_service::AccessPoint& ap
)
{
    if (ap.ssid.length() == 0)
        return "<HIDDEN>";

    if (ap.ssid.length() <= 28)
        return ap.ssid;

    return
        ap.ssid.substring(0, 25) +
        "...";
}

int wifi_rssi_percent(
    int32_t rssi
)
{
    // Keeps the historical analyzer scale visible in the old reference:
    // -100 dBm = 0%, -30 dBm = 100%.
    if (rssi <= -100)
        return 0;

    if (rssi >= -30)
        return 100;

    return constrain(
        static_cast<int>(
            ((rssi + 100) * 100L) /
            70L
        ),
        0,
        100
    );
}

uint8_t wifi_bssid_first_byte(
    const String& bssid
)
{
    if (bssid.length() < 2)
        return 0;

    return static_cast<uint8_t>(
        strtoul(
            bssid.substring(0, 2)
                .c_str(),
            nullptr,
            16
        )
    );
}

String wifi_oui_text(
    const String& bssid
)
{
    if (bssid.length() < 8)
        return "--:--:--";

    return bssid.substring(0, 8);
}

void draw_wifi_network_row_frame(
    int slot
)
{
    using namespace arepo::display;

    if (
        slot < 0 ||
        slot >= WIFI_ANALYZER_VISIBLE_ROWS
    )
    {
        return;
    }

    const int y =
        52 +
        slot * 43;

    constexpr uint16_t normal_bg =
        0x10E4;

    // Static card: drawn only on full screen render.
    fill_round_rect(
        10,
        y,
        460,
        39,
        7,
        normal_bg
    );

    draw_round_rect(
        10,
        y,
        460,
        39,
        7,
        C_LINE
    );
}

void draw_wifi_network_row_content(
    int index,
    int slot,
    bool selected
)
{
    using namespace arepo::display;

    const auto& w =
        arepo::wifi_service::state();

    if (
        index < 0 ||
        index >= w.scan_count ||
        slot < 0 ||
        slot >= WIFI_ANALYZER_VISIBLE_ROWS
    )
    {
        return;
    }

    const auto& ap =
        arepo::wifi_service::scan_result(
            index
        );

    const int y =
        52 +
        slot * 43;

    constexpr uint16_t bg =
        0x10E4;

    // The card itself never changes during cursor movement/scroll.
    // Clear only the narrow regions that actually contain dynamic pixels.
    fill_rect(
        18,
        y + 5,
        446,
        14,
        bg
    );

    fill_rect(
        18,
        y + 21,
        308,
        14,
        bg
    );

    // Tiny selection marker instead of repainting a 460x39 cyan card.
    fill_rect(
        13,
        y + 7,
        3,
        25,
        selected
        ? C_SELECT
        : bg
    );

    const uint16_t fg =
        selected
        ? C_SELECT
        : C_TEXT;

    const uint16_t fg2 =
        selected
        ? C_TEXT
        : C_MUTED;

    const String ssid =
        wifi_ap_display_ssid(ap);

    draw_text(
        20,
        y + 8,
        ssid.c_str(),
        fg,
        bg,
        1
    );

    char channel[16];

    snprintf(
        channel,
        sizeof(channel),
        "CH %u",
        static_cast<unsigned>(
            ap.channel
        )
    );

    draw_text(
        332,
        y + 8,
        channel,
        fg,
        bg,
        1
    );

    char signal[20];

    snprintf(
        signal,
        sizeof(signal),
        "%ld dBm",
        static_cast<long>(
            ap.rssi
        )
    );

    draw_text(
        399,
        y + 8,
        signal,
        fg,
        bg,
        1
    );

    const char* security =
        arepo::wifi_service::auth_short_name(
            ap.auth
        );

    char subtitle[44];

    snprintf(
        subtitle,
        sizeof(subtitle),
        "%s  |  SIGNAL %d%%",
        security,
        wifi_rssi_percent(
            ap.rssi
        )
    );

    draw_text(
        20,
        y + 24,
        subtitle,
        fg2,
        bg,
        1
    );
}

[[maybe_unused]] void draw_wifi_network_row(
    int index,
    int slot,
    bool selected
)
{
    draw_wifi_network_row_frame(
        slot
    );

    draw_wifi_network_row_content(
        index,
        slot,
        selected
    );
}

void draw_wifi_networks_body()
{
    const auto& w =
        arepo::wifi_service::state();

    if (w.scan_count <= 0)
        return;

    const auto& a =
        arepo::app::state();

    // Text/data-only refresh. Card geometry is intentionally untouched.
    for (
        int slot = 0;
        slot <
            WIFI_ANALYZER_VISIBLE_ROWS;
        ++slot
    )
    {
        const int index =
            a.wifi_network_first_visible +
            slot;

        if (index >= w.scan_count)
            break;

        draw_wifi_network_row_content(
            index,
            slot,
            index ==
                a.wifi_network_selected
        );
    }
}

void draw_wifi_networks_screen()
{
    using namespace arepo::display;

    fill_screen(C_BG);
    draw_header();
    draw_top_back();

    const auto& w =
        arepo::wifi_service::state();

    if (w.scan_count <= 0)
    {
        draw_text(
            18,
            76,
            "NO SCAN RESULTS",
            C_WARN,
            C_BG,
            2
        );

        draw_text(
            18,
            108,
            "BACK TO WI-FI AND RUN SCAN",
            C_MUTED,
            C_BG,
            1
        );

        return;
    }

    // Card geometry is built once.
    for (
        int slot = 0;
        slot <
            WIFI_ANALYZER_VISIBLE_ROWS;
        ++slot
    )
    {
        draw_wifi_network_row_frame(
            slot
        );
    }

    // Then only dynamic text/data is rendered.
    draw_wifi_networks_body();

    char footer[64];

    snprintf(
        footer,
        sizeof(footer),
        "%d AP  |  PRESS = DETAILS",
        w.scan_count
    );

    draw_text(
        18,
        285,
        footer,
        C_MUTED,
        C_BG,
        1
    );
}

void draw_wifi_detail_line(
    int x,
    int y,
    const char* label,
    const String& value,
    uint16_t value_color =
        C_TEXT
)
{
    using namespace arepo::display;

    draw_text(
        x,
        y,
        label,
        C_MUTED,
        C_BG,
        1
    );

    draw_text(
        x + 76,
        y,
        value.c_str(),
        value_color,
        C_BG,
        1
    );
}

void draw_wifi_ap_details_screen()
{
    using namespace arepo::display;

    fill_screen(C_BG);
    draw_header();
    draw_top_back();

    const auto& w =
        arepo::wifi_service::state();

    const int index =
        arepo::app::state()
            .wifi_network_selected;

    if (
        index < 0 ||
        index >= w.scan_count
    )
    {
        draw_text(
            18,
            74,
            "AP NO LONGER AVAILABLE",
            C_WARN,
            C_BG,
            2
        );

        return;
    }

    const auto& ap =
        arepo::wifi_service::scan_result(
            index
        );

    const uint8_t first =
        wifi_bssid_first_byte(
            ap.bssid
        );

    const bool is_local =
        (first & 0x02) != 0;

    const bool is_multicast =
        (first & 0x01) != 0;

    // Two-column adaptation of the historical AP Details screen.
    draw_round_rect(
        8, 54, 226, 241, 8, C_LINE
    );

    draw_round_rect(
        242, 54, 230, 241, 8, C_LINE
    );

    draw_text(
        18, 58,
        "RADIO / MAC",
        C_TEXT, C_BG, 1
    );

    draw_text(
        252, 58,
        "NETWORK",
        C_TEXT, C_BG, 1
    );

    int y = 80;

    draw_wifi_detail_line(
        18, y,
        "MAC SCOPE",
        is_local
        ? "LOCAL"
        : "GLOBAL"
    );
    y += 21;

    draw_wifi_detail_line(
        18, y,
        "MAC TYPE",
        is_multicast
        ? "MULTICAST"
        : "UNICAST"
    );
    y += 21;

    draw_wifi_detail_line(
        18, y,
        "RSSI",
        String(ap.rssi) +
            " dBm"
    );
    y += 21;

    draw_wifi_detail_line(
        18, y,
        "RSSI %",
        String(
            wifi_rssi_percent(
                ap.rssi
            )
        )
    );
    y += 21;

    draw_wifi_detail_line(
        18, y,
        "CHANNEL",
        String(
            static_cast<int>(
                ap.channel
            )
        )
    );
    y += 21;

    draw_wifi_detail_line(
        18, y,
        "BAND",
        "2.4 GHz"
    );
    y += 21;

    draw_wifi_detail_line(
        18, y,
        "SECURITY",
        String(
            arepo::wifi_service::auth_short_name(
                ap.auth
            )
        )
    );
    y += 21;

    draw_wifi_detail_line(
        18, y,
        "SEC RAW",
        String(
            static_cast<int>(
                ap.auth
            )
        )
    );
    y += 21;

    draw_wifi_detail_line(
        18, y,
        "AP INDEX",
        String(index)
    );
    y += 21;

    draw_wifi_detail_line(
        18, y,
        "TOTAL APS",
        String(
            w.scan_count
        )
    );

    y = 80;

    draw_wifi_detail_line(
        252, y,
        "SSID",
        wifi_ap_display_ssid(
            ap
        )
    );
    y += 21;

    draw_wifi_detail_line(
        252, y,
        "SSID LEN",
        String(
            ap.ssid.length()
        )
    );
    y += 21;

    draw_wifi_detail_line(
        252, y,
        "HIDDEN",
        ap.ssid.length() == 0
        ? "YES"
        : "NO"
    );
    y += 21;

    draw_wifi_detail_line(
        252, y,
        "BSSID",
        ap.bssid
    );
    y += 21;

    draw_wifi_detail_line(
        252, y,
        "MAC RAW",
        ap.bssid
    );
    y += 21;

    char first_byte[10];

    snprintf(
        first_byte,
        sizeof(first_byte),
        "0x%02X",
        static_cast<unsigned>(
            first
        )
    );

    draw_wifi_detail_line(
        252, y,
        "FIRST BYTE",
        String(first_byte)
    );
    y += 21;

    draw_wifi_detail_line(
        252, y,
        "OUI",
        wifi_oui_text(
            ap.bssid
        )
    );
    y += 21;

    const auto vendor_info =
        arepo::wifi_vendor::lookup(
            ap.bssid,
            ap.ssid
        );

    draw_wifi_detail_line(
        252, y,
        "VENDOR",
        vendor_info.vendor,
        vendor_info.vendor ==
            "UNKNOWN"
        ? C_WARN
        : C_GOOD
    );
    y += 21;

    draw_wifi_detail_line(
        252, y,
        "BRAND HINT",
        vendor_info.brand_hint.length() > 0
        ? vendor_info.brand_hint
        : "-",
        vendor_info.brand_hint.length() > 0
        ? C_GOOD
        : C_MUTED
    );

    draw_text(
        252,
        273,
        arepo::storage::ready()
        ? "DB: SD READY"
        : "DB: FALLBACK",
        C_MUTED,
        C_BG,
        1
    );

    // The detail panels reach the footer, so paint the shell BACK last.
    draw_top_back();
}



String short_text(
    const String& s,
    int max_chars
);

String music_ui_track = "";
String music_ui_artist = "";
String music_ui_album = "";
String music_ui_playback = "";
int music_ui_volume = -9999;
long music_ui_position_ms = -9999;
long music_ui_duration_ms = -9999;
bool music_ui_cache_valid = false;
uint32_t music_ui_cover_generation = 0xFFFFFFFFUL;

String music_time_text(
    long milliseconds
)
{
    if (milliseconds < 0)
        return "--:--";

    const long total_seconds =
        milliseconds / 1000L;

    const long minutes =
        total_seconds / 60L;

    const long seconds =
        total_seconds % 60L;

    char buffer[20];

    snprintf(
        buffer,
        sizeof(buffer),
        "%ld:%02ld",
        minutes,
        seconds
    );

    return String(buffer);
}

void draw_music_cover_region(
    bool force
)
{
    const uint32_t generation =
        arepo::music::state()
            .cover_generation;

    if (
        !force &&
        generation ==
            music_ui_cover_generation
    )
    {
        return;
    }

    using namespace arepo::display;

    fill_rect(
        18,
        54,
        116,
        116,
        0x1082
    );

    if (
        !arepo::images::draw_music_album(
            20,
            56
        )
    )
    {
        fill_rect(
            46,
            82,
            60,
            60,
            C_SELECT
        );

        draw_text(
            56,
            106,
            "MUSIC",
            C_TEXT,
            C_SELECT,
            1
        );
    }

    music_ui_cover_generation =
        generation;
}

void reset_music_ui_cache()
{
    music_ui_track = "";
    music_ui_artist = "";
    music_ui_album = "";
    music_ui_playback = "";
    music_ui_volume = -9999;
    music_ui_position_ms = -9999;
    music_ui_duration_ms = -9999;
    music_ui_cache_valid = false;
}

void draw_music_dynamic(
    bool force
)
{
    using namespace arepo::display;

    const auto& p =
        arepo::phone::state();

    constexpr uint16_t panel_bg =
        0x0841;

    const String track =
        p.track.length()
        ? short_text(
            p.track,
            28
        )
        : String("NO MEDIA");

    const String artist =
        p.artist.length()
        ? short_text(
            p.artist,
            36
        )
        : String("Unknown artist");

    const String album =
        p.album.length()
        ? short_text(
            p.album,
            36
        )
        : String("Unknown album");

    String playback =
        p.playback_state;

    playback.toUpperCase();

    if (playback.length() == 0)
        playback = "UNKNOWN";

    if (
        force ||
        !music_ui_cache_valid ||
        track != music_ui_track
    )
    {
        fill_rect(
            146,
            52,
            318,
            31,
            panel_bg
        );

        draw_text(
            150,
            56,
            track.c_str(),
            C_TEXT,
            panel_bg,
            2
        );

        music_ui_track =
            track;
    }

    if (
        force ||
        !music_ui_cache_valid ||
        artist != music_ui_artist
    )
    {
        fill_rect(
            146,
            87,
            318,
            18,
            panel_bg
        );

        draw_text(
            150,
            91,
            artist.c_str(),
            C_MUTED,
            panel_bg,
            1
        );

        music_ui_artist =
            artist;
    }

    if (
        force ||
        !music_ui_cache_valid ||
        album != music_ui_album
    )
    {
        fill_rect(
            146,
            108,
            318,
            18,
            panel_bg
        );

        draw_text(
            150,
            112,
            album.c_str(),
            C_MUTED,
            panel_bg,
            1
        );

        music_ui_album =
            album;
    }

    if (
        force ||
        !music_ui_cache_valid ||
        playback != music_ui_playback
    )
    {
        fill_rect(
            146,
            134,
            318,
            19,
            panel_bg
        );

        draw_text(
            150,
            140,
            playback.c_str(),
            playback == "PLAYING"
            ? C_GOOD
            : C_WARN,
            panel_bg,
            1
        );

        music_ui_playback =
            playback;
    }

    if (
        force ||
        !music_ui_cache_valid ||
        p.volume != music_ui_volume ||
        p.position_ms != music_ui_position_ms ||
        p.duration_ms != music_ui_duration_ms
    )
    {
        // Only the compact progress/timing area changes.
        fill_rect(
            146,
            156,
            318,
            31,
            panel_bg
        );

        draw_round_rect(
            150,
            158,
            214,
            8,
            4,
            C_LINE
        );

        if (
            p.duration_ms > 0 &&
            p.position_ms >= 0
        )
        {
            const int progress =
                constrain(
                    static_cast<int>(
                        (
                            static_cast<int64_t>(
                                p.position_ms
                            ) *
                            210LL
                        ) /
                        p.duration_ms
                    ),
                    0,
                    210
                );

            if (progress > 0)
            {
                fill_round_rect(
                    152,
                    160,
                    progress,
                    4,
                    2,
                    C_GOOD
                );
            }
        }

        const String timing =
            music_time_text(
                p.position_ms
            ) +
            " / " +
            music_time_text(
                p.duration_ms
            );

        draw_text(
            150,
            174,
            timing.c_str(),
            C_MUTED,
            panel_bg,
            1
        );

        String volume =
            "VOL ";

        if (p.volume >= 0)
        {
            volume +=
                String(p.volume) +
                "%";
        }
        else
        {
            volume += "--";
        }

        draw_text(
            386,
            160,
            volume.c_str(),
            C_TEXT,
            panel_bg,
            1
        );

        music_ui_volume =
            p.volume;

        // Keep the fixed Volume tile synchronized with VOL xx%.
        draw_media_volume_tile(
            arepo::app::state()
                .media_action == 3
        );

        music_ui_position_ms =
            p.position_ms;

        music_ui_duration_ms =
            p.duration_ms;
    }

    music_ui_cache_valid = true;
}

String short_text(
    const String& s,
    int max_chars
)
{
    if (s.length() <= max_chars)
        return s;

    return
        s.substring(
            0,
            max_chars - 3
        ) +
        "...";
}

void draw_media_volume_tile(
    bool selected
)
{
    using namespace arepo::display;

    const auto& p =
        arepo::phone::state();

    constexpr int x = 348;
    constexpr int y = 196;
    constexpr int w = 122;
    constexpr int h = 50;

    const uint16_t bg =
        selected
        ? 0x2AEC
        : 0x1082;

    fill_round_rect(
        x,
        y,
        w,
        h,
        8,
        bg
    );

    draw_round_rect(
        x,
        y,
        w,
        h,
        8,
        selected
        ? C_TEXT
        : C_LINE
    );

    draw_text(
        x + 10,
        y + 10,
        "VOLUME",
        C_MUTED,
        bg,
        1
    );

    String value =
        p.volume >= 0
        ? String(p.volume) + "%"
        : String("--%");

    const int value_x =
        x +
        max(
            8,
            (
                w -
                static_cast<int>(
                    value.length()
                ) * 12
            ) / 2
        );

    draw_text(
        value_x,
        y + 27,
        value.c_str(),
        C_TEXT,
        bg,
        2
    );
}

void draw_media_screen()
{
    using namespace arepo::display;

    fill_screen(C_BG);
    draw_header();
    draw_top_back();

    const auto& p =
        arepo::phone::state();

    fill_rect(
        10, 52,
        460, 138,
        0x0841
    );

    // Album cache path is SD -> PNG -> PSRAM -> TFT.
    draw_music_cover_region(true);

    reset_music_ui_cache();
    draw_music_dynamic(true);

    const char* labels[] =
    {
        "PREV",
        "PLAY/PAUSE",
        "NEXT"
    };

    const int bx[] =
    {
        10, 116, 242
    };

    const int bw[] =
    {
        98, 118, 98
    };

    for (int i = 0; i < 3; ++i)
    {
        draw_status_button(
            bx[i],
            196,
            bw[i],
            50,
            labels[i],
            arepo::app::state()
                .media_action == i
        );
    }

    draw_media_volume_tile(
        arepo::app::state()
            .media_action == 3
    );

    const char* connection =
        p.app_active
        ? "PHONE LINK"
        : (
            p.link_connected
            ? "HID CONTROL"
            : "CONTROL OFF"
        );

    draw_text(
        14,
        266,
        connection,
        p.app_active
        ? C_GOOD
        : C_MUTED,
        C_BG,
        1
    );

    if (
        arepo::app::state()
            .media_volume_mode
    )
    {
        draw_text(
            14, 286,
            "",
            C_GOOD, C_BG, 1
        );
    }
    else
    {
        draw_text(
            14, 286,
            "",
            C_MUTED, C_BG, 1
        );
    }
}

void draw_inbox_screen()
{
    using namespace arepo::display;

    fill_screen(C_BG);
    draw_header();
    draw_top_back();

    const auto& p =
        arepo::phone::state();


    char counter[40];

    snprintf(
        counter,
        sizeof(counter),
        "%d messages / %d unread",
        p.notification_count,
        arepo::phone::unread_count()
    );

    draw_text(
        16, 56,
        counter,
        C_MUTED, C_BG, 1
    );

    if (p.notification_count == 0)
    {
        draw_text(
            150, 130,
            "INBOX EMPTY",
            C_TEXT, C_BG, 2
        );

        draw_text(
            140, 165,
            "WAITING NOTIFICATIONS",
            C_MUTED, C_BG, 1
        );

        return;
    }

    const int selected =
        arepo::app::state()
            .inbox_selected;

    const int first =
        max(
            0,
            selected - 4
        );

    for (int slot = 0; slot < 5; ++slot)
    {
        const int item =
            first + slot;

        if (item >= p.notification_count)
            break;

        const auto& n =
            arepo::phone::notification(item);

        const int y =
            72 + slot * 38;

        const bool active =
            item == selected;

        const uint16_t bg =
            active
            ? 0x02DC
            : 0x0841;

        fill_rect(
            10, y,
            460, 34,
            bg
        );

        draw_text(
            17, y + 4,
            n.unread ? "*" : " ",
            n.unread ? C_WARN : C_MUTED,
            bg, 1
        );

        draw_text(
            30, y + 4,
            short_text(n.app, 14).c_str(),
            C_MUTED, bg, 1
        );

        draw_text(
            30, y + 18,
            short_text(n.sender, 32).c_str(),
            C_TEXT, bg, 1
        );

        draw_text(
            410, y + 4,
            short_text(n.received_time, 6).c_str(),
            C_MUTED, bg, 1
        );
    }

    draw_text(
        14, 278,
        "",
        C_MUTED, C_BG, 1
    );
}

void draw_inbox_detail()
{
    using namespace arepo::display;

    fill_screen(C_BG);
    draw_header();
    draw_top_back();

    const int index =
        arepo::app::state()
            .inbox_selected;

    const auto& n =
        arepo::phone::notification(index);

    draw_text(
        18, 56,
        "APP",
        C_MUTED, C_BG, 1
    );

    draw_text(
        18, 74,
        short_text(n.app, 32).c_str(),
        C_TEXT, C_BG, 2
    );

    draw_text(
        18, 112,
        "SENDER",
        C_MUTED, C_BG, 1
    );

    draw_text(
        18, 130,
        short_text(n.sender, 34).c_str(),
        C_TEXT, C_BG, 2
    );

    draw_text(
        18, 168,
        "MESSAGE",
        C_MUTED, C_BG, 1
    );

    const String line1 =
        n.message.substring(
            0,
            min(
                52,
                static_cast<int>(
                    n.message.length()
                )
            )
        );

    const String line2 =
        n.message.length() > 52
        ? n.message.substring(
            52,
            min(
                104,
                static_cast<int>(
                    n.message.length()
                )
            )
        )
        : "";

    draw_text(
        18, 188,
        line1.c_str(),
        C_TEXT, C_BG, 1
    );

    if (line2.length())
    {
        draw_text(
            18, 208,
            line2.c_str(),
            C_TEXT, C_BG, 1
        );
    }

    draw_text(
        18, 275,
        "",
        C_MUTED, C_BG, 1
    );
}


String file_size_text(
    uint64_t bytes
)
{
    char buffer[24];

    if (bytes >= 1024ULL * 1024ULL)
    {
        snprintf(
            buffer,
            sizeof(buffer),
            "%.1f MB",
            static_cast<double>(bytes) /
            (1024.0 * 1024.0)
        );
    }
    else if (bytes >= 1024ULL)
    {
        snprintf(
            buffer,
            sizeof(buffer),
            "%.1f KB",
            static_cast<double>(bytes) /
            1024.0
        );
    }
    else
    {
        snprintf(
            buffer,
            sizeof(buffer),
            "%llu B",
            static_cast<unsigned long long>(
                bytes
            )
        );
    }

    return String(buffer);
}


void draw_files_folder_icon(
    int x,
    int y,
    uint16_t bg
)
{
    using namespace arepo::display;

    constexpr uint16_t folder =
        0xE5A7;

    fill_round_rect(
        x,
        y + 6,
        30,
        22,
        4,
        folder
    );

    fill_round_rect(
        x + 3,
        y + 2,
        14,
        9,
        3,
        folder
    );

    draw_round_rect(
        x,
        y + 6,
        30,
        22,
        4,
        C_LINE
    );
}

void draw_files_image_icon(
    int x,
    int y,
    uint16_t bg
)
{
    using namespace arepo::display;

    constexpr uint16_t cyan =
        0x4D9C;

    draw_round_rect(
        x,
        y + 1,
        30,
        29,
        5,
        cyan
    );

    fill_rect(
        x + 20,
        y + 7,
        5,
        5,
        cyan
    );

    draw_hline(
        x + 5,
        y + 24,
        20,
        cyan
    );

    draw_hline(
        x + 9,
        y + 20,
        12,
        cyan
    );
}

void draw_files_document_icon(
    int x,
    int y,
    uint16_t bg
)
{
    using namespace arepo::display;

    constexpr uint16_t paper =
        0xB632;

    draw_round_rect(
        x + 3,
        y + 1,
        24,
        29,
        4,
        paper
    );

    draw_hline(
        x + 8,
        y + 11,
        14,
        paper
    );

    draw_hline(
        x + 8,
        y + 16,
        14,
        paper
    );

    draw_hline(
        x + 8,
        y + 21,
        10,
        paper
    );
}

void draw_files_row(
    int item,
    int slot,
    bool selected
)
{
    using namespace arepo::display;

    const auto& f =
        arepo::files::state();

    if (
        item < 0 ||
        item >= f.entry_count ||
        slot < 0 ||
        slot >= arepo::files::VISIBLE_ROWS
    )
    {
        return;
    }

    const auto& e =
        f.entries[item];

    const int y =
        66 +
        slot * 42;

    constexpr uint16_t normal_bg =
        0x10E4;

    const uint16_t bg =
        selected
        ? C_SELECT
        : normal_bg;

    const uint16_t fg_primary =
        selected
        ? 0x0843
        : C_TEXT;

    const uint16_t fg_secondary =
        selected
        ? 0x18A6
        : C_MUTED;

    fill_round_rect(
        10,
        y,
        460,
        39,
        7,
        bg
    );

    draw_round_rect(
        10,
        y,
        460,
        39,
        7,
        selected
        ? C_TEXT
        : C_LINE
    );

    if (e.is_directory)
    {
        draw_files_folder_icon(
            18,
            y + 4,
            bg
        );
    }
    else if (
        arepo::files::is_image_name(
            e.name
        )
    )
    {
        String image_path = f.current_path;

        if (!image_path.endsWith("/"))
            image_path += "/";

        image_path += e.name;

        const bool thumbnail_drawn =
            arepo::images::load_file_preview(
                image_path.c_str()
            ) &&
            arepo::images::draw_preview_scaled(
                18,
                y + 5,
                30,
                29
            );

        if (thumbnail_drawn)
        {
            draw_round_rect(
                17,
                y + 4,
                32,
                31,
                4,
                selected ? C_TEXT : C_LINE
            );
        }
        else
        {
            draw_files_image_icon(
                18,
                y + 4,
                bg
            );
        }
    }
    else
    {
        draw_files_document_icon(
            18,
            y + 4,
            bg
        );
    }

    draw_text(
        62,
        y + 8,
        short_text(
            e.name,
            43
        ).c_str(),
        fg_primary,
        bg,
        1
    );

    draw_text(
        62,
        y + 24,
        e.is_directory
        ? "FOLDER"
        : (
            arepo::files::is_image_name(
                e.name
            )
            ? "IMAGE"
            : "FILE"
        ),
        C_MUTED,
        bg,
        1
    );

    if (!e.is_directory)
    {
        const String size =
            file_size_text(
                e.size
            );

        const int size_x =
            max(
                360,
                456 -
                static_cast<int>(
                    size.length()
                ) * 6
            );

        draw_text(
            size_x,
            y + 24,
            size.c_str(),
            fg_secondary,
            bg,
            1
        );
    }
}

void draw_files_rows()
{
    using namespace arepo::display;

    const auto& f =
        arepo::files::state();

    fill_rect(
        8,
        64,
        464,
        212,
        C_BG
    );

    for (
        int slot = 0;
        slot < arepo::files::VISIBLE_ROWS;
        ++slot
    )
    {
        const int item =
            f.first_visible +
            slot;

        if (item >= f.entry_count)
            break;

        draw_files_row(
            item,
            slot,
            item == f.selected
        );
    }
}

void draw_files_screen()
{
    using namespace arepo::display;

    fill_screen(C_BG);
    draw_header();

    const auto& f =
        arepo::files::state();

    constexpr uint16_t path_bg =
        0x18E3;

    fill_round_rect(
        10,
        52,
        350,
        12,
        4,
        path_bg
    );

    draw_round_rect(
        10,
        52,
        350,
        12,
        4,
        C_LINE
    );

    draw_text(
        18,
        54,
        short_text(
            f.current_path,
            52
        ).c_str(),
        C_MUTED,
        path_bg,
        1
    );

    draw_files_rows();

    char counter[40];

    snprintf(
        counter,
        sizeof(counter),
        "%d ITEM%s",
        f.entry_count,
        f.entry_count == 1 ? "" : "S"
    );

    draw_text(
        374,
        289,
        counter,
        C_MUTED,
        C_BG,
        1
    );

    if (
        f.current_path !=
        "/MiniOS"
    )
    {
        draw_text(
            15,
            289,
            "< PARENT",
            C_MUTED,
            C_BG,
            1
        );
    }
}

void draw_file_detail_actions()
{
    using namespace arepo::display;

    const auto& f =
        arepo::files::state();

    fill_rect(
        8,
        230,
        464,
        66,
        C_BG
    );

    const char* image_actions[] =
    {
        "OPEN",
        "RENAME",
        "MOVE",
        "DELETE",
        "RECEIVE",
        "BACK"
    };

    const char* normal_actions[] =
    {
        "RENAME",
        "MOVE",
        "DELETE",
        "RECEIVE",
        "BACK"
    };

    const int count =
        arepo::files::detail_action_count();

    const int gap = 4;
    const int total_w = 456;
    const int w =
        (total_w -
        gap * (count - 1)) /
        count;

    for (int i = 0; i < count; ++i)
    {
        const int x =
            12 +
            i * (w + gap);

        const bool selected =
            f.detail_action == i;

        const uint16_t bg =
            selected
            ? 0x2AEC
            : (
                (
                    f.detail_is_image
                    ? String(image_actions[i])
                    : String(normal_actions[i])
                ) == "DELETE"
                ? 0x5105
                : 0x1082
            );

        fill_rect(
            x,
            242,
            w,
            38,
            bg
        );

        const char* label =
            f.detail_is_image
            ? image_actions[i]
            : normal_actions[i];

        int chars = strlen(label);

        draw_text(
            x +
            max(
                3,
                (w - chars * 6) / 2
            ),
            257,
            label,
            C_TEXT,
            bg,
            1
        );
    }

    if (f.delete_armed)
    {
        draw_text(
            18,
            286,
            "DELETE CONFIRMATION ARMED",
            C_WARN,
            C_BG,
            1
        );
    }
}

void draw_file_detail()
{
    using namespace arepo::display;

    fill_screen(C_BG);
    draw_header();

    const auto& f =
        arepo::files::state();

    draw_text(
        18,
        52,
        f.detail_is_directory
        ? "FOLDER"
        : (
            f.detail_is_image
            ? "IMAGE"
            : "FILE"
        ),
        C_MUTED,
        C_BG,
        1
    );

    draw_text(
        18,
        75,
        short_text(
            f.detail_name,
            34
        ).c_str(),
        C_TEXT,
        C_BG,
        2
    );

    draw_text(
        18,
        116,
        short_text(
            f.detail_path,
            70
        ).c_str(),
        C_MUTED,
        C_BG,
        1
    );

    if (!f.detail_is_directory)
    {
        const String size =
            file_size_text(
                f.detail_size
            );

        draw_text(
            18,
            146,
            size.c_str(),
            C_TEXT,
            C_BG,
            2
        );
    }

    if (f.status.length())
    {
        draw_text(
            18,
            190,
            f.status.c_str(),
            C_WARN,
            C_BG,
            1
        );
    }

    draw_file_detail_actions();
}

void draw_rename_name_field()
{
    using namespace arepo::display;

    const auto& f =
        arepo::files::state();

    fill_rect(
        14,
        54,
        452,
        36,
        0x10E4
    );

    draw_text(
        25,
        58,
        "NEW NAME",
        C_MUTED,
        0x10E4,
        1
    );

    String full =
        f.rename_stem +
        f.rename_extension;

    if (full.length() > 35)
    {
        full =
            "..." +
            full.substring(
                full.length() - 32
            );
    }

    draw_text(
        25,
        71,
        full.c_str(),
        C_TEXT,
        0x10E4,
        2
    );

    if (f.rename_status.length())
    {
        draw_text(
            330,
            58,
            f.rename_status.c_str(),
            C_WARN,
            0x10E4,
            1
        );
    }
}

void draw_rename_key(
    int i,
    bool selected
)
{
    using namespace arepo::display;

    constexpr int START_X = 8;
    constexpr int START_Y = 103;
    constexpr int CELL_W = 59;
    constexpr int CELL_H = 34;
    constexpr int KEY_W = 55;
    constexpr int KEY_H = 30;

    if (
        i < 0 ||
        i >= arepo::files::RENAME_KEY_COUNT
    )
    {
        return;
    }

    const int col =
        i %
        arepo::files::RENAME_COLS;

    const int row =
        i /
        arepo::files::RENAME_COLS;

    const int x =
        START_X +
        col * CELL_W;

    const int y =
        START_Y +
        row * CELL_H;

    uint16_t bg = 0x10E4;

    if (i == 38)
        bg = 0x5105;

    if (i == 39)
        bg = 0x22C6;

    if (selected)
        bg = 0x2AEC;

    fill_rect(
        x,
        y,
        KEY_W,
        KEY_H,
        bg
    );

    const char* label =
        arepo::files::rename_key_label(i);

    const int chars =
        strlen(label);

    draw_text(
        x +
        max(
            3,
            (KEY_W - chars * 6) / 2
        ),
        y + 11,
        label,
        C_TEXT,
        bg,
        1
    );
}

void draw_rename_keyboard()
{
    using namespace arepo::display;

    fill_rect(
        0,
        96,
        WIDTH,
        184,
        C_BG
    );

    const int selected =
        arepo::files::state()
            .rename_key;

    for (
        int i = 0;
        i <
        arepo::files::RENAME_KEY_COUNT;
        ++i
    )
    {
        draw_rename_key(
            i,
            i == selected
        );
    }

    // Rename deliberately has no touchscreen hitboxes.
}

void draw_file_rename()
{
    using namespace arepo::display;

    fill_screen(C_BG);
    draw_header();
    draw_rename_name_field();
    draw_rename_keyboard();
}

void draw_file_move_rows()
{
    using namespace arepo::display;

    const auto& f =
        arepo::files::state();

    fill_rect(
        8,
        64,
        464,
        214,
        C_BG
    );

    for (
        int slot = 0;
        slot < arepo::files::VISIBLE_ROWS;
        ++slot
    )
    {
        const int item =
            f.move_first_visible +
            slot;

        if (item >= f.move_count)
            break;

        const int y =
            70 +
            slot * 34;

        const bool selected =
            item == f.move_selected;

        const uint16_t bg =
            selected
            ? 0x2AEC
            : 0x1082;

        fill_rect(
            12,
            y,
            456,
            30,
            bg
        );

        draw_text(
            22,
            y + 10,
            short_text(
                f.move_paths[item],
                68
            ).c_str(),
            C_TEXT,
            bg,
            1
        );
    }
}

void draw_file_move()
{
    using namespace arepo::display;

    fill_screen(C_BG);
    draw_header();

    draw_text(
        15,
        54,
        "SELECT DESTINATION",
        C_MUTED,
        C_BG,
        1
    );

    draw_file_move_rows();
}

void draw_image_viewer()
{
    using namespace arepo::display;

    // The image keeps its original full-canvas renderer; the permanent shell
    // is composited last so system information is never hidden.
    fill_screen(BLACK);

    if (
        !arepo::images::draw_preview(
            0,
            0
        )
    )
    {
        draw_text(
            150,
            145,
            "IMAGE NOT AVAILABLE",
            C_WARN,
            BLACK,
            1
        );
    }

    draw_header();
}

void draw_file_share_dynamic()
{
    using namespace arepo::display;

    const auto& f =
        arepo::files::state();

    fill_rect(
        18,
        118,
        444,
        124,
        C_BG
    );

    draw_text(
        18,
        120,
        f.share_status.c_str(),
        f.share_upload_ok
        ? C_GOOD
        : C_MUTED,
        C_BG,
        2
    );

    char percent[8];

    snprintf(
        percent,
        sizeof(percent),
        "%u%%",
        static_cast<unsigned>(f.share_percent)
    );

    draw_text(
        190,
        148,
        percent,
        C_SELECT,
        C_BG,
        3
    );

    draw_round_rect(18, 184, 444, 24, 8, C_MUTED);

    const int progress_w =
        static_cast<int>(
            440ULL * f.share_percent / 100ULL
        );

    if (progress_w > 0)
        fill_round_rect(20, 186, progress_w, 20, 6, C_SELECT);

    char bytes[64];

    if (f.share_total > 0)
    {
        snprintf(
            bytes,
            sizeof(bytes),
            "%llu / %llu bytes | %lu KB/s",
            static_cast<unsigned long long>(f.share_received),
            static_cast<unsigned long long>(f.share_total),
            static_cast<unsigned long>(f.share_bytes_per_second / 1024UL)
        );
    }
    else
    {
        snprintf(
            bytes,
            sizeof(bytes),
            "%llu bytes recebidos",
            static_cast<unsigned long long>(f.share_received)
        );
    }

    draw_text(18, 218, bytes, C_TEXT, C_BG, 1);

    if (f.share_saved_path.length())
    {
        draw_text(
            18,
            234,
            short_text(
                f.share_saved_path,
                60
            ).c_str(),
            C_GOOD,
            C_BG,
            1
        );
    }
}

void draw_file_share()
{
    using namespace arepo::display;

    fill_screen(C_BG);
    draw_header();

    draw_text(
        18,
        52,
        "RECEIVE FILES",
        C_TEXT,
        C_BG,
        2
    );

    if (
        arepo::wifi_service::state()
            .connected
    )
    {
        String url =
            "http://" +
            arepo::wifi_service::state().ip +
            ":82";

        draw_text(
            18,
            78,
            url.c_str(),
            C_SELECT,
            C_BG,
            1
        );

        String auth =
            "USER: arepo   PIN: " +
            arepo::files::state()
                .share_pin;

        draw_text(
            18,
            98,
            auth.c_str(),
            C_WARN,
            C_BG,
            1
        );
    }
    else
    {
        draw_text(
            18,
            82,
            "WI-FI REQUIRED",
            C_WARN,
            C_BG,
            1
        );
    }

    draw_file_share_dynamic();
}

void redraw_screen_selection()
{
    using Screen =
        arepo::app::Screen;

    const auto screen =
        arepo::app::state().screen;

    switch (screen)
    {
        case Screen::Phone:
            break;

        case Screen::EnvironmentCalibration:
            draw_environment_calibration_selection();
            break;

        case Screen::Sound:
            draw_sound_selection();
            break;

        case Screen::Wifi:
        {
            const auto& w =
                arepo::wifi_service::state();

            const char* labels[] =
            {
                (
                    w.scan_ready &&
                    !w.scan_running &&
                    w.scan_count > 0
                )
                ? "NETWORKS"
                : "SCAN",
                "CONNECT",
                "FORGET",
                "BACK"
            };

            for (int i = 0; i < 4; ++i)
            {
                draw_status_button(
                    4 + i * 119,
                    252,
                    113,
                    48,
                    labels[i],
                    arepo::app::state()
                        .wifi_action == i
                );
            }
            break;
        }

        case Screen::WifiNetworks:
        {
            const auto& a =
                arepo::app::state();

            const int old =
                a.previous_wifi_network_selected;

            if (
                old >=
                    a.wifi_network_first_visible &&
                old <
                    a.wifi_network_first_visible +
                    WIFI_ANALYZER_VISIBLE_ROWS
            )
            {
                draw_wifi_network_row_content(
                    old,
                    old -
                        a.wifi_network_first_visible,
                    false
                );
            }

            if (
                a.wifi_network_selected >=
                    a.wifi_network_first_visible &&
                a.wifi_network_selected <
                    a.wifi_network_first_visible +
                    WIFI_ANALYZER_VISIBLE_ROWS
            )
            {
                draw_wifi_network_row_content(
                    a.wifi_network_selected,
                    a.wifi_network_selected -
                        a.wifi_network_first_visible,
                    true
                );
            }

            break;
        }

        case Screen::Media:
        {
            const char* labels[] =
            {
                "PREV",
                "PLAY/PAUSE",
                "NEXT"
            };

            const int bx[] =
            {
                10, 116, 242
            };

            const int bw[] =
            {
                98, 118, 98
            };

            for (int i = 0; i < 3; ++i)
            {
                draw_status_button(
                    bx[i],
                    196,
                    bw[i],
                    50,
                    labels[i],
                    arepo::app::state()
                        .media_action == i
                );
            }

            draw_media_volume_tile(
                arepo::app::state()
                    .media_action == 3
            );

            break;
        }

        case Screen::Files:
        {
            const auto& f =
                arepo::files::state();

            const int old =
                arepo::app::state()
                    .previous_files_selected;

            if (
                old >= f.first_visible &&
                old <
                    f.first_visible +
                    arepo::files::VISIBLE_ROWS
            )
            {
                draw_files_row(
                    old,
                    old - f.first_visible,
                    false
                );
            }

            draw_files_row(
                f.selected,
                f.selected - f.first_visible,
                true
            );
            break;
        }

        case Screen::FileDetail:
            draw_file_detail_actions();
            break;

        case Screen::FileRename:
        {
            const int old =
                arepo::app::state()
                    .previous_rename_key;

            const int current =
                arepo::files::state()
                    .rename_key;

            if (old >= 0 && old != current)
                draw_rename_key(old, false);

            draw_rename_key(
                current,
                true
            );
            break;
        }

        case Screen::FileMove:
            draw_file_move_rows();
            break;

        case Screen::SystemMenu:
        {
            const auto& a =
                arepo::app::state();

            if (
                a.previous_system_selected >= 0 &&
                a.previous_system_selected < 6
            )
            {
                draw_system_row(
                    a.previous_system_selected,
                    false
                );
            }

            draw_system_row(
                a.system_selected,
                true
            );
            break;
        }

        case Screen::IrMenu:
        {
            const auto& a = arepo::app::state();

            if (
                a.previous_ir_menu_selected >= 0 &&
                a.previous_ir_menu_selected < 2
            )
            {
                draw_ir_menu_focus(a.previous_ir_menu_selected, false);
            }

            draw_ir_menu_focus(a.ir_menu_selected, true);
            break;
        }

        case Screen::IrReceiver:
            draw_ir_receiver_actions();
            draw_ir_receiver_dynamic();
            break;

        case Screen::IrLearn:
            draw_ir_learn_actions();
            break;

        case Screen::IrRemote:
        {
            const auto& a =
                arepo::app::state();

            if (
                static_cast<arepo::ir::RemoteProfile>(
                    a.ir_profile
                ) ==
                arepo::ir::RemoteProfile::LgAc
            )
            {
                if (
                    a.previous_lg_ac_action >= 0 &&
                    a.previous_lg_ac_action !=
                        a.lg_ac_action
                )
                {
                    draw_lg_ac_button(
                        a.previous_lg_ac_action,
                        false
                    );
                }

                draw_lg_ac_button(
                    a.lg_ac_action,
                    true
                );
            }
            else
            {
                if (
                    a.previous_ir_action >= 0 &&
                    a.previous_ir_action !=
                        a.ir_action
                )
                {
                    draw_ir_button(
                        a.previous_ir_action,
                        false
                    );
                }

                draw_ir_button(
                    a.ir_action,
                    true
                );
            }

            break;
        }

        case Screen::Storage:
            draw_storage_actions();
            break;

        default:
            break;
    }
}

void redraw_screen_content()
{
    using namespace arepo::display;
    using Screen =
        arepo::app::Screen;

    switch (
        arepo::app::state().screen
    )
    {
        case Screen::WifiNetworks:
            draw_wifi_networks_body();
            break;

        case Screen::Environment:
            draw_environment_dynamic();
            break;

        case Screen::EnvironmentCalibration:
            draw_environment_calibration_dynamic();
            break;

        case Screen::Sound:
            draw_sound_dynamic();
            break;

        case Screen::Calendar:
            draw_calendar_body();
            break;

        case Screen::Wifi:
            // Stable header/buttons remain. Redraw only status body.
            fill_rect(
                12, 72, 456, 164,
                C_BG
            );

            {
                const auto& w =
                    arepo::wifi_service::state();

                draw_text(
                    18, 88,
                    "STATUS",
                    C_MUTED, C_BG, 1
                );

                draw_text(
                    130, 84,
                    wifi_state_text(),
                    w.connected
                    ? C_GOOD
                    : C_WARN,
                    C_BG, 2
                );

                draw_text(
                    18, 116,
                    "SSID",
                    C_MUTED, C_BG, 1
                );

                draw_text(
                    130, 112,
                    (
                        w.connected
                        ? w.connected_ssid
                        : w.saved_ssid
                    ).c_str(),
                    C_TEXT, C_BG, 2
                );

                draw_text(
                    18, 144,
                    "IP",
                    C_MUTED, C_BG, 1
                );

                draw_text(
                    130, 140,
                    w.ip.c_str(),
                    C_TEXT, C_BG, 2
                );

                draw_text(
                    18, 172,
                    "NTP",
                    C_MUTED, C_BG, 1
                );

                draw_text(
                    130, 168,
                    w.ntp_status.c_str(),
                    w.ntp_synchronized
                    ? C_GOOD
                    : C_WARN,
                    C_BG, 2
                );
            }
            break;

        case Screen::Media:
            draw_music_cover_region(false);
            draw_music_dynamic(false);
            break;

        case Screen::Inbox:
            draw_inbox_screen();
            break;

        case Screen::InboxDetail:
            draw_inbox_detail();
            break;

        case Screen::Files:
            draw_files_rows();
            break;

        case Screen::FileDetail:
            draw_file_detail_actions();
            break;

        case Screen::FileRename:
            draw_rename_name_field();
            break;

        case Screen::FileMove:
            draw_file_move_rows();
            break;

        case Screen::FileShare:
            draw_file_share_dynamic();
            break;

        case Screen::HidMouse:
            draw_hid_sensitivity();
            break;

        case Screen::IrReceiver:
            draw_ir_receiver_dynamic();
            break;

        case Screen::IrLearn:
            draw_ir_learn_dynamic();
            break;

        case Screen::IrRemote:
            draw_ir_profile_selector();

            if (
                static_cast<arepo::ir::RemoteProfile>(
                    arepo::app::state().ir_profile
                ) == arepo::ir::RemoteProfile::LgAc
            )
            {
                draw_lg_ac_status();
            }
            else if (
                static_cast<arepo::ir::RemoteProfile>(
                    arepo::app::state().ir_profile
                ) == arepo::ir::RemoteProfile::Sky
            )
            {
                draw_sky_channel_buffer();
            }
            break;

        default:
            break;
    }
}


const char* system_item_label(
    int index
)
{
    static const char* items[] =
    {
        "INFO",
        "HID MOUSE",
        "SD CARD",
        "PHONE LINK",
        "RESET",
        "BACK"
    };

    if (
        index < 0 ||
        index >= 6
    )
    {
        return "";
    }

    return items[index];
}

void draw_system_icon(
    int index,
    int x,
    int y,
    uint16_t bg
)
{
    using namespace arepo::display;
    using arepo::images::StatusIcon;

    if (index == 0)
    {
        if (
            arepo::images::draw_status_icon(
                StatusIcon::Info,
                x + 4,
                y + 3
            )
        )
        {
            return;
        }
    }

    if (index == 1)
    {
        if (
            arepo::images::draw_status_icon(
                StatusIcon::Mouse,
                x + 4,
                y + 3
            )
        )
        {
            return;
        }
    }

    if (index == 2)
    {
        const bool ready =
            arepo::storage::ready();

        if (
            arepo::images::draw_status_icon(
                ready
                ? StatusIcon::Sd
                : StatusIcon::SdOff,
                x + 4,
                y + 3
            )
        )
        {
            return;
        }
    }

    if (index == 3)
    {
        const bool connected =
            arepo::phone::state()
                .app_active;

        if (
            arepo::images::draw_status_icon(
                connected
                ? StatusIcon::Phone
                : StatusIcon::PhoneOff,
                x + 4,
                y + 3
            )
        )
        {
            return;
        }
    }

    if (index == 4)
    {
        if (
            arepo::images::draw_status_icon(
                StatusIcon::Reset,
                x + 4,
                y + 3
            )
        )
        {
            return;
        }
    }

    if (index == 5)
    {
        if (
            arepo::images::draw_status_icon(
                StatusIcon::Back,
                x + 4,
                y + 3
            )
        )
        {
            return;
        }
    }

    fill_round_rect(
        x + 4,
        y + 4,
        24,
        22,
        5,
        C_LINE
    );

    fill_round_rect(
        x + 8,
        y + 8,
        16,
        14,
        3,
        bg
    );
}

const char* system_item_subtitle(
    int index
)
{
    switch (index)
    {
        case 0:
            return "DEVICE / MEMORY / BUILD";

        case 1:
            return "BLUETOOTH HID";

        case 2:
            return "MICROSD / SHARED SPI";

        case 3:
            return "ANDROID SERVICE";

        case 4:
            return "RESTART AREPO";

        case 5:
            return "RETURN HOME";

        default:
            return "";
    }
}

const char* phone_link_system_status()
{
    const auto& p =
        arepo::phone::state();

    if (p.app_active)
        return "CONNECTED";

    if (p.link_connected)
        return "BLE LINK";

    if (p.advertising)
        return "WAITING";

    return "STARTING";
}

void draw_system_row(
    int i,
    bool active
)
{
    using namespace arepo::display;

    if (
        i < 0 ||
        i >= 6
    )
    {
        return;
    }

    const int y =
        54 +
        i * 43;

    constexpr uint16_t normal_bg =
        0x10E4;

    const uint16_t bg =
        active
        ? C_SELECT
        : normal_bg;

    const uint16_t fg_primary =
        active
        ? 0x0843
        : C_TEXT;

    const uint16_t fg_secondary =
        active
        ? 0x18A6
        : C_MUTED;

    // Same row language as Files: rounded card, left icon,
    // primary line, secondary line, right-side state.
    fill_round_rect(
        10,
        y,
        460,
        39,
        7,
        bg
    );

    draw_round_rect(
        10,
        y,
        460,
        39,
        7,
        active
        ? C_TEXT
        : C_LINE
    );

    draw_system_icon(
        i,
        18,
        y + 4,
        bg
    );

    draw_text(
        62,
        y + 8,
        system_item_label(i),
        fg_primary,
        bg,
        1
    );

    draw_text(
        62,
        y + 24,
        system_item_subtitle(i),
        fg_secondary,
        bg,
        1
    );

    const char* status = "";
    uint16_t status_color =
        C_MUTED;

    if (i == 1)
    {
        status =
            arepo::hid::state()
                .created
            ? "READY"
            : "OFF";

        status_color =
            arepo::hid::state()
                .created
            ? C_GOOD
            : C_WARN;
    }
    else if (i == 2)
    {
        status =
            arepo::storage::ready()
            ? "MOUNTED"
            : "NOT READY";

        status_color =
            arepo::storage::ready()
            ? C_GOOD
            : C_WARN;
    }
    else if (i == 3)
    {
        status =
            phone_link_system_status();

        status_color =
            arepo::phone::state()
                .app_active
            ? C_GOOD
            : (
                arepo::phone::state()
                    .advertising
                ? C_MUTED
                : C_WARN
            );
    }

    if (
        status &&
        status[0] != '\0'
    )
    {
        int text_w = 0;

        for (
            const char* p = status;
            *p;
            ++p
        )
        {
            text_w += 6;
        }

        draw_text(
            max(
                330,
                454 - text_w
            ),
            y + 15,
            status,
            active
            ? fg_primary
            : status_color,
            bg,
            1
        );
    }
}

void draw_system_menu()
{
    using namespace arepo::display;

    fill_screen(C_BG);
    draw_header();

    const int selected =
        arepo::app::state()
            .system_selected;

    for (
        int i = 0;
        i < 6;
        ++i
    )
    {
        draw_system_row(
            i,
            i == selected
        );
    }
}

void draw_ir_menu_focus(int index, bool selected)
{
    using namespace arepo::display;
    if (index < 0 || index > 1)
        return;

    const int y = index == 0 ? 72 : 174;
    constexpr uint16_t bg = 0x10E4;

    draw_round_rect(
        24, y, 432, 78, 10,
        selected ? C_SELECT : C_LINE
    );

    fill_rect(397, y + 22, 38, 34, bg);
    draw_text(
        407, y + 32,
        selected ? ">" : " ",
        selected ? C_SELECT : C_MUTED,
        bg, 2
    );
}

void draw_ir_menu_option(
    int index,
    bool selected
)
{
    using namespace arepo::display;

    if (index < 0 || index > 1)
        return;

    const int y = index == 0 ? 72 : 174;
    constexpr uint16_t bg = 0x10E4;

    fill_round_rect(24, y, 432, 78, 10, bg);

    draw_text(
        48, y + 17,
        index == 0 ? "CONTROLE REMOTO" : "RECEPTOR IR",
        C_TEXT, bg, 2
    );

    draw_text(
        48, y + 48,
        index == 0
            ? "SAMSUNG / MULTI / SKY / H-BUSTER / LG AC"
            : "LER E IDENTIFICAR SINAIS NO GPIO2",
        C_MUTED, bg, 1
    );

    draw_ir_menu_focus(index, selected);
}

void draw_ir_menu()
{
    using namespace arepo::display;

    fill_screen(C_BG);
    draw_header();
    draw_top_back();

    draw_text(
        24, 54,
        "ESCOLHA O MODO",
        C_MUTED, C_BG, 1
    );

    const int selected = arepo::app::state().ir_menu_selected;
    draw_ir_menu_option(0, selected == 0);
    draw_ir_menu_option(1, selected == 1);

    draw_text(
        24, 276,
        "TX: GPIO1   RX: GPIO2",
        C_MUTED, C_BG, 1
    );
}

void draw_ir_receiver_dynamic()
{
    using namespace arepo::display;

    const auto& rx = arepo::ir::receiver_state();

    fill_rect(0, 52, WIDTH, 198, C_BG);

    const uint16_t status_bg = 0x1082;
    fill_round_rect(18, 54, 444, 32, 8, status_bg);
    draw_round_rect(
        18, 54, 444, 32, 8,
        rx.listening ? C_GOOD : C_WARN
    );
    draw_text(
        34, 66,
        rx.listening
            ? "ESCUTANDO NO GPIO2"
            : "RECEPTOR PAUSADO",
        rx.listening ? C_GOOD : C_WARN,
        status_bg, 1
    );

    fill_round_rect(18, 96, 444, 150, 8, 0x1082);
    draw_round_rect(18, 96, 444, 150, 8, C_LINE);

    if (!rx.has_signal)
    {
        draw_text(
            38, 125,
            "APONTE O CONTROLE PARA O SENSOR",
            C_TEXT, 0x1082, 2
        );
        draw_text(
            38, 162,
            "E PRESSIONE UMA TECLA",
            C_MUTED, 0x1082, 2
        );
        draw_text(
            38, 211,
            "A LEITURA APARECERA EM TEMPO REAL",
            C_MUTED, 0x1082, 1
        );
        return;
    }

    char line[96];

    snprintf(line, sizeof(line), "PROTOCOLO: %s", rx.protocol);
    draw_text(34, 111, line, C_GOOD, 0x1082, 2);

    snprintf(
        line, sizeof(line),
        "ENDERECO: 0x%04X   COMANDO: 0x%04X",
        rx.address, rx.command
    );
    draw_text(34, 143, line, C_TEXT, 0x1082, 1);

    snprintf(
        line, sizeof(line),
        "DADO: 0x%016llX",
        static_cast<unsigned long long>(rx.raw_data)
    );
    draw_text(34, 165, line, C_TEXT, 0x1082, 1);

    snprintf(
        line, sizeof(line),
        "BITS: %u   RAW: %u   RECEBIDOS: %lu",
        rx.bits,
        rx.raw_length,
        static_cast<unsigned long>(rx.count)
    );
    draw_text(34, 187, line, C_MUTED, 0x1082, 1);

    if (rx.capture_available)
    {
        snprintf(
            line, sizeof(line),
            "CAPTURA %s PRONTA   REPLAY: %lu",
            rx.captured_as_raw ? "RAW" : "DECODIFICADA",
            static_cast<unsigned long>(rx.replay_count)
        );
    }
    else
    {
        snprintf(
            line, sizeof(line),
            "%s",
            rx.overflow ? "OVERFLOW - CAPTURA INVALIDA" : "AGUARDANDO CAPTURA COMPLETA"
        );
    }

    draw_text(
        34, 213,
        line,
        rx.capture_available ? C_GOOD : C_WARN,
        0x1082, 1
    );
}

void draw_ir_receiver_actions()
{
    const int selected =
        arepo::app::state().ir_receiver_action;

    draw_button(
        24, 260, 205, 44,
        "REPRODUZIR",
        selected == 0
    );

    draw_button(
        251, 260, 205, 44,
        "LIMPAR",
        selected == 1
    );
}

void draw_ir_receiver()
{
    using namespace arepo::display;

    fill_screen(C_BG);
    draw_header();
    draw_top_back();
    draw_ir_receiver_dynamic();
    draw_ir_receiver_actions();
}

const char* ir_learn_action_label()
{
    const auto& a = arepo::app::state();
    const auto profile = static_cast<arepo::ir::RemoteProfile>(a.ir_learn_profile);

    if (profile == arepo::ir::RemoteProfile::LgAc)
    {
        return arepo::ir::lg_ac_action_label(
            static_cast<arepo::ir::LgAcAction>(a.ir_learn_action)
        );
    }

    static arepo::ir::ButtonMeta meta;
    if (arepo::ir::action_meta(profile, a.ir_learn_action, meta))
        return meta.label;
    return "?";
}

void draw_ir_learn_dynamic()
{
    using namespace arepo::display;
    const auto& a = arepo::app::state();
    const auto& rx = arepo::ir::receiver_state();
    const auto profile = static_cast<arepo::ir::RemoteProfile>(a.ir_learn_profile);
    const bool existing = arepo::ir::action_learned(profile, a.ir_learn_action);

    fill_rect(0, 52, WIDTH, 198, C_BG);

    char line[96];
    snprintf(
        line, sizeof(line), "%s  /  %s",
        arepo::ir::profile_label(profile),
        ir_learn_action_label()
    );
    draw_text(22, 52, line, C_SELECT, C_BG, 2);

    draw_text(
        22, 78,
        existing ? "CONFIGURACAO APRENDIDA EXISTENTE" : "USANDO COMANDO PADRAO",
        existing ? C_GOOD : C_MUTED,
        C_BG, 1
    );

    fill_round_rect(18, 98, 444, 144, 8, 0x1082);
    draw_round_rect(18, 98, 444, 144, 8, rx.listening ? C_GOOD : C_WARN);

    if (!rx.capture_available)
    {
        draw_text(36, 120, "APONTE O CONTROLE ORIGINAL", C_TEXT, 0x1082, 2);
        draw_text(36, 154, "E PRESSIONE A TECLA DESEJADA", C_TEXT, 0x1082, 2);
        draw_text(36, 194, "GIRE: ACAO   CLIQUE: CONFIRMA", C_MUTED, 0x1082, 1);
        draw_text(36, 216, "PADRAO REMOVE A CONFIGURACAO SALVA", C_MUTED, 0x1082, 1);
        return;
    }

    snprintf(line, sizeof(line), "CAPTURADO: %s", rx.protocol);
    draw_text(36, 116, line, C_GOOD, 0x1082, 2);
    snprintf(line, sizeof(line), "END: 0x%04X   CMD: 0x%04X", rx.address, rx.command);
    draw_text(36, 150, line, C_TEXT, 0x1082, 1);
    snprintf(
        line, sizeof(line), "BITS: %u   RAW: %u   %s",
        rx.bits, rx.raw_length,
        rx.captured_as_raw ? "REPLAY RAW38" : "PROTOCOLO NATIVO"
    );
    draw_text(36, 174, line, C_TEXT, 0x1082, 1);
    draw_text(36, 207, "CAPTURA PRONTA - PRESSIONE SALVAR", C_GOOD, 0x1082, 1);
}

void draw_ir_learn()
{
    using namespace arepo::display;
    fill_screen(C_BG);
    draw_header();
    draw_top_back();
    draw_ir_learn_dynamic();

    draw_ir_learn_actions();
}

void draw_ir_learn_actions()
{
    const auto& a = arepo::app::state();
    const bool custom =
        static_cast<arepo::ir::RemoteProfile>(a.ir_learn_profile) ==
        arepo::ir::RemoteProfile::Custom;

    draw_button(18, 260, 140, 44, "SALVAR", a.ir_learn_menu_action == 0);
    draw_button(170, 260, 140, 44, custom ? "NOME" : "NOME --", a.ir_learn_menu_action == 1);
    draw_button(322, 260, 140, 44, "PADRAO", a.ir_learn_menu_action == 2);
}

void draw_ir_rename()
{
    using namespace arepo::display;
    const auto& a = arepo::app::state();
    constexpr const char* chars = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_";

    fill_screen(C_BG);
    draw_header();
    draw_top_back();
    draw_text(24, 58, "NOME DO BOTAO PERSONAL", C_SELECT, C_BG, 2);
    fill_round_rect(24, 92, 432, 60, 8, 0x1082);
    draw_round_rect(24, 92, 432, 60, 8, C_SELECT);
    draw_text(42, 112, a.ir_rename_text[0] ? a.ir_rename_text : "_", C_TEXT, 0x1082, 3);
    draw_text(24, 172, "CARACTERE", C_MUTED, C_BG, 1);
    char selected[2] = {chars[a.ir_rename_char], 0};
    draw_button(174, 164, 132, 54, selected[0] == ' ' ? "ESPACO" : selected, true);
    draw_text(24, 236, "GIRE: ESCOLHE   CLIQUE: ADICIONA", C_TEXT, C_BG, 1);
    draw_text(24, 256, "JOY ESQ: APAGA   JOY DIR: SALVA", C_GOOD, C_BG, 1);
    draw_text(24, 282, "SEGURE O ENCODER PARA VOLTAR", C_MUTED, C_BG, 1);
}

void draw_ir_button(
    int action,
    bool selected
)
{
    using namespace arepo::display;

    const auto profile =
        static_cast<arepo::ir::RemoteProfile>(
            arepo::app::state()
                .ir_profile
        );

    arepo::ir::ButtonMeta meta;
    IrVisualButton rect;

    if (
        !arepo::ir::action_meta(
            profile,
            action,
            meta
        ) ||
        !ir_visual_button_rect(
            profile,
            action,
            rect
        )
    )
    {
        return;
    }

    draw_button(
        rect.x,
        rect.y,
        rect.w,
        rect.h,
        meta.label,
        selected
    );

    if (!meta.tx_ready)
    {
        draw_text(
            rect.x + rect.w - 12,
            rect.y + 6,
            "?",
            C_WARN,
            selected
            ? C_SELECT
            : C_BG,
            1
        );
    }
}

void draw_ir_profile_selector()
{
    using namespace arepo::display;

    const auto& a =
        arepo::app::state();

    const int current =
        a.ir_profile;

    constexpr int X0 = 8;
    constexpr int Y = 60;
    constexpr int W = 77;
    constexpr int H = 28;

    constexpr const char* LABELS[6] =
    {
        "SAMSUNG",
        "MULTI",
        "SKY",
        "H-BUSTER",
        "LG AC",
        "PERSONAL"
    };

    for (int i = 0; i < 6; ++i)
    {
        const bool active =
            i == current;

        const int x =
            X0 + i * W;

        fill_round_rect(
            x,
            Y,
            W - 5,
            H,
            6,
            active
            ? C_SELECT
            : C_BG
        );

        draw_round_rect(
            x,
            Y,
            W - 5,
            H,
            6,
            (
                a.ir_profile_focus &&
                active
            )
            ? C_WARN
            : (
                active
                ? C_SELECT
                : C_LINE
            )
        );

        if (
            a.ir_profile_focus &&
            active
        )
        {
            // Double outline = profile row currently owns joystick focus.
            draw_round_rect(
                x + 2,
                Y + 2,
                W - 9,
                H - 4,
                5,
                C_WARN
            );
        }

        const int tw =
            static_cast<int>(
                strlen(LABELS[i])
            ) * 6;

        draw_text(
            x +
                ((W - 5) - tw) / 2,
            Y + 10,
            LABELS[i],
            active
            ? 0x0843
            : C_TEXT,
            active
            ? C_SELECT
            : C_BG,
            1
        );
    }
}

[[maybe_unused]] void draw_ir_status()
{
    using namespace arepo::display;

    const auto& irs =
        arepo::ir::state();

    fill_rect(
        10,
        284,
        460,
        24,
        C_BG
    );

    char status[112];

    const auto profile =
        static_cast<arepo::ir::RemoteProfile>(
            arepo::app::state()
                .ir_profile
        );

    const int action =
        arepo::app::state()
            .ir_action;

    if (
        !arepo::ir::action_ready(
            profile,
            action
        )
    )
    {
        arepo::ir::ButtonMeta meta;
        const char* label = "?";

        if (
            arepo::ir::action_meta(
                profile,
                action,
                meta
            )
        )
        {
            label = meta.label;
        }

        snprintf(
            status,
            sizeof(status),
            "%s / %s: UI READY - IR CODE NEEDS LEARN",
            arepo::ir::profile_label(
                profile
            ),
            label
        );
    }
    else
    {
        snprintf(
            status,
            sizeof(status),
            "TX %lu  LAST: %s  GPIO1",
            static_cast<unsigned long>(
                irs.tx_count
            ),
            irs.last_label
        );
    }

    draw_text(
        12,
        290,
        status,
        (
            arepo::ir::action_ready(
                profile,
                action
            ) &&
            irs.ready
        )
        ? C_GOOD
        : C_WARN,
        C_BG,
        1
    );
}

struct LgAcButtonLayout
{
    int x;
    int y;
    int w;
    int h;
    const char* label;
};

constexpr LgAcButtonLayout LG_AC_BUTTONS[] =
{
    {  24, 112, 136, 34, "POWER" },
    { 172, 112, 136, 34, "MODE" },
    { 320, 112, 136, 34, "FAN" },

    {  24, 154, 136, 34, "TEMP -" },
    { 172, 154, 136, 34, "TEMP +" },
    { 320, 154, 136, 34, "JET" },

    {  24, 196, 136, 34, "SWING V" },
    { 172, 196, 136, 34, "SWING H" },
    { 320, 196, 136, 34, "LIGHT" },
};

static_assert(
    sizeof(LG_AC_BUTTONS) /
        sizeof(LG_AC_BUTTONS[0]) ==
    static_cast<size_t>(
        arepo::ir::LgAcAction::Count
    ),
    "LG AC UI layout must match action enum"
);

void draw_lg_ac_button(
    int action,
    bool selected
)
{
    using namespace arepo::display;

    if (
        action < 0 ||
        action >=
            static_cast<int>(
                arepo::ir::LgAcAction::Count
            )
    )
    {
        return;
    }

    const auto& b =
        LG_AC_BUTTONS[action];

    draw_button(
        b.x,
        b.y,
        b.w,
        b.h,
        b.label,
        selected
    );
}

void draw_lg_ac_status()
{
    using namespace arepo::display;

    const auto& ac =
        arepo::ir::lg_ac_state();

    // Dedicated status area only; no full-screen refresh.
    fill_rect(
        18,
        238,
        444,
        68,
        C_BG
    );

    char line1[96];

    snprintf(
        line1,
        sizeof(line1),
        "%s   %uC   MODE:%s   FAN:%s",
        ac.power
        ? "ON"
        : "OFF",
        ac.temperature,
        arepo::ir::lg_ac_mode_label(
            ac.mode
        ),
        arepo::ir::lg_ac_fan_label(
            ac.fan
        )
    );

    draw_text(
        18,
        246,
        line1,
        ac.power
        ? C_GOOD
        : C_WARN,
        C_BG,
        1
    );

    char line2[96];

    snprintf(
        line2,
        sizeof(line2),
        "SWING V:%s  H:%s  LIGHT:%s",
        ac.swing_v ? "ON" : "OFF",
        ac.swing_h ? "ON" : "OFF",
        ac.light ? "ON" : "OFF"
    );

    draw_text(
        18,
        266,
        line2,
        C_MUTED,
        C_BG,
        1
    );

    char line3[96];

    snprintf(
        line3,
        sizeof(line3),
        "AKB75215401 / LG2  TX:%lu",
        static_cast<unsigned long>(
            ac.tx_count
        )
    );

    draw_text(
        18,
        286,
        line3,
        C_MUTED,
        C_BG,
        1
    );
}

void draw_lg_ac_remote()
{
    using namespace arepo::display;

    fill_screen(C_BG);
    draw_header();
    draw_top_back();


    draw_ir_profile_selector();

    const int selected =
        arepo::app::state()
            .lg_ac_action;

    for (
        int i = 0;
        i <
            static_cast<int>(
                arepo::ir::LgAcAction::Count
            );
        ++i
    )
    {
        draw_lg_ac_button(
            i,
            i == selected
        );
    }

    draw_lg_ac_status();
}


void draw_sky_channel_buffer()
{
    using namespace arepo::display;
    const auto& a = arepo::app::state();
    fill_rect(18, 91, 292, 17, C_BG);
    draw_text(18, 96, "CHANNEL", C_MUTED, C_BG, 1);
    const char* value = a.sky_channel_sending ? "ENVIANDO..." : (a.sky_channel_len > 0 ? a.sky_channel_buffer : "---");
    draw_text(82, 94, value, (a.sky_channel_len > 0 || a.sky_channel_sending) ? C_GOOD : C_MUTED, C_BG, a.sky_channel_sending ? 1 : 2);
    if (a.sky_channel_len > 0)
        draw_text(142, 96, "OK SEND / BACK DEL", C_MUTED, C_BG, 1);
}

void draw_ir_remote()
{
    if (
        static_cast<arepo::ir::RemoteProfile>(
            arepo::app::state()
                .ir_profile
        ) ==
        arepo::ir::RemoteProfile::LgAc
    )
    {
        draw_lg_ac_remote();
        return;
    }

    using namespace arepo::display;

    fill_screen(C_BG);
    draw_header();
    draw_top_back();
    draw_ir_profile_selector();

    const auto profile =
        static_cast<arepo::ir::RemoteProfile>(
            arepo::app::state()
                .ir_profile
        );

    const char* subtitle = "";

    switch (profile)
    {
        case arepo::ir::RemoteProfile::Samsung:
            subtitle = "SAMSUNG TV";
            break;

        case arepo::ir::RemoteProfile::Multilaser:
            subtitle = "MULTILASER";
            break;

        case arepo::ir::RemoteProfile::Sky:
            subtitle = "SKY";
            break;

        case arepo::ir::RemoteProfile::HBuster:
            subtitle = "H-BUSTER";
            break;

        case arepo::ir::RemoteProfile::Custom:
            subtitle = "PERSONAL / APRENDIDO";
            break;

        default:
            break;
    }

    if (profile == arepo::ir::RemoteProfile::Sky)
    {
        draw_sky_channel_buffer();
    }
    else
    {
        draw_text(18, 96, subtitle, C_MUTED, C_BG, 1);
    }

    draw_text(332, 96, "UP: DEVICES", C_MUTED, C_BG, 1);

    const int selected =
        arepo::app::state()
            .ir_action;

    const int count =
        arepo::ir::action_count(
            profile
        );

    for (
        int i = 0;
        i < count;
        ++i
    )
    {
        draw_ir_button(
            i,
            i == selected
        );
    }

    // No TX/LAST/GPIO debug footer in production UI.
}

String bytes_text(
    uint64_t bytes
)
{
    char buffer[32];

    if (
        bytes >=
        1024ULL * 1024ULL * 1024ULL
    )
    {
        snprintf(
            buffer,
            sizeof(buffer),
            "%.2f GB",
            static_cast<double>(bytes) /
            (
                1024.0 *
                1024.0 *
                1024.0
            )
        );
    }
    else if (
        bytes >=
        1024ULL * 1024ULL
    )
    {
        snprintf(
            buffer,
            sizeof(buffer),
            "%.1f MB",
            static_cast<double>(bytes) /
            (
                1024.0 *
                1024.0
            )
        );
    }
    else
    {
        snprintf(
            buffer,
            sizeof(buffer),
            "%.1f KB",
            static_cast<double>(bytes) /
            1024.0
        );
    }

    return String(buffer);
}

void draw_system_info()
{
    using namespace arepo::display;
    fill_screen(C_BG);
    draw_header();

    const auto& storage = arepo::storage::state();
    const auto& hardware = arepo::hardware::state();
    const auto& phone = arepo::phone::state();
    const auto& memory = arepo::system_state().memory;

    auto field = [](int y, const char* label, const String& value, uint16_t color)
    {
        draw_text(24, y, label, C_MUTED, C_BG, 1);
        fill_rect(143, y - 1, 313, 13, C_BG);
        draw_text(143, y, value.c_str(), color, C_BG, 1);
    };

    field(55, "VERSAO", "R5.15 ESTABILIZACAO", C_TEXT);
    field(76, "RTC", hardware.rtc_status + "  E" + String(hardware.rtc_read_errors) + " R" + String(hardware.recoveries), hardware.rtc_present && hardware.rtc_valid ? C_GOOD : C_WARN);
    field(97, "BMP280", hardware.bmp_status + "  E" + String(hardware.bmp_read_errors) + " I2C" + String(hardware.i2c_errors), hardware.bmp_present && hardware.bmp_valid ? C_GOOD : C_WARN);
    field(118, "SD", String(arepo::storage::status_text()) + "  F" + String(storage.mount_failures + storage.runtime_failures) + " R" + String(storage.recoveries), arepo::storage::ready() ? C_GOOD : C_WARN);
    field(139, "SD ESCRITA", String("ERROS ") + String(storage.write_failures), storage.write_failures == 0 ? C_GOOD : C_WARN);
    field(160, "PHONE LINK", String(phone.link_connected ? "CONECTADO" : "DESCONECTADO") + " RX" + String(phone.rx_count), phone.link_connected ? C_GOOD : C_MUTED);
    field(181, "FILA BLE", String("DROP ") + String(phone.rx_dropped) + "  TRUNC " + String(phone.rx_truncated), (phone.rx_dropped == 0 && phone.rx_truncated == 0) ? C_GOOD : C_WARN);
    field(202, "ENTRADAS", String("PEND ") + String(arepo::events::pending_count()) + "  DROP " + String(arepo::events::dropped_count()), arepo::events::dropped_count() == 0 ? C_GOOD : C_WARN);
    field(223, "HEAP LIVRE/MIN", bytes_text(memory.internal_free_bytes) + " / " + bytes_text(memory.internal_min_free_bytes), C_TEXT);
    field(244, "PSRAM LIVRE/MIN", bytes_text(memory.psram_free_bytes) + " / " + bytes_text(memory.psram_min_free_bytes), memory.psram_total_bytes > 0 ? C_GOOD : C_WARN);
    field(265, "UPTIME", String(millis() / 60000UL) + " MIN", C_TEXT);
    draw_text(158, 292, "PRESSIONE PARA VOLTAR", C_MUTED, C_BG, 1);
}
void draw_hid_sensitivity()
{
    using namespace arepo::display;

    const int selected =
        arepo::hid::state()
            .sensitivity;

    const char* labels[] =
    {
        "LOW",
        "MEDIUM",
        "HIGH"
    };

    const int x[] =
    {
        34,
        181,
        328
    };

    for (
        int i = 0;
        i < 3;
        ++i
    )
    {
        const bool active =
            i == selected;

        const uint16_t bg =
            active
            ? 0x2AEC
            : 0x1082;

        fill_rect(
            x[i],
            244,
            118,
            32,
            bg
        );

        const int chars =
            strlen(labels[i]);

        draw_text(
            x[i] +
            max(
                4,
                (118 - chars * 6) / 2
            ),
            256,
            labels[i],
            C_TEXT,
            bg,
            1
        );
    }
}

void draw_hid_mouse()
{
    using namespace arepo::display;

    fill_screen(C_BG);
    draw_header();

    const bool connected =
        arepo::phone::state()
            .link_connected;

    fill_rect(
        18,
        54,
        444,
        58,
        0x1082
    );

    draw_text(
        30,
        67,
        "BLE HID",
        C_MUTED,
        0x1082,
        1
    );

    draw_text(
        30,
        86,
        connected
        ? "CONNECTED"
        : "WAITING FOR PHONE",
        connected
        ? C_GOOD
        : C_WARN,
        0x1082,
        2
    );

    fill_rect(
        18,
        122,
        210,
        94,
        0x1082
    );

    fill_rect(
        252,
        122,
        210,
        94,
        0x1082
    );

    draw_text(
        32,
        140,
        "POINTER",
        C_MUTED,
        0x1082,
        1
    );

    draw_text(
        32,
        163,
        "JOYSTICK",
        C_TEXT,
        0x1082,
        2
    );

    draw_text(
        266,
        140,
        "SCROLL",
        C_MUTED,
        0x1082,
        1
    );

    draw_text(
        266,
        163,
        "ENCODER",
        C_TEXT,
        0x1082,
        2
    );

    draw_text(
        18,
        230,
        "SENSITIVITY",
        C_MUTED,
        C_BG,
        1
    );

    draw_hid_sensitivity();
}

} // namespace

namespace arepo::ui
{

void begin()
{
    Serial.println("[UI] Golden-style renderer + regional redraw READY");
}

void update()
{
    const auto& s =
        arepo::app::state();

    // Temperature is global but owns only its small cached header region.
    // Checking twice per second is inexpensive; the sensor itself updates at
    // one-second intervals and identical formatted values cause no drawing.
    static uint32_t last_temperature_check_ms = 0;
    if (
        !s.full_redraw &&
        millis() - last_temperature_check_ms >= 500UL
    )
    {
        last_temperature_check_ms = millis();
        draw_header_temperature();
    }

    // The persistent shell bar follows Wi-Fi/BLE/SD/time on every screen.
    // It owns only y=0..51 and never requests an application redraw.
    if (!s.full_redraw)
    {
        static char last_signature[192] = {0};
        static uint32_t last_check_ms = 0;

        if (millis() - last_check_ms >= 500UL)
        {
            last_check_ms = millis();
            char t[10];
            char d[16];
            char signature[192];
            system_time_text(t, sizeof(t), d, sizeof(d));

            const auto& p = arepo::phone::state();
            const auto& w = arepo::wifi_service::state();
            const bool playing = p.playback_state.equalsIgnoreCase("PLAYING");
            const bool charging =
                p.charging_state.equalsIgnoreCase("CHARGING") ||
                p.charging_state.equalsIgnoreCase("TRUE") ||
                p.charging_state == "1";

            snprintf(
                signature,
                sizeof(signature),
                "%s|%s|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%lu",
                t,
                d,
                w.connected ? 1 : 0,
                p.link_connected ? 1 : 0,
                p.app_active ? 1 : 0,
                p.battery,
                charging ? 1 : 0,
                arepo::storage::ready() ? 1 : 0,
                playing ? 1 : 0,
                arepo::phone::unread_count(),
                arepo::clock_app::state().alarm_enabled ? 1 : 0,
                arepo::hid::state().enabled ? 1 : 0,
                static_cast<unsigned long>(arepo::images::state().status_loaded_count)
            );

            if (strcmp(signature, last_signature) != 0)
            {
                strncpy(last_signature, signature, sizeof(last_signature) - 1);
                last_signature[sizeof(last_signature) - 1] = '\0';
                draw_home_status_bar();
            }
        }
    }
    if (s.full_redraw)
    {
        switch (s.screen)
        {
            case arepo::app::Screen::Home:
                draw_home_full();
                break;

            case arepo::app::Screen::Storage:
                draw_storage_screen();
                break;

            case arepo::app::Screen::ImageLab:
                draw_image_lab();
                break;

            case arepo::app::Screen::Clock:
                draw_clock_full();
                break;

            case arepo::app::Screen::Environment:
                draw_environment_screen();
                break;

            case arepo::app::Screen::EnvironmentCalibration:
                draw_environment_calibration_screen();
                break;

            case arepo::app::Screen::Sound:
                draw_sound_screen();
                break;

            case arepo::app::Screen::Calendar:
                draw_calendar_screen();
                break;

            case arepo::app::Screen::Phone:
                draw_phone_screen();
                break;

            case arepo::app::Screen::Wifi:
                draw_wifi_screen();
                break;

            case arepo::app::Screen::WifiNetworks:
                draw_wifi_networks_screen();
                break;

            case arepo::app::Screen::WifiApDetails:
                draw_wifi_ap_details_screen();
                break;

            case arepo::app::Screen::Media:
                draw_media_screen();
                break;

            case arepo::app::Screen::Inbox:
                draw_inbox_screen();
                break;

            case arepo::app::Screen::InboxDetail:
                draw_inbox_detail();
                break;

            case arepo::app::Screen::Files:
                draw_files_screen();
                break;

            case arepo::app::Screen::FileDetail:
                draw_file_detail();
                break;

            case arepo::app::Screen::FileRename:
                draw_file_rename();
                break;

            case arepo::app::Screen::FileMove:
                draw_file_move();
                break;

            case arepo::app::Screen::ImageViewer:
                draw_image_viewer();
                break;

            case arepo::app::Screen::FileShare:
                draw_file_share();
                break;

            case arepo::app::Screen::SystemMenu:
                draw_system_menu();
                break;

            case arepo::app::Screen::SystemInfo:
                draw_system_info();
                break;

            case arepo::app::Screen::IrMenu:
                draw_ir_menu();
                break;

            case arepo::app::Screen::IrReceiver:
                draw_ir_receiver();
                break;

            case arepo::app::Screen::IrLearn:
                draw_ir_learn();
                break;

            case arepo::app::Screen::IrRename:
                draw_ir_rename();
                break;

            case arepo::app::Screen::IrRemote:
                draw_ir_remote();
                break;

            case arepo::app::Screen::HidMouse:
                draw_hid_mouse();
                break;

            default:
                draw_placeholder();
                break;
        }

        arepo::app::clear_render_flags();
        return;
    }

    if (
        s.selection_dirty &&
        s.screen !=
            arepo::app::Screen::Home
    )
    {
        redraw_screen_selection();
        arepo::app::clear_render_flags();
        return;
    }

    if (
        s.content_dirty &&
        s.screen !=
            arepo::app::Screen::Home
    )
    {
        redraw_screen_content();
        arepo::app::clear_render_flags();
        return;
    }

    if (
        s.screen ==
        arepo::app::Screen::Clock
    )
    {
        update_clock_regions();
        return;
    }

    if (
        s.screen ==
        arepo::app::Screen::Home
    )
    {
        if (s.selection_dirty)
            draw_home_selection_only();

        if (s.footer_dirty)
            draw_footer();

        if (
            s.selection_dirty ||
            s.footer_dirty
        )
        {
            arepo::app::clear_render_flags();
        }
    }
}

void draw_photo_upload_progress()
{
    // WebServer's multipart parser is blocking. This deliberately redraws
    // only the small progress region between SD writes, every five percent.
    if (
        arepo::app::state().screen ==
            arepo::app::Screen::FileShare
    )
    {
        draw_file_share_dynamic();
    }
}

} // namespace arepo::ui
