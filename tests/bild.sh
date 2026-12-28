#!/bin/zsh
# Schießt Bilder im Spiel. Aufruf: bild.sh <Datenordner> <Name> <Konsolenbefehle als Datei> [Engine-Argumente]
R=${0:a:h:h}; DATA=$1; N=$2; CFG=$3; shift 3
D=$(mktemp -d ${DATA:h}/bild.XXXX); ln -s $DATA/baseq3 $D/baseq3; mkdir $D/quadverse; ln -s $DATA/quadverse/{gen,scripts,maps,slipstream.pk3} $D/quadverse; cp ${BAU:-$R/build}/*.dylib $D/quadverse; cp $CFG $D/quadverse/test.cfg
mkdir -p ${DATA:h}/bilder
B=$R/engine/build/release-darwin-aarch64
SDL_VULKAN_LIBRARY=$R/lib/libMoltenVK.dylib perl -e 'alarm shift; exec @ARGV' ${SEK:-40} $B/quake3e.aarch64 +set fs_basepath $D +set fs_homepath $D +set cl_renderer vulkan +set fs_game quadverse +set sv_pure 0 +set vm_game 0 +set vm_cgame 0 \
 +set r_fullscreen 0 +set r_mode -1 +set r_customwidth ${W:-960} +set r_customheight ${H:-540} +set r_fbo 1 +set r_vbo 0 +set r_maxpolys 4096 +set r_maxpolyverts 16384 +set com_introplayed 1 +set com_maxfps 60 +set com_maxfpsUnfocused 60 +set s_volume 0 +set s_musicvolume 0 +set in_nograb 1 +set in_mouse 0 +set sv_maxclients 8 +set net_enabled ${NETZ:-0} +set bot_nochat 1 "$@" +exec test.cfg </dev/null >$D/out.log 2>&1
grep -iE 'error|not found|could.?n.t|warning|missing' $D/out.log | sort | uniq -c | sort -rn | head -${ZEILEN:-8}
for f in $D/quadverse/screenshots/*.jpg(N); do mv $f ${DATA:h}/bilder/$N-${f:t}; done; echo "$N: $D"
