"""Capture the Flag: Bots gegen Bots, vier gegen vier, ohne Bild und im Zeitraffer. Eine Map gilt als fertig, wenn beide Teams Flaggen
erobern, keines mehr als 60 % davon holt und niemand haengen bleibt. WENIG: unter zehn Toren, laenger spielen lassen.
Vorher: make OUT=<Ordner> ZIEL="-arch arm64 -DSPUR" (die Mitschrift der Orte steckt nur in diesem Bau).
Aufruf: ctf.py <Datenordner> <Ordner mit dem Bau> <Minuten je Partie> <Partien je Map> <Map> ... [cvar=wert ...]
Mit SERVER=<Messserver> (siehe tests/bots.py) rechnet das Spiel mit 16 ms je Schritt wie beim Spieler und braucht je Partie nur Sekunden.
beide weg = Anteil der Zeit, in der beide Flaggen fehlen. Dazu: an = so viele Flaggen, die ihren Platz verlassen, kommen an, dabei = Anteil der Zeit, in der ein Mitspieler höchstens 600 Einheiten vom Träger weg ist."""
import sys,os,re,subprocess,tempfile,math,concurrent.futures as cf
from collections import Counter,defaultdict
R=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DATEN,BAU,MIN,N=sys.argv[1],sys.argv[2],float(sys.argv[3]),int(sys.argv[4])
MAPS=[a for a in sys.argv[5:] if '=' not in a]; EXTRA=[x for a in sys.argv[5:] if '=' in a for x in ('+set',*a.split('=',1))]
BOTS='sarge visor keel major doom bones grunt slash'.split(); AEREN=list(range(18)); TEMPO=int(os.environ.get("TEMPO",8)); SERVER=os.environ.get("SERVER")
def partie(auftrag):
    karte,nr=auftrag; d=tempfile.mkdtemp(prefix='ctf.',dir=os.environ.get('TMP','/tmp')); q=d+'/quadverse'; os.mkdir(q)
    os.symlink(DATEN+'/baseq3',d+'/baseq3')
    for f in os.listdir(DATEN+'/quadverse'):
        if not f.endswith('.dylib'): os.symlink(DATEN+'/quadverse/'+f,q+'/'+f)
    for f in 'qagame','cgame': os.symlink(f'{BAU}/{f}aarch64.dylib',f'{q}/{f}aarch64.dylib')
    sets=dict(fs_basepath=d,fs_homepath=d,fs_game='quadverse',sv_pure=0,vm_game=0,dedicated=1,net_enabled=0,bot_enable=1,sv_maxclients=8,g_log='games.log',g_logsync=1,
              g_gametype=4,g_eraMode=1,g_eraWorlds=262143,capturelimit=0,timelimit=0,fraglimit=0,bot_nochat=1,timescale=TEMPO,sv_fps=20*TEMPO,logfile=2)
    if SERVER: sets.update(timescale=1,sv_fps=60,fixedtime=16,g_logsync=0)
    a=(['nice',SERVER] if SERVER else [R+'/engine/build/release-darwin-aarch64/quake3e.ded.aarch64'])+[x for k,v in sets.items() for x in ('+set',k,str(v))]+EXTRA+['+devmap',karte]
    for i,b in enumerate(BOTS): a+=['+addbot',b,'4','red' if (i+nr)%2 else 'blue','0',f'Bot{i}',str(AEREN[(3*i+nr//2)%18])]   # jede zweite Partie mit vertauschten Seiten
    with open(d+'/out.log','w') as aus:
        p=subprocess.Popen(a,stdin=subprocess.DEVNULL,stdout=aus,stderr=aus,env={**os.environ,'QV_ENDE':str(int(MIN*60000))})
        try: p.wait(600 if SERVER else MIN*60/TEMPO+20)
        except subprocess.TimeoutExpired: p.terminate(); p.wait()
    return karte,nr,q+'/games.log'
def werte(log):
    team={}; spur=defaultdict(list); alle=[]; fahne=defaultdict(list); nahm=defaultdict(list); n=Counter(); wo=defaultdict(list); traegt={}; ort={}; weg={}; lang=[]; start=ende=0
    for z in open(log,encoding='latin-1',errors='replace'):
        if m:=re.search(r'Pos: (\d+) (\d+) (\d+) (-?\d+) (-?\d+) (-?\d+) (-?\d+)',z):
            t,i,te,hp,*o=map(int,m.groups()); team[i]=te; start=start or t; ende=t
            s=spur[i]; s.append(o if hp>0 else None); u=s[-20:]
            if len(u)==20 and None not in u:
                w=max(math.dist(u[0],x) for x in u)
                if w<48: n['steht']+=1; wo[tuple(round(c/64)*64 for c in o)].append(i)
            ort[i]=te,o,hp>0
            if hp<=0: traegt.pop(i,0)
            if i in traegt: n['zwei']+=.5*any(j!=i and ort[j][0]!=te for j in traegt if j in ort)   # zwei lebende Träger, jeder meldet sich einmal je Sekunde
            if i in traegt: n['traegt']+=1; n['dabei']+=any(j!=i and x[0]==te and x[2] and math.dist(x[1],o)<600 for j,x in ort.items())
            n['sek']+=1; alle.append((te,o)); n['faellt']+=hp>0 and o[2]<-8000   # tiefer reicht keine Map: Dort fehlt die Todeszone, und der Spieler faellt ewig
            for f in nahm.pop(i,[]): fahne[f].append(o)
        elif m:=re.search(r'CTF: (\d+) (-?\d+) (\d+) (\w+)',z):
            n[m[4]]+=1; zt,f=int(m[1]),int(m[3])
            if m[4]=='take': weg.setdefault(f,zt)   # auch wenn ein Mitspieler sie unterwegs aufhebt: zu Hause war sie nicht
            elif m[4] in ('return','capture') and f in weg:
                if len(weg)==2: d=zt-max(weg.values()); n['patt']+=d; n['patts']+=1; lang.append(d)
                del weg[f]
            if m[4]=='take': traegt[int(m[2])]=1
            if m[4]=='capture': traegt.pop(int(m[2]),0)
            if m[4]=='take': nahm[int(m[2])].append(int(m[3]))
            if m[4]=='capture': n[f'tor{3-int(m[3])}']+=1
        elif m:=re.search(r'Tool: \d+ (-?\d+)',z): n['tool'+m[1]]+=1
        elif ' Kill: ' in z:
            m=re.search(r' Kill: (\d+) (\d+) (\d+)',z); n['kill']+=1; n['welt']+=m[1]=='1022'
    if len(weg)==2: d=ende-max(weg.values()); n['patt']+=d; n['patts']+=1; lang.append(d)
    n['lang']=sum(d>60000 for d in lang)
    if len(fahne)==2:   # Anteil der Zeit in der gegnerischen Haelfte
        F={f:sorted(p)[len(p)//2] for f,p in fahne.items()}; n['vorn']=sum(math.dist(o,F[te])>math.dist(o,F[3-te]) for te,o in alle if te in F)
    return n,(ende-start)/60000,sorted(wo.items(),key=lambda x:-len(x[1]))[:4]
schlecht=0; print(f"{MIN:g} Minuten je Partie, {'16 ms' if SERVER else '50 ms'} je Schritt, {N} Partien je Map")
with cf.ThreadPoolExecutor(int(os.environ.get('JOBS',6))) as ex: laeufe=list(ex.map(partie,[(m,n) for m in MAPS for n in range(N)]))
for karte in MAPS:
    g=Counter(); mi=0; orte=[]
    for k,nr,log in laeufe:
        if k!=karte: continue
        if not os.path.exists(log): print('FAILED',karte,'startet nicht:',log); schlecht+=1; continue
        n,m,o=werte(log); g+=n; mi+=m; orte+=o
    t=g['capture'] or 1; mehr=max(g['tor1'],g['tor2'])/t; steht=g['steht']/max(1,g['sek'])
    # so wenige Tore koennen auch bei gleich starken Seiten schief ausgehen: zwei Standardabweichungen Spielraum. Unter zehn Toren sagt das nichts
    wenig=g['capture']<10; gut=not wenig and g['tor1'] and g['tor2'] and mehr<=.6+1/math.sqrt(t) and steht<.05 and not g['faellt']; schlecht+=not gut
    print(f"{'ok    ' if gut else 'WENIG ' if wenig else 'FAILED'} {karte:16} {mi:5.0f} min  rot {g['tor1']:3} blau {g['tor2']:3} ({mehr:.0%})  genommen {g['take']:3} an {g['capture']/max(1,g['capture']+g['return']):3.0%} dabei {g['dabei']/max(1,g['traegt']):3.0%} zurueck {g['return']:3} beide weg {g['patt']/60000/max(.1,mi):.0%} ({g['patts']}, über 1 min {g['lang']}), beide getragen {g['zwei']/60/max(.1,mi):.0%}  vorn {g['vorn']/max(1,g['sek']):.0%}  Tode {g['kill']} (Welt {g['welt']})  Haken {g['tool0']} Wurf {g['tool3']} Sprung {g['tool-1']} (zurueck {g['tool4']}, eng {g['tool5']})  faellt {g['faellt']}  steht {steht:.1%} {[(p,len(i)) for p,i in sorted(orte,key=lambda x:-len(x[1]))[:3]]}",flush=True)
sys.exit(schlecht>0)
