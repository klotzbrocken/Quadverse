"""Duelle Ära gegen Ära auf jeder Map, beide Bots mit demselben Profil, jede Ära gleich oft auf beiden Spielerplätzen.
Braucht den Messserver, siehe bots.py. Aufruf: SERVER=<Messserver> paare.py <Datenordner> <Ordner mit dem Bau> <Ergebnis.csv> <Duelle je Paar und Map, gerade> <Paare wie 3:3,0:4 oder alle> <Map> ... [+cvar=wert ...]
Schreibt je Duell: Map, Ära auf Platz 0, Ära auf Platz 1, Profil, Punkte, Abschüsse je Minute für beide. Was schon in der Datei steht, läuft nicht noch einmal. JOBS=4, MIN=5, TMP=<Ordner>"""
import sys,os,re,subprocess,tempfile,shutil,concurrent.futures as cf
E=os.environ; DATEN,BAU,ZIEL,N=*sys.argv[1:4],int(sys.argv[4]); REST=sys.argv[6:]; MIN=float(E.get('MIN','5'))
CVAR=[x for a in REST if a[0]=='+' for x in ('+set',*a[1:].split('=',1))]; MAPS=[a for a in REST if a[0]!='+']
PAARE=[(a,b) for a in range(18) for b in range(a+1,18)] if sys.argv[5]=='alle' else [tuple(map(int,p.split(':'))) for p in sys.argv[5].split(',')]
BOTS='sarge visor keel major doom bones grunt slash xaero ranger'.split()
def duell(a):
    karte,x,y,nr=a; d=tempfile.mkdtemp(prefix='paar.',dir=E.get('TMP','/tmp')); q=d+'/quadverse'; os.mkdir(q); os.symlink(DATEN+'/baseq3',d+'/baseq3')
    for f in os.listdir(DATEN+'/quadverse'):
        if not f.endswith('.dylib'): os.symlink(DATEN+'/quadverse/'+f,q+'/'+f)
    os.symlink(f'{BAU}/qagameaarch64.dylib',q+'/qagameaarch64.dylib')
    s=dict(fs_basepath=d,fs_homepath=d,fs_game='quadverse',sv_pure=0,vm_game=0,dedicated=1,net_enabled=0,bot_enable=1,sv_maxclients=8,g_log='games.log',g_logsync=0,g_gametype=0,g_eraMode=1,
           g_eraWorlds=262143,timelimit=0,fraglimit=0,bot_nochat=1,sv_fps=60,fixedtime=16,g_arsenal=2,g_weaponStay=0)
    k=['nice',E['SERVER']]+[v for c,w in s.items() for v in ('+set',c,str(w))]+CVAR+['+devmap',karte]; b=BOTS[nr//2%len(BOTS)]; u=(x,y) if nr%2==0 else (y,x)
    for i in (0,1): k+=['+addbot',b,'4','free','0',f'Bot{i}',str(u[i])]
    with open(d+'/out.log','w') as aus: subprocess.run(k,stdin=subprocess.DEVNULL,stdout=aus,stderr=aus,env={**E,'QV_ENDE':str(int(MIN*60000))},timeout=600)
    p=[0,0]; m=[[0]*int(MIN+1),[0]*int(MIN+1)]; da=False
    for z in open(q+'/games.log',encoding='latin-1'):
        da|='ClientBegin: 1' in z
        if t:=re.match(r'\s*(\d+):(\d+) Kill: (\d+) (\d+)',z):
            mi,_,t,o=map(int,t.groups())
            if t==o or t>1: p[o]-=1
            else: p[t]+=1; m[t][min(mi,len(m[0])-1)]+=1
    shutil.rmtree(d); return f'{karte},{u[0]},{u[1]},{b},{p[0]},{p[1]},{" ".join(map(str,m[0]))},{" ".join(map(str,m[1]))}' if da else None
if __name__=='__main__':
    alt=open(ZIEL).read().splitlines() if os.path.exists(ZIEL) else []; zahl={}
    auf=[]
    for n in range(N):
        for k in MAPS:
            for x,y in PAARE:
                u=(x,y) if n%2==0 else (y,x); s=(k,str(u[0]),str(u[1]),BOTS[n//2%len(BOTS)]); c=zahl[s]=zahl.get(s,0)+1
                if c>sum(z.startswith(','.join(s)+',') for z in alt): auf.append((k,x,y,n))
    with open(ZIEL,'a') as f, cf.ThreadPoolExecutor(int(E.get('JOBS',4))) as ex:
        for a,z in zip(auf,ex.map(duell,auf)):
            if z: f.write(z+'\n'); f.flush()
            else: print('FAILED startet nicht:',a)
