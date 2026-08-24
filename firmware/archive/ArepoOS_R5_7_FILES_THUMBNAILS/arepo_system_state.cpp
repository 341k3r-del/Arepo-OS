#include "arepo_system_state.h"

#include <Arduino.h>
#include <esp_heap_caps.h>

namespace arepo
{

SystemState& system_state()
{
    static SystemState state;
    return state;
}

void update_memory_metrics()
{
    static uint32_t last_sample_ms = 0;
    static uint32_t last_log_ms = 0;

    const uint32_t now =
        millis();

    if (
        last_sample_ms != 0 &&
        now - last_sample_ms <
            5000UL
    )
    {
        return;
    }

    last_sample_ms = now;

    auto& m =
        system_state().memory;

    m.psram_total_bytes =
        ESP.getPsramSize();

    m.psram_free_bytes =
        heap_caps_get_free_size(
            MALLOC_CAP_SPIRAM |
            MALLOC_CAP_8BIT
        );

    m.psram_largest_block_bytes =
        heap_caps_get_largest_free_block(
            MALLOC_CAP_SPIRAM |
            MALLOC_CAP_8BIT
        );

    m.internal_free_bytes =
        heap_caps_get_free_size(
            MALLOC_CAP_INTERNAL |
            MALLOC_CAP_8BIT
        );

    m.internal_largest_block_bytes =
        heap_caps_get_largest_free_block(
            MALLOC_CAP_INTERNAL |
            MALLOC_CAP_8BIT
        );

    if (
        m.psram_min_free_bytes == 0 ||
        m.psram_free_bytes <
            m.psram_min_free_bytes
    )
    {
        m.psram_min_free_bytes =
            m.psram_free_bytes;
    }

    if (
        m.internal_min_free_bytes == 0 ||
        m.internal_free_bytes <
            m.internal_min_free_bytes
    )
    {
        m.internal_min_free_bytes =
            m.internal_free_bytes;
    }

    if (
        last_log_ms == 0 ||
        now - last_log_ms >=
            60000UL
    )
    {
        last_log_ms = now;

        Serial.printf(
            "[MEM] heap=%u min=%u largest=%u | psram=%u min=%u largest=%u\n",
            static_cast<unsigned>(
                m.internal_free_bytes
            ),
            static_cast<unsigned>(
                m.internal_min_free_bytes
            ),
            static_cast<unsigned>(
                m.internal_largest_block_bytes
            ),
            static_cast<unsigned>(
                m.psram_free_bytes
            ),
            static_cast<unsigned>(
                m.psram_min_free_bytes
            ),
            static_cast<unsigned>(
                m.psram_largest_block_bytes
            )
        );
    }
}

} // namespace arepo
