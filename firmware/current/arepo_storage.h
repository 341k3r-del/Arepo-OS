#pragma once

#include <Arduino.h>
#include <stdint.h>

namespace arepo::storage
{

enum class Status : uint8_t
{
    NotChecked = 0,
    NoCard,
    MountFailed,
    Mounted,
    ReadWriteFailed,
    Ready
};

struct State
{
    Status status = Status::NotChecked;

    bool mounted = false;
    bool read_write_ok = false;
    bool structure_ready = false;

    uint8_t card_type = 0;

    uint64_t card_size_bytes = 0;
    uint64_t total_bytes = 0;
    uint64_t used_bytes = 0;

    uint32_t mount_attempts = 0;
    uint32_t mount_failures = 0;
    uint32_t runtime_failures = 0;
    uint32_t recoveries = 0;
    uint32_t write_failures = 0;
    uint32_t last_ok_ms = 0;
    uint32_t last_check_ms = 0;
    uint32_t next_retry_ms = 0;

    char last_result[40] = "NOT CHECKED";
};

void begin();

// Periodic health check and automatic remount. Pass false during file uploads.
void update(bool bus_idle = true);

// Safe explicit retry after card insertion/removal.
bool retest();

void close();

const State& state();

bool ready();

// Appends one compact five-minute climate summary. The folder is created
// lazily, so the firmware also remains fully operational without an SD card.
bool append_climate_history(
    const char* date_key,
    const char* csv_line
);

// Lightweight all-day reminders stored as one tiny file per date.
bool calendar_event_exists(int year, int month, int day);
bool toggle_calendar_event(int year, int month, int day);

const char* status_text();
const char* card_type_text();

} // namespace arepo::storage
