#include "arepo_hardware.h"

#include <Wire.h>
#include <Preferences.h>
#include <math.h>
#include <sys/time.h>
#include <time.h>

#include "arepo_board.h"

namespace
{

constexpr uint8_t DS3231_ADDRESS = 0x68;
constexpr uint8_t BMP_ADDRESS_A = 0x76;
constexpr uint8_t BMP_ADDRESS_B = 0x77;

constexpr uint32_t SENSOR_INTERVAL_MS = 1000UL;
constexpr uint32_t RTC_REFRESH_INTERVAL_MS = 60000UL;
constexpr uint32_t RTC_NTP_REWRITE_INTERVAL_MS = 21600000UL;
constexpr uint32_t CALIBRATION_SAVE_DELAY_MS = 1500UL;

arepo::hardware::State g_state;
Preferences calibration_preferences;

bool previous_ntp_synchronized = false;
bool calibration_dirty = false;
uint32_t last_calibration_change_ms = 0;
uint32_t last_rtc_refresh_ms = 0;

float altitude_from_pressure(float pressure_hpa, float sea_level_hpa)
{
    if (pressure_hpa <= 0.0f || sea_level_hpa <= 0.0f)
        return 0.0f;

    return 44330.0f *
        (1.0f - powf(pressure_hpa / sea_level_hpa, 0.19029495f));
}

struct BmpCalibration
{
    uint16_t t1 = 0;
    int16_t t2 = 0;
    int16_t t3 = 0;
    uint16_t p1 = 0;
    int16_t p2 = 0;
    int16_t p3 = 0;
    int16_t p4 = 0;
    int16_t p5 = 0;
    int16_t p6 = 0;
    int16_t p7 = 0;
    int16_t p8 = 0;
    int16_t p9 = 0;
};

BmpCalibration bmp_cal;
int32_t bmp_t_fine = 0;

uint8_t bcd_to_decimal(uint8_t value)
{
    return static_cast<uint8_t>(
        (value >> 4) * 10 +
        (value & 0x0F)
    );
}

uint8_t decimal_to_bcd(uint8_t value)
{
    return static_cast<uint8_t>(
        ((value / 10) << 4) |
        (value % 10)
    );
}

bool device_present(uint8_t address)
{
    Wire.beginTransmission(address);
    return Wire.endTransmission() == 0;
}

bool read_registers(
    uint8_t address,
    uint8_t first_register,
    uint8_t* destination,
    size_t count
)
{
    Wire.beginTransmission(address);
    Wire.write(first_register);

    if (Wire.endTransmission(false) != 0)
        return false;

    const size_t received = Wire.requestFrom(
        static_cast<int>(address),
        static_cast<int>(count)
    );

    if (received != count)
    {
        while (Wire.available())
            Wire.read();

        return false;
    }

    for (size_t i = 0; i < count; ++i)
        destination[i] = Wire.read();

    return true;
}

bool write_register(
    uint8_t address,
    uint8_t target_register,
    uint8_t value
)
{
    Wire.beginTransmission(address);
    Wire.write(target_register);
    Wire.write(value);
    return Wire.endTransmission() == 0;
}

uint16_t unsigned_le(const uint8_t* data)
{
    return static_cast<uint16_t>(
        static_cast<uint16_t>(data[0]) |
        (static_cast<uint16_t>(data[1]) << 8)
    );
}

int16_t signed_le(const uint8_t* data)
{
    return static_cast<int16_t>(unsigned_le(data));
}

bool valid_calendar(const tm& info)
{
    const int year = info.tm_year + 1900;

    return
        year >= 2024 &&
        year <= 2099 &&
        info.tm_mon >= 0 &&
        info.tm_mon <= 11 &&
        info.tm_mday >= 1 &&
        info.tm_mday <= 31 &&
        info.tm_hour >= 0 &&
        info.tm_hour <= 23 &&
        info.tm_min >= 0 &&
        info.tm_min <= 59 &&
        info.tm_sec >= 0 &&
        info.tm_sec <= 59;
}

bool read_ds3231(tm& info, bool& oscillator_stopped)
{
    uint8_t raw[7];
    uint8_t status = 0;

    if (
        !read_registers(
            DS3231_ADDRESS,
            0x00,
            raw,
            sizeof(raw)
        ) ||
        !read_registers(
            DS3231_ADDRESS,
            0x0F,
            &status,
            1
        )
    )
    {
        return false;
    }

    memset(&info, 0, sizeof(info));

    info.tm_sec = bcd_to_decimal(raw[0] & 0x7F);
    info.tm_min = bcd_to_decimal(raw[1] & 0x7F);

    if (raw[2] & 0x40)
    {
        int hour = bcd_to_decimal(raw[2] & 0x1F);
        const bool pm = (raw[2] & 0x20) != 0;

        if (hour == 12)
            hour = 0;

        info.tm_hour = hour + (pm ? 12 : 0);
    }
    else
    {
        info.tm_hour = bcd_to_decimal(raw[2] & 0x3F);
    }

    info.tm_mday = bcd_to_decimal(raw[4] & 0x3F);
    info.tm_mon = bcd_to_decimal(raw[5] & 0x1F) - 1;

    const int century = (raw[5] & 0x80) ? 100 : 0;
    info.tm_year = 100 + century + bcd_to_decimal(raw[6]);
    info.tm_isdst = -1;

    oscillator_stopped = (status & 0x80) != 0;

    return valid_calendar(info);
}

bool write_ds3231_from_system()
{
    const time_t now = time(nullptr);

    if (now < 1700000000)
        return false;

    tm info;
    localtime_r(&now, &info);

    if (!valid_calendar(info))
        return false;

    Wire.beginTransmission(DS3231_ADDRESS);
    Wire.write(0x00);
    Wire.write(decimal_to_bcd(info.tm_sec));
    Wire.write(decimal_to_bcd(info.tm_min));
    Wire.write(decimal_to_bcd(info.tm_hour));
    Wire.write(decimal_to_bcd(
        static_cast<uint8_t>(info.tm_wday + 1)
    ));
    Wire.write(decimal_to_bcd(info.tm_mday));
    Wire.write(decimal_to_bcd(
        static_cast<uint8_t>(info.tm_mon + 1)
    ));
    Wire.write(decimal_to_bcd(
        static_cast<uint8_t>(
            (info.tm_year + 1900) - 2000
        )
    ));

    if (Wire.endTransmission() != 0)
        return false;

    uint8_t status = 0;

    if (
        read_registers(
            DS3231_ADDRESS,
            0x0F,
            &status,
            1
        )
    )
    {
        write_register(
            DS3231_ADDRESS,
            0x0F,
            status & static_cast<uint8_t>(~0x80)
        );
    }

    g_state.rtc_valid = true;
    g_state.rtc_lost_power = false;
    g_state.rtc_checked_by_ntp = true;
    g_state.last_rtc_write_ms = millis();
    g_state.clock_source = "NTP + RTC";
    g_state.rtc_status = "CHECKED BY NTP";
    ++g_state.generation;

    Serial.println("[RTC] DS3231 updated from confirmed NTP time.");
    return true;
}

bool load_system_clock_from_rtc()
{
    tm info;
    bool oscillator_stopped = false;

    if (!read_ds3231(info, oscillator_stopped))
    {
        g_state.rtc_valid = false;
        g_state.rtc_status = "READ ERROR";
        return false;
    }

    g_state.rtc_lost_power = oscillator_stopped;

    if (oscillator_stopped)
    {
        g_state.rtc_valid = false;
        g_state.clock_source = "WAIT NTP";
        g_state.rtc_status = "POWER LOST";
        return false;
    }

    const time_t rtc_epoch = mktime(&info);

    if (rtc_epoch < 1700000000)
    {
        g_state.rtc_valid = false;
        g_state.rtc_status = "INVALID DATE";
        return false;
    }

    timeval value;
    value.tv_sec = rtc_epoch;
    value.tv_usec = 0;
    settimeofday(&value, nullptr);

    g_state.rtc_valid = true;
    g_state.system_loaded_from_rtc = true;
    g_state.clock_source = "DS3231";
    g_state.rtc_status = "READY";

    Serial.println("[RTC] System clock loaded from DS3231.");
    return true;
}

bool read_bmp_calibration()
{
    uint8_t raw[24];

    if (
        !read_registers(
            g_state.bmp_address,
            0x88,
            raw,
            sizeof(raw)
        )
    )
    {
        return false;
    }

    bmp_cal.t1 = unsigned_le(raw + 0);
    bmp_cal.t2 = signed_le(raw + 2);
    bmp_cal.t3 = signed_le(raw + 4);
    bmp_cal.p1 = unsigned_le(raw + 6);
    bmp_cal.p2 = signed_le(raw + 8);
    bmp_cal.p3 = signed_le(raw + 10);
    bmp_cal.p4 = signed_le(raw + 12);
    bmp_cal.p5 = signed_le(raw + 14);
    bmp_cal.p6 = signed_le(raw + 16);
    bmp_cal.p7 = signed_le(raw + 18);
    bmp_cal.p8 = signed_le(raw + 20);
    bmp_cal.p9 = signed_le(raw + 22);

    return bmp_cal.t1 != 0 && bmp_cal.p1 != 0;
}

int32_t compensate_temperature(int32_t adc_temperature)
{
    const int32_t var1 =
        (((adc_temperature >> 3) -
          (static_cast<int32_t>(bmp_cal.t1) << 1)) *
         static_cast<int32_t>(bmp_cal.t2)) >> 11;

    const int32_t delta =
        (adc_temperature >> 4) -
        static_cast<int32_t>(bmp_cal.t1);

    const int32_t var2 =
        (((delta * delta) >> 12) *
         static_cast<int32_t>(bmp_cal.t3)) >> 14;

    bmp_t_fine = var1 + var2;

    return (bmp_t_fine * 5 + 128) >> 8;
}

uint32_t compensate_pressure(int32_t adc_pressure)
{
    int64_t var1 =
        static_cast<int64_t>(bmp_t_fine) - 128000;

    int64_t var2 = var1 * var1 * bmp_cal.p6;
    var2 += (var1 * bmp_cal.p5) << 17;
    var2 += static_cast<int64_t>(bmp_cal.p4) << 35;

    var1 =
        ((var1 * var1 * bmp_cal.p3) >> 8) +
        ((var1 * bmp_cal.p2) << 12);

    var1 =
        (((static_cast<int64_t>(1) << 47) + var1) *
         bmp_cal.p1) >> 33;

    if (var1 == 0)
        return 0;

    int64_t pressure = 1048576 - adc_pressure;
    pressure =
        (((pressure << 31) - var2) * 3125) /
        var1;

    var1 =
        (static_cast<int64_t>(bmp_cal.p9) *
         (pressure >> 13) *
         (pressure >> 13)) >> 25;

    var2 =
        (static_cast<int64_t>(bmp_cal.p8) * pressure) >> 19;

    pressure =
        ((pressure + var1 + var2) >> 8) +
        (static_cast<int64_t>(bmp_cal.p7) << 4);

    return static_cast<uint32_t>(pressure >> 8);
}

bool read_bmp_measurement()
{
    uint8_t raw[6];

    if (
        !read_registers(
            g_state.bmp_address,
            0xF7,
            raw,
            sizeof(raw)
        )
    )
    {
        return false;
    }

    const int32_t adc_pressure =
        (static_cast<int32_t>(raw[0]) << 12) |
        (static_cast<int32_t>(raw[1]) << 4) |
        (raw[2] >> 4);

    const int32_t adc_temperature =
        (static_cast<int32_t>(raw[3]) << 12) |
        (static_cast<int32_t>(raw[4]) << 4) |
        (raw[5] >> 4);

    if (
        adc_pressure == 0x80000 ||
        adc_temperature == 0x80000
    )
    {
        return false;
    }

    const int32_t temperature_x100 =
        compensate_temperature(adc_temperature);

    const uint32_t pressure_pa =
        compensate_pressure(adc_pressure);

    if (
        temperature_x100 < -4000 ||
        temperature_x100 > 8500 ||
        pressure_pa < 30000 ||
        pressure_pa > 110000
    )
    {
        return false;
    }

    const float new_temperature =
        static_cast<float>(temperature_x100) / 100.0f;
    const float new_pressure =
        static_cast<float>(pressure_pa) / 100.0f;
    const float new_altitude = altitude_from_pressure(
        new_pressure,
        g_state.sea_level_hpa
    );

    const bool visible_change =
        !g_state.bmp_valid ||
        lroundf(g_state.temperature_c * 10.0f) !=
            lroundf(new_temperature * 10.0f) ||
        lroundf(g_state.pressure_hpa * 10.0f) !=
            lroundf(new_pressure * 10.0f) ||
        lroundf(g_state.altitude_m) != lroundf(new_altitude);

    g_state.temperature_c = new_temperature;
    g_state.pressure_hpa = new_pressure;
    g_state.altitude_m = new_altitude;
    g_state.bmp_valid = true;
    g_state.bmp_status = "READY";
    g_state.last_sensor_read_ms = millis();

    if (visible_change)
        ++g_state.generation;

    return true;
}

void begin_bmp()
{
    if (device_present(BMP_ADDRESS_A))
        g_state.bmp_address = BMP_ADDRESS_A;
    else if (device_present(BMP_ADDRESS_B))
        g_state.bmp_address = BMP_ADDRESS_B;
    else
    {
        g_state.bmp_status = "NOT FOUND";
        return;
    }

    uint8_t chip_id = 0;

    if (
        !read_registers(
            g_state.bmp_address,
            0xD0,
            &chip_id,
            1
        )
    )
    {
        g_state.bmp_status = "ID ERROR";
        return;
    }

    g_state.bmp_chip_id = chip_id;

    // BMP280 = 0x58; BME280 = 0x60. The BME280 is accepted here for
    // temperature and pressure only.
    if (chip_id != 0x58 && chip_id != 0x60)
    {
        g_state.bmp_status = "UNSUPPORTED";
        return;
    }

    g_state.bmp_present = true;

    if (!read_bmp_calibration())
    {
        g_state.bmp_status = "CAL ERROR";
        return;
    }

    // 1 s standby, IIR x4; temperature x2, pressure x4, normal mode.
    write_register(g_state.bmp_address, 0xF5, 0xA8);
    write_register(g_state.bmp_address, 0xF4, 0x4F);

    delay(20);

    if (!read_bmp_measurement())
        g_state.bmp_status = "READ ERROR";
}

} // namespace

