# Arepo OS

Sistema embarcado experimental para ESP32-S3 com interface gráfica 480 x 320, armazenamento em cartão microSD, controle infravermelho, sensores, relógio de tempo real, conectividade Wi-Fi/Bluetooth e integração com Android.

> Estado atual: firmware **R5.15 — Estabilização e Diagnóstico** e aplicativo Android **Fase 29 — Wi-Fi Manager**.

![Tela de inicialização do Arepo OS](docs/images/boot-preview.png)

## Galeria do sistema

<table>
<tr>
<td width="50%"><img src="docs/images/gallery/arepo-home-principal.jpg" alt="Home principal do Arepo OS"><br><b>Home principal</b></td>
<td width="50%"><img src="docs/images/gallery/arepo-home-aplicativos.jpg" alt="Segunda página de aplicativos"><br><b>Clima, sons e calendário</b></td>
</tr>
<tr>
<td><img src="docs/images/gallery/arepo-player-midia.jpg" alt="Player de mídia"><br><b>Player e integração com o telefone</b></td>
<td><img src="docs/images/gallery/arepo-calendario.jpg" alt="Calendário funcional"><br><b>Calendário com lembretes no SD</b></td>
</tr>
<tr>
<td><img src="docs/images/gallery/arepo-clima.jpg" alt="Instrumento climático"><br><b>Temperatura, pressão e altímetro</b></td>
<td><img src="docs/images/gallery/arepo-arquivos.jpg" alt="Gerenciador de arquivos"><br><b>Gerenciador de arquivos do microSD</b></td>
</tr>
<tr>
<td><img src="docs/images/gallery/arepo-menu-ir.jpg" alt="Menu infravermelho"><br><b>Transmissor e receptor infravermelho</b></td>
<td><img src="docs/images/gallery/arepo-controle-ir.jpg" alt="Controle remoto infravermelho"><br><b>Controles IR e sinais aprendidos</b></td>
</tr>
<tr>
<td><img src="docs/images/gallery/arepo-home-barra-global.jpg" alt="Barra global do sistema"><br><b>Barra global com RTC e temperatura</b></td>
<td><img src="docs/images/gallery/arepo-home-status.jpg" alt="Estado geral do Arepo OS"><br><b>Interface completa no hardware real</b></td>
</tr>
</table>

## O que já funciona

- inicialização visual com progresso real dos subsistemas;
- duas páginas de aplicativos na Home;
- montagem resiliente, monitoramento e recuperação automática do microSD;
- visualizador de PNG/JPEG com miniaturas e exibição em tela cheia;
- envio de fotos pelo aplicativo Android com progresso nos dois dispositivos;
- relógio DS3231 independente do Wi-Fi, com ajuste eventual por rede e autorrecuperação I2C;
- temperatura e pressão pelo BMP280, altitude aproximada e calibração de zero;
- calendário funcional com lembretes persistidos no SD;
- sinais sonoros com piezo;
- receptor e transmissor IR, captura, repetição e aprendizado salvo no SD;
- controles IR predefinidos e perfil personalizado;
- Wi-Fi Manager e análise de redes;
- BLE Phone Link, mídia e HID mouse.

## Estrutura do repositório

```text
Arepo-OS/
├── firmware/
│   ├── current/       # R5.15, versão recomendada
│   └── archive/       # evolução preservada da R5.1 à R5.13
├── android/
│   ├── current/       # Fase 29, versão recomendada
│   └── archive/       # Fases 24 a 28
├── sd-card/            # estrutura e ícones para copiar ao microSD
├── tools/              # instaladores e utilitários auxiliares
├── docs/               # arquitetura, hardware, compilação e roteiro
└── .github/workflows/   # validação automática do Android
```

## Comece por aqui

1. Confira a [pinagem e o hardware](docs/HARDWARE.md).
2. Prepare o cartão conforme [SD Card](docs/SD_CARD.md).
3. Compile e grave o [firmware R5.15](docs/BUILD_FIRMWARE.md).
4. Compile ou instale o [aplicativo Android](docs/ANDROID.md).
5. Em caso de falha, consulte [Solução de problemas](docs/TROUBLESHOOTING.md).

## Versões compiladas

Os arquivos `.bin`, o firmware combinado de 16 MB e o APK não ficam misturados ao código-fonte. Eles são publicados em **Releases**, junto com hashes e notas da versão.

## Estado do projeto

O Arepo OS é um projeto de hardware específico em desenvolvimento ativo. Uma compilação bem-sucedida valida o software, mas display, touch, microSD, IR, sensores, RTC, BLE e Wi-Fi dependem da montagem física descrita neste repositório.

Veja a [arquitetura](docs/ARCHITECTURE.md), o [histórico](docs/HISTORY.md) e o [roteiro de evolução](docs/ROADMAP.md).

## Contribuição e licença

Leia [CONTRIBUTING.md](CONTRIBUTING.md) antes de propor alterações. O código, a documentação e as ferramentas próprias do projeto são disponibilizados sob a [Apache License 2.0](LICENSE). Dependências externas mantêm suas licenças originais, conforme [avisos de terceiros](THIRD_PARTY_NOTICES.md). A licença não concede direitos sobre os nomes, logotipos ou identidade visual do Arepo OS além do uso descritivo permitido.


