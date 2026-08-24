[CmdletBinding()]
param(
    [string]$Port = "",
    [ValidateRange(115200, 2000000)]
    [int]$Baud = 921600,
    [switch]$EraseAll,
    [switch]$NoPrompt,
    [switch]$DetectOnly
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest

function Stop-Installer {
    param([string]$Message, [int]$Code = 1)
    Write-Host ""
    Write-Host "ERRO: $Message" -ForegroundColor Red
    exit $Code
}

function Find-EspressifPython {
    $preferred =
        "C:\Espressif\python_env\idf5.5_py3.13_env\Scripts\python.exe"

    if (Test-Path -LiteralPath $preferred) {
        return $preferred
    }

    $found = Get-ChildItem `
        -Path "C:\Espressif\python_env" `
        -Filter "python.exe" `
        -Recurse `
        -ErrorAction SilentlyContinue |
        Where-Object { $_.FullName -match "\\Scripts\\python\.exe$" } |
        Sort-Object LastWriteTime -Descending |
        Select-Object -First 1

    if ($null -eq $found) {
        return $null
    }

    return $found.FullName
}

function Get-CompatiblePorts {
    $legacyPorts = @(
        Get-CimInstance Win32_SerialPort -ErrorAction SilentlyContinue |
        Where-Object {
            $_.DeviceID -match "^COM\d+$" -and
            $_.DeviceID -ne "COM1" -and
            $_.Name -notmatch "SAMSUNG Mobile USB Modem" -and
            $_.PNPDeviceID -notmatch "^ACPI\\"
        } |
        ForEach-Object {
            [pscustomobject]@{
                DeviceID = $_.DeviceID
                Name = $_.Name
                PNPDeviceID = $_.PNPDeviceID
            }
        }
    )

    $pnpPorts = @(
        Get-PnpDevice -Class Ports -PresentOnly -ErrorAction SilentlyContinue |
        Where-Object {
            $_.FriendlyName -match "\((COM\d+)\)$" -and
            $Matches[1] -ne "COM1" -and
            $_.FriendlyName -notmatch "SAMSUNG Mobile USB Modem" -and
            $_.InstanceId -notmatch "^ACPI\\"
        } |
        ForEach-Object {
            $_.FriendlyName -match "\((COM\d+)\)$" | Out-Null
            [pscustomobject]@{
                DeviceID = $Matches[1]
                Name = $_.FriendlyName
                PNPDeviceID = $_.InstanceId
            }
        }
    )

    return @(
        $legacyPorts + $pnpPorts |
        Group-Object DeviceID |
        ForEach-Object { $_.Group[0] }
    )
}

$installerDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$firmwareDir = Join-Path $installerDir "firmware"

$bootloader = Join-Path $firmwareDir "bootloader.bin"
$partitions = Join-Path $firmwareDir "partitions.bin"
$bootApp = Join-Path $firmwareDir "boot_app0.bin"
$application = Join-Path $firmwareDir "arepo_photo_fix.bin"

foreach ($required in @($bootloader, $partitions, $bootApp, $application)) {
    if (-not (Test-Path -LiteralPath $required)) {
        Stop-Installer "Arquivo de firmware ausente: $required"
    }
}

$python = Find-EspressifPython
if ([string]::IsNullOrWhiteSpace($python)) {
    Stop-Installer "Python do ESP-IDF nao encontrado em C:\Espressif\python_env."
}

Write-Host "AREPO OS - INSTALADOR ESPRESSIF IDF" -ForegroundColor Cyan
Write-Host "Firmware: correcao de fotos grandes e envio rapido"
Write-Host "Ferramenta: $python"

if ([string]::IsNullOrWhiteSpace($Port)) {
    $compatible = @(Get-CompatiblePorts)

    if ($compatible.Count -eq 0) {
        Stop-Installer `
            -Message "Nenhum ESP32 detectado. Conecte o ESP32-S3 por USB e execute novamente." `
            -Code 2
    }

    if ($compatible.Count -gt 1) {
        Write-Host "Mais de uma porta USB foi encontrada:" -ForegroundColor Yellow
        $compatible | ForEach-Object {
            Write-Host "  $($_.DeviceID) - $($_.Name)"
        }
        Stop-Installer `
            -Message "Informe a porta correta, por exemplo: -Port COM7" `
            -Code 3
    }

    $Port = $compatible[0].DeviceID
}

if ($Port -notmatch "^COM\d+$") {
    Stop-Installer "Porta invalida: $Port"
}

if ($DetectOnly) {
    Write-Host "ESP32 candidato detectado em $Port." -ForegroundColor Green
    exit 0
}

Write-Host "Porta escolhida: $Port" -ForegroundColor Green
Write-Host "Validando se o chip conectado e um ESP32-S3..."

$probeArgs = @(
    "-m", "esptool",
    "--chip", "esp32s3",
    "--port", $Port,
    "--baud", "115200",
    "chip_id"
)

& $python @probeArgs
if ($LASTEXITCODE -ne 0) {
    Stop-Installer "Nao foi possivel confirmar um ESP32-S3 em $Port."
}

if (-not $NoPrompt) {
    Write-Host ""
    Write-Host "A gravacao substituira o firmware atual da placa." -ForegroundColor Yellow
    if ($EraseAll) {
        Write-Host "A opcao EraseAll tambem apagará configuracoes gravadas." -ForegroundColor Yellow
    }
    $confirmation = Read-Host "Digite GRAVAR para continuar"
    if ($confirmation -cne "GRAVAR") {
        Stop-Installer `
            -Message "Operacao cancelada pelo usuario." `
            -Code 4
    }
}

$baseArgs = @(
    "-m", "esptool",
    "--chip", "esp32s3",
    "--port", $Port,
    "--baud", $Baud.ToString(),
    "--before", "default_reset",
    "--after", "hard_reset"
)

if ($EraseAll) {
    Write-Host "Apagando toda a flash..." -ForegroundColor Yellow
    & $python @baseArgs "erase_flash"
    if ($LASTEXITCODE -ne 0) {
        Stop-Installer "Falha ao apagar a flash."
    }
}

Write-Host "Gravando AREPO OS..." -ForegroundColor Cyan
$flashArgs = @(
    "write_flash", "-z",
    "--flash_mode", "dio",
    "--flash_freq", "80m",
    "--flash_size", "16MB",
    "0x0", $bootloader,
    "0x8000", $partitions,
    "0xe000", $bootApp,
    "0x10000", $application
)

& $python @baseArgs @flashArgs
if ($LASTEXITCODE -ne 0) {
    Stop-Installer "Falha durante a gravacao do firmware."
}

Write-Host ""
Write-Host "INSTALACAO CONCLUIDA COM SUCESSO." -ForegroundColor Green
Write-Host "O ESP32-S3 foi reiniciado automaticamente."

