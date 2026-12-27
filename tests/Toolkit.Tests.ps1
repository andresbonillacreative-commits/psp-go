$repoRoot = Split-Path -Parent $PSScriptRoot
$scriptsDir = Join-Path $repoRoot "scripts"
Import-Module (Join-Path $scriptsDir "lib\ToolkitCommon.psm1") -Force

function New-SyntheticIso {
    param(
        [Parameter(Mandatory = $true)][string]$Path,
        [string]$VolumeLabel = "PSP_GAME_TEST"
    )
    $bytes = New-Object byte[] 36864
    $magic = [System.Text.Encoding]::ASCII.GetBytes("CD001")
    [Array]::Copy($magic, 0, $bytes, 32769, $magic.Length)
    $labelBytes = [System.Text.Encoding]::ASCII.GetBytes($VolumeLabel.PadRight(32).Substring(0, 32))
    [Array]::Copy($labelBytes, 0, $bytes, 32808, 32)
    [System.IO.File]::WriteAllBytes($Path, $bytes)
}

function New-SyntheticCso {
    param(
        [Parameter(Mandatory = $true)][string]$Path
    )
    $bytes = New-Object byte[] 64
    $magic = [System.Text.Encoding]::ASCII.GetBytes("CISO")
    [Array]::Copy($magic, 0, $bytes, 0, 4)
    [Array]::Copy([System.BitConverter]::GetBytes([uint64]1048576), 0, $bytes, 8, 8)
    [Array]::Copy([System.BitConverter]::GetBytes([uint32]2048), 0, $bytes, 16, 4)
    [System.IO.File]::WriteAllBytes($Path, $bytes)
}

Describe "ToolkitCommon - Configuracion y seguridad" {
    It "Carga config/toolkit.json con banderas de seguridad activas" {
        $cfg = Get-ToolkitConfig
        $cfg.device | Should Be "Sony PSP Go N1000"
        $cfg.psp_internal_mount_label | Should Be "ef0:"
        $cfg.safety.allow_flash_write | Should Be $false
        $cfg.safety.allow_ipl_write | Should Be $false
        $cfg.safety.allow_device_delete | Should Be $false
    }
}

Describe "ToolkitCommon - Estructura PSP y diagnostico de plugins PSP Go" {
    It "Detecta estructura PSP, pistas CFW y errores ms0:/ en seplugins" {
        $mockRoot = Join-Path $TestDrive "mock_psp"
        New-Item -ItemType Directory -Force -Path (Join-Path $mockRoot "PSP\GAME\PROUPDATE") | Out-Null
        New-Item -ItemType Directory -Force -Path (Join-Path $mockRoot "ISO") | Out-Null
        New-Item -ItemType Directory -Force -Path (Join-Path $mockRoot "seplugins") | Out-Null

        @(
            "ms0:/seplugins/category_lite.prx 1"
            "ef0:/seplugins/missing_plugin.prx 1"
            "ef0:/seplugins/disabled.prx 0"
        ) | Set-Content -Path (Join-Path $mockRoot "seplugins\vsh.txt") -Encoding ASCII

        $struct = Test-PspStructure -RootPath $mockRoot
        $struct.IsPspLike | Should Be $true
        $struct.HasPSP | Should Be $true
        $struct.HasISO | Should Be $true
        $struct.CfwHints -contains "PROUPDATE" | Should Be $true

        $diag = Get-PspPluginsDiagnostic -RootPath $mockRoot
        $diag.HasSeplugins | Should Be $true
        $diag.TotalEntries | Should Be 3
        $diag.EnabledCount | Should Be 2
        $diag.Ms0PathIssuesCount | Should Be 1
        $diag.Warnings.Count | Should BeGreaterThan 0
    }
}

Describe "ToolkitCommon - Validacion binaria de imagenes ISO y CSO" {
    It "Valida una imagen ISO9660 correcta" {
        $isoPath = Join-Path $TestDrive "valid_game.iso"
        New-SyntheticIso -Path $isoPath -VolumeLabel "ULUS10041"
        $res = Test-PspGameImageHeader -FilePath $isoPath
        $res.FormatDetected | Should Be "ISO9660"
        $res.HeaderValid | Should Be $true
        $res.VolumeLabel | Should Be "ULUS10041"
        $res.Issues.Count | Should Be 0
    }

    It "Valida una imagen CSO correcta" {
        $csoPath = Join-Path $TestDrive "valid_game.cso"
        New-SyntheticCso -Path $csoPath
        $res = Test-PspGameImageHeader -FilePath $csoPath
        $res.FormatDetected | Should Be "CSO"
        $res.HeaderValid | Should Be $true
        $res.Issues.Count | Should Be 0
    }

    It "Marca como invalido un archivo .iso corrupto y detecta doble extension" {
        $badPath = Join-Path $TestDrive "corrupt.iso.iso"
        [System.IO.File]::WriteAllBytes($badPath, (New-Object byte[] 40000))
        $res = Test-PspGameImageHeader -FilePath $badPath
        $res.HeaderValid | Should Be $false
        ($res.Issues -join " ") | Should Match "CD001"
        ($res.Issues -join " ") | Should Match "Doble extension"
    }
}

