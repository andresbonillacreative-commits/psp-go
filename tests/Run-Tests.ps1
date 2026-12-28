[CmdletBinding()]
param()

$ErrorActionPreference = "Stop"
$repoRoot = Split-Path -Parent $PSScriptRoot
$scriptsDir = Join-Path $repoRoot "scripts"
Import-Module (Join-Path $scriptsDir "lib\ToolkitCommon.psm1") -Force

$passed = 0
$failed = 0
$tempRoot = Join-Path ([System.IO.Path]::GetTempPath()) ("pspgo-toolkit-tests-" + [Guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Force -Path $tempRoot | Out-Null

function Assert-True {
    param([bool]$Condition, [string]$Message)
    if (-not $Condition) { throw "Assertion failed: $Message" }
}

function Assert-Equal {
    param($Actual, $Expected, [string]$Message)
    if ($Actual -ne $Expected) { throw "Assertion failed ($Message): expected '$Expected', got '$Actual'" }
}

function Invoke-TestCase {
    param([string]$Name, [scriptblock]$Body)
    try {
        & $Body
        $script:passed++
        Write-Host "[PASS] $Name" -ForegroundColor Green
    } catch {
        $script:failed++
        Write-Host "[FAIL] $Name -> $($_.Exception.Message)" -ForegroundColor Red
    }
}

function New-SyntheticIso {
    param([string]$Path, [string]$VolumeLabel = "PSP_GAME_TEST", [string]$SystemId = "PSP GAME")
    $bytes = New-Object byte[] 36864
    $magic = [System.Text.Encoding]::ASCII.GetBytes("CD001")
    [Array]::Copy($magic, 0, $bytes, 32769, $magic.Length)
    $sysBytes = [System.Text.Encoding]::ASCII.GetBytes($SystemId.PadRight(32).Substring(0, 32))
    [Array]::Copy($sysBytes, 0, $bytes, 32776, 32)
    $labelBytes = [System.Text.Encoding]::ASCII.GetBytes($VolumeLabel.PadRight(32).Substring(0, 32))
    [Array]::Copy($labelBytes, 0, $bytes, 32808, 32)
    [System.IO.File]::WriteAllBytes($Path, $bytes)
}

function New-SyntheticCso {
    param([string]$Path)
    $bytes = New-Object byte[] 64
    $magic = [System.Text.Encoding]::ASCII.GetBytes("CISO")
    [Array]::Copy($magic, 0, $bytes, 0, 4)
    [Array]::Copy([System.BitConverter]::GetBytes([uint64]1048576), 0, $bytes, 8, 8)
    [Array]::Copy([System.BitConverter]::GetBytes([uint32]2048), 0, $bytes, 16, 4)
    [System.IO.File]::WriteAllBytes($Path, $bytes)
}

try {
    Invoke-TestCase "ToolkitCommon carga config/toolkit.json con banderas de seguridad" {
        $cfg = Get-ToolkitConfig
        Assert-Equal $cfg.device "Sony PSP Go N1000" "device"
        Assert-Equal $cfg.psp_internal_mount_label "ef0:" "mount"
        Assert-True (-not $cfg.safety.allow_flash_write) "allow_flash_write=false"
        Assert-True (-not $cfg.safety.allow_ipl_write) "allow_ipl_write=false"
        Assert-True (-not $cfg.safety.allow_device_delete) "allow_device_delete=false"
    }

    Invoke-TestCase "ToolkitCommon detecta estructura PSP, pistas CFW y errores ms0:/ en PSP Go" {
        $mockRoot = Join-Path $tempRoot "mock_psp"
        New-Item -ItemType Directory -Force -Path (Join-Path $mockRoot "PSP\GAME\PROUPDATE") | Out-Null
        New-Item -ItemType Directory -Force -Path (Join-Path $mockRoot "ISO") | Out-Null
        New-Item -ItemType Directory -Force -Path (Join-Path $mockRoot "seplugins") | Out-Null
        @(
            "ms0:/seplugins/category_lite.prx 1"
            "ef0:/seplugins/missing_plugin.prx 1"
            "ef0:/seplugins/disabled.prx 0"
        ) | Set-Content -Path (Join-Path $mockRoot "seplugins\vsh.txt") -Encoding ASCII

        $struct = Test-PspStructure -RootPath $mockRoot
        Assert-True $struct.IsPspLike "IsPspLike"
        Assert-True ($struct.CfwHints -contains "PROUPDATE") "PROUPDATE hint"

        $diag = Get-PspPluginsDiagnostic -RootPath $mockRoot
        Assert-Equal $diag.TotalEntries 3 "TotalEntries"
        Assert-Equal $diag.EnabledCount 2 "EnabledCount"
        Assert-Equal $diag.Ms0PathIssuesCount 1 "Ms0PathIssuesCount"
        Assert-True ($diag.Warnings.Count -gt 0) "Plugin warnings present"
    }

    Invoke-TestCase "Test-PspGameImageHeader valida ISO9660 y CSO correctos" {
        $isoPath = Join-Path $tempRoot "valid_game.iso"
        New-SyntheticIso -Path $isoPath -VolumeLabel "ULUS10041"
        $rIso = Test-PspGameImageHeader -FilePath $isoPath
        Assert-Equal $rIso.FormatDetected "ISO9660" "ISO format"
        Assert-True $rIso.HeaderValid "ISO valid"
        Assert-Equal $rIso.VolumeLabel "ULUS10041" "ISO label"
        Assert-Equal $rIso.Issues.Count 0 "ISO issues"

        $csoPath = Join-Path $tempRoot "valid_game.cso"
        New-SyntheticCso -Path $csoPath
        $rCso = Test-PspGameImageHeader -FilePath $csoPath
        Assert-Equal $rCso.FormatDetected "CSO" "CSO format"
        Assert-True $rCso.HeaderValid "CSO valid"
        Assert-Equal $rCso.Issues.Count 0 "CSO issues"
    }

    Invoke-TestCase "Test-PspGameImageHeader detecta ISO corrupta, WIN32 no-PSP y doble extension" {
        $badPath = Join-Path $tempRoot "corrupt.iso.iso"
        [System.IO.File]::WriteAllBytes($badPath, (New-Object byte[] 40000))
        $rBad = Test-PspGameImageHeader -FilePath $badPath
        Assert-True (-not $rBad.HeaderValid) "corrupt ISO invalid"
        Assert-True (($rBad.Issues -join " ") -match "CD001") "missing CD001"
        Assert-True (($rBad.Issues -join " ") -match "Doble extension") "double extension"

        $winPath = Join-Path $tempRoot "pc_installer.iso"
        New-SyntheticIso -Path $winPath -VolumeLabel "MY HERO" -SystemId "WIN32"
        $rWin = Test-PspGameImageHeader -FilePath $winPath
        Assert-True (-not $rWin.HeaderValid) "WIN32 ISO invalid for PSP"
        Assert-True (($rWin.Issues -join " ") -match "WIN32") "detects WIN32 SystemId"
    }

    Invoke-TestCase "01-detect-psp.ps1 genera JSON y log en modo solo lectura" {
        $mockRoot = Join-Path $tempRoot "e2e_psp_01"
        $repDir = Join-Path $tempRoot "reports_01"
        New-Item -ItemType Directory -Force -Path (Join-Path $mockRoot "PSP\GAME") | Out-Null
        New-Item -ItemType Directory -Force -Path (Join-Path $mockRoot "ISO") | Out-Null

        & (Join-Path $scriptsDir "01-detect-psp.ps1") -InspectPath $mockRoot -ReportsDir $repDir | Out-Null
        Assert-Equal (@(Get-ChildItem -Path $repDir -Filter "detect-psp-*.json").Count) 1 "json report"
        Assert-Equal (@(Get-ChildItem -Path $repDir -Filter "detect-psp-*.log").Count) 1 "log report"
    }

    Invoke-TestCase "02-backup-psp.ps1 respeta -WhatIf sin crear destino" {
        $mockRoot = Join-Path $tempRoot "e2e_src_whatif"
        $destDir = Join-Path $tempRoot "e2e_dst_whatif"
        $repDir = Join-Path $tempRoot "reports_02_whatif"
        New-Item -ItemType Directory -Force -Path (Join-Path $mockRoot "PSP") | Out-Null

        & (Join-Path $scriptsDir "02-backup-psp.ps1") -SourcePath $mockRoot -Destination $destDir -ReportsDir $repDir -WhatIf | Out-Null
        Assert-True (-not (Test-Path -LiteralPath $destDir)) "dest not created on WhatIf"
    }

    Invoke-TestCase "02-backup-psp.ps1 respalda y 04-verify-backup.ps1 confirma SHA-256 al 100%" {
        $mockRoot = Join-Path $tempRoot "e2e_src_copy"
        $destDir = Join-Path $tempRoot "e2e_dst_copy"
        $repDir = Join-Path $tempRoot "reports_02_04"
        New-Item -ItemType Directory -Force -Path (Join-Path $mockRoot "PSP\SAVEDATA") | Out-Null
        New-Item -ItemType Directory -Force -Path (Join-Path $mockRoot "ISO") | Out-Null
        "save-data-test" | Set-Content -Path (Join-Path $mockRoot "PSP\SAVEDATA\DATA.BIN") -Encoding ASCII
        New-SyntheticIso -Path (Join-Path $mockRoot "ISO\TestGame.iso")

        & (Join-Path $scriptsDir "02-backup-psp.ps1") -SourcePath $mockRoot -Destination $destDir -ReportsDir $repDir -SkipInteractiveConfirm | Out-Null
        Assert-True (Test-Path -LiteralPath (Join-Path $destDir "ISO\TestGame.iso")) "ISO copied"

        & (Join-Path $scriptsDir "04-verify-backup.ps1") -SourcePath $mockRoot -BackupPath $destDir -ReportsDir $repDir | Out-Null
        $verifyJson = Get-ChildItem -Path $repDir -Filter "verify-backup-*.json" | Select-Object -First 1
        $vData = Get-Content -LiteralPath $verifyJson.FullName -Raw | ConvertFrom-Json
        Assert-True ([bool]$vData.Match) "SHA-256 match"
        Assert-Equal $vData.SourceFileCount 2 "SourceFileCount"
    }

    Invoke-TestCase "03-audit-iso.ps1 detecta ISO valida, subcarpeta anidada y archivo ZIP no soportado" {
        $mockRoot = Join-Path $tempRoot "e2e_iso_audit"
        $repDir = Join-Path $tempRoot "reports_03"
        New-Item -ItemType Directory -Force -Path (Join-Path $mockRoot "ISO\NestedFolder") | Out-Null
        New-SyntheticIso -Path (Join-Path $mockRoot "ISO\GoodGame.iso")
        New-SyntheticIso -Path (Join-Path $mockRoot "ISO\NestedFolder\HiddenGame.iso")
        "fake zip" | Set-Content -Path (Join-Path $mockRoot "ISO\Unextracted.zip") -Encoding ASCII

        & (Join-Path $scriptsDir "03-audit-iso.ps1") -SourcePath $mockRoot -ReportsDir $repDir | Out-Null
        $auditJson = Get-ChildItem -Path $repDir -Filter "iso-audit-*.json" | Select-Object -First 1
        $aData = Get-Content -LiteralPath $auditJson.FullName -Raw | ConvertFrom-Json
        Assert-Equal $aData.TotalGames 2 "TotalGames"
        Assert-Equal $aData.ValidGames 1 "ValidGames"
        Assert-Equal $aData.WarnGames 1 "WarnGames"
        Assert-Equal $aData.UnexpectedFiles.Count 1 "UnexpectedFiles"
    }

    Invoke-TestCase "05-ark5-preflight.ps1 valida requisito de respaldo verificado" {
        $mockRoot = Join-Path $tempRoot "e2e_ark5"
        $repDirEmpty = Join-Path $tempRoot "reports_05_empty"
        $repDirOk = Join-Path $tempRoot "reports_05_ok"
        New-Item -ItemType Directory -Force -Path (Join-Path $mockRoot "PSP") | Out-Null
        New-Item -ItemType Directory -Force -Path $repDirOk | Out-Null

        & (Join-Path $scriptsDir "05-ark5-preflight.ps1") -SourcePath $mockRoot -ReportsDir $repDirEmpty | Out-Null
        $rEmpty = Get-Content -LiteralPath (Get-ChildItem -Path $repDirEmpty -Filter "ark5-preflight-*.json" | Select-Object -First 1).FullName -Raw | ConvertFrom-Json
        Assert-True (-not $rEmpty.AutomatedReady) "Not ready without verified backup"

        '{"Match": true}' | Set-Content -Path (Join-Path $repDirOk "verify-backup-20261227-000000.json") -Encoding UTF8
        & (Join-Path $scriptsDir "05-ark5-preflight.ps1") -SourcePath $mockRoot -ReportsDir $repDirOk | Out-Null
        $rOk = Get-Content -LiteralPath (Get-ChildItem -Path $repDirOk -Filter "ark5-preflight-*.json" | Select-Object -First 1).FullName -Raw | ConvertFrom-Json
        Assert-True ([bool]$rOk.AutomatedReady) "Ready with verified backup"
    }

    Invoke-TestCase "06-check-pspdev.ps1 ejecuta sin errores y genera reporte JSON" {
        $repDir = Join-Path $tempRoot "reports_06"
        & (Join-Path $scriptsDir "06-check-pspdev.ps1") -ReportsDir $repDir | Out-Null
        Assert-Equal (@(Get-ChildItem -Path $repDir -Filter "check-pspdev-*.json").Count) 1 "pspdev json report"
    }
} finally {
    if (Test-Path -LiteralPath $tempRoot) {
        Remove-Item -LiteralPath $tempRoot -Recurse -Force -ErrorAction SilentlyContinue
    }
}

Write-Host "`nResultado pruebas: Passed=$passed | Failed=$failed" -ForegroundColor Cyan
if ($failed -gt 0) { exit 1 }
exit 0
