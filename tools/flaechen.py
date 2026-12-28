"""Misst in einer umgewandelten Map (Format von Quake 3), wie die Texturen liegen. Gebraucht von make_tables.py."""
import struct,glob,zipfile,os,collections,math,re
def lies(daten,m):
    p=f'{daten}/quadverse/maps/{m}.bsp'
    if os.path.exists(p): return open(p,'rb').read()
    for z in sorted(glob.glob(daten+'/baseq3/pak*.pk3'),reverse=True):
        z=zipfile.ZipFile(z)
        if f'maps/{m}.bsp' in z.namelist(): return z.read(f'maps/{m}.bsp')
def flaechen(daten,m):
    """Textur -> ebene Flaechen (Stuecke derselben Ebene, die sich beruehren, sind eine): Richtung, Inhalt, kleinste und groesste Texturkoordinate"""
    d=lies(daten,m); L=[struct.unpack('<ii',d[8+8*i:16+8*i]) for i in range(17)]; lu=lambda i:d[L[i][0]:sum(L[i])]
    sh=[lu(1)[j:j+64].split(b'\0')[0].decode('latin1').lower() for j in range(0,L[1][1],72)]; V,I,F=lu(10),lu(11),lu(13); roh=collections.defaultdict(list); r={}
    for j in range(0,len(F),104):
        s,_,t,fv,nv,fi,ni,_=struct.unpack('<8i',F[j:j+32]); n=struct.unpack('<3f',F[j+84:j+96]); a=0
        if t not in(1,3) or not nv: continue
        Q=[struct.unpack('<5f',V[(fv+k)*44:(fv+k)*44+20]) for k in range(nv)]; tri=struct.unpack(f'<{ni}i',I[fi*4:(fi+ni)*4])
        for q in range(0,len(tri)-2,3):
            A,B,C=(Q[k] for k in tri[q:q+3]); u=[B[i]-A[i] for i in range(3)]; v=[C[i]-A[i] for i in range(3)]
            c=(u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]); g=math.hypot(*c); a+=g/2
            if t==3 and g and q==0: n=tuple(-x/g for x in c)   # Bauteile haben keine eigene Ebene
        roh[sh[s]].append((tuple(round(x,2) for x in n),Q,a))
    for s,l in roh.items():
        P=list(range(len(l))); ort={}; g=collections.defaultdict(list)
        def w(i):
            while P[i]!=i: i=P[i]
            return i
        for i,(n,Q,a) in enumerate(l):
            for q in Q:
                k=(n,round(q[0]),round(q[1]),round(q[2]))
                if k in ort: P[w(i)]=w(ort[k])
                else: ort[k]=i
        for i in range(len(l)): g[w(i)].append(i)
        r[s]=[]
        for G in g.values():
            Q=[q for i in G for q in l[i][1]]; r[s].append((l[G[0]][0][2],sum(l[i][2] for i in G),[(min(q[k] for q in Q),max(q[k] for q in Q)) for k in(3,4)]))
    return r
def seiten(daten,m):
    """Textur -> (Anteil ihrer Flaeche, der naeher an der roten Flagge liegt, Flaeche). Leer, wenn die Map keine Flaggen hat."""
    d=lies(daten,m); L=[struct.unpack('<ii',d[8+8*i:16+8*i]) for i in range(17)]; lu=lambda i:d[L[i][0]:sum(L[i])]; S=collections.defaultdict(lambda:[0,1e-9])
    F=[[float(x) for x in o.group(1).split()] for c in('red','blue') for e in lu(0).decode('latin1').split('}') if re.search(f'"team_ctf_{c}flag"',e,re.I) for o in [re.search(r'"origin"\s+"([^"]*)"',e)]]
    if len(F)<2: return {}
    sh=[lu(1)[j:j+64].split(b'\0')[0].decode('latin1').lower() for j in range(0,L[1][1],72)]; V=lu(10); I=lu(11); f=lu(13)
    for j in range(0,len(f),104):
        s,_,t,fv,nv,fi,ni,_=struct.unpack('<8i',f[j:j+32]); Q=[struct.unpack('<3f',V[(fv+k)*44:(fv+k)*44+12]) for k in range(nv)]; tri=[0,1,2] if t==2 else struct.unpack(f'<{ni}i',I[fi*4:(fi+ni)*4])
        for q in range(0,len(tri)-2,3):
            A,B,C=(Q[k] for k in tri[q:q+3]); u=[B[i]-A[i] for i in range(3)]; v=[C[i]-A[i] for i in range(3)]; a=math.hypot(u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]); M=[(A[i]+B[i]+C[i])/3 for i in range(3)]
            S[sh[s]][1]+=a; S[sh[s]][0]+=a*(math.dist(M,F[0])<math.dist(M,F[1]))
    return {n:(r/g,g) for n,(r,g) in S.items() if g>1}
def raster(f,achse):
    """(p,o): So viele Wiederholungen des Originals darf ein Motiv hoechstens umfassen, ohne angeschnitten zu werden, und wo es beginnt."""
    A=sum(a for _,a,_ in f) or 1; ganz=lambda x:abs(x-round(x))<.03
    for p in(8,6,4,3,2,1):
        c=collections.Counter()
        for _,a,e in f:
            lo,hi=e[achse]
            if ganz(lo) and ganz(hi) and (round(hi)-round(lo))%p==0: c[round(lo)%p]+=a
        if c and c.most_common(1)[0][1]>.7*A: return p,c.most_common(1)[0][0]
    s=0; l=sorted((e[achse][1]-e[achse][0],a,e[achse][0]) for _,a,e in f)
    for w,a,lo in l:   # krumme Masse: die mittlere Flaeche zaehlt
        s+=a
        if s>=A/2: break
    if w>=1: return 1,0
    c=collections.Counter()
    for v,a,o in l:
        if abs(v-w)<.03: c[round(o%1,2)]+=a
    return max(.03,round(w,3)),c.most_common(1)[0][0]
if __name__=='__main__':   # Selbsttest: zwei Waende ueber je zwei Wiederholungen, dann eine schmale Leiste
    assert raster([(0,9,[(0,2),(0,1)]),(0,9,[(2,6),(0,1)])],0)==(2,0) and raster([(0,9,[(1,3),(0,1)])],0)==(2,1) and raster([(0,9,[(0,2),(.25,.5)])],1)==(.25,.25); print('ok')
