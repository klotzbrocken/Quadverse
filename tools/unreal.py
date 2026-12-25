"""Liest Unreal-Pakete (Version 60 bis 69, dazu 128 von UT2004): Namen, Importe, Exporte, Eigenschaften, Texturen."""
import struct,sys,os,glob
class P:
    def __init__(s,f):
        s.d=d=open(f,'rb').read(); s.f=f
        sig,v,lic,fl,nc,no,ec,eo,ic,io=struct.unpack('<IHHIiiiiii',d[:36]); assert sig==0x9E2A83C1; s.v=v
        s.names=[];p=no
        for _ in range(nc):
            if v>=64: l,p=s.ci(p); s.names.append(d[p:p+l-1].decode('latin1')); p+=l+4
            else: e=d.index(b'\0',p); s.names.append(d[p:e].decode('latin1')); p=e+5
        s.imp=[];p=io
        for _ in range(ic):
            a,p=s.ci(p);b,p=s.ci(p);o,=struct.unpack('<i',d[p:p+4]);n,p=s.ci(p+4); s.imp.append((s.names[a],s.names[b],o,s.names[n]))
        s.exp=[];p=eo
        for _ in range(ec):
            c,p=s.ci(p);u,p=s.ci(p);o,=struct.unpack('<i',d[p:p+4]);n,p=s.ci(p+4);fl,=struct.unpack('<I',d[p:p+4]);z,p=s.ci(p+4);q=0
            if z>0:q,p=s.ci(p)
            s.exp.append((c,u,o,s.names[n],fl,z,q))
    def ci(s,p):
        b=s.d[p];p+=1;neg=b&128;v=b&63
        if b&64:
            sh=6
            while 1:
                b=s.d[p];p+=1;v|=(b&127)<<sh;sh+=7
                if not b&128:break
        return (-v if neg else v),p
    def ref(s,i):
        if i==0:return None
        return s.exp[i-1][3] if i>0 else s.imp[-i-1][3]
    def cls(s,e): return 'Class' if e[0]==0 else s.ref(e[0])
    def voll(s,i):
        n=[]
        while i: 
            if i>0: n.append(s.exp[i-1][3]); i=s.exp[i-1][2]
            else: n.append(s.imp[-i-1][3]); i=s.imp[-i-1][2]
        return '.'.join(reversed(n))
    def props(s,p):
        r=[]
        while 1:
            n,p=s.ci(p);n=s.names[n]
            if n=='None':return r,p
            i=s.d[p];p+=1;t=i&15;z=(i>>4)&7;st=None
            if t==10: st,p=s.ci(p);st=s.names[st]
            if z<5:l=[1,2,4,12,16][z]
            elif z==5:l=s.d[p];p+=1
            elif z==6:l,=struct.unpack('<H',s.d[p:p+2]);p+=2
            else:l,=struct.unpack('<I',s.d[p:p+4]);p+=4
            a=0
            if i&128 and t!=3:
                a=s.d[p];p+=1
                if a&128: 
                    if a&64: a=(a&63)<<24|s.d[p]<<16|s.d[p+1]<<8|s.d[p+2];p+=3
                    else: a=(a&127)<<8|s.d[p];p+=1
            b=s.d[p:p+l];p+=l
            if t==1:v=b[0]
            elif t==2:v=struct.unpack('<i',b)[0]
            elif t==3:v=bool(i&128)
            elif t==4:v=struct.unpack('<f',b)[0]
            elif t==5:v=('obj',s.ci(p-l)[0])
            elif t==6:v=s.names[s.ci(p-l)[0]]
            elif t==10 and st in('Vector','Rotator'):v=struct.unpack('<3f' if st=='Vector' else '<3i',b[:12])
            elif t==13:v=b[1:-1].decode('latin1') 
            else:v=(st,b)
            r.append((n,a,v))
    def start(s,e):
        p=e[6]
        if e[4]&0x02000000: # RF_HasStack
            n,p=s.ci(p)
            if n: 
                _,p=s.ci(p); p+=12
                _,p=s.ci(p)
        return p
    def objs(s,k): return [e for e in s.exp if s.cls(e)==k]
    def textur(s,name):
        """(Breite, Hoehe, Pixel, Palette) der groessten Stufe bis 256 Pixel. Palette None heisst DXT1 (nachtraegliche HD-Fassungen), sonst DXT3, DXT5 oder RGB."""
        e=next(e for e in s.exp if e[3].lower()==name.lower() and s.cls(e).endswith('Texture')); return s.bild(e)
    def bild(s,e):
        pr,p=s.props(s.start(e)); d={n:v for n,_,v in pr}
        if 'SourceTexture' in d:   # Wellen und Laufschrift rechnen auf einem ruhenden Bild
            i=d['SourceTexture'][1]
            if i>0: return s.bild(s.exp[i-1])
            pk,*_,n=s.voll(i).split('.'); return P(next(x for x in glob.glob(os.path.dirname(s.f)+'/*') if os.path.basename(x).lower()==pk.lower()+'.utx')).textur(n)
        n,p=s.ci(p)
        for _ in range(n):
            p+=4 if s.v>=63 else 0; z,p=s.ci(p); px=s.d[p:p+z]; w,h=struct.unpack('<ii',s.d[p+z:p+z+8]); p+=z+10
            if max(w,h)<=256: break
        if d.get('Format',0) in (3,7,8): return w,h,px,{3:None,7:b'DXT3',8:b'DXT5'}[d['Format']]
        if d.get('Format',0)==5: return w,h,bytes(x for i in range(0,4*w*h,4) for x in (px[i+2],px[i+1],px[i])),'RGB'
        _,q=s.props(s.start(s.exp[d['Palette'][1]-1])); n,q=s.ci(q); return w,h,px,s.d[q:q+4*n]
if __name__=='__main__':
    import collections
    for f in sys.argv[1:]:
        x=P(f);print(f.split('/')[-1],'v',x.v,len(x.exp),collections.Counter(x.cls(e) for e in x.exp).most_common(60))
        if f.endswith('.unr'): print('  Tex',*sorted({x.voll(-i-1) for i,m in enumerate(x.imp) if m[1] in('Texture','FireTexture','WetTexture','IceTexture','ScriptedTexture','WaterTexture','WaveTexture')}))
