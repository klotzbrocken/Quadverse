"""Deus Ex in den Texturtabellen: die Spalte „dx“ in allen Maps und die beiden Tabellen für Smuggler und CMD.
make_tables.py waehlt je Art moeglichst wenige Texturen, danach wurden die Waende von Hand beruhigt. Darum schreibt dieses Skript nur dazu und aendert keine vorhandene Zelle.
Gewaehlt wird aus Texturen, die im Original grosse Flaechen tragen (gemessen an allen 88 Maps), in ihrer Originalgroesse: 1 Bildpunkt = 1 Einheit.
Aufruf: deusex.py <Ordner mit Deus Ex> <Datenordner des Starters> entwurf|spalte|maps
 entwurf: die zwei neuen Tabellen ohne Zuordnung, fuer den ersten Import. spalte: „dx“ in die alten Tabellen. maps: die zwei neuen, DATEN muss sie dann schon enthalten."""
import sys,os,re,glob,collections,math
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from unreal import P
R=os.path.join(os.path.dirname(os.path.abspath(__file__)),'../app/Sources/Quadverse/Resources/')
KUERZEL=['d','q1','q2','q3','ut','duke','u4','tk','h2','et','ef','bl','hl','u1','b2','av','si','dx']; ALT=len(KUERZEL)-1
KARTEN={'dxmp_smuggler':('DXMP_Smuggler','industrie'),'dxmp_cmd':('DXMP_CMD','tech')}
# Arten wie in make_tables.py: S Stein, M Metall, T Paneel, P Anzeige, F Boden, C Decke, G Erde, W Holz, B Leiste, R Stufe, K Kiste, L Lampe, D Tuer, Z Plattform, H Schaedel, N Schild
VORRAT='''S: NewYorkCity.NSF_Wall_A Catacombs.Ctcomb_6 MolePeople.phbs_hallway_a NYCBar.Bricks_b NewYorkCity.NYC_Sewer_C Catacombs.Ctcomb_3 Catacombs.Ctcomb_2 Paris.pa_cthdrl_03 UNATCO.Uob_Far_Wall_B NYCBar.Uob_Concrete NewYorkCity.warewallB_128 FreeClinic.FC_Wall_05 CoreTexConcrete.DrtyGrayBlock_A CoreTexConcrete.DrtyBrwnBlock_A NewYorkCity.NYC_Brick_01 NewYorkCity.NYC_Brick_02 HK_BuildingExt.ClenGreyCncrt_A Paris.pa_brickwall_d Airfield.AF_Wall_06 CoreTexStone.tanwall Airfield.AF_Cindrbloc_B FreeClinic.FC_AtriumWall Cmd_tunnels.Cmd_tnl_wall_1 MolePeople.phbs_wall_a area51textures.A51_Wall_14 CoreTexConcrete.flatconcrete_a
M: Rocket.DrtyMetalWall_C CoreTexMetal.StanGrayMetal_A area51textures.area51wall_c CoreTexMetal.metalwall_a CoreTexMetal.ShipGrayMetal_A CoreTexMetal.Heli_LiftMetl_A CoreTexMetal.DrtyIronWOriv_A Supertanker.N_ShWall_A CoreTexMetal.ClenGrayMetal_A CoreTexMetal.ClenGrayMetal_B HK_Helibase.Metal_A CoreTexMetal.DrtySilvMetal_A CoreTexMetal.ClenMetlPanel_A V_Com_Center.VBC_Panel_01 FreeClinic.FC_Wall_01 OceanLab.ol_wall_11
T: CoreTexWallObj.graycncrtwall_a V_Com_Center.ClenCmandWall_A V_Com_Center.ClenCncrtWall_C HK_MJ12Lab.CmptrWall_01 Airfield.AF_interwall_A Airfield.AF_Wall_05 Supertanker.N_ShWall_B Supertanker.N_ShWall_C Rocket.DrtyMetalWall_C MJ12_lab.Uob_Far_Wall_A area51textures.area51wall_c FreeClinic.FC_Wall_01 UNATCO.Uob_Far_Wall_B
P: Constructor.UC_Panel_02 CoreTexMetal.MetlBoxPanel_A CoreTexMisc.Obs_Screen_A01 CoreTexMisc.Compu_A00
F: NewYorkCity.2ndAveSub_flr HK_BuildingExt.ClenGreySdwlk_A Paris.pa_sidewalk_a UNATCO.un_heli_c MolePeople.phbs_floor_a UNATCO.LowrLevFloor_A area51textures.A51_Wall_14 Rocket.DrtyTileFloor_A CoreTexConcrete.SmthGrayCemnt_A CoreTexConcrete.grungysdwlk_a CoreTexTiles.brown_clay HK_BuildingExt.HKM_Bricks_01 NewYorkCity.NSF_Concrete_A V_Com_Center.ClenCncrtWall_I CoreTexMetal.ShipGrayMetal_A CoreTexMetal.ClenMetlPanel_A Catacombs.pa_pitwall
C: FreeClinic.FC_PlainCeiln MolePeople.phbs_ceiling_a NYCBar.Uob_Concrete UNATCO.un_heli_c area51textures.A51_Wall_13 CoreTexConcrete.flatconcrete_a Airfield.AF_LiftMetl_A Catacombs.pa_pitcmnt CoreTexMetal.Heli_LiftMetl_A
G: CoreTexEarth.RuffDarkSoils_A UNATCO.MudLake_A CoreTexEarth.DrtyBrwnEarth_A CoreTexEarth.DrtyBrwnEarth_B CoreTexEarth.TunnelRock_B Dockyard.grnd01 CoreTexFoliage.ClenGrenGrass_A Moon.Moonscape7 CoreTexEarth.LakeBed_A CoreTexConcrete.RoadBlacktop__A
W: NYCBar.BoatHouseWood_B CoreTexWood.DamgGreyWood01 UNATCO.un_woodfloor_a Paris.pa_interior_h_j BatteryPark.subwayflr CoreTexWood.BoatHouseWood_C
B: NewYorkCity.NSF_DoorTrim_H Catacombs.Paris_Wall_07 area51textures.area51pipes_b MolePeople.sub_beam_a CoreTexMetal.metalwall_a NewYorkCity.NSF_Metal_A MolePeople.sub_beam_b
R: V_Com_Center.ClenGreyStair_A Supertanker.ST_StairFrnt_A MolePeople.mp_StairFront
K: CoreTexWood.DrtyWoodCrate_B Dockyard.boxes01 CoreTexMetal.MetlBoxPanel_A UNATCO.un_CargoBox_A
L: HK_MJ12Lab.Lights_A V_Com_Center.ClenGrenLight_A HK_Interior.light1b OceanLab.ol_light_01 area51textures.A51_Light_04 Catacombs.pa_sqrlight V_Com_Center.VBC_Light_01 BatteryPark.BP_LightLens2 Rocket.ClenRedLight_B
D: CoreTexMetal.DrtyMetlDoor_C CoreTexMetal.DrtyMetlDoor_A Airfield.AF_HangerDoor_A Rocket.BlastDoor_A CoreTexWood.LockWoodDoor_A Airfield.AF_MetalDoor_C
Z: area51textures.Area51Wall_A
H: Catacombs.SkullWall_01
N: CoreTexMisc.Exitsign_b FreeClinic.FC_Sign_01'''
VORRAT={l[0]:l[3:].split() for l in VORRAT.split('\n')}
# In welcher Gegend die Textur im Original steht. Was hier nicht steht, passt ueberall nur zur Not
STIL={'stadt':'NewYorkCity NYCBar FreeClinic HK_BuildingExt CoreTexBrick CoreTexConcrete MolePeople BatteryPark CoreTexMisc','tech':'area51textures V_Com_Center MJ12_lab HK_MJ12Lab OceanLab UNATCO Rocket CoreTexMetal CoreTexWallObj Constructor','industrie':'Airfield Supertanker Dockyard CoreTexMetal Rocket NewYorkCity MolePeople area51textures CoreTexConcrete','stein':'Catacombs Paris CoreTexStone CoreTexEarth NewYorkCity MolePeople UNATCO CoreTexConcrete'}
SONDER={'sky':'dxmp_cmd','water':'Effects.drtywater_a','lava':'CoreTexEarth.LakeBed_A','slime':'Effects.drtywater_a','portal':'Effects.bluewater_a','cloth':'Paris.pa_carpet_b'}
REGELN=[('Marker_sky|Sky\\.|Horizon|DeusExDeco|Marker$','keep'),('Glass.*(Strek|OldeGlass|Glass_A)','keep'),('water','water'),('ladder_a|Chain|metalgrate|MetlGrate_[AB]|catwalk','mask'),('light|lite','L'),('door|Brwndoor','D'),('crate|cargo|box|lockers','K'),('sign|sn_vc|bttn|monitor|radar|keyboard|comppanel','N'),
 ('stair','R'),('Warn|Stripe|pipes|shelf|pil$|Ladr','B'),('wood|cot01','W'),('earth','G'),('CommPanel|GreenComp','P'),('CmandWall|graycncrt|GrayTrim|GrayWood|CncrtWall_C|UtilV|Rckt|A51_Wall_12|area51wall|bldng|tank','T'),('metal|mtl|HELIOS|duct|Galv','M'),('flr|floor|tile|CncrtWall_[HI]','F'),('','S')]
