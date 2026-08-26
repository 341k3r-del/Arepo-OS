# Checklist físico R5.15

A compilação confirma o software; esta lista confirma o dispositivo real.

## Inicialização e recuperação

- Ligar com SD inserido e confirmar ícones PNG na Home.
- Retirar e recolocar o SD; aguardar a recuperação automática e conferir `System > Info`.
- Confirmar hora offline pelo DS3231 e correção posterior pelo Wi-Fi/NTP.
- Desconectar/reconectar temporariamente o barramento I2C apenas em bancada segura e confirmar recuperação de RTC/BMP280.

## Interface

- Navegar por todas as telas e confirmar que somente regiões alteradas são redesenhadas.
- Conferir barra superior persistente, temperatura e mudança verde/vermelho em 30,0 C.
- Em Sons, validar silêncio da interface sem silenciar o alarme e o inverso.

## IR

- Aprender, salvar no SD, reiniciar e retransmitir um botão de cada perfil.
- SKY: enviar quatro dígitos e confirmar que relógio/entradas continuam responsivos.
- Confirmar receptor GPIO2 e emissor GPIO1.

## Calendário

- Selecionar dias com o encoder, criar/remover lembrete e reiniciar.
- Confirmar marcadores nos dias salvos e navegação por mês/ano.

## Android e arquivos

- Conectar o Phone Link por BLE.
- Trocar rede Wi-Fi pelo Android.
- Enviar uma foto e um arquivo grande, acompanhar porcentagem e KB/s nos dois dispositivos.
- Abrir a foto recebida em tela cheia e confirmar integridade após reinício.