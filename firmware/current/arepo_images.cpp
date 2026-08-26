#include "arepo_images.h"

#include <Arduino.h>
#include <FS.h>
#include <SD.h>
#include <esp_heap_caps.h>
#include <string.h>

#include "arepo_display.h"
#include "arepo_storage.h"

// Keep the same safety ceiling used by the golden baseline.
// This supports large RGBA launcher source images up to 1600 px wide.
#ifndef PNG_MAX_BUFFERED_PIXELS
#define PNG_MAX_BUFFERED_PIXELS ((1600 * 4 + 1) * 2)
#endif

#include <PNGdec.h>

#ifdef local
#undef local
#endif

#include <TJpg_Decoder.h>

namespace
{

constexpr uint16_t CARD_BACKGROUND = 0x1082;
constexpr uint8_t PNG_ALPHA_THRESHOLD = 96;

constexpr const char* TEST_PNG_PATH =
    "/MiniOS/images/phase_f_test.png";

constexpr const char* TEST_JPEG_PATH =
    "/MiniOS/images/phase_f_test.jpg";

constexpr const char* TEST_JPEG_ALT_PATH =
    "/MiniOS/images/phase_f_test.jpeg";

// Home slot 2 restored to the golden MOUSE application.
const char* LAUNCHER_PATHS[
    arepo::images::LAUNCHER_ICON_COUNT
] =
{
    "/MiniOS/assets/icons/wifi.png",
    "/MiniOS/assets/icons/ir_remote.png",
    "/MiniOS/assets/icons/mouse.png",
    "/MiniOS/assets/icons/music.png",
    "/MiniOS/assets/icons/inbox.png",
    "/MiniOS/assets/icons/clock.png",
    "/MiniOS/assets/icons/files.png",
    "/MiniOS/assets/icons/system.png",
    "/MiniOS/assets/icons/weather.png",
    "/MiniOS/assets/icons/sound.png",
    "/MiniOS/assets/icons/calendar.png"
};

const char* LAUNCHER_NAMES[
    arepo::images::LAUNCHER_ICON_COUNT
] =
{
    "PHONE",
    "WI-FI",
    "MOUSE",
    "MEDIA",
    "INBOX",
    "CLOCK",
    "FILES",
    "SYSTEM",
    "WEATHER",
    "SOUND",
    "CALENDAR"
};

constexpr uint16_t STATUS_BAR_BACKGROUND =
    0x2104;

const char* STATUS_PATHS[
    arepo::images::STATUS_ICON_COUNT
] =
{
    "/MiniOS/assets/status/wifi.png",
    "/MiniOS/assets/status/wifi_off.png",
    "/MiniOS/assets/status/ble.png",
    "/MiniOS/assets/status/ble_off.png",
    "/MiniOS/assets/status/phone.png",
    "/MiniOS/assets/status/phone_off.png",
    "/MiniOS/assets/status/sd.png",
    "/MiniOS/assets/status/sd_off.png",
    "/MiniOS/assets/status/battery.png",
    "/MiniOS/assets/status/battery_charging.png",
    "/MiniOS/assets/status/music.png",
    "/MiniOS/assets/status/notification.png",
    "/MiniOS/assets/status/alarm.png",
    "/MiniOS/assets/status/mouse.png",
    "/MiniOS/assets/status/info.png",
    "/MiniOS/assets/status/reset.png",
    "/MiniOS/assets/status/back.png"
};

const char* STATUS_NAMES[
    arepo::images::STATUS_ICON_COUNT
] =
{
    "WIFI",
    "WIFI OFF",
    "BLE",
    "BLE OFF",
    "PHONE",
    "PHONE OFF",
    "SD",
    "SD OFF",
    "BATTERY",
    "BATTERY CHARGING",
    "MUSIC",
    "NOTIFICATION",
    "ALARM",
    "MOUSE"
};

arepo::images::State g_state;

uint32_t status_retry_last_ms = 0;
constexpr uint32_t STATUS_RETRY_INTERVAL_MS = 1000UL;

uint16_t* launcher_pixels[
    arepo::images::LAUNCHER_ICON_COUNT
] = {};

uint16_t* status_pixels[
    arepo::images::STATUS_ICON_COUNT
] = {};

uint16_t* music_album_pixels = nullptr;
bool music_album_is_loaded = false;
char music_album_active_path[96] = "";

constexpr const char* MUSIC_ALBUM_DEFAULT_PATH =
    "/MiniOS/assets/music/album_default.png";

constexpr const char* MUSIC_ALBUM_CURRENT_PATH =
    "/MiniOS/assets/music/album_current.png";

uint16_t* preview_pixels = nullptr;

// PNGdec shared state.
// Decoder callbacks only write memory. They never touch TFT.
PNG png_decoder;
File png_file;

uint16_t* png_target = nullptr;

uint16_t png_target_w = 0;
uint16_t png_target_h = 0;

uint16_t png_source_w = 0;
uint16_t png_source_h = 0;

uint16_t png_output_w = 0;
uint16_t png_output_h = 0;

uint16_t png_offset_x = 0;
uint16_t png_offset_y = 0;

uint16_t png_background = CARD_BACKGROUND;

// JPEG callback state.
uint16_t jpeg_source_w = 0;
uint16_t jpeg_source_h = 0;

uint16_t jpeg_scaled_w = 0;
uint16_t jpeg_scaled_h = 0;

uint16_t jpeg_output_w = 0;
uint16_t jpeg_output_h = 0;

uint16_t jpeg_offset_x = 0;
uint16_t jpeg_offset_y = 0;

void set_result(const char* text)
{
    strncpy(
        g_state.last_result,
        text,
        sizeof(g_state.last_result) - 1
    );

    g_state.last_result[
        sizeof(g_state.last_result) - 1
    ] = '\0';
}

uint16_t rgb565(
    uint8_t r,
    uint8_t g,
    uint8_t b
)
{
    return
        static_cast<uint16_t>(
            ((r & 0xF8) << 8) |
            ((g & 0xFC) << 3) |
            (b >> 3)
        );
}

void rgb565_to_rgb888(
    uint16_t c,
    uint8_t& r,
    uint8_t& g,
    uint8_t& b
)
{
    r = static_cast<uint8_t>(
        ((c >> 11) & 0x1F) * 255 / 31
    );

    g = static_cast<uint8_t>(
        ((c >> 5) & 0x3F) * 255 / 63
    );

    b = static_cast<uint8_t>(
        (c & 0x1F) * 255 / 31
    );
}

uint16_t alpha_blend_to_565(
    uint8_t r,
    uint8_t g,
    uint8_t b,
    uint8_t a,
    uint16_t background
)
{
    if (a >= 250)
        return rgb565(r, g, b);

    if (a < PNG_ALPHA_THRESHOLD)
        return background;

    uint8_t br, bg, bb;
    rgb565_to_rgb888(
        background,
        br,
        bg,
        bb
    );

    const uint16_t inv =
        255 - a;

    const uint8_t out_r =
        static_cast<uint8_t>(
            (r * a + br * inv) / 255
        );

    const uint8_t out_g =
        static_cast<uint8_t>(
            (g * a + bg * inv) / 255
        );

    const uint8_t out_b =
        static_cast<uint8_t>(
            (b * a + bb * inv) / 255
        );

    return rgb565(
        out_r,
        out_g,
        out_b
    );
}

void fill_buffer(
    uint16_t* target,
    int w,
    int h,
    uint16_t color
)
{
    if (!target)
        return;

    const size_t count =
        static_cast<size_t>(w) * h;

    for (size_t i = 0; i < count; ++i)
        target[i] = color;
}

bool valid_png_signature(
    const char* path
)
{
    if (
        !arepo::storage::ready() ||
        path == nullptr ||
        !SD.exists(path)
    )
    {
        return false;
    }

    File file =
        SD.open(path, FILE_READ);

    if (!file)
        return false;

    uint8_t sig[8] = {};

    const size_t n =
        file.read(sig, sizeof(sig));

    file.close();

    static const uint8_t expected[8] =
    {
        0x89, 0x50, 0x4E, 0x47,
        0x0D, 0x0A, 0x1A, 0x0A
    };

    return
        n == sizeof(sig) &&
        memcmp(
            sig,
            expected,
            sizeof(sig)
        ) == 0;
}

// ------------------------------------------------------------
// PNGdec callbacks
// ------------------------------------------------------------

void* png_open(
    const char* filename,
    int32_t* size
)
{
    png_file =
        SD.open(
            filename,
            FILE_READ
        );

    if (!png_file)
    {
        *size = 0;
        return nullptr;
    }

    *size =
        static_cast<int32_t>(
            png_file.size()
        );

    return &png_file;
}

void png_close(void* handle)
{
    (void)handle;

    if (png_file)
        png_file.close();
}

int32_t png_read(
    PNGFILE* handle,
    uint8_t* buffer,
    int32_t length
)
{
    (void)handle;

    if (!png_file)
        return 0;

    return png_file.read(
        buffer,
        length
    );
}

int32_t png_seek(
    PNGFILE* handle,
    int32_t position
)
{
    (void)handle;

    if (!png_file)
        return 0;

    return
        png_file.seek(position)
        ? 1
        : 0;
}

int png_draw_scaled_rgba(
    PNGDRAW* draw
)
{
    if (
        png_target == nullptr ||
        draw == nullptr ||
        draw->pPixels == nullptr ||
        png_source_w == 0 ||
        png_source_h == 0 ||
        draw->iPixelType !=
            PNG_PIXEL_TRUECOLOR_ALPHA ||
        draw->iBpp != 8
    )
    {
        return 0;
    }

    const uint32_t source_y =
        static_cast<uint32_t>(
            draw->y
        );

    uint32_t dest_y0 =
        (
            source_y *
            png_output_h
        ) /
        png_source_h;

    uint32_t dest_y1 =
        (
            (source_y + 1) *
            png_output_h
        ) /
        png_source_h;

    if (dest_y1 <= dest_y0)
        dest_y1 = dest_y0 + 1;

    if (dest_y0 >= png_output_h)
        return 1;

    if (dest_y1 > png_output_h)
        dest_y1 = png_output_h;

    for (
        uint32_t dy = dest_y0;
        dy < dest_y1;
        ++dy
    )
    {
        uint16_t* destination =
            png_target +
            (
                png_offset_y + dy
            ) *
            png_target_w +
            png_offset_x;

        for (
            uint32_t dx = 0;
            dx < png_output_w;
            ++dx
        )
        {
            uint32_t sx =
                (
                    dx *
                    png_source_w
                ) /
                png_output_w;

            if (
                sx >=
                static_cast<uint32_t>(
                    draw->iWidth
                )
            )
            {
                sx =
                    draw->iWidth - 1;
            }

            uint8_t* p =
                draw->pPixels +
                sx * 4;

            destination[dx] =
                alpha_blend_to_565(
                    p[0],
                    p[1],
                    p[2],
                    p[3],
                    png_background
                );
        }
    }

    return 1;
}

bool decode_png_to_cache(
    const char* path,
    uint16_t* target,
    uint16_t target_w,
    uint16_t target_h,
    uint16_t background,
    bool allow_upscale,
    uint16_t& source_w,
    uint16_t& source_h
)
{
    if (
        target == nullptr ||
        target_w == 0 ||
        target_h == 0 ||
        !valid_png_signature(path)
    )
    {
        return false;
    }

    int16_t rc =
        png_decoder.open(
            path,
            png_open,
            png_close,
            png_read,
            png_seek,
            png_draw_scaled_rgba
        );

    if (rc != PNG_SUCCESS)
        return false;

    png_source_w =
        png_decoder.getWidth();

    png_source_h =
        png_decoder.getHeight();

    const int pixel_type =
        png_decoder.getPixelType();

    const int bpp =
        png_decoder.getBpp();

    png_decoder.close();

    source_w = png_source_w;
    source_h = png_source_h;

    if (
        png_source_w == 0 ||
        png_source_h == 0 ||
        png_source_w > 1600 ||
        png_source_h > 1600 ||
        pixel_type !=
            PNG_PIXEL_TRUECOLOR_ALPHA ||
        bpp != 8
    )
    {
        return false;
    }

    float scale_x =
        static_cast<float>(target_w) /
        png_source_w;

    float scale_y =
        static_cast<float>(target_h) /
        png_source_h;

    float fit =
        scale_x < scale_y
        ? scale_x
        : scale_y;

    if (
        !allow_upscale &&
        fit > 1.0f
    )
    {
        fit = 1.0f;
    }

    png_output_w =
        max(
            1,
            static_cast<int>(
                png_source_w *
                fit +
                0.5f
            )
        );

    png_output_h =
        max(
            1,
            static_cast<int>(
                png_source_h *
                fit +
                0.5f
            )
        );

    png_offset_x =
        (target_w - png_output_w) / 2;

    png_offset_y =
        (target_h - png_output_h) / 2;

    png_target = target;
    png_target_w = target_w;
    png_target_h = target_h;
    png_background = background;

    fill_buffer(
        target,
        target_w,
        target_h,
        background
    );

    rc =
        png_decoder.open(
            path,
            png_open,
            png_close,
            png_read,
            png_seek,
            png_draw_scaled_rgba
        );

    if (rc == PNG_SUCCESS)
    {
        rc =
            png_decoder.decode(
                nullptr,
                0
            );

        png_decoder.close();
    }

    png_target = nullptr;

    return rc == PNG_SUCCESS;
}

// ------------------------------------------------------------
// Launcher cache
// ------------------------------------------------------------

void release_launcher_cache(
    int index
)
{
    if (
        index < 0 ||
        index >=
            arepo::images::LAUNCHER_ICON_COUNT
    )
    {
        return;
    }

    if (launcher_pixels[index])
    {
        free(
            launcher_pixels[index]
        );

        launcher_pixels[index] =
            nullptr;
    }

    g_state.launcher_loaded[index] =
        false;
}

bool load_launcher_asset(
    int index
)
{
    if (
        index < 0 ||
        index >=
            arepo::images::LAUNCHER_ICON_COUNT
    )
    {
        return false;
    }

    const char* path =
        LAUNCHER_PATHS[index];

    if (path == nullptr)
        return false;

    if (!valid_png_signature(path))
        return false;

    release_launcher_cache(index);

    const size_t bytes =
        static_cast<size_t>(
            arepo::images::LAUNCHER_ICON_W
        ) *
        arepo::images::LAUNCHER_ICON_H *
        sizeof(uint16_t);

    launcher_pixels[index] =
        static_cast<uint16_t*>(
            heap_caps_malloc(
                bytes,
                MALLOC_CAP_SPIRAM |
                MALLOC_CAP_8BIT
            )
        );

    if (!launcher_pixels[index])
        return false;

    uint16_t source_w = 0;
    uint16_t source_h = 0;

    const bool ok =
        decode_png_to_cache(
            path,
            launcher_pixels[index],
            arepo::images::LAUNCHER_ICON_W,
            arepo::images::LAUNCHER_ICON_H,
            CARD_BACKGROUND,
            false,
            source_w,
            source_h
        );

    if (!ok)
    {
        release_launcher_cache(index);
        return false;
    }

    g_state.launcher_loaded[index] =
        true;

    Serial.print("[IMAGES] ");
    Serial.print(LAUNCHER_NAMES[index]);
    Serial.print(" PNG cached ");
    Serial.print(source_w);
    Serial.print("x");
    Serial.println(source_h);

    return true;
}

// ------------------------------------------------------------
// Status bar cache
// ------------------------------------------------------------

void release_status_cache(
    int index
)
{
    if (
        index < 0 ||
        index >=
            arepo::images::STATUS_ICON_COUNT
    )
    {
        return;
    }

    if (status_pixels[index])
    {
        free(status_pixels[index]);
        status_pixels[index] = nullptr;
    }

    g_state.status_loaded[index] =
        false;
}

bool load_status_asset(
    int index
)
{
    if (
        index < 0 ||
        index >=
            arepo::images::STATUS_ICON_COUNT
    )
    {
        return false;
    }

    const char* path =
        STATUS_PATHS[index];

    if (
        path == nullptr ||
        !valid_png_signature(path)
    )
    {
        return false;
    }

    release_status_cache(index);

    const size_t bytes =
        static_cast<size_t>(
            arepo::images::STATUS_ICON_W
        ) *
        arepo::images::STATUS_ICON_H *
        sizeof(uint16_t);

    status_pixels[index] =
        static_cast<uint16_t*>(
            heap_caps_malloc(
                bytes,
                MALLOC_CAP_SPIRAM |
                MALLOC_CAP_8BIT
            )
        );

    if (!status_pixels[index])
        return false;

    uint16_t source_w = 0;
    uint16_t source_h = 0;

    const bool ok =
        decode_png_to_cache(
            path,
            status_pixels[index],
            arepo::images::STATUS_ICON_W,
            arepo::images::STATUS_ICON_H,
            STATUS_BAR_BACKGROUND,
            false,
            source_w,
            source_h
        );

    if (!ok)
    {
        release_status_cache(index);
        return false;
    }

    g_state.status_loaded[index] =
        true;

    Serial.print("[IMAGES] STATUS ");
    Serial.print(STATUS_NAMES[index]);
    Serial.print(" cached ");
    Serial.print(source_w);
    Serial.print("x");
    Serial.println(source_h);

    return true;
}

// ------------------------------------------------------------
// Preview cache
// ------------------------------------------------------------

bool ensure_preview_cache()
{
    if (preview_pixels)
        return true;

    const size_t bytes =
        static_cast<size_t>(
            arepo::images::PREVIEW_W
        ) *
        arepo::images::PREVIEW_H *
        sizeof(uint16_t);

    preview_pixels =
        static_cast<uint16_t*>(
            heap_caps_malloc(
                bytes,
                MALLOC_CAP_SPIRAM |
                MALLOC_CAP_8BIT
            )
        );

    if (!preview_pixels)
    {
        set_result(
            "PREVIEW PSRAM ALLOC FAILED"
        );

        return false;
    }

    g_state.preview_cache_bytes =
        bytes;

    return true;
}

bool jpeg_output(
    int16_t x,
    int16_t y,
    uint16_t w,
    uint16_t h,
    uint16_t* bitmap
)
{
    if (
        preview_pixels == nullptr ||
        bitmap == nullptr ||
        jpeg_scaled_w == 0 ||
        jpeg_scaled_h == 0 ||
        jpeg_output_w == 0 ||
        jpeg_output_h == 0
    )
    {
        return false;
    }

    for (
        uint16_t row = 0;
        row < h;
        ++row
    )
    {
        const uint32_t source_y =
            static_cast<uint32_t>(y) + row;

        const int dy =
            jpeg_offset_y +
            static_cast<int>(
                source_y * jpeg_output_h /
                jpeg_scaled_h
            );

        if (
            dy < 0 ||
            dy >= arepo::images::PREVIEW_H
        )
        {
            continue;
        }

        for (
            uint16_t col = 0;
            col < w;
            ++col
        )
        {
            const uint32_t source_x =
                static_cast<uint32_t>(x) + col;

            const int dx =
                jpeg_offset_x +
                static_cast<int>(
                    source_x * jpeg_output_w /
                    jpeg_scaled_w
                );

            if (
                dx < 0 ||
                dx >= arepo::images::PREVIEW_W
            )
            {
                continue;
            }

            preview_pixels[
                dy *
                arepo::images::PREVIEW_W +
                dx
            ] =
                bitmap[
                    row * w + col
                ];
        }
    }

    return true;
}

bool load_jpeg_path(
    const char* path
)
{
    if (
        !arepo::storage::ready() ||
        path == nullptr ||
        !SD.exists(path) ||
        !ensure_preview_cache()
    )
    {
        return false;
    }

    uint16_t source_w = 0;
    uint16_t source_h = 0;

    JRESULT result =
        TJpgDec.getSdJpgSize(
            &source_w,
            &source_h,
            path
        );

    if (
        result != JDR_OK ||
        source_w == 0 ||
        source_h == 0
    )
    {
        set_result(
            "JPEG SIZE/FORMAT FAILED"
        );

        return false;
    }

    uint8_t scale = 1;

    for (
        uint8_t candidate :
        {1, 2, 4, 8}
    )
    {
        const uint16_t sw =
            static_cast<uint16_t>(
                (source_w + candidate - 1) /
                candidate
            );

        const uint16_t sh =
            static_cast<uint16_t>(
                (source_h + candidate - 1) /
                candidate
            );

        scale = candidate;

        if (
            sw <=
                arepo::images::PREVIEW_W &&
            sh <=
                arepo::images::PREVIEW_H
        )
        {
            break;
        }
    }

    jpeg_source_w = source_w;
    jpeg_source_h = source_h;

    jpeg_scaled_w =
        static_cast<uint16_t>(
            (source_w + scale - 1) /
            scale
        );

    jpeg_scaled_h =
        static_cast<uint16_t>(
            (source_h + scale - 1) /
            scale
        );

    jpeg_output_w = jpeg_scaled_w;
    jpeg_output_h = jpeg_scaled_h;

    // TJpg_Decoder stops at 1/8. Phone cameras commonly still produce
    // a frame larger than 480x320 at that scale (for example 4000x3000
    // becomes 500x375). Fit that decoded stream into the preview instead
    // of rejecting a valid photo.
    if (
        jpeg_output_w > arepo::images::PREVIEW_W ||
        jpeg_output_h > arepo::images::PREVIEW_H
    )
    {
        const uint32_t width_limited_h =
            static_cast<uint32_t>(jpeg_scaled_h) *
            arepo::images::PREVIEW_W /
            jpeg_scaled_w;

        if (width_limited_h <= arepo::images::PREVIEW_H)
        {
            jpeg_output_w = arepo::images::PREVIEW_W;
            jpeg_output_h = static_cast<uint16_t>(
                width_limited_h > 0 ? width_limited_h : 1
            );
        }
        else
        {
            jpeg_output_h = arepo::images::PREVIEW_H;

            const uint32_t height_limited_w =
                static_cast<uint32_t>(jpeg_scaled_w) *
                arepo::images::PREVIEW_H /
                jpeg_scaled_h;

            jpeg_output_w = static_cast<uint16_t>(
                height_limited_w > 0 ? height_limited_w : 1
            );
        }
    }

    jpeg_offset_x =
        (
            arepo::images::PREVIEW_W -
            jpeg_output_w
        ) / 2;

    jpeg_offset_y =
        (
            arepo::images::PREVIEW_H -
            jpeg_output_h
        ) / 2;

    fill_buffer(
        preview_pixels,
        arepo::images::PREVIEW_W,
        arepo::images::PREVIEW_H,
        arepo::display::BLACK
    );

    TJpgDec.setJpgScale(scale);

    // Our display API consumes native RGB565 values.
    // Do not pre-swap bytes here.
    TJpgDec.setSwapBytes(false);

    TJpgDec.setCallback(
        jpeg_output
    );

    // IMPORTANT:
    // callback writes PSRAM only. No TFT access while SD is decoding.
    result =
        TJpgDec.drawSdJpg(
            0,
            0,
            path
        );

    if (result != JDR_OK)
    {
        set_result(
            "JPEG DECODE FAILED"
        );

        return false;
    }

    g_state.preview_kind =
        arepo::images::PreviewKind::Jpeg;

    g_state.preview_loaded = true;

    g_state.preview_source_w =
        source_w;

    g_state.preview_source_h =
        source_h;

    strncpy(
        g_state.preview_path,
        path,
        sizeof(g_state.preview_path) - 1
    );

    g_state.preview_path[
        sizeof(g_state.preview_path) - 1
    ] = '\0';

    set_result(
        "JPEG -> PSRAM CACHE OK"
    );

    return true;
}

} // namespace

