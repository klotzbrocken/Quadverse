#!/bin/zsh
# Baut dist/Quadverse-<Version>-windows.zip auf einem Mac. Braucht mingw-w64 (brew) und drei Angaben:
#   SWIFT     swift aus der Toolchain von swift.org, dieselbe Version wie das Wasm-SDK (das swift von Xcode kann kein WebAssembly)
#   SDKS      Ordner mit dem Wasm-SDK (swift-…_wasm.artifactbundle)
#   WASMTIME  entpacktes wasmtime-v…-x86_64-windows
# Übersetzt wird der Importer von WASMTIME_BEFEHL: ein wasmtime derselben Version, das auf diesem Mac läuft.
set -e
: ${SWIFT:?} ${SDKS:?} ${WASMTIME:?} ${WASMTIME_BEFEHL:=wasmtime}
R=${0:a:h:h}; V=${VERSION:-0.10.0}; Z=$R/dist/windows/Quadverse; B=$R/build/win; E=$R/engine/build/release-mingw64-x86_64; cd $R
make -j8 WIN=1 all build/win/bspc.exe >/dev/null & p=($!); rm -f $E/client/win_resource.o; make engine-win QV=$V >/dev/null 2>&1 & p+=($!); (cd app; swift build -c release --quiet) & p+=($!)
for j in $p; do wait $j; done
SDK=$(basename $SDKS/*_wasm.artifactbundle .artifactbundle)
(cd app; $SWIFT build -c release --swift-sdks-path $SDKS --swift-sdk $SDK --scratch-path $B/wasm -Xlinker -z -Xlinker stack-size=8388608 -Xlinker --strip-all --quiet)
rm -rf $Z; mkdir -p $Z/{daten,fenster,licenses}
app/.build/release/Quadverse --raeume $Z/fenster; sed "s/__VERSION__/$V/" windows/starter.html > $Z/fenster/starter.html; app/.build/release/Quadverse --icon $B/1024.png
for g in 16 32 48 256; do sips -z $g $g $B/1024.png --out $B/i$g.png >/dev/null; done; cp $B/i256.png $Z/fenster/icon.png
python3 - $B <<'P'
import struct,sys
b=sys.argv[1]; g=[16,32,48,256]; d=[open(f'{b}/i{x}.png','rb').read() for x in g]; o=6+16*len(g); k=struct.pack('<3H',0,1,len(g))
for x,p in zip(g,d): k+=struct.pack('<4B2H2I',x%256,x%256,0,0,1,32,len(p),o); o+=len(p)
open(f'{b}/quadverse.ico','wb').write(k+b''.join(d))
P
cp windows/quadverse.manifest $B; x86_64-w64-mingw32-windres -DQV=$V -DQV_ZAHL=${V//./,},0 -I $B windows/quadverse.rc $B/quadverse.res.o
x86_64-w64-mingw32-gcc -std=gnu17 -O2 -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -municode -mwindows -static -s windows/quadverse.c $B/quadverse.res.o -o $Z/Quadverse.exe -lws2_32 -lbcrypt -lmsacm32 -lole32 -luuid -lshell32 -ladvapi32
cp $E/quake3e.x64.exe $E/quake3e_vulkan_x86_64.dll $B/{qagame,cgame}x86_64.dll $B/bspc.exe $WASMTIME/wasmtime.exe lib/slipstream.pk3 $Z
for f in $Z/{quake3e.x64.exe,bspc.exe,*.dll}; do x86_64-w64-mingw32-strip $f; done   # ohne Pfade des Bau-Macs
cp app/Sources/Quadverse/Resources/*.txt $Z/daten; cp LICENSE THIRD_PARTY.md $Z/licenses; cp $WASMTIME/LICENSE $Z/licenses/wasmtime.txt; cp ${SWIFT:h:h}/share/swift/LICENSE.txt $Z/licenses/swift.txt; cp $(brew --prefix mingw-w64)/COPYING $Z/licenses/mingw-w64.txt; sed 's/$/\r/' windows/README.txt > $Z/README.txt
for l in libjpeg/README libogg/COPYING libvorbis/COPYING; do cp engine/code/$l $Z/licenses/${l:h}.txt; done
# ohne genaue Zielangabe nähme wasmtime Befehle dieses Prozessors, die andere vielleicht nicht haben
cp $B/wasm/out/Products/Release-webassembly-wasm32/Quadverse.wasm $B/quadverse.wasm; $=WASMTIME_BEFEHL compile --target x86_64-pc-windows-msvc -o $Z/quadverse.cwasm $B/quadverse.wasm
rm -f dist/Quadverse-$V-windows.zip; (cd dist/windows; zip -qr -X ../Quadverse-$V-windows.zip Quadverse); ls -la dist/Quadverse-$V-windows.zip
