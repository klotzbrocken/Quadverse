#!/bin/zsh
# Startet die Entwicklungsfassung. Aufruf: DATA=<Datenordner> ./run-dev.sh [Engine-Argumente]
R=${0:a:h}; B=$R/engine/build/release-darwin-aarch64
cp $R/build/*.dylib $DATA/quadverse/
export SDL_VULKAN_LIBRARY=$R/lib/libMoltenVK.dylib
exec $B/${BIN:-quake3e}.aarch64 +set fs_basepath $DATA +set fs_homepath $DATA +set cl_renderer vulkan +set fs_game quadverse +set sv_pure 0 +set vm_game 0 +set vm_cgame 0 "$@"
