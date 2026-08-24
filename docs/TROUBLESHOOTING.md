# Solução de problemas

## O cartão só monta depois de ser retirado e recolocado

Use `firmware/current`, confirme GPIO 21 como CS e preserve a ordem de inicialização R5.14. Verifique alimentação, FAT32, contatos e SPI compartilhado. Não mova a montagem do SD para depois do splash.

## Ícones vazios na Home

Copie `sd-card/MiniOS` para a raiz do cartão e confirme exatamente `MiniOS/assets/icons`.

## A foto chega, mas não abre

Confirme que Android e firmware são as versões atuais, que o upload usa o endpoint/porta esperados e que o JPEG é baseline, não progressivo. Confira espaço e montagem do SD.

## A tela pisca durante pequenas atualizações

Evite limpar a tela ou o cartão inteiro. Use os caches de texto e redesenhe apenas o campo alterado, seguindo Clima/Calibração da R5.14.

## RTC ou BMP280 não aparece

Confirme SDA GPIO 39, SCL GPIO 40, GND comum, tensão correta e endereço I²C do módulo. Os dois dispositivos compartilham o mesmo barramento.

## IR não recebe

Confirme sinal no GPIO 2, VCC e GND. O transmissor usa GPIO 1. Verifique também se o módulo receptor é compatível com a alimentação escolhida.

## O Android não compila

Remova caches locais somente dentro do projeto, confirme JDK 17 e SDK 37, e execute `gradlew.bat assembleDebug` a partir de `android/current`.

