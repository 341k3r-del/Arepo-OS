AREPO OS — PHASE K CONSOLIDATION
GOLDEN UI + FILES + BLE FIX + ANTI-FLICKER
==========================================

ARDUINO IDE — CONFIGURAÇÃO VALIDADA
-----------------------------------
Board: ESP32S3 Dev Module
CPU Frequency: 240 MHz
Flash Size: 16MB
Partition Scheme: Huge APP
PSRAM: OPI PSRAM
USB CDC On Boot: Enabled
Upload Mode: UART0 / Hardware CDC
Upload Speed: 921600
Serial Monitor: 115200

Nenhuma alteração em relação à configuração validada.


OBJETIVO DESTA FASE
-------------------
Esta não é uma reconstrução.

A base A-HJ permanece e esta fase corrige/incrementa:

1. Phone Link BLE que não conectou no teste anterior.
2. Redraw excessivo/flicker nas telas internas.
3. Files real no lugar do Image Lab.
4. Retorno da barra superior/status.
5. Retorno da estética do launcher da golden.
6. Remoção de rótulos técnicos da interface.


REMOVIDO DA INTERFACE
---------------------
JOY: GRID
ENC: LINEAR
TOUCH: DIRECT
PING
DROP
SDK
PHASE
e instruções equivalentes de bancada.

Esses estados podem continuar existindo internamente/Serial.
Eles não precisam ocupar a interface final.


HOME / STATUS BAR
-----------------
A Home volta a ter uma barra superior inspirada diretamente na golden:

Wi-Fi
Bluetooth
SD
hora
data
Phone
bateria

O status nunca é motivo para redesenhar a tela inteira.


TELAS INTERNAS
--------------
Cabeçalho:

TÍTULO                         N:x      < BACK

N:x aparece somente quando houver notificações não lidas.

Touch no BACK continua funcional em todas as telas normais.


RENAME — EXCEÇÃO DE TOUCH
-------------------------
Esta é a única tela em que touch permanece deliberadamente sem ação.

Joystick:
navegação espacial entre teclas.

Encoder:
navegação sequencial/rotacional.

Joystick SW:
digita/ativa a tecla selecionada.

Encoder click:
backspace.

Tecla DEL:
backspace.

Tecla OK:
confirma Rename.


PHONE LINK BLE
--------------
Nome:
ESP32-PHONE-LINK

UUIDs:
Service 6E400001-B5A3-F393-E0A9-E50E24DCCA9E
RX      6E400002-B5A3-F393-E0A9-E50E24DCCA9E
TX      6E400003-B5A3-F393-E0A9-E50E24DCCA9E

Correções:
- segurança Just Works/bonding como na golden;
- callback apenas sinaliza evento;
- estado final vem de BLEServer::getConnectedCount() no loop;
- advertising só é reiniciado quando realmente não há cliente;
- RX continua em fila callback -> loop.


ANTI-FLICKER
------------
Tela cheia apenas:
- entrada real em uma nova tela;
- retorno real a outra tela.

Mudança de seleção:
- botões/cards/linhas afetados.

MEDIA:
- metadata/progresso atualizados por região.

WI-FI:
- status/SSID/IP/NTP por região.

FILES:
- viewport por região.

RENAME:
- campo de nome e teclado por região.

FILE SHARE:
- progresso por região.

Clock mantém o mecanismo regional já validado.


FILES
-----
O card FILES agora abre o gerenciador real.

Incluído:
- /MiniOS browser
- pastas primeiro + ordenação
- scroll/viewport
- detalhe
- Rename
- Move
- Delete com confirmação
- PNG/JPEG Image Viewer usando PSRAM
- File Share HTTP na porta 80
- upload temporário seguro
- touchscreen nas telas normais
- joystick/encoder


IMAGE VIEWER
------------
Usa o engine já validado:

SD -> PNG/JPEG decoder -> RGB565 PSRAM -> TFT

O decoder não escreve diretamente no TFT durante leitura do SD.


