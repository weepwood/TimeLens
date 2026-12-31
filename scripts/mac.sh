#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
app=build/TimeLensProbe.app
mkdir -p "$app/Contents/MacOS"
cat > "$app/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleIdentifier</key><string>dev.timelens.m0.probe</string>
<key>CFBundleExecutable</key><string>TimeLensProbe</string>
<key>CFBundleName</key><string>TimeLensProbe</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleVersion</key><string>1</string>
<key>LSMinimumSystemVersion</key><string>14.0</string>
<key>NSScreenCaptureUsageDescription</key><string>Test OCR on the TimeLens sample window only.</string>
</dict></plist>
PLIST
export MACOSX_DEPLOYMENT_TARGET=14.0 CGO_ENABLED=1
xcrun swiftc -swift-version 5 -parse-as-library native/mac/Probe.swift -o "$app/Contents/MacOS/TimeLensProbe"
codesign --force --sign - "$app"
codesign --verify --strict "$app"
go test -tags sqlite_fts5 ./...
go build -tags sqlite_fts5 -o build/timelens ./cmd/timelens
go build -o build/browserhost ./cmd/browserhost
build/timelens
if [[ ${1:-} == --live ]]; then
  build/timelens -native -keyring
fi
