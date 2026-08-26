#include "arepo_boot.h"
#include "arepo_boot_splash.h"
#include "arepo_display.h"
#include "arepo_input.h"
#include "arepo_events.h"
#include "arepo_storage.h"
#include "arepo_images.h"
#include "arepo_wifi.h"
#include "arepo_phone.h"
#include "arepo_hid.h"
#include "arepo_music.h"
#include "arepo_files.h"
#include "arepo_clock.h"
#include "arepo_ir.h"
#include "arepo_app_state.h"
#include "arepo_ui.h"
#include "arepo_system_state.h"
#include "arepo_hardware.h"
#include "arepo_sound.h"

void setup()
{
    // This must precede Serial.begin(), delays and every SPI clock. A card
    // already inserted at power-on must never observe a LOW/undefined CS.
    arepo::boot::prepare_shared_spi_chip_selects();

    Serial.begin(115200);
    delay(250);

    arepo::boot::run();

    if (!arepo::display::begin())
    {
        Serial.println("[AREPO] DISPLAY INIT FAILED");
        return;
    }

    // R5.6: mount the card before the splash performs hundreds of shared-SPI
    // display transactions. This restores the proven R5.2 bus order: after
    // display controller initialization, SD is the next SPI service.
    // Do not draw anything between display::begin() and storage::begin().
    arepo::storage::begin();
    const bool sd_ready_at_boot = arepo::storage::ready();

    // The boot UI is safe now because the SD has already entered SPI mode.
    arepo::boot_splash::begin();

    if (!arepo::input::begin())
    {
        Serial.println("[AREPO] INPUT INIT FAILED");
        arepo::boot_splash::progress(12, "FALHA NOS CONTROLES", false);
        return;
    }
    arepo::boot_splash::progress(15, "CONTROLES");

    arepo::events::begin();
    arepo::boot_splash::progress(20, "EVENTOS");

    // GPIO39/40 form the dedicated I2C bus. DS3231 is the primary offline
    // clock and BMP280 is degraded-safe: neither may block the Arepo boot.
    arepo::hardware::begin();
    arepo::boot_splash::progress(27, "RTC E SENSORES");

    arepo::sound::begin();
    arepo::boot_splash::progress(30, "SONS DO SISTEMA");

    // Report the real result obtained before the splash touched the bus.
    arepo::boot_splash::progress(
        36,
        sd_ready_at_boot ? "CARTAO SD" : "SD INDISPONIVEL",
        sd_ready_at_boot
    );

    // Remaining degraded-safe services.
    arepo::images::begin();
    arepo::boot_splash::progress(47, "IMAGENS E ICONES");

    // Connectivity services are cooperative: no additional Arepo task.
    arepo::wifi_service::begin();
    arepo::boot_splash::progress(57, "SERVICO WI-FI");
    arepo::phone::begin();
    arepo::boot_splash::progress(65, "CONEXAO COM TELEFONE");
    arepo::hid::begin();
    arepo::boot_splash::progress(71, "TECLADO E MOUSE");
    arepo::music::begin();
    arepo::boot_splash::progress(78, "MUSICA");
    arepo::files::begin();
    arepo::boot_splash::progress(84, "ARQUIVOS");

    arepo::clock_app::begin();
    arepo::boot_splash::progress(90, "RELOGIO");
    arepo::ir::begin();
    arepo::boot_splash::progress(94, "INFRAVERMELHO");

    arepo::app::begin();
    arepo::boot_splash::progress(97, "SISTEMA");
    arepo::ui::begin();
    arepo::boot_splash::progress(99, "INTERFACE");
    arepo::boot_splash::finish();

    arepo::sound::startup();

    Serial.println("[AREPO] R5.15 ESTABILIZACAO READY");
}

void loop()
{
    arepo::input::update();

    arepo::events::capture_input(
        arepo::input::state()
    );

    // Service layer. None of these functions draws directly to TFT.
    arepo::storage::update(!arepo::files::state().share_uploading);
    arepo::images::update();
    arepo::wifi_service::update();
    arepo::hardware::update(
        arepo::wifi_service::time_synchronized()
    );
    arepo::phone::update();
    arepo::hid::update();
    arepo::music::update();
    arepo::files::update();
    arepo::clock_app::update();
    arepo::sound::update();
    arepo::ir::update();

    // Lightweight 5 s memory sampling; no drawing and no blocking work.
    arepo::update_memory_metrics();

    arepo::app::update_runtime();

    arepo::events::Event event;

    while (arepo::events::pop(event))
    {
        arepo::app::handle_event(event);
    }

    arepo::ui::update();

    delay(2);
}
