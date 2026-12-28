Set-StrictMode -Version Latest

function Get-ToolkitRoot {
    [CmdletBinding()]
    param()
    return (Split-Path -Parent (Split-Path -Parent $PSScriptRoot))
}

function Get-ToolkitConfig {
    [CmdletBinding()]
    param(
        [string]$ConfigPath
    )
    if (-not $ConfigPath) {
        $ConfigPath = Join-Path (Get-ToolkitRoot) "config\toolkit.json"
    }
    if (-not (Test-Path -LiteralPath $ConfigPath)) {
        throw "No se encontro el archivo de configuracion: $ConfigPath"
    }
    $cfg = Get-Content -LiteralPath $ConfigPath -Raw -Encoding UTF8 | ConvertFrom-Json
    if ($cfg.safety.allow_flash_write -or $cfg.safety.allow_ipl_write -or $cfg.safety.allow_device_delete) {
        throw "Configuracion insegura detectada en toolkit.json: las operaciones destructivas o de flash deben permanecer deshabilitadas."
    }
    return $cfg
}

function Get-ToolkitReportsDir {
    [CmdletBinding()]
    param(
        [string]$CustomReportsDir
    )
    $dir = if ($CustomReportsDir) { $CustomReportsDir } else { Join-Path (Get-ToolkitRoot) "reports" }
    if (-not (Test-Path -LiteralPath $dir)) {
        New-Item -ItemType Directory -Force -Path $dir | Out-Null
    }
    return [System.IO.Path]::GetFullPath($dir)
}

function Write-ToolkitLog {
    [CmdletBinding()]
    param(
        [Parameter(Mandatory = $true)][string]$Message,
        [ValidateSet("INFO", "WARN", "ERROR", "OK")][string]$Level = "INFO",
        [string]$LogPath,
        [switch]$Quiet
    )
    $stamp = Get-Date -Format "yyyy-MM-dd HH:mm:ss"
    $line = "[$stamp] [$Level] $Message"
    if ($LogPath) {
        $parent = Split-Path -Parent $LogPath
        if ($parent -and -not (Test-Path -LiteralPath $parent)) {
            New-Item -ItemType Directory -Force -Path $parent | Out-Null
        }
        Add-Content -LiteralPath $LogPath -Value $line -Encoding UTF8
    }
    if (-not $Quiet) {
        switch ($Level) {
            "OK"    { Write-Host $Message -ForegroundColor Green }
            "WARN"  { Write-Warning $Message }
            "ERROR" { Write-Host $Message -ForegroundColor Red }
            default { Write-Host $Message }
        }
    }
}

function Resolve-PspSourceRoot {
    [CmdletBinding()]
    param(
        [string]$SourceDrive,
        [string]$SourcePath
    )
    if ($SourcePath) {
        $full = [System.IO.Path]::GetFullPath($SourcePath)
        if (-not (Test-Path -LiteralPath $full -PathType Container)) {
            throw "No existe la ruta origen: $full"
        }
        return $full
    }
    if (-not $SourceDrive) {
        throw "Debes indicar -SourceDrive (ej. E) o -SourcePath."
    }
    if ($SourceDrive -notmatch '^[A-Za-z]:?\\?$') {
        throw "Letra de unidad invalida: '$SourceDrive'. Usa una sola letra (ej. E)."
    }
    $letter = $SourceDrive.Substring(0, 1).ToUpperInvariant()
    $root = "${letter}:\"
    if (-not (Test-Path -LiteralPath $root)) {
        throw "No existe la unidad $root"
    }
    return $root
}

function Test-PspStructure {
    [CmdletBinding()]
    param(
        [Parameter(Mandatory = $true)][string]$RootPath
    )
    $pspDir = Join-Path $RootPath "PSP"
    $isoDir = Join-Path $RootPath "ISO"
    $sepluginsDir = Join-Path $RootPath "seplugins"
    $gameDir = Join-Path $pspDir "GAME"
    $saveDir = Join-Path $pspDir "SAVEDATA"
    $sysDir = Join-Path $pspDir "SYSTEM"

    $hasPsp = Test-Path -LiteralPath $pspDir -PathType Container
    $hasIso = Test-Path -LiteralPath $isoDir -PathType Container
    $hasSeplugins = Test-Path -LiteralPath $sepluginsDir -PathType Container
    $hasGame = Test-Path -LiteralPath $gameDir -PathType Container
    $hasSave = Test-Path -LiteralPath $saveDir -PathType Container
    $hasSys = Test-Path -LiteralPath $sysDir -PathType Container

    $cfwHints = @()
    if ($hasGame) {
        $gameEntries = @(Get-ChildItem -LiteralPath $gameDir -Directory -ErrorAction SilentlyContinue)
        foreach ($entry in $gameEntries) {
            if ($entry.Name -match '(?i)PROUPDATE|FastRecovery|PRO[-_]?C|CIPL|ARK|Infinity|Chronoswitch') {
                $cfwHints += $entry.Name
            }
        }
    }
    $versionTxt = Join-Path $sepluginsDir "version.txt"
    if (Test-Path -LiteralPath $versionTxt) {
        $cfwHints += "seplugins/version.txt"
    }

    return [PSCustomObject]@{
        RootPath      = $RootPath
        IsPspLike     = ($hasPsp -or $hasIso -or $hasSeplugins)
        HasPSP        = $hasPsp
        HasISO        = $hasIso
        HasSeplugins  = $hasSeplugins
        HasGame       = $hasGame
        HasSavedata   = $hasSave
        HasSystem     = $hasSys
        CfwHints      = @($cfwHints)
    }
}

