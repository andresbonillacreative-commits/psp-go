[CmdletBinding()]
param(
    [ValidatePattern('^[A-Za-z]$')][string]$SourceDrive,
    [string]$SourcePath,
    [string]$RelativePath,
    [switch]$SkipHash,
    [string]$ReportsDir
)

$ErrorActionPreference = "Stop"
Import-Module (Join-Path $PSScriptRoot "lib\ToolkitCommon.psm1") -Force

$config = Get-ToolkitConfig
if (-not $RelativePath) {
    $RelativePath = $config.iso_relative_path
}
$repDir = Get-ToolkitReportsDir -CustomReportsDir $ReportsDir
$stamp = Get-Date -Format "yyyyMMdd-HHmmss"
$logPath = Join-Path $repDir "iso-audit-$stamp.log"
$csvPath = Join-Path $repDir "iso-audit-$stamp.csv"
$jsonPath = Join-Path $repDir "iso-audit-$stamp.json"

$sourceRoot = Resolve-PspSourceRoot -SourceDrive $SourceDrive -SourcePath $SourcePath
$isoRoot = Join-Path $sourceRoot $RelativePath
if (-not (Test-Path -LiteralPath $isoRoot -PathType Container)) {
    throw "No existe la carpeta de juegos: $isoRoot"
}

Write-ToolkitLog -Message "Auditoria de juegos ISO/CSO (solo lectura) en: $isoRoot" -Level INFO -LogPath $logPath

