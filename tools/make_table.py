"""Schreibt die Texturtabelle fuer q3dm1: Name, Art, Wiederholung in Einheiten, Helligkeit, Doom, Q1, Q2.
Enthaelt nur Namen und Messwerte, keine Bilder. Aufruf: make_table.py <baseq3-Ordner> > q3dm1.txt"""
import sys,zipfile,struct,collections,statistics as st,math,io
from PIL import Image
B=sys.argv[1]; files={}
for i in range(9):
    z=zipfile.ZipFile(f'{B}/pak{i}.pk3')
    for n in z.namelist(): files[n.lower()]=(z,n)
rd=lambda n:files[n][0].read(files[n][1])
def lum(n):
    for e in('.tga','.jpg'):
        if n+e in files:
            r,g,b=Image.open(io.BytesIO(rd(n+e))).convert('RGB').resize((1,1),Image.BOX).getpixel((0,0)); return round(.3*r+.59*g+.11*b)
    return 0
# Kurzname: (Art, Doom, Quake 1, Quake 2). Doom-Boeden beginnen mit ~, '-' heisst: Q3-Fassung behalten.
# Art: tile = im Originalmassstab kacheln, fit = Motiv einmal je Wiederholung, sky/lava = Sonderfaelle
M={}
def m(names,kind,d,q1,q2):
    for n in names.split(): M[n]=(kind,d,q1,q2)