FILE SHARE
----------
Ative SHARE no detalhe de arquivo.

Com Wi-Fi conectado:
http://<IP-do-ESP32>

Porta:
80

Upload:
MiniOS/uploads

O upload usa arquivo temporário:
MiniOS/uploads/.arepo-upload.part


MUSIC COVER
-----------
Permanece separado:
porta 81
POST /cover

Não conflita com File Share.


TESTE RECOMENDADO
-----------------
1. Compile/grave.
2. Confirme Home sem textos JOY/ENC/TOUCH/DROP/SDK.
3. Confirme barra superior.
4. Teste Home com joystick/encoder/touch.
5. Entre PHONE.
6. Conecte o Android em ESP32-PHONE-LINK.
7. Teste PING/PONG.
8. Teste Wi-Fi/NTP.
9. Teste Media e observe se trocar seleção NÃO pisca a tela inteira.
10. Teste Inbox.
11. Entre FILES.
12. Abra pastas.
13. Abra detalhe.
14. Teste Rename:
    - joystick espacial
    - encoder sequencial
    - touch SEM ação
15. Teste Move.
16. Teste Delete com confirmação.
17. Abra PNG/JPEG.
18. Teste File Share.
19. Confirme Clock.
20. Confirme SD Card.

CRITÉRIO PRINCIPAL
------------------
Nada validado anteriormente pode desaparecer.


FIX1 — CORREÇÃO DE COMPILAÇÃO
-----------------------------
Correção cirúrgica em arepo_ui.cpp.

Problema:
redraw_screen_content() chamava fill_rect() e draw_text() sem namespace.

Correção:
using namespace arepo::display;

Nenhuma lógica, função ou comportamento foi removido/alterado.


PHASE K.2 — CLEAN PARITY
========================

FIXES CONSOLIDADOS
------------------
- Phone Link protocol restored to golden wire compatibility.
- INFO response restored: ESP32-S3|MINIOS|11D3.
- No WIFISCAN_STARTED intermediate packet.
- WIFISET/WIFICONNECT stay cooperative but only emit golden-compatible final result.
- Saved Wi-Fi starts automatically at boot.
- Saved Wi-Fi reconnect interval = 5 s.
- Saved connection does not force disconnect before WiFi.begin().
- Home status bar follows Wi-Fi/BLE/SD/time automatically.
- Media top BACK touch is global and reliable.
- Files top BACK touch is global and reliable.
- All internal screens: encoder HOLD = physical BACK.
- Files joystick LEFT = parent; at /MiniOS it returns Home.
- Rename encoder HOLD = BACK to File Detail.
- Rename encoder short click = DEL.
- Rename joystick remains spatial.
- Rename touch remains intentionally disabled.
- Files normal selection redraw = old row + new row only.
- Rename selection redraw = old key + new key only.
- Media selection remains button-region redraw.
- Debug PING PHONE button removed from Phone screen.
- Music cover /health restored to MINIOS MUSIC READY for Android compatibility.

ENCODER HOLD
------------
Threshold: 800 ms.

Short click is emitted on release.
Long press does not also emit a short click.

This prevents Rename HOLD->BACK from accidentally deleting a character first.


PHASE L — HID MOUSE + SYSTEM
============================

HOME FINAL DESTA FASE
---------------------
PHONE | WI-FI | MOUSE | MEDIA
INBOX | CLOCK | FILES | SYSTEM


SYSTEM
------
INFO
HID MOUSE
SD CARD
RESET
BACK

SD CARD foi preservado integralmente.
A única mudança é a localização:
Home -> System -> SD Card.


HID MOUSE
---------
Mesmo BLEServer do Phone Link.

Report ID 1:
mouse relativo:
- botões
- X
- Y
- wheel

Report ID 2:
Consumer Control para Media.


CONTROLES
---------
Joystick:
movimento do cursor.

Joystick SW:
clique esquerdo.

Encoder:
scroll.

Encoder clique curto:
clique direito.

