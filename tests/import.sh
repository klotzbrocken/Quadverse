#!/bin/zsh
# Importer bauen und in den Entwicklungsordner schreiben. Aufruf: GAMES=<Ordner mit den Spielen> import.sh <Ziel>. Die Unterordner stehen in der Zeile darunter. Bis auf Quake III darf jedes leer sein, zum Beispiel DOOM= Q2=.
G=${GAMES:?Ordner mit den Spielen fehlt}; cd ${0:a:h}/../app && swift build -c release 2>&1 | grep -E 'error|warning: unused' ; cp ../bspc/bspc .build/release/ ; .build/release/Quadverse --import "${DOOM-$G/Doom/DOOM2.WAD}" "${Q1-$G/Quake/id1}" "${Q2-$G/Quake2-Yamagi/baseq2}" "$G/Quake 3 Arena/baseq3" "${UT-$G/UT99/Unreal Tournament}" $1 "${DUKE-$G/Duke3D/DUKE3D.GRP}" "${UT4-$G/UT2004}" | tail -1
# Die Bildfolgen der UT2004-Waffen stehen im Import und in cg_era.c: Schuss, 1 Ruhe, 5 Ziehen, 5 Wegstecken
[ -d $1/gen/u4 ] && sed -n '/gleiche Namen wie oben/,/^\t},/p' ../game/code/cgame/cg_era.c | sed -nE 's/.*"(v_[a-z]+)".*\{ 0, [0-9]+ \}, \{ ([0-9]+), .*/\1 \2/p' | while read v ruhe; do
  n=$((`od -An -t d4 -j 76 -N 4 $1/gen/u4/$v.md3`)); [ $n -eq $((ruhe + 11)) ] || { echo "FAILED $v: $n Bilder, das Spiel erwartet $((ruhe + 11))"; exit 1 }; done && echo "ok weapon animations"
# Bauteile der UT2004-Maps tragen ihr Licht in den Ecken, eine Lichtkarte macht sie schwarz
awk '/^gen\/.*_v$/{n=$1} /^}/{n=""} n!="" && /\$lightmap/{print "FAILED lightmap on " n; f=1; exit} END{exit f}' $1/scripts/gen.shader && echo "ok vertex light"
