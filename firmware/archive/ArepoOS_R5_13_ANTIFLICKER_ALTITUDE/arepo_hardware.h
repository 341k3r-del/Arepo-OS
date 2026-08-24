#pragma once

#include <Arduino.h>
#include <stdint.h>

namespace arepo::hardware
{

struct State
{
    bool i2c_ready = false;

    bool rtc_present = false;
    bool rtc_valid = false;
    bool rtc_lost_power = false;
    bool system_loaded_from_rtc = false;
    bool rtc_checked_by_ntp = false;

    bool bmp_present = false;
    bool bmp_valid = false;
    uint8_t bmp_address = 0;
    uint8_t bmp_chip_id = 0;

    float temperature_c = 0.0f;
    float pressure_hpa = 0.0f;
    float sea_level_hpa = 1013.25f;
    float altitude_m = 0.0f;

    uint32_t generation = 0;
    uint32_t last_sensor_read_ms = 0;
    uint32_t last_rtc_write_ms = 0;

    String clock_source = "WAIT";
    String rtc_status = "NOT CHECKED";
    String bmp_status = "NOT CHECKED";
};

void begin();
void update(bool ntp_synchronized);

const State& state();

void adjust_sea_level_hpa(float delta_hpa);
void reset_sea_level_hpa();

// Used by the RTC status screen for a manual check without changing time.
bool read_rtc_now();

} // namespace arepo::hardware
