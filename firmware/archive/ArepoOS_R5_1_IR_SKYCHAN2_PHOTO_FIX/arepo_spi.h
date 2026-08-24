#pragma once

#include <Arduino.h>
#include <SPI.h>

namespace arepo::spi_bus
{

bool begin();
SPIClass& instance();

void begin_tft_transaction();
void end_tft_transaction();

} // namespace arepo::spi_bus