Describe "Scripts end-to-end en entorno simulado (sin PSP conectada)" {
    It "01-detect-psp.ps1 genera reporte JSON y log en modo solo lectura" {
        $mockRoot = Join-Path $TestDrive "e2e_psp"
        $repDir = Join-Path $TestDrive "reports_01"
        New-Item -ItemType Directory -Force -Path (Join-Path $mockRoot "PSP\GAME") | Out-Null
        New-Item -ItemType Directory -Force -Path (Join-Path $mockRoot "ISO") | Out-Null

        & (Join-Path $scriptsDir "01-detect-psp.ps1") -InspectPath $mockRoot -ReportsDir $repDir
        @(Get-ChildItem -Path $repDir -Filter "detect-psp-*.json").Count | Should Be 1
        @(Get-ChildItem -Path $repDir -Filter "detect-psp-*.log").Count | Should Be 1
    }

    It "02-backup-psp.ps1 respeta -WhatIf sin crear destino" {
        $mockRoot = Join-Path $TestDrive "e2e_src_whatif"
        $destDir = Join-Path $TestDrive "e2e_dst_whatif"
        $repDir = Join-Path $TestDrive "reports_02_whatif"
        New-Item -ItemType Directory -Force -Path (Join-Path $mockRoot "PSP") | Out-Null

        & (Join-Path $scriptsDir "02-backup-psp.ps1") -SourcePath $mockRoot -Destination $destDir -ReportsDir $repDir -WhatIf
        Test-Path -LiteralPath $destDir | Should Be $false
    }

    It "02-backup-psp.ps1 respalda y 04-verify-backup.ps1 confirma SHA-256 al 100%" {
        $mockRoot = Join-Path $TestDrive "e2e_src_copy"
        $destDir = Join-Path $TestDrive "e2e_dst_copy"
        $repDir = Join-Path $TestDrive "reports_02_04"
        New-Item -ItemType Directory -Force -Path (Join-Path $mockRoot "PSP\SAVEDATA") | Out-Null
        New-Item -ItemType Directory -Force -Path (Join-Path $mockRoot "ISO") | Out-Null
        "save-data-test" | Set-Content -Path (Join-Path $mockRoot "PSP\SAVEDATA\DATA.BIN") -Encoding ASCII
        New-SyntheticIso -Path (Join-Path $mockRoot "ISO\TestGame.iso")

        & (Join-Path $scriptsDir "02-backup-psp.ps1") -SourcePath $mockRoot -Destination $destDir -ReportsDir $repDir -SkipInteractiveConfirm
        Test-Path -LiteralPath (Join-Path $destDir "ISO\TestGame.iso") | Should Be $true

        & (Join-Path $scriptsDir "04-verify-backup.ps1") -SourcePath $mockRoot -BackupPath $destDir -ReportsDir $repDir
        $LASTEXITCODE | Should Be 0
        $verifyJson = Get-ChildItem -Path $repDir -Filter "verify-backup-*.json" | Select-Object -First 1
        $vData = Get-Content -LiteralPath $verifyJson.FullName -Raw | ConvertFrom-Json
        $vData.Match | Should Be $true
        $vData.SourceFileCount | Should Be 2
    }

    It "03-audit-iso.ps1 detecta ISO valida, subcarpeta anidada y archivo ZIP no soportado" {
        $mockRoot = Join-Path $TestDrive "e2e_iso_audit"
        $repDir = Join-Path $TestDrive "reports_03"
        New-Item -ItemType Directory -Force -Path (Join-Path $mockRoot "ISO\NestedFolder") | Out-Null
        New-SyntheticIso -Path (Join-Path $mockRoot "ISO\GoodGame.iso")
        New-SyntheticIso -Path (Join-Path $mockRoot "ISO\NestedFolder\HiddenGame.iso")
        "fake zip" | Set-Content -Path (Join-Path $mockRoot "ISO\Unextracted.zip") -Encoding ASCII

        & (Join-Path $scriptsDir "03-audit-iso.ps1") -SourcePath $mockRoot -ReportsDir $repDir
        $auditJson = Get-ChildItem -Path $repDir -Filter "iso-audit-*.json" | Select-Object -First 1
        $aData = Get-Content -LiteralPath $auditJson.FullName -Raw | ConvertFrom-Json
        $aData.TotalGames | Should Be 2
        $aData.ValidGames | Should Be 1
        $aData.WarnGames | Should Be 1
        $aData.UnexpectedFiles.Count | Should Be 1
    }

    It "05-ark5-preflight.ps1 detecta cuando falta respaldo verificado y cuando ya existe" {
        $mockRoot = Join-Path $TestDrive "e2e_ark5"
        $repDirEmpty = Join-Path $TestDrive "reports_05_empty"
        $repDirOk = Join-Path $TestDrive "reports_05_ok"
        New-Item -ItemType Directory -Force -Path (Join-Path $mockRoot "PSP") | Out-Null
        New-Item -ItemType Directory -Force -Path $repDirOk | Out-Null

        & (Join-Path $scriptsDir "05-ark5-preflight.ps1") -SourcePath $mockRoot -ReportsDir $repDirEmpty
        $rEmpty = Get-Content -LiteralPath (Get-ChildItem -Path $repDirEmpty -Filter "ark5-preflight-*.json" | Select-Object -First 1).FullName -Raw | ConvertFrom-Json
        $rEmpty.AutomatedReady | Should Be $false

        '{"Match": true}' | Set-Content -Path (Join-Path $repDirOk "verify-backup-20261227-000000.json") -Encoding UTF8
        & (Join-Path $scriptsDir "05-ark5-preflight.ps1") -SourcePath $mockRoot -ReportsDir $repDirOk
        $rOk = Get-Content -LiteralPath (Get-ChildItem -Path $repDirOk -Filter "ark5-preflight-*.json" | Select-Object -First 1).FullName -Raw | ConvertFrom-Json
        $rOk.AutomatedReady | Should Be $true
    }

    It "06-check-pspdev.ps1 ejecuta sin errores y genera reporte JSON" {
        $repDir = Join-Path $TestDrive "reports_06"
        & (Join-Path $scriptsDir "06-check-pspdev.ps1") -ReportsDir $repDir
        @(Get-ChildItem -Path $repDir -Filter "check-pspdev-*.json").Count | Should Be 1
    }
}
