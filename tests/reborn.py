"""Rechnet games.log aus Reborn nach (g_eraMode 5): Jeder Tod im Kampf bringt genau eine andere Aera, und nur der Tod aendert sie.
Aufruf: reborn.py <erlaubte Aeren als Bits> <games.log> ..."""
import re,sys
from collections import Counter
erlaubt=int(sys.argv[1])
for datei in sys.argv[2:]:
    era={}; kampf=False; tode=wechsel=0; ziele=Counter()
    for z in open(datei,encoding='latin-1'):
        if 'InitGame' in z: era={}; kampf=False
        elif 'EraFight' in z: kampf=True
        elif m:=re.search(r'EraReborn: (\d+) (\d+) (\d+)',z):
            n,alt,neu=map(int,m.groups())
            assert alt!=neu and erlaubt>>neu&1 and era.get(n,alt)==alt,f'{datei}: {z.strip()} passt nicht zu {era}'
            era[n]=neu; wechsel+=1; ziele[neu]+=1
        elif re.search(r' Kill: ',z) and kampf: tode+=1
    assert wechsel and wechsel==tode,f'{datei}: {tode} Tode, {wechsel} Wechsel'
    print(f'ok: {tode} Tode, jeder mit neuer Aera',dict(sorted(ziele.items())))
