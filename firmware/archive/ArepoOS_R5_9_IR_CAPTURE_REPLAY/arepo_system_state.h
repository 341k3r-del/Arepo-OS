#pragma once

#include <Arduino.h>
#include <stddef.h>
#include <stdint.h>

namespace arepo
{

enum class BootState : uint8_t
{
    Starting = 0,
    Ready,
    Degraded
};

struct MemoryState
{
    size_t psram_total_bytes = 0;
    size_t psram_free_bytes = 0;
    size_t psram_largest_block_bytes = 0;
    size_t psram_min_free_bytes = 0;

    size_t internal_free_bytes = 0;
    size_t internal_largest_block_bytes = 0;
    size_t internal_min_free_bytes = 0;
};

struct SystemState
{
    BootState boot_state = BootState::Starting;

    bool board_target_ok = false;
    bool gpio_ready = false;
    bool flash_valid = false;
    bool psram_valid = false;
    bool display_ready = false;

    uint32_t flash_size_bytes = 0;

    MemoryState memory;
};

SystemState& system_state();

// Cooperative telemetry; samples every 5 s and logs every 60 s.
void update_memory_metrics();

} // namespace arepo
