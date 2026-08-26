[CmdletBinding(SupportsShouldProcess = $true)]
param(
    [Parameter()]
    [ValidatePattern('^[A-Za-z]:?$')]
    [string] $DriveLetter
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

function Get-FileHashHex {
    param([Parameter(Mandatory)][string] $Path)
    (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash
}

function Resolve-RemovableDrive {
    param([string] $RequestedDrive)
    $allDrives = @(Get-CimInstance Win32_LogicalDisk)
    if ($RequestedDrive) {
        $deviceId = $RequestedDrive.TrimEnd(':').ToUpperInvariant() + ':'
        $drive = $allDrives | Where-Object DeviceID -EQ $deviceId
        if (-not $drive) { throw "A unidade $deviceId nao foi encontrada." }
        if ($drive.DriveType -ne 2) {
            throw "A unidade $deviceId nao e removivel. Operacao recusada."
        }
        return $drive
    }
    $candidates = @($allDrives | Where-Object {
        $_.DriveType -eq 2 -and $_.FileSystem -in @('FAT32', 'exFAT')
    })
    if ($candidates.Count -eq 0) {
        throw 'Nenhum cartao removivel FAT32/exFAT foi encontrado.'
    }
    if ($candidates.Count -gt 1) {
        $names = ($candidates | ForEach-Object {
            "$($_.DeviceID) [$($_.VolumeName)]"
        }) -join ', '
        throw "Mais de uma unidade removivel foi encontrada: $names. Use -DriveLetter."
    }
    return $candidates[0]
}

$repoRoot = Split-Path -Parent $PSScriptRoot
$sourceMiniOs = Join-Path $repoRoot 'sd-card\MiniOS'
if (-not (Test-Path -LiteralPath $sourceMiniOs -PathType Container)) {
    throw "Pacote MiniOS ausente em: $sourceMiniOs"
}

$drive = Resolve-RemovableDrive -RequestedDrive $DriveLetter
$driveRoot = $drive.DeviceID + '\'
$destinationMiniOs = Join-Path $driveRoot 'MiniOS'
if ($drive.DeviceID -eq $env:SystemDrive) {
    throw 'A unidade do sistema nunca pode ser usada como destino.'
}

$sourceFiles = @(Get-ChildItem -LiteralPath $sourceMiniOs -Recurse -File)
if ($sourceFiles.Count -eq 0) { throw 'O pacote do SD nao contem arquivos.' }

$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$backupRoot = Join-Path $driveRoot "Arepo_OS_Backup_$stamp"
$copied = 0
$unchanged = 0
$backedUp = 0
$verified = 0

Write-Host 'Arepo OS - sincronizacao segura do microSD' -ForegroundColor Cyan
Write-Host "Origem : $sourceMiniOs"
Write-Host "Destino: $destinationMiniOs"
Write-Host "Cartao : $($drive.DeviceID) [$($drive.VolumeName)] $($drive.FileSystem)"
Write-Host "Arquivos do pacote: $($sourceFiles.Count)"

if (-not (Test-Path -LiteralPath $destinationMiniOs)) {
    if ($PSCmdlet.ShouldProcess($destinationMiniOs, 'Criar diretorio MiniOS')) {
        New-Item -ItemType Directory -Path $destinationMiniOs -Force | Out-Null
    }
}

foreach ($sourceFile in $sourceFiles) {
    $relative = $sourceFile.FullName.Substring($sourceMiniOs.Length).TrimStart('\')
    $destinationFile = Join-Path $destinationMiniOs $relative
    $destinationDirectory = Split-Path -Parent $destinationFile
    if (-not (Test-Path -LiteralPath $destinationDirectory)) {
        if ($PSCmdlet.ShouldProcess($destinationDirectory, 'Criar diretorio')) {
            New-Item -ItemType Directory -Path $destinationDirectory -Force | Out-Null
        }
    }

    $sourceHash = Get-FileHashHex -Path $sourceFile.FullName
    if (Test-Path -LiteralPath $destinationFile -PathType Leaf) {
        $destinationHash = Get-FileHashHex -Path $destinationFile
        if ($sourceHash -eq $destinationHash) {
            $unchanged++
            $verified++
            continue
        }
        $backupFile = Join-Path (Join-Path $backupRoot 'MiniOS') $relative
        $backupDirectory = Split-Path -Parent $backupFile
        if ($PSCmdlet.ShouldProcess($backupFile, 'Salvar versao anterior')) {
            New-Item -ItemType Directory -Path $backupDirectory -Force | Out-Null
            Copy-Item -LiteralPath $destinationFile -Destination $backupFile -Force
            $backedUp++
        }
    }

    if ($PSCmdlet.ShouldProcess($destinationFile, 'Instalar recurso do Arepo OS')) {
        Copy-Item -LiteralPath $sourceFile.FullName -Destination $destinationFile -Force
        $copied++
        if ((Get-FileHashHex -Path $destinationFile) -ne $sourceHash) {
            throw "Falha de verificacao SHA-256: $relative"
        }
        $verified++
    }
}

Write-Host ''
Write-Host 'Sincronizacao concluida.' -ForegroundColor Green
Write-Host "Copiados/atualizados : $copied"
Write-Host "Ja estavam corretos : $unchanged"
Write-Host "Backups criados      : $backedUp"
Write-Host "Verificados SHA-256  : $verified/$($sourceFiles.Count)"
if ($backedUp -gt 0) { Write-Host "Backup: $backupRoot" }
Write-Host 'Nenhum arquivo pessoal foi removido.' -ForegroundColor Green
