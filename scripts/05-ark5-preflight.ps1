[CmdletBinding()]
param(
    [ValidatePattern('^[A-Za-z]$')][string]$SourceDrive,
    [string]$SourcePath,
    [string]$ReportsDir
)

$ErrorActionPreference = "Stop"
Import-Module (Join-Path $PSScriptRoot "lib\ToolkitCommon.psm1") -Force

$config = Get-ToolkitConfig
$repDir = Get-ToolkitReportsDir -CustomReportsDir $ReportsDir
$stamp = Get-Date -Format "yyyyMMdd-HHmmss"
$logPath = Join-Path $repDir "ark5-preflight-$stamp.log"
$jsonPath = Join-Path $repDir "ark5-preflight-$stamp.json"

Write-ToolkitLog -Message "Pre-vuelo de migracion PRO-C -> ARK-5 para Sony PSP Go N1000 (SOLO LECTURA)" -Level INFO -LogPath $logPath
Write-ToolkitLog -Message "Este script NO descarga firmware/CFW ni ejecuta instaladores ni escribe en la PSP." -Level INFO -LogPath $logPath

$checks = @()

# 1. Verificar que exista al menos un reporte de verificacion de respaldo exitoso
$verifyReports = @(Get-ChildItem -LiteralPath $repDir -Filter "verify-backup-*.json" -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending)
$backupVerified = $false
$latestVerifyFile = ""
if ($verifyReports.Count -gt 0) {
    $latestVerifyFile = $verifyReports[0].FullName
    try {
        $vData = Get-Content -LiteralPath $latestVerifyFile -Raw -Encoding UTF8 | ConvertFrom-Json
        $backupVerified = [bool]$vData.Match
    } catch {
        $backupVerified = $false
    }
}
$checks += [PSCustomObject]@{
    Check  = "Respaldo completo verificado por SHA-256"
    Passed = $backupVerified
    Detail = if ($backupVerified) { "Verificado en $latestVerifyFile" } else { "Falta ejecutar 02-backup-psp.ps1 y 04-verify-backup.ps1 con resultado Match=true" }
}

# 2. Verificar estructura de origen (si se paso SourceDrive o SourcePath)
if ($SourceDrive -or $SourcePath) {
    $root = Resolve-PspSourceRoot -SourceDrive $SourceDrive -SourcePath $SourcePath
    $struct = Test-PspStructure -RootPath $root
    $plugins = Get-PspPluginsDiagnostic -RootPath $root

    $checks += [PSCustomObject]@{
        Check  = "Estructura PSP valida en origen ($root)"
        Passed = $struct.IsPspLike
        Detail = "PSP=$($struct.HasPSP), ISO=$($struct.HasISO), seplugins=$($struct.HasSeplugins), CFW hints=$($struct.CfwHints -join ', ')"
    }
    $checks += [PSCustomObject]@{
        Check  = "Plugins PRO-C deshabilitados o sin conflictos antes de migrar"
        Passed = ($plugins.EnabledCount -eq 0)
        Detail = if ($plugins.EnabledCount -eq 0) { "Sin plugins activos en seplugins/" } else { "$($plugins.EnabledCount) plugins activos (ms0 issues: $($plugins.Ms0PathIssuesCount)). Se recomienda deshabilitarlos antes de migrar a ARK-5." }
    }
}

# 3. Recordatorios obligatorios especificos de PSP Go N1000 (verificacion manual humana)
$manualChecklist = @(
    "Confirmar en Ajustes > Ajustes del sistema > Informacion del sistema que el firmware es 6.61 y anotar si es PRO-C o PRO-C2.",
    "Confirmar bateria >= 75% y cargador conectado antes de cualquier instalacion manual futura.",
    "Recordar que PSP Go N1000 usa almacenamiento interno ef0: y NO soporta bateria Pandora tradicional.",
    "Revisar solo fuentes oficiales enlazadas: https://github.com/PSP-Arkfive/ARK-5 y https://github.com/PSP-Arkfive/FasterARK",
    "No ejecutar cIPL/New cIPL sin verificar compatibilidad exacta del metodo vigente para PSP Go N1000 y obtener aprobacion explicita."
)

$checks | Format-Table Check, Passed, Detail -AutoSize
$allAutomatedPassed = (@($checks | Where-Object { -not $_.Passed }).Count -eq 0)

$report = [PSCustomObject]@{
    TimestampUtc       = (Get-Date).ToUniversalTime().ToString("o")
    Device             = $config.device
    Firmware           = $config.firmware
    Mode               = "read-only-preflight"
    AutomatedReady     = $allAutomatedPassed
    AutomatedChecks    = @($checks)
    ManualChecklist    = @($manualChecklist)
    OfficialReferences = @(
        "https://github.com/PSP-Arkfive/ARK-5",
        "https://github.com/PSP-Arkfive/FasterARK"
    )
}
$report | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath $jsonPath -Encoding UTF8

if ($allAutomatedPassed) {
    Write-ToolkitLog -Message "Prerrequisitos automatizados cumplidos. Revisa el checklist manual antes de solicitar aprobacion para cualquier copia." -Level OK -LogPath $logPath
} else {
    Write-ToolkitLog -Message "Faltan prerrequisitos automatizados antes de considerar la migracion a ARK-5." -Level WARN -LogPath $logPath
}
Write-ToolkitLog -Message "Informe guardado en: $jsonPath" -Level INFO -LogPath $logPath