Encoder HOLD 800 ms:
BACK / sair do Mouse.

Touch:
seleção direta de sensibilidade:
LOW / MEDIUM / HIGH

Touch no BACK do cabeçalho:
sair.


SENSIBILIDADE
-------------
NVS namespace:
hidmouse

key:
sens

LOW:
máximo 2 px/report

MEDIUM:
máximo 3 px/report

HIGH:
máximo 6 px/report

MEDIUM é o padrão.


MEDIA FALLBACK
--------------
Se o app Phone Link estiver ativo:
CMD|MEDIA_... continua sendo o caminho principal.

Se o BLE estiver conectado mas o app Phone Link não estiver ativo:
Media usa Consumer Control HID para:
- Play/Pause
- Next
- Previous
- Volume +/-

Isso recupera o comportamento da golden R5.1.


SYSTEM INFO
-----------
Mostra:
- firmware
- BLE
- Flash
- App Flash
- PSRAM
- SD Card
- Free RAM


RESET
-----
SYSTEM -> RESET:
ESP.restart()

Mantido com o mesmo comportamento direto da golden.


PHASE L — FILES TOUCH FIX
=========================

ESCOPO DESTA CORREÇÃO
---------------------
Nenhuma fase nova.
Nenhum recurso novo.

Corrigido somente o fluxo de navegação/touch do Files.


CAUSA
-----
O touch estava chegando ao item tocado por uma sequência de
move_selection() antes de abrir.

Joystick SW e encoder click usavam outro caminho.

Além disso, a troca de diretório estava marcada como content_dirty,
que só redesenhava as linhas, apesar de breadcrumb, conteúdo e viewport
terem mudado.


CORREÇÃO
--------
Files agora possui:

select_index(item)

Touch:
coordenada -> item exato -> select_index(item) -> open_files_selected()

Joystick SW:
open_files_selected()

Encoder click:
open_files_selected()

Os três convergem na mesma ação lógica.


REDRAW
------
Mover seleção dentro da mesma pasta:
somente linha antiga + linha nova.

Entrar em pasta:
redraw completo somente do app Files.

Voltar para pasta pai:
redraw completo somente do app Files.

Essa é a mesma distinção funcional usada pela golden R5.1.


BACK
----
Files:
- touch no BACK superior
- encoder HOLD
- joystick LEFT
- touch em < PARENT

Dentro de /MiniOS:
BACK físico/global retorna Home.


RENAME
------
Nada mudou:
- joystick espacial
- encoder sequencial
- encoder short click = DEL
- encoder HOLD = BACK
- touch permanece desativado somente no Rename.


NÃO ALTERADO
------------
BLE
Phone Link
Wi-Fi
auto Wi-Fi
Media
Clock
Inbox
Mouse HID
System
SD
PNG/JPEG
PSRAM
display
MADCTL
touch calibration
pinagem


FIX1 — ORDEM DE DECLARAÇÃO EM arepo_ui.cpp
------------------------------------------
Adicionados forward declarations para:

void draw_system_row(int i, bool active);
void draw_hid_sensitivity();

Nenhuma lógica, UI, touch, Files, HID, BLE, Wi-Fi ou navegação foi alterada.


R5.1 PARITY BUILD
=================

Correção de paridade. Não é fase nova.

FILES
-----
Restaurado da golden:
- passo de linha: 42 px
- card: 460x39
- raio: 7
- pasta colorida 30x22
- ícone de imagem
- ícone de documento
- duas linhas de informação
- hitbox touch usando os mesmos 42 px
- touch -> select_index -> open_files_selected
- joystick/encoder continuam usando open_files_selected
- entrar/sair de pasta redesenha Files
- movimento de seleção redesenha apenas linhas afetadas

BLE / HID
---------
Ordem restaurada:
1. BLEServer
2. Phone Link service
3. HID Mouse service no mesmo servidor
4. advertising com HID Mouse Appearance

O Mouse HID não depende de aplicativo dedicado.
O app Android continua sendo usado para Phone Link.

