#pragma once

#include <Arduino.h>
#include <stdint.h>

namespace arepo::display
{

constexpr int WIDTH  = 480;
constexpr int HEIGHT = 320;

constexpr uint16_t BLACK   = 0x0000;
constexpr uint16_t WHITE   = 0xFFFF;
constexpr uint16_t RED     = 0xF800;
constexpr uint16_t GREEN   = 0x07E0;
constexpr uint16_t BLUE    = 0x001F;
constexpr uint16_t CYAN    = 0x07FF;
constexpr uint16_t YELLOW  = 0xFFE0;
constexpr uint16_t MAGENTA = 0xF81F;

bool begin();
bool is_ready();

void set_backlight(bool enabled);

void fill_screen(uint16_t rgb565);
void fill_rect(int x, int y, int w, int h, uint16_t rgb565);
void fill_round_rect(int x, int y, int w, int h, int radius, uint16_t rgb565);
void draw_round_rect(int x, int y, int w, int h, int radius, uint16_t rgb565);
void draw_hline(int x, int y, int w, uint16_t rgb565);
void draw_pixel(int x, int y, uint16_t rgb565);

void push_rgb565(
    int x,
    int y,
    int w,
    int h,
    const uint16_t* pixels
);

void draw_text(
    int x,
    int y,
    const char* text,
    uint16_t fg,
    uint16_t bg,
    uint8_t scale = 2
);

void run_self_test();

} // namespace arepo::display
