"""Wie gut Bots treffen und wie menschlich sie sich bewegen, je Skill: Treffer je Schuss, Blickwechsel je Sekunde, Standzeit.
Vorher: make OUT=<Ordner> ZIEL="-arch arm64 -DSPUR" für jede Fassung, die verglichen wird, und einmal der Messserver:
tests/messserver.patch auf eine Kopie von engine/ anwenden und dort nur den Server bauen (BUILD_SERVER=1 BUILD_CLIENT=0).
Er rechnet jeden Schritt mit 16 ms wie das Spiel bei sv_fps 60, wartet nicht und hört nach QV_ENDE Millisekunden Spielzeit auf.
Aufruf: SERVER=<Messserver> bots.py <Datenordner> <Minuten> <Partien je Map und Skill> <Name=Ordner mit dem Bau> ... <Map> ... [+cvar=wert ...]
WEGE=1 zählt, was die Bots holen wollen und was daraus wird. SKILLS=12345, AERA=3 für alle dieselbe (sonst gemischt), JOBS=4, TMP=<Ordner>"""
import sys,os,re,subprocess,tempfile,concurrent.futures as cf
from collections import Counter,defaultdict
E=os.environ; DATEN,MIN,N=sys.argv[1],float(sys.argv[2]),int(sys.argv[3]); REST=sys.argv[4:]
CVAR=[x for a in REST if a[0]=='+' for x in ('+set',*a[1:].split('=',1))]; BAU=dict(a.split('=',1) for a in REST if '=' in a and a[0]!='+'); MAPS=[a for a in REST if '=' not in a]
BOTS='sarge visor keel major doom bones grunt slash'.split()
FELDER='alive stand fight fightstand turns fightturns fast steps longstep changes wasted'.split()
def ordner(bau):
    d=tempfile.mkdtemp(prefix='bots.',dir=E.get('TMP','/tmp')); q=d+'/quadverse'; os.mkdir(q); os.symlink(DATEN+'/baseq3',d+'/baseq3')
    for f in os.listdir(DATEN+'/quadverse'):
        if not f.endswith('.dylib'): os.symlink(DATEN+'/quadverse/'+f,q+'/'+f)
    os.symlink(f'{bau}/qagameaarch64.dylib',q+'/qagameaarch64.dylib'); return d
def partie(a):
    name,skill,karte,nr=a; d=ordner(BAU[name])
    s=dict(fs_basepath=d,fs_homepath=d,fs_game='quadverse',sv_pure=0,vm_game=0,dedicated=1,net_enabled=0,bot_enable=1,sv_maxclients=8,g_log='games.log',g_logsync=0,g_gametype=0,g_eraMode=1,
           g_eraWorlds=262143,timelimit=0,fraglimit=0,bot_nochat=1,sv_fps=60,fixedtime=16)
    k=['nice',E['SERVER']]+[x for c,v in s.items() for x in ('+set',c,str(v))]+CVAR+['+devmap',karte]
    for i,b in enumerate(BOTS[nr%8:]+BOTS[:nr%8]): k+=['+addbot',b,str(skill),'free','0',f'Bot{i}',E.get('AERA') or str((3*i+5*nr)%18)]
    with open(d+'/out.log','w') as aus: subprocess.run(k,stdin=subprocess.DEVNULL,stdout=aus,stderr=aus,env={**E,'QV_ENDE':str(int(MIN*60000))},timeout=600)
    n=Counter(); waffen=defaultdict(Counter); alt={}; log=d+'/quadverse/games.log'
    for z in open(log,encoding='latin-1') if os.path.exists(log) else ():
        if m:=re.search(r'Bot: (.*)',z):
            t,i,sk,aera,w,sch,tr,*r=m[1].split(); v=[int(sch),int(tr),*map(int,r)]; u=alt.get(i,[0]*len(v)); alt[i]=v
            for f,x,y in zip(['shots','hits']+FELDER,v,u): n[f]+=x-y
        elif m:=re.search(r'Arms: \d+ (\d+) (\d+) (\d+) (\d+)',z): c=[*map(int,m.groups())]; waffen[c[0],c[1]].update(shots=c[2],hits=c[3])
        elif ' Kill: ' in z: n['kill']+=1; n['welt']+=' 1022 ' in z; c=re.search(r'Kill: (\d+) (\d+)',z); n['selbst']+=c[1]==c[2]
    wege(log,n); return a,n,waffen
