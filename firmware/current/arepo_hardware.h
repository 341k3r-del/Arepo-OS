#pragma once

#include <Arduino.h>
#include <stdint.h>

namespace arepo::hardware
{

enum class EnvironmentReferenceMode : uint8_t
{
    StandardIsa = 0,
    LocalZero,
    KnownAltitude
};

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
    float known_altitude_m = 0.0f;

    EnvironmentReferenceMode reference_mode =
        EnvironmentReferenceMode::StandardIsa;

    float variation_now_m = 0.0f;
    float variation_min_m = 0.0f;
    float variation_max_m = 0.0f;
    uint8_t history_minutes = 0;
    bool history_window_ready = false;
    bool history_log_attempted = false;
    bool history_log_ok = false;

    uint32_t generation = 0;
    uint32_t last_sensor_read_ms = 0;
    uint32_t last_rtc_write_ms = 0;
    uint32_t i2c_errors = 0;
    uint32_t bmp_read_errors = 0;
    uint32_t rtc_read_errors = 0;
    uint32_t recoveries = 0;
    uint32_t last_bmp_ok_ms = 0;
    uint32_t last_rtc_ok_ms = 0;

    String clock_source = "WAIT";
    String rtc_status = "NOT CHECKED";
    String bmp_status = "NOT CHECKED";
};

void begin();
void update(bool ntp_synchronized);

const State& state();

bool calibrate_sea_level_here();
bool apply_environment_reference(
    EnvironmentReferenceMode mode,
    float known_altitude_m = 0.0f
);

const char* environment_reference_mode_text(
    EnvironmentReferenceMode mode
);

// Used by the RTC status screen for a manual check without changing time.
bool read_rtc_now();

} // namespace arepo::hardware
