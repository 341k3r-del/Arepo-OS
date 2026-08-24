# Aplicativo Android

Versão atual: **Fase 29**, `versionName 2.9.0-wifi-manager`, pacote `com.esp32phonelink`, Android mínimo API 26.

## Recursos

- conexão automática com o Arepo OS;
- estado de bateria, energia, relógio e mídia;
- envio rápido de fotos para o cartão SD;
- indicador de progresso no Android e no ESP32;
- Wi-Fi Manager para selecionar a rede e transmitir a senha ao Arepo;
- execução em segundo plano para mídia, capa e comandos.

## Compilar

Abra `android/current` no Android Studio ou execute, no Windows:

```powershell
cd android/current
./gradlew.bat assembleDebug
```

Pré-requisitos: JDK 17 para executar o Gradle/AGP e Android SDK compatível com `compileSdk 37`. O projeto compila bytecode Java 11.

O APK de depuração será criado dentro de `app/build/outputs/apk/debug`. Arquivos `local.properties`, caches e builds são ignorados pelo Git.

## Segurança de rede

A senha digitada no aplicativo é enviada ao dispositivo durante o fluxo de configuração e não está fixa no código-fonte. Use o sistema somente em redes confiáveis e não publique APKs modificados sem revisar esse protocolo.

