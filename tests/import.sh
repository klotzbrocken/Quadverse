#!/bin/zsh
# Importer bauen und in den Entwicklungsordner schreiben. Aufruf: GAMES=<Ordner mit den vier Spielen> import.sh <Ziel>. Die Unterordner stehen in der Zeile darunter.
G=${GAMES:?Ordner mit den vier Spielen fehlt}; cd ${0:a:h}/../app && swift build -c release 2>&1 | grep -E 'error|warning: unused' ; cp ../bspc/bspc .build/release/ ; .build/release/Quadverse --import "$G/Doom/DOOM2.WAD" $G/Quake/id1 $G/Quake2-Yamagi/baseq2 "$G/Quake 3 Arena/baseq3" $1 | tail -1