ARTEN={'L':'lamp','D':'fit','K':'fit','Z':'fit','N':'fit'}
# Genietes und Gesprenkeltes aus Quake 1 flimmert auf den grossen Flaechen der beiden Maps, das Mass fuer Unruhe (Felder zu 1/16) sieht so feine Muster nicht
RUHIG={'wmet1_1':'cop1_8','sfloor4_8':'metal2_2','wall16_7=64':'wall14_5','wall16_7':'wbrick1_5','wizmet1_6':'wwall1_1'}
sauber=lambda v:'textures/dx/'+re.sub('[^a-z0-9_]','-',(v.split('.')[0]+'_'+v.split('.')[-1]).lower())
def art(v): return next(a for r,a in REGELN if re.search(r,v,re.I))
def reihen(m):
    x=P(f'{SPIEL}/Maps/{KARTEN[m][0]}.dx'); return sorted((sauber(x.voll(-i-1)),x.voll(-i-1)) for i,e in enumerate(x.imp) if e[1].endswith('Texture'))
def kopf(): return open(R+'biodm.txt').readline() if 'Deus Ex' in open(R+'biodm.txt').readline() else open(R+'biodm.txt').readline().replace('\tSiN\t','\tSiN\tDeus Ex\t')
def schreib(m,Z): open(R+m+'.txt','w').writelines([kopf()]+['\t'.join(z)+'\n' for z in Z])
def himmel(m,fremd): return [f'textures/dx/himmel_{m}','sky','lm','*','*','*']+fremd+['-','*']
def entwurf():
    for m in KARTEN:
        aus=[]
        for n,v in reihen(m): a=art(v); aus.append([n,a if a in('keep','mask','water') else ARTEN.get(a,'tile'),'lm','*','*','*']+['-']*len(KUERZEL)+['1:0:1:0'])
        schreib(m,aus+[himmel(m,['-']*ALT)]); print(m,len(aus))
