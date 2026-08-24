#include "arepo_boot.h"

#include <Arduino.h>
#include "ESP.h"
#include "esp_heap_caps.h"

#include "arepo_board.h"
#include "arepo_system_state.h"

namespace
{
constexpr uint32_t EXPECTED_FLASH_BYTES = 16UL * 1024UL * 1024UL;
constexpr size_t EXPECTED_PSRAM_BYTES   = 8UL * 1024UL * 1024UL;
constexpr size_t PSRAM_TEST_BYTES       = 64UL * 1024UL;

void drive_high_without_low_glitch(int pin)
{
    // Start with a weak pull-up while the pin is still an input. Then preload
    // the output latch HIGH before enabling the output driver. Reversing this
    // order can create a short LOW pulse that corrupts an SD cold start.
    pinMode(pin, INPUT_PULLUP);
    digitalWrite(pin, HIGH);
    pinMode(pin, OUTPUT);
    digitalWrite(pin, HIGH);
}

void print_separator()
{
    Serial.println(F("------------------------------------------------------------"));
}

bool validate_target()
{
#if defined(CONFIG_IDF_TARGET_ESP32S3)
    return true;
#else
    return false;
#endif
}

bool init_safe_gpio_state()
{
    arepo::boot::prepare_shared_spi_chip_selects();

    pinMode(arepo::board::TFT_DC, OUTPUT);
    digitalWrite(arepo::board::TFT_DC, HIGH);

    pinMode(arepo::board::TFT_RST, OUTPUT);
    digitalWrite(arepo::board::TFT_RST, HIGH);

    pinMode(arepo::board::TFT_BL, OUTPUT);
    digitalWrite(arepo::board::TFT_BL, LOW);

    pinMode(arepo::board::ENC_CLK, INPUT_PULLUP);
    pinMode(arepo::board::ENC_DT, INPUT_PULLUP);
    pinMode(arepo::board::ENC_SW, INPUT_PULLUP);

    pinMode(arepo::board::JOY_A, INPUT);
    pinMode(arepo::board::JOY_B, INPUT);
    pinMode(arepo::board::JOY_SW, INPUT_PULLUP);

    pinMode(arepo::board::TOUCH_IRQ, INPUT_PULLUP);

    return true;
}

} // namespace

namespace arepo::boot
{

void prepare_shared_spi_chip_selects()
{
    drive_high_without_low_glitch(arepo::board::TFT_CS);
    drive_high_without_low_glitch(arepo::board::TOUCH_CS);
    drive_high_without_low_glitch(arepo::board::SD_CS);
}

} // namespace arepo::boot

namespace
{

bool validate_flash()
{
    auto& state = arepo::system_state();

    state.flash_size_bytes = ESP.getFlashChipSize();

    Serial.print(F("[FLASH] Detectado: "));
    Serial.print(state.flash_size_bytes);
    Serial.print(F(" bytes ("));
    Serial.print(state.flash_size_bytes / (1024.0 * 1024.0), 2);
    Serial.println(F(" MiB)"));

    if (state.flash_size_bytes != EXPECTED_FLASH_BYTES)
    {
        Serial.println(F("[FLASH] AVISO: tamanho diferente de 16 MiB."));
        return false;
    }

    Serial.println(F("[FLASH] OK"));
    return true;
}

bool validate_psram()
{
    if (!psramFound())
    {
        Serial.println(F("[PSRAM] ERRO: PSRAM não detectada."));
        return false;
    }

    const size_t total = ESP.getPsramSize();

    Serial.print(F("[PSRAM] Detectada: "));
    Serial.print(total);
    Serial.print(F(" bytes ("));
    Serial.print(total / (1024.0 * 1024.0), 2);
    Serial.println(F(" MiB)"));

    if (total < EXPECTED_PSRAM_BYTES)
    {
        Serial.println(F("[PSRAM] ERRO: esperado aproximadamente 8 MiB."));
        return false;
    }

    void* test_buffer = heap_caps_malloc(
        PSRAM_TEST_BYTES,
        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT
    );

    if (test_buffer == nullptr)
    {
        Serial.println(F("[PSRAM] ERRO: heap_caps_malloc() falhou."));
        return false;
    }

    volatile uint8_t* p = static_cast<volatile uint8_t*>(test_buffer);
    p[0] = 0xA5;
    p[PSRAM_TEST_BYTES / 2] = 0x5A;
    p[PSRAM_TEST_BYTES - 1] = 0xC3;

    const bool ok =
        p[0] == 0xA5 &&
        p[PSRAM_TEST_BYTES / 2] == 0x5A &&
        p[PSRAM_TEST_BYTES - 1] == 0xC3;

    heap_caps_free(test_buffer);

    if (!ok)
    {
        Serial.println(F("[PSRAM] ERRO: teste de leitura/escrita falhou."));
        return false;
    }

    Serial.println(F("[PSRAM] alocação e acesso: OK"));
    return true;
}

void update_memory_state()
{
    auto& memory = arepo::system_state().memory;

    memory.psram_total_bytes = ESP.getPsramSize();
    memory.psram_free_bytes =
        heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    memory.psram_largest_block_bytes =
        heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);

    memory.internal_free_bytes =
        heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    memory.internal_largest_block_bytes =
        heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}

void print_memory()
{
    const auto& m = arepo::system_state().memory;

    Serial.print(F("[RAM] Internal free: "));
    Serial.println(m.internal_free_bytes);

    Serial.print(F("[RAM] Internal largest block: "));
    Serial.println(m.internal_largest_block_bytes);

    Serial.print(F("[PSRAM] Free: "));
    Serial.println(m.psram_free_bytes);

    Serial.print(F("[PSRAM] Largest block: "));
    Serial.println(m.psram_largest_block_bytes);
}

const __FlashStringHelper* boot_state_text(arepo::BootState state)
{
    switch (state)
    {
        case arepo::BootState::Ready:
            return F("READY");
        case arepo::BootState::Degraded:
            return F("DEGRADED");
        default:
            return F("STARTING");
    }
}

} // namespace

namespace arepo::boot
{

void run()
{
    auto& state = arepo::system_state();

    state.boot_state = BootState::Starting;

    Serial.println();
    print_separator();
    Serial.println(F("AREPO OS"));
    Serial.println(F("Arduino Foundation / Phase B"));
    Serial.println(F("ESP32-S3-WROOM-1-N16R8"));
    print_separator();

    state.board_target_ok = validate_target();

    Serial.print(F("[TARGET] ESP32-S3: "));
    Serial.println(state.board_target_ok ? F("OK") : F("ERRO"));

    state.gpio_ready = init_safe_gpio_state();

    Serial.print(F("[GPIO] Safe state: "));
    Serial.println(state.gpio_ready ? F("OK") : F("ERRO"));

    state.flash_valid = validate_flash();
    state.psram_valid = validate_psram();

    update_memory_state();
    print_memory();

    Serial.println(F("[SD] Não inicializado nesta fase (por projeto)."));

    state.boot_state =
        state.board_target_ok &&
        state.gpio_ready &&
        state.flash_valid &&
        state.psram_valid
            ? BootState::Ready
            : BootState::Degraded;

    print_separator();
    Serial.print(F("AREPO OS FOUNDATION: "));
    Serial.println(boot_state_text(state.boot_state));
    print_separator();
}

} // namespace arepo::boot
