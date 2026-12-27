# Entorno de desarrollo PSP en Windows + Antigravity

## Antigravity
1. Instala Antigravity desde https://antigravity.google/download
2. Abre esta carpeta como proyecto local.
3. Marca la carpeta como confiable solo después de revisar `AGENTS.md`.
4. Mantén aprobaciones manuales para comandos de terminal y operaciones fuera del workspace.

## PSPDEV mediante WSL2 (recomendado oficialmente)
Abre PowerShell como administrador:

```powershell
wsl --install
```

Reinicia Windows si lo solicita y completa la configuración de Ubuntu.

En Ubuntu:

```bash
sudo apt-get update
sudo apt-get install -y build-essential cmake pkgconf libreadline8 libusb-0.1-4 libgpgme11 libarchive-tools fakeroot wget git
```

Descarga el paquete precompilado vigente desde:
https://github.com/pspdev/pspdev/releases

La guía oficial de Windows contiene el nombre exacto del paquete y los pasos vigentes:
https://pspdev.github.io/installation/windows.html

Después de extraer el paquete en `~/pspdev`, agrega a `~/.bashrc`:

```bash
export PSPDEV="$HOME/pspdev"
export PATH="$PATH:$PSPDEV/bin"
```

Cierra y vuelve a abrir Ubuntu. Comprueba:

```bash
psp-config --pspdev-path
psp-gcc --version
```

No copies comandos de instalación de paquetes de terceros. No uses una carpeta PSPDEV con espacios en su ruta.

## Primer build
La carpeta `launcher/` incluye el prototipo MVP en C (`src/main.c`) y el `Makefile` configurado para `BUILD_PRX = 1` y `PSP_FW_VERSION = 661`. Antes de compilar, ejecuta `.\scripts\06-check-pspdev.ps1` en Windows para confirmar que WSL2, Ubuntu y PSPDEV estén disponibles. Primer objetivo: compilar `EBOOT.PBP`, probarlo en PPSSPP y luego en hardware. No ejecutar instaladores CFW desde el build.