# ---------- Messen: mittlere Farbe und Unruhe der Bilder, wie sie im Import liegen ----------
class Bilder:
    def __init__(s,D):
        import zipfile; s.D=D+'/quadverse/'; s.sh={}; s.q3={}; s.c={}
        for p in sorted(glob.glob(D+'/baseq3/pak*.pk3')):
            z=zipfile.ZipFile(p); s.q3|={n.lower():(z,n) for n in z.namelist()}
        t='\n'.join(re.sub(r'//[^\n]*','',z.read(n).decode('latin1')) for k,(z,n) in s.q3.items() if k.startswith('scripts/') and k.endswith('.shader'))+'\n'+open(s.D+'scripts/gen.shader',encoding='latin1').read()
        for m in re.finditer(r'^[ \t]*([^\s{}]+)[ \t]*\r?\n?\s*\{((?:[^{}]|\{[^{}]*\})*)\}',t,re.M):
            b=[b for b in re.findall(r'^\s*(?:clamp)?map\s+([^\s$]\S*)',m[2],re.M|re.I)+re.findall(r'^\s*animmap\s+\S+\s+(\S+)',m[2],re.M|re.I) if not re.search('env(?!rnmts)|fx/|detail_',b)]
            if b: s.sh[m[1].lower()]=b[0].lower()
    def lade(s,n):
        import io; from PIL import Image
        p=re.sub(r'\.(tga|jpg|png)$','',s.sh.get(n.lower(),n.lower()))
        for e in('.tga','.jpg','.png'):
            if os.path.exists(s.D+p+e): return Image.open(s.D+p+e).convert('RGB')
            if p+e in s.q3: z,k=s.q3[p+e]; return Image.open(io.BytesIO(z.read(k))).convert('RGB')
    def mass(s,n):
        """(Farbe, Kontrast in Feldern zu 1/16 der Breite) oder None"""
        if n not in s.c: b=s.lade(n); s.c[n]=wert(b) if b else None
        return s.c[n]
