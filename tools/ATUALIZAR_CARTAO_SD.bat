@echo off
setlocal
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0sync-sd-card.ps1"
if errorlevel 1 (
  echo.
  echo A atualizacao nao foi concluida.
  pause
  exit /b 1
)
echo.
echo Agora use "Ejetar" no Windows antes de retirar o cartao.
pause
