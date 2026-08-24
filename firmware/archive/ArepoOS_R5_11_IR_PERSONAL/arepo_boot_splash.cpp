#include "arepo_boot_splash.h"

#include <Arduino.h>

#include "arepo_boot_logo.h"
#include "arepo_display.h"

namespace
{
constexpr int LOGO_X = (arepo::display::WIDTH - AREPO_BOOT_LOGO_W) / 2;
constexpr int LOGO_Y = 42;
constexpr int BAR_X = 40;
constexpr int BAR_Y = 224;
constexpr int BAR_W = 400;
constexpr int BAR_H = 20;

uint16_t logo_line[AREPO_BOOT_LOGO_W];

int centered_x(const char* text, uint8_t scale)
{
    if (text == nullptr)
        return 0;

    const int width =
        static_cast<int>(strlen(text)) *
        6 *
        scale;

    return max(0, (arepo::display::WIDTH - width) / 2);
}

uint16_t gray_to_rgb565(uint8_t gray)
{
    return
        static_cast<uint16_t>(
            ((gray >> 3) << 11) |
            ((gray >> 2) << 5) |
            (gray >> 3)
        );
}

void draw_logo()
{
    for (int y = 0; y < AREPO_BOOT_LOGO_H; ++y)
    {
        const size_t row_offset =
            static_cast<size_t>(y) *
            AREPO_BOOT_LOGO_W;

        for (int x = 0; x < AREPO_BOOT_LOGO_W; ++x)
        {
            const uint8_t gray =
                pgm_read_byte(
                    &AREPO_BOOT_LOGO[row_offset + x]
                );

            logo_line[x] = gray_to_rgb565(gray);
        }

        arepo::display::push_rgb565(
            LOGO_X,
            LOGO_Y + y,
            AREPO_BOOT_LOGO_W,
            1,
            logo_line
        );
    }
}

} // namespace

namespace arepo::boot_splash
{

void begin()
{
    using namespace arepo::display;

    if (!is_ready())
        return;

    fill_screen(BLACK);
    draw_logo();

    const char* subtitle = "SISTEMA OPERACIONAL";
    draw_text(
        centered_x(subtitle, 1),
        174,
        subtitle,
        WHITE,
        BLACK,
        1
    );

    progress(5, "VALIDANDO HARDWARE");
}

void progress(uint8_t percent, const char* stage, bool ok)
{
    using namespace arepo::display;

    if (!is_ready())
        return;

    if (percent > 100)
        percent = 100;
    fill_rect(0, 196, WIDTH, HEIGHT - 196, BLACK);

    const uint16_t stage_color = ok ? WHITE : YELLOW;
    draw_text(
        centered_x(stage, 1),
        198,
        stage,
        stage_color,
        BLACK,
        1
    );

    draw_round_rect(BAR_X, BAR_Y, BAR_W, BAR_H, 10, WHITE);
    fill_rect(BAR_X + 3, BAR_Y + 3, BAR_W - 6, BAR_H - 6, BLACK);

    const int fill_width =
        (BAR_W - 6) *
        static_cast<int>(percent) /
        100;

    if (fill_width > 0)
    {
        fill_rect(
            BAR_X + 3,
            BAR_Y + 3,
            fill_width,
            BAR_H - 6,
            WHITE
        );
    }

    char value[8];
    snprintf(value, sizeof(value), "%u%%", percent);
    draw_text(
        centered_x(value, 2),
        258,
        value,
        WHITE,
        BLACK,
        2
    );
}

void finish()
{
    progress(100, "SISTEMA PRONTO");
    delay(300);
}

} // namespace arepo::boot_splash
