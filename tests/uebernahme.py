"""Rechnet ein games.log von botlauf.sh nach: Jeder Kill muss die Aera zaehlen, zu der der Schuetze in diesem Moment gehoert.
Aufruf: uebernahme.py <games.log> ... (acht Bots, reihum auf vier Aeren verteilt, wie botlauf.sh sie anlegt)"""
import re,sys
n=wechsel=0
for datei in sys.argv[1:]:
    era={}; start={}; offen=None; laeuft=False
    for z in open(datei,encoding='latin-1'):
        if m:=re.search(r'ClientUserinfoChanged: (\d+) n\\Bot(\d)',z): start[m[1]]=(int(m[2])-1)%4
        elif 'EraFight' in z: era=dict(start); laeuft=True
        elif 'EraRound' in z: laeuft=False   # danach stehen alle wieder auf ihrer Startaera
        elif not laeuft: continue
        elif m:=re.search(r'EraKill: \d+ (\d+)',z): offen=int(m[1])
        elif m:=re.search(r'Kill: (\d+) (\d+) \d+:',z):
            a,b=m[1],m[2]
            if offen is not None and a!=b and a in era:
                assert offen==era[a],f'{datei}: {z.strip()} zaehlt Aera {offen}, der Schuetze ist {era[a]}'
                n+=1; wechsel+=era[a]!=start[a]; era[b]=offen
            elif offen is not None: era[b]=offen
            offen=None
assert n>20,f'nur {n} Kills, zu wenig zum Pruefen'
print(f'ok: {n} Kills, davon {wechsel} von uebernommenen Schuetzen')