def wege(log,n):   # Fundwege: geholt, ohne Nutzen gewählt, wie lange fast ohne Waffe, wie lange ohne Kampf
    ziel={}; aus={}; letzter=defaultdict(int); pausen=[]
    for z in open(log,encoding='latin-1') if os.path.exists(log) else ():
        if m:=re.search(r'Goal: (\d+) (\d+) (\d+) (-?\d+) (\d+)',z):
            t,c,e,w,k=map(int,m.groups()); n['ziele']+=1; n['nutzlos']+=w<=0; n['anders']+=k>0; n['wert']+=w
            if c in ziel: n['nochmal']+=ziel[c][0]==e; n['abbruch']+=not aus.get(c); n['umsonst']+=min(25000,t-ziel[c][1]) if aus.get(c) else 0   # ohne Ende: ein Kampf oder der Tod kam dazwischen
            ziel[c]=[e,t]
        elif m:=re.search(r'End: \d+ (\d+) (\d+)',z): aus[int(m[1])]=int(m[2])
        elif m:=re.search(r'Got: (\d+) (\d+) (\d+)',z):
            t,c,e=map(int,m.groups()); n['funde']+=1
            if c in ziel and ziel[c][0]==e: n['geholt']+=1; n['weg']+=t-ziel[c][1]; del ziel[c]
        elif m:=re.search(r'State: (\d+) (\d+) (-?\d+) (\d+) (\d+)',z):
            t,c,h,b,k=map(int,m.groups())
            if h<=0: letzter.pop(c,0); continue
            n['s']+=1; n['arm']+=b<2; n['schwach']+=h<40
            if k:
                if c in letzter and t-letzter[c]>2000: pausen.append(t-letzter[c])
                letzter[c]=t
            elif c not in letzter: letzter[c]=t
    n['pausen']=len(pausen); n['pause90']=sorted(pausen)[int(len(pausen)*.9)] if pausen else 0; n['partien']=1
if __name__=='__main__':
    auftraege=[(b,int(s),k,n) for n in range(N) for k in MAPS for s in E.get('SKILLS','12345') for b in BAU]
    g=defaultdict(Counter); w=defaultdict(lambda:defaultdict(Counter)); einzeln=defaultdict(list); fehlt=0
    with cf.ThreadPoolExecutor(int(E.get('JOBS',4))) as ex:
        for (b,s,k,nr),n,x in ex.map(partie,auftraege):
            if not n['alive']: print('FAILED startet nicht:',b,s,k,nr); fehlt+=1; continue
            g[b,s]+=n; einzeln[b,s].append(n['hits']/max(1,n['shots']))
            for c,v in x.items(): w[b,s][c]+=v
    print(f'{MIN:g} Minuten je Partie, 16 ms je Schritt, {len(auftraege)-fehlt} von {len(auftraege)} Partien')
    print('Bau        Skill Treffer (Streuung)  Schuesse  Kills (Welt, selbst)  Blickwechsel/s (Kampf)  steht (Kampf)  >1200 Grad/s  Schritt >17 ms  Waffenwechsel je Kampfminute (ohne Schuss)')
    for b in BAU:
        for s in sorted({s for _,s in g}):
            n=g[b,s]; e=einzeln[b,s]; m=sum(e)/len(e); st=(sum((x-m)**2 for x in e)/max(1,len(e)-1)/len(e))**.5; sek=n['alive']/1000; f=max(1,n['fight'])
            print(f"{b:10} {s:5} {n['hits']/max(1,n['shots']):7.1%} (±{st:.1%})  {n['shots']:9} {n['kill']:6} ({n['welt']:3}, {n['selbst']:3}) {n['turns']/sek:14.2f} ({n['fightturns']/f*1000:.2f}) {n['stand']/n['alive']:12.1%} ({n['fightstand']/f:.1%}) {n['fast']/n['steps']:12.2%} {n['longstep']/n['steps']:14.2%} {n['changes']/f*60000:12.1f} ({n['wasted']/max(1,n['changes']):.0%})")
    if E.get('WEGE'):
        for b in BAU:
            n=sum((g[b,s] for s in range(1,6)),Counter()); z=max(1,n['ziele']); s=max(1,n['s'])
            print(f"Wege {b:8} Ziele {n['ziele']:5}  geholt {n['geholt']/z:.1%} nach {n['weg']/max(1,n['geholt'])/1000:.1f} s  ohne Nutzen {n['nutzlos']/z:.1%}  umsonst unterwegs {n['umsonst']/1000/s:.1%}  abgebrochen {n['abbruch']/z:.1%}  nochmal {n['nochmal']/z:.1%}  anders gewählt {n['anders']/z:.1%}  Funde/min {n['funde']/s*60:.2f}  fast ohne Waffe {n['arm']/s:.1%}  unter 40 Leben {n['schwach']/s:.1%}  Pause (90 %) {n['pause90']/max(1,n['partien'])/1000:.1f} s")
    if E.get('WAFFEN'):
        for c in sorted({c for x in w.values() for c in x}):
            print('Ära %2d Waffe %2d '%c,'  '.join(f"{b} {h/n if n else float('nan'):6.1%} von {n:5}" for b in BAU for h,n in [[sum(w[b,s][c][k] for s in range(1,6)) for k in ('hits','shots')]]))
    sys.exit(fehlt>0)
