[CmdletBinding()]
param(
    [ValidatePattern('^[A-Za-z]$')][string]$SourceDrive,
    [string]$SourcePath,
    [Parameter(Mandatory = $true)][string]$BackupPath,
    [string]$ReportsDir
)

$ErrorActionPreference = "Stop"
Import-Module (Join-Path $PSScriptRoot "lib\ToolkitCommon.psm1") -Force

[void](Get-ToolkitConfig)
$repDir = Get-ToolkitReportsDir -CustomReportsDir $ReportsDir
$stamp = Get-Date -Format "yyyyMMdd-HHmmss"
$logPath = Join-Path $repDir "verify-backup-$stamp.log"
$jsonPath = Join-Path $repDir "verify-backup-$stamp.json"

$source = Resolve-PspSourceRoot -SourceDrive $SourceDrive -SourcePath $SourcePath
$backup = [System.IO.Path]::GetFullPath($BackupPath)
if (-not (Test-Path -LiteralPath $backup -PathType Container)) {
    throw "No existe la carpeta de respaldo: $backup"
}

function Get-FileInventory {
    param(
        [Parameter(Mandatory = $true)][string]$RootPath,
        [string]$ActivityLabel
    )
    $normRoot = [System.IO.Path]::GetFullPath($RootPath).TrimEnd('\')
    $files = @(Get-ChildItem -LiteralPath $normRoot -File -Recurse -Force -ErrorAction SilentlyContinue |
        Where-Object {
            $rel = $_.FullName.Substring($normRoot.Length).TrimStart('\')
            ($rel -notmatch '^(?i)(System Volume Information|\$RECYCLE\.BIN)\\') -and
            ($rel -ine "backup-robocopy.log")
        })

    $results = @()
    $total = $files.Count
    $idx = 0
    $canUseProgress = $false
    try {
        $canUseProgress = (-not [Console]::IsOutputRedirected) -and ($null -ne $Host.UI.RawUI)
    } catch {
        $canUseProgress = $false
    }

    foreach ($f in $files) {
        $idx++
        if ($canUseProgress -and $total -gt 0) {
            try {
                Write-Progress -Activity $ActivityLabel -Status "$idx / $total - $($f.Name)" -PercentComplete ([int](($idx / $total) * 100))
            } catch {
                $canUseProgress = $false
            }
        }
        $rel = $f.FullName.Substring($normRoot.Length).TrimStart('\')
        $hash = (Get-FileHash -LiteralPath $f.FullName -Algorithm SHA256).Hash
        $results += [PSCustomObject]@{
            Relative = $rel
            Length   = [int64]$f.Length
            Hash     = $hash
        }
    }
    if ($canUseProgress) {
        try { Write-Progress -Activity $ActivityLabel -Completed } catch {}
    }
    return @($results)
}

Write-ToolkitLog -Message "Verificando integridad SHA-256: $source <-> $backup" -Level INFO -LogPath $logPath
$src = @(Get-FileInventory -RootPath $source -ActivityLabel "Calculando SHA-256 en origen")
$dst = @(Get-FileInventory -RootPath $backup -ActivityLabel "Calculando SHA-256 en respaldo")

$diff = @()
if ($src.Count -gt 0 -or $dst.Count -gt 0) {
    $diff = @(Compare-Object -ReferenceObject $src -DifferenceObject $dst -Property Relative, Length, Hash)
}

$resultObj = [PSCustomObject]@{
    TimestampUtc    = (Get-Date).ToUniversalTime().ToString("o")
    SourceRoot      = $source
    BackupRoot      = $backup
    SourceFileCount = $src.Count
    BackupFileCount = $dst.Count
    Match           = ($diff.Count -eq 0)
    DifferenceCount = $diff.Count
    Differences     = @($diff)
}
$resultObj | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath $jsonPath -Encoding UTF8

if ($diff.Count -gt 0) {
    $diff | Format-Table Relative, Length, SideIndicator -AutoSize
    Write-ToolkitLog -Message "Se detectaron $($diff.Count) diferencias. No borres nada de la PSP; revisa $jsonPath" -Level WARN -LogPath $logPath
    exit 2
}

Write-ToolkitLog -Message "Inventario ($($src.Count) archivos) y hashes SHA-256 coinciden al 100%." -Level OK -LogPath $logPath
Write-ToolkitLog -Message "Informe guardado en: $jsonPath" -Level INFO -LogPath $logPath