NÃO ALTERADO
------------
Pinagem, MADCTL, touch calibration, Wi-Fi automático, SD 16MHz,
Clock, Media, Inbox, Rename, System, SD Card, Reset, PNG/JPEG, PSRAM.


R5.1 PARITY — BLE FIX
=====================

Escopo:
BLE / Phone Link / HID Mouse / Music only.

Não foi alterado:
Files, touch, hitboxes, UI, Clock, Wi-Fi, SD, System, pinagem,
MADCTL, calibração, PNG/JPEG, PSRAM.

CORREÇÃO PRINCIPAL
------------------
Advertising agora segue a golden R5.1:

- Phone Link GATT service é criado.
- HID Mouse service é criado no mesmo BLEServer.
- Advertising começa somente após HID existir.
- Advertising anuncia HID Service UUID 0x1812.
- Appearance = 0x03C0 (Mouse).
- Scan Response = true.
- Min Preferred = 0x06 e 0x12.
- NÃO anuncia o UUID UART Phone Link de 128 bits no advertising.

O Phone Link UUID continua presente no servidor GATT e é descoberto
pelo app após conexão.

MUSIC
-----
Metadata/capa continuam via Phone Link.
Comandos de mídia continuam usando Phone Link quando o app está ativo
e HID Consumer Control como fallback.

SERIAL
------
Novos logs úteis:
[PHONE] Connected clients = N
[HID] Mouse + Consumer Control READY


R5.1 — PHONE + MUSIC CONNECTION FIX
===================================

Escopo exclusivo:
- Phone Link Android
- Music metadata / album cover reconnection path

NÃO ALTERADO:
- Mouse HID behavior
- Files
- Files touch
- Clock
- System
- SD
- Wi-Fi
- display
- MADCTL
- touch calibration
- UI layout
- PNG/JPEG
- PSRAM

CAUSA CONFIRMADA PELO TESTE
---------------------------
Tela Phone mostrava:

BLE LINK = CONNECTED
APP      = WAITING
RX       = 0
TX       = 0

Isso significa que o HID/BLE físico estava conectado, mas o app Android
não havia conseguido abrir o caminho GATT UART.

Na golden R5.1, enterPhoneLink() chamava startPhoneAdvertising().
Na árvore modular isso havia sido perdido.

CORREÇÃO
--------
Ao abrir PHONE:
request_app_connection()
-> advertising é reaberto mesmo se o HID Mouse já estiver conectado.

Ao abrir MEDIA:
o mesmo caminho é reaberto se Phone Link ainda não estiver ativo.

Isso NÃO desconecta o HID Mouse.

SERIAL
------
Ao abrir Phone/Media sem app ativo:
[PHONE] Advertising open for Phone Link / HID

Quando o app enviar o primeiro pacote:
APP deixa WAITING, RX incrementa e os dados globais de Phone/Music voltam.


R5.1 — MUSIC UI FIX
===================

BASELINE:
ArepoOS_Arduino_Parity_R5_1_PhoneMusic_FIX
(validada fisicamente como boa)

ESCOPO EXCLUSIVO:
UI do Music.

NÃO ALTERADO:
Phone Link BLE, HID Mouse, Files/touch, Clock, System, SD, Wi-Fi,
pinagem, display, MADCTL, calibração touch, PNG/JPEG, PSRAM.

ANTI-FLICKER
------------
Antes, todo pacote MEDIA/VOLUME apagava um bloco grande:
x=145, y=48, w=300, h=128.

Agora existem caches independentes para:
- track
- artist
- album
- playback
- volume
- position_ms
- duration_ms

Cada região só é apagada/redesenhada se seu valor realmente mudar.

RESTAURADO
----------
- barra de progresso
- mm:ss / mm:ss
- VOL xx%

Esses elementos seguem o comportamento da golden R5.1.

A troca de música pode atualizar track/artist/album normalmente,
mas pacotes de posição/volume não apagam mais o bloco de metadata inteiro.


