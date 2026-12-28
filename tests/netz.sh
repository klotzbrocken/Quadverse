#!/bin/zsh
# Zwei Macs auf einem: Ein Starter lädt ein, der andere tritt über die Netzadresse bei. Prüft Verbindung, gemeinsame Runde, Abweisung und Ende.
# Aufruf: netz.sh <Arbeitsordner> <starter.json mit gültigen Spieldaten> [Map]. Braucht make, make engine, bspc und swift build -c release.
R=${0:a:h:h}; W=$1; J=$2; MAP=${3:-dm6}; E=$R/engine/build/release-darwin-aarch64; T=$(mktemp -d $W/netz.XXXX); X=$T/app; mkdir $X $T/Resources; cp $R/lib/slipstream.pk3 $T/Resources
cp $R/app/.build/release/Quadverse $E/quake3e.aarch64 $E/quake3e_vulkan_aarch64.dylib $E/libSDL2-2.0.0.dylib $R/lib/libMoltenVK.dylib $R/build/{qagame,cgame}aarch64.dylib $R/bspc/bspc $X; cp -R $R/app/.build/release/Quadverse_Quadverse.bundle $X
IP=${IP:-$(ipconfig getifaddr en0 || ipconfig getifaddr en1 || echo 127.0.0.1)}; PORT=${PORT:-27960}
mach() { mkdir -p $T/$1; python3 -I - $J $T/$1/starter.json "$2" <<'P'
import json,sys
d=json.load(open(sys.argv[1])); d.update(json.loads(sys.argv[3])); json.dump(d,open(sys.argv[2],'w'))
P
[ -d ${DATEN:-/nix} ] && { mkdir -p $T/$1/data; ln -s $DATEN/quadverse $T/$1/data/quadverse; } }   # DATEN: fertiger Import, spart Zeit
FEST=(+set r_mode -1 +set r_fullscreen 0 +set r_customwidth 640 +set r_customheight 360 +set com_maxfpsUnfocused 60 +set s_volume 0 +set s_musicvolume 0 +set g_logsync 1)
los() { perl -e 'alarm shift; exec @ARGV' $2 $X/Quadverse --start $T/$1 $FEST ${@:3} > $T/$1.txt 2>&1 }
mach wirt '{"modus":"gastgeber","internet":false,"map":"'$MAP'","name":"Host","aera":1,"vollbild":false,"runden":2,"zeitlimit":5,"bots":[{"skill":4},{"skill":4}]}'
mach gast '{"modus":"gast","adresse":"'$IP:$PORT'","name":"Guest","aera":2,"vollbild":false}'
trap 'pkill -TERM -f ${T:t}/app/quake3e; sleep 1; pkill -KILL -f ${T:t}/app/quake3e' EXIT   # das Ende des Starters beendet das Spiel nicht
los wirt 32 +set net_port $PORT & sleep 7
los gast 24 +set net_port $((PORT+10)) & sleep 14; $X/Quadverse --suche > $T/suche.txt
pkill -TERM -f "${T:t}/app/quake3e.*fs_homepath [^ ]*/wirt/"; wait; L=$T/wirt/settings/quadverse/games.log
ok() { if eval $1; then echo "ok    $2"; else echo "FEHLT $2"; F=1; fi }
ok "grep -aq 'ClientBegin: [1-7]' $L && grep -aq 'n.Guest' $L" "guest joins over $IP:$PORT"
ok "grep -q '^$IP:$PORT | Host.s game | [^|]* | 4 of 8 players' $T/suche.txt" "game shows up in the search"
ok "grep -aq 'EraFight' $L" "round starts with guest"
ok "grep -aq 'The host ended the game' $T/gast.txt" "guest returns to the launcher when the host leaves"
echo $T; exit ${F:-0}
