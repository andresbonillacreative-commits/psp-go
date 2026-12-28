#!/usr/bin/env bash
set -euo pipefail

export PSPDEV="${PSPDEV:-$HOME/pspdev}"
export PATH="$PATH:$PSPDEV/bin"

if ! command -v psp-gcc >/dev/null 2>&1; then
  echo "[ERROR] psp-gcc no encontrado. Ejecuta primero scripts/wsl/setup-pspdev.sh" >&2
  exit 1
fi

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
LAUNCHER_DIR="$(cd "$SCRIPT_DIR/../../launcher" && pwd)"

cd "$LAUNCHER_DIR"
echo "[PSP Go Toolkit] Compilando PSP Go Modern Launcher en $LAUNCHER_DIR..."
make clean
make

if [ ! -f "$LAUNCHER_DIR/EBOOT.PBP" ]; then
  echo "[ERROR] No se genero EBOOT.PBP" >&2
  exit 1
fi

echo "[OK] EBOOT.PBP generado correctamente:"
ls -lh "$LAUNCHER_DIR/EBOOT.PBP"
sha256sum "$LAUNCHER_DIR/EBOOT.PBP"
