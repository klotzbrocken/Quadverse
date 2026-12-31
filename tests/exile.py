"""Rechnet games.log aus Exile nach (g_eraMode 6): wohin, wie lange, wann zurueck, und ob am Ende die Punkte stimmen.
Aufruf: exile.py <erlaubte Aeren als Bits> <1 bei Originalwaffen, sonst 0> <games.log> ..."""
import re,sys
from collections import Counter
erlaubt,original=int(sys.argv[1]),int(sys.argv[2])
schwach=[e for e in (17,10,12,16,9,7,13,2,6,14,5,11,3,4,8,1,0,15) if erlaubt>>e&1]   # wie bg_eraWeakest
n=Counter(); ziele=Counter()
for datei in sys.argv[3:]:
    weg={}; schutz={}; frag={}; punkte=Counter(); jetzt=0; tat=None
    for z in open(datei,encoding='latin-1'):
        def halt(ok): assert ok,f'{datei}: {z.strip()} | verbannt {weg} Schutz {schutz}'
        if 'InitGame' in z: weg={}; schutz={}; frag={}; punkte=Counter()
        elif m:=re.search(r'EraExile: (\d+) (\d+) (\d+) (\d+) (\d+)',z):
            jetzt,wen,wer,heim,ziel=map(int,m.groups())
            halt(wen!=wer and wen not in weg and jetzt>=schutz.get(wen,0) and ziel!=heim and erlaubt>>ziel&1)
            halt(not original or ziel in [e for e in schwach if e!=heim][:3])
            weg[wen]=(jetzt,heim,ziel); frag.pop(wen,0); n['verbannt']+=1; ziele[ziel]+=1
        elif m:=re.search(r'EraHome: (\d+) (\d+) (\d+)',z):
            jetzt,wer,era=map(int,m.groups()); halt(wer in weg and weg[wer][1]==era)
            ende=min(weg[wer][0]+10000,frag.get(wer,9e9)+500); halt(ende<=jetzt<=ende+100)
            n['zurueck nach Frag' if wer in frag else 'zurueck nach 10 s']+=1
            del weg[wer]; schutz[wer]=jetzt+5000
        elif m:=re.search(r'EraKill: (\d+) (\d+) \d+ (\d+)',z): jetzt=int(m[1]); tat=(int(m[2]),int(m[3]))
        elif m:=re.search(r'EraSelfkill: (\d+)',z): punkte[int(m[1])]-=1
        elif m:=re.search(r' Kill: (\d+) (\d+) \d+:',z):
            wer,wen=map(int,m.groups()); doppelt=wen in weg
            if wer<64 and wer!=wen:
                halt(tat and (not doppelt or tat[1]==weg[wen][2]) and (wer not in weg or tat[0]==weg[wer][2]))
                punkte[wer]+=2 if doppelt else 1
                if wer in weg: frag.setdefault(wer,jetzt)
            else: punkte[wen]-=1
            if doppelt: del weg[wen]; frag.pop(wen,0); n['im Exil gestorben']+=1
            schutz.pop(wen,0); tat=None
        elif m:=re.search(r'score: (-?\d+)  ping: \d+  client: (\d+)',z): halt(punkte[int(m[2])]==int(m[1])); n['Punktestand stimmt']+=1
assert len(n)==5,dict(n)   # alles muss auch vorgekommen sein
print('ok:',dict(n),'Ziele',dict(sorted(ziele.items())))
