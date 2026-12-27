[CmdletBinding(SupportsShouldProcess = $true, ConfirmImpact = "Medium")]
param(
    [ValidatePattern('^[A-Za-z]$')][string]$SourceDrive,
    [string]$SourcePath,
    [Parameter(Mandatory = $true)][string]$Destination,
    [switch]$AllowResume,
    [switch]$SkipInteractiveConfirm,
    [string]$ReportsDir
)

$ErrorActionPreference = "Stop"
Import-Module (Join-Path $PSScriptRoot "lib\ToolkitCommon.psm1") -Force

[void](Get-ToolkitConfig)
$repDir = Get-ToolkitReportsDir -CustomReportsDir $ReportsDir
$stamp = Get-Date -Format "yyyyMMdd-HHmmss"
$logPath = Join-Path $repDir "backup-psp-$stamp.log"
$robocopyLog = Join-Path $repDir "backup-robocopy-$stamp.log"

$source = Resolve-PspSourceRoot -SourceDrive $SourceDrive -SourcePath $SourcePath
$struct = Test-PspStructure -RootPath $source
if (-not ($struct.HasPSP -or $struct.HasISO)) {
    throw "La ruta origen '$source' no parece contener una estructura PSP (no se encontro PSP ni ISO). No se realizo el respaldo."
}

$dest = [System.IO.Path]::GetFullPath($Destination).TrimEnd('\')
$sourceNorm = $source.TrimEnd('\')
if ($dest.Equals($sourceNorm, [System.StringComparison]::OrdinalIgnoreCase) -or
    $dest.StartsWith("$sourceNorm\", [System.StringComparison]::OrdinalIgnoreCase)) {
    throw "El destino no puede ser igual ni estar dentro de la ruta origen."
}

if (Test-Path -LiteralPath $dest) {
    $existing = @(Get-ChildItem -LiteralPath $dest -Force -ErrorAction SilentlyContinue)
    if ($existing.Count -gt 0 -and -not $AllowResume) {
        throw "El destino ya existe y no esta vacio: $dest. Elige una carpeta nueva o usa -AllowResume para continuar un respaldo interrumpido."
    }
}

# Verificar espacio libre en disco destino si el origen es una unidad logica
if ($SourceDrive) {
    $srcDisk = Get-CimInstance Win32_LogicalDisk -Filter "DeviceID='$($SourceDrive.ToUpper()):'" -ErrorAction SilentlyContinue
    $destRoot = [System.IO.Path]::GetPathRoot($dest).TrimEnd('\')
    $dstDisk = Get-CimInstance Win32_LogicalDisk -Filter "DeviceID='$destRoot'" -ErrorAction SilentlyContinue
    if ($srcDisk -and $dstDisk -and $srcDisk.Size -and $dstDisk.FreeSpace) {
        $usedBytes = [int64]$srcDisk.Size - [int64]$srcDisk.FreeSpace
        $requiredBytes = [int64]([math]::Ceiling($usedBytes * 1.05))
        if ($dstDisk.FreeSpace -lt $requiredBytes) {
            throw ("Espacio insuficiente en destino ($destRoot). Necesario aprox.: {0:N2} GiB, libre: {1:N2} GiB." -f ($requiredBytes / 1GB), ($dstDisk.FreeSpace / 1GB))
        }
    }
}

Write-ToolkitLog -Message "ORIGEN:  $source" -Level INFO -LogPath $logPath
Write-ToolkitLog -Message "DESTINO: $dest" -Level INFO -LogPath $logPath
Write-ToolkitLog -Message "Se copiara desde la PSP hacia el PC. No se borrara ni modificara el origen." -Level WARN -LogPath $logPath

if (-not $PSCmdlet.ShouldProcess($dest, "Respaldar contenido PSP desde $source (solo lectura en origen)")) {
    Write-ToolkitLog -Message "Simulacion (-WhatIf): no se crearon carpetas ni se copiaron archivos." -Level INFO -LogPath $logPath
    return
}

if (-not $SkipInteractiveConfirm) {
    $confirm = Read-Host "Escribe RESPALDAR para continuar"
    if ($confirm -cne "RESPALDAR") {
        Write-ToolkitLog -Message "Respaldo cancelado por el usuario." -Level WARN -LogPath $logPath
        return
    }
}

if (-not (Test-Path -LiteralPath $dest)) {
    New-Item -ItemType Directory -Path $dest -Force | Out-Null
}

# /E incluye subdirectorios vacios; /COPY:DAT conserva datos/atributos/fechas.
# /XD excluye carpetas de sistema creadas por Windows.
# No se usa /MIR ni /PURGE: nunca elimina archivos del destino ni modifica el origen.
$robocopyArgs = @(
    $source,
    $dest,
    "/E",
    "/COPY:DAT",
    "/DCOPY:DAT",
    "/R:2",
    "/W:2",
    "/XJ",
    "/XD", "System Volume Information", "`$RECYCLE.BIN",
    "/TEE",
    "/LOG:$robocopyLog"
)

& robocopy.exe @robocopyArgs
$code = $LASTEXITCODE
if ($code -ge 8) {
    Write-ToolkitLog -Message "Robocopy reporto errores (codigo $code). Revisa $robocopyLog" -Level ERROR -LogPath $logPath
    throw "Robocopy reporto errores (codigo $code). Revisa $robocopyLog"
}

Write-ToolkitLog -Message "Respaldo terminado correctamente. Codigo Robocopy: $code" -Level OK -LogPath $logPath
Write-ToolkitLog -Message "Log de Robocopy: $robocopyLog" -Level INFO -LogPath $logPath
Write-ToolkitLog -Message "Siguiente paso recomendado: ejecuta 04-verify-backup.ps1 para comprobar integridad SHA-256." -Level INFO -LogPath $logPath
