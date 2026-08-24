#pragma once

#include <Arduino.h>

namespace arepo::board
{
// ============================================================
// HARDWARE DEFINITIVO — ESP32-S3 DevKitC-1 / WROOM-1-N16R8
// ============================================================

// SPI compartilhado
constexpr int SPI_SCK  = 12;
constexpr int SPI_MOSI = 11;
constexpr int SPI_MISO = 14;

// ILI9488
constexpr int TFT_CS  = 10;
constexpr int TFT_DC  = 9;
constexpr int TFT_RST = 8;
constexpr int TFT_BL  = 13;

// Touch resistivo
constexpr int TOUCH_CS  = 15;
constexpr int TOUCH_IRQ = 7;

// microSD
constexpr int SD_CS = 21;

// Joystick
constexpr int JOY_A  = 4;
constexpr int JOY_B  = 5;
constexpr int JOY_SW = 6;

// IR transmitter — validated hardware
constexpr int IR_TX = 1;

// IR receiver module — signal pin validated by project wiring
constexpr int IR_RX = 2;

// New R5.12 peripherals — physically installed wiring
constexpr int PIEZO = 38;
constexpr int I2C_SDA = 39;
constexpr int I2C_SCL = 40;

// Encoder KY-040
constexpr int ENC_CLK = 16;
constexpr int ENC_DT  = 17;
constexpr int ENC_SW  = 18;

static_assert(TFT_CS != TOUCH_CS, "TFT_CS e TOUCH_CS não podem ser iguais.");
static_assert(TFT_CS != SD_CS, "TFT_CS e SD_CS não podem ser iguais.");
static_assert(TOUCH_CS != SD_CS, "TOUCH_CS e SD_CS não podem ser iguais.");
static_assert(PIEZO != I2C_SDA, "PIEZO e I2C_SDA não podem ser iguais.");
static_assert(PIEZO != I2C_SCL, "PIEZO e I2C_SCL não podem ser iguais.");
static_assert(I2C_SDA != I2C_SCL, "I2C_SDA e I2C_SCL não podem ser iguais.");

} // namespace arepo::board