function Get-PspPluginsDiagnostic {
    [CmdletBinding()]
    param(
        [Parameter(Mandatory = $true)][string]$RootPath
    )
    $sepluginsDir = Join-Path $RootPath "seplugins"
    $pluginFiles = @("vsh.txt", "game.txt", "pops.txt")
    $entries = @()
    $warnings = @()

    if (-not (Test-Path -LiteralPath $sepluginsDir -PathType Container)) {
        return [PSCustomObject]@{
            HasSeplugins       = $false
            TotalEntries       = 0
            EnabledCount       = 0
            Ms0PathIssuesCount = 0
            Entries            = @()
            Warnings           = @()
        }
    }

    foreach ($pf in $pluginFiles) {
        $fullPath = Join-Path $sepluginsDir $pf
        if (-not (Test-Path -LiteralPath $fullPath -PathType Leaf)) { continue }
        $lines = @(Get-Content -LiteralPath $fullPath -ErrorAction SilentlyContinue)
        foreach ($rawLine in $lines) {
            $line = $rawLine.Trim()
            if (-not $line -or $line.StartsWith("#") -or $line.StartsWith("//")) { continue }

            $parts = $line -split '\s+'
            $pluginPath = $parts[0]
            $enabled = ($parts.Length -ge 2 -and $parts[1] -eq "1")
            $usesMs0 = ($pluginPath -match '^(?i)ms0:/')
            $usesEf0 = ($pluginPath -match '^(?i)ef0:/')

            $relativePrx = $pluginPath -replace '^(?i)(ef0|ms0):/+', ''
            $expectedLocalPath = Join-Path $RootPath ($relativePrx -replace '/', '\')
            $fileExists = Test-Path -LiteralPath $expectedLocalPath -PathType Leaf

            $issues = @()
            if ($usesMs0) {
                $issues += "Usa ms0:/ en lugar de ef0:/ (en PSP Go memoria interna debe ser ef0:/)"
            }
            if ($enabled -and -not $fileExists) {
                $issues += "Plugin habilitado pero el archivo .prx no existe en la memoria interna"
            }
            if ($enabled -and $pluginPath -match '(?i)category_lite|categories') {
                $issues += "Plugin de categorias activo: puede ocultar ISOs si no estan en carpetas CAT_* o si el modo no coincide"
            }

            $entries += [PSCustomObject]@{
                ConfigFile = $pf
                PluginPath = $pluginPath
                Enabled    = $enabled
                UsesMs0    = $usesMs0
                UsesEf0    = $usesEf0
                FileExists = $fileExists
                Issues     = ($issues -join "; ")
            }
        }
    }

    $enabledEntries = @($entries | Where-Object { $_.Enabled })
    $ms0Issues = @($entries | Where-Object { $_.UsesMs0 })

    if ($ms0Issues.Count -gt 0) {
        $warnings += "Se encontraron $($ms0Issues.Count) entradas de plugin apuntando a ms0:/ en lugar de ef0:/ (causa frecuente de fallos en PSP Go)."
    }
    if ($enabledEntries.Count -ge 4) {
        $warnings += "Hay $($enabledEntries.Count) plugins activos simultaneamente; en PSP Go 6.61 PRO-C el exceso de plugins puede provocar lentitud o inestabilidad en el XMB."
    }

    return [PSCustomObject]@{
        HasSeplugins       = $true
        TotalEntries       = $entries.Count
        EnabledCount       = $enabledEntries.Count
        Ms0PathIssuesCount = $ms0Issues.Count
        Entries            = @($entries)
        Warnings           = @($warnings)
    }
}

function Test-PspGameImageHeader {
    [CmdletBinding()]
    param(
        [Parameter(Mandatory = $true)][string]$FilePath
    )
    $item = Get-Item -LiteralPath $FilePath -Force
    $ext = $item.Extension.ToLowerInvariant()
    $size = [int64]$item.Length
    $issues = @()
    $headerValid = $false
    $formatDetected = "UNKNOWN"
    $volumeLabel = ""

    if ($size -eq 0) {
        $issues += "Archivo vacio (0 bytes)"
    }
    if ($size -ge 4294967295) {
        $issues += "Tamano cercano o superior al limite FAT32 (4 GiB)"
    }
    if ($item.Name.Length -gt 64) {
        $issues += "Nombre de archivo muy largo (>64 caracteres); puede fallar en XMB/PRO-C"
    }
    if ($item.Name -match '[^\x20-\x7E]') {
        $issues += "Nombre contiene caracteres no ASCII (tildes/simbolos); recomendable renombrar a ASCII simple"
    }
    if ($item.Name -match '(?i)\.(iso|cso)\.(iso|cso)$') {
        $issues += "Doble extension detectada (.iso.iso o similar)"
    }
    if (($item.Attributes -band [System.IO.FileAttributes]::Hidden) -or ($item.Attributes -band [System.IO.FileAttributes]::System)) {
        $issues += "Archivo marcado como oculto o de sistema"
    }

    if ($size -gt 0) {
        $stream = $null
        try {
            $stream = [System.IO.File]::Open($FilePath, [System.IO.FileMode]::Open, [System.IO.FileAccess]::Read, [System.IO.FileShare]::ReadWrite)
            if ($ext -eq ".cso") {
                if ($size -lt 24) {
                    $issues += "CSO truncado (<24 bytes)"
                } else {
                    $hdr = New-Object byte[] 24
                    [void]$stream.Read($hdr, 0, 24)
                    $magic = [System.Text.Encoding]::ASCII.GetString($hdr, 0, 4)
                    if ($magic -eq "CISO") {
                        $uncompressedSize = [System.BitConverter]::ToUInt64($hdr, 8)
                        $blockSize = [System.BitConverter]::ToUInt32($hdr, 16)
                        $formatDetected = "CSO"
                        if ($blockSize -eq 2048 -and $uncompressedSize -gt 0) {
                            $headerValid = $true
                        } else {
                            $issues += "Cabecera CISO invalida (blockSize=$blockSize, uncompressedSize=$uncompressedSize)"
                        }
                    } else {
                        $issues += "No tiene firma CISO valida (posible archivo renombrado o corrupto)"
                    }
                }
            } elseif ($ext -eq ".iso") {
                if ($size -lt 34816) {
                    $issues += "ISO demasiado pequeno para contener cabecera ISO9660 (<34 KiB)"
                } else {
                    [void]$stream.Seek(32768, [System.IO.SeekOrigin]::Begin)
                    $pvd = New-Object byte[] 2048
                    $read = $stream.Read($pvd, 0, 2048)
                    if ($read -ge 72) {
                        $magic = [System.Text.Encoding]::ASCII.GetString($pvd, 1, 5)
                        if ($magic -eq "CD001") {
                            $formatDetected = "ISO9660"
                            $sysId = ([System.Text.Encoding]::ASCII.GetString($pvd, 8, 32)).Trim()
                            $volumeLabel = ([System.Text.Encoding]::ASCII.GetString($pvd, 40, 32)).Trim()
                            $volSpace = [System.BitConverter]::ToUInt32($pvd, 80)
                            $expectedBytes = [int64]$volSpace * 2048

                            if ($sysId -and $sysId -ne "PSP GAME") {
                                $issues += "Imagen ISO9660 no es de PSP (SystemId='$sysId', esperado 'PSP GAME'; puede bloquear el listado del XMB)"
                                $headerValid = $false
                            } else {
                                $headerValid = $true
                            }
                            if ($expectedBytes -gt 0 -and $size -lt $expectedBytes) {
                                $missing = $expectedBytes - $size
                                $issues += "ISO truncada: faltan $missing bytes respecto a la cabecera ISO9660"
                            }
                        } else {
                            $issues += "No tiene firma ISO9660 (CD001) en el sector 16; posible imagen corrupta, comprimida o formato no soportado"
                        }
                    }
                }
            }
        } catch {
            $issues += "Error de lectura del archivo: $($_.Exception.Message)"
        } finally {
            if ($stream) { $stream.Dispose() }
        }
    }

    return [PSCustomObject]@{
        FormatDetected = $formatDetected
        HeaderValid    = $headerValid
        VolumeLabel    = $volumeLabel
        Issues         = @($issues)
    }
}

Export-ModuleMember -Function @(
    "Get-ToolkitRoot",
    "Get-ToolkitConfig",
    "Get-ToolkitReportsDir",
    "Write-ToolkitLog",
    "Resolve-PspSourceRoot",
    "Test-PspStructure",
    "Get-PspPluginsDiagnostic",
    "Test-PspGameImageHeader"
)
