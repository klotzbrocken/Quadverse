"""Rocket Arena eins gegen eins: Es spielen immer zwei, der Sieger bleibt, der Verlierer wartet, alle kommen dran, nach der Partie geht es weiter.
Braucht den Messserver, siehe bots.py. Aufruf: SERVER=<Messserver> duell.py <Arbeitsordner mit baseq3 und quadverse/maps, wie botlauf.sh> [Map]"""
import sys,os,re,subprocess,tempfile,concurrent.futures as cf
R=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); W=os.path.abspath(sys.argv[1]); KARTE=(sys.argv[2:] or ['q3dm1'])[0]
def lauf(frags):
    d=tempfile.mkdtemp(prefix='duell.',dir=W); q=d+'/quadverse'
    os.mkdir(q); os.symlink(W+'/baseq3',d+'/baseq3'); os.symlink(W+'/quadverse/maps',q+'/maps'); os.symlink(R+'/build/qagameaarch64.dylib',q+'/qagameaarch64.dylib')
    s=dict(fs_basepath=d,fs_homepath=d,fs_game='quadverse',sv_pure=0,vm_game=0,dedicated=1,net_enabled=0,bot_enable=1,sv_maxclients=8,g_log='games.log',g_logsync=1,g_eraMode=1,g_rocketArena=1,g_eraDuel=1,
           g_eraWorlds=131071,timelimit=0,fraglimit=frags,bot_nochat=1,sv_fps=60,fixedtime=16,nextmap='map_restart 0')
    k=[os.environ['SERVER']]+[x for c,v in s.items() for x in ('+set',c,str(v))]+['+devmap',KARTE]
    for i,b in enumerate('sarge visor keel major doom'.split()): k+=['+addbot',b,'4','free','0',f'Bot{i}',str(i*3%17)]
    with open(d+'/out.log','w') as aus:
        subprocess.run(k,stdin=subprocess.DEVNULL,stdout=aus,stderr=aus,env={**os.environ,'QV_ENDE':str(10*60000)},timeout=300)
    partien=[]; kampf=False; fehler=0; print(d)
    for z in open(q+'/games.log',encoding='latin-1'):
        if 'InitGame' in z: partien.append([]); kampf=False
        elif m:=re.search(r'EraFight: \d+, (\d+) players',z): assert m[1]=='2',z; partien[-1].append(([],[],[])); kampf=True
        elif m:=re.search(r'EraDuel: \d+ (\d+) (-?\d+)',z): partien[-1][-1][0].append(int(m[1])); partien[-1][-1][2].append(int(m[2]))
        elif (m:=re.search(r' Kill: \d+ (\d+) ',z)) and kampf: partien[-1][-1][1].append(int(m[1]))
    for n,p in enumerate(partien):
        for (a,t,_),(b,_,_) in zip(p,p[1:]):
            if len(a)!=2 or not t or t[0] in b or ( len(t)==1 and not set(a)-{t[0]}<=set(b) ): fehler+=1; print('falsche Ablösung',a,'tot',t,'dann',b)
        print(f'Partie {n+1}: {len(p)} Duelle, dran waren {sorted({x for a,_,_ in p for x in a})}, Punkte zuletzt {p[-1][2] if p else []}')
    return fehler,partien
with cf.ThreadPoolExecutor(2) as ex: (f1,kurz),(f2,lang)=ex.map(lauf,[3,0])   # eine Partie nach der anderen, und eine lange für die Schlange
gut=not f1+f2 and len(kurz)>1 and len(kurz[1])>0 and len({x for a,_,_ in lang[0] for x in a})==5
print('ok' if gut else 'FEHLER'); sys.exit(not gut)