def wert(b):
    from PIL import Image
    q=b.resize((16,16),Image.BOX).tobytes(); d=[q[i:i+3] for i in range(0,768,3)]; m=[sum(c[i] for c in d)/256 for i in range(3)]; h=[.3*c[0]+.59*c[1]+.11*c[2] for c in d]; g=sum(h)/256
    l=.3*m[0]+.59*m[1]+.11*m[2]+4; return (l*.35,60*(m[0]-m[2])/l,60*(m[1]-(m[0]+m[2])/2)/l),math.sqrt(sum((x-g)**2 for x in h)/256)/max(8,g)
def zuordnung(D,m): return {t[0].lower():t[1:] for t in (l.split() for l in open(f'{D}/quadverse/gen/{m}.txt',encoding='latin1')) if len(t)>5}
def quelle():
    """VORRAT und CHARAKTER aus make_tables.py, ohne es laufen zu lassen"""
    t=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'make_tables.py')).read(); r={}
    for n in('VORRAT','CHARAKTER'): a=t.index(f'\n{n}={{'); exec(t[a:re.compile(r"\}\n(?=[A-Z#]+)").search(t,a).end()],r)
    return {x:{q:{l[0] for l in v.split('\n') if q in l[3:].split()} for q in {q for l in v.split('\n') for q in l[3:].split()}} for x,v in r['VORRAT'].items()},r['CHARAKTER']
def stamm(q): return re.split('[=!%]',q)[0]
def art_von(z,V):
    """Art einer Zeile: was die Texturen aller Aeren gemeinsam haben"""
    c=collections.Counter()
    for x,q in zip(KUERZEL[:ALT],z[6:]):
        q=stamm(q).split(':')[0].replace('mission pack/','').replace('envrnmts/','') if x in('av','q3','et','ef') else stamm(q)
        a=V[x].get(q) or next((w for k,w in V[x].items() if k.split(':')[0].replace('mission pack/','').replace('envrnmts/','')==q),())
        for y in a: c[y]+=1/len(a)
    return {y for y,v in c.items() if v>.75*max(c.values())} if c else {'S','M','T'}
