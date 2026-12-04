#!/usr/bin/env bash
set -euo pipefail

PRODUCT_NAME="Everyverb"
VERSION="${1:-1.0.0}"
BUILD_DIR="build/Everyverb_artefacts/Release"
PKG_ROOT="build/pkg_root"
OUT_DIR="dist-macos"

mkdir -p "$PKG_ROOT/Library/Audio/Plug-Ins/VST3"
mkdir -p "$PKG_ROOT/Library/Audio/Plug-Ins/Components"
mkdir -p "$PKG_ROOT/Applications"
mkdir -p "$OUT_DIR"

cp -R "$BUILD_DIR/VST3/${PRODUCT_NAME}.vst3" "$PKG_ROOT/Library/Audio/Plug-Ins/VST3/"
cp -R "$BUILD_DIR/AU/${PRODUCT_NAME}.component" "$PKG_ROOT/Library/Audio/Plug-Ins/Components/"
cp -R "$BUILD_DIR/Standalone/${PRODUCT_NAME}.app" "$PKG_ROOT/Applications/"

pkgbuild \
  --root "$PKG_ROOT" \
  --identifier "com.everyverbaudio.everyverb.pkg" \
  --version "$VERSION" \
  --install-location "/" \
  "$OUT_DIR/${PRODUCT_NAME}-${VERSION}-macOS.pkg"
