[CmdletBinding()]
param(
    [string]$WslDistro,
    [string]$ReportsDir
)

$ErrorActionPreference = "Stop"
Import-Module (Join-Path $PSScriptRoot "lib\ToolkitCommon.psm1") -Force

[void](Get-ToolkitConfig)
$repDir = Get-ToolkitReportsDir -CustomReportsDir $ReportsDir
$stamp = Get-Date -Format "yyyyMMdd-HHmmss"
$logPath = Join-Path $repDir "check-pspdev-$stamp.log"
$jsonPath = Join-Path $repDir "check-pspdev-$stamp.json"

Write-ToolkitLog -Message "Verificando entorno de compilacion PSPDEV (WSL2 + Ubuntu + PPSSPP)..." -Level INFO -LogPath $logPath

$wslCmd = Get-Command wsl.exe -ErrorAction SilentlyContinue
$wslInstalled = $false
$wslDistros = @()
$pspdevPath = ""
$pspGccVersion = ""

if ($wslCmd) {
    try {
        $statusOut = (& wsl.exe --status 2>&1 | Out-String).Trim()
        if ($LASTEXITCODE -eq 0 -and $statusOut -notmatch '(?i)no est[aá] instalado|is not installed') {
            $wslInstalled = $true
            $rawDistros = @(& wsl.exe -l -q 2>&1)
            $wslDistros = @($rawDistros | ForEach-Object { ($_ -replace "`0", "").Trim() } | Where-Object { $_ -ne "" })
        }
    } catch {
        $wslInstalled = $false
    }
}

if ($wslInstalled -and $wslDistros.Count -gt 0) {
    $distroArgs = @()
    if ($WslDistro) {
        $distroArgs += @("-d", $WslDistro)
    }
    try {
        $pspdevOut = (& wsl.exe @distroArgs -- sh -c 'test -x $HOME/pspdev/bin/psp-config && $HOME/pspdev/bin/psp-config --pspdev-path' 2>&1 | Out-String).Trim()
        if ($LASTEXITCODE -eq 0 -and $pspdevOut) {
            $pspdevPath = $pspdevOut
        }
        $gccOut = (& wsl.exe @distroArgs -- sh -c 'test -x $HOME/pspdev/bin/psp-gcc && $HOME/pspdev/bin/psp-gcc --version | head -n 1' 2>&1 | Out-String).Trim()
        if ($LASTEXITCODE -eq 0 -and $gccOut) {
            $pspGccVersion = $gccOut
        }
    } catch {
        Write-ToolkitLog -Message "No se pudo consultar PSPDEV dentro de WSL: $($_.Exception.Message)" -Level WARN -LogPath $logPath
    }
}

$ppssppCmd = Get-Command PPSSPPWindows64, PPSSPPWindows -ErrorAction SilentlyContinue | Select-Object -First 1
$gitCmd = Get-Command git -ErrorAction SilentlyContinue | Select-Object -First 1

$result = [PSCustomObject]@{
    TimestampUtc    = (Get-Date).ToUniversalTime().ToString("o")
    PowerShell      = $PSVersionTable.PSVersion.ToString()
    GitInstalled    = [bool]$gitCmd
    WslInstalled    = $wslInstalled
    WslDistros      = @($wslDistros)
    PspdevPath      = $pspdevPath
    PspGccVersion   = $pspGccVersion
    PpssppInstalled = [bool]$ppssppCmd
    ReadyToBuild    = ([bool]$pspdevPath -and [bool]$pspGccVersion)
}

$result | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $jsonPath -Encoding UTF8

Write-Host ""
[PSCustomObject]@{
    WSL2       = $result.WslInstalled
    Distros    = ($result.WslDistros -join ", ")
    PSPDEV     = if ($result.PspdevPath) { $result.PspdevPath } else { "No instalado" }
    PSP_GCC    = if ($result.PspGccVersion) { $result.PspGccVersion } else { "No instalado" }
    PPSSPP     = $result.PpssppInstalled
    ReadyBuild = $result.ReadyToBuild
} | Format-List

if (-not $result.ReadyToBuild) {
    Write-ToolkitLog -Message "Entorno PSPDEV incompleto. Consulta docs/DEV_ENVIRONMENT.md para instalar WSL2 + Ubuntu + PSPDEV oficial." -Level WARN -LogPath $logPath
} else {
    Write-ToolkitLog -Message "Entorno PSPDEV listo para compilar launcher/." -Level OK -LogPath $logPath
}
Write-ToolkitLog -Message "Informe guardado en: $jsonPath" -Level INFO -LogPath $logPath
