# Cartão microSD

## Atualização automática recomendada

Com o cartão conectado ao Windows, execute:

```powershell
.\tools\sync-sd-card.ps1
```

Também é possível dar dois cliques em `tools/ATUALIZAR_CARTAO_SD.bat`.
O instalador detecta uma única unidade removível FAT32/exFAT, mescla o pacote
`sd-card` com a pasta `MiniOS`, cria backup de todo arquivo diferente antes de
substituí-lo e confirma cada cópia por SHA-256. Ele **não formata o cartão, não
apaga pastas e não remove fotos, sinais IR, históricos ou configurações**.

Se houver mais de um dispositivo removível conectado, indique o cartão:

```powershell
.\tools\sync-sd-card.ps1 -DriveLetter D:
```

Para apenas visualizar o que seria alterado:

```powershell
.\tools\sync-sd-card.ps1 -WhatIf
```

## Instalação manual

Copie o conteúdo de `sd-card` para a raiz de um cartão compatível. A estrutura incluída é:

```text
MiniOS/
└── assets/
    ├── icons/          # ícones dos aplicativos da Home
    └── status/         # ícones permanentes da barra superior
```

O sistema também utiliza o SD para imagens recebidas, arquivos do usuário e sinais IR aprendidos.

## Recomendações

- desligue o ESP32 antes de inserir ou retirar o cartão;
- use FAT32 quando aplicável ao cartão;
- mantenha os nomes e a capitalização das pastas;
- não remova os ícones enquanto o sistema estiver ligado;
- faça backup dos sinais IR e das imagens antes de formatar;
- ejete o cartão com segurança no Windows depois da sincronização.

Na inicialização, o Arepo OS tenta montar o cartão antes do carregamento dos PNGs. Se o SD falhar, consulte [TROUBLESHOOTING.md](TROUBLESHOOTING.md).

## Ícones de controles

O pacote também inclui MiniOS/assets/controls/ com botões PNG determinísticos:

- teclado numérico 
um_0.png a 
um_9.png;
- reprodução: play_button.png, pause_button.png, stop_button.png, 
ext_button.png e previous_button.png;
- controle: power_button.png, olume_up_button.png, olume_down_button.png, mute_button.png, ok_button.png, ack_button.png, epeat_button.png e ecord_button.png.

Eles usam transparência RGBA e o mesmo pacote de tamanhos da interface (56×56). A R5.15 mantém fallback textual até cada tela ser ligada a esses recursos em uma atualização de firmware separada.