m('skies/tim_hell','sky','RSKY1','sky4','space1')
m('liquids/lavahell_750 liquids/lavahellflat_400','lava','~LAVA1','*lava1','e1u2/brlava')
m('gothic_trim/pitted_rust3 gothic_trim/pitted_rust gothic_trim/metalsupsolid gothic_trim/km_arena1tower_short','tile','METAL','cop1_8','e1u1/metal3_1')
m('gothic_floor/metalbridge06 gothic_floor/metalbridge06broke organics/dirt2','tile','~FLAT1','sfloor1_2','e1u1/floor3_1')
m('gothic_trim/metalsupport4b','tile','SUPPORT3','wmet1_1','e1u1/wsupprt1_3')
m('gothic_block/blocks15','tile','BRICK7','wall3_4','e1u1/c_met8_2')
m('gothic_ceiling/woodceiling1b_dark gothic_ceiling/woodceiling1a','tile','WOOD5','wizwood1_4','e1u1/wtroof4_2')
m('gothic_floor/largerblock3b gothic_floor/largerblock3b_ow gothic_block/largerblock3blood gothic_floor/center2trn','tile','BRICK6','wceiling5','e1u1/metal3_3')
m('gothic_block/killblock gothic_block/killblockgeomtrn gothic_trim/metaldemonkillblock gothic_block/killblock_i gothic_block/killblock_i4 gothic_block/demon_block15fx','tile','STONE2','wwall1_1','e1u1/grnx2_1')
m('gothic_block/blocks18c_3 gothic_block/blocks18b gothic_block/blocks18c gothic_block/blocks11b gothic_block/blocks17 sfx/computer_blocks17 gothic_floor/blocks17floor2','tile','GSTONE1','wall14_5','e1u1/c_met7_2')
m('gothic_wall/supportborder_blue_b gothic_wall/supportborder_blue_c gothic_door/xian_tourneyarch_inside2','tile','METAL2','wizmet1_1','e1u1/pip04_3')
m('skin/chapthroat skin/skin6 skin/tongue_trans skin/surface8_trans skin/chapthroatooz skin/chapthroat2','tile','SKIN2','azwall1_5','e1u1/pipe1_1')
m('gothic_wall/iron01_ntech3','tile','WOODMET2','twall2_6','e1u1/comp1_2')
m('gothic_trim/pitted_rust2 gothic_trim/pitted_rust2_trans','tile','BRONZE1','cop3_1','e1u1/metal1_1')
m('gothic_wall/iron01_e','tile','~MFLR8_2','met5_1','e1u1/color1_5')
m('gothic_trim/skullsvertgray02b','tile','BIGBRIK2','wizmet1_6','e1u1/wslt1_1')
m('gothic_door/skullarch_b gothic_wall/skull4','fit','MARBFACE','dem4_1','e1u1/wndow0_3')
m('gothic_floor/xstairtop4 gothic_floor/xstairtop4bbrn gothic_floor/xstepborder3 gothic_floor/xstepborder3brn','tile','STEP4','wmet1_1','e1u1/stairs1_1')
m('gothic_trim/baseboard09_e gothic_trim/baseboard09_e2 gothic_trim/baseboard09_c3 gothic_trim/baseboard09_l2 gothic_trim/baseboard09_o3 gothic_trim/baseboard04 gothic_trim/km_arena1tower4 gothic_trim/km_arena1tower4_a gothic_door/km_arena1columna2r','tile','MARBLE1','met5_1','e1u1/metal3_5')
m('gothic_wall/slateroofc','tile','WOOD12','wmet1_1','e1u1/ggrat4_2')
m('gothic_door/skull_door_a gothic_door/skull_door_b gothic_door/skull_door_c gothic_door/skull_door_d gothic_door/skull_door_e gothic_door/skull_door_f gothic_door/skullarch_a gothic_door/skullarch_c gothic_door/km_arena1archfinalc_top gothic_door/km_arena1archfinald_mid gothic_door/km_arena1archfinald_bot','tile','WOODMET1','cop3_1','e1u1/ggrate7_1')
m('base_wall/protobanner','cloth','FIREMAG1','azwall1_5','e1u1/tram01_1')
m('gothic_light/pentagram_light1_1k','light','~TLITE6_5','light1_4','e1u2/metal12_4')
m('models/mapobjects/visor_st models/mapobjects/major_st models/mapobjects/major_h_st models/mapobjects/wallhead/lion models/mapobjects/wallhead/lion_m models/mapobjects/wallhead/wallhead02','tile','MARBLE2','wall14_5','e1u1/c_met5_1')
m('models/mapobjects/storch/storch_tall models/mapobjects/gratelamp/gratetorch2','tile','METAL','cop1_8','e1u1/metal1_2')
m('models/mapobjects/gratelamp/gratetorch2b','keep','-','-','-')
m('sfx/flame1_hell sfx/flame2 sfx/flame1side','flame','FIRE','-','-')
d=rd('maps/q3dm1.bsp'); L=[struct.unpack('<ii',d[8+8*i:16+8*i]) for i in range(17)]; lump=lambda i:d[L[i][0]:sum(L[i])]
sh=[lump(1)[j:j+64].split(b'\0')[0].decode().lower() for j in range(0,L[1][1],72)]; V,I,F=lump(10),lump(11),lump(13)
R=collections.defaultdict(list); lit={}
for j in range(0,len(F),104):
    s,_,t,fv,nv,fi,ni,lm=struct.unpack('<8i',F[j:j+32]); pw,ph=struct.unpack('<2i',F[j+96:j+104]); lit[s]=lm>=0
    P=[struct.unpack('<5f',V[(fv+k)*44:(fv+k)*44+20]) for k in range(nv)]; tri=struct.unpack(f'<{ni}i',I[fi*4:(fi+ni)*4])
    if t==2: tri=[q for y in range(ph-1) for x in range(pw-1) for q in(y*pw+x,y*pw+x+1,(y+1)*pw+x)]
    for q in range(0,len(tri),3):
        a,b,c=(P[k] for k in tri[q:q+3]); e1=[b[i]-a[i] for i in range(5)]; e2=[c[i]-a[i] for i in range(5)]; det=e1[3]*e2[4]-e2[3]*e1[4]
        if abs(det)<1e-9: continue
        # Laenge der Tangenten = Weltstrecke je Texturwiederholung
        dS=math.hypot(*[(e1[i]*e2[4]-e2[i]*e1[4])/det for i in range(3)]); dT=math.hypot(*[(e2[i]*e1[3]-e1[i]*e2[3])/det for i in range(3)])
        R[s].append((dS,dT))
print('# q3-Name\tArt\tlicht\tBreite\tHoehe\tHelligkeit\tdoom\tq1\tq2')
fehlt=[]
for i,n in enumerate(sh):
    if n=='noshader' or i not in lit: continue
    k=n.removeprefix('textures/'); 
    if k not in M: fehlt.append(n); continue
    kind,a,b,c=M[k]; w,h=(max(8,round(st.median(x[q] for x in R[i])/8)*8) if R[i] else 128 for q in(0,1))
    print(n,kind,'lm' if lit[i] else 'vx',w,h,lum(n),a,b,c,sep='\t')
print('ohne Zeile:',fehlt,'| unbenutzt:',[k for k in M if 'textures/'+k not in sh and k not in sh],file=sys.stderr)
