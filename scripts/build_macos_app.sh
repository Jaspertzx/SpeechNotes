#!/bin/bash
set -euo pipefail

ROOT_DIR="$1"
BUILD_DIR="$2"
BRIDGE_LIB="$3"

APP_NAME="SpeechNotes"
APP_BUNDLE="${BUILD_DIR}/apps/${APP_NAME}.app"
APP_CONTENTS="${APP_BUNDLE}/Contents"
APP_BINARY="${APP_CONTENTS}/MacOS/${APP_NAME}"
APP_FRAMEWORKS="${APP_CONTENTS}/Frameworks"
APP_RESOURCES="${APP_CONTENTS}/Resources"
BRIDGE_DIR="$(dirname "${BRIDGE_LIB}")"
SWIFT_MODULE_CACHE="${BUILD_DIR}/swift-module-cache"
CLANG_MODULE_CACHE="${BUILD_DIR}/clang-module-cache"

mkdir -p "${APP_CONTENTS}/MacOS" "${APP_FRAMEWORKS}" "${APP_RESOURCES}" "${SWIFT_MODULE_CACHE}" "${CLANG_MODULE_CACHE}"

SWIFT_SOURCES=()
while IFS= read -r source_file; do
  SWIFT_SOURCES+=("${source_file}")
done < <(find "${ROOT_DIR}/apps/macos/Sources" -name '*.swift' | sort)

swiftc \
  -target arm64-apple-macos14.0 \
  -module-cache-path "${SWIFT_MODULE_CACHE}" \
  -import-objc-header "${ROOT_DIR}/apps/macos/Sources/Bridge/SpeechNotes-Bridging-Header.h" \
  -Xcc "-fmodules-cache-path=${CLANG_MODULE_CACHE}" \
  -I "${ROOT_DIR}/core/include" \
  -I "${ROOT_DIR}/core/third_party/whisper.cpp/include" \
  -I "${ROOT_DIR}/core/third_party/whisper.cpp/ggml/include" \
  -L "${BRIDGE_DIR}" \
  -lspeechnotes_bridge \
  -Xlinker -rpath \
  -Xlinker @executable_path/../Frameworks \
  -framework SwiftUI \
  -framework AppKit \
  -framework AVFoundation \
  -framework CoreMedia \
  -framework CoreGraphics \
  -framework AudioToolbox \
  -framework ScreenCaptureKit \
  "${SWIFT_SOURCES[@]}" \
  -o "${APP_BINARY}"

cp "${ROOT_DIR}/apps/macos/Resources/Info.plist" "${APP_CONTENTS}/Info.plist"
cp "${BRIDGE_LIB}" "${APP_FRAMEWORKS}/"

if command -v codesign >/dev/null 2>&1; then
  xattr -cr "${APP_BUNDLE}" || true
  codesign --force --deep --sign - --entitlements "${ROOT_DIR}/apps/macos/project.entitlements" "${APP_BUNDLE}" >/dev/null
fi
