#include "arepo_display.h"

#include <Arduino.h>
#include <SPI.h>

#include "arepo_board.h"
#include "arepo_spi.h"
#include "arepo_system_state.h"

namespace
{
constexpr uint8_t CMD_SWRESET = 0x01;
constexpr uint8_t CMD_SLPOUT  = 0x11;
constexpr uint8_t CMD_DISPON  = 0x29;
constexpr uint8_t CMD_CASET   = 0x2A;
constexpr uint8_t CMD_PASET   = 0x2B;
constexpr uint8_t CMD_RAMWR   = 0x2C;
constexpr uint8_t CMD_MADCTL  = 0x36;
constexpr uint8_t CMD_COLMOD  = 0x3A;

constexpr uint8_t MADCTL_MY  = 0x80;
constexpr uint8_t MADCTL_MX  = 0x40;
constexpr uint8_t MADCTL_MV  = 0x20;
constexpr uint8_t MADCTL_BGR = 0x08;

bool g_ready = false;

// ------------------------------------------------------------
// Tiny 5x7 font.
// Columns, least-significant bit at top.
// ASCII 32..90 subset used by the self-test; unknown chars
// are rendered as blanks.
// ------------------------------------------------------------

struct Glyph
{
    char c;
    uint8_t col[5];
};

constexpr Glyph FONT[] = {
    {' ', {0x00,0x00,0x00,0x00,0x00}},
    {'-', {0x08,0x08,0x08,0x08,0x08}},
    {'0', {0x3E,0x51,0x49,0x45,0x3E}},
    {'1', {0x00,0x42,0x7F,0x40,0x00}},
    {'2', {0x42,0x61,0x51,0x49,0x46}},
    {'3', {0x21,0x41,0x45,0x4B,0x31}},
    {'4', {0x18,0x14,0x12,0x7F,0x10}},
    {'5', {0x27,0x45,0x45,0x45,0x39}},
    {'6', {0x3C,0x4A,0x49,0x49,0x30}},
    {'7', {0x01,0x71,0x09,0x05,0x03}},
    {'8', {0x36,0x49,0x49,0x49,0x36}},
    {'9', {0x06,0x49,0x49,0x29,0x1E}},
    {'A', {0x7E,0x11,0x11,0x11,0x7E}},
    {'B', {0x7F,0x49,0x49,0x49,0x36}},
    {'C', {0x3E,0x41,0x41,0x41,0x22}},
    {'D', {0x7F,0x41,0x41,0x22,0x1C}},
    {'E', {0x7F,0x49,0x49,0x49,0x41}},
    {'F', {0x7F,0x09,0x09,0x09,0x01}},
    {'G', {0x3E,0x41,0x49,0x49,0x7A}},
    {'H', {0x7F,0x08,0x08,0x08,0x7F}},
    {'I', {0x00,0x41,0x7F,0x41,0x00}},
    {'J', {0x20,0x40,0x41,0x3F,0x01}},
    {'K', {0x7F,0x08,0x14,0x22,0x41}},
    {'L', {0x7F,0x40,0x40,0x40,0x40}},
    {'M', {0x7F,0x02,0x0C,0x02,0x7F}},
    {'N', {0x7F,0x04,0x08,0x10,0x7F}},
    {'O', {0x3E,0x41,0x41,0x41,0x3E}},
    {'P', {0x7F,0x09,0x09,0x09,0x06}},
    {'Q', {0x3E,0x41,0x51,0x21,0x5E}},
    {'R', {0x7F,0x09,0x19,0x29,0x46}},
    {'S', {0x46,0x49,0x49,0x49,0x31}},
    {'T', {0x01,0x01,0x7F,0x01,0x01}},
    {'U', {0x3F,0x40,0x40,0x40,0x3F}},
    {'V', {0x1F,0x20,0x40,0x20,0x1F}},
    {'W', {0x3F,0x40,0x38,0x40,0x3F}},
    {'X', {0x63,0x14,0x08,0x14,0x63}},
    {'Y', {0x07,0x08,0x70,0x08,0x07}},
    {'Z', {0x61,0x51,0x49,0x45,0x43}},
};

const uint8_t* glyph_for(char c)
{
    if (c >= 'a' && c <= 'z')
        c = static_cast<char>(c - 'a' + 'A');

    for (const auto& g : FONT)
    {
        if (g.c == c)
            return g.col;
    }

    return FONT[0].col;
}

inline void dc_command()
{
    digitalWrite(arepo::board::TFT_DC, LOW);
}

inline void dc_data()
{
    digitalWrite(arepo::board::TFT_DC, HIGH);
}

void write_command(uint8_t cmd)
{
    dc_command();
    arepo::spi_bus::instance().transfer(cmd);
}

[[maybe_unused]] void write_data8(uint8_t value)
{
    dc_data();
    arepo::spi_bus::instance().transfer(value);
}

void write_data(const uint8_t* data, size_t len)
{
    dc_data();
    for (size_t i = 0; i < len; ++i)
        arepo::spi_bus::instance().transfer(data[i]);
}

void hardware_reset()
{
    digitalWrite(arepo::board::TFT_RST, HIGH);
    delay(10);

    digitalWrite(arepo::board::TFT_RST, LOW);
    delay(20);

    digitalWrite(arepo::board::TFT_RST, HIGH);
    delay(150);
}

void write_init_command(uint8_t cmd, const uint8_t* data = nullptr, size_t len = 0)
{
    arepo::spi_bus::begin_tft_transaction();

    write_command(cmd);

    if (data != nullptr && len > 0)
        write_data(data, len);

    arepo::spi_bus::end_tft_transaction();
}

void set_address_window(int x, int y, int w, int h)
{
    const uint16_t x0 = static_cast<uint16_t>(x);
    const uint16_t y0 = static_cast<uint16_t>(y);
    const uint16_t x1 = static_cast<uint16_t>(x + w - 1);
    const uint16_t y1 = static_cast<uint16_t>(y + h - 1);

    write_command(CMD_CASET);
    dc_data();
    auto& spi = arepo::spi_bus::instance();
    spi.transfer(x0 >> 8);
    spi.transfer(x0 & 0xFF);
    spi.transfer(x1 >> 8);
    spi.transfer(x1 & 0xFF);

    write_command(CMD_PASET);
    dc_data();
    spi.transfer(y0 >> 8);
    spi.transfer(y0 & 0xFF);
    spi.transfer(y1 >> 8);
    spi.transfer(y1 & 0xFF);

    write_command(CMD_RAMWR);
    dc_data();
}

inline void rgb565_to_666(uint16_t c, uint8_t& r, uint8_t& g, uint8_t& b)
{
    // ILI9488 in SPI mode is driven here in 18-bit/pixel mode.
    // Expand RGB565 to 6-bit channels and place them in bits 7..2.
    r = static_cast<uint8_t>(((c >> 11) & 0x1F) * 255 / 31) & 0xFC;
    g = static_cast<uint8_t>(((c >> 5)  & 0x3F) * 255 / 63) & 0xFC;
    b = static_cast<uint8_t>(( c        & 0x1F) * 255 / 31) & 0xFC;
}

void write_color_repeat(uint16_t rgb565, uint32_t count)
{
    uint8_t r, g, b;
    rgb565_to_666(rgb565, r, g, b);

    auto& spi = arepo::spi_bus::instance();

    // Small stack buffer reduces function-call overhead while staying simple.
    constexpr size_t PIXELS_PER_BLOCK = 64;
    uint8_t block[PIXELS_PER_BLOCK * 3];

    for (size_t i = 0; i < PIXELS_PER_BLOCK; ++i)
    {
        block[i * 3 + 0] = r;
        block[i * 3 + 1] = g;
        block[i * 3 + 2] = b;
    }

    while (count > 0)
    {
        const uint32_t n =
            count > PIXELS_PER_BLOCK ? PIXELS_PER_BLOCK : count;

        spi.writeBytes(block, n * 3);
        count -= n;
    }
}

void draw_char(
    int x,
    int y,
    char c,
    uint16_t fg,
    uint16_t bg,
    uint8_t scale
)
{
    const uint8_t* glyph = glyph_for(c);

    for (int col = 0; col < 5; ++col)
    {
        const uint8_t bits = glyph[col];

        for (int row = 0; row < 7; ++row)
        {
            const bool on = (bits >> row) & 0x01;

            arepo::display::fill_rect(
                x + col * scale,
                y + row * scale,
                scale,
                scale,
                on ? fg : bg
            );
        }
    }

    // inter-character spacing
    arepo::display::fill_rect(
        x + 5 * scale,
        y,
        scale,
        7 * scale,
        bg
    );
}

} // namespace

