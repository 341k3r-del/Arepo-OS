# Arepo OS R5.12 - RTC, clima, sons e calendario

Esta versao foi criada como uma copia isolada da R5.11. A R5.11 permanece preservada.

## Pinagem adicionada

- GPIO38: piezo passivo
- GPIO39: I2C SDA
- GPIO40: I2C SCL
- I2C 0x68: DS3231
- I2C 0x76 ou 0x77: BMP280

## Funcionamento

- O DS3231 fornece data e hora mesmo sem Wi-Fi.
- Quando o NTP realmente sincroniza, o sistema confere e atualiza o DS3231.
- O BMP280 atualiza temperatura e pressao sem bloquear a interface.
- O piezo reproduz sons de inicializacao, navegacao, confirmacao, retorno, erro e alarme.
- A Home possui duas paginas de oito posicoes.
- A segunda pagina contem CLIMA, SONS e CALENDARIO, alem dos espacos reservados.
- O jogo Street Road nao faz parte desta versao.

## Arquivos do cartao SD

Os novos icones ficam em:

- `/MiniOS/assets/icons/weather.png`
- `/MiniOS/assets/icons/sound.png`
- `/MiniOS/assets/icons/calendar.png`

Todos usam PNG RGBA de 56 x 56 pixels com fundo transparente.

## Teste fisico recomendado

1. Iniciar sem Wi-Fi e confirmar se a hora vem do DS3231.
2. Abrir CLIMA e confirmar temperatura e pressao.
3. Abrir SONS e executar os tres testes.
4. Abrir CALENDARIO e navegar por mes e ano.
5. Conectar ao Wi-Fi e confirmar que o NTP atualiza o RTC.

Configuracao de compilacao: ESP32-S3, 16 MB, Huge APP, PSRAM OPI e USB CDC.