abstand=lambda a,b:math.dist(a,b)
def dxbilder():
    from PIL import Image; W={}; pk={}; dat={os.path.basename(f).lower():f for d in('System','Textures') for f in glob.glob(f'{SPIEL}/{d}/*')}
    for q in {q for l in VORRAT.values() for q in l}|set(SONDER.values())-{'dxmp_cmd'}:
        p,n=q.split('.'); f=dat.get(p.lower()+'.utx') or dat[p.lower()+'.u']; x=pk.get(f) or pk.setdefault(f,P(f))
        try: w,h,px,pal=x.textur(n)
        except StopIteration: raise SystemExit(q+' gibt es nicht')
        if isinstance(pal,bytes) and len(px)>=w*h>0: W[q]=(*wert(Image.frombytes('RGB',(w,h),b''.join(pal[4*c:4*c+3] for c in px[:w*h]))),w)
        else: print(q,'ohne Bild')
    return W
def spalte():
    from flaechen import flaechen
    V,CH=quelle(); B=Bilder(DATEN); W=dxbilder(); zahl=collections.Counter(); ohne=collections.Counter()
    for f in sorted(glob.glob(R+'*.txt')):
        m=os.path.basename(f)[:-4]
        if m=='aeren' or m in KARTEN: continue
        Z=[l.rstrip('\n').split('\t') for l in open(f)]; ch=STIL[CH.get(m,'tech')].split(); traegt=collections.Counter()
        try: G={n:sum(a for _,a,_ in l) for n,l in flaechen(DATEN,m).items()}
        except TypeError: G={}; print(m,'fehlt im Import')
        ges=sum(G.values()) or 1; reihe=sorted((z for z in Z if z[0][0]!='#'),key=lambda z:-G.get(z[0].lower(),0))
        for z in reihe:
            if len(z)==7+len(KUERZEL): z.pop(6+ALT)   # zweiter Lauf
            while len(z)<6+ALT: z.append('-')
            a=z[1].split('^')[0]; e='-'
            if a in('sky','water','lava','portal','cloth'): e=SONDER['slime' if a=='water' and re.search('slime|nukage|goo|sewer|acid|toxic|swamp',' '.join(z[:1]+z[6:8]).lower()) else a]
            elif a in('tile','fit','lamp','light') and any(q!='-' for q in z[6:6+ALT]):
                arten={'L'} if a in('lamp','light') else art_von(z,V); v=B.mass(z[0]); ohne[m]+=not v; v=v[0] if v else (30,0,0); best=None; anteil=G.get(z[0].lower(),0)/ges; motiv=sum(q.endswith('!') for q in z[6:6+ALT])>ALT/2
                if a=='fit' and not arten&set('KDZN'): arten={'K'}
                for k,l in VORRAT.items():
                    for q in l:
                        if q not in W or not(k in arten or k in 'SMT' and arten&set('SMT')): continue
                        c=abstand(W[q][0],v)+(0 if k in arten else 4)-(3 if q.split('.')[0] in ch else 0)+20*W[q][1]*(k not in 'KDZNLPRB')+18*max(0,(traegt[q]+anteil)/1-.3)-(1.5 if traegt[q] else 0)
                        if best is None or c<best[0]: best=(c,q,k)
                _,q,k=best; e=q if a!='tile' else f'{q}={max(64,W[q][2])}'; e+='!'*(motiv or z[1][:3]=='fit'); traegt[q]+=anteil if a=='tile' else 0
                if a=='tile': zahl[q]+=anteil
            letzte=z.pop() if len(z)==7+ALT else '*'; z+=[e,letzte]
        Z[0]=kopf().rstrip('\n').split('\t'); open(f,'w').writelines('\t'.join(z)+'\n' for z in Z)
    print('ohne Bild gemessen:',{m:n for m,n in ohne.items() if n}); s=sum(zahl.values()); print(' '.join(f'{q.split(".")[1]}:{v/s:.1%}' for q,v in zahl.most_common(40)))
