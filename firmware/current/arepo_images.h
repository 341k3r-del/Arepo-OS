#pragma once

#include <Arduino.h>
#include <stdint.h>

namespace arepo::images
{

constexpr int LAUNCHER_ICON_W = 56;
constexpr int LAUNCHER_ICON_H = 56;
constexpr int LAUNCHER_ICON_COUNT = 11;

constexpr int STATUS_ICON_W = 24;
constexpr int STATUS_ICON_H = 24;
constexpr int STATUS_ICON_COUNT = 17;

enum class ControlIcon : uint8_t
{
    Play, Pause, Stop, Next, Previous,
    Power, VolumeUp, VolumeDown, Mute, Repeat, Record, Back, Ok,
    Count
};

enum class StatusIcon : uint8_t
{
    Wifi = 0,
    WifiOff,
    Ble,
    BleOff,
    Phone,
    PhoneOff,
    Sd,
    SdOff,
    Battery,
    BatteryCharging,
    Music,
    Notification,
    Alarm,
    Mouse,
    Info,
    Reset,
    Back
};

// Full physical landscape frame of the ILI9488 display.
constexpr int PREVIEW_W = 480;
constexpr int PREVIEW_H = 320;

// Smaller diagnostic preview used by the Image Lab screen.
constexpr int THUMBNAIL_W = 320;
constexpr int THUMBNAIL_H = 160;

enum class PreviewKind : uint8_t
{
    None = 0,
    Png,
    Jpeg
};

struct State
{
    bool engine_ready = false;

    bool launcher_loaded[LAUNCHER_ICON_COUNT] = {};
    int launcher_loaded_count = 0;

    size_t launcher_cache_bytes = 0;

    bool status_loaded[STATUS_ICON_COUNT] = {};
    int status_loaded_count = 0;
    size_t status_cache_bytes = 0;

    PreviewKind preview_kind = PreviewKind::None;
    bool preview_loaded = false;

    uint16_t preview_source_w = 0;
    uint16_t preview_source_h = 0;

    size_t preview_cache_bytes = 0;

    char preview_path[96] = "";
    char last_result[64] = "NOT INITIALIZED";
};

void begin();
void update();

// Reload cached PNG assets after SD RETEST or after copying files.
void reload_launcher_assets();
void reload_status_assets();
void reload_control_assets();

// Test files:
// /MiniOS/images/phase_f_test.png
// /MiniOS/images/phase_f_test.jpg
bool load_test_png();
bool load_test_jpeg();
bool load_file_preview(const char* path);

bool launcher_icon_loaded(int index);

// Draws ONLY from PSRAM cache.
// No SD access and no decoding occur here.
bool draw_launcher_icon(
    int index,
    int x,
    int y
);

bool status_icon_loaded(
    StatusIcon icon
);

// Draws ONLY from the 24x24 PSRAM status cache.
// No SD read or PNG decode happens here.
bool draw_status_icon(
    StatusIcon icon,
    int x,
    int y
);

bool draw_control_icon(
    ControlIcon icon,
    int x,
    int y
);

bool draw_preview(
    int x,
    int y
);

bool draw_preview_thumbnail(
    int x,
    int y
);

// Draw the current preview cache reduced to a small rectangle. Intended for
// FILES list thumbnails; it performs no SD access and no decoding.
bool draw_preview_scaled(
    int x,
    int y,
    int width,
    int height
);


constexpr int MUSIC_ALBUM_W = 112;
constexpr int MUSIC_ALBUM_H = 112;

bool load_music_album();
bool draw_music_album(int x, int y);
bool music_album_loaded();
const char* music_album_path();

const State& state();

size_t total_cache_bytes();

} // namespace arepo::images
