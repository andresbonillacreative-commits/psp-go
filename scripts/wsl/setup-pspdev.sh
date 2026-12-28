#!/usr/bin/env bash
set -euo pipefail

echo "[PSP Go Toolkit] Instalacion oficial de PSPDEV en Ubuntu (WSL2)"

sudo apt-get update
sudo apt-get install -y \
  build-essential cmake pkgconf libusb-0.1-4 \
  libarchive-tools fakeroot wget git
sudo apt-get install -y libreadline8t64 || sudo apt-get install -y libreadline8 || true

PSPDEV_DIR="$HOME/pspdev"
ARCHIVE_URL="https://github.com/pspdev/pspdev/releases/latest/download/pspdev-ubuntu-latest-x86_64.tar.gz"
TMP_TAR="/tmp/pspdev-ubuntu-latest-x86_64.tar.gz"

if [ ! -x "$PSPDEV_DIR/bin/psp-gcc" ]; then
  echo "[PSP Go Toolkit] Descargando paquete oficial PSPDEV..."
  wget -O "$TMP_TAR" "$ARCHIVE_URL"
  mkdir -p "$PSPDEV_DIR"
  tar -xzf "$TMP_TAR" -C "$HOME"
  rm -f "$TMP_TAR"
else
  echo "[PSP Go Toolkit] PSPDEV ya esta presente en $PSPDEV_DIR"
fi

if ! grep -q 'export PSPDEV="$HOME/pspdev"' "$HOME/.bashrc"; then
  {
    echo ''
    echo '# PSPDEV Toolchain'
    echo 'export PSPDEV="$HOME/pspdev"'
    echo 'export PATH="$PATH:$PSPDEV/bin"'
  } >> "$HOME/.bashrc"
fi

export PSPDEV="$PSPDEV_DIR"
export PATH="$PATH:$PSPDEV/bin"

echo "[OK] PSPDEV path: $(psp-config --pspdev-path)"
echo "[OK] psp-gcc:     $(psp-gcc --version | head -n 1)"