R5.1 — MUSIC COVER + ENCODER VOLUME FIX
=======================================

BASE VALIDADA:
ArepoOS_Arduino_Parity_R5_1_Music_UI_FIX

ESCOPO EXCLUSIVO:
- sincronização visual da capa após PREV/NEXT;
- volume pelo encoder;
- Media com 3 botões.

CAPA:
POST /cover válido -> decode PSRAM -> cover_generation++.
A UI redesenha somente o retângulo 116x116 da capa.

PREV/NEXT/PLAY:
quando Phone Link está ativo, após o comando é agendado
MEDIA_STATUS em 250 ms, seguindo a estratégia da golden.

CONTROLES:
Joystick esquerda/direita -> PREV / PLAY-PAUSE / NEXT.
Joystick SW -> executar.
Encoder horário -> volume +.
Encoder anti-horário -> volume -.
Encoder short click -> sem ação.
Encoder HOLD -> BACK global.
Touch -> PREV / PLAY-PAUSE / NEXT.

O botão VOLUME foi removido.
VOL xx% continua visível no painel.

NÃO ALTERADO:
Phone Link, HID Mouse, Files/touch, Clock, System, SD, Wi-Fi,
Inbox, pinagem, MADCTL, calibração do touch, PNG/JPEG geral, PSRAM geral.


R5.1 — MEDIA FINAL FIX
======================

ESCOPO EXCLUSIVO:
- atualização automática de capa após PREV/NEXT
- controle/visual do volume no Media

CAPA / METADATA
---------------
Restaurado o mecanismo completo da golden:
250 ms após comando -> MEDIA_STATUS
se a faixa ainda não mudou:
retry após 700 ms
máximo 2 retries

Para PREV/NEXT o firmware compara:
track + artist + album anteriores

Assim não considera uma resposta ainda referente à música anterior
como atualização concluída.

Quando o Android envia a nova capa:
decode PSRAM -> cover_generation++ -> redraw somente da capa.

CONTROLES
---------
Joystick navega:
PREV -> PLAY/PAUSE -> NEXT -> VOLUME
sem wrap.

Joystick SW:
PREV/PLAY/NEXT executam.
Em VOLUME, SW não altera volume.

Encoder, independente da seleção do joystick:
horário -> VOLUME_UP
anti-horário -> VOLUME_DOWN

Encoder HOLD -> BACK global.

VOLUME TILE
-----------
O quarto botão volta visualmente, mas como painel:
VOLUME
72%

A porcentagem é atualizada dentro dele.
O acionamento real é sempre o encoder.

NÃO ALTERADO
------------
Phone Link, HID Mouse, Files/touch, Clock, System, SD, Wi-Fi,
Inbox, pinagem, display, MADCTL, touch calibration, demais serviços.


FIX1 — FORWARD DECLARATION
==========================

Correção exclusiva de compilação em arepo_ui.cpp.

Adicionado antes do uso:

void draw_media_volume_tile(
    bool selected
);

Nenhuma lógica foi alterada.

Preservado:
- atualização automática de capa
- retry MEDIA_STATUS 250 ms / 700 ms / 2 retries
- encoder = volume
- joystick = navegação Media
- painel VOLUME com porcentagem
- Phone Link
- HID Mouse
- Files/touch
- Clock
- System
- SD
- Wi-Fi
- MADCTL
- calibração touch


PNG LAUNCHER + STATUS BAR
=========================

BASELINE:
ArepoOS_Arduino_Parity_R5_1_Media_Final_FIX1
(validada como versão funcional boa antes desta alteração)

ESCOPO:
Somente assets PNG/cache e renderização da barra de status.

LAUNCHER
--------
Os 8 PNGs fornecidos pelo usuário permanecem exatamente 56x56 RGBA:

/MiniOS/assets/icons/phone.png
/MiniOS/assets/icons/wifi.png
/MiniOS/assets/icons/mouse.png
/MiniOS/assets/icons/music.png
/MiniOS/assets/icons/inbox.png
/MiniOS/assets/icons/clock.png
/MiniOS/assets/icons/files.png
/MiniOS/assets/icons/system.png

