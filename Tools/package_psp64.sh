#!/bin/sh
# Copyright (C) 2026 jorgechavezxyz
# Build a local PSP64 release candidate. This script does not publish it.
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)
PSPDEV=${PSPDEV:-"$HOME/pspdev"}
BUILD="$ROOT/build-psp64-release"
INSTALL="$ROOT/install-psp64-release"
PACKAGE_DIR="$ROOT/packages"
PACKAGE="$PACKAGE_DIR/${PSP64_PACKAGE_NAME:-PSP64-v1.0.0}.zip"	# e.g. PSP64_PACKAGE_NAME=PSP64-v1.0.0-rc1

if [ -e "$PACKAGE" ]; then
    echo "Refusing to overwrite existing package: $PACKAGE" >&2
    exit 2
fi

export PSPDEV
export PATH="$PSPDEV/bin:$PATH"
for module in DveMgr ExceptionHandler MediaEngine; do
    make --quiet -C "$ROOT/Source/SysPSP/PRX/$module"
done
cmake -S "$ROOT" -B "$BUILD" \
    -DCMAKE_TOOLCHAIN_FILE="$PSPDEV/psp/share/pspdev.cmake" \
    -DCMAKE_BUILD_TYPE=Release \
    -DDAEDALUS_AUTOLOAD=OFF \
    -DDAEDALUS_PSP_USE_ME=ON
cmake --build "$BUILD" --target psp64 -j8
cmake --install "$BUILD" --prefix "$INSTALL"

test -f "$INSTALL/PSP64/EBOOT.PBP"
test -f "$INSTALL/PSP64/psp64.prx"
mkdir -p "$PACKAGE_DIR"
if [ -e "$PACKAGE" ]; then
    echo "Refusing to overwrite existing package: $PACKAGE" >&2
    exit 2
fi
(cd "$INSTALL" && zip -qr "$PACKAGE" PSP64)
shasum -a 256 "$PACKAGE"