def maps():
    from flaechen import flaechen,raster
    V,CH=quelle(); B=Bilder(DATEN); K=[collections.defaultdict(list) for _ in range(ALT)]; SO={}
    for f in sorted(glob.glob(R+'*.txt')):   # jede Zelle, die in den fertigen Tabellen steht, ist ein geprueftes Angebot
        m=os.path.basename(f)[:-4]
        if m=='aeren' or m in KARTEN: continue
        try: zu=zuordnung(DATEN,m)
        except OSError: continue
        for l in open(f):
            z=l.rstrip('\n').split('\t'); a=z[1].split('^')[0]
            if l[0]=='#' or len(z)<7+ALT: continue
            if a in('sky','water') and not re.search('slime|nukage|goo',z[0]): 
                for i in range(ALT):
                    if z[6+i]!='-': SO.setdefault(a,[collections.Counter() for _ in range(ALT)])[i][z[6+i]]+=1
            if a not in('tile','fit','lamp') or '^' in z[1] or z[0].lower() not in zu: continue
            arten={'L'} if a=='lamp' else art_von(z,V)
            for i,s in enumerate(zu[z[0].lower()][:ALT]):
                if z[6+i]!='-' and s!='-': K[i][z[6+i]].append((a,arten,s,CH.get(m)))
    A=[]
    for i,k in enumerate(K):
        l=[]
        for q,v in k.items():
            w=B.mass(v[0][2])
            if not w: continue
            c=collections.Counter(y for t in v for y in t[1]); eigen=V[KUERZEL[i]].get(stamm(q)) or {y for y,n in c.items() if n>=.6*max(c.values())}
            l.append((q,v[0][0],eigen,w,len(v),{t[3] for t in v}))
        A.append(l)
    for m in KARTEN:
        F=flaechen(DATEN,m); ges=sum(a for l in F.values() for _,a,_ in l) or 1; traegt=[collections.Counter() for _ in range(ALT)]; aus={}; R_=reihen(m)
        for n,v in sorted(R_,key=lambda t:-sum(a for _,a,_ in F.get(t[0],[]))):
            f=F.get(n,[]); g=sum(a for _,a,_ in f); k=art(v); lage=':'.join(f'{x:g}' for q in(0,1) for x in raster(f,q)) if f else '1:0:1:0'
            if len(k)==1 and k in 'SMTFCGW' and g: oben,unten=(sum(a for d,a,_ in f if d*s>.6)/g for s in(1,-1)); k='C' if unten>.6 and k!='W' else 'F' if oben>.6 and k in 'SMTC' else 'M' if k in 'FC' and oben+unten<.3 else k
            typ=k if k in('keep','mask','water') else ARTEN.get(k,'tile'); sp=['-']*ALT
            if k=='water': sp=[c.most_common(1)[0][0] for c in SO['water']]
            elif len(k)==1:
                w=(B.mass(n) or ((30,0,0),0))[0]
                for i in range(ALT):
                    best=None
                    for q,a,arten,(farbe,unruhe),zahl,wo in A[i]:
                        if a!=typ or typ=='tile' and not(k in arten or k in 'SMTB' and arten&set('SMT')) or typ=='fit' and not k in arten: continue
                        c=abstand(farbe,w)+(0 if k in arten else 4)-(3 if KARTEN[m][1] in wo else 0)-min(3,math.log2(zahl))+30*max(0,unruhe-.12)*(typ=='tile')+18*max(0,(traegt[i][q]+g/ges)-.3)-(1.5 if traegt[i][q] else 0)
                        if best is None or c<best[0]: best=(c,q)
                    if best: sp[i]=best[1]; traegt[i][best[1]]+=g/ges
            sp[1]=RUHIG.get(sp[1],sp[1]); aus[n]=[n,typ,'lm','*','*','*']+sp+['-',lage]
        schreib(m,[aus[n] for n,_ in R_]+[himmel(m,[c.most_common(1)[0][0] for c in SO['sky']])]); print(m,len(aus),[(x,sum(z[6+i]=='-' and z[1] in('tile','fit','lamp') for z in aus.values())) for i,x in enumerate(KUERZEL[:ALT])])
if __name__=='__main__': SPIEL,DATEN=sys.argv[1:3]; {'entwurf':entwurf,'spalte':spalte,'maps':maps}[sys.argv[3]]()
