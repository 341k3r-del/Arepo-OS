#include "arepo_spi.h"

#include "arepo_board.h"

namespace
{
SPIClass g_spi(FSPI);

// Conservative bring-up speed.
// We can benchmark and raise this later after display stability is proven.
constexpr uint32_t TFT_SPI_HZ = 27000000;
}

namespace arepo::spi_bus
{

bool begin()
{
    // Ensure every device on the shared bus is deselected BEFORE enabling SPI.
    digitalWrite(arepo::board::TFT_CS, HIGH);
    digitalWrite(arepo::board::TOUCH_CS, HIGH);
    digitalWrite(arepo::board::SD_CS, HIGH);

    pinMode(arepo::board::TFT_CS, OUTPUT);
    pinMode(arepo::board::TOUCH_CS, OUTPUT);
    pinMode(arepo::board::SD_CS, OUTPUT);

    digitalWrite(arepo::board::TFT_CS, HIGH);
    digitalWrite(arepo::board::TOUCH_CS, HIGH);
    digitalWrite(arepo::board::SD_CS, HIGH);

    g_spi.begin(
        arepo::board::SPI_SCK,
        arepo::board::SPI_MISO,
        arepo::board::SPI_MOSI,
        -1
    );

    return true;
}

bool reset()
{
    // Cooperative firmware: callers invoke this only between transactions.
    // Releasing every CS before SPI.end() prevents one peripheral from
    // interpreting the recovery clocks intended for another peripheral.
    digitalWrite(arepo::board::TFT_CS, HIGH);
    digitalWrite(arepo::board::TOUCH_CS, HIGH);
    digitalWrite(arepo::board::SD_CS, HIGH);

    g_spi.end();
    delay(20);

    const bool ready = begin();
    delay(20);
    return ready;
}

SPIClass& instance()
{
    return g_spi;
}

void begin_tft_transaction()
{
    // Other devices remain deselected.
    digitalWrite(arepo::board::TOUCH_CS, HIGH);
    digitalWrite(arepo::board::SD_CS, HIGH);

    g_spi.beginTransaction(SPISettings(TFT_SPI_HZ, MSBFIRST, SPI_MODE0));
    digitalWrite(arepo::board::TFT_CS, LOW);
}

void end_tft_transaction()
{
    digitalWrite(arepo::board::TFT_CS, HIGH);
    g_spi.endTransaction();
}

} // namespace arepo::spi_bus