namespace arepo::images
{
constexpr int CONTROL_ICON_W = 32;
constexpr int CONTROL_ICON_H = 32;
const char* CONTROL_PATHS[static_cast<int>(ControlIcon::Count)] =
{
    "/MiniOS/assets/controls/play_button.png",
    "/MiniOS/assets/controls/pause_button.png",
    "/MiniOS/assets/controls/stop_button.png",
    "/MiniOS/assets/controls/next_button.png",
    "/MiniOS/assets/controls/previous_button.png",
    "/MiniOS/assets/controls/power_button.png",
    "/MiniOS/assets/controls/volume_up_button.png",
    "/MiniOS/assets/controls/volume_down_button.png",
    "/MiniOS/assets/controls/mute_button.png",
    "/MiniOS/assets/controls/repeat_button.png",
    "/MiniOS/assets/controls/record_button.png",
    "/MiniOS/assets/controls/back_button.png",
    "/MiniOS/assets/controls/ok_button.png"
};
uint16_t* control_pixels[static_cast<int>(ControlIcon::Count)] = {};
bool control_loaded[static_cast<int>(ControlIcon::Count)] = {};

void release_control_assets()
{
    for (int i=0; i<static_cast<int>(ControlIcon::Count); ++i)
    {
        if (control_pixels[i]) { free(control_pixels[i]); control_pixels[i]=nullptr; }
        control_loaded[i]=false;
    }
}

bool load_control_asset(int index)
{
    if (index<0 || index>=static_cast<int>(ControlIcon::Count) ||
        !arepo::storage::ready() || !valid_png_signature(CONTROL_PATHS[index]))
        return false;
    const size_t bytes=static_cast<size_t>(CONTROL_ICON_W)*CONTROL_ICON_H*sizeof(uint16_t);
    control_pixels[index]=static_cast<uint16_t*>(heap_caps_malloc(bytes,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if (!control_pixels[index]) return false;
    uint16_t sw=0,sh=0;
    if (!decode_png_to_cache(CONTROL_PATHS[index],control_pixels[index],CONTROL_ICON_W,CONTROL_ICON_H,CARD_BACKGROUND,false,sw,sh))
    { free(control_pixels[index]); control_pixels[index]=nullptr; return false; }
    control_loaded[index]=true;
    return true;
}

void reload_control_assets()
{
    release_control_assets();
    if (!g_state.engine_ready || !arepo::storage::ready()) return;
    for (int i=0; i<static_cast<int>(ControlIcon::Count); ++i) load_control_asset(i);
}

bool draw_control_icon(ControlIcon icon, int x, int y)
{
    const int i=static_cast<int>(icon);
    if (i<0 || i>=static_cast<int>(ControlIcon::Count) || !control_loaded[i] || !control_pixels[i])
        return false;
    arepo::display::push_rgb565(x,y,CONTROL_ICON_W,CONTROL_ICON_H,control_pixels[i]);
    return true;
}


void begin()
{
    g_state = State{};

    g_state.engine_ready =
        psramFound();

    if (!g_state.engine_ready)
    {
        set_result(
            "PSRAM NOT AVAILABLE"
        );

        Serial.println(
            "[IMAGES] PSRAM unavailable; image engine degraded."
        );

        return;
    }

    Serial.println(
        "[IMAGES] Image engine starting..."
    );

    reload_launcher_assets();
    reload_status_assets();
    reload_control_assets();
    load_music_album();

    set_result(
        "ENGINE READY"
    );

    Serial.println(
        "[IMAGES] Image engine READY"
    );
}

void update()
{
    if (
        !g_state.engine_ready ||
        !arepo::storage::ready() ||
        g_state.status_loaded_count >=
            STATUS_ICON_COUNT
    )
    {
        return;
    }

    const uint32_t now =
        millis();

    if (
        now - status_retry_last_ms <
        STATUS_RETRY_INTERVAL_MS
    )
    {
        return;
    }

    status_retry_last_ms =
        now;

    int loaded_now = 0;

    // Retry only missing status PNGs. Already cached icons are never
    // freed or re-decoded, so this cannot make a working bar disappear.
    for (
        int i = 0;
        i < STATUS_ICON_COUNT;
        ++i
    )
    {
        if (
            g_state.status_loaded[i] ||
            status_pixels[i] != nullptr
        )
        {
            continue;
        }

        if (load_status_asset(i))
        {
            ++g_state.status_loaded_count;
            ++loaded_now;

            g_state.status_cache_bytes +=
                static_cast<size_t>(
                    STATUS_ICON_W
                ) *
                STATUS_ICON_H *
                sizeof(uint16_t);
        }
    }

    if (loaded_now > 0)
    {
        Serial.print(
            "[IMAGES] Status retry loaded "
        );

        Serial.print(loaded_now);

        Serial.print(
            ", total "
        );

        Serial.print(
            g_state.status_loaded_count
        );

        Serial.print("/");
        Serial.println(
            STATUS_ICON_COUNT
        );
    }
}


void reload_launcher_assets()
{
    for (
        int i = 0;
        i < LAUNCHER_ICON_COUNT;
        ++i
    )
    {
        release_launcher_cache(i);
    }

    g_state.launcher_loaded_count = 0;
    g_state.launcher_cache_bytes = 0;

    if (
        !g_state.engine_ready ||
        !arepo::storage::ready()
    )
    {
        Serial.println(
            "[IMAGES] Launcher assets unavailable; fallback UI remains active."
        );

        return;
    }

    for (
        int i = 0;
        i < LAUNCHER_ICON_COUNT;
        ++i
    )
    {
        if (load_launcher_asset(i))
        {
            ++g_state.launcher_loaded_count;

            g_state.launcher_cache_bytes +=
                static_cast<size_t>(
                    LAUNCHER_ICON_W
                ) *
                LAUNCHER_ICON_H *
                sizeof(uint16_t);
        }
        else
        {
            Serial.print("[IMAGES] ");
            Serial.print(LAUNCHER_NAMES[i]);
            Serial.println(" fallback");
        }
    }

    Serial.print(
        "[IMAGES] Launcher cache: "
    );

    Serial.print(
        g_state.launcher_loaded_count
    );

    Serial.print("/");
    Serial.println(
        LAUNCHER_ICON_COUNT
    );
}

void reload_status_assets()
{
    for (
        int i = 0;
        i < STATUS_ICON_COUNT;
        ++i
    )
    {
        release_status_cache(i);
    }

    g_state.status_loaded_count = 0;
    g_state.status_cache_bytes = 0;

    if (
        !g_state.engine_ready ||
        !arepo::storage::ready()
    )
    {
        Serial.println(
            "[IMAGES] Status PNGs unavailable; text fallback remains active."
        );

        return;
    }

    for (
        int i = 0;
        i < STATUS_ICON_COUNT;
        ++i
    )
    {
        if (load_status_asset(i))
        {
            ++g_state.status_loaded_count;

            g_state.status_cache_bytes +=
                static_cast<size_t>(
                    STATUS_ICON_W
                ) *
                STATUS_ICON_H *
                sizeof(uint16_t);
        }
        else
        {
            Serial.print("[IMAGES] STATUS ");
            Serial.print(STATUS_NAMES[i]);
            Serial.println(" fallback");
        }
    }

    Serial.print(
        "[IMAGES] Status cache: "
    );

    Serial.print(
        g_state.status_loaded_count
    );

    Serial.print("/");
    Serial.println(
        STATUS_ICON_COUNT
    );
}

bool load_test_png()
{
    g_state.preview_loaded = false;
    g_state.preview_kind =
        PreviewKind::None;

    if (
        !g_state.engine_ready ||
        !arepo::storage::ready()
    )
    {
        set_result(
            "PNG: STORAGE/PSRAM NOT READY"
        );
        return false;
    }

    if (!ensure_preview_cache())
        return false;

    uint16_t source_w = 0;
    uint16_t source_h = 0;

    const bool ok =
        decode_png_to_cache(
            TEST_PNG_PATH,
            preview_pixels,
            PREVIEW_W,
            PREVIEW_H,
            arepo::display::BLACK,
            true,
            source_w,
            source_h
        );

    if (!ok)
    {
        set_result(
            "PNG TEST FILE/FORMAT FAILED"
        );

        return false;
    }

    g_state.preview_kind =
        PreviewKind::Png;

    g_state.preview_loaded = true;

    g_state.preview_source_w =
        source_w;

    g_state.preview_source_h =
        source_h;

    strncpy(
        g_state.preview_path,
        TEST_PNG_PATH,
        sizeof(g_state.preview_path) - 1
    );

    g_state.preview_path[
        sizeof(g_state.preview_path) - 1
    ] = '\0';

    set_result(
        "PNG -> PSRAM CACHE OK"
    );

    Serial.println(
        "[IMAGES] PNG preview cached."
    );

    return true;
}

bool load_test_jpeg()
{
    g_state.preview_loaded = false;
    g_state.preview_kind =
        PreviewKind::None;

    if (
        !g_state.engine_ready ||
        !arepo::storage::ready()
    )
    {
        set_result(
            "JPEG: STORAGE/PSRAM NOT READY"
        );
        return false;
    }

    const char* path =
        SD.exists(TEST_JPEG_PATH)
        ? TEST_JPEG_PATH
        : (
            SD.exists(TEST_JPEG_ALT_PATH)
            ? TEST_JPEG_ALT_PATH
            : nullptr
        );

    if (!path)
    {
        set_result(
            "JPEG TEST FILE MISSING"
        );

        return false;
    }

    const bool ok =
        load_jpeg_path(path);

    if (ok)
    {
        Serial.println(
            "[IMAGES] JPEG preview cached."
        );
    }

    return ok;
}


bool load_file_preview(
    const char* path
)
{
    // Selection redraws often request the same image twice. Keep the existing
    // PSRAM frame instead of decoding the same SD file again.
    if (
        path &&
        g_state.preview_loaded &&
        preview_pixels != nullptr &&
        strcmp(g_state.preview_path, path) == 0
    )
    {
        return true;
    }

    g_state.preview_loaded = false;
    g_state.preview_kind =
        PreviewKind::None;

    if (
        !path ||
        !g_state.engine_ready ||
        !arepo::storage::ready()
    )
    {
        set_result(
            "FILE PREVIEW NOT READY"
        );
        return false;
    }

    String file_path(path);
    String lower = file_path;
    lower.toLowerCase();

    if (
        lower.endsWith(".jpg") ||
        lower.endsWith(".jpeg")
    )
    {
        return load_jpeg_path(path);
    }

    if (lower.endsWith(".png"))
    {
        if (!ensure_preview_cache())
            return false;

        uint16_t source_w = 0;
        uint16_t source_h = 0;

        const bool ok =
            decode_png_to_cache(
                path,
                preview_pixels,
                PREVIEW_W,
                PREVIEW_H,
                arepo::display::BLACK,
                true,
                source_w,
                source_h
            );

        if (!ok)
        {
            set_result(
                "PNG FILE PREVIEW FAILED"
            );
            return false;
        }

        g_state.preview_kind =
            PreviewKind::Png;

        g_state.preview_loaded = true;
        g_state.preview_source_w = source_w;
        g_state.preview_source_h = source_h;

        strncpy(
            g_state.preview_path,
            path,
            sizeof(g_state.preview_path) - 1
        );

        g_state.preview_path[
            sizeof(g_state.preview_path) - 1
        ] = '\0';

        set_result(
            "FILE PREVIEW CACHED"
        );

        return true;
    }

    set_result(
        "UNSUPPORTED IMAGE"
    );

    return false;
}

bool launcher_icon_loaded(
    int index
)
{
    if (
        index < 0 ||
        index >= LAUNCHER_ICON_COUNT
    )
    {
        return false;
    }

    return
        g_state.launcher_loaded[index] &&
        launcher_pixels[index] != nullptr;
}

bool draw_launcher_icon(
    int index,
    int x,
    int y
)
{
    if (!launcher_icon_loaded(index))
        return false;

    // Cache -> TFT only.
    // No filesystem access here.
    arepo::display::push_rgb565(
        x,
        y,
        LAUNCHER_ICON_W,
        LAUNCHER_ICON_H,
        launcher_pixels[index]
    );

    return true;
}

bool status_icon_loaded(
    StatusIcon icon
)
{
    const int index =
        static_cast<int>(icon);

    if (
        index < 0 ||
        index >= STATUS_ICON_COUNT
    )
    {
        return false;
    }

    return
        g_state.status_loaded[index] &&
        status_pixels[index] != nullptr;
}

bool draw_status_icon(
    StatusIcon icon,
    int x,
    int y
)
{
    const int index =
        static_cast<int>(icon);

    if (!status_icon_loaded(icon))
        return false;

    arepo::display::push_rgb565(
        x,
        y,
        STATUS_ICON_W,
        STATUS_ICON_H,
        status_pixels[index]
    );

    return true;
}

bool draw_preview(
    int x,
    int y
)
{
    if (
        !g_state.preview_loaded ||
        preview_pixels == nullptr
    )
    {
        return false;
    }

    // Cache -> TFT only.
    // No decode and no SD read in redraw path.
    arepo::display::push_rgb565(
        x,
        y,
        PREVIEW_W,
        PREVIEW_H,
        preview_pixels
    );

    return true;
}

bool draw_preview_thumbnail(
    int x,
    int y
)
{
    if (
        !g_state.preview_loaded ||
        preview_pixels == nullptr
    )
    {
        return false;
    }

    // Nearest-neighbour reduction of the full 480x320 PSRAM frame.
    // Only one 320-pixel row uses internal RAM at a time.
    uint16_t row[THUMBNAIL_W];

    for (int dy = 0; dy < THUMBNAIL_H; ++dy)
    {
        const int sy =
            dy * PREVIEW_H / THUMBNAIL_H;

        const uint16_t* source =
            preview_pixels + sy * PREVIEW_W;

        for (int dx = 0; dx < THUMBNAIL_W; ++dx)
        {
            const int sx =
                dx * PREVIEW_W / THUMBNAIL_W;

            row[dx] = source[sx];
        }

        arepo::display::push_rgb565(
            x,
            y + dy,
            THUMBNAIL_W,
            1,
            row
        );
    }

    return true;
}

bool draw_preview_scaled(
    int x,
    int y,
    int width,
    int height
)
{
    constexpr int MAX_SMALL_PREVIEW_W = 64;

    if (
        !g_state.preview_loaded ||
        preview_pixels == nullptr ||
        width <= 0 ||
        height <= 0 ||
        width > MAX_SMALL_PREVIEW_W ||
        height > 64
    )
    {
        return false;
    }

    // Nearest-neighbour scaling directly from the existing 480x320 PSRAM
    // frame. Only one tiny scanline is kept on the stack.
    uint16_t row[MAX_SMALL_PREVIEW_W];

    for (int dy = 0; dy < height; ++dy)
    {
        const int sy =
            dy * PREVIEW_H / height;

        const uint16_t* source =
            preview_pixels + sy * PREVIEW_W;

        for (int dx = 0; dx < width; ++dx)
        {
            const int sx =
                dx * PREVIEW_W / width;

            row[dx] = source[sx];
        }

        arepo::display::push_rgb565(
            x,
            y + dy,
            width,
            1,
            row
        );
    }

    return true;
}


bool load_music_album()
{
    music_album_is_loaded = false;
    music_album_active_path[0] = '\0';

    if (
        !g_state.engine_ready ||
        !arepo::storage::ready()
    )
    {
        return false;
    }

    const char* selected =
        valid_png_signature(
            MUSIC_ALBUM_CURRENT_PATH
        )
        ? MUSIC_ALBUM_CURRENT_PATH
        : MUSIC_ALBUM_DEFAULT_PATH;

    if (!valid_png_signature(selected))
        return false;

    const size_t bytes =
        static_cast<size_t>(
            MUSIC_ALBUM_W
        ) *
        MUSIC_ALBUM_H *
        sizeof(uint16_t);

    if (music_album_pixels == nullptr)
    {
        music_album_pixels =
            static_cast<uint16_t*>(
                heap_caps_malloc(
                    bytes,
                    MALLOC_CAP_SPIRAM |
                    MALLOC_CAP_8BIT
                )
            );
    }

    if (music_album_pixels == nullptr)
        return false;

    uint16_t source_w = 0;
    uint16_t source_h = 0;

    const bool decoded =
        decode_png_to_cache(
            selected,
            music_album_pixels,
            MUSIC_ALBUM_W,
            MUSIC_ALBUM_H,
            CARD_BACKGROUND,
            false,
            source_w,
            source_h
        );

    if (
        !decoded ||
        source_w != MUSIC_ALBUM_W ||
        source_h != MUSIC_ALBUM_H
    )
    {
        return false;
    }

    strncpy(
        music_album_active_path,
        selected,
        sizeof(music_album_active_path) - 1
    );

    music_album_active_path[
        sizeof(music_album_active_path) - 1
    ] = '\0';

    music_album_is_loaded = true;

    Serial.print("[MUSIC] Album cache loaded: ");
    Serial.println(music_album_active_path);

    return true;
}

bool draw_music_album(
    int x,
    int y
)
{
    if (
        !music_album_is_loaded ||
        music_album_pixels == nullptr
    )
    {
        return false;
    }

    arepo::display::push_rgb565(
        x,
        y,
        MUSIC_ALBUM_W,
        MUSIC_ALBUM_H,
        music_album_pixels
    );

    return true;
}

bool music_album_loaded()
{
    return music_album_is_loaded;
}

const char* music_album_path()
{
    return music_album_active_path;
}

const State& state()
{
    return g_state;
}

size_t total_cache_bytes()
{
    return
        g_state.launcher_cache_bytes +
        g_state.status_cache_bytes +
        g_state.preview_cache_bytes +
        (music_album_pixels ? (MUSIC_ALBUM_W * MUSIC_ALBUM_H * sizeof(uint16_t)) : 0);
}

} // namespace arepo::images