STATUS BAR
----------
14 assets 24x24 RGBA em:

/MiniOS/assets/status/

wifi.png / wifi_off.png
ble.png / ble_off.png
phone.png / phone_off.png
sd.png / sd_off.png
battery.png / battery_charging.png
music.png
notification.png
alarm.png
mouse.png

CACHE
-----
Todos são:
SD -> PNGdec -> RGB565 -> PSRAM.

O redraw usa apenas PSRAM -> TFT.
Nenhum PNG é aberto/decodificado durante o redraw.

FALLBACK
--------
Se um PNG estiver ausente ou inválido:
- boot continua;
- Home continua;
- barra continua;
- os indicadores básicos antigos são usados como fallback.

HOME STATUS BAR
---------------
Esquerda:
Wi-Fi | BLE | Phone Link | SD

Centro:
hora/data, sem alteração funcional.

Direita:
Music ou HID | Notification | Alarm | Battery + porcentagem

HEADER INTERNO
--------------
Quando há Inbox não lida:
ícone notification.png + contador.

SD_ASSETS
---------
Este ZIP inclui:
SD_ASSETS/MiniOS/assets/...

Copiar a pasta MiniOS para a raiz do microSD, mesclando com a
/MiniOS existente. Não apagar music/, images/, downloads/ ou outros dados.

NÃO ALTERADO
------------
Phone Link
Music/Media
HID Mouse
Files/touch
Clock
System
SD service
Wi-Fi
Inbox protocol
pinagem
MADCTL
touch calibration
navegação
album cover


ROUNDED HOME — VISUAL-ONLY FIX
==============================

BASE:
ArepoOS_Arduino_Parity_R5_1_PNG_Status

ÚNICA ALTERAÇÃO:
Os 8 cards da Home agora têm cantos arredondados com raio 12,
seguindo a geometria da golden R5.1.

Preservada a borda visual atual de 3 px:
- camada externa = border
- camada interna inset 3 px = card_bg
- raio interno = 9

NÃO ALTERADO:
- CARD_W / CARD_H
- START_X / ROW_Y / GAP_X
- posições dos 8 cards
- PNGs 56x56
- status bar PNGs
- hitboxes de touch
- joystick
- encoder
- seleção
- redraw regional
- Phone Link
- Media
- HID Mouse
- Files/touch
- Clock
- System
- SD
- Wi-Fi
- Inbox
- pinagem
- MADCTL
- calibração touch


ROUNDED HOME — ANTI-FLICKER FIX
===============================

BASE:
ArepoOS_Arduino_Parity_R5_1_PNG_Status_RoundedHome

ÚNICA ALTERAÇÃO:
A borda dos 8 cards da Home não é mais criada preenchendo o card inteiro
com a cor azul e pintando o miolo depois.

Nova ordem:
1. fundo arredondado card_bg;
2. linha arredondada externa;
3. linha arredondada inset 1 px;
4. linha arredondada inset 2 px.

Isso preserva a borda visual de 3 px e elimina o frame intermediário azul.

NÃO ALTERADO:
Home layout, tamanho/posição dos cards, PNGs, status bar, hitboxes,
touch, joystick, encoder, Phone Link, Media/Music, HID Mouse,
Files, Clock, System, SD, Wi-Fi, Inbox, pinagem, MADCTL e calibração.


HOME BORDER + STATUS BOOT FIX
=============================

BASE:
ArepoOS_Arduino_Parity_R5_1_PNG_Status_RoundedHome_AntiFlicker

PROBLEMA 1 — MOLDURA COM FALHAS
-------------------------------
A função genérica draw_round_rect() desenha os cantos com pixels
isolados. Três contornos concêntricos produziam falhas repetidas
nos mesmos pontos dos oito cards.

CORREÇÃO:
A Home agora possui uma rotina local:
draw_home_rounded_border_3()

