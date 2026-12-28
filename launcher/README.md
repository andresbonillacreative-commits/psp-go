# PSP Go Modern Launcher (C / PSPDEV)

Launcher homebrew modular para **Sony PSP Go N1000** (`480x272`, `ef0:`, 64 MB RAM) con estética PlayStation moderna (negro profundo, azul eléctrico y detalles luminosos).

## Arquitectura modular (`src/`)

* **`src/main.c`**: ciclo principal, callback de salida `HOME` (`sceKernelRegisterExitCallback`), `PSP_HEAP_SIZE_KB(-1024)` y coordinación entre módulos.
* **`src/config/`**: configuración persistente local (`launcher.cfg` junto al `EBOOT.PBP`) y perfiles de reloj CPU (`ECO 222/111`, `EQUILIBRADO 266/133`, `BOOST 333/166`). No escribe en `flash0:`/`flash1:`.
* **`src/fs/`**: escáner de solo lectura para `ef0:` (con fallback `ms0:`): `ISO/`, `PSP/GAME/`, `MUSIC/`, `VIDEO/`. Valida cabeceras `ISO9660` (`PSP GAME`) y `CISO` para señalizar imágenes incompatibles sin colgar el listado.
* **`src/library/`**: contenedor acotado en memoria estática para las **8 categorías**:
  1. Juegos PSP
  2. PlayStation 1
  3. Emuladores
  4. Aplicaciones
  5. Música
  6. Vídeos
  7. Internet
  8. Configuración
* **`src/nav/`**: navegación por flancos (`D-PAD`, `X`, `O`, `START` para acceso rápido, `HOME` para salida limpia).
* **`src/ui/`**: renderizador acelerado por hardware `sceGu` (`GU_PSM_8888`, doble búfer VRAM, `480x272`, degradado negro/azul y pulso luminoso ligero).

## Compilación (WSL2 + Ubuntu + PSPDEV)

Dentro de Ubuntu (WSL2), en la carpeta `launcher/`:

```bash
make clean && make
```

Resultado: `EBOOT.PBP`.

## Pruebas recomendadas

1. Prueba primero `EBOOT.PBP` en **PPSSPP** en Windows.
2. Tras verificar la estabilidad en emulador, cópialo manualmente a `ef0:/PSP/GAME/PSPGoModernLauncher/EBOOT.PBP` (no modifica el XMB original ni el firmware).
