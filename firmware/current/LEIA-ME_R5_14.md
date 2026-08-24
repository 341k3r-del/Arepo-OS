# Arepo OS R5.14 - calibracao de altitude separada

Esta versao preserva a R5.13 e corrige o fluxo de calibracao e a cintilacao
residual do aplicativo Clima.

## Tela Clima

- A tela e somente informativa.
- Mover o joystick ou o encoder nao altera mais a altitude.
- Pressionar o encoder ou joystick abre CALIBRAR ALTITUDE.
- Tambem e possivel tocar em CALIBRAR ZERO.

Os quatro dados continuam visiveis:

- temperatura;
- pressao atmosferica;
- altitude aproximada;
- referencia de pressao ao nivel do mar.

## Calibracao

1. Posicione o aparelho em um local cuja altitude seja zero, no nivel do mar.
2. Abra CALIBRAR ZERO.
3. Deixe DEFINIR ZERO selecionado.
4. Pressione o encoder ou joystick.

A pressao medida naquele instante passa a ser a referencia de nivel do mar,
a altitude passa para zero e o sistema volta automaticamente para Clima.
A referencia e salva na memoria interna depois de 1,5 segundo.

VOLTAR sai sem mudar a calibracao.

## Renderizacao sem cintilacao

- Os cartoes nao sao apagados durante leituras do BMP280.
- Cada valor usa texto de largura fixa.
- Um campo so e escrito quando seu texto exibido realmente muda.
- A mesma tecnica e usada na tela de calibracao.
- Mudancas raras de estado atualizam apenas a pequena linha de status.

O layout usa os mesmos cartoes, cores, bordas e destaques da identidade visual
do Arepo OS.
