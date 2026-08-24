# Arquitetura

O firmware foi dividido em serviços pequenos para evitar que alterações em um aplicativo quebrem o restante do sistema.

## Camadas principais

- `arepo_board`: fonte única da pinagem validada.
- `arepo_spi`: coordenação do barramento compartilhado por TFT, touch e SD.
- `arepo_display`: driver do ILI9488 sem dependência de TFT_eSPI.
- `arepo_input` e `arepo_events`: joystick, encoder, touch e eventos normalizados.
- `arepo_storage`, `arepo_files` e `arepo_images`: microSD, navegador, PNG/JPEG e caches em PSRAM.
- `arepo_ui` e `arepo_app_state`: navegação, telas e redesenho localizado.
- `arepo_ir`: transmissão, recepção, aprendizado e persistência dos controles.
- `arepo_hardware`, `arepo_clock` e `arepo_sound`: DS3231, BMP280 e piezo.
- `arepo_wifi`, `arepo_phone` e `arepo_hid`: rede, Android/BLE e mouse HID.
- `arepo_boot` e `arepo_boot_splash`: diagnóstico e progresso real da inicialização.

## Fluxo de inicialização

```text
boot -> display -> entradas -> SPI/SD -> imagens -> RTC/sensores
     -> Wi-Fi/BLE/serviços -> aplicativos -> Home
```

O percentual do splash avança conforme etapas reais terminam. A montagem do SD acontece antes de carregar recursos PNG, e possui tentativas adequadas ao cold boot.

## Renderização

A interface evita redesenhar a tela inteira. Valores dinâmicos mantêm cache de texto e atualizam somente suas regiões quando o conteúdo exibido muda. Essa regra é especialmente importante em Clima, Calendário, Sons, transferência de arquivos e progresso de inicialização.

## Persistência

- `Preferences/NVS`: configuração pequena, calibração, Wi-Fi e opções do sistema.
- microSD: imagens, ícones, sinais IR aprendidos e arquivos do usuário.
- RAM/PSRAM: caches temporários de imagem e estado de interface.

