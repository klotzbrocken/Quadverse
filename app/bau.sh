#!/bin/zsh
# Baut Quadverse.app nach dist/. Voraussetzung: make && make engine && make -C bspc
# APP=<Pfad> baut woanders hin, etwa für eine Testfassung.
# SIGN_ID="Developer ID Application: …" signiert für die Weitergabe, sonst nur für diesen Mac.
set -e
R=${0:a:h:h}; A=${APP:-$R/dist/Quadverse.app}; M=$A/Contents/MacOS; Z=$A/Contents/Resources; E=$R/engine/build/release-darwin-aarch64; V=${VERSION:-0.10.0}
cd $R/app; swift build -c release --quiet
rm -rf $A; mkdir -p $M $Z/licenses $A/Contents/Frameworks
F=$A/Contents/Frameworks/Sparkle.framework; ditto .build/artifacts/sparkle/Sparkle/Sparkle.xcframework/macos-arm64_x86_64/Sparkle.framework $F; rm -rf $F/XPCServices $F/Versions/B/XPCServices   # die Dienste braucht nur eine App in der Sandbox
cp .build/artifacts/sparkle/Sparkle/LICENSE $Z/licenses/sparkle.txt
cp .build/release/Quadverse $E/quake3e.aarch64 $E/quake3e_vulkan_aarch64.dylib $E/libSDL2-2.0.0.dylib $R/lib/libMoltenVK.dylib $R/build/{qagame,cgame}aarch64.dylib $R/bspc/bspc $M
cp Sources/Quadverse/Resources/*.txt $R/lib/slipstream.pk3 $Z; cp $R/LICENSE $R/THIRD_PARTY.md $R/lib/LICENSE-*.txt $Z/licenses
for l in libjpeg/README libogg/COPYING libvorbis/COPYING; do cp $R/engine/code/$l $Z/licenses/${l:h}.txt; done
strip -S -x $M/{quake3e_vulkan_aarch64,qagameaarch64,cgameaarch64}.dylib 2>/dev/null; strip -S $M/{Quadverse,quake3e.aarch64,bspc} 2>/dev/null   # ohne Pfade des Bau-Macs
I=$(mktemp -d); mkdir $I/q.iconset; $M/Quadverse --icon $I/1024.png
for g in 16 32 128 256 512; do sips -z $g $g $I/1024.png --out $I/q.iconset/icon_${g}x$g.png >/dev/null; sips -z $((g*2)) $((g*2)) $I/1024.png --out $I/q.iconset/icon_${g}x$g@2x.png >/dev/null; done
iconutil -c icns $I/q.iconset -o $Z/Quadverse.icns
cat > $A/Contents/Info.plist <<P
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>Quadverse</string><key>CFBundleIdentifier</key><string>io.github.klotzbrocken.quadverse</string>
<key>CFBundleName</key><string>Quadverse</string><key>CFBundlePackageType</key><string>APPL</string><key>CFBundleIconFile</key><string>Quadverse</string>
<key>CFBundleShortVersionString</key><string>$V</string><key>CFBundleVersion</key><string>$V</string>
<key>LSMinimumSystemVersion</key><string>14.0</string><key>NSHighResolutionCapable</key><true/><key>LSApplicationCategoryType</key><string>public.app-category.action-games</string>
<key>CFBundleDevelopmentRegion</key><string>en</string>
<key>SUFeedURL</key><string>${FEED:-https://github.com/klotzbrocken/Quadverse/releases/latest/download/appcast.xml}</string>
<key>SUPublicEDKey</key><string>uXP0XBQgXcqjoQnLO4HA8wAZuojvKxlMTmtdyrZSt0o=</string>
<key>NSRemovableVolumesUsageDescription</key><string>Quadverse reads your original game files.</string>
<key>NSLocalNetworkUsageDescription</key><string>Quadverse looks for games of your friends on this network.</string>
</dict></plist>
P
S=(codesign -f -s ${SIGN_ID:--}); [ -n "$SIGN_ID" ] && S+=(--options runtime --timestamp)
for f in $F/Versions/B/{Autoupdate,Updater.app} $F; do $S $f 2>/dev/null; done; for f in $M/*(.); do [ ${f:t} = Quadverse ] || $S $f 2>/dev/null; done; $S $A 2>/dev/null
codesign --verify --deep --strict $A && echo $A