Ela:
- mantém raio externo 12;
- mantém espessura 3 px;
- desenha a moldura linha por linha;
- nunca preenche o interior com a cor da borda;
- cria um contorno contínuo.

IMPORTANTE:
draw_round_rect() GLOBAL NÃO FOI ALTERADA.
Files, System e outras telas não são afetados.

PROBLEMA 2 — PNG STATUS ÀS VEZES AUSENTE NO BOOT
-------------------------------------------------
Antes, os 14 PNGs eram tentados uma única vez em images::begin().
Se SD/PNG falhasse naquele instante, o fallback permanecia até reboot.

CORREÇÃO:
arepo::images::update() roda cooperativamente no loop.

Enquanto:
- SD está pronto;
- PSRAM está pronta;
- status_loaded_count < 14;

a cada 1000 ms ele tenta SOMENTE os PNGs ainda ausentes.

Assets já carregados:
- não são liberados;
- não são decodificados novamente;
- não somem da barra.

Quando status_loaded_count muda, a assinatura da Home muda e
a barra superior é redesenhada automaticamente.

NÃO ALTERADO
------------
- posições/tamanhos dos cards
- PNG launcher 56x56
- PNG status 24x24
- touch/hitboxes
- joystick
- encoder
- Phone Link
- Media/Music
- HID Mouse
- Files
- Clock
- System
- SD service
- Wi-Fi
- Inbox
- pinagem
- MADCTL
- calibração touch


FILES TOUCH — GOLDEN ROW COUNT FIX
==================================

BASE:
ArepoOS_Arduino_Parity_R5_1_PNG_Status_RoundedHome_AntiFlicker_FIX1

SINTOMA:
Na região inferior da tela Files, tocar uma pasta podia abrir a pasta
seguinte (ex.: Images -> Logs).

CAUSA:
A golden R5.1 usa:
FILES_VISIBLE_ROWS = 5

A versão modular estava usando:
VISIBLE_ROWS = 6

Com 6 linhas, a sexta linha começa em Y=274 e invade a região inferior
da interface/rodapé.

ÚNICA ALTERAÇÃO FUNCIONAL:
arepo_files.h:
VISIBLE_ROWS = 6
->
VISIBLE_ROWS = 5

MANTIDO EXATAMENTE:
- row Y = 64 + slot * 42
- card 460x39
- touch slot = (event.y - 64) / 42
- first_visible + slot
- seleção
- scroll
- abrir pasta
- joystick
- encoder
- touch calibration

NÃO ALTERADO:
Home, Phone Link, Media/Music, HID Mouse, Clock, System, SD,
Wi-Fi, Inbox, PNG launcher, PNG status, border anti-flicker,
pinagem, MADCTL e calibração do touch.


FILES TOUCH ROOT GUARD — FIX3
=============================

BASE:
ArepoOS_R5_1_FIX2

DIAGNÓSTICO:
O Files tinha uma área inferior:
Y >= 280 && X < 140

Ela chamava go_parent().
Na raiz /MiniOS, go_parent() falhava e o código chamava return_home().

Isso criava uma ação HOME invisível no rodapé. Um toque resistivo
próximo à última linha podia oscilar para essa região.

ÚNICA ALTERAÇÃO:
Essa área inferior só responde quando:
current_path != "/MiniOS"

Na raiz /MiniOS:
a região inferior fica inerte.

Em subpastas:
< PARENT continua funcionando.

RETORNO PARA HOME PRESERVADO:
- touch no BACK do cabeçalho;
- Encoder HOLD global.

TODO O RESTO FOI PRESERVADO.


FILES TOUCH — GOLDEN PARITY FIX4
================================

Esta correção substitui os ajustes FIX2/FIX3 do touch do Files pelo
comportamento exato da R5.1 golden.

TOUCH FILES:
- BACK: x >= 390 && y <= 34
- 5 linhas
- Y inicial 64
- passo 42
- slot = (y - 64) / 42
- valida slot e item
- select_index(item)
- delay(30)
- open_files_selected()