namespace arepo::hardware
{

void begin()
{
    g_state = State{};

    calibration_preferences.begin("arepo_env", false);
    g_state.sea_level_hpa = constrain(
        calibration_preferences.getFloat("sea_hpa", 1013.25f),
        800.0f,
        1100.0f
    );

    setenv("TZ", "BRT3", 1);
    tzset();

    g_state.i2c_ready = Wire.begin(
        arepo::board::I2C_SDA,
        arepo::board::I2C_SCL,
        100000UL
    );

    Wire.setTimeOut(50);

    if (!g_state.i2c_ready)
    {
        g_state.rtc_status = "I2C FAILED";
        g_state.bmp_status = "I2C FAILED";
        Serial.println("[HW] I2C initialization failed.");
        return;
    }

    g_state.rtc_present = device_present(DS3231_ADDRESS);

    if (g_state.rtc_present)
        load_system_clock_from_rtc();
    else
    {
        g_state.rtc_status = "NOT FOUND";
        g_state.clock_source = "WAIT NTP";
    }

    begin_bmp();
    ++g_state.generation;

    Serial.printf(
        "[HW] RTC=%s BMP=%s SDA=%d SCL=%d\n",
        g_state.rtc_status.c_str(),
        g_state.bmp_status.c_str(),
        arepo::board::I2C_SDA,
        arepo::board::I2C_SCL
    );
}

void update(bool ntp_synchronized)
{
    const uint32_t now_ms = millis();

    if (
        calibration_dirty &&
        now_ms - last_calibration_change_ms >= CALIBRATION_SAVE_DELAY_MS
    )
    {
        calibration_preferences.putFloat("sea_hpa", g_state.sea_level_hpa);
        calibration_dirty = false;
    }

    if (
        g_state.bmp_present &&
        now_ms - g_state.last_sensor_read_ms >=
            SENSOR_INTERVAL_MS
    )
    {
        if (!read_bmp_measurement())
        {
            if (g_state.bmp_valid)
                ++g_state.generation;

            g_state.bmp_valid = false;
            g_state.bmp_status = "READ ERROR";
            g_state.last_sensor_read_ms = now_ms;
        }
    }

    const bool ntp_edge =
        ntp_synchronized &&
        !previous_ntp_synchronized;

    const bool periodic_ntp_rewrite =
        ntp_synchronized &&
        g_state.rtc_present &&
        now_ms - g_state.last_rtc_write_ms >=
            RTC_NTP_REWRITE_INTERVAL_MS;

    if (
        g_state.rtc_present &&
        (ntp_edge || periodic_ntp_rewrite)
    )
    {
        write_ds3231_from_system();
    }

    previous_ntp_synchronized = ntp_synchronized;

    if (
        g_state.rtc_present &&
        now_ms - last_rtc_refresh_ms >=
            RTC_REFRESH_INTERVAL_MS
    )
    {
        last_rtc_refresh_ms = now_ms;
        read_rtc_now();
    }
}

const State& state()
{
    return g_state;
}

void adjust_sea_level_hpa(float delta_hpa)
{
    const float next = constrain(
        g_state.sea_level_hpa + delta_hpa,
        800.0f,
        1100.0f
    );

    if (fabsf(next - g_state.sea_level_hpa) < 0.01f)
        return;

    g_state.sea_level_hpa = next;
    if (g_state.bmp_valid)
        g_state.altitude_m = altitude_from_pressure(
            g_state.pressure_hpa,
            g_state.sea_level_hpa
        );

    calibration_dirty = true;
    last_calibration_change_ms = millis();
    ++g_state.generation;
}

void reset_sea_level_hpa()
{
    const float delta = 1013.25f - g_state.sea_level_hpa;
    adjust_sea_level_hpa(delta);
}

bool read_rtc_now()
{
    if (!g_state.rtc_present)
        return false;

    tm info;
    bool oscillator_stopped = false;
    const bool ok = read_ds3231(info, oscillator_stopped);

    const bool valid = ok && !oscillator_stopped;

    if (
        g_state.rtc_valid != valid ||
        g_state.rtc_lost_power != oscillator_stopped
    )
    {
        ++g_state.generation;
    }

    g_state.rtc_valid = valid;
    g_state.rtc_lost_power = oscillator_stopped;

    if (!ok)
        g_state.rtc_status = "READ ERROR";
    else if (oscillator_stopped)
        g_state.rtc_status = "POWER LOST";
    else if (g_state.rtc_checked_by_ntp)
        g_state.rtc_status = "CHECKED BY NTP";
    else
        g_state.rtc_status = "READY";

    return valid;
}

} // namespace arepo::hardware
