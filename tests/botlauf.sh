#!/bin/zsh
# Bot-Runden ohne Bild. AERA=3 gibt allen dieselbe Welt. MAP=q2dm1 nimmt The Edge (dafür muss der Import im Arbeitsordner liegen). Aufruf: botlauf.sh <Arbeitsordner mit baseq3> <Sekunden> [Engine-Argumente]
R=${0:a:h:h}; W=$1; SEK=$2; shift 2
D=$(mktemp -d $W/lauf.XXXX); ln -s $W/baseq3 $D/baseq3; mkdir $D/quadverse; cp $R/build/*.dylib $D/quadverse; [ -d $W/quadverse/maps ] && ln -s $W/quadverse/{maps,gen,scripts} $D/quadverse
B=(sarge visor keel major doom bones grunt slash); [ -e $W/baseq3/pak0.pk3 ] || B=(sarge visor keel major hunter daemia grunt sarge)   # OpenArena kennt nur die Namen des Starters
A=(); for i in {1..8}; do A+=(+addbot $B[i] 4 free 0 Bot$i ${AERA:-$(( (i-1)%${WELTEN:-4} ))}); done
perl -e 'alarm shift; exec @ARGV' $SEK $R/engine/build/release-darwin-aarch64/quake3e.ded.aarch64 +set fs_basepath $D +set fs_homepath $D +set fs_game quadverse +set sv_pure 0 +set vm_game 0 +set dedicated 1 +set net_enabled 0 +set bot_enable 1 +set sv_maxclients 8 +set g_log games.log +set g_logsync 1 +set timelimit 10 +set fraglimit 0 +set nextmap "map_restart 0" +set bot_nochat 1 "$@" +map ${MAP:-q3dm1} $A </dev/null >$D/out.log 2>&1
L=$D/quadverse/games.log; echo "== $*"
grep -hE 'EraFight|EraRound|Exit' $L | head -${ZEILEN:-12}
awk '/EraKill/{k[$4]++; w[$5]++; n++} END{printf "Kills %d | Ära",n; for(i=0;i<15;i++)printf " %d:%d",i,k[i]; printf " | Waffe"; for(i in w)printf " %s:%d",i,w[i]; print ""}' $L
