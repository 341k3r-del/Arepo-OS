#pragma once

namespace arepo::boot
{
// Must be the first firmware action after reset. It prevents the shared-SPI
// chip-select lines from pulsing low while the microSD is powering up.
void prepare_shared_spi_chip_selects();
void run();
}
