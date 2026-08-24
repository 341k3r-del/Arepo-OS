# Hardware e pinagem

Placa validada: **ESP32-S3 DevKitC-1 / ESP32-S3-WROOM-1-N16R8**.

| Função | GPIO |
|---|---:|
| SPI SCK | 12 |
| SPI MOSI | 11 |
| SPI MISO | 14 |
| TFT ILI9488 CS | 10 |
| TFT DC | 9 |
| TFT RST | 8 |
| TFT backlight | 13 |
| Touch CS | 15 |
| Touch IRQ | 7 |
| microSD CS | 21 |
| Joystick A | 4 |
| Joystick B | 5 |
| Joystick SW | 6 |
| IR transmissor | 1 |
| IR receptor | 2 |
| Encoder CLK | 16 |
| Encoder DT | 17 |
| Encoder SW | 18 |
| Piezo | 38 |
| I²C SDA | 39 |
| I²C SCL | 40 |

O barramento I²C é compartilhado pelo **DS3231** e pelo **BMP280**. Alimente os módulos de acordo com a tensão aceita pela placa utilizada e mantenha todos os GNDs em comum.

## Receptor IR de três pinos

- `S`/sinal: GPIO 2;
- `+`/VCC: alimentação compatível com o módulo;
- `-`/GND: GND comum.

## Cuidados

- Não altere a pinagem sem revisar conflitos no `arepo_board.h`.
- TFT, touch e SD compartilham SPI, mas têm CS independentes.
- O hardware físico deve ser testado depois da compilação; compilar não confirma fiação, alimentação ou integridade do cartão.

