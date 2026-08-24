#include "arepo_boot.h"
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

void setup()
{
    Serial.begin(115200);
    delay(250);

    arepo::boot::run();

    if (!arepo::display::begin())
    {
        Serial.println("[AREPO] DISPLAY INIT FAILED");
        return;
    }

    if (!arepo::input::begin())
    {
        Serial.println("[AREPO] INPUT INIT FAILED");
        return;
    }

    arepo::events::begin();

    // Degraded-safe services.
    arepo::storage::begin();
    arepo::images::begin();

    // Connectivity services are cooperative: no additional Arepo task.
    arepo::wifi_service::begin();
    arepo::phone::begin();
    arepo::hid::begin();
    arepo::music::begin();
    arepo::files::begin();

    arepo::clock_app::begin();
    arepo::ir::begin();

    arepo::app::begin();
    arepo::ui::begin();

    Serial.println("[AREPO] R5.1 IR SKYCHAN2 FIX1 READY");
}

void loop()
{
    arepo::input::update();

    arepo::events::capture_input(
        arepo::input::state()
    );

    // Service layer. None of these functions draws directly to TFT.
    arepo::images::update();
    arepo::wifi_service::update();
    arepo::phone::update();
    arepo::hid::update();
    arepo::music::update();
    arepo::files::update();
    arepo::clock_app::update();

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
