#!/bin/zsh
# Bot-Match mit Klang, aber ohne Lautsprecher: Fehlt ein Klang, und läuft die Musik beim Wechsel der Ära weiter? Aufruf: ton.sh <Datenordner>
R=${0:a:h:h}; DATA=$1; D=$(mktemp -d); mkdir $D/quadverse; ln -s $DATA/baseq3 $D/baseq3; ln -s $DATA/quadverse/{gen,scripts,maps,slipstream.pk3} $D/quadverse; cp $R/build/*.dylib $D/quadverse
B=(sarge visor keel major doom bones grunt)
{ for i in {1..7}; do echo "addbot $B[i] 4 free 0 Bot$i $(( i * 3 % 15 ))"; done; echo "wait 100\nteam s\nwait 200"
  for i in 3 2 3 1 3; do echo "follow Bot$i\nwait 400"; done; echo quit; } > $D/quadverse/test.cfg	# Bot3 spielt Enemy Territory
spiel() {
SDL_VULKAN_LIBRARY=$R/lib/libMoltenVK.dylib perl -e 'alarm shift; exec @ARGV' 60 $R/engine/build/release-darwin-aarch64/quake3e.aarch64 +set fs_basepath $D +set fs_homepath $D +set cl_renderer vulkan +set fs_game quadverse +set sv_pure 0 +set vm_game 0 +set vm_cgame 0 \
 +set r_fullscreen 0 +set r_mode -1 +set r_customwidth 480 +set r_customheight 270 +set r_maxpolys 4096 +set r_maxpolyverts 16384 +set com_introplayed 1 +set com_hunkMegs 512 +set com_soundMegs 32 +set com_maxfps 60 +set com_maxfpsUnfocused 60 +set s_muteWhenUnfocused 0 +set s_musicvolume 0.3 +set in_nograb 1 +set in_mouse 0 +set sv_maxclients 8 +set net_enabled 0 +set bot_enable 1 +set bot_nochat 1 +set developer 1 "$@" +devmap q3dm6 +exec test.cfg </dev/null 2>&1
}
SDL_AUDIODRIVER=dummy spiel >$D/out.log
fehlt=$(LC_ALL=C grep -a 'could not find gen/' $D/out.log | grep -v headshot | sort | uniq -c)	# u4 hat keinen Kopfschuss-Ansager
uhr=$(LC_ALL=C grep -ac 'music clock: sample [1-9]' $D/out.log)
[ -z "$fehlt" ] && [ $uhr -gt 0 ] && echo "ok    Kein Klang fehlt, Musik lief bei $uhr Wechseln weiter" || { echo "FEHLER Musik lief bei $uhr Wechseln weiter, es fehlt: $fehlt ($D/out.log)"; exit 1; }
laut=()
# Ohne Musik, in eine Datei aufgenommen: Die übrigen Klänge müssen bleiben, und bei Lautstärke 0 muss es still sein, sonst wäre doch noch Musik dabei
for v in 0.8 0; do
	SDL_AUDIODRIVER=disk SDL_DISKAUDIOFILE=$D/ton$v.raw spiel +set cg_eraMusic 0 +set s_volume $v >$D/out$v.log
	laut[$(( ${#laut} + 1 ))]=$(python3 -I -c 'import array,sys; a=array.array("h",open(sys.argv[1],"rb").read()); print(max(map(abs,a),default=-1))' $D/ton$v.raw)
done
[ $laut[1] -gt 1000 ] && [ $laut[2] -eq 0 ] && echo "ok    Ohne Musik bleiben die Klänge (Spitze $laut[1]), stumm ist wirklich stumm" || { echo "FEHLER Spitze ohne Musik $laut[1], bei Lautstärke 0 $laut[2] ($D)"; exit 1; }
# Hat ein Testlauf die Lautstärke 0 in den Einstellungen des Datenordners hinterlassen?
! grep -qs '^seta s_volume "0"' ${DATA:h}/settings/quadverse/q3config.cfg && echo "ok    Einstellungen sind nicht stumm" || { echo "FEHLER s_volume ist 0 in ${DATA:h}/settings"; exit 1; }
