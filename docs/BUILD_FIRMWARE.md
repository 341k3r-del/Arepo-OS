# Compilar e gravar o firmware

## Versão recomendada

Abra `firmware/current/ArepoOS_R5_14_CALIBRACAO_ZERO.ino` na Arduino IDE. Mantenha os demais `.cpp` e `.h` na mesma pasta.

## Configuração validada

- placa: `ESP32S3 Dev Module`;
- Flash Size: `16MB`;
- Partition Scheme: `Huge APP`;
- PSRAM: `OPI PSRAM`;
- USB CDC On Boot: `Enabled`.

## Dependências externas

- core Arduino para ESP32;
- PNGdec;
- TJpg_Decoder;
- IRremote by Armin Joachimsmeyer.

O driver da tela é próprio (`arepo_display` + `arepo_spi`). Esta versão não usa TFT_eSPI e não exige alteração de `User_Setup.h`.

## Procedimento

1. Instale o core ESP32 e as três bibliotecas externas.
2. Selecione a placa e as opções acima.
3. Compile primeiro, sem gravar.
4. Conecte a placa e selecione a porta correta.
5. Grave o firmware.
6. Confirme fisicamente splash, Home, touch/entradas, SD, RTC, sensores, IR, BLE e Wi-Fi.

O diretório `tools/espressif-installers` preserva auxiliares usados no ambiente do projeto. Leia o conteúdo antes de executá-los.

