[CmdletBinding()]
param(
    [string]$InspectPath,
    [string]$ReportsDir
)

$ErrorActionPreference = "Stop"
Import-Module (Join-Path $PSScriptRoot "lib\ToolkitCommon.psm1") -Force

$config = Get-ToolkitConfig
$repDir = Get-ToolkitReportsDir -CustomReportsDir $ReportsDir
$stamp = Get-Date -Format "yyyyMMdd-HHmmss"
$logPath = Join-Path $repDir "detect-psp-$stamp.log"
$jsonPath = Join-Path $repDir "detect-psp-$stamp.json"

Write-ToolkitLog -Message "PSP Go Toolkit - Deteccion y diagnostico inicial (solo lectura)" -Level INFO -LogPath $logPath
Write-ToolkitLog -Message "Dispositivo objetivo: $($config.device) | Firmware base: $($config.firmware) | Almacenamiento: $($config.psp_internal_mount_label)" -Level INFO -LogPath $logPath

$disks = @()
if (-not $InspectPath) {
    try {
        $disks = @(Get-CimInstance Win32_LogicalDisk -ErrorAction Stop |
            Where-Object { $_.DriveType -in 2, 3 } |
            Select-Object DeviceID, VolumeName, FileSystem, DriveType,
                @{ Name = "SizeGiB"; Expression = { if ($_.Size) { [math]::Round($_.Size / 1GB, 2) } else { 0 } } },
                @{ Name = "FreeGiB"; Expression = { if ($_.FreeSpace) { [math]::Round($_.FreeSpace / 1GB, 2) } else { 0 } } })
    } catch {
        Write-ToolkitLog -Message "No se pudo consultar Win32_LogicalDisk: $($_.Exception.Message)" -Level WARN -LogPath $logPath
    }

    Write-Host "`nUnidades visibles en Windows (DriveType 2=Extraible, 3=Local):" -ForegroundColor Cyan
    if ($disks.Count -gt 0) {
        $disks | Format-Table DeviceID, VolumeName, FileSystem, DriveType, SizeGiB, FreeGiB -AutoSize
    } else {
        Write-ToolkitLog -Message "No se encontraron unidades logicas visibles." -Level WARN -LogPath $logPath
    }
}

$candidateRoots = @()
if ($InspectPath) {
    $candidateRoots += (Resolve-PspSourceRoot -SourcePath $InspectPath)
} else {
    foreach ($d in $disks) {
        $candidateRoots += "$($d.DeviceID)\"
    }
}

$matches = @()
foreach ($root in $candidateRoots) {
    try {
        if (-not (Test-Path -LiteralPath $root -ErrorAction SilentlyContinue)) { continue }
        $struct = Test-PspStructure -RootPath $root
        if ($struct.IsPspLike) {
            $plugins = Get-PspPluginsDiagnostic -RootPath $root
            $diskInfo = $disks | Where-Object { "$($_.DeviceID)\" -eq $root } | Select-Object -First 1
            $matches += [PSCustomObject]@{
                RootPath           = $root
                VolumeName         = if ($diskInfo) { $diskInfo.VolumeName } else { "" }
                FileSystem         = if ($diskInfo) { $diskInfo.FileSystem } else { "" }
                SizeGiB            = if ($diskInfo) { $diskInfo.SizeGiB } else { $null }
                FreeGiB            = if ($diskInfo) { $diskInfo.FreeGiB } else { $null }
                PSP                = $struct.HasPSP
                ISO                = $struct.HasISO
                Seplugins          = $struct.HasSeplugins
                CfwHints           = $struct.CfwHints
                PluginsEnabled     = $plugins.EnabledCount
                PluginsMs0Issues   = $plugins.Ms0PathIssuesCount
                PluginWarnings     = $plugins.Warnings
                PluginEntries      = $plugins.Entries
            }
        }
    } catch {
        Write-ToolkitLog -Message "Omitiendo ruta inaccesible '$root': $($_.Exception.Message)" -Level WARN -LogPath $logPath
    }
}

Write-Host "`nUnidades/rutas con estructura PSP detectada:" -ForegroundColor Cyan
if ($matches.Count -gt 0) {
    $matches | Format-Table RootPath, FileSystem, SizeGiB, FreeGiB, PSP, ISO, Seplugins, PluginsEnabled, PluginsMs0Issues -AutoSize
    foreach ($m in $matches) {
        if ($m.CfwHints.Count -gt 0) {
            Write-ToolkitLog -Message "Indicios CFW en $($m.RootPath): $($m.CfwHints -join ', ')" -Level INFO -LogPath $logPath
        }
        foreach ($w in $m.PluginWarnings) {
            Write-ToolkitLog -Message "[$($m.RootPath)] $w" -Level WARN -LogPath $logPath
        }
    }
} else {
    Write-ToolkitLog -Message "No se detectaron carpetas PSP. Confirma que la PSP Go esta en Ajustes > Conexion USB y vuelve a ejecutar." -Level WARN -LogPath $logPath
}

$reportObj = [PSCustomObject]@{
    TimestampUtc = (Get-Date).ToUniversalTime().ToString("o")
    Mode         = "read-only"
    Disks        = @($disks)
    PspMatches   = @($matches)
}
$reportObj | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $jsonPath -Encoding UTF8

Write-ToolkitLog -Message "Informe guardado en: $jsonPath" -Level INFO -LogPath $logPath
Write-ToolkitLog -Message "Log guardado en: $logPath" -Level INFO -LogPath $logPath
Write-ToolkitLog -Message "No se ha escrito ningun archivo en ninguna unidad de la PSP." -Level OK -LogPath $logPath
