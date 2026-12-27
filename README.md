# PSP Go Modernization Toolkit

Toolkit inicial para diagnosticar y respaldar una Sony PSP Go N1000 con firmware 6.61 PRO-C y almacenamiento interno `ef0:`.

## Filosofía de seguridad

- Fase inicial: solo lectura del dispositivo y copia de seguridad al PC.
- No instala CFW, no escribe en `flash0:`, no modifica IPL/cIPL, no formatea ni elimina archivos.
- No descarga ni redistribuye firmware oficial ni paquetes CFW.
- Toda escritura futura a la PSP requiere una fase separada, revisión del paquete oficial y confirmación humana.

## Estructura

- `scripts/lib/ToolkitCommon.psm1`: módulo compartido de configuración, logs, validación binaria ISO9660/CSO y diagnóstico de plugins PSP Go (`ef0:` vs `ms0:`).
- `scripts/01-detect-psp.ps1`: detecta unidades, estructura PSP, indicios CFW y conflictos de `seplugins` (solo lectura, con reporte en `reports/`).
- `scripts/02-backup-psp.ps1`: copia el contenido de la PSP al PC con soporte `-WhatIf`, verificación de espacio libre y reanudación segura (`-AllowResume`). No escribe en la PSP.
- `scripts/03-audit-iso.ps1`: diagnostica por qué no aparecen las ISO/CSO (cabeceras `CD001`/`CISO`, archivos comprimidos sin extraer, subcarpetas, nombres, plugins y SHA-256). Solo lectura.
- `scripts/04-verify-backup.ps1`: compara inventarios y hashes SHA-256 del respaldo y genera informe JSON.
- `scripts/05-ark5-preflight.ps1`: valida prerrequisitos de solo lectura antes de planificar una migración a ARK-5 (no descarga ni instala firmware).
- `scripts/06-check-pspdev.ps1`: comprueba disponibilidad de WSL2, Ubuntu, PSPDEV y PPSSPP.
- `tests/Run-Tests.ps1` y `tests/Toolkit.Tests.ps1`: suite de pruebas automatizadas sobre entorno simulado (ejecuta `.\tests\Run-Tests.ps1` para validar todas las herramientas sin conectar la PSP).
- `config/toolkit.json`: configuración local y banderas de seguridad.
- `launcher/`: prototipo MVP del launcher homebrew en C/PSPSDK (`480x272`, callback de salida limpio y VSync).
- `docs/`: procedimiento, seguridad y hoja de ruta técnica.

## Requisitos del PC

- Windows 10 de 64 bits o Windows 11.
- PowerShell 5.1 o PowerShell 7.
- Antigravity IDE.
- Cable USB de datos para PSP Go.
- Espacio libre en disco mayor que el contenido usado de la memoria interna.

## Inicio rápido

1. Extrae el ZIP en una carpeta sencilla, por ejemplo `C:\PSP-Go-Modernization-Toolkit` (evita OneDrive y rutas con caracteres especiales).
2. Abre esa carpeta como proyecto en Antigravity.
3. Revisa `AGENTS.md` y `docs/SAFETY.md`.
4. Conecta la PSP, activa Ajustes > Conexión USB.
5. Abre PowerShell en la carpeta del proyecto.
6. Ejecuta:

```powershell
Set-ExecutionPolicy -Scope Process Bypass
.\scripts\01-detect-psp.ps1
```

7. Identifica la letra que Windows asignó a la memoria PSP.
8. Ejecuta el respaldo (sustituye `E` por la letra correcta):

```powershell
.\scripts\02-backup-psp.ps1 -SourceDrive E -Destination "$env:USERPROFILE\PSP_GO_BACKUP"
```

9. Audita los juegos:

```powershell
.\scripts\03-audit-iso.ps1 -SourceDrive E
```

La letra de unidad no se presupone. Confirma siempre que corresponde a la PSP y no a otro disco.

## SDK para desarrollar el launcher

El SDK comunitario PSPDEV recomienda en Windows usar WSL con Ubuntu. Consulta `docs/DEV_ENVIRONMENT.md` y la guía oficial:
https://pspdev.github.io/installation/windows.html

No instales toolchains descargadas de sitios no oficiales.

## Firmware

La migración PRO-C a ARK-5 no forma parte de estos scripts. Primero recopila el diagnóstico, valida el respaldo, identifica exactamente PRO-C/PRO-C2 y revisa las instrucciones vigentes del proyecto oficial:
https://github.com/PSP-Arkfive/ARK-5
https://github.com/PSP-Arkfive/FasterARK

No ejecutes instaladores de cIPL/New cIPL ni opciones de escritura de flash durante el diagnóstico inicial. En PSP Go, confirma siempre la variante y el método específico del modelo.

## Launcher

La carpeta `launcher/` contiene un esqueleto mínimo de aplicación PSP. Se compilará con PSPDEV/PSPSDK. El primer hito es mostrar una pantalla estática a 480x272, leer controles físicos y salir limpiamente. La lectura de juegos/portadas se añadirá después de comprobar APIs y compatibilidad en hardware real.
