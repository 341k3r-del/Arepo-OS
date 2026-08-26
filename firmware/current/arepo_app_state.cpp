#include "arepo_app_state.h"
#include "arepo_input.h"

#include <Arduino.h>
#include <time.h>

#include "arepo_clock.h"
#include "arepo_images.h"
#include "arepo_files.h"
#include "arepo_hid.h"
#include "arepo_music.h"
#include "arepo_phone.h"
#include "arepo_wifi.h"
#include "arepo_storage.h"
#include "arepo_ir.h"
#include "arepo_hardware.h"
#include "arepo_sound.h"

namespace
{

arepo::app::State g_state;
constexpr char IR_RENAME_CHARS[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_";

struct SkyChannelTransmission
{
    bool active = false;
    char digits[5] = {0};
    uint8_t count = 0;
    uint8_t index = 0;
    uint32_t next_step_ms = 0;
};

SkyChannelTransmission g_sky_tx;

constexpr const char* HOME_NAMES[
    arepo::app::HOME_ITEM_COUNT
] =
{
    "WI-FI",
    "IR REMOTE",
    "MOUSE",
    "MEDIA",
    "INBOX",
    "CLOCK",
    "FILES",
    "SYSTEM",
    "CLIMA",
    "SONS",
    "CALENDARIO",
    "RESERVA",
    "RESERVA",
    "RESERVA",
    "RESERVA",
    "RESERVA"
};

void mark_selection_change(
    int old_index
)
{
    const int old_page =
        old_index /
        arepo::app::HOME_ITEMS_PER_PAGE;

    const int new_page =
        g_state.home_selected /
        arepo::app::HOME_ITEMS_PER_PAGE;

    if (old_page != new_page)
    {
        g_state.previous_home_selected = -1;
        g_state.full_redraw = true;
    }
    else
    {
        g_state.previous_home_selected = old_index;
    }

    g_state.selection_dirty = true;
    g_state.content_dirty = true;
    g_state.footer_dirty = true;
}

void return_home()
{
    arepo::ir::set_receiver_enabled(false);

    g_state.screen =
        arepo::app::Screen::Home;

    g_state.full_redraw = true;
    g_state.selection_dirty = true;
    g_state.content_dirty = true;
    g_state.footer_dirty = true;

    Serial.println("[APP] Return HOME");
}

void open_ir_menu()
{
    arepo::ir::set_receiver_enabled(false);
    g_state.ir_menu_selected = 0;
    g_state.previous_ir_menu_selected = -1;
    g_state.screen = arepo::app::Screen::IrMenu;
    g_state.full_redraw = true;
}

void open_ir_remote()
{
    // Preserve the complete, physically validated transmitter behavior.
    arepo::ir::set_receiver_enabled(false);
    g_state.ir_action = 0;
    g_state.previous_ir_action = -1;
    g_state.ir_profile =
        static_cast<int>(
            arepo::ir::RemoteProfile::Samsung
        );
    g_state.previous_ir_profile = -1;
    g_state.ir_profile_focus = false;
    g_state.lg_ac_action = 0;
    g_state.previous_lg_ac_action = -1;
    g_state.screen = arepo::app::Screen::IrRemote;
    g_state.full_redraw = true;
}

void open_ir_receiver()
{
    arepo::ir::set_receiver_enabled(true);
    g_state.ir_receiver_action = 0;
    g_state.previous_ir_receiver_action = -1;
    g_state.screen = arepo::app::Screen::IrReceiver;
    g_state.full_redraw = true;
    g_state.content_dirty = true;
}

void open_ir_learning()
{
    const auto profile = static_cast<arepo::ir::RemoteProfile>(g_state.ir_profile);
    const int action =
        profile == arepo::ir::RemoteProfile::LgAc
        ? g_state.lg_ac_action
        : g_state.ir_action;

    g_state.ir_learn_profile = g_state.ir_profile;
    g_state.ir_learn_action = action;
    g_state.ir_learn_menu_action = 0;
    g_state.previous_ir_learn_menu_action = -1;

    if (!arepo::ir::begin_learning(profile, action))
        return;

    g_state.screen = arepo::app::Screen::IrLearn;
    g_state.full_redraw = true;
    g_state.content_dirty = true;
}

void close_ir_learning()
{
    arepo::ir::cancel_learning();
    g_state.screen = arepo::app::Screen::IrRemote;
    g_state.full_redraw = true;
    g_state.content_dirty = true;
}

void open_ir_rename()
{
    snprintf(
        g_state.ir_rename_text,
        sizeof(g_state.ir_rename_text),
        "%s",
        arepo::ir::custom_action_label(g_state.ir_learn_action)
    );
    g_state.ir_rename_char = 0;
    g_state.screen = arepo::app::Screen::IrRename;
    g_state.full_redraw = true;
}

void set_ir_menu_selection(int selected)
{
    selected = constrain(selected, 0, 1);
    if (selected == g_state.ir_menu_selected)
        return;

    g_state.previous_ir_menu_selected = g_state.ir_menu_selected;
    g_state.ir_menu_selected = selected;
    g_state.selection_dirty = true;
}

void activate_ir_menu_selection()
{
    if (g_state.ir_menu_selected == 0)
        open_ir_remote();
    else
        open_ir_receiver();
}


void open_home_item(
    int index
)
{
    if (
        index < 0 ||
        index >= arepo::app::HOME_ITEM_COUNT
    )
    {
        return;
    }

    if (index == 0)
    {
        g_state.screen =
            arepo::app::Screen::Wifi;

        g_state.wifi_action = 0;
        g_state.full_redraw = true;
        return;
    }

    if (index == 1)
    {
        open_ir_menu();
        return;
    }

    if (index == 2)
    {
        arepo::hid::set_enabled(
            true
        );

        g_state.screen =
            arepo::app::Screen::HidMouse;

        g_state.full_redraw = true;
        return;
    }

    if (index == 3)
    {
        // Music metadata/album art depend on Phone Link.
        // Re-open the GATT discovery path if the app is not active.
        arepo::phone::request_app_connection();

        g_state.screen =
            arepo::app::Screen::Media;

        g_state.media_action = 1;
        g_state.media_volume_mode = false;
        g_state.full_redraw = true;

        arepo::music::request_status();
        return;
    }

    if (index == 4)
    {
        g_state.screen =
            arepo::app::Screen::Inbox;

        const int count =
            arepo::phone::state()
                .notification_count;

        g_state.inbox_selected =
            count > 0
            ? count - 1
            : 0;

        g_state.full_redraw = true;
        return;
    }

    if (index == 5)
    {
        g_state.screen =
            arepo::app::Screen::Clock;

        arepo::clock_app::enter();

        g_state.full_redraw = true;
        return;
    }

    if (index == 6)
    {
        arepo::files::load_directory(
            "/MiniOS"
        );

        g_state.screen =
            arepo::app::Screen::Files;

        g_state.full_redraw = true;
        return;
    }

    if (index == 7)
    {
        g_state.system_selected = 0;

        g_state.screen =
            arepo::app::Screen::SystemMenu;

        g_state.full_redraw = true;
        return;
    }

    if (index >= 11)
        return;

    if (index == 8)
    {
        g_state.screen = arepo::app::Screen::Environment;
        g_state.full_redraw = true;
        return;
    }

    if (index == 9)
    {
        g_state.sound_action = 0;
        g_state.previous_sound_action = -1;
        g_state.screen = arepo::app::Screen::Sound;
        g_state.full_redraw = true;
        return;
    }

    if (index == 10)
    {
        const time_t now = time(nullptr);
        struct tm info;

        if (now >= 1700000000)
        {
            localtime_r(&now, &info);
            g_state.calendar_year = info.tm_year + 1900;
            g_state.calendar_month = info.tm_mon + 1;
            g_state.calendar_selected_day = info.tm_mday;
        }

        g_state.screen = arepo::app::Screen::Calendar;
        g_state.full_redraw = true;
        return;
    }

    g_state.placeholder_item = index;
    g_state.screen =
        arepo::app::Screen::Placeholder;

    g_state.full_redraw = true;
}

void encoder_move(
    int delta
)
{
    if (
        g_state.screen !=
        arepo::app::Screen::Home
    )
    {
        return;
    }

    const int old =
        g_state.home_selected;

    g_state.home_selected += delta;

    // Encoder = sequential/linear.
    if (
        g_state.home_selected >=
        arepo::app::HOME_ITEM_COUNT
    )
    {
        g_state.home_selected = 0;
    }

    if (g_state.home_selected < 0)
    {
        g_state.home_selected =
            arepo::app::HOME_ITEM_COUNT - 1;
    }

    if (old != g_state.home_selected)
        mark_selection_change(old);
}

void joystick_move(
    arepo::events::Type type
)
{
    if (
        g_state.screen !=
        arepo::app::Screen::Home
    )
    {
        return;
    }

    const int old =
        g_state.home_selected;

    int page =
        g_state.home_selected /
        arepo::app::HOME_ITEMS_PER_PAGE;

    const int local_index =
        g_state.home_selected %
        arepo::app::HOME_ITEMS_PER_PAGE;

    int row =
        local_index /
        arepo::app::HOME_COLUMNS;

    int col =
        local_index %
        arepo::app::HOME_COLUMNS;

    // Joystick = spatial, hard boundaries, no wrap-around.
    switch (type)
    {
        case arepo::events::Type::JoystickLeft:
            if (col > 0)
                --col;
            else if (page > 0)
            {
                --page;
                col = arepo::app::HOME_COLUMNS - 1;
            }
            break;

        case arepo::events::Type::JoystickRight:
            if (
                col <
                arepo::app::HOME_COLUMNS - 1
            )
            {
                ++col;
            }
            else if (
                page <
                arepo::app::HOME_PAGE_COUNT - 1
            )
            {
                ++page;
                col = 0;
            }
            break;

        case arepo::events::Type::JoystickUp:
            if (row > 0)
                --row;
            break;

        case arepo::events::Type::JoystickDown:
            if (
                row <
                arepo::app::HOME_ROWS - 1
            )
            {
                ++row;
            }
            break;

        default:
            return;
    }

    g_state.home_selected =
        page *
        arepo::app::HOME_ITEMS_PER_PAGE +
        row *
        arepo::app::HOME_COLUMNS +
        col;

    if (old != g_state.home_selected)
        mark_selection_change(old);
}

int home_item_at_touch(
    int16_t x,
    int16_t y
)
{
    constexpr int CARD_W = 106;
    constexpr int CARD_H = 82;
    constexpr int GAP_X = 10;
    constexpr int START_X = 13;

    constexpr int ROW_Y[2] =
    {
        70,
        164
    };

    const int page =
        g_state.home_selected /
        arepo::app::HOME_ITEMS_PER_PAGE;

    for (
        int i = 0;
        i < arepo::app::HOME_ITEMS_PER_PAGE;
        ++i
    )
    {
        const int col =
            i %
            arepo::app::HOME_COLUMNS;

        const int row =
            i /
            arepo::app::HOME_COLUMNS;

        const int card_x =
            START_X +
            col * (CARD_W + GAP_X);

        const int card_y =
            ROW_Y[row];

        if (
            x >= card_x &&
            x < card_x + CARD_W &&
            y >= card_y &&
            y < card_y + CARD_H
        )
        {
            return
                page *
                arepo::app::HOME_ITEMS_PER_PAGE +
                i;
        }
    }

    return -1;
}

bool storage_retest_touch(
    int16_t x,
    int16_t y
)
{
    return
        x >= 54 &&
        x <= 226 &&
        y >= 247 &&
        y <= 298;
}

bool storage_back_touch(
    int16_t x,
    int16_t y
)
{
    return
        x >= 254 &&
        x <= 426 &&
        y >= 247 &&
        y <= 298;
}

void handle_storage_event(
    const arepo::events::Event& event
)
{
    switch (event.type)
    {
        case arepo::events::Type::EncoderNext:
        case arepo::events::Type::JoystickRight:
            if (g_state.storage_action != 1)
            {
                g_state.storage_action = 1;
                g_state.selection_dirty = true;
            }
            return;

        case arepo::events::Type::EncoderPrevious:
        case arepo::events::Type::JoystickLeft:
            if (g_state.storage_action != 0)
            {
                g_state.storage_action = 0;
                g_state.selection_dirty = true;
            }
            return;

        case arepo::events::Type::EncoderPress:
        case arepo::events::Type::JoystickPress:
            if (g_state.storage_action == 0)
            {
                arepo::storage::retest();

                // Always synchronize launcher caches with current storage state.
                // If the card was removed, this clears stale cache references
                // and the Home safely returns to fallback graphics.
                arepo::images::reload_launcher_assets();
                arepo::images::reload_control_assets();

                g_state.full_redraw = true;
            }
            else
            {
                g_state.screen =
                    arepo::app::Screen::SystemMenu;

                g_state.full_redraw = true;
            }
            return;

        case arepo::events::Type::TouchPress:
            if (
                storage_retest_touch(
                    event.x,
                    event.y
                )
            )
            {
                arepo::storage::retest();
                arepo::images::reload_launcher_assets();
                arepo::images::reload_control_assets();

                g_state.storage_action = 0;
                g_state.full_redraw = true;
            }
            else if (
                storage_back_touch(
                    event.x,
                    event.y
                )
            )
            {
                g_state.screen =
                    arepo::app::Screen::SystemMenu;

                g_state.full_redraw = true;
            }
            return;

        default:
            return;
    }
}

bool image_button_touch(
    int index,
    int16_t x,
    int16_t y
)
{
    constexpr int BUTTON_Y = 258;
    constexpr int BUTTON_H = 46;
    constexpr int BUTTON_W = 126;
    constexpr int GAP = 12;
    constexpr int START_X = 39;

    const int bx =
        START_X +
        index * (BUTTON_W + GAP);

    return
        x >= bx &&
        x < bx + BUTTON_W &&
        y >= BUTTON_Y &&
        y < BUTTON_Y + BUTTON_H;
}

void run_image_action()
{
    switch (g_state.image_action)
    {
        case 0:
            arepo::images::load_test_png();
            g_state.full_redraw = true;
            break;

        case 1:
            arepo::images::load_test_jpeg();
            g_state.full_redraw = true;
            break;

        case 2:
            return_home();
            break;
    }
}

void handle_image_lab_event(
    const arepo::events::Event& event
)
{
    switch (event.type)
    {
        // Encoder = sequential.
        case arepo::events::Type::EncoderNext:
            if (g_state.image_action < 2)
                ++g_state.image_action;

            g_state.full_redraw = true;
            return;

        case arepo::events::Type::EncoderPrevious:
            if (g_state.image_action > 0)
                --g_state.image_action;

            g_state.full_redraw = true;
            return;

        // Joystick = spatial, horizontal, no wrap.
        case arepo::events::Type::JoystickLeft:
            if (g_state.image_action > 0)
                --g_state.image_action;

            g_state.full_redraw = true;
            return;

        case arepo::events::Type::JoystickRight:
            if (g_state.image_action < 2)
                ++g_state.image_action;

            g_state.full_redraw = true;
            return;

        case arepo::events::Type::EncoderPress:
        case arepo::events::Type::JoystickPress:
            run_image_action();
            return;

        // Touch = direct.
        case arepo::events::Type::TouchPress:
            for (int i = 0; i < 3; ++i)
            {
                if (
                    image_button_touch(
                        i,
                        event.x,
                        event.y
                    )
                )
                {
                    g_state.image_action = i;
                    run_image_action();
                    return;
                }
            }
            return;

        default:
            return;
    }
}


bool clock_back_touch(
    int16_t x,
    int16_t y
)
{
    return
        x >= 386 &&
        y >= 282 &&
        y < 316;
}

int clock_tab_at_touch(
    int16_t x,
    int16_t y
)
{
    if (
        y < 54 ||
        y >= 80
    )
    {
        return -1;
    }

    constexpr int START_X = 8;
    constexpr int TAB_W = 112;
    constexpr int GAP = 5;

    for (int i = 0; i < 4; ++i)
    {
        const int tx =
            START_X +
            i * (TAB_W + GAP);

        if (
            x >= tx &&
            x < tx + TAB_W
        )
        {
            return i;
        }
    }

    return -1;
}

int clock_control_at_touch(
    int16_t x,
    int16_t y
)
{
    using namespace arepo::clock_app;

    const Tab tab =
        state().tab;

    if (tab == Tab::Stopwatch)
    {
        if (y >= 224 && y < 258)
        {
            if (x >= 70 && x < 230)
                return 0;

            if (x >= 250 && x < 410)
                return 1;
        }

        return -1;
    }

    if (
        tab == Tab::Timer ||
        tab == Tab::Alarm
    )
    {
        if (y >= 207 && y < 239)
        {
            if (x >= 24 && x < 234)
                return 0;

            if (x >= 246 && x < 456)
                return 1;
        }

        if (y >= 245 && y < 277)
        {
            if (x >= 24 && x < 234)
                return 2;

            if (x >= 246 && x < 456)
                return 3;
        }
    }

    return -1;
}

void handle_clock_activation(
    arepo::clock_app::ActivateResult result
)
{
    if (
        result ==
        arepo::clock_app::ActivateResult::BackRequested
    )
    {
        return_home();
    }
}

void handle_clock_event(
    const arepo::events::Event& event
)
{
    using arepo::events::Type;

    switch (event.type)
    {
        // CLOCK-SPECIFIC POLICY:
        // Encoder owns ONLY the upper tab strip.
        case Type::EncoderNext:
            arepo::clock_app::move_tab_sequential(+1);
            return;

        case Type::EncoderPrevious:
            arepo::clock_app::move_tab_sequential(-1);
            return;

        // Encoder press is intentionally not used to activate lower
        // controls. This keeps the physical roles unambiguous.
        case Type::EncoderPress:
            return;

        // Joystick owns ONLY the lower controls.
        case Type::JoystickLeft:
            arepo::clock_app::move_control_left();
            return;

        case Type::JoystickRight:
            arepo::clock_app::move_control_right();
            return;

        case Type::JoystickUp:
            arepo::clock_app::move_control_up();
            return;

        case Type::JoystickDown:
            arepo::clock_app::move_control_down();
            return;

        case Type::JoystickPress:
            handle_clock_activation(
                arepo::clock_app::activate_selected()
            );
            return;

        // Touch = direct.
        case Type::TouchPress:
        {
            if (
                clock_back_touch(
                    event.x,
                    event.y
                )
            )
            {
                return_home();
                return;
            }

            const int tab =
                clock_tab_at_touch(
                    event.x,
                    event.y
                );

            if (tab >= 0)
            {
                arepo::clock_app::select_tab_direct(
                    tab
                );
                return;
            }

            const int control =
                clock_control_at_touch(
                    event.x,
                    event.y
                );

            if (control >= 0)
            {
                handle_clock_activation(
                    arepo::clock_app::activate_control_direct(
                        control
                    )
                );
            }

            return;
        }

        default:
            return;
    }
}


bool top_back_touch(
    int16_t x,
    int16_t y
)
{
    // The notification bar is informational and never acts as BACK. A small
    // bottom button is exposed only on screens whose footer is actually free.
    bool enabled = false;

    switch (g_state.screen)
    {
        case arepo::app::Screen::Phone:
        case arepo::app::Screen::WifiNetworks:
        case arepo::app::Screen::WifiApDetails:
        case arepo::app::Screen::Media:
        case arepo::app::Screen::Inbox:
        case arepo::app::Screen::InboxDetail:
        case arepo::app::Screen::IrMenu:
            enabled = true;
            break;

        default:
            break;
    }

    return enabled && x >= 374 && y >= 276;
}

void handle_phone_event(
    const arepo::events::Event& event
)
{
    using arepo::events::Type;

    switch (event.type)
    {
        case Type::EncoderPress:
        case Type::JoystickPress:
            return_home();
            return;

        case Type::TouchPress:
            if (top_back_touch(event.x, event.y))
                return_home();
            return;

        default:
            return;
    }
}

void handle_wifi_event(
    const arepo::events::Event& event
)
{
    using arepo::events::Type;

    auto activate = []()
    {
        switch (g_state.wifi_action)
        {
            case 0:
            {
                const auto& wifi =
                    arepo::wifi_service::state();

                // If a completed scan is already available, SCAN becomes
                // NETWORKS and opens the analyzer list. Otherwise start a
                // fresh asynchronous scan exactly as before.
                if (
                    wifi.scan_ready &&
                    !wifi.scan_running &&
                    wifi.scan_count > 0
                )
                {
                    g_state.wifi_network_selected = 0;
                    g_state.previous_wifi_network_selected = -1;
                    g_state.wifi_network_first_visible = 0;
                    g_state.screen =
                        arepo::app::Screen::WifiNetworks;
                    g_state.full_redraw = true;
                    return;
                }

                arepo::wifi_service::request_scan();
                break;
            }

            case 1:
                arepo::wifi_service::start_saved_connection();
                break;

            case 2:
                arepo::wifi_service::forget();
                break;

            default:
                return_home();
                return;
        }

        g_state.full_redraw = true;
    };

    switch (event.type)
    {
        case Type::EncoderNext:
        case Type::JoystickRight:
            g_state.wifi_action =
                min(
                    3,
                    g_state.wifi_action + 1
                );
            g_state.selection_dirty = true;
            break;

        case Type::EncoderPrevious:
        case Type::JoystickLeft:
            g_state.wifi_action =
                max(
                    0,
                    g_state.wifi_action - 1
                );
            g_state.selection_dirty = true;
            break;

        case Type::EncoderPress:
        case Type::JoystickPress:
            activate();
            break;

        case Type::TouchPress:
            if (top_back_touch(event.x, event.y))
            {
                return_home();
                break;
            }

            if (
                event.y >= 252 &&
                event.y < 304
            )
            {
                const int slot =
                    constrain(
                        event.x / 120,
                        0,
                        3
                    );

                g_state.wifi_action =
                    slot;

                activate();
            }
            break;

        default:
            break;
    }
}


constexpr int WIFI_ANALYZER_VISIBLE_ROWS = 5;

void normalize_wifi_network_window()
{
    const int count =
        arepo::wifi_service::state()
            .scan_count;

    if (count <= 0)
    {
        g_state.wifi_network_selected = 0;
        g_state.wifi_network_first_visible = 0;
        return;
    }

    g_state.wifi_network_selected =
        constrain(
            g_state.wifi_network_selected,
            0,
            count - 1
        );

    if (
        g_state.wifi_network_selected <
        g_state.wifi_network_first_visible
    )
    {
        g_state.wifi_network_first_visible =
            g_state.wifi_network_selected;
    }

    if (
        g_state.wifi_network_selected >=
        g_state.wifi_network_first_visible +
            WIFI_ANALYZER_VISIBLE_ROWS
    )
    {
        g_state.wifi_network_first_visible =
            g_state.wifi_network_selected -
            WIFI_ANALYZER_VISIBLE_ROWS +
            1;
    }

    const int max_first =
        max(
            0,
            count -
                WIFI_ANALYZER_VISIBLE_ROWS
        );

    g_state.wifi_network_first_visible =
        constrain(
            g_state.wifi_network_first_visible,
            0,
            max_first
        );
}

void set_wifi_network_selection(
    int next
)
{
    const int count =
        arepo::wifi_service::state()
            .scan_count;

    if (count <= 0)
        return;

    next =
        constrain(
            next,
            0,
            count - 1
        );

    if (
        next ==
        g_state.wifi_network_selected
    )
    {
        return;
    }

    const int old_first =
        g_state.wifi_network_first_visible;

    g_state.previous_wifi_network_selected =
        g_state.wifi_network_selected;

    g_state.wifi_network_selected =
        next;

    normalize_wifi_network_window();

    if (
        old_first !=
        g_state.wifi_network_first_visible
    )
    {
        // Viewport changed: redraw ONLY the Wi-Fi list region.
        // Header/footer remain untouched to eliminate full-screen spike.
        g_state.content_dirty = true;
    }
    else
    {
        // Same viewport: redraw only old/new rows.
        g_state.selection_dirty = true;
    }
}

void open_wifi_ap_details()
{
    const int count =
        arepo::wifi_service::state()
            .scan_count;

    if (
        count <= 0 ||
        g_state.wifi_network_selected < 0 ||
        g_state.wifi_network_selected >=
            count
    )
    {
        return;
    }

    g_state.screen =
        arepo::app::Screen::WifiApDetails;

    g_state.full_redraw = true;
}

void handle_wifi_networks_event(
    const arepo::events::Event& event
)
{
    using arepo::events::Type;

    switch (event.type)
    {
        case Type::EncoderNext:
        case Type::JoystickDown:
            set_wifi_network_selection(
                g_state.wifi_network_selected + 1
            );
            return;

        case Type::EncoderPrevious:
        case Type::JoystickUp:
            set_wifi_network_selection(
                g_state.wifi_network_selected - 1
            );
            return;

        case Type::EncoderPress:
        case Type::JoystickPress:
            open_wifi_ap_details();
            return;

        case Type::JoystickLeft:
            g_state.screen =
                arepo::app::Screen::Wifi;
            g_state.full_redraw = true;
            return;

        case Type::TouchPress:
        {
            // Header BACK is handled globally before this handler.
            if (
                event.x < 10 ||
                event.x >= 470 ||
                event.y < 52 ||
                event.y >= 267
            )
            {
                return;
            }

            const int slot =
                (event.y - 52) / 43;

            if (
                slot < 0 ||
                slot >= WIFI_ANALYZER_VISIBLE_ROWS
            )
            {
                return;
            }

            const int index =
                g_state.wifi_network_first_visible +
                slot;

            if (
                index < 0 ||
                index >=
                    arepo::wifi_service::state()
                        .scan_count
            )
            {
                return;
            }

            g_state.previous_wifi_network_selected =
                g_state.wifi_network_selected;

            g_state.wifi_network_selected =
                index;

            open_wifi_ap_details();
            return;
        }

        default:
            return;
    }
}

void handle_wifi_ap_details_event(
    const arepo::events::Event& event
)
{
    using arepo::events::Type;

    switch (event.type)
    {
        case Type::EncoderPress:
        case Type::JoystickPress:
        case Type::JoystickLeft:
            g_state.screen =
                arepo::app::Screen::WifiNetworks;
            g_state.full_redraw = true;
            return;

        default:
            return;
    }
}


void activate_media_action()
{
    switch (g_state.media_action)
    {
        case 0:
            arepo::music::send_previous();
            break;

        case 1:
            arepo::music::send_play_pause();
            break;

        case 2:
            arepo::music::send_next();
            break;

        case 3:
            // Volume tile is informational/selectable only.
            // Encoder rotation controls volume from any Media selection.
            break;

        default:
            return;
    }
}

void handle_media_event(
    const arepo::events::Event& event
)
{
    using arepo::events::Type;

    switch (event.type)
    {
        case Type::EncoderNext:
            arepo::music::send_volume_up();
            return;

        case Type::EncoderPrevious:
            arepo::music::send_volume_down();
            return;

        case Type::EncoderPress:
            return;

        case Type::JoystickRight:
        {
            const int old =
                g_state.media_action;

            g_state.media_action =
                min(
                    3,
                    g_state.media_action + 1
                );

            if (old != g_state.media_action)
                g_state.selection_dirty = true;

            return;
        }

        case Type::JoystickLeft:
        {
            const int old =
                g_state.media_action;

            g_state.media_action =
                max(
                    0,
                    g_state.media_action - 1
                );

            if (old != g_state.media_action)
                g_state.selection_dirty = true;

            return;
        }

        case Type::JoystickPress:
            activate_media_action();
            return;

        case Type::TouchPress:
        {
            if (top_back_touch(event.x, event.y))
            {
                return_home();
                return;
            }

            if (
                event.y >= 196 &&
                event.y < 250
            )
            {
                if (event.x < 108)
                    g_state.media_action = 0;
                else if (event.x < 242)
                    g_state.media_action = 1;
                else if (event.x < 348)
                    g_state.media_action = 2;
                else
                    g_state.media_action = 3;

                activate_media_action();
            }

            return;
        }

        default:
            return;
    }
}

void open_inbox_selected()
{
    const int count =
        arepo::phone::state()
            .notification_count;

    if (
        count <= 0 ||
        g_state.inbox_selected < 0 ||
        g_state.inbox_selected >= count
    )
    {
        return;
    }

    arepo::phone::mark_read(
        g_state.inbox_selected
    );

    g_state.screen =
        arepo::app::Screen::InboxDetail;

    g_state.full_redraw = true;
}

void handle_inbox_event(
    const arepo::events::Event& event
)
{
    using arepo::events::Type;

    const int count =
        arepo::phone::state()
            .notification_count;

    switch (event.type)
    {
        case Type::EncoderNext:
        case Type::JoystickDown:
            if (
                count > 0 &&
                g_state.inbox_selected <
                    count - 1
            )
            {
                ++g_state.inbox_selected;
                g_state.full_redraw = true;
            }
            break;

        case Type::EncoderPrevious:
        case Type::JoystickUp:
            if (
                g_state.inbox_selected > 0
            )
            {
                --g_state.inbox_selected;
                g_state.full_redraw = true;
            }
            break;

        case Type::EncoderPress:
        case Type::JoystickPress:
            open_inbox_selected();
            break;

        case Type::TouchPress:
            if (top_back_touch(event.x, event.y))
            {
                return_home();
                break;
            }

            if (
                event.y >= 72 &&
                event.y < 72 + 5 * 38
            )
            {
                const int slot =
                    (event.y - 72) / 38;

                const int first =
                    max(
                        0,
                        g_state.inbox_selected - 4
                    );

                const int item =
                    first + slot;

                if (item < count)
                {
                    g_state.inbox_selected =
                        item;

                    open_inbox_selected();
                }
            }
            break;

        default:
            break;
    }
}

void handle_inbox_detail_event(
    const arepo::events::Event& event
)
{
    using arepo::events::Type;

    if (
        event.type == Type::EncoderPress ||
        event.type == Type::JoystickPress ||
        (
            event.type == Type::TouchPress &&
            (
                top_back_touch(
                    event.x,
                    event.y
                ) ||
                event.y >= 270
            )
        )
    )
    {
        g_state.screen =
            arepo::app::Screen::Inbox;

        g_state.full_redraw = true;
    }
}


void files_return_to_list()
{
    g_state.screen =
        arepo::app::Screen::Files;

    g_state.full_redraw = true;
}

void open_files_selected()
{
    if (
        arepo::files::selected_is_directory()
    )
    {
        if (
            arepo::files::enter_selected_directory()
        )
        {
            // Golden R5.1 semantics:
            // changing directory changes breadcrumb, rows, counter and viewport.
            // That is a Files-screen redraw, not a row-selection redraw.
            g_state.full_redraw = true;
        }

        return;
    }

    if (
        arepo::files::prepare_selected_detail()
    )
    {
        g_state.screen =
            arepo::app::Screen::FileDetail;

        g_state.full_redraw = true;
    }
}

void activate_file_detail()
{
    const auto& f =
        arepo::files::state();

    int action =
        f.detail_action;

    if (f.detail_is_image)
    {
        // OPEN / RENAME / MOVE / DELETE / SHARE / BACK
        if (action == 0)
        {
            if (arepo::files::open_viewer())
            {
                g_state.screen =
                    arepo::app::Screen::ImageViewer;

                g_state.full_redraw = true;
            }

            return;
        }

        --action;
    }

    // Non-image or image after OPEN offset:
    // RENAME / MOVE / DELETE / SHARE / BACK
    if (action == 0)
    {
        arepo::files::begin_rename();

        g_state.screen =
            arepo::app::Screen::FileRename;

        g_state.full_redraw = true;
        return;
    }

    if (action == 1)
    {
        arepo::files::begin_move();

        g_state.screen =
            arepo::app::Screen::FileMove;

        g_state.full_redraw = true;
        return;
    }

    if (action == 2)
    {
        const bool deleted =
            arepo::files::delete_selected_detail();

        if (deleted)
            files_return_to_list();
        else
            g_state.content_dirty = true;

        return;
    }

    if (action == 3)
    {
        arepo::files::start_share();

        g_state.screen =
            arepo::app::Screen::FileShare;

        g_state.full_redraw = true;
        return;
    }

    files_return_to_list();
}


int files_touch_slot_from_y(
    int y
)
{
    // Files-only touch mapping.
    // The visual cards are:
    //   top = 66 + slot*42
    //   height = 39
    // Use the center of each actual card rather than hard boundaries.
    // This tolerates small local non-linearity/jitter from the resistive panel.
    constexpr int ROW_TOP = 66;
    constexpr int ROW_STEP = 42;
    constexpr int ROW_H = 39;
    constexpr int ROW_CENTER_OFFSET = ROW_H / 2; // 19
    constexpr int ACCEPT_RADIUS = 27;

    int best_slot = -1;
    int best_distance = 32767;

    for (
        int slot = 0;
        slot < arepo::files::VISIBLE_ROWS;
        ++slot
    )
    {
        const int center_y =
            ROW_TOP +
            slot * ROW_STEP +
            ROW_CENTER_OFFSET;

        const int distance =
            abs(y - center_y);

        if (distance < best_distance)
        {
            best_distance = distance;
            best_slot = slot;
        }
    }

    if (best_distance > ACCEPT_RADIUS)
        return -1;

    return best_slot;
}

void handle_files_event(
    const arepo::events::Event& event
)
{
    using arepo::events::Type;

    switch (event.type)
    {
        case Type::EncoderNext:
        case Type::JoystickDown:
        {
            const int old_selected =
                arepo::files::state().selected;

            const int old_first =
                arepo::files::state().first_visible;

            arepo::files::move_selection(+1);

            if (
                old_selected !=
                arepo::files::state().selected
            )
            {
                if (
                    old_first ==
                    arepo::files::state().first_visible
                )
                {
                    g_state.previous_files_selected =
                        old_selected;

                    g_state.selection_dirty = true;
                }
                else
                {
                    g_state.content_dirty = true;
                }
            }

            return;
        }

        case Type::EncoderPrevious:
        case Type::JoystickUp:
        {
            const int old_selected =
                arepo::files::state().selected;

            const int old_first =
                arepo::files::state().first_visible;

            arepo::files::move_selection(-1);

            if (
                old_selected !=
                arepo::files::state().selected
            )
            {
                if (
                    old_first ==
                    arepo::files::state().first_visible
                )
                {
                    g_state.previous_files_selected =
                        old_selected;

                    g_state.selection_dirty = true;
                }
                else
                {
                    g_state.content_dirty = true;
                }
            }

            return;
        }

        case Type::EncoderPress:
        case Type::JoystickPress:
            open_files_selected();
            return;

        case Type::JoystickLeft:
            if (arepo::files::go_parent())
            {
                g_state.full_redraw = true;
            }
            else
            {
                return_home();
            }
            return;

        case Type::TouchPress:
        {
            const int slot =
                files_touch_slot_from_y(
                    event.y
                );

            if (slot < 0)
                return;

            const int item =
                arepo::files::state()
                    .first_visible +
                slot;

            if (
                item < 0 ||
                item >=
                    arepo::files::state()
                        .entry_count
            )
            {
                return;
            }

            if (
                arepo::files::select_index(
                    item
                )
            )
            {
                // Preserve golden settling before opening.
                delay(30);

                // Same logical open path as joystick/encoder.
                open_files_selected();
            }

            return;
        }

        default:
            return;
    }
}

void handle_file_detail_event(
    const arepo::events::Event& event
)
{
    using arepo::events::Type;

    switch (event.type)
    {
        case Type::EncoderNext:
        case Type::JoystickRight:
            arepo::files::move_detail_action(+1);
            g_state.selection_dirty = true;
            return;

        case Type::EncoderPrevious:
        case Type::JoystickLeft:
            arepo::files::move_detail_action(-1);
            g_state.selection_dirty = true;
            return;

        case Type::EncoderPress:
        case Type::JoystickPress:
            activate_file_detail();
            return;

        case Type::TouchPress:
        {
            if (top_back_touch(event.x, event.y))
            {
                files_return_to_list();
                return;
            }

            if (
                event.y >= 232 &&
                event.y < 292
            )
            {
                const int count =
                    arepo::files::detail_action_count();

                const int w =
                    456 / max(1, count);

                int action =
                    (event.x - 12) / max(1, w);

                action =
                    constrain(
                        action,
                        0,
                        count - 1
                    );

                while (
                    arepo::files::state()
                        .detail_action < action
                )
                {
                    arepo::files::move_detail_action(+1);
                }

                while (
                    arepo::files::state()
                        .detail_action > action
                )
                {
                    arepo::files::move_detail_action(-1);
                }

                activate_file_detail();
            }

            return;
        }

        default:
            return;
    }
}

void handle_file_rename_event(
    const arepo::events::Event& event
)
{
    using arepo::events::Type;

    // IMPORTANT: no TouchPress handling on Rename by design.
    switch (event.type)
    {
        case Type::EncoderNext:
            g_state.previous_rename_key =
                arepo::files::state().rename_key;

            arepo::files::rename_move_sequential(+1);

            g_state.selection_dirty = true;
            return;

        case Type::EncoderPrevious:
            g_state.previous_rename_key =
                arepo::files::state().rename_key;

            arepo::files::rename_move_sequential(-1);

            g_state.selection_dirty = true;
            return;

        case Type::EncoderPress:
            arepo::files::rename_backspace();
            g_state.content_dirty = true;
            return;

        case Type::JoystickLeft:
            g_state.previous_rename_key =
                arepo::files::state().rename_key;

            arepo::files::rename_move_spatial(-1, 0);

            g_state.selection_dirty = true;
            return;

        case Type::JoystickRight:
            g_state.previous_rename_key =
                arepo::files::state().rename_key;

            arepo::files::rename_move_spatial(+1, 0);

            g_state.selection_dirty = true;
            return;

        case Type::JoystickUp:
            g_state.previous_rename_key =
                arepo::files::state().rename_key;

            arepo::files::rename_move_spatial(0, -1);

            g_state.selection_dirty = true;
            return;

        case Type::JoystickDown:
            g_state.previous_rename_key =
                arepo::files::state().rename_key;

            arepo::files::rename_move_spatial(0, +1);

            g_state.selection_dirty = true;
            return;

        case Type::JoystickPress:
            if (arepo::files::rename_activate())
            {
                g_state.screen =
                    arepo::app::Screen::FileDetail;

                g_state.full_redraw = true;
            }
            else
            {
                g_state.content_dirty = true;
            }

            return;

        default:
            return;
    }
}

void handle_file_move_event(
    const arepo::events::Event& event
)
{
    using arepo::events::Type;

    switch (event.type)
    {
        case Type::EncoderNext:
        case Type::JoystickDown:
        {
            const int old =
                arepo::files::state().move_selected;

            const int old_first =
                arepo::files::state().move_first_visible;

            arepo::files::move_destination(+1);

            if (
                old !=
                arepo::files::state().move_selected
            )
            {
                if (
                    old_first ==
                    arepo::files::state().move_first_visible
                )
                {
                    g_state.previous_file_move_selected =
                        old;

                    g_state.selection_dirty = true;
                }
                else
                {
                    g_state.content_dirty = true;
                }
            }

            return;
        }

        case Type::EncoderPrevious:
        case Type::JoystickUp:
        {
            const int old =
                arepo::files::state().move_selected;

            const int old_first =
                arepo::files::state().move_first_visible;

            arepo::files::move_destination(-1);

            if (
                old !=
                arepo::files::state().move_selected
            )
            {
                if (
                    old_first ==
                    arepo::files::state().move_first_visible
                )
                {
                    g_state.previous_file_move_selected =
                        old;

                    g_state.selection_dirty = true;
                }
                else
                {
                    g_state.content_dirty = true;
                }
            }

            return;
        }

        case Type::EncoderPress:
        case Type::JoystickPress:
            if (arepo::files::execute_move())
                files_return_to_list();
            else
                g_state.content_dirty = true;
            return;

        case Type::TouchPress:
        {
            if (top_back_touch(event.x, event.y))
            {
                g_state.screen =
                    arepo::app::Screen::FileDetail;

                g_state.full_redraw = true;
                return;
            }

            if (
                event.y >= 70 &&
                event.y < 70 + 6 * 34
            )
            {
                const int slot =
                    (event.y - 70) / 34;

                const int item =
                    arepo::files::state()
                        .move_first_visible +
                    slot;

                if (
                    item >= 0 &&
                    item <
                    arepo::files::state()
                        .move_count
                )
                {
                    while (
                        arepo::files::state()
                            .move_selected < item
                    )
                    {
                        arepo::files::move_destination(+1);
                    }

                    while (
                        arepo::files::state()
                            .move_selected > item
                    )
                    {
                        arepo::files::move_destination(-1);
                    }

                    if (arepo::files::execute_move())
                        files_return_to_list();
                    else
                        g_state.content_dirty = true;
                }
            }

            return;
        }

        default:
            return;
    }
}

void handle_image_viewer_event(
    const arepo::events::Event& event
)
{
    using arepo::events::Type;

    if (
        event.type == Type::EncoderPress ||
        event.type == Type::JoystickPress ||
        (
            event.type == Type::TouchPress &&
            (
                top_back_touch(
                    event.x,
                    event.y
                ) ||
                event.y >= 270
            )
        )
    )
    {
        arepo::files::close_viewer();

        g_state.screen =
            arepo::app::Screen::FileDetail;

        g_state.full_redraw = true;
    }
}

void handle_file_share_event(
    const arepo::events::Event& event
)
{
    using arepo::events::Type;

    if (
        event.type == Type::EncoderPress ||
        event.type == Type::JoystickPress ||
        (
            event.type == Type::TouchPress &&
            (
                top_back_touch(
                    event.x,
                    event.y
                ) ||
                event.y >= 270
            )
        )
    )
    {
        arepo::files::stop_share();

        g_state.screen =
            arepo::app::Screen::FileDetail;

        g_state.full_redraw = true;
    }
}


void handle_global_back()
{
    using Screen =
        arepo::app::Screen;

    switch (g_state.screen)
    {
        case Screen::Home:
            return;

        case Screen::EnvironmentCalibration:
            g_state.screen = Screen::Environment;
            g_state.full_redraw = true;
            return;

        case Screen::InboxDetail:
            g_state.screen =
                Screen::Inbox;

            g_state.full_redraw = true;
            return;

        case Screen::WifiNetworks:
            g_state.screen =
                Screen::Wifi;

            g_state.full_redraw = true;
            return;

        case Screen::WifiApDetails:
            g_state.screen =
                Screen::WifiNetworks;

            g_state.full_redraw = true;
            return;

        case Screen::Files:
            if (arepo::files::go_parent())
            {
                g_state.full_redraw = true;
            }
            else
            {
                return_home();
            }
            return;

        case Screen::FileDetail:
            g_state.screen =
                Screen::Files;

            g_state.full_redraw = true;
            return;

        case Screen::FileRename:
        case Screen::FileMove:
        case Screen::ImageViewer:
            g_state.screen =
                Screen::FileDetail;

            g_state.full_redraw = true;
            return;

        case Screen::FileShare:
            arepo::files::stop_share();

            g_state.screen =
                Screen::FileDetail;

            g_state.full_redraw = true;
            return;

        case Screen::SystemInfo:
        case Screen::Storage:
            g_state.screen =
                Screen::SystemMenu;

            g_state.full_redraw = true;
            return;

        case Screen::IrRemote:
            g_state.screen = Screen::IrMenu;
            g_state.ir_menu_selected = 0;
            g_state.previous_ir_menu_selected = -1;
            g_state.full_redraw = true;
            return;

        case Screen::IrReceiver:
            arepo::ir::set_receiver_enabled(false);
            g_state.screen = Screen::IrMenu;
            g_state.ir_menu_selected = 1;
            g_state.previous_ir_menu_selected = -1;
            g_state.full_redraw = true;
            return;

        case Screen::IrRename:
            g_state.screen = Screen::IrLearn;
            g_state.full_redraw = true;
            return;

        case Screen::IrLearn:
            close_ir_learning();
            return;

        case Screen::IrMenu:
            return_home();
            return;

        case Screen::HidMouse:
            arepo::hid::set_enabled(
                false
            );

            return_home();
            return;

        case Screen::SystemMenu:
            return_home();
            return;

        default:
            return_home();
            return;
    }
}

constexpr int SOUND_ACTION_COUNT = 5;

void activate_sound_action()
{
    switch (g_state.sound_action)
    {
        case 0:
            arepo::sound::set_enabled(!arepo::sound::state().enabled);
            break;
        case 1:
            arepo::sound::set_alarm_enabled(!arepo::sound::state().alarm_enabled);
            break;
        case 2:
            arepo::sound::confirm();
            break;
        case 3:
            arepo::sound::error();
            break;
        case 4:
            arepo::sound::test_alarm();
            break;
        default:
            return;
    }
    g_state.content_dirty = true;
}

void handle_sound_event(const arepo::events::Event& event)
{
    using arepo::events::Type;

    if (
        event.type == Type::EncoderNext ||
        event.type == Type::JoystickDown
    )
    {
        g_state.previous_sound_action = g_state.sound_action;
        g_state.sound_action =
            (g_state.sound_action + 1) % SOUND_ACTION_COUNT;
        g_state.selection_dirty = true;
        return;
    }

    if (
        event.type == Type::EncoderPrevious ||
        event.type == Type::JoystickUp
    )
    {
        g_state.previous_sound_action = g_state.sound_action;
        g_state.sound_action =
            (g_state.sound_action - 1 + SOUND_ACTION_COUNT) %
            SOUND_ACTION_COUNT;
        g_state.selection_dirty = true;
        return;
    }

    if (
        event.type == Type::EncoderPress ||
        event.type == Type::JoystickPress
    )
    {
        activate_sound_action();
        return;
    }

    if (
        event.type == Type::TouchPress &&
        event.y >= 58 &&
        event.y < 273
    )
    {
        const int selected = (event.y - 58) / 43;

        if (selected >= 0 && selected < SOUND_ACTION_COUNT)
        {
            g_state.previous_sound_action = g_state.sound_action;
            g_state.sound_action = selected;
            g_state.selection_dirty = true;
            activate_sound_action();
        }
    }
}

bool app_calendar_leap_year(int year)
{
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

int app_calendar_days_in_month(int year, int month)
{
    static const uint8_t days[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
    return month == 2 && app_calendar_leap_year(year) ? 29 : days[month - 1];
}

int app_calendar_first_weekday(int year, int month)
{
    if (month < 3) { month += 12; --year; }
    const int k = year % 100;
    const int j = year / 100;
    const int h = (1 + (13 * (month + 1)) / 5 + k + k / 4 + j / 4 + 5 * j) % 7;
    return (h + 6) % 7;
}

void set_calendar_status(const char* text)
{
    strncpy(g_state.calendar_status, text, sizeof(g_state.calendar_status) - 1);
    g_state.calendar_status[sizeof(g_state.calendar_status) - 1] = '\0';
}

void move_calendar_selected_day(int delta)
{
    const int days = app_calendar_days_in_month(g_state.calendar_year, g_state.calendar_month);
    g_state.calendar_selected_day = constrain(g_state.calendar_selected_day + delta, 1, days);
    set_calendar_status("ENC: MARCAR LEMBRETE");
    g_state.content_dirty = true;
}

void toggle_selected_calendar_event()
{
    if (!arepo::storage::ready())
    {
        set_calendar_status("SD INDISPONIVEL");
        arepo::sound::error();
    }
    else if (arepo::storage::toggle_calendar_event(g_state.calendar_year, g_state.calendar_month, g_state.calendar_selected_day))
    {
        const bool saved = arepo::storage::calendar_event_exists(g_state.calendar_year, g_state.calendar_month, g_state.calendar_selected_day);
        set_calendar_status(saved ? "LEMBRETE SALVO NO SD" : "LEMBRETE REMOVIDO");
        arepo::sound::confirm();
    }
    else
    {
        set_calendar_status("FALHA AO GRAVAR SD");
        arepo::sound::error();
    }
    g_state.content_dirty = true;
}

void move_calendar_month(int delta)
{
    int month_zero = g_state.calendar_month - 1 + delta;

    while (month_zero < 0)
    {
        month_zero += 12;
        --g_state.calendar_year;
    }

    while (month_zero >= 12)
    {
        month_zero -= 12;
        ++g_state.calendar_year;
    }

    g_state.calendar_year = constrain(
        g_state.calendar_year,
        2024,
        2099
    );
    g_state.calendar_month = month_zero + 1;
    g_state.calendar_selected_day = min(g_state.calendar_selected_day, app_calendar_days_in_month(g_state.calendar_year, g_state.calendar_month));
    set_calendar_status("JOY: MES/ANO");
    g_state.content_dirty = true;
}

void reset_calendar_to_today()
{
    const time_t now = time(nullptr);

    if (now < 1700000000)
    {
        arepo::sound::error();
        return;
    }

    struct tm info;
    localtime_r(&now, &info);
    g_state.calendar_year = info.tm_year + 1900;
    g_state.calendar_month = info.tm_mon + 1;
            g_state.calendar_selected_day = info.tm_mday;
    g_state.content_dirty = true;
}

void open_environment_calibration()
{
    const auto& hardware = arepo::hardware::state();

    g_state.pending_environment_mode =
        static_cast<uint8_t>(hardware.reference_mode);
    g_state.previous_pending_environment_mode = -1;
    g_state.environment_known_altitude_m =
        hardware.known_altitude_m;
    g_state.environment_altitude_edit = false;
    g_state.environment_cal_action =
        static_cast<int>(g_state.pending_environment_mode);
    g_state.previous_environment_cal_action = -1;
    g_state.screen = arepo::app::Screen::EnvironmentCalibration;
    g_state.full_redraw = true;
}

void close_environment_calibration()
{
    g_state.environment_altitude_edit = false;
    g_state.screen = arepo::app::Screen::Environment;
    g_state.full_redraw = true;
}

void move_environment_calibration_focus(int delta)
{
    const int next = constrain(
        g_state.environment_cal_action + delta,
        0,
        4
    );

    if (next == g_state.environment_cal_action)
        return;

    g_state.previous_environment_cal_action =
        g_state.environment_cal_action;
    g_state.environment_cal_action = next;
    g_state.selection_dirty = true;
}

void select_pending_environment_mode(uint8_t mode)
{
    g_state.previous_pending_environment_mode =
        static_cast<int8_t>(g_state.pending_environment_mode);
    g_state.pending_environment_mode = mode;
    g_state.content_dirty = true;

    if (
        mode == static_cast<uint8_t>(
            arepo::hardware::EnvironmentReferenceMode::KnownAltitude
        )
    )
    {
        g_state.environment_altitude_edit = true;
        g_state.full_redraw = true;
        return;
    }

    // Choosing is intentionally not applying. Focus moves to APPLY and a
    // second deliberate press is required before calibration can change.
    g_state.previous_environment_cal_action =
        g_state.environment_cal_action;
    g_state.environment_cal_action = 3;
    g_state.selection_dirty = true;
    arepo::sound::navigate();
}

void finish_known_altitude_edit()
{
    g_state.previous_pending_environment_mode =
        static_cast<int8_t>(g_state.pending_environment_mode);
    g_state.pending_environment_mode = static_cast<uint8_t>(
        arepo::hardware::EnvironmentReferenceMode::KnownAltitude
    );
    g_state.environment_altitude_edit = false;
    g_state.environment_cal_action = 3;
    g_state.previous_environment_cal_action = -1;
    g_state.full_redraw = true;
    arepo::sound::navigate();
}

void adjust_known_altitude(float delta_m)
{
    const float next = constrain(
        g_state.environment_known_altitude_m + delta_m,
        -500.0f,
        6000.0f
    );

    if (fabsf(next - g_state.environment_known_altitude_m) < 0.01f)
        return;

    g_state.environment_known_altitude_m = next;
    g_state.content_dirty = true;
}

void activate_environment_calibration()
{
    if (g_state.environment_cal_action >= 0 &&
        g_state.environment_cal_action <= 2)
    {
        select_pending_environment_mode(
            static_cast<uint8_t>(g_state.environment_cal_action)
        );
        return;
    }

    if (g_state.environment_cal_action == 4)
    {
        close_environment_calibration();
        return;
    }

    const auto mode =
        static_cast<arepo::hardware::EnvironmentReferenceMode>(
            g_state.pending_environment_mode
        );

    if (
        arepo::hardware::apply_environment_reference(
            mode,
            g_state.environment_known_altitude_m
        )
    )
    {
        arepo::sound::confirm();
        close_environment_calibration();
    }
    else
    {
        arepo::sound::error();
        g_state.content_dirty = true;
    }
}

void handle_environment_event(const arepo::events::Event& event)
{
    using arepo::events::Type;

    // Directional movement is deliberately ignored here. The reference can
    // only be changed after opening the explicit mode button and applying it.
    if (event.type == Type::EncoderPress || event.type == Type::JoystickPress)
        open_environment_calibration();
    else if (event.type == Type::EncoderLongPress)
        return_home();
    else if (event.type == Type::TouchPress && event.y >= 264)
        open_environment_calibration();
}

void handle_environment_altitude_editor_event(
    const arepo::events::Event& event
)
{
    using arepo::events::Type;

    if (event.type == Type::EncoderNext)
        adjust_known_altitude(+1.0f);
    else if (event.type == Type::EncoderPrevious)
        adjust_known_altitude(-1.0f);
    else if (event.type == Type::JoystickUp)
        adjust_known_altitude(+10.0f);
    else if (event.type == Type::JoystickDown)
        adjust_known_altitude(-10.0f);
    else if (event.type == Type::JoystickRight)
        adjust_known_altitude(+1.0f);
    else if (event.type == Type::JoystickLeft)
        adjust_known_altitude(-1.0f);
    else if (event.type == Type::EncoderPress || event.type == Type::JoystickPress)
        finish_known_altitude_edit();
    else if (event.type == Type::EncoderLongPress)
    {
        g_state.environment_altitude_edit = false;
        g_state.full_redraw = true;
    }
    else if (event.type == Type::TouchPress && event.y >= 252)
    {
        if (event.x < 150)
            adjust_known_altitude(-10.0f);
        else if (event.x > 330)
            adjust_known_altitude(+10.0f);
        else
            finish_known_altitude_edit();
    }
}

void handle_environment_calibration_event(const arepo::events::Event& event)
{
    using arepo::events::Type;

    if (g_state.environment_altitude_edit)
    {
        handle_environment_altitude_editor_event(event);
        return;
    }

    if (event.type == Type::EncoderNext || event.type == Type::JoystickDown)
    {
        move_environment_calibration_focus(+1);
        return;
    }

    if (event.type == Type::EncoderPrevious || event.type == Type::JoystickUp)
    {
        move_environment_calibration_focus(-1);
        return;
    }

    if (event.type == Type::JoystickRight)
    {
        move_environment_calibration_focus(
            g_state.environment_cal_action < 3
                ? 3 - g_state.environment_cal_action
                : 0
        );
        return;
    }

    if (event.type == Type::JoystickLeft && g_state.environment_cal_action >= 3)
    {
        g_state.previous_environment_cal_action =
            g_state.environment_cal_action;
        g_state.environment_cal_action =
            static_cast<int>(g_state.pending_environment_mode);
        g_state.selection_dirty = true;
        return;
    }

    if (event.type == Type::EncoderPress || event.type == Type::JoystickPress)
    {
        activate_environment_calibration();
        return;
    }

    if (event.type == Type::EncoderLongPress)
    {
        close_environment_calibration();
        return;
    }

    if (event.type == Type::TouchPress)
    {
        if (event.y >= 88 && event.y < 208)
        {
            const int action = constrain((event.y - 88) / 40, 0, 2);
            g_state.previous_environment_cal_action =
                g_state.environment_cal_action;
            g_state.environment_cal_action = action;
            g_state.selection_dirty = true;
            activate_environment_calibration();
        }
        else if (event.y >= 264)
        {
            g_state.previous_environment_cal_action =
                g_state.environment_cal_action;
            g_state.environment_cal_action = event.x < 240 ? 3 : 4;
            g_state.selection_dirty = true;
            activate_environment_calibration();
        }
    }
}
void handle_calendar_event(const arepo::events::Event& event)
{
    using arepo::events::Type;
    if (event.type == Type::EncoderPrevious) move_calendar_selected_day(-1);
    else if (event.type == Type::EncoderNext) move_calendar_selected_day(+1);
    else if (event.type == Type::EncoderPress) toggle_selected_calendar_event();
    else if (event.type == Type::JoystickLeft) move_calendar_month(-1);
    else if (event.type == Type::JoystickRight) move_calendar_month(+1);
    else if (event.type == Type::JoystickUp) move_calendar_month(-12);
    else if (event.type == Type::JoystickDown) move_calendar_month(+12);
    else if (event.type == Type::JoystickPress) reset_calendar_to_today();
    else if (event.type == Type::TouchPress)
    {
        if (event.y >= 52 && event.y <= 82 && event.x < 120) move_calendar_month(-1);
        else if (event.y >= 52 && event.y <= 82 && event.x > 360) move_calendar_month(+1);
        else if (event.y >= 105 && event.y < 265 && event.x >= 18 && event.x < 459)
        {
            const int col = (event.x - 18) / 63;
            const int row = (event.y - 105) / 25;
            const int day = row * 7 + col - app_calendar_first_weekday(g_state.calendar_year, g_state.calendar_month) + 1;
            if (day >= 1 && day <= app_calendar_days_in_month(g_state.calendar_year, g_state.calendar_month))
            {
                g_state.calendar_selected_day = day;
                set_calendar_status("TOQUE INFERIOR: MARCAR");
                g_state.content_dirty = true;
            }
        }
        else if (event.y >= 276)
        {
            if (event.x < 240) reset_calendar_to_today();
            else toggle_selected_calendar_event();
        }
    }
}
constexpr int SYSTEM_ITEM_COUNT = 6;

[[maybe_unused]] const char* system_item_name(
    int index
)
{
    static const char* items[
        SYSTEM_ITEM_COUNT
    ] =
    {
        "INFO",
        "HID MOUSE",
        "SD CARD",
        "IR REMOTE",
        "RESET",
        "BACK"
    };

    if (
        index < 0 ||
        index >= SYSTEM_ITEM_COUNT
    )
    {
        return "";
    }

    return items[index];
}

void activate_system_item()
{
    switch (g_state.system_selected)
    {
        case 0:
            g_state.screen =
                arepo::app::Screen::SystemInfo;

            g_state.full_redraw = true;
            return;

        case 1:
            arepo::hid::set_enabled(
                true
            );

            g_state.screen =
                arepo::app::Screen::HidMouse;

            g_state.full_redraw = true;
            return;

        case 2:
            g_state.storage_action = 0;

            g_state.screen =
                arepo::app::Screen::Storage;

            g_state.full_redraw = true;
            return;

        case 3:
            // Phone Link is resident. This row is status/diagnostic only.
            // A press merely refreshes advertising immediately; the Android
            // app never depends on opening this item to connect.
            arepo::phone::request_app_connection();
            g_state.full_redraw = true;
            return;

        case 4:
            delay(150);
            ESP.restart();
            return;

        default:
            return_home();
            return;
    }
}

void handle_system_menu_event(
    const arepo::events::Event& event
)
{
    using arepo::events::Type;

    switch (event.type)
    {
        case Type::EncoderNext:
        case Type::JoystickDown:
        {
            const int old =
                g_state.system_selected;

            g_state.system_selected =
                min(
                    SYSTEM_ITEM_COUNT - 1,
                    g_state.system_selected + 1
                );

            if (
                old !=
                g_state.system_selected
            )
            {
                g_state.previous_system_selected =
                    old;

                g_state.selection_dirty =
                    true;
            }

            return;
        }

        case Type::EncoderPrevious:
        case Type::JoystickUp:
        {
            const int old =
                g_state.system_selected;

            g_state.system_selected =
                max(
                    0,
                    g_state.system_selected - 1
                );

            if (
                old !=
                g_state.system_selected
            )
            {
                g_state.previous_system_selected =
                    old;

                g_state.selection_dirty =
                    true;
            }

            return;
        }

        case Type::JoystickLeft:
            return_home();
            return;

        case Type::EncoderPress:
        case Type::JoystickPress:
            activate_system_item();
            return;

        case Type::TouchPress:
        {
            if (
                event.y >= 54 &&
                event.y <
                    54 +
                    SYSTEM_ITEM_COUNT * 43
            )
            {
                const int item =
                    (event.y - 54) / 43;

                if (
                    item >= 0 &&
                    item < SYSTEM_ITEM_COUNT
                )
                {
                    g_state.system_selected =
                        item;

                    activate_system_item();
                }
            }

            return;
        }

        default:
            return;
    }
}

void set_ir_action(
    int next
)
{
    const auto profile =
        static_cast<arepo::ir::RemoteProfile>(
            g_state.ir_profile
        );

    const int count =
        arepo::ir::action_count(
            profile
        );

    if (
        next < 0 ||
        next >= count ||
        next == g_state.ir_action
    )
    {
        return;
    }

    g_state.previous_ir_action =
        g_state.ir_action;

    g_state.ir_action =
        next;

    g_state.selection_dirty = true;
}

void move_ir_encoder(
    int direction
)
{
    const auto profile =
        static_cast<arepo::ir::RemoteProfile>(
            g_state.ir_profile
        );

    const int count =
        arepo::ir::action_count(
            profile
        );

    if (count <= 0)
        return;

    const int next =
        constrain(
            g_state.ir_action +
            (
                direction > 0
                ? 1
                : -1
            ),
            0,
            count - 1
        );

    set_ir_action(next);
}

void set_ir_profile_focus(
    bool focused
)
{
    if (
        g_state.ir_profile_focus ==
        focused
    )
    {
        return;
    }

    g_state.ir_profile_focus =
        focused;

    // Only profile bar visual state changes.
    g_state.content_dirty = true;
}

void move_ir_profile(int direction);

void move_ir_spatial(
    arepo::events::Type type
)
{
    using Type =
        arepo::events::Type;

    const auto profile =
        static_cast<arepo::ir::RemoteProfile>(
            g_state.ir_profile
        );

    arepo::ir::ButtonMeta current;

    if (
        !arepo::ir::action_meta(
            profile,
            g_state.ir_action,
            current
        )
    )
    {
        return;
    }

    const int count =
        arepo::ir::action_count(
            profile
        );

    int best = -1;
    int best_primary = 999;
    int best_secondary = 999;

    for (int i = 0; i < count; ++i)
    {
        if (i == g_state.ir_action)
            continue;

        arepo::ir::ButtonMeta candidate;

        if (
            !arepo::ir::action_meta(
                profile,
                i,
                candidate
            )
        )
        {
            continue;
        }

        const int dr =
            candidate.row -
            current.row;

        const int dc =
            candidate.col -
            current.col;

        bool valid = false;
        int primary = 0;
        int secondary = 0;

        if (
            type == Type::JoystickLeft &&
            dc < 0
        )
        {
            valid = true;
            primary = -dc;
            secondary = abs(dr);
        }
        else if (
            type == Type::JoystickRight &&
            dc > 0
        )
        {
            valid = true;
            primary = dc;
            secondary = abs(dr);
        }
        else if (
            type == Type::JoystickUp &&
            dr < 0
        )
        {
            valid = true;
            primary = -dr;
            secondary = abs(dc);
        }
        else if (
            type == Type::JoystickDown &&
            dr > 0
        )
        {
            valid = true;
            primary = dr;
            secondary = abs(dc);
        }

        if (!valid)
            continue;

        if (
            primary < best_primary ||
            (
                primary == best_primary &&
                secondary < best_secondary
            )
        )
        {
            best = i;
            best_primary = primary;
            best_secondary = secondary;
        }
    }

    if (best >= 0)
    {
        set_ir_action(best);
        return;
    }

    // Explicit profile-bar navigation:
    // UP at the top edge moves focus to the five device tabs.
    if (
        type == Type::JoystickUp
    )
    {
        set_ir_profile_focus(true);
    }
}

void set_ir_profile(
    int next
)
{
    constexpr int COUNT =
        static_cast<int>(
            arepo::ir::RemoteProfile::Count
        );

    if (
        next < 0 ||
        next >= COUNT ||
        next == g_state.ir_profile
    )
    {
        return;
    }

    if (g_state.ir_profile != next)
    {
        g_state.sky_channel_len = 0;
        g_state.sky_channel_buffer[0] = '\0';
    }

    g_state.previous_ir_profile =
        g_state.ir_profile;

    g_state.ir_profile =
        next;

    g_state.previous_ir_action = -1;
    g_state.ir_action = 0;
    g_state.previous_lg_ac_action = -1;

    // Different physical remotes have different grids.
    // One clean redraw is correct only when changing device profile.
    g_state.full_redraw = true;
}

void move_ir_profile(
    int direction
)
{
    constexpr int LAST =
        static_cast<int>(
            arepo::ir::RemoteProfile::Count
        ) - 1;

    if (direction == 0)
        return;

    // direction may be +/-1 from joystick or a larger direct delta
    // from the five visible touchscreen tabs.
    const int next =
        constrain(
            g_state.ir_profile +
            direction,
            0,
            LAST
        );

    set_ir_profile(next);
}

void send_ir_selected()
{
    const auto profile =
        static_cast<arepo::ir::RemoteProfile>(
            g_state.ir_profile
        );

    (void)arepo::ir::send_action(
        profile,
        g_state.ir_action
    );

    // TX status only; no remote-grid redraw.
    g_state.content_dirty = true;
}

int ir_touch_profile_delta(
    int16_t x,
    int16_t y
)
{
    if (
        y < 60 ||
        y >= 88
    )
    {
        return 0;
    }

    constexpr int X0 = 8;
    constexpr int W = 77;

    if (
        x < X0 ||
        x >= X0 + W * static_cast<int>(arepo::ir::RemoteProfile::Count)
    )
    {
        return 0;
    }

    const int target =
        constrain(
            (x - X0) / W,
            0,
            static_cast<int>(
                arepo::ir::RemoteProfile::Count
            ) - 1
        );

    return
        target -
        g_state.ir_profile;
}

int ir_touch_action_at(
    int16_t x,
    int16_t y
)
{
    const auto profile =
        static_cast<arepo::ir::RemoteProfile>(
            g_state.ir_profile
        );

    struct Rect
    {
        int16_t x;
        int16_t y;
        int16_t w;
        int16_t h;
    };

    static const Rect samsung[] =
    {
        {191,112,98,28},
        {18,148,88,28},
        {196,148,88,28},
        {374,148,88,28},
        {18,184,88,28},
        {196,184,88,28},
        {374,184,88,28},
        {104,220,88,28},
        {196,220,88,28},
        {288,220,88,28},
        {18,256,88,28},
        {196,256,88,28},
        {374,256,88,28},
    };

    static const Rect multilaser[] =
    {
        {18,112,88,26},
        {374,112,88,26},
        {18,144,88,26},
        {196,144,88,26},
        {374,144,88,26},
        {18,176,88,26},
        {196,176,88,26},
        {374,176,88,26},
        {104,208,88,26},
        {196,208,88,26},
        {288,208,88,26},
        {18,240,88,26},
        {196,240,88,26},
        {374,240,88,26},
        {18,272,88,26},
        {196,272,88,26},
        {374,272,88,26},
    };

    static const Rect sky[] =
    {
        {18,108,78,24},
        {384,108,78,24},
        {18,136,88,24},
        {196,136,88,24},
        {374,136,88,24},
        {18,164,88,24},
        {196,164,88,24},
        {374,164,88,24},
        {104,192,88,24},
        {196,192,88,24},
        {288,192,88,24},
        {18,220,88,24},
        {196,220,88,24},
        {374,220,88,24},
        {18,248,78,24},
        {384,248,78,24},
        {112,248,46,24},
        {162,248,46,24},
        {212,248,46,24},
        {262,248,46,24},
        {312,248,46,24},
        {112,276,46,24},
        {162,276,46,24},
        {212,276,46,24},
        {262,276,46,24},
        {312,276,46,24},
    };

    static const Rect hbuster[] =
    {
        {18,112,88,26},
        {196,112,88,26},
        {374,112,88,26},
        {18,148,88,26},
        {196,148,88,26},
        {374,148,88,26},
        {18,184,88,26},
        {196,184,88,26},
        {374,184,88,26},
        {104,220,88,26},
        {196,220,88,26},
        {288,220,88,26},
        {18,256,88,26},
        {196,256,88,26},
        {374,256,88,26},
        {196,288,88,20},
    };

    static const Rect custom[] =
    {
        {18,112,136,34}, {172,112,136,34}, {326,112,136,34},
        {18,154,136,34}, {172,154,136,34}, {326,154,136,34},
        {18,196,136,34}, {172,196,136,34}, {326,196,136,34},
        {18,238,136,34}, {172,238,136,34}, {326,238,136,34},
    };

    const Rect* table = nullptr;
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
            return -1;
    }

    for (
        int i = 0;
        i < count;
        ++i
    )
    {
        const auto& r =
            table[i];

        if (
            x >= r.x &&
            x < r.x + r.w &&
            y >= r.y &&
            y < r.y + r.h
        )
        {
            return i;
        }
    }

    return -1;
}

void set_lg_ac_action(
    int next
)
{
    constexpr int COUNT =
        static_cast<int>(
            arepo::ir::LgAcAction::Count
        );

    if (
        next < 0 ||
        next >= COUNT ||
        next == g_state.lg_ac_action
    )
    {
        return;
    }

    g_state.previous_lg_ac_action =
        g_state.lg_ac_action;

    g_state.lg_ac_action =
        next;

    g_state.selection_dirty = true;
}

void move_lg_ac_encoder(
    int direction
)
{
    constexpr int LAST =
        static_cast<int>(
            arepo::ir::LgAcAction::Count
        ) - 1;

    const int next =
        constrain(
            g_state.lg_ac_action +
            (
                direction > 0
                ? 1
                : -1
            ),
            0,
            LAST
        );

    set_lg_ac_action(next);
}

void move_lg_ac_spatial(
    arepo::events::Type type
)
{
    using Type =
        arepo::events::Type;

    // 3 x 3 physical grid, no wrap.
    const int row =
        g_state.lg_ac_action / 3;

    const int col =
        g_state.lg_ac_action % 3;

    int next_row = row;
    int next_col = col;

    if (
        type == Type::JoystickLeft &&
        col > 0
    )
    {
        --next_col;
    }
    else if (
        type == Type::JoystickRight &&
        col < 2
    )
    {
        ++next_col;
    }
    else if (
        type == Type::JoystickUp &&
        row > 0
    )
    {
        --next_row;
    }
    else if (
        type == Type::JoystickDown &&
        row < 2
    )
    {
        ++next_row;
    }

    set_lg_ac_action(
        next_row * 3 +
        next_col
    );
}

int lg_ac_touch_action_at(
    int16_t x,
    int16_t y
)
{
    // Matches LG_AC_BUTTONS in arepo_ui.cpp.
    constexpr int X0 = 24;
    constexpr int Y0 = 112;
    constexpr int W = 136;
    constexpr int H = 34;
    constexpr int GAP_X = 12;
    constexpr int GAP_Y = 8;

    for (int row = 0; row < 3; ++row)
    {
        for (int col = 0; col < 3; ++col)
        {
            const int bx =
                X0 +
                col * (W + GAP_X);

            const int by =
                Y0 +
                row * (H + GAP_Y);

            if (
                x >= bx &&
                x < bx + W &&
                y >= by &&
                y < by + H
            )
            {
                return
                    row * 3 +
                    col;
            }
        }
    }

    return -1;
}

void activate_lg_ac_selected()
{
    (void)arepo::ir::lg_ac_apply_action(
        static_cast<arepo::ir::LgAcAction>(
            g_state.lg_ac_action
        )
    );

    g_state.content_dirty = true;
}

void handle_lg_ac_event(
    const arepo::events::Event& event
)
{
    using Type =
        arepo::events::Type;

    switch (event.type)
    {
        case Type::EncoderNext:
            move_lg_ac_encoder(+1);
            return;

        case Type::EncoderPrevious:
            move_lg_ac_encoder(-1);
            return;

        case Type::JoystickLeft:
        case Type::JoystickRight:
        case Type::JoystickUp:
        case Type::JoystickDown:
            // While POWER is selected, LEFT can still reach the previous
            // device profile, exactly as in the TV screen.
            if (
                g_state.lg_ac_action == 0 &&
                event.type ==
                    Type::JoystickLeft
            )
            {
                move_ir_profile(-1);
                return;
            }

            move_lg_ac_spatial(
                event.type
            );
            return;

        case Type::EncoderPress:
            open_ir_learning();
            return;

        case Type::JoystickPress:
            activate_lg_ac_selected();
            return;

        case Type::TouchPress:
        {
            const int profile_delta =
                ir_touch_profile_delta(
                    event.x,
                    event.y
                );

            if (profile_delta != 0)
            {
                move_ir_profile(
                    profile_delta
                );
                return;
            }

            const int action =
                lg_ac_touch_action_at(
                    event.x,
                    event.y
                );

            if (action >= 0)
            {
                set_lg_ac_action(
                    action
                );

                activate_lg_ac_selected();
            }

            return;
        }

        default:
            return;
    }
}


bool sky_is_digit_action(int action, char& digit)
{
    if (static_cast<arepo::ir::RemoteProfile>(g_state.ir_profile) != arepo::ir::RemoteProfile::Sky)
        return false;
    arepo::ir::ButtonMeta meta;
    if (!arepo::ir::action_meta(arepo::ir::RemoteProfile::Sky, action, meta) || !meta.label || strlen(meta.label) != 1)
        return false;
    if (meta.label[0] < '0' || meta.label[0] > '9')
        return false;
    digit = meta.label[0];
    return true;
}

bool sky_action_has_label(int action, const char* label)
{
    arepo::ir::ButtonMeta meta;
    return arepo::ir::action_meta(arepo::ir::RemoteProfile::Sky, action, meta) && meta.label && strcmp(meta.label, label) == 0;
}

void sky_channel_mark_dirty()
{
    g_state.content_dirty = true;
}

void sky_channel_clear()
{
    g_state.sky_channel_len = 0;
    g_state.sky_channel_buffer[0] = '\0';
    sky_channel_mark_dirty();
}

void sky_channel_append(char digit)
{
    if (digit < '0' || digit > '9' || g_state.sky_channel_len >= 4)
        return;
    g_state.sky_channel_buffer[g_state.sky_channel_len++] = digit;
    g_state.sky_channel_buffer[g_state.sky_channel_len] = '\0';
    sky_channel_mark_dirty();
}

void sky_channel_backspace()
{
    if (g_state.sky_channel_len == 0)
        return;
    --g_state.sky_channel_len;
    g_state.sky_channel_buffer[g_state.sky_channel_len] = '\0';
    sky_channel_mark_dirty();
}

bool sky_send_action_by_label(const char* wanted)
{
    const int count = arepo::ir::action_count(arepo::ir::RemoteProfile::Sky);
    for (int i = 0; i < count; ++i)
    {
        arepo::ir::ButtonMeta meta;
        if (arepo::ir::action_meta(arepo::ir::RemoteProfile::Sky, i, meta) && meta.label && strcmp(meta.label, wanted) == 0)
            return arepo::ir::send_action(arepo::ir::RemoteProfile::Sky, i);
    }
    return false;
}

void sky_channel_finish(bool success)
{
    g_sky_tx.active = false;
    g_state.sky_channel_sending = false;

    if (success)
    {
        Serial.printf(
            "[SKY-CHAN] COMPLETE channel=%s t=%lu\n",
            g_sky_tx.digits,
            static_cast<unsigned long>(millis())
        );
        sky_channel_clear();
    }
    else
    {
        Serial.printf(
            "[SKY-CHAN] ABORT channel=%s buffer-kept t=%lu\n",
            g_sky_tx.digits,
            static_cast<unsigned long>(millis())
        );
        sky_channel_mark_dirty();
    }
}

void sky_channel_send()
{
    if (g_state.sky_channel_len == 0 || g_sky_tx.active)
        return;

    g_sky_tx = SkyChannelTransmission{};
    g_sky_tx.count = min(static_cast<uint8_t>(4), g_state.sky_channel_len);
    memcpy(g_sky_tx.digits, g_state.sky_channel_buffer, g_sky_tx.count);
    g_sky_tx.digits[g_sky_tx.count] = '\0';
    g_sky_tx.active = true;
    g_sky_tx.next_step_ms = millis() + 260;
    g_state.sky_channel_sending = true;
    sky_channel_mark_dirty();

    Serial.printf(
        "[SKY-CHAN] QUEUED channel=%s digits=%u t=%lu\n",
        g_sky_tx.digits,
        static_cast<unsigned>(g_sky_tx.count),
        static_cast<unsigned long>(millis())
    );
}

void update_sky_channel_transmission()
{
    if (!g_sky_tx.active)
        return;

    const uint32_t now = millis();
    if (static_cast<int32_t>(now - g_sky_tx.next_step_ms) < 0)
        return;

    if (g_sky_tx.index >= g_sky_tx.count)
    {
        sky_channel_finish(true);
        return;
    }

    char label[2] = {g_sky_tx.digits[g_sky_tx.index], '\0'};
    const uint32_t before = millis();
    const bool ok = sky_send_action_by_label(label);
    const uint32_t after = millis();

    Serial.printf(
        "[SKY-CHAN] DIGIT %u/%u='%c' ok=%d start=%lu end=%lu dur=%lu\n",
        static_cast<unsigned>(g_sky_tx.index + 1),
        static_cast<unsigned>(g_sky_tx.count),
        label[0],
        ok ? 1 : 0,
        static_cast<unsigned long>(before),
        static_cast<unsigned long>(after),
        static_cast<unsigned long>(after - before)
    );

    if (!ok)
    {
        sky_channel_finish(false);
        return;
    }

    ++g_sky_tx.index;
    g_sky_tx.next_step_ms = after + (g_sky_tx.index < g_sky_tx.count ? 320 : 220);
    sky_channel_mark_dirty();
}
bool handle_sky_channel_input()
{
    if (g_sky_tx.active)
        return true;
    char digit = '\0';
    if (sky_is_digit_action(g_state.ir_action, digit))
    {
        sky_channel_append(digit);
        return true;
    }
    if (sky_action_has_label(g_state.ir_action, "OK") && g_state.sky_channel_len > 0)
    {
        sky_channel_send();
        return true;
    }
    if (sky_action_has_label(g_state.ir_action, "BACK") && g_state.sky_channel_len > 0)
    {
        sky_channel_backspace();
        return true;
    }
    return false;
}

void handle_ir_menu_event(
    const arepo::events::Event& event
)
{
    using Type = arepo::events::Type;

    switch (event.type)
    {
        case Type::EncoderNext:
        case Type::JoystickDown:
            set_ir_menu_selection(g_state.ir_menu_selected + 1);
            return;

        case Type::EncoderPrevious:
        case Type::JoystickUp:
            set_ir_menu_selection(g_state.ir_menu_selected - 1);
            return;

        case Type::EncoderPress:
        case Type::JoystickPress:
            activate_ir_menu_selection();
            return;

        case Type::TouchPress:
            if (
                event.x >= 24 && event.x <= 456 &&
                event.y >= 72 && event.y <= 150
            )
            {
                set_ir_menu_selection(0);
                activate_ir_menu_selection();
            }
            else if (
                event.x >= 24 && event.x <= 456 &&
                event.y >= 174 && event.y <= 252
            )
            {
                set_ir_menu_selection(1);
                activate_ir_menu_selection();
            }
            return;

        default:
            return;
    }
}

void handle_ir_receiver_event(
    const arepo::events::Event& event
)
{
    using Type = arepo::events::Type;

    if (
        event.type == Type::EncoderNext ||
        event.type == Type::JoystickRight ||
        event.type == Type::JoystickDown ||
        event.type == Type::EncoderPrevious ||
        event.type == Type::JoystickLeft ||
        event.type == Type::JoystickUp
    )
    {
        const int old = g_state.ir_receiver_action;
        g_state.ir_receiver_action = old == 0 ? 1 : 0;
        g_state.previous_ir_receiver_action = old;
        g_state.selection_dirty = true;
        return;
    }

    if (
        event.type == Type::EncoderPress ||
        event.type == Type::JoystickPress
    )
    {
        if (g_state.ir_receiver_action == 0)
            arepo::ir::replay_captured();
        else
            arepo::ir::clear_receiver();
        g_state.content_dirty = true;
        return;
    }

    if (
        event.type == Type::TouchPress &&
        event.y >= 260 && event.y <= 304
    )
    {
        const int old = g_state.ir_receiver_action;

        if (event.x >= 24 && event.x <= 229)
        {
            g_state.ir_receiver_action = 0;
            arepo::ir::replay_captured();
        }
        else if (event.x >= 251 && event.x <= 456)
        {
            g_state.ir_receiver_action = 1;
            arepo::ir::clear_receiver();
        }
        else
        {
            return;
        }

        g_state.previous_ir_receiver_action = old;
        g_state.selection_dirty = true;
        g_state.content_dirty = true;
    }
}

void set_ir_learn_menu_action(int action)
{
    action = constrain(action, 0, 2);
    const auto profile = static_cast<arepo::ir::RemoteProfile>(g_state.ir_learn_profile);
    if (profile != arepo::ir::RemoteProfile::Custom && action == 1)
        action = g_state.ir_learn_menu_action < 1 ? 2 : 0;
    if (action == g_state.ir_learn_menu_action)
        return;
    g_state.previous_ir_learn_menu_action = g_state.ir_learn_menu_action;
    g_state.ir_learn_menu_action = action;
    g_state.selection_dirty = true;
}

void activate_ir_learn_action()
{
    const auto profile = static_cast<arepo::ir::RemoteProfile>(g_state.ir_learn_profile);
    if (g_state.ir_learn_menu_action == 0)
    {
        if (arepo::ir::save_learning(profile, g_state.ir_learn_action))
            close_ir_learning();
        else
            g_state.content_dirty = true;
        return;
    }
    if (g_state.ir_learn_menu_action == 1)
    {
        if (profile == arepo::ir::RemoteProfile::Custom)
            open_ir_rename();
        return;
    }
    arepo::ir::clear_learned(profile, g_state.ir_learn_action);
    close_ir_learning();
}

void handle_ir_learn_event(
    const arepo::events::Event& event
)
{
    using Type = arepo::events::Type;

    switch (event.type)
    {
        case Type::EncoderNext:
        case Type::JoystickRight:
            set_ir_learn_menu_action(g_state.ir_learn_menu_action + 1);
            return;
        case Type::EncoderPrevious:
        case Type::JoystickLeft:
            set_ir_learn_menu_action(g_state.ir_learn_menu_action - 1);
            return;
        case Type::EncoderPress:
        case Type::JoystickPress:
            activate_ir_learn_action();
            return;
        default:
            break;
    }

    if (
        event.type == Type::TouchPress &&
        event.y >= 260 && event.y <= 304
    )
    {
        if (event.x >= 18 && event.x < 158)
            set_ir_learn_menu_action(0);
        else if (event.x >= 170 && event.x < 310)
            set_ir_learn_menu_action(1);
        else if (event.x >= 322 && event.x < 462)
            set_ir_learn_menu_action(2);
        else
            return;
        activate_ir_learn_action();
    }
}

void handle_ir_rename_event(const arepo::events::Event& event)
{
    using Type = arepo::events::Type;
    constexpr int CHAR_COUNT = sizeof(IR_RENAME_CHARS) - 1;

    if (event.type == Type::EncoderNext || event.type == Type::JoystickDown)
    {
        g_state.ir_rename_char = (g_state.ir_rename_char + 1) % CHAR_COUNT;
        g_state.full_redraw = true;
        return;
    }
    if (event.type == Type::EncoderPrevious || event.type == Type::JoystickUp)
    {
        g_state.ir_rename_char = (g_state.ir_rename_char + CHAR_COUNT - 1) % CHAR_COUNT;
        g_state.full_redraw = true;
        return;
    }
    if (event.type == Type::EncoderPress || event.type == Type::JoystickPress)
    {
        const size_t length = strlen(g_state.ir_rename_text);
        if (length < sizeof(g_state.ir_rename_text) - 1)
        {
            g_state.ir_rename_text[length] = IR_RENAME_CHARS[g_state.ir_rename_char];
            g_state.ir_rename_text[length + 1] = '\0';
            g_state.full_redraw = true;
        }
        return;
    }
    if (event.type == Type::JoystickLeft)
    {
        const size_t length = strlen(g_state.ir_rename_text);
        if (length > 0)
        {
            g_state.ir_rename_text[length - 1] = '\0';
            g_state.full_redraw = true;
        }
        return;
    }
    if (event.type == Type::JoystickRight)
    {
        if (arepo::ir::rename_custom_action(g_state.ir_learn_action, g_state.ir_rename_text))
        {
            g_state.screen = arepo::app::Screen::IrLearn;
            g_state.full_redraw = true;
        }
    }
}

void handle_ir_remote_event(
    const arepo::events::Event& event
)
{
    using Type =
        arepo::events::Type;

    // --------------------------------------------------------
    // Profile selector focus.
    // UP from the remote body enters here.
    // LEFT/RIGHT changes device without wrap.
    // DOWN returns to the device controls.
    // --------------------------------------------------------
    if (g_state.ir_profile_focus)
    {
        switch (event.type)
        {
            case Type::JoystickLeft:
                move_ir_profile(-1);
                return;

            case Type::JoystickRight:
                move_ir_profile(+1);
                return;

            case Type::JoystickDown:
                set_ir_profile_focus(false);
                return;

            case Type::EncoderPrevious:
                move_ir_profile(-1);
                return;

            case Type::EncoderNext:
                move_ir_profile(+1);
                return;

            case Type::TouchPress:
            {
                const int profile_delta =
                    ir_touch_profile_delta(
                        event.x,
                        event.y
                    );

                if (profile_delta != 0)
                {
                    move_ir_profile(
                        profile_delta
                    );
                    return;
                }

                const int action =
                    ir_touch_action_at(
                        event.x,
                        event.y
                    );

                if (action >= 0)
                {
                    set_ir_profile_focus(false);
                    set_ir_action(action);
                    if (static_cast<arepo::ir::RemoteProfile>(g_state.ir_profile) == arepo::ir::RemoteProfile::Sky && handle_sky_channel_input())
                        return;
                    send_ir_selected();
                }

                return;
            }

            default:
                return;
        }
    }

    // Touching the profile row always changes profile directly.
    if (event.type == Type::TouchPress)
    {
        const int profile_delta =
            ir_touch_profile_delta(
                event.x,
                event.y
            );

        if (profile_delta != 0)
        {
            move_ir_profile(
                profile_delta
            );
            return;
        }
    }

    // --------------------------------------------------------
    // LG AC keeps its dedicated stateful control logic.
    // From its top row, joystick UP enters the common profile bar.
    // --------------------------------------------------------
    if (
        static_cast<arepo::ir::RemoteProfile>(
            g_state.ir_profile
        ) ==
        arepo::ir::RemoteProfile::LgAc
    )
    {
        if (
            event.type == Type::JoystickUp &&
            g_state.lg_ac_action >= 0 &&
            g_state.lg_ac_action <= 2
        )
        {
            set_ir_profile_focus(true);
            return;
        }

        handle_lg_ac_event(event);
        return;
    }

    switch (event.type)
    {
        case Type::EncoderNext:
            move_ir_encoder(+1);
            return;

        case Type::EncoderPrevious:
            move_ir_encoder(-1);
            return;

        case Type::JoystickLeft:
        case Type::JoystickRight:
        case Type::JoystickUp:
        case Type::JoystickDown:
            move_ir_spatial(
                event.type
            );
            return;

        case Type::EncoderPress:
            open_ir_learning();
            return;

        case Type::JoystickPress:
            if (static_cast<arepo::ir::RemoteProfile>(g_state.ir_profile) == arepo::ir::RemoteProfile::Sky && handle_sky_channel_input())
                return;
            send_ir_selected();
            return;

        case Type::TouchPress:
        {
            const int action =
                ir_touch_action_at(
                    event.x,
                    event.y
                );

            if (action >= 0)
            {
                set_ir_action(action);
                if (static_cast<arepo::ir::RemoteProfile>(g_state.ir_profile) == arepo::ir::RemoteProfile::Sky && handle_sky_channel_input())
                    return;
                send_ir_selected();
            }

            return;
        }

        default:
            return;
    }
}


void handle_system_info_event(
    const arepo::events::Event& event
)
{
    using arepo::events::Type;

    if (
        event.type == Type::EncoderPress ||
        event.type == Type::JoystickPress
    )
    {
        g_state.screen =
            arepo::app::Screen::SystemMenu;

        g_state.full_redraw = true;
    }
}

void handle_hid_mouse_event(
    const arepo::events::Event& event
)
{
    using arepo::events::Type;

    switch (event.type)
    {
        case Type::EncoderNext:
            arepo::hid::scroll(+1);
            return;

        case Type::EncoderPrevious:
            arepo::hid::scroll(-1);
            return;

        case Type::EncoderPress:
            arepo::hid::right_click();
            return;

        case Type::JoystickPress:
            arepo::hid::left_click();
            return;

        case Type::TouchPress:
        {
            if (
                event.y >= 244 &&
                event.y < 288
            )
            {
                if (
                    event.x >= 34 &&
                    event.x < 152
                )
                {
                    arepo::hid::
                        set_sensitivity(0);

                    g_state.content_dirty =
                        true;
                }
                else if (
                    event.x >= 181 &&
                    event.x < 299
                )
                {
                    arepo::hid::
                        set_sensitivity(1);

                    g_state.content_dirty =
                        true;
                }
                else if (
                    event.x >= 328 &&
                    event.x < 446
                )
                {
                    arepo::hid::
                        set_sensitivity(2);

                    g_state.content_dirty =
                        true;
                }
            }

            return;
        }

        default:
            return;
    }
}

} // namespace

namespace arepo::app
{

void begin()
{
    g_state = State{};

    g_state.screen = Screen::Home;
    g_state.home_selected = 0;

    g_state.full_redraw = true;
    g_state.selection_dirty = true;
    g_state.content_dirty = true;
    g_state.footer_dirty = true;

    Serial.println("[APP] State model READY");
}

void update_runtime()
{
    update_sky_channel_transmission();
    // Touch sensitivity is relaxed ONLY while Files is the active screen.
    // Every other screen remains on the validated global profile.
    arepo::input::set_files_touch_profile(
        g_state.screen == Screen::Files
    );
    static uint32_t previous_media_generation = 0;
    static uint32_t previous_cover_generation = 0;
    static uint32_t previous_notification_generation = 0;
    static uint32_t previous_wifi_change = 0;
    static uint32_t previous_wifi_scan_generation = 0;
    static bool previous_share_active = false;
    static uint32_t previous_ir_receiver_generation = 0;
    static uint32_t previous_hardware_generation = 0;
    static uint32_t previous_sound_generation = 0;

    const auto& phone =
        arepo::phone::state();

    const auto& wifi =
        arepo::wifi_service::state();

    const auto& music =
        arepo::music::state();

    const auto& ir_receiver = arepo::ir::receiver_state();

    const auto& hardware = arepo::hardware::state();
    const auto& sound = arepo::sound::state();

    if (
        (
            g_state.screen == Screen::Environment ||
            g_state.screen == Screen::EnvironmentCalibration
        ) &&
        hardware.generation != previous_hardware_generation
    )
    {
        g_state.content_dirty = true;
    }

    if (
        g_state.screen == Screen::Sound &&
        sound.generation != previous_sound_generation
    )
    {
        g_state.content_dirty = true;
    }

    previous_hardware_generation = hardware.generation;
    previous_sound_generation = sound.generation;

    if (
        (
            g_state.screen == Screen::IrReceiver ||
            g_state.screen == Screen::IrLearn
        ) &&
        ir_receiver.generation != previous_ir_receiver_generation
    )
    {
        g_state.content_dirty = true;
    }

    if (
        g_state.screen == Screen::Media &&
        phone.media_generation !=
            previous_media_generation
    )
    {
        g_state.content_dirty = true;
    }

    if (
        g_state.screen == Screen::Media &&
        music.cover_generation !=
            previous_cover_generation
    )
    {
        g_state.content_dirty = true;
    }

    if (
        (
            g_state.screen == Screen::Inbox ||
            g_state.screen == Screen::InboxDetail
        ) &&
        phone.notification_generation !=
            previous_notification_generation
    )
    {
        g_state.content_dirty = true;
    }

    if (
        g_state.screen == Screen::Wifi &&
        (
            wifi.last_state_change_ms !=
                previous_wifi_change ||
            wifi.scan_generation !=
                previous_wifi_scan_generation
        )
    )
    {
        // Refresh status/count and let SCAN become NETWORKS when ready.
        g_state.content_dirty = true;
        g_state.selection_dirty = true;
    }

    if (
        (
            g_state.screen ==
                Screen::WifiNetworks ||
            g_state.screen ==
                Screen::WifiApDetails
        ) &&
        wifi.scan_generation !=
            previous_wifi_scan_generation
    )
    {
        normalize_wifi_network_window();
        g_state.full_redraw = true;
    }

    previous_media_generation =
        phone.media_generation;

    previous_cover_generation =
        music.cover_generation;

    previous_notification_generation =
        phone.notification_generation;

    previous_wifi_change =
        wifi.last_state_change_ms;

    previous_wifi_scan_generation =
        wifi.scan_generation;

    previous_ir_receiver_generation = ir_receiver.generation;

    static uint32_t previous_files_generation = 0;

    const bool share_active =
        arepo::files::state().share_active;

    if (share_active && !previous_share_active)
    {
        if (g_state.screen == Screen::IrReceiver)
            arepo::ir::set_receiver_enabled(false);

        // PHOTORECEIVE can arrive from Android while any screen is open.
        g_state.screen = Screen::FileShare;
        g_state.full_redraw = true;
        g_state.content_dirty = true;
    }

    previous_share_active = share_active;

    const uint32_t files_generation =
        arepo::files::state().generation;

    if (
        g_state.screen == Screen::FileShare &&
        files_generation !=
            previous_files_generation
    )
    {
        g_state.content_dirty = true;
    }

    previous_files_generation =
        files_generation;


    if (
        arepo::clock_app::consume_attention_request()
    )
    {
        // Match golden behavior: auto-open CLOCK only from HOME.
        // If another app is active, the visual alert remains pending.
        if (g_state.screen == Screen::Home)
        {
            g_state.screen = Screen::Clock;
            arepo::clock_app::enter();
            g_state.full_redraw = true;

            Serial.println(
                "[APP] CLOCK opened by timer/alarm alert"
            );
        }
    }
}

void handle_event(
    const arepo::events::Event& event
)
{
    switch (event.type)
    {
        case arepo::events::Type::EncoderNext:
        case arepo::events::Type::EncoderPrevious:
        case arepo::events::Type::JoystickLeft:
        case arepo::events::Type::JoystickRight:
        case arepo::events::Type::JoystickUp:
        case arepo::events::Type::JoystickDown:
            arepo::sound::navigate();
            break;

        case arepo::events::Type::EncoderLongPress:
            arepo::sound::back();
            break;

        case arepo::events::Type::EncoderPress:
        case arepo::events::Type::JoystickPress:
        case arepo::events::Type::TouchPress:
            arepo::sound::confirm();
            break;

        default:
            break;
    }

    if (
        event.type ==
            arepo::events::Type::EncoderLongPress &&
        g_state.screen !=
            Screen::Home
    )
    {
        handle_global_back();
        return;
    }

    if (
        event.type ==
            arepo::events::Type::TouchPress &&
        g_state.screen !=
            Screen::Home &&
        g_state.screen !=
            Screen::FileRename
    )
    {
        // The status bar is display-only. Touch BACK is accepted solely on
        // an explicitly drawn bottom button; Files keeps its PARENT action.
        const bool back_touch = top_back_touch(
            event.x,
            event.y
        );

        if (back_touch)
        {
            handle_global_back();
            return;
        }
    }

    if (g_state.screen == Screen::Phone)
    {
        handle_phone_event(event);
        return;
    }

    if (g_state.screen == Screen::Wifi)
    {
        handle_wifi_event(event);
        return;
    }

    if (
        g_state.screen ==
        Screen::WifiNetworks
    )
    {
        handle_wifi_networks_event(event);
        return;
    }

    if (
        g_state.screen ==
        Screen::WifiApDetails
    )
    {
        handle_wifi_ap_details_event(event);
        return;
    }

    if (g_state.screen == Screen::Media)
    {
        handle_media_event(event);
        return;
    }

    if (g_state.screen == Screen::Inbox)
    {
        handle_inbox_event(event);
        return;
    }

    if (g_state.screen == Screen::InboxDetail)
    {
        handle_inbox_detail_event(event);
        return;
    }

    if (g_state.screen == Screen::Files)
    {
        handle_files_event(event);
        return;
    }

    if (g_state.screen == Screen::FileDetail)
    {
        handle_file_detail_event(event);
        return;
    }

    if (g_state.screen == Screen::FileRename)
    {
        handle_file_rename_event(event);
        return;
    }

    if (g_state.screen == Screen::FileMove)
    {
        handle_file_move_event(event);
        return;
    }

    if (g_state.screen == Screen::ImageViewer)
    {
        handle_image_viewer_event(event);
        return;
    }

    if (g_state.screen == Screen::FileShare)
    {
        handle_file_share_event(event);
        return;
    }

    if (g_state.screen == Screen::SystemMenu)
    {
        handle_system_menu_event(event);
        return;
    }

    if (g_state.screen == Screen::IrMenu)
    {
        handle_ir_menu_event(event);
        return;
    }

    if (g_state.screen == Screen::IrReceiver)
    {
        handle_ir_receiver_event(event);
        return;
    }

    if (g_state.screen == Screen::IrRename)
    {
        handle_ir_rename_event(event);
        return;
    }

    if (g_state.screen == Screen::IrLearn)
    {
        handle_ir_learn_event(event);
        return;
    }

    if (g_state.screen == Screen::IrRemote)
    {
        handle_ir_remote_event(event);
        return;
    }

    if (g_state.screen == Screen::SystemInfo)
    {
        handle_system_info_event(event);
        return;
    }

    if (g_state.screen == Screen::HidMouse)
    {
        handle_hid_mouse_event(event);
        return;
    }

    if (g_state.screen == Screen::Clock)
    {
        handle_clock_event(event);
        return;
    }

    if (g_state.screen == Screen::Sound)
    {
        handle_sound_event(event);
        return;
    }

    if (g_state.screen == Screen::Calendar)
    {
        handle_calendar_event(event);
        return;
    }

    if (g_state.screen == Screen::Environment)
    {
        handle_environment_event(event);
        return;
    }

    if (g_state.screen == Screen::EnvironmentCalibration)
    {
        handle_environment_calibration_event(event);
        return;
    }

    if (g_state.screen == Screen::Storage)
    {
        handle_storage_event(event);
        return;
    }

    if (g_state.screen == Screen::ImageLab)
    {
        handle_image_lab_event(event);
        return;
    }

    if (g_state.screen == Screen::Placeholder)
    {
        if (
            event.type ==
                arepo::events::Type::EncoderPress ||
            event.type ==
                arepo::events::Type::JoystickPress
        )
        {
            return_home();
        }

        return;
    }

    switch (event.type)
    {
        case arepo::events::Type::EncoderNext:
            encoder_move(+1);
            break;

        case arepo::events::Type::EncoderPrevious:
            encoder_move(-1);
            break;

        case arepo::events::Type::EncoderPress:
        case arepo::events::Type::JoystickPress:
            open_home_item(
                g_state.home_selected
            );
            break;

        case arepo::events::Type::JoystickLeft:
        case arepo::events::Type::JoystickRight:
        case arepo::events::Type::JoystickUp:
        case arepo::events::Type::JoystickDown:
            joystick_move(event.type);
            break;

        case arepo::events::Type::TouchPress:
        {
            const int item =
                home_item_at_touch(
                    event.x,
                    event.y
                );

            if (item >= 0)
            {
                const int old =
                    g_state.home_selected;

                g_state.home_selected =
                    item;

                if (old != item)
                    mark_selection_change(old);

                open_home_item(item);
            }

            break;
        }

        default:
            break;
    }
}

const State& state()
{
    return g_state;
}

void clear_render_flags()
{
    g_state.full_redraw = false;
    g_state.selection_dirty = false;
    g_state.content_dirty = false;
    g_state.footer_dirty = false;
    g_state.previous_home_selected = -1;
    g_state.previous_environment_cal_action = -1;
    g_state.previous_sound_action = -1;
    g_state.previous_files_selected = -1;
    g_state.previous_file_move_selected = -1;
    g_state.previous_rename_key = -1;
    g_state.previous_system_selected = -1;
    g_state.previous_ir_menu_selected = -1;
    g_state.previous_ir_receiver_action = -1;
}

const char* home_item_name(
    int index
)
{
    if (
        index < 0 ||
        index >= HOME_ITEM_COUNT
    )
    {
        return "";
    }

    return HOME_NAMES[index];
}

} // namespace arepo::app