namespace arepo::display
{

bool begin()
{
    Serial.println(F("[DISPLAY] Initializing shared SPI bus..."));

    if (!arepo::spi_bus::begin())
    {
        Serial.println(F("[DISPLAY] SPI begin failed."));
        return false;
    }

    Serial.println(F("[DISPLAY] Hardware reset..."));
    hardware_reset();

    // Software reset
    write_init_command(CMD_SWRESET);
    delay(150);

    // Positive gamma control
    {
        const uint8_t d[] = {
            0x00,0x03,0x09,0x08,0x16,0x0A,0x3F,0x78,
            0x4C,0x09,0x0A,0x08,0x16,0x1A,0x0F
        };
        write_init_command(0xE0, d, sizeof(d));
    }

    // Negative gamma control
    {
        const uint8_t d[] = {
            0x00,0x16,0x19,0x03,0x0F,0x05,0x32,0x45,
            0x46,0x04,0x0E,0x0D,0x35,0x37,0x0F
        };
        write_init_command(0xE1, d, sizeof(d));
    }

    // Power control 1
    {
        const uint8_t d[] = {0x17, 0x15};
        write_init_command(0xC0, d, sizeof(d));
    }

    // Power control 2
    {
        const uint8_t d[] = {0x41};
        write_init_command(0xC1, d, sizeof(d));
    }

    // VCOM control
    {
        const uint8_t d[] = {0x00, 0x12, 0x80};
        write_init_command(0xC5, d, sizeof(d));
    }

    // Landscape: 480 x 320, BGR
    //
    // Hardware validation:
    // - MX | MV | BGR: mirrored on this physical module.
    // - MV | BGR: correct handedness, but rotated 180 degrees.
    //
    // Final orientation for this mounted display:
    // MX | MY | MV | BGR
    {
        const uint8_t d[] = {
            static_cast<uint8_t>(MADCTL_MX | MADCTL_MY | MADCTL_MV | MADCTL_BGR)
        };
        write_init_command(CMD_MADCTL, d, sizeof(d));
    }

    // 18-bit/pixel.
    // This matches the ILI9488's serial RGB transfer mode.
    {
        const uint8_t d[] = {0x66};
        write_init_command(CMD_COLMOD, d, sizeof(d));
    }

    // Interface mode
    {
        const uint8_t d[] = {0x80};
        write_init_command(0xB0, d, sizeof(d));
    }

    // Frame rate control
    {
        const uint8_t d[] = {0xA0};
        write_init_command(0xB1, d, sizeof(d));
    }

    // Display inversion control
    {
        const uint8_t d[] = {0x02};
        write_init_command(0xB4, d, sizeof(d));
    }

    // Display function control
    {
        const uint8_t d[] = {0x02, 0x02, 0x3B};
        write_init_command(0xB6, d, sizeof(d));
    }

    // Entry mode
    {
        const uint8_t d[] = {0xC6};
        write_init_command(0xB7, d, sizeof(d));
    }

    // Adjust control 3
    {
        const uint8_t d[] = {0xA9, 0x51, 0x2C, 0x82};
        write_init_command(0xF7, d, sizeof(d));
    }

    write_init_command(CMD_SLPOUT);
    delay(120);

    write_init_command(CMD_DISPON);
    delay(25);

    g_ready = true;
    arepo::system_state().display_ready = true;

    fill_screen(BLACK);
    set_backlight(true);

    Serial.println(F("[DISPLAY] ILI9488 READY — 480x320"));
    return true;
}

bool is_ready()
{
    return g_ready;
}

void set_backlight(bool enabled)
{
    digitalWrite(arepo::board::TFT_BL, enabled ? HIGH : LOW);
}

void fill_screen(uint16_t rgb565)
{
    fill_rect(0, 0, WIDTH, HEIGHT, rgb565);
}

void fill_rect(int x, int y, int w, int h, uint16_t rgb565)
{
    if (!g_ready || w <= 0 || h <= 0)
        return;

    if (x < 0)
    {
        w += x;
        x = 0;
    }

    if (y < 0)
    {
        h += y;
        y = 0;
    }

    if (x >= WIDTH || y >= HEIGHT || w <= 0 || h <= 0)
        return;

    if (x + w > WIDTH)
        w = WIDTH - x;

    if (y + h > HEIGHT)
        h = HEIGHT - y;

    arepo::spi_bus::begin_tft_transaction();

    set_address_window(x, y, w, h);
    write_color_repeat(rgb565, static_cast<uint32_t>(w) * h);

    arepo::spi_bus::end_tft_transaction();
}


void draw_hline(
    int x,
    int y,
    int w,
    uint16_t rgb565
)
{
    fill_rect(x, y, w, 1, rgb565);
}

void fill_round_rect(
    int x,
    int y,
    int w,
    int h,
    int radius,
    uint16_t rgb565
)
{
    if (
        radius <= 0 ||
        w <= radius * 2 ||
        h <= radius * 2
    )
    {
        fill_rect(x, y, w, h, rgb565);
        return;
    }

    radius = min(radius, min(w, h) / 2);

    fill_rect(
        x + radius,
        y,
        w - radius * 2,
        h,
        rgb565
    );

    fill_rect(
        x,
        y + radius,
        w,
        h - radius * 2,
        rgb565
    );

    const int rr = radius * radius;

    for (int py = 0; py < radius; ++py)
    {
        const int cy = radius - 1 - py;
        const int dx = static_cast<int>(
            sqrtf(
                static_cast<float>(
                    max(0, rr - cy * cy)
                )
            )
        );

        const int inset = radius - dx;

        fill_rect(
            x + inset,
            y + py,
            w - inset * 2,
            1,
            rgb565
        );

        fill_rect(
            x + inset,
            y + h - 1 - py,
            w - inset * 2,
            1,
            rgb565
        );
    }
}

void draw_round_rect(
    int x,
    int y,
    int w,
    int h,
    int radius,
    uint16_t rgb565
)
{
    radius = max(1, min(radius, min(w, h) / 2));

    draw_hline(
        x + radius,
        y,
        w - radius * 2,
        rgb565
    );

    draw_hline(
        x + radius,
        y + h - 1,
        w - radius * 2,
        rgb565
    );

    fill_rect(
        x,
        y + radius,
        1,
        h - radius * 2,
        rgb565
    );

    fill_rect(
        x + w - 1,
        y + radius,
        1,
        h - radius * 2,
        rgb565
    );

    const int rr = radius * radius;

    for (int py = 0; py < radius; ++py)
    {
        const int cy = radius - 1 - py;
        const int dx = static_cast<int>(
            sqrtf(
                static_cast<float>(
                    max(0, rr - cy * cy)
                )
            )
        );

        const int px = radius - dx;

        draw_pixel(
            x + px,
            y + py,
            rgb565
        );

        draw_pixel(
            x + w - 1 - px,
            y + py,
            rgb565
        );

        draw_pixel(
            x + px,
            y + h - 1 - py,
            rgb565
        );

        draw_pixel(
            x + w - 1 - px,
            y + h - 1 - py,
            rgb565
        );
    }
}

void draw_pixel(int x, int y, uint16_t rgb565)
{
    fill_rect(x, y, 1, 1, rgb565);
}

void push_rgb565(
    int x,
    int y,
    int w,
    int h,
    const uint16_t* pixels
)
{
    if (!g_ready || pixels == nullptr || w <= 0 || h <= 0)
        return;

    // Initial Phase B contract:
    // caller must provide a fully in-bounds rectangle.
    if (x < 0 || y < 0 || x + w > WIDTH || y + h > HEIGHT)
        return;

    arepo::spi_bus::begin_tft_transaction();
    set_address_window(x, y, w, h);

    auto& spi = arepo::spi_bus::instance();

    constexpr size_t PIXELS_PER_BLOCK = 64;
    uint8_t block[PIXELS_PER_BLOCK * 3];

    const uint32_t total = static_cast<uint32_t>(w) * h;
    uint32_t pos = 0;

    while (pos < total)
    {
        const uint32_t n =
            (total - pos) > PIXELS_PER_BLOCK
                ? PIXELS_PER_BLOCK
                : (total - pos);

        for (uint32_t i = 0; i < n; ++i)
        {
            uint8_t r, g, b;
            rgb565_to_666(pixels[pos + i], r, g, b);

            block[i * 3 + 0] = r;
            block[i * 3 + 1] = g;
            block[i * 3 + 2] = b;
        }

        spi.writeBytes(block, n * 3);
        pos += n;
    }

    arepo::spi_bus::end_tft_transaction();
}

void draw_text(
    int x,
    int y,
    const char* text,
    uint16_t fg,
    uint16_t bg,
    uint8_t scale
)
{
    if (!text || scale == 0)
        return;

    int cursor_x = x;

    while (*text)
    {
        draw_char(cursor_x, y, *text, fg, bg, scale);
        cursor_x += 6 * scale;
        ++text;
    }
}

void run_self_test()
{
    if (!g_ready)
        return;

    Serial.println(F("[DISPLAY] Running color self-test..."));

    fill_screen(RED);
    delay(350);

    fill_screen(GREEN);
    delay(350);

    fill_screen(BLUE);
    delay(350);

    fill_screen(BLACK);

    // Border: proves X/Y limits and 480x320 clipping.
    fill_rect(0, 0, WIDTH, 4, WHITE);
    fill_rect(0, HEIGHT - 4, WIDTH, 4, WHITE);
    fill_rect(0, 0, 4, HEIGHT, WHITE);
    fill_rect(WIDTH - 4, 0, 4, HEIGHT, WHITE);

    // Three colored regions to make orientation obvious.
    fill_rect(20, 20, 60, 18, RED);
    fill_rect(82, 20, 60, 18, GREEN);
    fill_rect(144, 20, 60, 18, BLUE);

    draw_text(32, 80,  "AREPO OS",   WHITE, BLACK, 4);
    draw_text(32, 130, "PHASE B",    CYAN,  BLACK, 3);
    draw_text(32, 170, "DISPLAY OK", GREEN, BLACK, 3);

    draw_text(32, 225, "ILI9488 480X320", YELLOW, BLACK, 2);
    draw_text(32, 250, "SPI 12 11 14",    WHITE,  BLACK, 2);

    Serial.println(F("[DISPLAY] Self-test complete."));
}

} // namespace arepo::display
