"""Rechnet games.log aus Absolute Chaos nach (g_eraMode 3): Zwei Spieler tauschen immer zwei verschiedene Aeren, und dazwischen aendert
niemand seine. Aufruf: chaos.py <Minuten nach ChaosPause()> <games.log> ..."""
import re,sys
mittel=20+4*int(sys.argv[1])
for datei in sys.argv[2:]:
    era={}; zeiten=[]; pausen=[]; runden=[]; paare=0; offen=None
    for z in open(datei,encoding='latin-1'):
        if 'InitGame' in z: era={}; zeiten=[]; offen=None; runden.append(0)
        elif m:=re.search(r'EraSwap: (\d+) (\d+) (\d+) (\d+) (\d+)',z):
            t,a,b,ea,eb=map(int,m.groups())
            assert a!=b and ea!=eb,f'{datei}: {z.strip()}'
            assert era.get(a,eb)==eb and era.get(b,ea)==ea,f'{datei}: {z.strip()} passt nicht zu {era}'
            era[a],era[b]=ea,eb; paare+=1
            if not zeiten or zeiten[-1]!=t:
                if zeiten: pausen.append((t-zeiten[-1])/1000)
                zeiten.append(t); runden[-1]+=1
        elif m:=re.search(r'EraKill: \d+ (\d+)',z): offen=int(m[1])
        elif m:=re.search(r'Kill: (\d+) (\d+) \d+:',z):
            assert offen is None or era.get(int(m[1]),offen)==offen,f'{datei}: {z.strip()} zaehlt Aera {offen}'
            offen=None
    assert paare,f'{datei}: nie getauscht'
    assert all(p>mittel*0.6-1 for p in pausen),f'{datei}: zu dicht {pausen}'
    assert all(p<mittel*1.4+8 for p in pausen),f'{datei}: zu lange Pause {pausen}'   # +8 s: gerade zu viele tot
    print(f'ok: je Partie {runden}-mal getauscht, {paare} Paare, Pausen',*(f'{p:.0f}' for p in pausen))