$allFiles = @(Get-ChildItem -LiteralPath $isoRoot -File -Recurse -Force -ErrorAction SilentlyContinue)
$gameItems = @()
$unexpectedFiles = @()
$isoRootNorm = [System.IO.Path]::GetFullPath($isoRoot).TrimEnd('\')

foreach ($f in $allFiles) {
    $relFromIso = $f.FullName.Substring($isoRootNorm.Length).TrimStart('\')
    $isNested = ($relFromIso.Contains('\'))
    $extLower = $f.Extension.ToLowerInvariant()

    if ($extLower -in @(".iso", ".cso")) {
        $inspect = Test-PspGameImageHeader -FilePath $f.FullName
        $issues = @($inspect.Issues)
        if ($isNested -and ($relFromIso -notmatch '^(?i)VIDEO\\')) {
            $issues += "Ubicado en subcarpeta ($relFromIso): el XMB de 6.61 PRO-C solo lee la raiz de ef0:/ISO/ salvo que uses Categories Lite configurado para ef0:"
        }

        $sha256 = ""
        if (-not $SkipHash) {
            try {
                $sha256 = (Get-FileHash -LiteralPath $f.FullName -Algorithm SHA256 -ErrorAction Stop).Hash
            } catch {
                $issues += "Error calculando SHA-256: $($_.Exception.Message)"
            }
        }

        $status = if ($inspect.HeaderValid -and $issues.Count -eq 0) { "OK" } elseif ($inspect.HeaderValid) { "WARN" } else { "INVALID" }

        $gameItems += [PSCustomObject]@{
            Name           = $f.Name
            RelativePath   = $relFromIso
            Extension      = $extLower
            FormatDetected = $inspect.FormatDetected
            HeaderValid    = $inspect.HeaderValid
            VolumeLabel    = $inspect.VolumeLabel
            SizeBytes      = $f.Length
            SizeGiB        = [math]::Round($f.Length / 1GB, 3)
            Status         = $status
            Issues         = ($issues -join "; ")
            SHA256         = $sha256
            FullPath       = $f.FullName
        }
    } else {
        $reason = switch ($extLower) {
            ".zip" { "Archivo comprimido ZIP: la PSP no lee .zip directamente; debe extraerse el .iso/.cso" }
            ".7z"  { "Archivo comprimido 7Z: la PSP no lee .7z directamente; debe extraerse el .iso/.cso" }
            ".rar" { "Archivo comprimido RAR: la PSP no lee .rar directamente; debe extraerse el .iso/.cso" }
            ".pbp" { "EBOOT.PBP ubicado en ISO/: los juegos PS1/homebrew PBP deben ir en PSP/GAME/<CARPETA>/" }
            ".chd" { "Formato CHD no soportado nativamente por el driver ISO de PRO-C" }
            ".bin" { "Formato BIN/CUE no soportado en ISO/; debe convertirse a EBOOT.PBP (PS1) o ISO/CSO (PSP)" }
            ".cue" { "Formato BIN/CUE no soportado en ISO/" }
            default { "Extension no reconocida como imagen PSP ISO/CSO" }
        }
        $unexpectedFiles += [PSCustomObject]@{
            Name         = $f.Name
            RelativePath = $relFromIso
            Extension    = $extLower
            SizeBytes    = $f.Length
            Reason       = $reason
        }
    }
}

$pluginsDiag = Get-PspPluginsDiagnostic -RootPath $sourceRoot

$duplicates = @()
if (-not $SkipHash -and $gameItems.Count -gt 1) {
    $dupGroups = @($gameItems | Where-Object { $_.SHA256 } | Group-Object -Property SHA256 | Where-Object { $_.Count -gt 1 })
    foreach ($g in $dupGroups) {
        $duplicates += [PSCustomObject]@{
            SHA256 = $g.Name
            Count  = $g.Count
            Files  = @($g.Group | ForEach-Object { $_.RelativePath })
        }
    }
}

if ($gameItems.Count -gt 0) {
    $gameItems | Export-Csv -NoTypeInformation -Encoding UTF8 -Path $csvPath
    $gameItems | Format-Table Name, FormatDetected, HeaderValid, SizeGiB, Status, Issues -AutoSize
} else {
    "Name,RelativePath,Extension,FormatDetected,HeaderValid,VolumeLabel,SizeBytes,SizeGiB,Status,Issues,SHA256,FullPath" |
        Set-Content -LiteralPath $csvPath -Encoding UTF8
    Write-ToolkitLog -Message "No se encontraron archivos .iso ni .cso dentro de $isoRoot." -Level WARN -LogPath $logPath
}

if ($duplicates.Count -gt 0) {
    Write-ToolkitLog -Message "Se detectaron $($duplicates.Count) grupos de juegos duplicados por SHA-256:" -Level WARN -LogPath $logPath
    $duplicates | Format-Table Count, SHA256, @{ Name = "Files"; Expression = { $_.Files -join " | " } } -AutoSize
}

if ($unexpectedFiles.Count -gt 0) {
    Write-ToolkitLog -Message "Se encontraron $($unexpectedFiles.Count) archivos NO ISO/CSO dentro de $isoRoot (causa frecuente de juegos invisibles):" -Level WARN -LogPath $logPath
    $unexpectedFiles | Format-Table RelativePath, Extension, Reason -AutoSize
}

foreach ($pw in $pluginsDiag.Warnings) {
    Write-ToolkitLog -Message "Diagnostico de plugins: $pw" -Level WARN -LogPath $logPath
}

$summary = [PSCustomObject]@{
    TimestampUtc     = (Get-Date).ToUniversalTime().ToString("o")
    SourceRoot       = $sourceRoot
    IsoRoot          = $isoRoot
    TotalGames       = $gameItems.Count
    ValidGames       = @($gameItems | Where-Object { $_.Status -eq "OK" }).Count
    WarnGames        = @($gameItems | Where-Object { $_.Status -eq "WARN" }).Count
    InvalidGames     = @($gameItems | Where-Object { $_.Status -eq "INVALID" }).Count
    DuplicateGroups  = @($duplicates)
    UnexpectedFiles  = @($unexpectedFiles)
    PluginsSummary   = $pluginsDiag
    Games            = @($gameItems)
}
$summary | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $jsonPath -Encoding UTF8

Write-ToolkitLog -Message "Resumen: Total=$($summary.TotalGames) | OK=$($summary.ValidGames) | WARN=$($summary.WarnGames) | INVALID=$($summary.InvalidGames) | Otros=$($unexpectedFiles.Count)" -Level INFO -LogPath $logPath
Write-ToolkitLog -Message "Informe CSV:  $csvPath" -Level INFO -LogPath $logPath
Write-ToolkitLog -Message "Informe JSON: $jsonPath" -Level INFO -LogPath $logPath
Write-ToolkitLog -Message "Solo lectura: no se renombro, movio ni modifico ningun juego." -Level OK -LogPath $logPath
