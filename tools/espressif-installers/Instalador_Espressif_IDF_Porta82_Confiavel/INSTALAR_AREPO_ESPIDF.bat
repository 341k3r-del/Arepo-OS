@echo off
setlocal
title Instalador AREPO OS - Espressif IDF
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0INSTALAR_AREPO_ESPIDF.ps1" %*
set "AREPO_EXIT=%ERRORLEVEL%"
echo.
if not "%AREPO_EXIT%"=="0" (
  echo A instalacao nao foi concluida. Codigo: %AREPO_EXIT%
) else (
  echo Firmware instalado.
)
pause
exit /b %AREPO_EXIT%