REMOVIDO SOMENTE DO TOUCH FILES:
- BACK ampliado x>=350/y<52
- ação <PARENT/HOME no rodapé

Joystick LEFT continua sendo parent/Home conforme a política física.
Encoder HOLD continua sendo BACK global.

Nenhuma outra tela ou serviço foi alterado.


FILES TOUCH ROBUST MAPPING — FIX5
=================================

Base: ArepoOS_R5_1_FIX4

ÚNICA mudança:
TouchPress de Files deixa de depender de divisões rígidas por Y.

Visual atual:
row top = 64 + slot*42
row height = 39

Novo cálculo:
- centro de cada card = top + 19
- mede distância do touch até os 5 centros
- escolhe o centro mais próximo
- aceita até 27 px de tolerância

Depois:
item = first_visible + slot
select_index(item)
delay(30)
open_files_selected()

Não alterado:
calibração touch global, input manager, SD, diretórios, Files service,
joystick, encoder, Home, Phone Link, Media, HID, Clock, System,
Wi-Fi, PNGs, status bar, MADCTL.


FILES TOUCH RELAXED PROFILE — FIX6
==================================

Motivo:
FIX5 já faz Images abrir corretamente quando o evento chega,
mas a faixa física ainda exige várias tentativas.

Correção isolada:
arepo::input::set_files_touch_profile()

GLOBAL:
Z > 180
confirm 35 ms
min valid = 3/5

FILES:
Z > 140
confirm 25 ms
min valid = 2/5

Não alterados:
calibração, median, latch, raw mapping, joystick, encoder, SD,
Files service, Home, Phone Link, Media, HID, Clock, System,
Wi-Fi, PNGs, status bar, MADCTL.


============================================================
OPT1 — SAFE RECEIVE + MEMORY TELEMETRY
============================================================

Base física:
ArepoOS_R5_1_FIX6_IR5

Receive Files:
- tela/ação SHARE renomeada visualmente para RECEIVE;
- HTTP permanece porta 80, somente enquanto a tela está ativa;
- autenticação HTTP Basic:
    user = arepo
    password = PIN temporário mostrado na tela;
- imagens PNG/JPG/JPEG -> /MiniOS/images;
- demais arquivos -> /MiniOS/uploads;
- máximo 16 MB por arquivo;
- preserva 2 MB de espaço livre;
- nunca remove um arquivo existente para salvar upload;
- colisões viram nome_001.ext, nome_002.ext etc.;
- escrita em .arepo-upload.part;
- rename somente após upload íntegro;
- abort/falha remove temporário;
- listagem atual é recarregada somente quando o diretório alterado é o
  diretório atualmente aberto.

Memória:
- não houve conversão de String para char[];
- heap/PSRAM são apenas amostrados cooperativamente a cada 5 s;
- mínimo histórico e maior bloco livre são registrados;
- Serial recebe uma linha [MEM] a cada 60 s.

IR:
- módulo IR5 permanece byte-a-byte idêntico.
- Próxima evolução do IR deve partir desta base após validação física.


============================================================
IR REMOTE1 — SAMSUNG MULTI-COMMAND / DIRECT TFT
============================================================

13 comandos Samsung.
Joystick espacial sem wrap.
Encoder linear sem wrap.
Touch direto.
Redraw regional.
POWER 0x07/0x02 preservado da IR5 validada.

Os novos comandos precisam de validação física no modelo Samsung.
A tabela COMMANDS[] centraliza qualquer ajuste futuro.


============================================================
IR REMOTE2 — MULTI-DEVICE SELECTOR
============================================================

Samsung:
perfil funcional e preservado da REMOTE1 validada.

Multilaser:
perfil estrutural presente, TX bloqueado até aprendizagem real.

Motivo:
Multilaser usa vários OEMs/protocolos. Não há códigos inventados.

UI:
DEVICE: < SAMSUNG >
mesma tela / mesma grade / sem tela intermediária.

Zero sprites / redraw regional preservado.
