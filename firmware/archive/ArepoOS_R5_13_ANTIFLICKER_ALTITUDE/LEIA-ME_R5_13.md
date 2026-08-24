# Arepo OS R5.13 - renderizacao regional e altitude

Esta versao preserva a R5.12 funcional e altera somente Clima, Sons,
Calendario e os cinco espacos futuros da segunda Home.

## Clima

- Atualiza somente os campos numericos e as linhas de estado.
- Mostra temperatura, pressao atmosferica e altitude aproximada.
- A altitude usa a pressao de referencia ao nivel do mar.
- Encoder ou joystick para os lados: ajuste de 0,1 hPa.
- Joystick para cima ou para baixo: ajuste de 1,0 hPa.
- Pressionar encoder ou joystick: restaura 1013,25 hPa.
- A calibracao fica salva na memoria interna apos 1,5 segundo sem alteracoes.

Para obter altitude mais proxima da real, informe como nivel do mar a pressao
reduzida ao nivel do mar publicada por uma estacao meteorologica proxima.

## Sons

- A troca de selecao redesenha somente o botao anterior e o atual.
- O texto de reproducao e o estado ligado/desligado possuem atualizacao regional.

## Calendario

- O cabecalho principal permanece fixo.
- A troca de mes ou ano redesenha somente o corpo do calendario.

## Segunda Home

- Os cinco espacos futuros nao exibem retangulo interno, icone ou RESERVA.
- Somente a moldura vazia permanece visivel.
- Pressionar um espaco futuro nao abre aplicativo placeholder.
