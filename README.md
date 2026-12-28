# PSP Go Modernization Toolkit

Toolkit modular y seguro en **PowerShell (Windows 10/11)** + **C / PSPSDK (PSPDEV)** para diagnosticar, respaldar, auditar juegos ISO/CSO, preparar una migración segura a **ARK-5** y desarrollar un **launcher PlayStation moderno** (`480x272`) para **Sony PSP Go N1000** (`ef0:`).

---

## ¿Qué problema resuelve?

Muchas **Sony PSP Go N1000** con CFW antiguo (`6.61 PRO-C` temporal) presentan lentitud en el menú/juegos o dejan de mostrar sus juegos `.iso`/`.cso` en `ef0:/ISO/`. Este proyecto ofrece un flujo reproducible, auditado y seguro antes de tocar la consola:

1. **Diagnóstico de solo lectura**: detecta la unidad USB asignada por Windows (sin asumir `E:`), inspecciona `PSP/`, `ISO/`, `GAME/`, `SAVEDATA/` y `seplugins/`, y detecta errores clásicos de PSP Go (como plugins apuntando a `ms0:/` en vez de `ef0:/`).
2. **Respaldo íntegro con verificación SHA-256**: copia toda la memoria interna `ef0:` al PC con `robocopy` (soporta `-WhatIf`, verificación de espacio libre y `-AllowResume`) y comprueba bit por bit todos los archivos.
3. **Auditoría profunda de ISO y CSO**: valida cabeceras binarias **ISO9660 (`CD001`)** y **CSO (`CISO`)**, calcula SHA-256, detecta duplicados, archivos sin extraer (`.zip`/`.7z`/`.rar`), subcarpetas anidadas, dobles extensiones y nombres problemáticos.
4. **Pre-vuelo y guía oficial para ARK-5**: valida prerrequisitos en modo solo lectura y documenta el procedimiento seguro y reversible (temporal primero) usando solo los repositorios oficiales de `PSP-Arkfive`.
5. **Base de Launcher Homebrew en C (`launcher/`)**: prototipo nativo para `480x272` con `PSP_HEAP_SIZE_KB`, callback de salida limpio (`HOME`) y sincronización `VSync`, listo para evolucionar a motor gráfico `sceGu`.

---

## Filosofía de seguridad

- **Solo lectura por defecto hacia la PSP**: los scripts de diagnóstico y auditoría nunca modifican, renombran ni borran archivos de la consola.
- **Respaldo siempre hacia el PC** antes de cualquier cambio, con verificación SHA-256 al 100%.
- **Sin descargas ni instalaciones automáticas de firmware/CFW**: el usuario descarga manualmente desde fuentes oficiales y confirma cada operación.
- **Nunca escribe en `flash0:`, `flash1:`, NAND ni IPL/cIPL** desde scripts automatizados.
- Consulta las reglas completas en [AGENTS.md](AGENTS.md) y [docs/SAFETY.md](docs/SAFETY.md).

---

## Estructura del repositorio

```text
PSP-Go-Modernization-Toolkit/
├── config/
│   └── toolkit.json               # Configuración del dispositivo y banderas de seguridad
├── docs/
│   ├── SAFETY.md                  # Reglas de seguridad y límites de operación
│   ├── ARK5_MIGRATION_GUIDE.md    # Guía técnica oficial 6.61 PRO-C -> ARK-5 para PSP Go N1000
│   ├── DEV_ENVIRONMENT.md         # Instalación de WSL2 + Ubuntu + PSPDEV
│   └── ROADMAP.md                 # Hoja de ruta por hitos
├── launcher/
│   ├── Makefile                   # Compilación PRX/EBOOT.PBP para FW 6.61
│   ├── README.md                  # Documentación del launcher MVP
│   └── src/main.c                 # Prototipo C (480x272, exit callback, VSync, control por flancos)
├── reports/                       # Informes JSON, CSV y logs generados localmente (ignorados en Git)
├── scripts/
│   ├── lib/ToolkitCommon.psm1     # Módulo compartido (config, logs, cabeceras ISO/CSO, plugins)
│   ├── 01-detect-psp.ps1          # Detección de unidad, estructura PSP y conflictos seplugins
│   ├── 02-backup-psp.ps1          # Respaldo seguro PSP -> PC (-WhatIf y -AllowResume)
│   ├── 03-audit-iso.ps1           # Auditoría ISO/CSO, cabeceras, duplicados SHA-256 y causas XMB
│   ├── 04-verify-backup.ps1       # Verificación de integridad inventario + SHA-256
│   ├── 05-ark5-preflight.ps1      # Pre-vuelo de solo lectura para migración a ARK-5
│   └── 06-check-pspdev.ps1        # Comprobación de WSL2, Ubuntu, PSPDEV y PPSSPP
└── tests/
    ├── Run-Tests.ps1              # Suite automatizada sin dependencias externas (10 pruebas)
    └── Toolkit.Tests.ps1          # Suite compatible con Pester
```

---

## Requisitos

- **PC**: Windows 10 (64 bits) o Windows 11, PowerShell 5.1 o PowerShell 7.
- **Consola**: Sony PSP Go N1000 (memoria interna `ef0:`) y cable USB de datos.
- **Espacio libre en PC**: superior al espacio usado en la memoria interna de la PSP Go.
- **Opcional (para compilar el launcher en C)**: WSL2 + Ubuntu + PSPDEV oficial y emulador PPSSPP (ver [docs/DEV_ENVIRONMENT.md](docs/DEV_ENVIRONMENT.md)).

---

## Cómo usarlo paso a paso

1. Clona el repositorio y abre PowerShell en la carpeta del proyecto:

```powershell
git clone https://github.com/andresbonillacreative-commits/psp-go.git
cd psp-go
Set-ExecutionPolicy -Scope Process Bypass
```

2. *(Opcional)* Ejecuta la suite de pruebas automatizadas en un entorno simulado (no requiere conectar la PSP):

```powershell
.\tests\Run-Tests.ps1
```

3. Conecta tu PSP Go por USB y activa **Ajustes > Conexión USB**.
4. Detecta la letra de unidad asignada por Windows (solo lectura):

```powershell
.\scripts\01-detect-psp.ps1
```

5. Realiza un respaldo completo hacia tu PC (sustituye `E` por la letra detectada en tu equipo):

```powershell
.\scripts\02-backup-psp.ps1 -SourceDrive E -Destination "$env:USERPROFILE\PSP_GO_BACKUP"
```

6. Verifica la integridad SHA-256 al 100%:

```powershell
.\scripts\04-verify-backup.ps1 -SourceDrive E -BackupPath "$env:USERPROFILE\PSP_GO_BACKUP"
```

7. Audita tus juegos ISO/CSO (cabeceras binarias, duplicados, archivos no soportados y plugins):

```powershell
.\scripts\03-audit-iso.ps1 -SourceDrive E
```

8. Si planeas migrar a **ARK-5**, ejecuta primero el pre-vuelo de solo lectura y sigue la guía oficial en [docs/ARK5_MIGRATION_GUIDE.md](docs/ARK5_MIGRATION_GUIDE.md):

```powershell
.\scripts\05-ark5-preflight.ps1 -SourceDrive E
```

---

## Referencias oficiales

- **ARK-5 (PSP-Arkfive)**: https://github.com/PSP-Arkfive/ARK-5
- **FasterARK (Releases oficiales)**: https://github.com/PSP-Arkfive/FasterARK/releases
- **PSPDEV (Instalación en Windows/WSL2)**: https://pspdev.github.io/installation/windows.html
