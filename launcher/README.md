# PSP Go Modern Launcher v2.0 (Modern XMB Edition)

Launcher homebrew modular para **Sony PSP Go N1000** (`480x272`, `ef0:`, 64 MB RAM) inspirado en el **XMB original de PlayStation**, modernizado con estética negro profundo + azul eléctrico luminoso.

## Características principales (v2.0)

* **Motor visual Modern XMB (`sceGu` + `intraFont`)**: ondas luminosas animadas a 60 FPS, iconos vectoriales horizontales para las 8 categorías, cascada vertical animada, reloj + barra de batería en HUD y tipografía oficial anti-aliased de Sony (`flash0:/font/ltn8.pgf`, solo lectura).
* **Portadas y fondos reales**: extracción automática de **`PARAM.SFO`** (título oficial), **`ICON0.PNG`** (`144×80`) y **`PIC1.PNG`** (`480×272` atenuado de fondo) directamente desde `.iso`, `.cso` (descompresión `zlib`) y `EBOOT.PBP`, con caché LRU acotada para 64 MB de RAM.
* **Lanzamiento directo con `X`**: inicia juegos PSP (`.iso`/`.cso` mediante `Inferno`), juegos PS1 (`POPS`), emuladores y aplicaciones (`EBOOT.PBP`) en `ef0:` (con fallback `ms0:`) bajo **ARK-5 / PRO** usando `SystemCtrlForUser`.

## Arquitectura modular (`src/`)

* **`src/main.c`**: ciclo principal, callback `HOME`, `PSP_HEAP_SIZE_KB(-1024)` y despacho de lanzamiento.
* **`src/launch/`**: `sctrl_stubs.S` y `game_launcher.c` para lanzamiento de ISO/CSO, PS1 y homebrew en `ef0:`/`ms0:`.
* **`src/media/`**: `cover_loader.c` (lector ISO9660/CSO/PBP + `PARAM.SFO` + decodificador `libpng` → textura GU).
* **`src/ui/`**: `ui_renderer.c` (ondas XMB `sceGu`, iconos vectoriales, portadas, `PIC1.PNG` y `intraFont`).
* **`src/fs/`**, **`src/library/`**, **`src/nav/`**, **`src/config/`**: escaneo de solo lectura, 8 categorías, navegación y configuración persistente local `launcher.cfg`.

## Compilación (WSL2 + Ubuntu + PSPDEV)

```bash
bash scripts/wsl/build-launcher.sh
```
