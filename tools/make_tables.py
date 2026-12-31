"""Schreibt die Texturtabellen der Maps: Welche Textur steht in welcher Welt fuer welche?
Ordnet nach Art (Stein, Metall, Boden ...) und nimmt dann aus dem Stil der Map in dieser Welt die farblich naechste, je Art so wenige wie moeglich.
Die Tabellen enthalten nur Namen und Messwerte, keine Bilder.
Aufruf: make_tables.py <Ordner mit Doom, Quake, Quake2-Yamagi, Quake 3 Arena, UT99, Duke3D, UT2004, Blood, Half-Life, Unreal, Blood II, Aliens vs Predator, SiN> <Zielordner> [Map ...]
Welche Texturen eine Map aus UT2004 oder Turok 2 braucht, weiss nur der Umrechner: vorher `Quadverse --stoffe <UT2004> <Datei> <Turok 2>`, dann U4LISTE=<Datei>. Für Turok 2 stehen dort auch die Messwerte.
Hexen II und Enemy Territory liegen selten neben den anderen: HEXEN=<Ordner data1>, ET=<Ordner etmain>. Elite Force II: EF=<Ordner mit den PK3 beider CDs>.
Wie die Texturen in der Map liegen, wird an einer schon umgewandelten Fassung gemessen: DATEN=<Datenordner des Starters>.
Achtung: Die Tabellen sind danach für ruhige Wände nachbearbeitet (Name=Breite%Kontrast). Ein neuer Lauf überschreibt das; für die betroffene Map danach neu wählen.
Deus Ex ist hier nicht enthalten: Die Spalte „dx“ und die zwei Maps schreibt tools/deusex.py dazu."""
import sys,struct,zipfile,re,io,glob,os,math,statistics as st,collections
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from PIL import Image
from unreal import P
from flaechen import flaechen,raster,lies,seiten
G=sys.argv[1]; ZIEL=sys.argv[2]; NUR=sys.argv[3:]
WELTEN=['d','q1','q2','q3','ut','duke','u4','tk','h2','et','ef','bl','hl','u1','b2','av','si']
MAPS={'sincity':'si','biodm':'si','b2bodies':'b2','b2midgard':'b2','b2area15':'b2','b2keep':'b2','tkcity5':'tk','tkcity4':'tk','tkmarshes5':'tk','dmariza':'u1','dmradikus':'u1','dmtundra':'u1','dmelsinore':'u1','map01':'d','map07':'d','map11':'d','map16':'d','dm3':'q1','dm4':'q1','dm6':'q1','dm2':'q1','q2dm1':'q2','q2dm3':'q2','q2dm8':'q2','q3dm1':'q3','q3dm6':'q3','q3dm17':'q3','dm-deck16':'ut','dm-morpheus':'ut','dm-turbine':'ut','e1l1':'duke','e3l4':'duke','e3l9':'duke','e1l7':'duke','dm-rankin':'u4','dm-deck17':'u4','dm-1on1-roughinery':'u4','q2dm2':'q2','q3dm13':'q3','dm-curse':'ut','dm-compressed':'u4','tkhive':'tk','tkmarsh':'tk','tkcave':'tk','tktemple':'tk','ravdm5':'h2','ravdm3':'h2','ravdm2':'h2','ravdm1':'h2','etbunker':'et','etoldtown':'et','etbank':'et','etgarrison':'et','dm_kirk':'ef','dm_quarterdeck':'ef','ctf2':'q1','ctf4':'q1','q2ctf2':'q2','q2ctf5':'q2','q3ctf1':'q3','q3ctf4':'q3','ctf-coret':'ut','ctf-face':'ut','ctf-grendelkeep':'u4','ctf-geothermal':'u4','tkgraveyard':'tk','tkhivectf':'tk','dm_ctf_station':'ef','dm_t2_new':'ef','bb3':'bl','bb5':'bl','bb7':'bl','bb8':'bl','crossfire':'hl','stalkyard':'hl','datacore':'hl','undertow':'hl'}
UTMAP={'dm-deck16':'DM-Deck16][','dm-morpheus':'DM-Morpheus','dm-turbine':'DM-Turbine','dm-curse':'DM-Curse][','ctf-coret':'CTF-Coret','ctf-face':'CTF-Face','dmariza':'DmAriza','dmradikus':'DmRadikus','dmtundra':'DmTundra','dmelsinore':'DmElsinore'}

# Vorrat je Welt. S Stein, M Metall, T Technik, P Geraete, F Boden, G Erde und Fels, C Decke, W Holz, B Traeger und Leisten, R Stufen, K Kiste, L Licht, D Tuer, Z Sprung- und Teleportplatte, H Haut, N Schild
VORRAT={
'd':'''S: BRICK7 BRICK6 BRICK10 BRICK11 GSTONE1 BIGBRIK1 BIGBRIK2 STONE2 STONE3 STONE4 STUCCO1 MARBLE1 MARBLE2 GRAY5 GRAY7 BSTONE1 TANROCK4 STONE6 CEMENT7
M: METAL METAL2 METAL3 METAL4 BROWNGRN BROWN144 BROWN96 BROWN1 BRONZE1 BRONZE3 SHAWN2 BROWNHUG SPACEW2 MODWALL1
T: STARTAN3 STARG3 STARG2 STARGR2 TEKWALL4 TEKWALL6 TEKGREN1 TEKGREN2 GRAYBIG COMPSPAN PIPEWAL2 BIGDOOR1
P: COMPSTA1 COMPSTA2 COMPWERD SPACEW3 COMPBLUE
F: ~FLOOR4_8 ~FLOOR4_1 ~FLOOR7_1 ~FLOOR5_1 ~FLOOR5_4 ~FLAT5_4 ~FLAT1 ~FLAT4 ~FLOOR0_1 ~FLOOR3_3 ~FLAT20 ~SLIME15 ~SLIME14 ~FLAT18 ~FLAT23 ~FLAT14 ~FLAT3
C: ~CEIL5_2 ~CEIL3_5 ~CEIL5_1 ~FLAT5_5 ~CEIL3_1 ~FLAT19
G: ~RROCK19 ~RROCK16 ~RROCK09 ~GRASS1 ~FLAT10 ROCK5 ROCK2 ~MFLR8_3 ~MFLR8_4 SP_ROCK1
W: WOOD5 WOOD12 WOOD1 ~FLAT5_1 ~FLAT5_2
B: SUPPORT2 SUPPORT3 WOODMET1 METAL2 PIPE4 METAL6
R: STEP1 STEP4 STEP2 STEP6
K: CRATE1 CRATE2 CRATWIDE
L: LITE5 LITE3 ~TLITE6_1 ~TLITE6_5 ~TLITE6_4 ~CEIL1_2 ~GRNLITE1 ~FLOOR1_7
D: BIGDOOR2 BIGDOOR3 BIGDOOR4 BIGDOOR6 SPCDOOR3
Z: ~GATE1 ~GATE4
H: SKIN2 SKSNAKE1 SP_FACE1
N: EXITSIGN MARBFACE''',
'q1':'''S: city2_1 city2_3 city2_5 city2_7 city4_2 city4_6 city5_1 city6_7 wall3_4 wall14_5 wall16_7 wall9_8 wwall1_1 wbrick1_5 wceiling5 stone1_3 stone1_7 dung01_1 bricka2_1 wizmet1_6 church1_2 rock4_2
M: metal1_1 metal1_2 metal1_3 metal2_2 metal4_4 metal5_2 cop1_1 cop1_4 cop1_8 cop2_3 cop3_1 emetal1_3 ecop1_1 wmet1_1 wmet4_2 wmet4_8 mmetal1_2 met5_1 nmetal2_1 twall2_1
T: tech01_1 tech02_1 tech03_1 tech04_1 tech04_4 tech05_1 tech06_1 tech07_1 tech07_2 tech08_1 tech08_2 tech09_3 tech11_1 tech13_2 twall1_1 twall1_2 twall2_6 twall3_1
P: comp1_1 comp1_2 comp1_4 comp1_5 comp1_7
F: sfloor1_2 sfloor3_2 sfloor4_1 sfloor4_2 sfloor4_5 sfloor4_6 sfloor4_7 sfloor4_8 afloor1_4 afloor3_1 metflor2_1 floor01_5
C: ceiling1_3 ceiling4 wceiling4 ceil1_1 sfloor4_8
G: ground1_1 ground1_2 ground1_5 ground1_6 ground1_7 rock1_2 rock3_7 rock4_1 wgrnd1_6 wgrass1_1
W: wood1_1 wood1_5 wizwood1_4 wizwood1_2 woodflr1_2
B: tech02_1 twall1_1 wmet1_1 metal2_1 cop2_1 wizmet1_1 column1_2 dr05_2
R: wmet1_1 metal2_1 cop1_1 azfloor1_1
K: crate0_side crate1_side crate0_top crate1_top
L: tlight01 tlight02 tlight07 tlight08 tlight09 tlight11 light1_4 light3_8 light3_5
D: door01_2 door02_1 door04_1 adoor01_2 edoor01_1 dr01_1
Z: tele_top
H: azwall1_5 dem4_1
N: exit01 dem4_1 skill1''',
'q2':'''S: e1u1/c_met7_2 e1u1/c_met8_2 e1u1/c_met5_1 e1u1/grnx2_1 e1u1/wslt1_1 e1u1/metal3_5 e1u1/metal3_3 e1u2/wall1_1 e1u2/wall1_2 e1u1/rocks19_1
M: e1u1/metal1_1 e1u1/metal1_2 e1u1/metal1_3 e1u1/metal2_1 e1u1/metal3_1 e1u1/metal3_2 e1u1/metal3_5 e1u1/metal5_1 e1u1/metal6_1 e1u1/metal14_1 e1u1/grnmt1_1 e1u1/red1_1 e1u1/color1_5 e1u2/metal4_1 e1u2/metal5_1 e1u2/metal9_2
T: e1u1/c_met5_1 e1u1/c_met5_2 e1u1/c_met11_2 e1u1/grnx1_1 e1u1/grnx2_2 e1u1/grnx3_1 e1u1/color1_1 e1u1/color1_3 e1u1/color1_4 e1u1/red1_2 e1u1/belt1_2
P: e1u1/comp1_1 e1u1/comp1_2 e1u1/comp3_1 e1u1/comp5_1 e1u1/comp9_1
F: e1u1/floor1_3 e1u1/floor3_1 e1u1/floor3_2 e1u1/floor3_3 e1u1/florr1_5 e1u1/florr1_6 e1u1/florr1_8 e1u1/florr2_8 e1u1/ggrat4_2 e1u1/grate2_1 e1u2/plate1_5
C: e1u1/ceil1_1 e1u1/ceil1_2 e1u1/ceil1_3 e1u1/metal3_7 e1u1/metal2_4
G: e1u1/flat1_1 e1u1/flat1_2 e1u1/grass1_4 e1u1/rocks16_2 e1u1/rocks19_1 e1u1/rocks22_1
W: e1u1/wtroof4_2 e1u1/box3_1
B: e1u1/support1_1 e1u1/support1_3 e1u1/wsupprt1_3 e1u1/pip04_3 e1u1/pipe1_1 e1u1/ggrate7_1
R: e1u1/stairs1_1 e1u3/stairs1_3
K: e1u1/box1_5 e1u1/box3_2 e1u1/box3_3 e1u1/crate1_1 e1u1/crate1_3
L: e1u1/ceil1_4 e1u1/ceil1_7 e1u1/baselt_2 e1u1/baselt_3 e1u1/baselt_b e1u2/metal12_4 e1u1/plite1_1 e1u2/wslt1_5 e1u1/ceil1_28 e1u1/baslt3_1
D: e1u1/dr01_2 e1u1/dr02_1 e1u1/dr04_1 e1u1/grndoor1 e1u1/exitdr01_1
Z: e1u1/btelev e1u1/timpod
H: e1u1/pipe1_1 e1u1/redfield
N: e1u1/endsign2 e1u1/wndow0_3 e1u1/sign1_1''',
'q3':'''S: gothic_block/blocks11b:128 gothic_block/blocks15:128 gothic_block/blocks17:128 gothic_block/blocks18b:128 gothic_block/blocks18c:128 gothic_block/killblock:128 gothic_floor/largerblock3b:256 gothic_wall/streetbricks10:128 gothic_wall/goldbrick:128 gothic_wall/iron01_e:128 base_wall/concrete:128 base_wall/concrete_dark:128
M: base_wall/rusted3:64 base_wall/greenmet2b:128 base_wall/redmet:128 base_wall/bluemetal2:128 base_trim/pewter:128 base_trim/dirty_pewter:128 base_support/metal3_3:64 base_support/metal1_1:64 base_support/metal14_1:64 gothic_trim/pitted_rust3:128 gothic_trim/pitted_rust:64 base_wall/patch10_beatup2:128 base_trim/deeprust:64 base_trim/tin:64
T: base_wall/basewall01:128 base_wall/basewall02:128 base_wall/basewall03:128 base_wall/atech1_e:128 base_wall/atech1_a:128 base_wall/c_met5_2:128 base_wall/c_met7_2:128 base_wall/patch10:128 base_wall/metaltech06final:128 base_wall/metaltech12final:128 base_wall/metalfloor_wall_15:128 base_wall/steed1ge:128
P: base_wall/comp3:128 base_wall/comp3b:128
F: base_floor/diamond2:128 base_floor/diamond2c:128 base_floor/clangdark:64 base_floor/clang_floor:128 base_floor/metfloor1:64 base_floor/tilefloor7:128 base_floor/pjgrate1:64 base_floor/pjgrate2:64 base_floor/techfloor:128 base_trim/slots1_1:64 gothic_floor/metalbridge06:64 base_floor/concretefloor1:128 gothic_floor/blocks17floor2:128
C: base_floor/tilefloor7:128 base_floor/metaltechfloor01final:128 base_wall/metalfloor_wall_10:128 gothic_ceiling/woodceiling1a:128
G: organics/dirt2:128 organics/dirt:128 organics/grass3:128 stone/pjrock16:256 stone/pjrock1:256 base_floor/dirt:128
W: gothic_ceiling/woodceiling1a:128 gothic_ceiling/woodceiling1b_dark:128
B: base_support/support1rust:64 base_support/support1shiny:64 base_support/wplat1_1:32 gothic_trim/metalsupport4b:128 base_trim/basemetalsupport:128 base_support/x_support:64 base_support/pipecolumn4:128
R: gothic_floor/xstepborder3:128 base_trim/pewterstep:64
K: base_object/boxq3_3:0 base_object/boxq3_3b:0 base_object/boxq3_4:0 base_object/boxq3_4b:0
L: base_light/wsupprt1_12:0 base_light/ceil1_4:0 base_light/ceil1_38:0 base_light/ceil1_39:0 base_light/light1:0 base_light/light1red:0 base_light/light1blue:0 base_light/proto_light:0
D: base_door/shinymetaldoor:0 base_door/kcdm18talldoorpatch10top:0
Z: gothic_floor/pent_metalbridge06:0
H: skin/skin6:128
N: base_wall/q3tourney1:0 gothic_wall/skull4:0''',
'ut':'''S: UTtech1.ClifBrk3 UTtech1.ClifBrk4 UTtech1.ClifConc UTtech1.ClifCon1 UTtech1.ClifCon2 UTtech1.Cliffbr5 Mine.Mbrkbase Mine.mconcre Ancient.BRIXGBAS Ancient.A_bs2 Ancient.WALLA UTcrypt.ut-toc-brick2 UTcrypt.ut-toc-brick3 Slums.Brick05 Slums.Conc18 city.Brickwal
M: DecayedS.Awall1 DecayedS.Base2a DecayedS.Dark1 UTtech1.bmetalbase UTtech1.metals6 UTtech1.metals3 UTtech1.cbnubase Mine.Basestel Mine.BASEIRM4 Mine.Rust2 Mine.Rustpl2 Mine.Mcmetz RainFX.Rmetl Slums.Metal08 Slums.Metalr09 UTtech2.rClfBsB2 UTtech2.rClfBsG2 UTtech2.rClfBsY2
T: UTtech2.rClfWl1a UTtech2.rClfWl2 UTtech2.rClfWl3 UTtech2.rClfWl4 UTtech2.rClfWl5x UTtech2.rClfWl7 UTtech1.bmwall3 UTtech1.bmpanels2 UTtech1.bmpanels8 UTtech1.drtpanel3 DecayedS.dWallA1 DecayedS.dWallB2 DecayedS.WALL12S
P: DecayedS.dscreen2 DecayedS.dscreen3 UTtech2.ralScrn1
F: UTtech1.floor1a UTtech1.bmFloor2 UTtech1.bmFloor4 UTtech1.pmbfloor-B UTtech1.pmbfloor-E UTtech1.rClfFlr9 UTtech2.rClfFlr1x UTtech2.rClfFlr6x UTtech2.rClfFlr9x UTtech2.rCFlr12x UTtech2.rCFlr14x DecayedS.FLOOR8F DecayedS.dmFlor3a DecayedS.dmFlor2a Mine.mFloor RainFX.r-plates Ancient.FLOOR1 Ancient.FLOOR2B
C: UTtech1.bmCeiling3 UTtech1.nmceiling5 UTtech2.rClfClg1 UTtech2.rClfClg2 DecayedS.dCeilng4 Mine.mCeilin1
G: Mine.Mdirt1 Mine.Mdirt2 Mine.Mud1 Mine.Rock Mine.Rockwall Mine.rockm2 UTtech1.UTdirt1 Ancient.FLORROK1 Slums.Gravel1 UTtech1.ClifRok2
W: UTcrypt.nuwood3 Mine.Woodmai2 Mine.Woodmai3
B: UTtech1.bmColumn2 UTtech1.bmColumn4 UTtech1.pillarpln UTtech1.ClfPilr1 UTtech2.rClfPlr1 UTtech2.rClfPlr3 UTtech2.rClfTrm2 UTtech2.rClfTrm3 DecayedS.dTrim3
R: Mine.Msteps Mine.Steps1 UTtech1.bmTrim
K: UTtech2.rClfBox1 UTtech2.rClfBox2 Mine.MMCRATE2 Mine.MMCRATE3 RainFX.Amcrat1
L: UTtech2.rClfLit1 UTtech2.rClfLit1x UTtech2.rClfLit2x UTtech2.rClfLit3x UTtech1.Xlight2 UTtech1.Xlight3 UTtech1.Ylight3 UTtech1.pmbLight3 UTtech3.ceillite1 UTcrypt.xlamp12
D: UTtech1.doorC2 Mine.MDOOR1 Mine.MDOOR2 UTcrypt.nudoor1 DecayedS.T-Door
Z: FractalFX.lanPad01
H: DecayedS.Pipes2
N: UTtech2.ralScrn2 city.Danger''',
'duke':'''S: 750 748 461 191 240 478 239 303 241 741 742 805 781 812 819 714 876
M: 397 398 352 372 376 344 800 392 233 248 367 395 396 243 1107 829 757 780
T: 150 151 312 315 318 317 454 460 447 449 456 403 246
P: 301 305 306 307 294 297 293 275
F: 181 183 380 381 417 414 755 791 815 1205 1204 325 379
C: 182 183 350 382 302
G: 200 803 1219 770 780 853 893 790 782
W: 370 880 884 1188 2921 786 735 745
B: 223 286 287 348 371 378 319 355
R: 302 755
K: 242 4098 1188
L: 126 197 120 310 326 1206 627 628
D: 158 159 242 150 390 156 858
Z: 626 715 709
H: 1140 1139 1100 333 1137
N: 776 818 3392 721''',
'u4':'''S: HumanoidArchitecture.bas06HA HumanoidArchitecture.bas06HAb HumanoidArchitecture.bas02HA HumanoidArchitecture.bas10HA HumanoidArchitecture.bas11HA HumanoidArchitecture.bas13HA HumanoidArchitecture.bas22HA HumanoidArchitecture.bas25HA HumanoidArchitecture.wal01HA HumanoidArchitecture.wal13HA HumanoidArchitecture.flr07HA AbaddonArchitecture.wal10go AbaddonArchitecture.wal11go AbaddonArchitecture.wal20go AbaddonArchitecture.wal50go AbaddonArchitecture.wal01go AbaddonArchitecture.wal51go AbaddonArchitecture.wal22go ArboreaArchitecture.wal44ar ArboreaArchitecture.wal24ar ArboreaArchitecture.wal17ar ArboreaArchitecture.wal12ar BarrensArchitecture.bas07BA BarrensArchitecture.bas06BA BarrensArchitecture.bas03BA BarrensArchitecture.wal08BA DM-Rankin.shaiBricks1b
M: AlleriaArchitecture.bas02AL AlleriaArchitecture.bas04AL AlleriaArchitecture.bas05AL AlleriaArchitecture.bas06AL AlleriaArchitecture.bas13AL AlleriaArchitecture.bas17AL AlleriaArchitecture.bas24bAL AlleriaArchitecture.wal02AL AbaddonArchitecture.bas05go AbaddonArchitecture.bas08go AbaddonArchitecture.bas12go AbaddonArchitecture.bas14go AbaddonArchitecture.bas15go AbaddonArchitecture.bas16go AbaddonArchitecture.bas18go AbaddonArchitecture.bas28go HumanoidArchitecture.bas05bHA HumanoidArchitecture.bas09HA HumanoidArchitecture.bas04HA HumanoidArchitecture.bas16HA HumanoidArchitecture.bas43HA Shiptech.bas06CS Shiptech.bas15CS Shiptech.bas38CS Shiptech.bas14CS Shiptech.bas10CS
T: AlleriaArchitecture.wal06AL AlleriaArchitecture.wal07AL AlleriaArchitecture.wal07ALb AlleriaArchitecture.wal08AL AlleriaArchitecture.wal09AL AlleriaArchitecture.wal12AL AlleriaArchitecture.wal15AL AlleriaArchitecture.wal16AL AlleriaArchitecture.wal19AL AlleriaArchitecture.wal21AL AlleriaArchitecture.wal22AL HumanoidArchitecture.wal08HA HumanoidArchitecture.wal09HA HumanoidArchitecture.wal10HA HumanoidArchitecture.wal11HA HumanoidArchitecture.wal14HA HumanoidArchitecture.wal16HA Shiptech.wal16CS Shiptech.wal25CS Shiptech.wal26CS Shiptech.wal28CS Shiptech.wal29CS Shiptech.wal12CS
P: HumanoidHardwareBrush.wallpanelc01HA HumanoidHardwareBrush.wallpanelb01HA HumanoidHardwareBrush.wallpaneld01HA AlleriaArchitecture.wal11AL AlleriaArchitecture.cel04AL
F: HumanoidArchitecture.flr01HA HumanoidArchitecture.flr02HA HumanoidArchitecture.flr03HA HumanoidArchitecture.flr04HA HumanoidArchitecture.flr08HA AlleriaArchitecture.flr01AL AlleriaArchitecture.flr02AL AlleriaArchitecture.flr03AL AlleriaArchitecture.flr04AL AlleriaArchitecture.flr07AL AbaddonArchitecture.flr03go AbaddonArchitecture.flr04go AbaddonArchitecture.flr16go AbaddonArchitecture.flr15go ArboreaArchitecture.flr36ar ArboreaArchitecture.flr51ar ArboreaArchitecture.flr49ar Shiptech.flr05CS Shiptech.flr01CS Shiptech.flr09CS Shiptech.flr02CS BarrensArchitecture.flr05BA
C: HumanoidArchitecture.cel01HA HumanoidArchitecture.cel03HA AlleriaArchitecture.cel02AL AlleriaArchitecture.cel04AL AbaddonArchitecture.cel05go AbaddonArchitecture.cel02go Shiptech.cel01CS Shiptech.cel03CS Shiptech.cel04CS
G: ArboreaTerrain.flr02ar ArboreaTerrain.flr09ar ArboreaTerrain.flr13ar ArboreaTerrain.flr16ar ArboreaTerrain.Sand01AR AbaddonTerrain.dirt01GO AbaddonTerrain.dirt02GO AbaddonTerrain.dirt06GO AlleriaTerrain.rock01AL BarrensTerrain.rock01BT BarrensTerrain.rock07BT BarrensTerrain.dirt04BT BarrensTerrain.cliff04BT BarrensTerrain.dirt01BT
W: BarrensArchitecture.step01BA BarrensArchitecture.cel03BA Construction_S.Spoon_wood_plank SC_Volcano_T.SC_Wood1_T H_E_L_Ltx.cp_cursewood1
B: AlleriaArchitecture.bdr01AL AlleriaArchitecture.pipesAL AbaddonArchitecture.bdr08go AbaddonArchitecture.bdr02go HumanoidArchitecture.bdr02HA Shiptech.bdr01CS Shiptech.bdr02CS Shiptech.bdr10CS Shiptech.bdr07CS BarrensArchitecture.bdr01BA
R: AlleriaArchitecture.bas04AL HumanoidArchitecture.bas02HA AbaddonArchitecture.bas16go
K: DM-Deck17.fut_deck16_NEWboxside1 Construction_S.Spoon_wood_crate GlacierTextures.rah_box02 GlacierTextures.rah_box03
L: UCGeneric.lit02CS UCGeneric.lit03 cp_Evil3.cp_trimlight7 cp_Evil3.cp_trimlight8 cp_Evil3.cp_trimlight10 cp_Evil3.cp_trimlight18 HourMoria.lampwur2 AlleriaArchitecture.wal18AL
D: AMc-UCMP-Enlightenment-Tex.AMc-StrongDoor CP_UT2K3_TechSet1.cp_ut2k3_techdoor5_skin CP_UT2K3_TechSet1.cp_ut2k3_techdoor6_skin AlleriaArchitecture.wal05AL
Z: AlleriaArchitecture.JumpPad
H: ArboreaArchitecture.bas03ar AbaddonArchitecture.bas33go
N: DM-Deck17.deck17_screen1_BIGGER AbaddonArchitecture.wal46go''',
'tk':'''S: 2-stbrk 2-stona 2-brx-a stone8 stone9 rune06 triwal10 triwall3 triwall7 triwall9 tmplbrik chch-t-c churchy house8 house9 walfuk1 florfuk1 tal-wall wall7 grave-i carv-01 basebwll stn blocky big-mid talston1 triwall2
M: 2-mblk-1 2-mslb-2 2-slb-32 2-pnl-1 iron jg-armor jg-plate flshwl03 armwall armbase armsupp cvmetal hl1-mflr p-rim2 7-fflr 7-pbdr tc-ip
T: 7-whia 7-wlowa 7-wmida 7-cwia 7-wrpwal 7-dr2-b tc-cpn tc-pbxpn tc-pn2 tc-pt tech-tw p-bakwal013 p-bigpanel07 p-sidewal telport6 telport1 t-panel02 dt-panel02 simpanel01 hl1-wlx 2-wall-1 2-plate
P: 7-tv-b* 7-tv-c* p-tv-* 7-consa
F: 7-gr8m 7-tfloor 7-floorc 7-fflr hl1-mfl2 hl1-mflr p-floorx p-drkflr tc-xflr1 floor1 tmplflor 2-flr-1 tal-flor flpc1 2-rf-2 bluflr churchy bridflr 2-stslb mable totmflr
C: ceil1 celing 2-rf-2 armroof p-roof2 7-fcut 7-srwl
G: 2-rock-1 2-rock-2 2-rock-3 cvgrnd01 cvgrnd02 cvtextr1 cvmosgrs tern-g01 tern-g02 swmpgras ctygras sand1 qsand pigdirt skippy4 ry-rock sayitis7 rockbbbb skinny undrwtr wallry01 brknwal mcvspdy hamburger
W: twr-g woodwal planks lumber chest01 shipflr ltgrnwod ltgrnwd2 rydoor bark02
B: 7-wocloa 2-bar 7-pipea 7-drtrak tc-v1 plrim rdedge 2-metpl2 grave-z tribase4 boatmetl
R: stair2 base1 topshse p-track
K: metlcrat g-crate crate03 crate01 woodcrt grenbox1
L: 7-flite 7-tlite 7-stplit 7-litea 7-fltrlt 7-tbar lightwd p-litea tech-lte
D: 7-drh-t armdoor grave-do p-drdoor02 frontwd bed2 7-dr2-t
Z: telport8
H: 2-gore 2-meat hamburger bloody cvbone1
N: map01 map02 lang2 chch-t radsym nukey''',
'h2':'''S: rtex001 rtex002 rtex003 rtex004 rtex005 rtex006 rtex009 rtex019 rtex020 rtex038 rtex039 rtex050 rtex052 rtex053 rtex060 rtex137 rtex164 rtex165 rtex213 rtex216 rtex222 rtex227 rtex253 rtex254 rtex265 rtex272 rtex273 rtex277 rtex328 rtex331 rtex335 rtex336 rtex401 rtex406 rtex416 rtex422 rtex429 rtex440 mtex409
M: rtex011 rtex012 rtex054 rtex073 rtex095 rtex096 rtex097 rtex103 rtex104 rtex105 rtex102
T: rtex021 rtex042 rtex058 rtex278 rtex342 rtex446 rtex485 mtex458 mtex411 rtex287 rtex403
P: rtex362 rtex082 rtex405 rtex468
F: rtex010 rtex034 rtex072 rtex074 rtex076 rtex077 rtex173 rtex266 rtex267 rtex390 rtex432 rtex433 rtex437 rtex439 rtex441 rtex448 rtex449 rtex497 mtex448 mtex449 rtex008 rtex416
C: rtex028 rtex029 rtex111 rtex113 rtex256 rtex305 rtex306 rtex421 rtex103
G: rtex066 rtex075 rtex080 rtex119 rtex120 rtex163 rtex208 rtex241 rtex282 rtex385 rtex388 rtex411 rtex413 rtex008
W: rtex041 rtex043 rtex111 rtex112 rtex113 rtex133 rtex174 rtex175
B: rtex047 rtex255 rtex309 rtex310 rtex021 rtex085 rtex427 rtex428
R: rtex006 rtex053 rtex256 rtex253
K: rtex235 rtex236 rtex237 rtex238 rtex239
L: rtex465 rtex083 rtex467
D: rtex092 rtex162 rtex234 rtex250 rtex251 rtex367 rtex457 rtex502 rtex509
Z: rtex348 rtex480 rtex355
H: rtex224 rtex404 rtex400 rtex125
N: rtex240 rtex468 rtex405 mtex504 rtex014 rtex082 rtex361 eviltex''',
'et':'''S: battery_wall/wall03_mid:128 battery_wall/wall04_mid:128 miltary_wall/concrete_c05:128 miltary_wall/concrete_c07bcmp:256 xlab_wall/xconcrete_c58m:128 egypt_walls_sd/bigblock02:128 egypt_walls_sd/roughbrick02:128 egypt_walls_sd/roughbrick03:128 egypt_walls_sd/stripedbrick01:128 egypt_walls_sd/stucco02:128 egypt_walls_sd/stucco08a:128 castle_wall/castle_c09_2:128 cathedrale_wall/cathedrale_c09:128 sleepy/wall_c01:128 chateau/walltest_c07a:128
M: metal_misc/metal_m04g2:64 metal_misc/ametal_m07a:128 miltary_wall/mroof_m01a:128 xlab_wall/xmetal_c03:128 assault/metal_c07a:128 metal_misc/metal_m06:128 metal_misc/metal_m04r2:64 metal_misc/metal_m03:64
T: snow_sd/xmetal_m02_snow:128 xlab_wall/xwall_c10:128 miltary_wall/concrete_m01:128 bunker_sd/int_wall01:128 bunker_sd/int_wall01_white:128 battery_wall/wall02_mid:128
P: props/controlpanel_c06:64 props/controlpanel_c02:64 props/lockers_c01:128 assault/machine_c01b:64 props/panel_d03:64
F: snow/s_diamond_c01a:128 metal_misc/diamond_m03:128 metal_misc/diamond_c_01b:128 xlab_floor/xfloor_c05:128 xlab_floor/xfloor_c07:128 egypt_floor_sd/block-16sq:128 egypt_floor_sd/marblefloor_c04:128 egypt_floor_sd/afloor_m02:128 egypt_floor_sd/wood_c13:128 desert_sd/floor_inside_1:128
C: miltary_wall/concrete_m05c:128 bunker_sd/int_wall01:128 miltary_wall/concrete_c02:128 wood/wood_m05a_usata:128 egypt_wood_sd/wood1a:128
G: temperate_sd/sand_disturb_bright:256 desert_sd/road_dirty_gravel:256 temperate_sd/master_grass_dirt3:256 temperate_sd/rock_grayvar:256 egypt_floor_sd/sandy_dirt_01:256 stone/mxrock1aa:256
W: egypt_wood_sd/wood1a:128 wood/wood_m05a_usata:128 egypt_floor_sd/wood_c13:128
B: egypt_trim_sd/trim_c03c:128 bunker_sd/girder02:128 bunker_sd/girder03:128 battery_wall/wall02_bot:128
R: egypt_floor_sd/block-16sq:128 miltary_wall/concrete_c05:128 egypt_wood_sd/wood1a:128 miltary_wall/concrete_c07bcmp:256
K: props/box_t_m04:0 props/box_m05:0 props/box_m05a:0
O: props/box_t_m04:0 props/box_m05:0 props/box_m05a:0
L: lights/light_m16:32 lights/light_c02:64 lights/light_c04:64 lights/light_m21:64 lights/light_m5:64
D: doors/door_m01asml:0 doors/door_c13:0 egypt_door_sd/door_c05:0 castle_door/door_c17:0 egypt_door_sd/siwa_door2:0
Z: lights/light_c04:0 props/sawblade:0
H: temperate_sd/rock_grayvar:128 egypt_walls_sd/stucco08a:128
N: props/sign_c27:0 props/board_c03:0 props/board_c01:0''',
'ef':'''S: dm/wyeth/wyeth-wall-concrete-base2:256 starfleet/sfconbase1:128 starfleet/sfconbase2:128 starfleet/sfconbase6:128 drull_ruins1_exterior/dbase1:256 drull_ruins1_interior/dwall7:256 drull_ruins1_interior/d1wall7:128 drull_ruins1_exterior/ndbrick1:128 attrexian-station/aswall3-dirt:128 attrexian-colony/achall1:128 attrexian-colony/acpanel5:128 drull_ruins1_exterior/dcrack1:256 drull_ruins1_exterior/ndbase1:256 k-7_starbase/k7_base5:128
M: attrexian-station/aspanel11metal1:128 attrexian-station/aspanel11metal2:128 dm/wyeth/wyeth-wall-metal-base:256 k-7_starbase/k7_panel2b:64 k-7_starbase/k7bosspan1:128 klingon/k_wall1a:128 klingon/kmet1:128 forever/fcargo13:128 attrexian-station/aspanel7:64
T: attrexian-station/aspanel11:128 attrexian-station/aspanel12:128 attrexian-station/aswall10:64 attrexian-station/aswall5:128 attrexian-colony/acpanel20:128 attrexian-colony/acpanel18a:128 forever/fcargo5:128 k-7_starbase/k7_wall3:128 drull_ruins1_interior/g3wall01:128 k-7_starbase/k7_panel3:64
P: forever/flcars1:64 forever/flcars3:64 k-7_starbase/k7bosspancharging1:64 forever/flcarseng1:128 attrexian-colony/acmachine2:64
F: attrexian-station/asfloor20:128 attrexian-station/asfloor13:64 attrexian-station/asfloor18:128 k-7_starbase/k7_cfloor7:128 k-7_starbase/k7_efloor4:64 drull_ruins1_exterior/dfloor1:128 drull_ruins1_exterior/floor04:128 dm/wyeth/wyeth-floor-tile-03:128 starfleet/sfcarpet6:64 drull_ruins1_interior/d1floor1:128
C: k-7_starbase/k7ceil1:128 k-7_starbase/k7ceil2:128 attrexian-station/aspanel11b:128 drull_ruins1_interior/dsceil3:128 attrexian-colony/achall2:128 dm/wyeth/wyeth-wall-panel-02:128
G: drull_ruins1_exterior/drock1:256 drull_ruins1_exterior/drock2:256 drull_ruins1_exterior/ndrock1:256 drull_ruins1_exterior/ndsand1:256 starfleet/sfarock2:256 attrexian-colony/actgrass1_sm:128
W: drull_ruins1_exterior/d_wood1:128 enterprise/btrim1:64 k-7_starbase/k7_trim1:64
B: attrexian-station/astrim2:64 attrexian-station/astrim12:64 attrexian-colony/acpipe1:64 drull_ruins1_exterior/ndtrim1:64 drull_ruins1_interior/dstrim8:64 dm/wyeth/wyeth-trim-thin-01:64
R: attrexian-station/asfloor21:64 forever/diamond-step01:64 drull_ruins1_interior/dstrim2:64
K: attrexian-station/ascrate1:0 attrexian-station/ascrate2:0 klingon/kbox1:0 attrexian-colony/acbox2:0 k-7_starbase/k7_crate01:0
O: attrexian-station/ascrate2:0 klingon/kbox2:0 k-7_starbase/k7_crate02top:0
L: k-7_starbase/k7_light1:32 k-7_starbase/k7_light5:32 drull_ruins1_interior/dlight2:64 attrexian-station/aslight2:64 attrexian-colony/aclight9:64 attrexian-colony/aclight7:64
D: attrexian-station/asdoor5:0 k-7_starbase/k7_door2:0 attrexian-colony/acdoor3b:0 k-7_starbase/kdoor1:0 k-7_starbase/k7_door5:0
Z: dm/wyeth/wyeth-wall-panel-01:0 attrexian-station/aslight3:0
H: drull_ruins1_exterior/dbase3:128 drull_ruins1_interior/drullflag2:128
N: starfleet/picsf:0 klingon/klogo:0''',
'bl':'''S: 0 3 4 5 110 281 289 427 411 449 473 180 181 383 385 91 435 354 2455
M: 194 198 202 255 438 490 491 495 497 503 315 177 48
T: 194 202 490 491 494 495 497 315 109 100 108
P: 300 301 360 644
F: 40 43 253 290 293 294 296 299 363 365 372 416 474 538 512 433 217 210
C: 210 216 358 369 374 296 130
G: 270 271 274 276 278 283 285 288 361 362 373 414 449
W: 15 20 21 28 84 170 178 250 504
B: 206 60 169 489 109
R: 369 178 40 67
K: 452 456 462
O: 452 456 375
L: 501
D: 30 56 57 96 156 157 176 199 254 412
Z: 217 209
H: 230 240 241 303
N: 151 702''',
'hl':'''S: crete3_wall01 crete4_wall01 crete4_wall01b tnnl_w12a tnnl_w4 tnnl_w14a c1a0_w3 c1a4b_w1 c1a4i_w1c -0out_wall3 out_wall1a out_wall4a out_wall4b out_w5 out_wall8 fifties_wall12 fifties_wall13 fifties_wall06 c1a3wall05 silo2_c2
M: duct_wall01 drkmtlt_wall08 generic106b c1a1c_w1 crete2_wall01 crete2_wall02 silo2_cor silo2_c1b out_galv1 out_wall2 out_wall2a c1a1_bkt c1a4_silo5 silo2_p2 silo2_p3
T: lab1_w1a lab1_w3 lab1_w4 lab1_panel2 lab1_panelf c1a0_w1 c1a1_w1 c1a1_w1b c1a1a_w3 c1a1w1d lab3_w5 babtech_wall01a c1a0_w1d4 c1a0a_w3b c1a3_w1a lab1_w8m
P: lab1_comp1 lab1_comp7 lab1_comp10d fifties_cmp3a fifties_cmp1a fifties_cmp5
F: crete3_flr05 crete4_flr02 crete4_flr03 crete4_flr01 crete2_flr01 crete2_flr02 tnnl_flr4 tnnl_flr7a tnnl_flr8 tnnl_flr12 generic015 generic015a generic015h lab1_flr7a lab1_bluxflr1 fifties_flr01 fifties_flr03 c1a1_flr1 c1a1_flr2a out_pav3 -0silo2_flr11
C: fifties_ceil01 babtech_ceil01 crete3_ceil01 crete3_ceil02a drkmtlt_ceil01 c1a0_c1 c1a3wall08
G: out_dirt1 out_grnd1 out_grnd2 out_rk3 out_snd1 out_snd2b generic49 generic51 generic52 out_gravel tnnl_rck1 out_grvl2b out_pave2
W: out_w6b out_w6d fifties_dr6a
B: silo2_brd1a tnnl_brd1 basetrim01 c1a1_trim2 lab1_brd3 lab1_brd10 fifties_bord06 generic030 generic034 babtech_bordl7
R: crete4_stp01 crete4_trd01 generic015 lab1_stair2b
K: crate01 crate03 crate05 crate08b bcrate02
O: crate07 crate03 bcrate07
L: 0~fifts_lght01 0~fifts_lght4 0~light1 0~light2a ~light3c ~light5a ~light5f 0~light6a
D: c1a0b_dr1a c1a0b_dr2a c1a0b_dr3a c1a0b_dr4a fifties_dr5 fifties_dr1 lab1_dr4a lab1_dr4d
Z: c3a2_telepad
H: out_grvl2 -0xeno_2wa
N: sign87 generic68 generic46 signc1a1_1''',
'u1':'''S: Ancient.BRIXG Ancient.BRIXG4 Ancient.BRIXK3 Ancient.BRIXN1 Ancient.CRACKS1 Ancient.CRUNCHYA Ancient.STONTSTC Ancient.STONTSTF NaliCast.wmcs NaliCast.wmb NaliCast.wmbr NaliCast.wib NaliCast.wrc NaliCast.wrcs NaliCast.CasWAL NaliCast.tstn Mine.Brkwall1 Mine.Brkwall3 Mine.MBRKWL1A Mine.mconcre Mine.sdwall2 SkyCity.sDavW2 SkyCity.sDavW24 SkyCity.sDavW26 SkyCity.sDavWE4 SkyCity.sDavWE7
M: DecayedS.Awall1 DecayedS.Base2a DecayedS.Base2 DecayedS.Base6 DecayedS.Base3 DecayedS.Dark1 DecayedS.Basemain DecayedS.dClgBas2 Mine.Basestel Mine.BASEIRM4 Mine.Rust2 Mine.Rustpl2 Mine.Mcmetz Starship.sh_b2 Starship.sh_b9 Starship.sh_bs8 Starship.sh_b8 Starship.Blue1 Starship.C_bs1 Starship.C_bs3 Starship.Green3 NaliCast.metal
T: DecayedS.dWallA1 DecayedS.dWallC2 DecayedS.dWallB2 DecayedS.WALL12AA DecayedS.WALL12A DecayedS.RIVWAL3 DecayedS.DWall48 DecayedS.DWall54 DecayedS.IRNWAL2 DecayedS.dHull2 DecayedS.Ext_2 DecayedS.Wirewal6 Starship.sh_wlp Starship.sh_wlp1 Starship.sh_bs3 Starship.Ext_bs Starship.Ext_dbs Starship.sh_pnl3 Starship.wall2a Starship.wall36
P: Starship.Panels Mine.MCONTROL Mine.MDIALS1 DecayedS.DWall2
F: Starship.sh_flr2 Starship.sh_flr3 Starship.sh_bs7 Starship.sh_bs9 Starship.sh_bs8 Starship.sh_gr4 Mine.Mfloorx Mine.Mfloory Mine.mFloor Mine.MIRONFX DecayedS.FLOOR8F DecayedS.dmFlor2a DecayedS.dmFlor3a DecayedS.DPanel4 DecayedS.FLOOR8A Ancient.FLOOR2B Ancient.FLOOR1 NaliCast.nCob3 NaliCast.nCob4 NaliCast.marblfl NaliCast.n-floor6 SkyCity.sFloora SkyCity.sFloorb SkyCity.sFloorc3
C: DecayedS.dCeilng1 DecayedS.dClgBas3 Mine.mCeilin1 Mine.mcool Starship.Ceiling Starship.sh_cel4 Ancient.Aceilin1 SkyCity.sCeilg4a SkyCity.sCeilg2
G: GenEarth.Dirt GenEarth.Dirt2 GenEarth.Grass GenEarth.Rock7a GenEarth.Rock8a GenEarth.Rock9 GenEarth.Rockfac1 GenEarth.Sroc1 GenEarth.Roc2_l~1 GenEarth.Basicw4 GenEarth.Crunchyd Mine.Rockwall Mine.Mud1 Mine.Mdirt1
W: SkyCity.Planks SkyCity.B4wood5 SkyCity.sHull1 SkyCity.sWarFlr1 NaliCast.wood1 NaliCast.Wood2B NaliCast.t-wood2 Mine.Woodmai2
B: DecayedS.dTrim3 DecayedS.T-TRIM3 DecayedS.Pipes DecayedS.dTrim Mine.vGirder1 Mine.VGirdery Mine.steel01 Mine.Girdr2m Starship.sh_trm2 Starship.sh_trm3 Starship.sh_bm2 NaliCast.METTRIM1 Ancient.TRIM2A
R: DecayedS.T-Step Mine.Steps1 Mine.Msteps NaliCast.steps
K: Mine.MMCRATE2 Mine.MMCRATE3 Mine.U_box1 Starship.Pbox2
O: Mine.MMCRATE2 Mine.U_box1 Starship.Pbox2
L: Mine.mlight3 Mine.mmlight3 Mine.LANTRN2 Mine.mLight2 Starship.sh_lgts Starship.sh_lgt3 DecayedS.LIGHT6 DecayedS.DLights DecayedS.Light DecayedS.DLight2 SkyCity.LiteBotm
D: DecayedS.T-Door DecayedS.dDoor1 Mine.MDOOR1 Mine.mmDoor1 Starship.sh_dr4 NaliCast.sdoorN
Z: SkyCity.sButton Mine.Portal
H: DecayedS.RIPPLE DecayedS.Deco80
N: Starship.sp4 Mine.mmine DecayedS.SIGNS2''',
'b2':'''S: greys/cathbrick greys/cathstone1 greys/cathstone3 greys/cathbase greys/brownstone1 greys/blgrock greys/ruins1 greys/ruinstone1 greys/sandstone2 greys/sandstone4 greys/graybrik greys/grybrik1 greys/grybrik2 greys/grybrik4 greys/stucco greys/temple1 greys/temple3 greys/concretsquare1 greys/grycret3 greys/brushcrete2 reds/redbrik reds/brnbrik reds/orgbrick reds/sandstone1 reds/stuccoa1 reds/concretbrwn1 reds/concwall1 blueyellow/tanbrick1 blueyellow/pwrplant1 blueyellow/sewerwall1
M: greys/bluemetal1 greys/bluemetal3 greys/metalsheet greys/metalsheet2 greys/wornmetal greys/rivets1 greys/dull1 greys/labbase greys/lab7 greys/freezer1 greys/tstation1 greys/industrial1 greys/drkmetal1 greys/cryo1 reds/midguard1 reds/midguard2 reds/midguard3 reds/rust reds/rust3 reds/rusty1 reds/rustyrivets reds/orgrust reds/redmetal reds/shipbrown1 reds/shiptan1 reds/bodies1 reds/bodies2 blueyellow/shipblue1 blueyellow/greenmetal1 blueyellow/blue1
T: greys/cdm2wall1 greys/cdm2wall5 greys/cdmwallb1 greys/lab9 greys/cryo2 greys/cryo3 greys/cryo6 greys/cryo7 greys/drkmetal4 greys/drkmetal6 greys/drkmetal8 greys/wornmetal6 greys/wornmetal7 greys/industrial5 reds/mtlwall1 reds/bldg1 reds/bodies4 reds/shipbrown5 reds/shiptan3 reds/pipes_bk blueyellow/cdmwall1 blueyellow/cdmwall5 blueyellow/sewerwall2 blueyellow/shipblue4
P: greys/monitors greys/meters greys/electrical greys/drkmetal2 reds/consol1 reds/machine1 blueyellow/machine4 blueyellow/cdmtile1
F: greys/blksquare greys/subfloor1 greys/graytile greys/blkwchek greys/slate greys/rosedmnd greys/tanblkdiamnd greys/cathfloor1 greys/cathstep1 greys/cdm2floor greys/cdmfloor greys/floortile1 greys/freezerfloor greys/mtldimnd greys/mtlcircl greys/parkfloor1 greys/bridgedeck greys/sewerfloor2 reds/mtldimp2 reds/mtldimp4 reds/shipbrown10 reds/mtlines reds/orgtile1 reds/slaughterfloor1 blueyellow/sewerfloor1
C: greys/ceiling1 greys/ceiling3 greys/cathceiling2 greys/rustyceiling1 greys/rustyceiling2 greys/freezerceiling1 blueyellow/sewerceiling1 blueyellow/cdmceiling1
G: greys/grayrock greys/rocks greys/sand greys/gravl1 greys/cobblestone1 reds/dirt reds/rock1 reds/rock2 reds/rock3 reds/rock4 reds/brnrok blueyellow/grass
W: reds/hbrnslat reds/vbrnslat reds/woodfloor reds/brnwd reds/rosewd reds/stepswood
B: greys/metaltrim1 greys/metaltrim3 greys/cdmtrim1 greys/cathtrim1 greys/cathtrim3 greys/mtltubes2 greys/cathcolumn1 reds/rustytrim reds/midguard5 reds/mtltubes reds/girder1 reds/shipbrowntrim blueyellow/shipbluetrim blueyellow/pipes blueyellow/hazard1
R: greys/stairstep1a greys/substeps1 reds/stairstep3a blueyellow/stairstep2
K: reds/cratewood1 reds/cratewood3 reds/crate1 reds/crate2 greys/cratemetal1 greys/cratemetal3
O: reds/crate1 reds/crate2
L: greys/famberlight greys/fsmallight1 greys/fsmallight3 greys/flolite1 greys/flolite5 reds/flolite blueyellow/flolite3
D: greys/door7 greys/doormetal3 greys/cathdoor1 greys/shipdoor3 greys/mtldoor4 reds/door1 reds/shipdoor reds/templedoor reds/rustdoor1 reds/mtldoor3 blueyellow/mtldoor1 blueyellow/cdmdoor
Z: greys/rustwall1 reds/mtlwall1
H: reds/trimskulls reds/bloodhand greys/cath3
N: reds/biohazard1 reds/warning reds/steamdanger blueyellow/toxic blueyellow/radiation greys/cathfigure1 greys/skeletons1''',
'av':'''S: escape/heirotile fall/concrete fall/granite furyall/brick statue/heiroglf statue/heirotile subway/conc temple/heirotile temple/pave predmulti/supports temple/temstone temple/wirefloor subway/sewerwall temple/oldtech subway/wallout fall/chipwall leadworks/furybrick03 office/flagstones1 office/redbrick1 subway/subwall subway/compbuild1 office/stone
M: als-dm/metal1 als-dm/liftmtl furyall/metal7 escape/metal escape/panel02 sulaco/panel02 furyall/morgpanl2 predmulti/meatwalls sulaco/metal leadworks/metaltank leadworks/furywall06 leadworks/fury_roof sulaco/metalceiling derelict/etile02 derelict/xcolony7 furyall/messwall nost03/plastic1 caverns/door e3demo/wall4
T: als-dm/pipewall01 als-dm/pipewall02 als-dm/pipewall04 als-dm/pipewall06 breakout/panel03 sulaco/panel02 leadworks/metaltank breakout/panel01 breakout/panel06 breakout/tunnel02 breakout/tunnel021 breakout/tunnel022 e3demo/pipewall01 e3demo/pipewall02 e3demo/pipewall04 e3demo/pipewall06 e3demo/wall1 e3demo/wall2 nost03/cwall01 nost03/cflr01 nost03/tester01 sulaco/detwall sulaco/indswall01 fall/tekwall escape/wall breakout/wall011 area52/ska area52/lc-01 area52/medwall battle/hive01 battle/hive03 escape/biogrn1 compound/newhive1
P: caverns/comp01 breakout/comp01 escape/console escape/machinery jockey/machine02 fall/screen vaults/machine01 nost03/brij
F: area52/metal1x fall/grid breakout/dockflr04a predmulti/floor sulaco/metalfloors predmulti/grilltrim escape/floorwall area52/floorb nost03/gflr01 escape/rubberflr area52/gantfloor escape/toiletflr vaults/vfloor01 fall/crazypave area52/medfloor temple/heirotile statue/mosaic leadworks/furyfloor01 meat_factory/meatfloora meat_factory/tilefloor
C: area52/medceil escape/ceiling breakout/ceil01 nost03/ceil03 vaults/vceila sulaco/metalceiling furyall/metal9 meat_factory/offceil
G: battle/cliff04 caverns/cliff02 caverns/cliff03 compoundcoop/rckfacetop fall/rckface fall/crkdirt jockey/ground genshd1/ground
W: temple/wood escape/woodenflr office/woodtest office/woodtest2 leadworks/wood01 leadworks/tracks
B: als-dm/girdgrid escape/girdgrid fall/metallic als-dm/girderwall02 als-dm/girderwall01 als-dm/girderwall03 escape/ribbed station/mechtrack
R: predmulti/stairs fall/grid leadworks/furyfloor02
K: caverns/hangar01 caverns/hangar03 nost03/cargo
O: area52/metal1x fall/grid
L: e3demo/liftroof e3demo/light breakout/tester011 hive/nolights
D: fall/roaddr furyall/rustdoor towers03/door02 vaults/door01 caverns/hangar04 hangar/airwaydoor subway/fuelbmp furyall/timdoor caverns/door
Z: nost03/hyper1 e3demo/liftroof
H: battle/lava battle/hive01 battle/hive04 battle/eggsac
N: breakout/tunnel03 fall/checks temple/pentem fall/pwrloader''',
'si':'''S: generic/wall_cement/wl_cement1 generic/wall_cement/wl_cement2 generic/wall_cement/wl_cement3 generic/wall_cement/wl_cement4 generic/wall_cement/wl_cement5 generic/wall_cement/wl_cement8 generic/wall_cement/wl_cement16 generic/wall_cement/wl_concscrape generic/wall_cement/wl_concwet generic/wall_cement/wl_dirtybrick generic/wall_cement/wl_brick2 generic/wall_cement/wl_oldconc generic/wall_cement/wl_redconc1 generic/wall_cement/wl_rockwall1 generic/wall_cement/wl_cinderdark generic/wall_cement/wl_drywall3a contarea/wl_caconc intro/wl_bldgbrick intro/wl_outbrick3
M: generic/wall_metal2/wl_metal11a generic/wall_metal2/wl_metal3 generic/wall_metal2/wl_metal5 generic/wall_metal2/wl_metal16 generic/wall_metal2/wl_metal20 generic/wall_metal2/wl_metal21 generic/wall_metal2/wl_metal22 generic/wall_metal2/wl_metal9 generic/wall_metal2/wl_bronzepanel1 generic/wall_metal2/wl_bronzepanel3 generic/wall_metal2/wl_dirtycement generic/wall_metal2/wl_graymetal3 generic/wall_metal2/wl_darkbluemetal2 generic/wall_metal2/wl_pipe generic/wall_metal1/wl_metal10 generic/wall_metal1/wl_metal14 generic/wall_metal1/wl_metal16 generic/wall_metal1/wl_metal34 generic/wall_metal1/wl_metalpanel1 generic/wall_metal1/wl_steel generic/wall_metal1/wl_grpipe2 generic/wall_metal1/wl_yellowmetal generic/wall_metal1/wl_wall3 xenomorphic/wl_metrust
T: biomech/wl_btech1 biomech/wl_btech2 biomech/wl_newtech2 generic/wall_metal1/wl_cleantanmetal generic/wall_metal1/wl_cleantanmetal3 generic/wall_metal1/wl_darkbluemetal11 generic/wall_metal1/wl_darkbluemetal14 generic/wall_metal1/wl_metal_blu generic/wall_metal1/wl_rivpanel generic/wall_metal1/wl_tech1weathered generic/wall_metal1/wl_wall1 generic/wall_metal1/wl_wall11 generic/wall_metal1/wl_wall15 generic/wall_metal2/wl_awall generic/wall_metal2/wl_bronzewall1 generic/wall_metal2/wl_darkbluemetal3 generic/wall_metal2/wl_darkmetal2 generic/wall_metal2/wl_dirtytanmetal generic/wall_metal2/wl_graymetal generic/wall_metal2/wl_graymetal4 generic/wall_metal2/wl_metal4 generic/wall_metal2/wl_metal11b generic/wall_metal2/wl_metal18 contarea/wl_tanwall2 contarea/wl_tanwall6
P: metalworks/cp_console metalworks/cp_console3 geotherm/0cp_lava_check geotherm/0cp_lava_check2 chemical/cp_main biomech/cp_screens
F: generic/floor_metal/fl_darkmetalb generic/floor_metal/fl_darkbluemetal generic/floor_metal/fl_floor2 generic/floor_metal/fl_floor4 generic/floor_metal/fl_floor7 generic/floor_metal/fl_grate1 generic/floor_metal/fl_grate5 generic/floor_metal/fl_iron generic/floor_metal/fl_rustymetal2 generic/floor_metal/fl_tanstone generic/floor_metal/fl_darkdiam generic/floor_metal/fl_diamwhite generic/floor_metal/fl_graystuf generic/floor_cement/fl_blahtiles generic/floor_cement/fl_bluebrick generic/floor_cement/fl_cement1 generic/floor_cement/fl_cement2 generic/floor_cement/fl_concrete1 generic/floor_cement/fl_wwfloor2 generic/floor_cement/fl_wwfloor4 generic/floor_cement/fl_marble1 generic/floor_cement/fl_blackmarb chemical/fl_chem2
C: generic/ceiling/cl_divit generic/wall_metal1/wl_metal10a generic/wall_metal1/wl_metal13 generic/wall_metal1/wl_metal35 generic/floor_cement/fl_cement generic/floor_cement/fl_cementsoot contarea/cl_tanceil
G: generic/floor_organic/fl_dirt generic/floor_organic/fl_dirtgrass generic/floor_organic/fl_grass generic/floor_organic/fl_gravel1 generic/floor_organic/fl_mud1_0 generic/floor_organic/fl_crackmud generic/wall_organic/wl_rock generic/wall_organic/wl_rock1 generic/wall_organic/wl_redrock generic/wall_organic/wl_rock_rougha generic/wall_organic/wl_volcrok silo/fl_sand
W: generic/wall_organic/wl_bigboards generic/wall_organic/wl_plank_board generic/wall_organic/wl_plank_board2 generic/floor_organic/fl_woodplanks generic/floor_organic/fl_woodplanks3 mansion/wl_wood1
B: generic/trim/tr_beam_normalrivet generic/trim/tr_brownbolts generic/trim/tr_metal1 generic/trim/tr_metal2 generic/trim/tr_brownpanel generic/trim/tr_greenriv generic/trim/tr_iron_beam generic/trim/tr_bump1 generic/trim/tr_piperun1 generic/wall_metal2/wl_rustypipesa
R: metalworks/fl_stair_side hq/tr_stair1 generic/trim/tr_beam_normal
K: warehouse/br_crate1 warehouse/br_crate2a warehouse/br_crate3a warehouse/br_crate3b warehouse/br_crate2side
O: warehouse/br_crate1top warehouse/br_crate2top
L: generic/light/li_spot2 generic/light/li_spot3 generic/light/li_spot5 generic/light/li_flourescent_tube generic/light/li_grnpanellight generic/light/li_bluelite generic/light/li_tanlite3 generic/light/li_redlite generic/light/li_greenlite generic/light/li_yellowlite
D: silo/wl_silo_door dam/wl_damdoor metalworks/wl_mwdoor2 metalworks/wl_mwdoor4 warehouse/wl_reddoor waterworks/wl_waterdoor2 waterbase/wl_basedoor2 mansion/wl_wood_door
Z: generic/wall_vents/wl_vent_round generic/wall_vents/wl_portal
H: xenomorphic/wl_xenoorg2 xenomorphic/wl_organs3 xenomorphic/wl_scabs
N: generic/sign/si_danger generic/sign/si_noentry generic/wall_cement/wl_cement12 xenomorphic/wl_metrust_sin'''}
# Ein Stil je Map, damit in jeder Welt alles aus einem Guss ist. Arten, die hier fehlen, kommen aus dem Vorrat oben. O ist die Oberseite der Kisten.
CHARAKTER={'sincity':'stadt','biodm':'tech','b2bodies':'industrie','b2midgard':'industrie','b2area15':'tech','b2keep':'stein','tkcity5':'stein','tkcity4':'stein','tkmarshes5':'stein','dmariza':'industrie','dmradikus':'stadt','dmtundra':'stein','dmelsinore':'stein','map01':'tech','map07':'stein','map11':'stein','map16':'stadt','dm3':'tech','dm4':'industrie','dm6':'stein','dm2':'tech','q2dm1':'tech','q2dm3':'tech','q2dm8':'industrie','q3dm1':'stein','q3dm6':'stein','q3dm17':'tech','dm-deck16':'tech','dm-morpheus':'stadt','dm-turbine':'industrie','e1l1':'stadt','e3l4':'stadt','e3l9':'stadt','e1l7':'stein','dm-rankin':'industrie','dm-deck17':'tech','dm-1on1-roughinery':'industrie','q2dm2':'industrie','q3dm13':'stein','dm-curse':'stein','dm-compressed':'industrie','tkhive':'industrie','tkmarsh':'stein','tkcave':'stein','tktemple':'stein','ravdm5':'stein','ravdm3':'stein','ravdm2':'stein','ravdm1':'stadt','etbunker':'industrie','etoldtown':'stadt','etbank':'stadt','etgarrison':'stadt','dm_kirk':'tech','dm_quarterdeck':'tech','ctf2':'tech','ctf4':'stein','q2ctf2':'tech','q2ctf5':'tech','q3ctf1':'stein','q3ctf4':'tech','ctf-coret':'tech','ctf-face':'stein','ctf-grendelkeep':'stein','ctf-geothermal':'industrie','tkgraveyard':'stein','tkhivectf':'industrie','dm_ctf_station':'tech','dm_t2_new':'tech','bb3':'stein','bb5':'stein','bb7':'stein','bb8':'stein','crossfire':'industrie','stalkyard':'industrie','datacore':'tech','undertow':'industrie'}
STIL={
('d','tech'):'''S: GRAY5 GRAYBIG BROWN96
M: METAL2 SHAWN2 BROWN96
T: STARTAN3 STARG3 STARGR2 TEKGREN2
F: ~FLOOR4_8 ~FLAT20 ~FLAT23 ~FLOOR0_1
C: ~CEIL3_5 ~CEIL5_1 ~FLAT19
B: SUPPORT2 SUPPORT3''',
('d','industrie'):'''S: GRAY5 STONE3 BROWN1
M: METAL2 BROWN144 BROWNGRN SHAWN2
T: BROWN96 BRONZE1 BRONZE3
F: ~SLIME15 ~SLIME14 ~FLOOR4_8 ~FLOOR4_1
C: ~CEIL5_2 ~CEIL3_5
B: SUPPORT3 METAL2''',
('d','stein'):'''S: BIGBRIK1 BIGBRIK2 STONE2 GSTONE1 STONE6
M: METAL2 BROWNHUG
T: BIGBRIK2 BIGBRIK1 BRICK7
F: ~FLOOR7_1 ~FLOOR5_4 ~FLAT5_4 ~FLAT1
C: ~CEIL3_1 ~CEIL5_1 ~FLOOR7_1
B: SUPPORT3 WOODMET1''',
('d','stadt'):'''S: BRICK7 BIGBRIK2 STUCCO1 GRAY7
M: METAL2 SHAWN2
T: GRAY7 BROWN96 BIGBRIK1
F: ~FLAT5_4 ~FLAT18 ~FLOOR0_1 ~FLAT1
C: ~FLAT19 ~CEIL5_1 ~FLAT5_5
B: SUPPORT3 SUPPORT2''',
('q1','tech'):'''S: wbrick1_5 metal1_2
M: metal1_1 metal1_2 metal2_2
T: tech03_1 tech08_2 tech07_1 tech13_2 tech05_1
F: sfloor4_1 sfloor4_2 sfloor4_5 sfloor1_2
C: metal1_3 metal2_2 sfloor4_2
B: tech04_1 metal1_1''',
('q1','industrie'):'''S: wbrick1_5 wall16_7 city4_2
M: metal1_1 metal1_2 metal2_2
T: tech07_2 tech13_2 metal4_4
F: sfloor4_2 sfloor4_5 sfloor4_6
C: metal1_3 metal2_2
B: met5_1 wmet1_1''',
('q1','stein'):'''S: city4_2 city4_6 city6_7 wall14_5 wbrick1_5
M: metal1_3 metal2_2
T: city4_2 wbrick1_5 metal4_4
F: floor01_5 azfloor1_1 metflor2_1
C: metal1_3 wbrick1_5 wall16_7
B: wizmet1_1 wmet1_1''',
('q1','stadt'):'''S: city2_1 city2_3 city2_7 city4_2 wall3_4
M: metal1_1 metal2_2
T: wbrick1_5 city5_1 wall3_4
F: floor01_5 metflor2_1 sfloor4_2
C: wceiling5 metal2_2 metal1_3
B: metal1_1 wmet1_1''',
('q2','tech'):'''S: e1u1/c_met7_2 e1u1/c_met5_1
M: e1u1/metal1_1 e1u1/metal3_5 e1u1/c_met5_1
T: e1u1/c_met7_2 e1u1/c_met8_2 e1u1/grnx2_2
F: e1u1/floor3_1 e1u1/florr1_6 e1u1/florr1_5
C: e1u1/c_met5_1 e1u1/florr1_8
B: e1u1/support1_1 e1u1/wsupprt1_3''',
('q2','industrie'):'''S: e1u1/c_met8_2 e1u1/metal3_5
M: e1u1/metal1_2 e1u1/metal3_3 e1u1/metal3_5
T: e1u1/metal3_2 e1u1/grnx2_2 e1u1/c_met8_2
F: e1u1/floor3_3 e1u1/florr1_5 e1u1/florr1_6
C: e1u1/metal14_1 e1u1/florr1_8
B: e1u1/support1_3 e1u1/wsupprt1_3''',
('q2','stein'):'''S: e2u1/rrock1_2 e2u1/rocks17_2 e3u1/brick1_1 e1u1/c_met8_2
M: e1u1/metal3_5 e1u1/metal14_1
T: e2u1/mine04_1 e2u1/mine02_1
F: e1u1/florr1_6 e3u1/marble1_4 e1u1/florr1_8
C: e1u1/c_met5_1 e1u1/florr1_8
B: e1u1/support1_1 e1u1/support1_3''',
('q2','stadt'):'''S: e3u1/brick1_1 e1u1/c_met8_2 e1u1/c_met7_2 e1u1/c_met11_2
M: e1u1/metal3_5 e1u1/metal1_1
T: e1u1/c_met7_2 e1u1/c_met8_2
F: e1u1/florr1_6 e1u1/florr1_5 e3u1/marble1_4
C: e1u1/c_met5_1 e1u1/florr1_8
B: e1u1/support1_1 e1u1/wsupprt1_3''',
('q3','tech'):'''S: base_wall/concrete_dark:128 base_wall/concrete:128
M: base_wall/c_met5_2:128 base_trim/pewter:128 base_wall/rusted3:64
T: base_wall/c_met7_2:128 base_wall/basewall03:128 base_wall/patch10:128
F: base_floor/diamond2c:128 base_floor/clangdark:64 base_floor/tilefloor7:128
C: base_wall/concrete_dark:128 base_trim/dirty_pewter:128 base_floor/metaltechfloor01final:128
B: gothic_trim/metalsupport4b:128 base_trim/pewter:128''',
('q3','industrie'):'''S: base_wall/concrete_dark:128 base_wall/concrete:128 gothic_wall/iron01_e:128
M: gothic_trim/pitted_rust:64 gothic_trim/pitted_rust3:128 base_wall/patch10_beatup2:128
T: base_wall/c_met7_2:128 gothic_trim/metalsupport4b:128 base_wall/basewall03:128
F: base_floor/clangdark:64 base_floor/diamond2c:128 base_floor/clang_floor:128
C: base_trim/dirty_pewter:128 base_wall/concrete_dark:128
B: gothic_trim/metalsupport4b:128 gothic_trim/pitted_rust:64''',
('q3','stein'):'''S: gothic_block/blocks11b:128 gothic_block/blocks15:128 gothic_block/blocks17:128 gothic_block/blocks18c:128
M: gothic_trim/pitted_rust:64 gothic_trim/pitted_rust3:128
T: gothic_block/blocks18c:128 gothic_block/blocks18b:128 gothic_wall/iron01_e:128
F: gothic_floor/blocks17floor2:128 base_floor/tilefloor7:128 gothic_floor/largerblock3b:256
C: gothic_block/blocks18c:128 base_floor/tilefloor7:128
B: gothic_trim/pitted_rust:64 gothic_trim/metalsupport4b:128''',
('q3','stadt'):'''S: gothic_wall/streetbricks10:128 base_wall/concrete:128 base_wall/concrete_dark:128 gothic_block/blocks15:128
M: base_trim/pewter:128 base_wall/rusted3:64
T: base_wall/concrete:128 base_wall/c_met7_2:128 base_wall/patch10:128
F: base_floor/concretefloor1:128 base_floor/tilefloor7:128 base_floor/diamond2c:128
C: base_wall/concrete:128 base_wall/concrete_dark:128
B: base_trim/pewter:128 gothic_trim/metalsupport4b:128''',
('ut','tech'):'''S: UTtech2.rClfBsB2 UTtech2.rClfBsG2 UTtech2.rClfBsY2
M: UTtech2.rClfBsB2 UTtech2.rClfBsG2 UTtech2.rClfBsY2
T: UTtech2.rClfWl3x UTtech2.rClfWl3 UTtech2.rClfWl1a UTtech2.rClfWl5x
F: UTtech2.rClfFlr9x UTtech2.rClfFlr1x UTtech2.rClfFlr6x
C: UTtech2.rClfClg2 UTtech2.rClfClg1 UTtech2.rClfClg3
B: UTtech2.rClfTrm2 UTtech2.rClfPlr3
L: UTtech2.rClfLit1xy UTtech2.rClfLit1x UTtech2.rClfLit3x
K: UTtech2.rClfBox1 UTtech2.rClfBoxX
O: UTtech2.rClfBox2''',
('ut','industrie'):'''S: Mine.mgreybs Mine.Pinkwal1 Mine.Brkwall1
M: Mine.BASEIRM3 Mine.Basestel Mine.Mironfx3 Mine.Rust2
T: Mine.Ironwal Mine.IRNWALL3 Mine.mIronf_3
F: Mine.Mfloorz Mine.Mironfx2 Mine.mFloor
C: Mine.mcool Mine.mCeilin1
B: Mine.MIRONBR1 Mine.MIRONBR2
L: Mine.mmlight3 Mine.mLight3 Mine.mLantern
K: UTtech1.bmBox UTtech1.bmBox2
O: UTtech1.bmetalw44''',
('ut','stein'):'''S: Ancient.BRIXG Ancient.BRIXK3 Ancient.BRIXG2 Ancient.BRIXN1
M: Ancient.STONTSTK Ancient.UNCARVD1
T: Ancient.WALLA1 Ancient.BRIXK3 Ancient.BRIXG
F: Ancient.FLOOR2 Ancient.FLOOR1 UTcrypt.nucryptfloor2
C: Ancient.UNCARVD1 Ancient.CRACKS1 Ancient.STONTSTK
B: Ancient.TRIM1A Ancient.TRIMH
K: Mine.U_box1 Mine.MU_BOX1
O: Mine.U_box2''',
('ut','stadt'):'''S: city.Brickwal UTtech1.ClifCon7 UTtech1.ClifCon8 UTtech1.ClifCon5 UTtech1.ClifBrk3
M: city.Black UTtech1.bmetalbase
T: UTtech1.ClifCon2 UTtech1.ClifBrk4 UTtech1.ClifCon7
F: city.Sidewalk city.Alley2 Mine.mFloor
C: UTtech1.cbutbase_3 UTtech1.cbutbase_1a city.Black
B: city.Blacktrim UTtech1.ClfPilr1
K: UTtech1.bmBox UTtech1.bmBox2
O: UTtech1.bmetalw44''',
('duke','tech'):'''S: 303 461
M: 376 372 344
T: +wand+303+372 +platte+376+376 460
F: 183 181 755 1204
C: 182 350
B: 348 378
K: 242
O: 4098''',
('duke','industrie'):'''S: 757 461 191
M: 372 376 398
T: 396 367 243
F: 755 183 815
C: 350 182
B: 348 371
K: 242
O: 4098''',
('duke','stein'):'''S: 750 748 812 819
M: 372 344
T: 750 461
F: 876 417 815
C: 815 372
B: 348 344
K: 884
O: 884''',
('duke','stadt'):'''S: 750 461 303 191 741
M: 372 376
T: 757 367 461
F: 1205 815 876 1204
C: 182 303
B: 348 378
K: 884
O: 884''',
('u4','tech'):'''S: Shiptech.bas05CS Shiptech.bas07CS Shiptech.bas04CS
M: Shiptech.bas01CS Shiptech.bas04CS Shiptech.bas08CS
T: +wand+Shiptech.bas07CS+Shiptech.bas01CS +wand+Shiptech.bas05CS+Shiptech.bas04CS +platte+Shiptech.bas04CS+Shiptech.bas04CS
F: Shiptech.flr02CS Shiptech.flr02CSb Shiptech.flr08CS
C: Shiptech.cel04CS Shiptech.cel07CS Shiptech.bas31CS
B: +leiste+Shiptech.bas04CS+Shiptech.bas04CS +leiste+Shiptech.bas01CS+Shiptech.bas01CS
K: +kiste+Shiptech.bas15CS+Shiptech.bas01CS
O: +deckel+Shiptech.bas15CS+Shiptech.bas01CS''',
('u4','industrie'):'''S: HumanoidArchitecture.bas06HAb HumanoidArchitecture.bas02HAb HumanoidArchitecture.bas10HA
M: HumanoidArchitecture.bas05bHA HumanoidArchitecture.bas21HA HumanoidArchitecture.bas43HA
T: HumanoidArchitecture.wal11HA +wand+HumanoidArchitecture.bas10HA+HumanoidArchitecture.bas05bHA HumanoidArchitecture.bas01HA
F: HumanoidArchitecture.flr02HA HumanoidArchitecture.flr03HA HumanoidArchitecture.flr08HA
C: HumanoidArchitecture.cel01HA HumanoidArchitecture.cel03HA
B: +leiste+HumanoidArchitecture.bas21HA+HumanoidArchitecture.bas21HA +leiste+HumanoidArchitecture.bas05bHA+HumanoidArchitecture.bas05bHA
K: +kiste+AlleriaArchitecture.bas24bAL+Shiptech.bas04CS
O: +deckel+AlleriaArchitecture.bas24bAL+Shiptech.bas04CS''',
('u4','stein'):'''S: AbaddonArchitecture.wal10go ArboreaArchitecture.wal44ar BarrensArchitecture.bas07BA AbaddonArchitecture.wal11go
M: AbaddonArchitecture.bas16go AbaddonArchitecture.bas20go
T: AbaddonArchitecture.wal10go ArboreaArchitecture.wal44ar AbaddonArchitecture.wal20go
F: ArboreaArchitecture.flr51ar AbaddonArchitecture.flr17go ArboreaArchitecture.flr36ar
C: ArboreaArchitecture.wal12ar AbaddonArchitecture.wal20go
B: BarrensArchitecture.step01BA AbaddonArchitecture.bas16go
K: +kiste+Construction_S.Spoon_wood_crate+Shiptech.bas01CS
O: +deckel+Construction_S.Spoon_wood_crate+Shiptech.bas01CS''',
('u4','stadt'):'''S: DM-Rankin.shaiBricks1b HumanoidArchitecture.bas06HAb HumanoidArchitecture.bas10HA HumanoidArchitecture.bas39HA
M: HumanoidArchitecture.bas21HA AlleriaArchitecture.bas08AL
T: HumanoidArchitecture.bas01HA HumanoidArchitecture.bas11HA HumanoidArchitecture.bas12HA
F: HumanoidArchitecture.flr08HA HumanoidArchitecture.flr02HA HumanoidArchitecture.flr04HA
C: HumanoidArchitecture.bas36HA HumanoidArchitecture.cel03HA
B: HumanoidArchitecture.bas21HA AlleriaArchitecture.bas08AL
K: +kiste+Construction_S.Spoon_wood_crate+Shiptech.bas01CS
O: +deckel+Construction_S.Spoon_wood_crate+Shiptech.bas01CS''',
('tk','tech'):'''S: 7-fflr 7-pbdr hl1-mflr armwall
M: 2-slb-32 p-rim2 armbase hl1-mfl2
T: 7-whia 7-wlowa 7-wmida tc-pn2 tc-cpn
F: 7-gr8m 7-tfloor p-floorx tc-xflr1
C: 7-fcut 7-srwl p-roof2
B: 7-drtrak 7-wocloa
K: metlcrat
O: metlcrat''',
('tk','industrie'):'''S: basebwll stn armwall triwall9
M: 2-mblk-1 iron 2-mslb-2 2-pnl-1 jg-plate
T: 2-wall-1 armsupp 7-wocloa 2-plate
F: floor1 7-floorc 7-tfloor 2-mslb-2
C: 2-rf-2 armroof
B: boatmetl 2-bar
K: g-crate metlcrat
O: g-crate metlcrat''',
('tk','stein'):'''S: 2-stbrk rune06 triwall3 walfuk1 house8
M: 2-mblk-1 iron
T: rune06 triwall9 tmplbrik chch-t-c
F: tmplflor 2-flr-1 churchy 2-stslb tal-flor
C: celing 2-rf-2
B: plrim 2-bar rdedge
K: crate03 crate01
O: crate03 crate01''',
('tk','stadt'):'''S: big-mid triwall7 triwall3 stn house8 triwall9
M: armbase 2-slb-32 jg-armor
T: triwall9 armsupp big-mid
F: bridflr 7-gr8m 2-rf-2 churchy
C: ceil1 armroof 7-pbdr
B: boatmetl 7-drtrak
K: woodcrt crate03
O: woodcrt crate03''',
('h2','tech'):'''S: rtex001 rtex422 rtex416
M: rtex105 rtex012 rtex095 rtex104
T: rtex342 rtex446 rtex021 rtex287
F: rtex267 rtex072 rtex432 rtex008
C: rtex306 rtex421
B: rtex428 rtex427 rtex021
K: rtex235 rtex237
O: rtex235 rtex237''',
('h2','industrie'):'''S: rtex006 rtex165 rtex001 rtex254
M: rtex011 rtex054 rtex073 rtex104
T: rtex342 rtex278 rtex485 rtex042
F: rtex072 rtex267 rtex432 rtex266
C: rtex028 rtex103 rtex113
B: rtex085 rtex309 rtex428
K: rtex236 rtex238
O: rtex236 rtex238''',
('h2','stein'):'''S: rtex006 rtex003 rtex272 rtex165 rtex001 rtex336
M: rtex103 rtex011 rtex054 rtex012
T: rtex342 rtex021 mtex458 rtex042
F: rtex328 rtex266 rtex433 rtex005 rtex448
C: rtex331 rtex256 rtex306
B: rtex310 rtex047 rtex427
K: rtex235 rtex236
O: rtex235 rtex236''',
('h2','stadt'):'''S: rtex422 rtex253 rtex254 rtex002 rtex401 rtex440
M: rtex104 rtex102 rtex105
T: rtex287 rtex403 rtex446 rtex042
F: rtex433 rtex439 rtex253 rtex416 rtex112
C: rtex306 rtex421 rtex113
B: rtex255 rtex310 rtex428
K: rtex238 rtex239
O: rtex238 rtex239''',
('et','tech'):'''S: miltary_wall/concrete_c07bcmp:256 xlab_wall/xconcrete_c58m:128 miltary_wall/concrete_c05:128 battery_wall/wall04_mid:128
M: assault/metal_c07a:128 metal_misc/metal_m04g2:64 xlab_wall/xmetal_c03:128 metal_misc/metal_m06:128
T: snow_sd/xmetal_m02_snow:128 xlab_wall/xwall_c10:128 bunker_sd/int_wall01:128 miltary_wall/concrete_m01:128
F: snow/s_diamond_c01a:128 xlab_floor/xfloor_c05:128 xlab_floor/xfloor_c07:128 metal_misc/diamond_c_01b:128
C: miltary_wall/concrete_m05c:128 bunker_sd/int_wall01:128 miltary_wall/concrete_c02:128''',
('et','industrie'):'''S: battery_wall/wall03_mid:128 battery_wall/wall04_mid:128 miltary_wall/concrete_c07bcmp:256 xlab_wall/xconcrete_c58m:128
M: metal_misc/ametal_m07a:128 miltary_wall/mroof_m01a:128 metal_misc/metal_m04g2:64 xlab_wall/xmetal_c03:128
T: xlab_wall/xwall_c10:128 snow_sd/xmetal_m02_snow:128 battery_wall/wall02_mid:128 bunker_sd/int_wall01_white:128
F: metal_misc/diamond_m03:128 snow/s_diamond_c01a:128 egypt_floor_sd/afloor_m02:128 xlab_floor/xfloor_c05:128
C: miltary_wall/concrete_c02:128 miltary_wall/concrete_m05c:128 bunker_sd/int_wall01:128''',
('et','stein'):'''S: castle_wall/castle_c09_2:128 cathedrale_wall/cathedrale_c09:128 egypt_walls_sd/bigblock02:128 egypt_walls_sd/roughbrick02:128 sleepy/wall_c01:128
M: metal_misc/ametal_m07a:128 metal_misc/metal_m04g2:64 xlab_wall/xmetal_c03:128
T: egypt_walls_sd/roughbrick03:128 battery_wall/wall03_mid:128 battery_wall/wall02_mid:128
F: egypt_floor_sd/block-16sq:128 egypt_floor_sd/marblefloor_c04:128 egypt_floor_sd/afloor_m02:128 desert_sd/floor_inside_1:128
C: egypt_wood_sd/wood1a:128 wood/wood_m05a_usata:128 miltary_wall/concrete_m05c:128
B: egypt_trim_sd/trim_c03c:128 bunker_sd/girder03:128''',
('et','stadt'):'''S: egypt_walls_sd/stripedbrick01:128 egypt_walls_sd/roughbrick02:128 egypt_walls_sd/roughbrick03:128 egypt_walls_sd/stucco02:128 egypt_walls_sd/stucco08a:128 chateau/walltest_c07a:128 battery_wall/wall03_mid:128
M: metal_misc/metal_m04g2:64 assault/metal_c07a:128 miltary_wall/mroof_m01a:128
T: battery_wall/wall04_mid:128 miltary_wall/concrete_m01:128 egypt_walls_sd/bigblock02:128
F: desert_sd/floor_inside_1:128 egypt_floor_sd/block-16sq:128 egypt_floor_sd/wood_c13:128 xlab_floor/xfloor_c07:128 snow/s_diamond_c01a:128
C: egypt_wood_sd/wood1a:128 miltary_wall/concrete_m05c:128
B: egypt_trim_sd/trim_c03c:128 bunker_sd/girder02:128''',
('ef','tech'):'''S: enterprise/base3_wall2:128 enterprise/base_wall1:128
M: enterprise/base3_wall1:128 enterprise/base_wall1:128 enterprise/sb_wall01:128
T: enterprise/bridgewall1:128 enterprise/base3_wall2:128 enterprise/wallpanel:128
P: lcars/lcars_locker-1d:128 lcars/lcars_transporter-1c:128 lcars/lcars_armory-1d:128 lcars/lcars_engineering-1a:128 lcars/lcars_locker-1c:128
F: enterprise/bcarpet2:64
1: enterprise/bcarpet1:64
2: enterprise/bcarpet2:64
C: enterprise/halllight02off:64 enterprise/base_wall1:128
W: enterprise/tablewood:128
B: enterprise/hall-ribtrim01:64 enterprise/hall-steptrim02:64 enterprise/btrim1:64
R: enterprise/metal_step:64
K: enterprise/jtubedoor2:0 enterprise/jtubedoor:0
O: enterprise/cargo_panel1:0
L: enterprise/halllight02:64 enterprise/bwalllight1:64 enterprise/cielinglight1:64
D: enterprise/door_plain:0
Z: enterprise/vfloor:0
N: enterprise/hazops:0''',
('ef','industrie'):'''S: starfleet/sfconbase7:128 starfleet/sfconbase2:128 attrexian-colony/acbase2:128 k-7_starbase/k7ceil2:128 attrexian-colony/acpanel5:128
M: attrexian-station/aspanel11metal2:128 k-7_starbase/k7bosspan1:128 k-7_starbase/k7_panel2b:64 klingon/k_wall1a:128 attrexian-station/aspanel7:64 dm/wyeth/wyeth-wall-metal-base:256
T: attrexian-colony/acpanel18a:128 k-7_starbase/k7_wall3:128 attrexian-station/aspanel12:128 attrexian-station/aswall5:128 k-7_starbase/k7_wall1c:64 attrexian-station/aspanel11:128
F: k-7_starbase/k7_cfloor7:128 k-7_starbase/k7_efloor4:64 attrexian-station/asfloor13:64 attrexian-station/asfloor22:128 k-7_starbase/k7_cfloor9:128
C: k-7_starbase/k7ceil2:128 attrexian-station/aspanel11b:128 attrexian-colony/achall1:128
B: attrexian-station/astrim12:64 attrexian-colony/acpipe1:64 k-7_starbase/k7_trim4b:64''',
('ef','stein'):'''S: drull_ruins1_exterior/ndbrick1:128 drull_ruins1_interior/d1wall7:128 drull_ruins1_exterior/dcrack1:256 drull_ruins1_exterior/ndbase1:256 drull_ruins1_interior/dwall7:256 drull_ruins1_exterior/ndbase4:128 drull_ruins1_exterior/dbase1:256
M: drull_ruins1_exterior/d1_metalplates_05:128 attrexian-station/aspanel11metal2:128 klingon/k_base1:128
T: drull_ruins1_exterior/ndwall1:128 drull_ruins1_exterior/dtech1:128 drull_ruins1_exterior/d1_steelwall_01a:128 drull_ruins1_interior/dwall3:128
F: drull_ruins1_exterior/dfloor1:128 drull_ruins1_exterior/floor04:128 drull_ruins1_exterior/floor05:128 drull_ruins1_exterior/ndtile1:128 drull_ruins1_interior/d1floor1:128 drull_ruins1_interior/dfloor2:128
C: drull_ruins1_interior/dsceil3:128 drull_ruins1_exterior/d_wood1:128 drull_ruins1_interior/d1base7:128
B: drull_ruins1_exterior/ndtrim1:64 drull_ruins1_interior/dstrim8:64 drull_ruins1_exterior/d1_archtrim:64''',
('ef','stadt'):'''S: starfleet/sfconbase1:128 starfleet/sfconbase6:128 starfleet/sfcontile1:128 starfleet/sfconwall1:128 attrexian-colony/achall1:128 drull_ruins1_exterior/ndbrick1:128 attrexian-colony/acstone23c:128
M: dm/wyeth/wyeth-wall-metal-base:256 forever/fcargo13:128 attrexian-station/aspanel11metal1:128
T: dm/wyeth/wyeth-wall-concrete-02:128 attrexian-colony/acpanel21:128 attrexian-station/aspanel11:128 attrexian-colony/acpanel18c:128
F: dm/wyeth/wyeth-floor-tile-03:128 starfleet/sfcarpet6:64 drull_ruins1_exterior/floor04:128 attrexian-station/asfloor20:128 attrexian-colony/acstreet2:128
C: k-7_starbase/k7ceil2:128 attrexian-colony/achall2:128 enterprise/btrim1:64
B: starfleet/sfcontrim3:64 attrexian-station/astrim12:64 dm/wyeth/wyeth-trim-thin-01:64''',
('bl','tech'):'''S: 427 411 315 181
M: 198 202 490 438
T: 194 490 494 495 497
F: 296 210 363 365
C: 216 358 210
B: 206 489''',
('bl','industrie'):'''S: 0 427 411 181
M: 202 255 177 438
T: 497 194 198 490
F: 296 363 416 210
C: 358 216 374
B: 206 489''',
('bl','stein'):'''S: 0 3 110 281 427 289
M: 255 202 315
T: 0 100 108 427
F: 40 363 538 253 474
C: 369 358 40
B: 60 206 109''',
('bl','stadt'):'''S: 181 91 383 385 435 354
M: 255 48 202
T: 181 109 70 84
F: 363 372 365 416
C: 369 130 374
B: 60 169''',
('hl','tech'):'''S: c1a0_w1 c1a0_w3 crete3_wall01
M: duct_wall01 drkmtlt_wall08 lab1_w4
T: lab1_w1a lab1_w3 lab1_panel2 c1a1_w1 c1a0_w1d4 lab3_w5
F: crete3_flr05 lab1_bluxflr1 lab1_flr7a generic015 generic015h
C: babtech_ceil01 fifties_ceil01 drkmtlt_ceil01
B: lab1_brd3 lab1_brd10 c1a1_trim2''',
('hl','industrie'):'''S: tnnl_w12a tnnl_w4 crete4_wall01 c1a4b_w1
M: crete2_wall01 c1a1c_w1 out_wall2 silo2_c1b
T: c1a4b_w1 c1a4i_w1c tnnl_w12a c1a3_w1a silo2_cor
F: crete2_flr01 crete4_flr02 tnnl_flr7a tnnl_flr4 generic015
C: crete3_ceil01 c1a3wall08 babtech_ceil01
B: silo2_brd1a tnnl_brd1 basetrim01''',
('hl','stein'):'''S: out_w5 out_wall4a -0out_wall3 c1a3wall05 silo2_c2
M: crete2_wall01 duct_wall01
T: out_w5 c1a4b_w1 crete3_wall01
F: crete2_flr01 crete4_flr03 tnnl_flr8 crete2_flr02
C: crete3_ceil01 crete3_wall01 c1a3wall08
B: silo2_brd1a tnnl_brd1''',
('hl','stadt'):'''S: out_wall1a out_wall4a fifties_wall12 fifties_wall06 -0out_wall3
M: out_wall2a out_galv1 duct_wall01
T: out_wall1a c1a0_w3 fifties_wall13 c1a4i_w1c
F: out_pav3 crete4_flr02 crete4_flr03 c1a1_flr1
C: fifties_ceil01 crete3_wall01 babtech_ceil01
B: tnnl_brd1 silo2_brd1a c1a1_trim2''',
('u1','tech'):'''S: Starship.sh_bs3 Starship.sh_b9 Starship.sh_bs6 Mine.mconcre
M: Starship.sh_b2 Starship.sh_bs8 Starship.Blue1 Starship.C_bs1
T: Starship.sh_wlp Starship.sh_wlp1 Starship.sh_pnl3 Starship.Ext_bs Starship.Ext_dbs
F: Starship.sh_flr2 Starship.sh_flr3 Starship.sh_bs9 Starship.sh_bs8 Starship.sh_bs7
C: Starship.sh_cel4 Starship.sh_bs4 Starship.sh_b2
B: Starship.sh_trm2 Starship.sh_bm2 Starship.sh_trm3''',
('u1','industrie'):'''S: DecayedS.Base2 DecayedS.ABasic4 Mine.mconcre Mine.Brkwall1
M: DecayedS.Awall1 DecayedS.Base2a DecayedS.Basemain Mine.Rust2
T: DecayedS.dWallC2 DecayedS.WALL12A DecayedS.DWall54 DecayedS.RIVWAL3 DecayedS.IRNWAL2 DecayedS.dWallA3
F: DecayedS.FLOOR8F DecayedS.dmFlor2a DecayedS.FLOOR8A Mine.Mfloorx Mine.Mfloory
C: DecayedS.dClgBas3 DecayedS.dCeilng1 Mine.mCeilin1
B: DecayedS.dTrim3 DecayedS.Pipes Mine.vGirder1''',
('u1','stein'):'''S: NaliCast.wmcs NaliCast.wmbr NaliCast.wrcs NaliCast.CasWAL Ancient.BRIXG Ancient.BRIXN1
M: NaliCast.metal NaliCast.metal1 Mine.Rust2
T: Ancient.BRIXK3 Ancient.HIWALL3A NaliCast.wrc NaliCast.wib
F: NaliCast.nCob4 NaliCast.nCob3 NaliCast.marblfl NaliCast.n-floor6 Ancient.FLOOR2B
C: NaliCast.tstn Ancient.Aceilin1 NaliCast.n-floor5
B: NaliCast.METTRIM1 Ancient.TRIM2A''',
('u1','stadt'):'''S: SkyCity.sDavW2 SkyCity.sDavW24 SkyCity.sDavW26 SkyCity.sDavW27 SkyCity.sDavWE4 SkyCity.sDavW2b
M: SkyCity.WarMetl1 SkyCity.sMCopr1 NaliCast.metal
T: SkyCity.sTudor2 SkyCity.sDavW1 SkyCity.sDavWE6 SkyCity.sCprPnl4
F: SkyCity.sFloora SkyCity.sFloorb SkyCity.sFloorc3 SkyCity.sFloora2 SkyCity.cobble2
C: SkyCity.sCeilg2 SkyCity.sCeilg4a SkyCity.sWarClg1
B: SkyCity.sTrim SkyCity.WoodTrm1 SkyCity.sCTrim1''',
('b2','tech'):'''S: greys/labbase greys/lab7 greys/grycret3 greys/concretsquare1
M: greys/bluemetal1 greys/bluemetal3 greys/freezer1 greys/cryo1 greys/drkmetal1 blueyellow/shipblue1
T: greys/cryo2 greys/cryo3 greys/cryo7 greys/drkmetal4 greys/drkmetal8 greys/lab1 greys/lab9 greys/cdm2wall1 blueyellow/shipblue4 blueyellow/cdmwall1
F: greys/mtldimnd greys/mtlcircl greys/graytile greys/cdm2floor greys/cdmfloor reds/mtldimp4
C: greys/freezerceiling1 greys/ceiling1 greys/bluemetal3
B: greys/cdmtrim1 greys/metaltrim3 greys/mtltubes2 blueyellow/shipbluetrim''',
('b2','industrie'):'''S: greys/brushcrete2 greys/grycret3 greys/grybrik1 reds/concretbrwn1 reds/redbrik
M: reds/midguard1 reds/midguard2 reds/midguard3 reds/rust3 reds/rusty1 reds/bodies1 reds/bodies2 greys/wornmetal greys/rivets1
T: greys/wornmetal6 greys/wornmetal7 greys/industrial5 reds/mtlwall1 reds/bodies4 reds/shiptan3 reds/pipes_bk blueyellow/sewerwall2
F: reds/mtldimp2 reds/mtldimp4 reds/shipbrown10 reds/mtlines greys/bridgedeck greys/sewerfloor2 greys/blksquare
C: greys/rustyceiling1 greys/rustyceiling2 blueyellow/sewerceiling1
B: reds/rustytrim reds/midguard5 reds/mtltubes reds/girder1 greys/metaltrim1 blueyellow/hazard1''',
('b2','stein'):'''S: greys/cathbrick greys/cathstone1 greys/cathstone3 greys/ruins1 greys/sandstone2 greys/sandstone4 greys/blgrock greys/brownstone1 reds/sandstone1
M: reds/rust reds/midguard2 greys/dull1
T: greys/cath1 greys/cath2 greys/temple5 greys/ruinstone4 greys/ruinstone7
F: greys/cathfloor1 greys/cathstep1 greys/blksquare greys/subfloor1 greys/rosedmnd greys/slate
C: greys/ceiling1 greys/ceiling3 greys/cathceiling1 greys/cathceiling2 greys/grayrock
B: greys/cathtrim1 greys/cathtrim3 greys/cathcolumn1 reds/trimskulls''',
('b2','stadt'):'''S: greys/grybrik1 greys/grybrik2 greys/graybrik greys/stucco greys/temple1 greys/concretsquare1 reds/redbrik reds/brnbrik reds/orgbrick reds/stuccoa1 blueyellow/tanbrick1
M: greys/tstation1 greys/metalsheet greys/dull1 reds/midguard2
T: greys/plasterg5 greys/plasterg9 greys/cdmwallb1 greys/tstation6 reds/wdbeam1 reds/bldg1 blueyellow/pwrplant4
F: greys/rosedmnd greys/tanblkdiamnd greys/blkwchek greys/floortile1 greys/graytile greys/parkfloor1 reds/woodfloor reds/orgtile1
C: greys/ceiling3 greys/dinerceiling greys/freezerceiling1
B: greys/labtrim3 greys/metaltrim3 reds/woodtrim1 blueyellow/pipes''',
('av','tech'):'''S: fall/concrete e3demo/wall2 escape/wall predmulti/supports
M: als-dm/metal1 als-dm/liftmtl escape/metal furyall/morgpanl2 predmulti/meatwalls sulaco/metal
T: als-dm/pipewall01 als-dm/pipewall02 als-dm/pipewall04 als-dm/pipewall06 breakout/panel03 sulaco/panel02 leadworks/metaltank breakout/panel01 breakout/panel06 breakout/tunnel02 breakout/tunnel021 breakout/tunnel022 nost03/cwall01 nost03/cflr01 breakout/wall011 area52/ska area52/lc-01
F: area52/metal1x fall/grid breakout/dockflr04a predmulti/floor sulaco/metalfloors predmulti/grilltrim escape/floorwall nost03/gflr01
C: area52/medceil breakout/ceil01 nost03/ceil03 furyall/metal9 meat_factory/offceil
B: als-dm/girdgrid escape/girdgrid fall/metallic als-dm/girderwall01 station/mechtrack''',
('av','industrie'):'''S: fall/concrete subway/conc fall/chipwall subway/compbuild1 leadworks/furybrick03 temple/pave
M: escape/panel02 sulaco/panel02 leadworks/metaltank leadworks/furywall06 leadworks/fury_roof derelict/etile02 derelict/xcolony7 sulaco/metal
T: e3demo/pipewall01 e3demo/pipewall02 e3demo/pipewall04 e3demo/pipewall06 breakout/panel03 als-dm/pipewall02 als-dm/pipewall06 sulaco/detwall sulaco/indswall01 nost03/tester01 fall/tekwall
F: fall/grid predmulti/grilltrim escape/rubberflr leadworks/furyfloor01 predmulti/floor sulaco/metalfloors
C: escape/ceiling sulaco/metalceiling vaults/vceila furyall/metal9
B: fall/metallic als-dm/girderwall02 als-dm/girderwall03 escape/ribbed escape/girdgrid station/mechtrack''',
('av','stein'):'''S: escape/heirotile statue/heirotile temple/heirotile temple/pave temple/temstone temple/wirefloor statue/heiroglf fall/granite predmulti/supports temple/oldtech
M: leadworks/metaltank leadworks/fury_roof escape/panel02 sulaco/metal
T: battle/hive01 battle/hive03 escape/biogrn1 compound/newhive1 statue/heiroglf temple/oldtech
F: temple/heirotile fall/crazypave statue/mosaic temple/pave escape/toiletflr leadworks/furyfloor01
C: sulaco/metalceiling vaults/vceila temple/heirotile escape/ceiling
B: station/mechtrack escape/girdgrid als-dm/girdgrid''',
('av','stadt'):'''S: furyall/brick office/redbrick1 subway/subwall leadworks/furybrick03 office/flagstones1 subway/conc subway/wallout subway/compbuild1 office/stone subway/sewerwall
M: escape/panel02 furyall/messwall nost03/plastic1 predmulti/meatwalls e3demo/wall4
T: area52/medwall escape/wall breakout/wall011 fall/tekwall sulaco/detwall area52/ska
F: escape/toiletflr area52/gantfloor vaults/vfloor01 area52/medfloor meat_factory/tilefloor meat_factory/meatfloora temple/heirotile
C: area52/medceil escape/ceiling vaults/vceila meat_factory/offceil
B: station/mechtrack fall/metallic als-dm/girdgrid''',
('si','tech'):'''S: generic/wall_cement/wl_cement3 generic/wall_cement/wl_cement5 generic/wall_cement/wl_cinderdark generic/wall_cement/wl_concscrape contarea/wl_caconc
M: generic/wall_metal1/wl_metal10 generic/wall_metal1/wl_metal14 generic/wall_metal1/wl_metal34 generic/wall_metal1/wl_metalpanel1 generic/wall_metal1/wl_steel generic/wall_metal2/wl_darkbluemetal2 generic/wall_metal2/wl_metal20 generic/wall_metal2/wl_graymetal3 generic/wall_metal2/wl_bronzepanel1
F: generic/floor_metal/fl_darkmetalb generic/floor_metal/fl_darkbluemetal generic/floor_metal/fl_grate1 generic/floor_metal/fl_iron generic/floor_metal/fl_darkdiam generic/floor_metal/fl_diamwhite generic/floor_metal/fl_floor2 generic/floor_cement/fl_blahtiles chemical/fl_chem2''',
('si','industrie'):'''S: generic/wall_cement/wl_cement1 generic/wall_cement/wl_cement2 generic/wall_cement/wl_cement5 generic/wall_cement/wl_concwet generic/wall_cement/wl_oldconc generic/wall_cement/wl_redconc1 generic/wall_cement/wl_dirtybrick contarea/wl_caconc
M: generic/wall_metal2/wl_metal11a generic/wall_metal2/wl_metal3 generic/wall_metal2/wl_metal5 generic/wall_metal2/wl_metal16 generic/wall_metal2/wl_metal21 generic/wall_metal2/wl_metal22 generic/wall_metal2/wl_metal9 generic/wall_metal2/wl_dirtycement generic/wall_metal2/wl_pipe generic/wall_metal1/wl_grpipe2 xenomorphic/wl_metrust
T: generic/wall_metal1/wl_rivpanel generic/wall_metal1/wl_wall1 generic/wall_metal1/wl_wall11 generic/wall_metal1/wl_wall15 generic/wall_metal2/wl_bronzewall1 generic/wall_metal2/wl_darkmetal2 generic/wall_metal2/wl_dirtytanmetal generic/wall_metal2/wl_graymetal4 generic/wall_metal2/wl_metal4 generic/wall_metal2/wl_metal11b generic/wall_metal2/wl_metal18 contarea/wl_tanwall2 contarea/wl_tanwall6
F: generic/floor_metal/fl_darkmetalb generic/floor_metal/fl_floor2 generic/floor_metal/fl_floor4 generic/floor_metal/fl_floor7 generic/floor_metal/fl_grate5 generic/floor_metal/fl_iron generic/floor_metal/fl_rustymetal2 generic/floor_metal/fl_tanstone generic/floor_cement/fl_cement1 generic/floor_cement/fl_concrete1''',
('si','stein'):'''S: generic/wall_cement/wl_rockwall1 generic/wall_cement/wl_dirtybrick generic/wall_cement/wl_cement1 generic/wall_cement/wl_cement3 generic/wall_cement/wl_cement5 generic/wall_cement/wl_concscrape generic/wall_cement/wl_oldconc generic/wall_cement/wl_redconc1 intro/wl_bldgbrick
T: generic/wall_metal2/wl_bronzewall1 generic/wall_metal2/wl_darkmetal2 generic/wall_metal2/wl_dirtytanmetal generic/wall_metal2/wl_graymetal4 generic/wall_metal1/wl_wall1 contarea/wl_tanwall6
F: generic/floor_metal/fl_floor2 generic/floor_metal/fl_floor7 generic/floor_metal/fl_tanstone generic/floor_metal/fl_iron generic/floor_cement/fl_bluebrick generic/floor_cement/fl_cement1 generic/floor_cement/fl_concrete1 generic/floor_cement/fl_marble1 generic/floor_cement/fl_blackmarb generic/floor_cement/fl_wwfloor2''',
('si','stadt'):'''S: intro/wl_bldgbrick intro/wl_outbrick3 generic/wall_cement/wl_brick2 generic/wall_cement/wl_dirtybrick generic/wall_cement/wl_cement1 generic/wall_cement/wl_cement5 generic/wall_cement/wl_cement16 generic/wall_cement/wl_concscrape generic/wall_cement/wl_redconc1 generic/wall_cement/wl_drywall3a generic/wall_cement/wl_rockwall1
F: generic/floor_cement/fl_blahtiles generic/floor_cement/fl_cement1 generic/floor_cement/fl_cement2 generic/floor_cement/fl_concrete1 generic/floor_cement/fl_wwfloor2 generic/floor_cement/fl_wwfloor4 generic/floor_cement/fl_marble1 generic/floor_metal/fl_floor2 generic/floor_metal/fl_darkmetalb generic/floor_metal/fl_tanstone'''}
OBEN={'d':'~CRATOP1 ~CRATOP2','q1':'crate0_top crate1_top','q2':'e1u1/box3_4 e1u1/box3_5 e1u1/box3_6','q3':'base_object/boxq3_3b:0 base_object/boxq3_4b:0'}
SEITEN={'d':'CRATE1 CRATE2','q1':'crate0_side crate1_side','q2':'e1u1/box3_1 e1u1/box3_2 e1u1/box3_3','q3':'base_object/boxq3_3:0 base_object/boxq3_4:0'}
MOTIV='TPBC'   # Arten mit einem Bild, das man nicht anschneiden darf, der Import passt es in die Flaechen der Map ein
SONDER={  # Art: Textur je Welt
'sky':('RSKY1','sky4','space1','skies/tim_hell','ShaneSky.STARS','89','u4sky','sky','sky000','textures/skies_sd/sd_siwasky','dm_kirk','2500','himmel_desert','ShaneSky.STARS','b2bodies','menus/starfield','generic/misc/sky1'),'water':('~FWATER1','*water0','e1u1/bluwter','liquids/pool2:128','GenFluid.WATER3','336','SC_Animated.SC_Water5','bluerefl','*rtex078','liquids_sd/siwa_water:256','liquids/pool3d_3b:256:62:0.12 0.3 0.42','2915','!waterblue','Liquids.liquid4','wasser','envrnmts/compoundcoop/molten:0.04 0.08 0.1','geotherm/wa_blue1'),
'lava':('~LAVA1','*lava1','e1u2/brlava','liquids/lavahell:128','GenFluid.Lava1','1082','SC_Volcano_T.SC_Lava1_T','lav*','*lava000','temperate_sd/rock_grayvar:256:80:1 0.3 0.04','liquids/lavapool2:256','528','!fluid2b','NaliFX.WLAVA','reds/waterblood','envrnmts/furyall/molten','geotherm/_moltenm'),'slime':('~NUKAGE1','*slime0','e1u1/sewer1','liquids/slime7:128','GenFluid.Goopm','200','CorrosionTextures.GreenSlime1','swamp*','*rtex346','temperate_sd/rock_grayvar:256:80:0.35 0.6 0.1','liquids/slime1:256:67:0.3 0.42 0.05','1120','!toxicgrn','HubEffects.Goop3','blueyellow/wateracid','envrnmts/compoundcoop/molten:0.05 0.12 0.01','waterbase/wa_sewer1'),
'tele':('BFALL1','*teleport','e1u1/bluwter','liquids/pool2:64','GenFluid.water6','336','SC_Animated.SC_Water5','bluerefl','*lowlight','liquids_sd/siwa_water:64','liquids/pool3d_3b:64:62:0.12 0.3 0.42','2915','!c2a5','SpaceFX.worm3a','wasser','envrnmts/compoundcoop/molten:0.04 0.08 0.1','waterbase/wa_wawa'),'flame':('FIRE','-','-','-','-','-','-','-','-','-','-','-','-','-','-','-','-'),'cloth':('FIREMAG1','azwall1_5','e1u1/tram01_1','-','city.Danger','787','XGameShaders.TeamBannerRed','redrefl','rtex158','-','drull_ruins2_interior/drullflag2:0','847','-','SkyCity.sTapRe4','-','-','-')}
# Elite Force II, von Hand: Anzeigen (P) auf Maps ohne Geraete, blauer Teppich (1) auf den Hauptboeden, grauer (2), wo sonst ein Wandpaneel am Boden laege. Bei buntem oder grellem Licht bleibt er grau.
HAND={   # The Edge, ruhige Wände: je Ära eine Textur für große Wände, für zweite Wände, für Wände mit Sockel, für Fels, Metall und Stützen. „=256“: Breite wie im eigenen Spiel, „%65“: Kontrast in Prozent
('q2dm1','ut'):{'UTtech2.rClfClg1=256':'blum12_1 blum13_1 blum15_1','Mine.Mironfx2=256':'blum10_2 blum14_1','UTtech2.rClfBsB2=256':'blume4_2 blume6_1','Mine.Ironwal=128':'blume7_2 blume7_1 blum15_2','UTtech2.rClfWl5x=256':'blum11_1 blume9_2','Mine.rockm2=256':'rocks19_1','UTtech2.rClfFlr1x=256':'floor1_2 floor3_2 floor3_5 florr1_4 lead1_2 metal14_1 metal24_3','Mine.Rust2=128':'metl12_1 metal17_1 metl10_2 metal2_2 metal5_1 metal3_1','UTtech2.rClfClg1=128':'green3_1 green3_2 green3_3 green3_4 green2_1 green2_2 wplat1_2'},
('q2dm1','duke'):{'+platte+376+376=128':'blum12_1 blum13_1 blum15_1','461=128':'blum10_2 blum14_1','372=64':'blume4_2 blume6_1','376=64':'blume7_2 blume7_1 blum15_2','302=64':'blum11_1 blume9_2','782=64':'rocks19_1','1205=64':'floor1_2 floor3_2 floor3_5 florr1_4 lead1_2 metal14_1 metal24_3','398=64':'metl12_1 metal17_1 metl10_2 metal2_2 metal5_1 metal3_1','344=64':'green3_1 green3_2 green3_3 green3_4 green2_1 green2_2 wplat1_2'},
('q2dm1','u4'):{'HumanoidArchitecture.bas12HA=256':'blum10_2 blum14_1','Shiptech.bas05CS=256':'blume4_2 blume6_1','HumanoidArchitecture.wal11HA=128':'blum11_1 blume9_2','AlleriaArchitecture.bas04AL=128':'metl12_1 metal17_1 metl10_2 metal2_2 metal5_1 metal3_1','AbaddonTerrain.dirt06GO=512':'rocks19_1'},
('q2dm1','tk'):{'big-mid=256':'blum12_1 blum13_1 blum15_1','triwall9=256':'blum10_2 blum14_1','celing=64':'blume4_2 blume6_1','rdedge=128':'blume7_2 blume7_1 blum15_2','woodwal=256':'blum11_1 blume9_2','rockbbbb=256':'rocks19_1','7-tfloor=64':'floor1_2 floor3_2 floor3_5 florr1_4 lead1_2 metal14_1 metal24_3','cvbone1=64':'metl12_1 metal17_1 metl10_2 metal2_2 metal5_1 metal3_1','7-floorc=128':'green3_1 green3_2 green3_3 green3_4 green2_1 green2_2 wplat1_2','7-gr8m=128':'floor1_4 green0_1'},
('q2dm1','h2'):{'rtex422=128':'blum12_1 blum13_1 blum15_1','rtex336=64':'blum10_2 blum14_1','rtex012=64':'blume4_2 blume6_1','rtex256=64':'blume7_2 blume7_1 blum15_2','rtex073=64':'blum11_1 blume9_2','rtex439=64':'floor1_2 floor3_2 floor1_6 floor2_4 floor2_5 floor2_6 floor2_7 floor2_8 grnx2_5','rtex011=64':'floor3_5 florr1_4 lead1_2 metal14_1 metal24_3','rtex133=64':'metl12_1 metal17_1 metl10_2 metal2_2 metal5_1 metal3_1','rtex043=64':'green3_1 green3_2 green3_3 green3_4 green2_1 green2_2 wplat1_2','rtex054=64':'floor1_4 green0_1'},
('q2dm1','et'):{'battery_wall/wall03_mid:128:82':'blum12_1 blum13_1 blum15_1','miltary_wall/concrete_c07bcmp:256:45':'blum10_2 blum14_1','xlab_wall/xmetal_c03:128:27':'blume4_2 blume6_1','battery_wall/wall02_mid:128:37':'blume7_2 blume7_1 blum15_2','snow_sd/xmetal_m02_snow:128:53':'blum11_1 blume9_2','stone/mxrock1aa:256:41':'rocks19_1','metal_misc/metal_m04g2:64:47':'metl12_1 metal17_1 metl10_2 metal2_2 metal5_1 metal3_1','bunker_sd/int_wall01:128:67':'green3_1 green3_2 green3_3 green3_4 green2_1 green2_2 wplat1_2'},
('q2dm1','ef'):{'enterprise/base3_wall2:128:124':'blum12_1 blum13_1 blum15_1','enterprise/bridgewall1:128:122':'blum10_2 blum14_1','drull_ruins1_exterior/d1_metalplates_05:128:78':'blume4_2 blume6_1','drull_ruins1_interior/dwall3:128:82':'blume7_2 blume7_1 blum15_2','k-7_starbase/k7_cfloor7:128:65':'blum11_1 blume9_2','klingon/k_base1:128:44':'metl12_1 metal17_1 metl10_2 metal2_2 metal5_1 metal3_1','attrexian-station/aspanel11metal2:64:66':'green3_1 green3_2 green3_3 green3_4 green2_1 green2_2 wplat1_2'},
('q2dm1','bl'):{'255=64':'metl12_1 metal17_1 metl10_2 metal2_2 metal5_1 metal3_1 blum12_1 blum13_1 blum15_1','296=128':'blum10_2 blum14_1','438=64':'blume4_2 blume6_1','194=64':'blume7_2 blume7_1 blum15_2','100=128':'blum11_1 blume9_2','538=128':'rocks19_1','416=64':'floor1_2 floor3_2 floor3_5 florr1_4 lead1_2 metal14_1 metal24_3','497=64':'green3_1 green3_2 green3_3 green3_4 green2_1 green2_2 wplat1_2'},
('q2dm1','hl'):{'crete3_flr05=128':'blum12_1 blum13_1 blum15_1','crete2_wall01=128':'blum10_2 blum14_1','crete4_wall01=64':'blume4_2 blume6_1','tnnl_w12a=128':'blume7_2 blume7_1 blum15_2','c1a4b_w1=192':'blum11_1 blume9_2','out_dirt1=128':'rocks19_1','c1a1_flr1=64':'floor1_2 floor3_2 floor3_5 florr1_4 lead1_2 metal14_1 metal24_3','crete4_flr02=128':'metl12_1 metal17_1 metl10_2 metal2_2 metal5_1 metal3_1','c1a3wall08=128':'green3_1 green3_2 green3_3 green3_4 green2_1 green2_2 wplat1_2'},
('q2dm1','u1'):{'DecayedS.Awall1=256':'blum12_1 blum13_1 blum15_1','DecayedS.dWallA3=256':'blum10_2 blum14_1','DecayedS.ABasic4=256':'blume4_2 blume6_1','DecayedS.FLOOR8A=128':'blume7_2 blume7_1 blum15_2','SkyCity.WarMetl1=128':'blum11_1 blume9_2','SkyCity.sDavW2b=256':'rocks19_1','Starship.sh_b2=128':'floor1_2 floor3_2 floor3_5 florr1_4 lead1_2 metal14_1 metal24_3','Mine.Rust2=128':'metl12_1 metal17_1 metl10_2 metal2_2 metal5_1 metal3_1','DecayedS.dClgBas3=128':'green3_1 green3_2 green3_3 green3_4 green2_1 green2_2 wplat1_2'},
('q2dm1','b2'):{'reds/shipbrown10=128':'blum12_1 blum13_1 blum15_1','greys/floortile1=128':'blum10_2 blum14_1','greys/temple1=128':'blume4_2 blume6_1','greys/labtrim3=64':'blume7_2 blume7_1 blum15_2','reds/shiptan3=128':'blum11_1 blume9_2','greys/rosedmnd=64':'floor1_2 floor3_2 floor1_6 floor2_4 floor2_5 floor2_6 floor2_7 floor2_8 grnx2_5','greys/metalsheet=128':'floor3_5 florr1_4 lead1_2 metal14_1 metal24_3','greys/wornmetal=128':'metl12_1 metal17_1 metl10_2 metal2_2 metal5_1 metal3_1','greys/drkmetal1=64':'green3_1 green3_2 green3_3 green3_4 green2_1 green2_2 wplat1_2','greys/concretsquare1=128':'floor1_4 green0_1'},
('q2dm1','av'):{'envrnmts/breakout/panel03=256%65':'blum12_1 blum13_1 blum15_1','mission pack/envrnmts/leadworks/lead=256%70':'blum10_2 blum14_1','envrnmts/als-dm/floor=128':'blume4_2 blume6_1','mission pack/envrnmts/leadworks/metaltank=256%75':'blume7_2 blume7_1 blum15_2','envrnmts/fall/chipwall=128':'blum11_1 blume9_2','envrnmts/caverns/cliff03=256':'rocks19_1','envrnmts/predmulti/supports=128':'floor1_2 floor3_2 floor3_5 florr1_4 lead1_2 metal14_1 metal24_3','envrnmts/predmulti/meatwalls=128':'metl12_1 metal17_1 metl10_2 metal2_2 metal5_1 metal3_1','envrnmts/area52/medfloor=128':'green3_1 green3_2 green3_3 green3_4 green2_1 green2_2 wplat1_2',
'sulaco/metalfloors':'floor1_6 floor2_5 floor2_6 floor2_7 floor2_8','als-dm/floor':'floor2_4 grnx2_5','als-dm/floor!':'floor1_4','leadworks/lead!':'green0_1','sulaco/panel01':'box1_5 box3_2 box3_3 box4_1 dump1_2 dump3_1 dump3_2','sulaco/panel02':'box1_6 box3_5 box4_3 dump1_1'},
('q2dm1','si'):{'generic/wall_metal2/wl_graymetal4=128':'blum12_1 blum13_1 blum15_1','xenomorphic/wl_metrust=128':'blum10_2 blum14_1','generic/floor_metal/fl_iron=64':'blume4_2 blume6_1','generic/wall_cement/wl_redconc1=128':'blume7_2 blume7_1 blum15_2','generic/wall_metal2/wl_dirtytanmetal=64':'blum11_1 blume9_2','generic/floor_organic/fl_dirt=128':'rocks19_1','generic/wall_metal2/wl_pipe=64':'floor1_2 floor3_2 floor3_5 florr1_4 lead1_2 metal14_1 metal24_3','generic/wall_metal1/wl_metal14=64':'metl12_1 metal17_1 metl10_2 metal2_2 metal5_1 metal3_1','generic/wall_metal1/wl_metal16=64':'green3_1 green3_2 green3_3 green3_4 green2_1 green2_2 wplat1_2'},
# Das automatische Rohreckstück als-dm/pipewall07 taugt nicht als Wand und ist aus dem Vorrat raus. Hier die großen Flächen, wo es lag. Muster für den letzten Teil des Namens
('ctf-coret','av'):{'sulaco/metalceiling!':'coret_fx_a_wal2.*','genshd1/xcolony7!':'playrshp_hullrib2','fall/tekwall!':'playrshp_panel(s1b|6b|6c)','furyall/morgpanl2!':'coret_fx_apanel(2|_b)','breakout/tunnel022!':'coret_fx_(apanel1|apanel_a|a_wal1.*) playrshp_pnl1_30'},
('ctf2','av'):{'sulaco/panel02!':'tech04_[34]'},
('dm3','av'):{'sulaco/panel02!':'tech(04_[1357]|07_[12])'},
('dm-deck16','av'):{'sulaco/panel02!':'uttech2_rclfwl(2|1a)'},
('dm-deck17','av'):{'sulaco/detwall!':'x_cp_evil3_cp_(15nwallg3|16nwallf|evilswallg1|evilswallgplain)','sulaco/metalceiling!':'dm-deck17_fut_deck16_wallwithrust1'},
('dm_kirk','av'):{'sulaco/metalceiling!':'ascrwall[125]'},('dm_ctf_station','av'):{'sulaco/metalceiling!':'ascrwall[1-5]','sulaco/detwall!':'ascrterm[12]'},
('map01','av'):{'fall/tekwall!':'tekgren[125]'},
('q2ctf2','av'):{'leadworks/metaltank!':'metal2_1','leadworks/tracks!':'ggrat4_2'},('q2ctf5','av'):{'sulaco/panel02!':'florr1_4','leadworks/metaltank!':'bmetal13_2','sulaco/detwall!':'pow3_2'},
('q2dm3','av'):{'leadworks/tracks!':'grate2_7 ggrat12_2','leadworks/fury_roof!':'metal1[57]_2'},
('q3ctf4','av'):{'sulaco/metalceiling!':'c_met5_2','sulaco/detwall!':'metalfloor_wall_15 metaltech12darkfinal'},('q3dm17','av'):{'sulaco/metalceiling!':'c_met5_2','sulaco/detwall!':'metalfloor_wall_15 metaltech06final metalblack03'}}

TREK={'map01':{'1':'doom/f_floor0_1 doom/f_floor1_1'},'dm3':{'1':'q1/sfloor4_2'},'q2dm3':{'P':'e1u1/wndow1_2 e1u1/color1_3'},'dm2':{'P':'q1/rune2_2 q1/rune2_5 q1/metalt2_1'},
'q3dm17':{'P':'base_wall/metaltech12final base_wall/atech1_e','1':'base_floor/diamond2c base_floor/diamond2c_ow','2':'base_wall/metalfloor_wall_15'},'dm-deck16':{'P':'ut/uttech2_rclfwl1a'},
'dm-deck17':{'P':'u4/dm-deck17_fut_deck16_wallwithrust1'}}
# Textur der Map -> Art. Die erste passende Regel gilt. „keep“ bleibt in jeder Welt, wie es ist, „skip“ ist unsichtbar.
REGELN={
'd':[('^~f_sky','sky'),('fwater','water'),('nukage|slime0','slime'),('lava','lava'),('midbars|midgrate','mask'),('bigdoor|spcdoor|exitdoor','D'),('gate','Z'),('comp|spacew3|^sw[12](comp|brcom|brngn)','P'),('lite|exitsign','L'),('^~ceil','C'),('^~(rrock|grass|mflr8_3)','G'),('^~','F'),('step','R'),('support|pipe|doortrak','B'),('tek|star','T'),('skin|sp_face','H'),('crat','K'),('stone|brick|ash|marb|cement|sw1(garg|satyr|skin|dirt)|vine','S'),('wood','W'),('','M')],
'q1':[(r'^\*tele','tele'),(r'^\*(04)?a?water|^\*04mwat','water'),(r'^\*slime','slime'),(r'^\*lava','lava'),('^sky','sky'),('^trigger|^clip','skip'),('light','L'),('exit','N'),('tele_top','Z'),('comp','P'),('sfloor|afloor|metflor','F'),('ground|rock','G'),('crate','K'),('plat_|column','B'),('tech|twall','T'),('ceil','C'),('door|^dr0','D'),('wood','W'),('city|wall|brick|stone','S'),('','M')],
'q2':[('sky','sky'),('clip|hint|skip|origin|trigger','skip'),('bluwter|brwater|/water','water'),('sewer|slime','slime'),('lava','lava'),('ceil1_[1457]|light|wslt|lt1_|ceil1_1','L'),('box|crate|dump','K'),('subdr|/dr0','D'),('comp','P'),('stair|stflr','R'),('support|angle|yellow|sprt|green3|green2|wplat','B'),('floor|florr|plate|grate|troof|grnx','F'),('ceil','C'),('grass|rock|flat1','G'),('blum|wall|c_met','T'),('','M')],
'q3':[('common/|noshader|flareshader|beam|glass|flare|bot_|kmlamp|spotlamp|teleporter|slamp|gratelamp_|gratetorch2b|chain|banner|eagleban|zap_|conduit|_trans$','keep'),('skies/','sky'),('flame','flame'),('lava','lava'),('pool|water','water'),('protobanner$','cloth'),
      ('jumppad|launchpad|bounce|padwall|pent','Z'),('_light/|light|proto_light|lt2_','L'),('q3abanner|skull4|skullarch_b','N'),('door/.*(tall|small)door','D'),('skin/|tongue','H'),('stair|step','R'),('support|archpart|xian_dm3arch|cable','B'),
      ('metalfloor_wall|steed|atech|metaltech|c_met|metalblack|spiderbit|border1','T'),('base_floor|metalbridge|metfloor|metalfloor|center2|clang|largerblock3b3','F'),('ceiling','W'),('dirt|grass|rock','G'),('pewter|rust|metal|gratetorch|storch','M'),('block|wall|iron|trim|door|mapobjects','S'),('','M')],
'ut':[('^flame','flame'),('mask|mesh','mask'),('lens|flare|haze|dot_|fibretst|gradient','keep'),('skybox|earth|newneb|moon|nghsky|horizon|skyline','keep'),('goop','slime'),('water|liquid','water'),('light|lit[0-9e]|^.*lt_','L'),('lanpad|jptrim|davejump','Z'),('movie|news|scroll|bill|danger|dangass|xan|screen|win-','N'),('crate|box','K'),('worm','tele'),('floor|flor|flr|plates|runway|pavmt','F'),('ceil|clg','C'),('trim|trm|pillar|plr|cable|sewer','B'),('conc|brick|alley','S'),('wall|panel|wl[0-9]','T'),('rok[0-9]|dirt','G'),('','M')]}
_kacheln={'sky':'89','water':'336','lava':'1082','slime':'200','P':'260 268 294 297 327 421 422 423 451 875','L':'128 197 443 701 702 704 707 785 1206','D':'151 245 354 459 462 879','K':'242 744','B':'225 353 355 442 473','Z':'626 709','M':'340 371 372 382 897 1192',
 'T':'161 318 346 395 396 435 739 743 797 877','F':'332 342 417 755 756 790 811 814 815 823 857 876 898 899 900 1204 1205','G':'770 772 780 796 800 803 852 893 3401','W':'735 745 749 786 880 884','N':'264 784 789 821 822 871 872 965 966 1075 1306 3392 3402 3403','mask':'198 407 501 504 561 575 1280 1289'}
FEUER={'NaliFX.TORCHES3'}   # ohne eigenes Bild, brennt wie in Quake 3 (UTKarte.swift)
REGELN['u1']=[('^flame','flame'),(r'\.mask\.|windoz','mask'),('lensflar|flare|nghsky|cloud1a|moon|pansky|pantile|skybox|skytsta|skyblu|shaneday|shanesky','keep'),('goop3','slime'),('worm','tele'),('wlava','lava'),('liquid|warer|glevag','water'),('light[0-9]|dlights|lantern','L'),('sbutton','Z'),('sspirmu|scrucfxn|sclock','N'),('crate','K'),(r'\.door\.','D'),
      ('t-step','R'),('wood[0-9]|t-wood|planks|swarflr|swarclg|rotwood|shull','W'),('genearth','G'),(r'\.ceiling\.','C'),(r'\.(pillar|trim)\.','B'),(r'\.floor\.|rug','F'),(r'nalicast\.base\.metal|copr|warmetl|rustroof','M'),('nalicast|skycity|ancient','S'),(r'decayeds\.base','M'),('decayeds','T'),('','M')]
REGELN['b2']=[('^himmel','sky'),('^wasser','water'),('^flamme','flame'),('fence4|ladder4','mask'),('glass|masked|cobweb|plant|bloodhand|greys/black$','keep'),('light|bigwht','L'),('crate','K'),('hazard|midguard5','B'),('dirt|grass|grayrock','G'),('slat','W'),('dimp|mtlines|shipbrown|graytile|blksquare|chek|step','F'),
      ('bodies|cryo','T'),('mid|rust|metal|lab|freezer','M'),('','S')]
REGELN['si']=[('misc/sky','sky'),('wa_','water'),('firergb|glass|envmap|shinypart|/black$|grid_white|misc/(fence|trigger)','keep'),('dualrail|railbutt|mrailing|mwall9a|ladder_|clink','mask'),('light/|cp_keyb','L'),('comp_panel|cp_','P'),('sign/|ritual|shit1','N'),('door','D'),('wood_rough','W'),('grass|gravel','G'),('/tr_','B'),('/fl_','F'),
      ('window|newbldg|building|brick|cement|oldconc|drywall','S'),('btech|bptech|newtech|darkbluemetal|firewall|whitewall|wwall','T'),('','M')]
REGELN['duke']=[('^m','mask')]+[('^(%s)$'%v.replace(' ','|'),k) for k,v in _kacheln.items()]+[('','S')]
REGELN['u4']=[('defaulttexture|lampshine|moon|star|nebula|sky|cloud|branch|spider|spinne','keep'),('water','water'),('magma|lava','lava'),('nameplate|caution|screen','N'),('lit0|light|lamp','L'),('door','D'),('box|crate|barrel|pickup','K'),('wood|bark','W'),('brick','S'),('terrain|rock|geowall|cliff','G'),
      ('flr|floor|grt|grat|walkway','F'),('cel[0-9]|cieling|ceil','C'),('bdr|trim|pipe|pillar|girder|rail|brace','B'),('lift|charger|weaponbase','M'),('humanoidarchitecture2?\\..*bas|concrete|nightmare|window','S'),('wal|panel','T'),('','M')]
REGELN['tk']=[('gcryst','keep'),('^lav','lava'),('lightwd','L'),('gatfuk|iron|safloor|^arm|mslb','M'),('wd2|plend|bark|^tr(left|midle|acks)|^wood$','W'),('tern-g|wal-gr|wallry|^cv|blndcv|mncv|nwcv|vine|minew|sand1|^(top|bot|mid)(mid|left|rite)','G'),('trim','B'),('^fl','F'),('','S')]
_h2={'P':'eviltex','N':'rtex126 rtex160 rtex355 rtex356 rtex361 rtex442 rtex454 rtex476 rtex499 rtex511 mtex443','D':'rtex502 rtex509','B':'rtex255 rtex257 rtex258 rtex310 rtex418 rtex427 rtex428','M':'rtex011 rtex072 rtex073 rtex095 rtex102 rtex103 rtex104','G':'rtex080 rtex130','H':'rtex125 rtex127 rtex404','W':'rtex041','T':'rtex342',
 'F':'rtex008 rtex074 rtex267 rtex416 rtex432 rtex433 rtex439 rtex449 marble marbleseam','C':'rtex028 rtex306 rtex421'}
REGELN['h2']=[('^sky','sky'),(r'^\*lava','lava'),(r'^\*skulls','lava'),(r'^\*','water'),('^rtex114$|^origin|^clip|^trigger','skip')]+[('^(%s)$'%v.replace(' ','|'),k) for k,v in _h2.items()]+[('','S')]   # die Namen sind Nummern
_et={'keep':'^(alpha|awf_props|props|props_sd|decals|sfx|m|egypt_props_sd|egypt_windows_sd|tobruk_windows_sd|town_window|chat|seawall_rocks)/|villwin|vill2_win|canvas|xpanel|panel_m|xdrawers|desk_|fuse_box|doorsd|_blend$'}
REGELN['et']=[(r'/sky|^skies','sky'),('ocean','water'),('seawall_rocks|siwa_tunnels','G'),(_et['keep'],'keep'),('^lights','L'),('door','D'),('trim','B'),('terrain|rock|sand|gravel|dirt|debri|rubble|pavement','G'),('wood|chwood','W'),('floor|carpet|diamond|grate|xgrid|block-','F'),('roof','C'),('^(metal_misc|metals_sd|assault/|swf|seawall_wall)|xmetal|mroof|miltary_m','M'),('battery_wall|xlab_wall|bunker_sd','T'),('','S')]
_bl={'water':'1005 2915','lava':'528 530 531 532 533 1029 1030','slime':'1120 1006 1130','W':'15 20 21 22 28 34 67 84 170 174 178 179 250 504','G':'141 270 271 272 273 274 275 276 277 278 283 285 288 361 362 373 414 417','L':'501','K':'452 454 456 462 375','D':'7 23 30 56 57 96 156 157 176 199 254 412','N':'151 702 714','M':'48 49 177 192 193 194 198 202 203 204 210 212 216 255 438 488 489 490 491 494 495 496 497 503 315','F':'40 41 43 44 45 290 291 293 294 295 296 297 299 363 365 372 416 433 472 474 512 538','H':'230 231 232 233 234 235 236 240 241 303'}
REGELN['bl']=[('himmel','sky'),('^m','mask')]+[('^(%s)(p[0-9]+)?$'%v.replace(' ','|'),k) for k,v in _bl.items()]+[('','S')]
REGELN['hl']=[('^himmel_','sky'),(r'^\{','mask'),('^(clip|origin|aaatrigger|null|black)','keep'),('^!|water','water'),('_glu|glass|lab_crt|medkit|recharge|button|swtch|metsw|labflre','keep'),('comp|cmp|generic8[5678]|_pan[0-9]|stasis|_map[0-9]|_pow|c4d2|cab2','P'),('light|lght|lgt|spot(blue|red|yell)|hlite|_lite','L'),('sign|names|caution','N'),('telepad|helpad','Z'),('_dr[0-9]|door|wetdr|introdr|secdr','D'),('crate|barrel|boxa|boxb|ammo0|file','K'),
      ('dirt|grnd|_rk|rock|snd|grass|gravel|grvl|pave|swr','G'),('stair|stp|trd','R'),('ceil|_c[0-9]?[a-z]?$|_c1|_c3','C'),('flr|floor|pav|wlk|elev|generic0(12|15)|table|lino','F'),('brd|bord|trim|edge|stripe','B'),('roof2|_w6','W'),('^(-[0-9])?(lab|babtech|c1a1|c1a0|c2a4x|c3a1b|ca1)','T'),('duct|metal|drkm|generic|vent|c2a4e|tnk|silo2_brd|galv|wall2','M'),('','S')]
REGELN['ef']=[('himmel_','sky'),('^m/|lcars|viewscreen|glass|glow|common/|plaque','keep'),('chip','S'),('light','L'),('door_(track|panel)','B'),('door','D'),('trim|track|pipe|rail|base1_rondell','B'),('step','R'),('carpet|couch|floor','F'),('ceiling','C'),('/table|wood','W'),('asscr|ascr|assym|hallpanel','T'),('base|bridgewall','S'),('','M')]
FEST={'map16':{n:k for k,t in {'S':'stucco1 stucco2 stucco3 tanrock4 rock1 rock3 sw1rock sw2satyr modwall1 modwall3 modwall4 blakwal1 sp_hot1','W':'panel1 panel9 panbook panbord1 panbord2 pancase1 pancase2','O':'~cratop1 ~cratop2'}.items() for n in t.split()},
'q3dm13':{'textures/skin/skin5_trans':'H','textures/skin/skin6_trans':'H','textures/base_trim/dirty_pewter':'M','textures/base_floor/rusty_pentagrate':'F','textures/gothic_light/pentagram_light1_5k':'L','models/mapobjects/storch/storch_tall':'M'},
'dm-curse':{'utcrypt.wall.utalanwal2b':'S','utcrypt.wall.distex4a':'S','indus6.woods.decksm1':'W','nalicast.panel.wood1':'W','nalicast.panel.wood1a':'W','utcrypt.pillar.nuwood':'W','utcrypt.arch.utgreydoor':'B'}}  # map -> {name: Art}, wenn die Regel danebenliegt
_tk={n:k for k,t in {'keep':'telp13 telport1 telport2 telport6 telport8 leaptal','slime':'swamp','G':'tern-g01 grve-grs ctygras wal-gr wallry01 2-rock-1 2-rock-2 2-rock-3 2-stbrk ctyrokwl 2ndtopr','W':'bark-1 bark-2 bark-4 barka-* lumber lumbr2 brk-02 2-wdpth 2-plend 2-strmp','M':'2-bar 2-metpl2 2-mblk-1 2-mslb-2 2-pnl-1 2-pnl-2 2-plate 2-slb-32 2-spk-1 gatfuk4 cage gateend 2-tchbtm','B':'trim-b trim-c columnt column base1 rdedge botdme midbig dorjam','F':'flurry shipflr bridflr mable totmflr 2-stslb','N':'grave-l moor2 fountain','D':'doory2 renais'}.items() for n in t.split()}
for _m in('tkcity5','tkcity4','tkmarshes5'): FEST[_m]=_tk|{n+' w/mask':k for n,k in _tk.items()}   # Turok 2, Remaster
ARTEN={'L':'lamp','D':'fit','K':'fit','O':'fit','Z':'fit','N':'fit'}

# ---------- Archive ----------
def pak(p):
    d=open(p,'rb').read(); o,n=struct.unpack('<ii',d[4:12]); r={}
    for i in range(o,o+n,64): a,l=struct.unpack('<ii',d[i+56:i+64]); r[d[i:i+56].split(b'\0')[0].decode('latin1').lower()]=d[a:a+l]
    return r
def finde(*w): return next(g for x in w for g in [os.path.join(G,x)] if os.path.exists(g))
wad=open(finde('Doom/DOOM2.WAD'),'rb').read(); n,o=struct.unpack('<ii',wad[4:12])
lumps=[(wad[i+8:i+16].split(b'\0')[0].decode(),*struct.unpack('<ii',wad[i:i+8])) for i in range(o,o+16*n,16)]; LI={t[0]:i for i,t in enumerate(lumps)}
lump=lambda i:wad[lumps[i][1]:lumps[i][1]+lumps[i][2]]
# Capture the Flag lag bei beiden in einem eigenen Paket, siehe Paks.neben im Importer
q1=pak(finde('Quake/ctf/pak0.pak','Quake/rerelease/ctf/pak0.pak'))|pak(finde('Quake/id1/pak0.pak'))|pak(finde('Quake/id1/pak1.pak')); q2=pak(finde('Quake2-Yamagi/ctf/pak0.pak','Quake2-Yamagi/colosseum/pak0.pak'))
for p in sorted(glob.glob(finde('Quake2-Yamagi/baseq2')+'/pak*.pak')): q2|=pak(p)
q3={}
for i in range(9):
    z=zipfile.ZipFile(finde('Quake 3 Arena/baseq3')+f'/pak{i}.pk3')
    for n in z.namelist(): q3[n.lower()]=(z,n)
r3=lambda n:q3[n][0].read(q3[n][1])
UT=finde('UT99/Unreal Tournament'); U1=finde('Unreal'); pakete={}
def paket(n,wo=UT):
    k=wo,n.lower()
    if k not in pakete: pakete[k]=P(next(p for p in glob.glob(wo+'/Textures/*.utx') if os.path.basename(p).lower()==n.lower()+'.utx'))
    return pakete[k]

grp=open(finde('Duke3D/DUKE3D.GRP'),'rb').read(); gd={}; o=16+16*struct.unpack('<i',grp[12:16])[0]; KACHEL={}
for i in range(16,o,16): l,=struct.unpack('<i',grp[i+12:i+16]); gd[grp[i:i+12].split(b'\0')[0].decode()]=grp[o:o+l]; o+=l
for i in range(20):
    a=gd.get(f'TILES{i:03}.ART')
    if a:
        von,bis=struct.unpack('<ii',a[8:16]); n=bis-von+1; W=struct.unpack(f'<{n}h',a[16:16+2*n]); H=struct.unpack(f'<{n}h',a[16+2*n:16+4*n]); q=16+8*n
        for k in range(n): KACHEL[von+k]=(W[k],H[k],a[q:q+W[k]*H[k]]); q+=W[k]*H[k]
PG=bytes(min(255,c*255//63) for c in gd['PALETTE.DAT'][:768])

# ---------- Messwerte: Breite, Hoehe, Mittel, Streuung ----------
def mass(w,h,px,pal):
    im=Image.frombytes('P',(w,h),px[:w*h]); im.putpalette(pal); return stat(im.convert('RGB'))
def stat(im):
    k=im.convert('RGB').resize((16,16),Image.BOX); d=list(k.get_flattened_data() if hasattr(k,'get_flattened_data') else k.getdata()); m=[sum(c[i] for c in d)/256 for i in range(3)]
    l=[.3*c[0]+.59*c[1]+.11*c[2] for c in d]; return (*im.size,m,st.pstdev(l))
PD=wad[lumps[LI['PLAYPAL']][1]:][:768]; P1=q1['gfx/palette.lmp']; P2=q2['pics/colormap.pcx'][-768:]
T1=lump(LI['TEXTURE1']); PN=lump(LI['PNAMES']); DT={}
for i in range(struct.unpack('<i',T1[:4])[0]): o,=struct.unpack('<i',T1[4+4*i:8+4*i]); DT[T1[o:o+8].split(b'\0')[0].decode().upper()]=o
Q1T={}; H2={}
for p in sorted(glob.glob(os.environ['HEXEN']+'/pak*.pak')): H2|=pak(p)
PH=H2['gfx/palette.lmp'][:768]; H2T={}
for q1_,T_,k in [(q1,Q1T,k) for k in sorted(q1)]+[(H2,H2T,k) for k in sorted(H2)]:
    if k.startswith('maps/') and k.endswith('.bsp'):
        b=q1_[k]; o,=struct.unpack('<i',b[20:24]); n,=struct.unpack('<i',b[o:o+4])
        for q in struct.unpack(f'<{n}i',b[o+4:o+4+4*n]):
            if q>=0: T_.setdefault(b[o+q:o+q+16].split(b'\0')[0].decode('latin1').lower(),(b,o+q))
def doom(n):
    if n[0]=='~': return mass(64,64,lump(LI[n[1:]]),PD)
    o=DT[n]; w,h=struct.unpack('<hh',T1[o+12:o+16]); px=bytearray(w*h)
    for k in range(struct.unpack('<h',T1[o+20:o+22])[0]):
        x,y,p=struct.unpack('<hhh',T1[o+22+10*k:o+28+10*k]); b=lump(LI[PN[4+8*p:12+8*p].split(b'\0')[0].decode().upper()])
        for c in range(struct.unpack('<h',b[:2])[0]):
            q,=struct.unpack('<i',b[8+4*c:12+4*c])
            while b[q]!=255:
                for r in range(b[q+1]):
                    if 0<=x+c<w and 0<=y+b[q]+r<h: px[(y+b[q]+r)*w+x+c]=b[q+3+r]
                q+=b[q+1]+4
    return mass(w,h,bytes(px),PD)
def quake1(n): b,o=Q1T[n]; w,h,m=struct.unpack('<3i',b[o+16:o+28]); return mass(w,h,b[o+m:o+m+w*h],P1)
def hexen(n): b,o=H2T[n]; w,h,m=struct.unpack('<3i',b[o+16:o+28]); return mass(w,h,b[o+m:o+m+w*h],PH)
ZE=zipfile.ZipFile(os.environ['ET']+'/pak0.pk3'); NE={n.lower():n for n in ZE.namelist()}; SE={}
for n in NE:
    if n.startswith('scripts/') and n.endswith('.shader'):
        for m in re.finditer(r'^\s*([\w/\-.]+)\s*\n?\s*\{((?:[^{}]|\{[^{}]*\})*)\}',re.sub(r'//[^\n]*','',ZE.read(NE[n]).decode('latin1')),re.M): SE[m[1].lower()]=[re.sub(r'\.(tga|jpg)$','',x.lower()) for x in re.findall(r'^\s*(?:implicitmap|implicitmask|(?:clamp)?map)\s+([^\s$*-]\S+)',m[2],re.M|re.I)]
def territory(n):
    n='textures/'+n.split(':')[0].removeprefix('textures/et/')
    for k in [n]+SE.get(n,[]):
        for e in('.tga','.jpg'):
            if k+e in NE: return stat(Image.open(io.BytesIO(ZE.read(NE[k+e]))))
    raise KeyError(n)
def quake2(n): b=q2['textures/'+n.lower()+'.wal']; w,h,m=struct.unpack('<3i',b[32:44]); return mass(w,h,b[m:m+w*h],P2)
SH={}
for n in [n for n in q3 if n.startswith('scripts/') and n.endswith('.shader')]:
    t=re.sub(r'//[^\n]*','',r3(n).decode('latin1'))
    for m in re.finditer(r'^\s*([\w/\-.]+)\s*\n\s*\{((?:[^{}]|\{[^{}]*\})*)\}',t,re.M):
        b=re.findall(r'^\s*(?:clamp)?map\s+([^\s$]+)|^\s*animmap\s+\S+\s+(\S+)',m[2],re.M|re.I); SH[m[1].lower()]=[re.sub(r'\.(tga|jpg)$','',(x or y).lower()) for x,y in b]
def quake3(n):
    n=n.split(':')[0].lower(); n=n if n.startswith(('textures/','models/')) else 'textures/'+n
    for k in [n]+[k for k in SH.get(n,[]) if 'env' not in k and 'fx/' not in k]+SH.get(n,[]):
        for e in('.tga','.jpg'):
            if k+e in q3: return stat(Image.open(io.BytesIO(r3(k+e))))
    return (128,128,[60]*3,10)
def unreal(n,wo=UT):
    a=n.split('.'); w,h,px,pal=paket(a[0],wo).textur(a[-1])
    if pal is None: return dds(w,h,px,b'DXT1')
    return mass(w,h,px,b''.join(pal[i:i+3] for i in range(0,1024,4)))
def dds(w,h,px,art): return stat(Image.open(io.BytesIO(struct.pack('<4s7I44x2I4s5I4I4x',b'DDS ',124,0x81007,h,w,len(px),0,1,32,4,art,0,0,0,0,0,0x1000,0,0,0)+px)))
U4=finde('UT2004'); u4p={}
def ut4(n):
    a=n.split('.'); k=a[0].lower()
    if k not in u4p: u4p[k]=P(next(p for p in glob.glob(U4+'/Textures/*.utx')+glob.glob(U4+'/Maps/*.ut2')+glob.glob(U4+'/StaticMeshes/*.usx') if os.path.basename(p).lower().rsplit('.',1)[0]==k))
    w,h,px,pal=u4p[k].textur(a[-1])
    return stat(Image.frombytes('RGB',(w,h),px)) if pal=='RGB' else dds(w,h,px,pal or b'DXT1') if pal is None or len(pal)==4 else mass(w,h,px,b''.join(pal[i:i+3] for i in range(0,1024,4)))
def duke(n): w,h,px=KACHEL[int(n)]; return mass(w,h,bytes(px[x*h+y] for y in range(h) for x in range(w)),PG)   # spaltenweise abgelegt
TK={z[1]:z[2:] for z in (z.rstrip('\n').split('\t') for z in open(os.environ['U4LISTE'])) if z[0]=='='}
def turok(n): w,h,*m,s=map(float,TK[n]); return (2*int(w),2*int(h),m,s)   # wie tkWand in Importer.swift
ZF={n.lower():(z,n) for f in sorted(glob.glob(os.environ['EF']+'/*.pk3')) for z in [zipfile.ZipFile(f)] for n in z.namelist()}
def elite(n):
    n='textures/'+n.split(':')[0].removeprefix('textures/ef/')
    for e in('.dds','.tga','.jpg'):
        if n+e in ZF: z,k=ZF[n+e]; return stat(Image.open(io.BytesIO(z.read(k))))
    raise KeyError(n)
# Blood: Bilder wie bei Duke. Die Palette steckt im Archiv BLOOD.RFF, dessen Verzeichnis und Dateianfang verschleiert sind (siehe Blood.swift).
BLUT={}
for p in sorted(glob.glob(finde('Blood')+'/[Tt][Ii][Ll][Ee][Ss]*.[Aa][Rr][Tt]')):
    a=open(p,'rb').read(); von,bis=struct.unpack('<ii',a[8:16]); n=bis-von+1; W=struct.unpack(f'<{n}h',a[16:16+2*n]); H=struct.unpack(f'<{n}h',a[16+2*n:16+4*n]); q=16+8*n
    for k in range(n): BLUT[von+k]=(W[k],H[k],a[q:q+W[k]*H[k]]); q+=W[k]*H[k]
def rff(n):
    b=open(finde('Blood/BLOOD.RFF'),'rb').read(); f,=struct.unpack('<H',b[4:6]); o,z=struct.unpack('<ii',b[8:16]); v=bytearray(b[o:o+48*z])
    if f>=0x300: k=(o+(f&255)*o)&0xffff; v=bytearray(x^((k+i)>>1&255) for i,x in enumerate(v))
    for e in range(0,len(v),48):
        if (v[e+36:e+44].split(b'\0')[0]+b'.'+v[e+33:e+36]).decode('latin1').upper()==n:
            a,l=struct.unpack('<ii',v[e+16:e+24]); d=bytearray(b[a:a+l])
            if v[e+32]&16: d[:256]=bytes(x^(i>>1) for i,x in enumerate(d[:256]))
            return bytes(d)
PB=rff('BLOOD.PAL')[:768]
PLU='NORMAL SATURATE BEAST TOMMY SPIDER3 GRAY GRAYISH SPIDER1 SPIDER2 FLAME COLD P1 P2 P3 P4'.split()
def blood(n):   # 112p6: Bild 112 mit Farbtabelle 6
    n,_,f=n.lstrip('m').partition('p'); w,h,px=BLUT[int(n)]; px=px.translate(rff(PLU[int(f)]+'.PLU')[:255]+b'\xff') if f else px; return mass(w,h,bytes(px[x*h+y] for y in range(h) for x in range(w)),PB)
# Half-Life: WAD3, jede Textur mit eigener Palette. Schluessel sind der Name, der Name ohne das + bewegter Texturen und der des Shaders.
HLT={}
for f in('halflife','liquids','xeno'):
    b=open(finde(f'Half-Life/valve/{f}.wad'),'rb').read(); n,o=struct.unpack('<ii',b[4:12])
    for i in range(o,o+32*n,32):
        k=b[i+16:i+32].split(b'\0')[0].decode('latin1').lower()
        if b[i+12]==67:
            for x in(k,k.lstrip('+'),'/'+re.sub(r'[^a-z0-9_]','-',k)): HLT.setdefault(x,(k,b,struct.unpack('<i',b[i:i+4])[0]))
def halflife(n): _,b,o=HLT[n]; w,h,m=struct.unpack('<3i',b[o+16:o+28]); q=o+m+w*h*85//64+2; return mass(w,h,b[o+m:o+m+w*h],b[q:q+768])
# Blood II: Archiv aus Ordnern, die Bilder haben acht Bit und eine Palette davor (siehe Blood2.swift)
def rez(p):
    r={}; d=open(p,'rb').read()
    def lies(o,n,wo):
        i=o
        while i<o+n:
            art,a,l=struct.unpack('<3i',d[i:i+12]); i+=16
            if art==1: e=d.index(0,i); lies(a,l,wo+d[i:e].decode('latin1')+'/'); i=e+1
            else: ext=d[i+4:i+8][::-1].strip(b'\0').decode('latin1'); k,=struct.unpack('<i',d[i+8:i+12]); e=d.index(0,i+12); r[wo+d[i+12:e].decode('latin1')+'.'+ext]=d[a:a+l]; i=d.index(0,e+1)+1+4*k
    lies(*struct.unpack('<ii',d[131:139]),''); return r
B2=rez(finde('Blood II/BLOOD2.REZ'))
def blood2(n): b=B2['SPRITETEXTURES/WATERBLUE.DTX' if n=='wasser' else 'TEXTURES/'+n.upper()+'.DTX']; w,h=struct.unpack('<HH',b[8:12]); return mass(w,h,b[1068:1068+w*h],b''.join(b[45+i:48+i] for i in range(0,1024,4)))
# Aliens versus Predator: Archive mit Bildern im IFF des Amiga (siehe Avp.swift). Hier stehen die Texturen ohne ihren Oberordner
AVT={}
for p in sorted(glob.glob(finde('Aliens vs Predator/fastfile')+'/*.[Ff][Ff][Ll]')):
    b=open(p,'rb').read()
    if b[:4]!=b'RFFL': continue
    z,n=struct.unpack('<ii',b[8:16]); i=20
    for _ in range(z):
        o,l=struct.unpack('<ii',b[i:i+8]); e=b.index(0,i+8); k=b[i+8:e].decode('latin1').lower().replace('\\','/'); i=i+8+(e-i-8)//4*4+4
        if k.endswith('.rim'): AVT[k[:-4].removeprefix('graphics/')]=b[20+n+o:20+n+o+l]
def avp(n):
    b=AVT[n.split(':')[0]]; T={}
    def geh(i,e):
        while i+8<=e:
            t=b[i:i+4]; l,=struct.unpack('>I',b[i+4:i+8])
            if t in(b'FORM',b'LIST',b'PROP',b'CAT '): geh(i+12,min(e,i+8+l))
            else: T.setdefault(t,b[i+8:i+8+l])
            i+=8+l+l%2
    geh(0,len(b)); k=T[b'BMHD']; w,h=struct.unpack('>HH',k[:4]); P=k[8]; A=P+(k[9]==1); B=T[b'BODY']; r=(w+15)//16*2
    if k[10]:
        z=bytearray(); i=0
        while i<len(B) and len(z)<r*A*h:
            c=B[i]; i+=1
            if c<128: z+=B[i:i+c+1]; i+=c+1
            elif c>128: z+=B[i:i+1]*(257-c); i+=1
        B=bytes(z)
    return mass(w,h,bytes(sum((B[(y*A+q)*r+x//8]>>(7-x%8)&1)<<q for q in range(P)) for y in range(h) for x in range(w)),T[b'CMAP'].ljust(768,b'\0'))
# SiN: Archiv SPAK mit langen Namen, jede Textur mit eigener Palette (siehe Sin.swift)
SI={}
for p in sorted(glob.glob(finde('SiN/base')+'/pak*.sin')):
    b=open(p,'rb').read(); o,l=struct.unpack('<ii',b[4:12])
    for i in range(o,o+l,128): SI[b[i:i+120].split(b'\0')[0].decode('latin1').lower()]=(b,*struct.unpack('<ii',b[i+120:i+128]))
def sinlies(n): b,o,l=SI[n]; return b[o:o+l]
def sin(n): b=sinlies(f'textures/{n}.swl'); w,h=struct.unpack('<ii',b[64:72]); o,=struct.unpack('<i',b[1100:1104]); return mass(w,h,b[o:o+w*h],bytes(b[72+4*i+k] for i in range(256) for k in range(3)))
def avname(n): return next((v+n for v in('envrnmts/','mission pack/envrnmts/') if v+n.split(':')[0] in AVT),n)   # die Vorräte oben nennen nur Level und Datei
MESS=dict(zip(WELTEN,(doom,quake1,quake2,quake3,unreal,duke,ut4,turok,hexen,territory,elite,blood,halflife,lambda n:unreal(n,U1),blood2,avp,sin))); cache={}
def mess(w,n):
    if n[0]=='+' and (w,n) not in cache: a,b=(mess(w,x) for x in n.split('+')[2:]); cache[w,n]=(512,512,[.7*x+.3*y for x,y in zip(a[2],b[2])],a[3]+6)   # selbst gebaut, siehe Bauform.swift
    if (w,n) not in cache: cache[w,n]=MESS[w](n)
    return cache[w,n]
liste=lambda t:{z[0]:z[3:].split() for z in t.split('\n')}
pool={(w,c):liste(t)|({'K':SEITEN[w].split(),'O':OBEN[w].split()} if w in OBEN else {})|liste(STIL[w,c]) for w,t in VORRAT.items() for c in set(CHARAKTER.values())}
pool={(w,c):{k:[avname(n) for n in l] for k,l in p.items()} if w=='av' else p for (w,c),p in pool.items()}; SONDER={k:(*v[:-1],avname(v[-1])) for k,v in SONDER.items()}
def farbe(m):   # Helligkeit zaehlt weniger, die gleicht der Import an
    l=.3*m[0]+.59*m[1]+.11*m[2]+4; return (l*.35,60*(m[0]-m[2])/l,60*(m[1]-(m[0]+m[2])/2)/l)
def abstand(w,n,von): b=mess(w,n); return math.dist(farbe(von[2]),farbe(b[2]))+.4*abs(von[3]-b[3])
def waehle(auswahl,w,posten):
    """[(Messwerte, Flaeche)] -> je eine Textur. Eine weitere kommt nur dazu, wenn sie im Mittel mindestens 2 Einheiten Abstand spart."""
    g=[math.sqrt(a)+1 for _,a in posten]; D={n:[abstand(w,n,v) for v,_ in posten] for n in auswahl}; offen=[]; best=[1e9]*len(posten)
    while True:
        k,n=min((sum(x*min(y,z) for x,y,z in zip(g,best,D[n]))/sum(g),n) for n in auswahl)
        if offen and k>sum(x*y for x,y in zip(g,best))/sum(g)-2: break
        offen.append(n); best=[min(y,z) for y,z in zip(best,D[n])]
    return [min(offen,key=lambda n:D[n][i]) for i in range(len(posten))]

# ---------- Texturen der Maps ----------
def texturen(m,w):
    """(Name in der Map, Name in der Welt, lm oder vx, Breite, Hoehe)"""
    if w=='d':
        i=LI[m.upper()]; s=lump(i+3); a=set(); f=set()
        for j in range(0,len(s),30): a|={s[j+q:j+q+8].split(b'\0')[0].decode().upper() for q in(4,12,20)}
        s=lump(i+8)
        for j in range(0,len(s),26): f|={s[j+q:j+q+8].split(b'\0')[0].decode().upper() for q in(4,12)}
        a=(a|{'STONE'})-{'-'}; return [('textures/doom/'+n.lower(),n,'lm','*','*') for n in sorted(a)]+[('textures/doom/f_'+n.lower(),'~'+n,'lm','*','*') for n in sorted(f)]
    if w in('q1','h2'):
        b=(q1 if w=='q1' else H2)[f'maps/{m}.bsp']; o,=struct.unpack('<i',b[20:24]); n,=struct.unpack('<i',b[o:o+4])
        N=[b[o+q:o+q+16].split(b'\0')[0].decode().lower() for q in struct.unpack(f'<{n}i',b[o+4:o+4+4*n]) if q>=0]
        return [(f'textures/{w}/'+re.sub(r'[^a-z0-9_]','-',n),n,'lm','*','*') for n in N]
    if w=='q2':
        b=q2[f'maps/{m}.bsp']; o,l=struct.unpack('<ii',b[48:56]); return [('textures/'+n,n,'lm','*','*') for n in sorted({b[i+40:i+72].split(b'\0')[0].decode() for i in range(o,o+l,76)})]
    if w=='si':
        b=sinlies(f'maps/{m}.bsp'); o,l=struct.unpack('<ii',b[48:56]); N=sorted({b[i+36:i+100].split(b'\0')[0].decode().lower() for i in range(o,o+l,180)})
        return [('textures/si/'+re.sub('[^a-z0-9_]','-',n.split('/')[-1]),n,'lm','*','*') for n in N if f'textures/{n}.swl' in SI]
    if w=='duke':
        b=gd[m.upper()+'.MAP']; n,=struct.unpack('<H',b[20:22]); q=22; a=set(); f=set()
        for i in range(n): a|=set(struct.unpack('<h',b[q+16:q+18])+struct.unpack('<h',b[q+24:q+26])); q+=40
        n,=struct.unpack('<H',b[q:q+2]); q+=2
        for i in range(n):
            c,t,u=struct.unpack('<3h',b[q+14:q+20]); a.add(t); q+=32
            if c&48 and u>0: f.add(u)
        n,=struct.unpack('<H',b[q:q+2]); q+=2
        for i in range(n):
            c,t=struct.unpack('<2h',b[q+12:q+16]); q+=44
            if c&48 and t>10: f.add(t)
        return [(f'textures/duke/t{n}',str(n),'lm','*','*') for n in sorted(a)]+[(f'textures/duke/t{n}','m'+str(n),'lm','*','*') for n in sorted(f-a)]+[('textures/duke/himmel','89','lm','*','*','*')[:5]]
    if w in('u4','tk'): return [(a,b,'lm','*','*') for k,a,b in (z.rstrip('\n').split('\t')[:3] for z in open(os.environ['U4LISTE'])) if k==m]
    if w in('ut','u1'):
        x=P(f"{UT if w=='ut' else U1}/Maps/{UTMAP[m]}.unr"); N=sorted({x.voll(-i-1) for i,e in enumerate(x.imp) if e[1].endswith('Texture')}); FEUER.update(x.voll(-i-1) for i,e in enumerate(x.imp) if w=='u1' and e[1]=='FireTexture')
        return [('textures/sfx/flame1side','flame1side','vx','32','48') if n in FEUER else (f'textures/{w}/'+re.sub(r'[^a-z0-9_]','-',(n.split('.')[0]+'_'+n.split('.')[-1]).lower()),n,'lm','*','*') for n in N]
    if w in('bl','hl','b2'):   # Map im Archiv verschleiert oder mit eigenem Aufbau: Die umgewandelte nennt dieselben Texturen
        d=lies(os.environ['DATEN'],m); o,l=struct.unpack('<ii',d[16:24]); N=sorted({d[i:i+64].split(b'\0')[0].decode().lower() for i in range(o,o+l,72)}); N=[n for n in N if n.startswith(f'textures/{w}/')]; K=[n.split('/')[-1] for n in N]
        if w=='b2': return [(n,n[12:],'vx' if n.endswith('flamme') else 'lm','*','*') for n in N]
        if w=='hl': return [(n,k if k.startswith('himmel') else HLT['/'+k][0],'lm','*','*') for n,k in zip(N,K)]
        return [(n,k if k=='himmel' else 'm'*(255 in BLUT[int(k[1:].split('p')[0])][2])+k[1:],'lm','*','*') for n,k in zip(N,K)]
    d=r3(f'maps/{m}.bsp') if w=='q3' else lies(os.environ['DATEN'],m); L=[struct.unpack('<ii',d[8+8*i:16+8*i]) for i in range(17)]; lu=lambda i:d[L[i][0]:sum(L[i])]
    sh=[lu(1)[j:j+64].split(b'\0')[0].decode().lower() for j in range(0,L[1][1],72)]; V,I,F=lu(10),lu(11),lu(13); R=collections.defaultdict(list); lit={}
    for j in range(0,len(F),104):
        s,_,t,fv,nv,fi,ni,lm=struct.unpack('<8i',F[j:j+32]); pw,ph=struct.unpack('<2i',F[j+96:j+104]); lit[s]=lm>=0
        Q=[struct.unpack('<5f',V[(fv+k)*44:(fv+k)*44+20]) for k in range(nv)]; tri=struct.unpack(f'<{ni}i',I[fi*4:(fi+ni)*4])
        if t==2: tri=[q for y in range(ph-1) for x in range(pw-1) for q in(y*pw+x,y*pw+x+1,(y+1)*pw+x)]
        for q in range(0,len(tri)-2,3):
            a,b,c=(Q[k] for k in tri[q:q+3]); e1=[b[i]-a[i] for i in range(5)]; e2=[c[i]-a[i] for i in range(5)]; det=e1[3]*e2[4]-e2[3]*e1[4]
            if abs(det)<1e-9: continue
            R[s].append((math.hypot(*[(e1[i]*e2[4]-e2[i]*e1[4])/det for i in range(3)]),math.hypot(*[(e2[i]*e1[3]-e1[i]*e2[3])/det for i in range(3)])))
    if w in('et','ef'): sh=[re.sub('_v$','',x) for x in sh]; N={x:i for i,x in enumerate(sh) if i in lit}; lit={i:lit[i] for i in N.values()}   # _v traegt nur sein Licht anders
    return [(sh[i],sh[i],'lm' if lit[i] else 'vx',*((max(8,round(st.median(x[q] for x in R[i])/8)*8) if R[i] else 128) for q in(0,1))) for i in lit if sh[i]!='noshader']

def kurzname(n,w): return re.sub('(_[vmga])+$','',n) if w in('u4','tk') else re.sub('_v$','',n) if w=='ef' else n
def mannschaft(m,w,mittel):
    """Textur -> r oder b: rote und blaue Flaechen, die nur auf einer Seite der Map stehen. Sie bleiben in jeder Welt rot und blau.
    Die Haelften sind gespiegelt: Ist eine Wand gefaerbt, dann auch die gleich grosse auf der anderen Seite, selbst wenn man es ihr kaum ansieht (Quake)."""
    S={n:('r' if a>.93 else 'b',g) for n,(a,g) in seiten(os.environ['DATEN'],m).items() if (a>.93 or a<.07) and not re.search('spc|neb|sky[0-9]|himmel|flare|haze',n)}; T={}
    for n,(t,_) in S.items():
        r,g,b=mittel.get(kurzname(n,w),(1,1,1)); wort={'r':'red|rust|_r$|[0-9]r$|/rbannr|ctfr','b':'blu|_b$|[0-9]b$|/bbannr|ctfb'}[t]
        if re.search(wort,n) or (r>1.3*max(g,b) if t=='r' else b>1.12*max(r,g)): T[n]=t
    for n in list(T):
        t,g=S[n]; paar=sorted((abs(h/g-1),x) for x,(u,h) in S.items() if u!=t)
        if paar and paar[0][0]<.08: T.setdefault(paar[0][1],S[paar[0][1]][0])
    return {kurzname(n,w):t for n,t in T.items()}
for m,w in MAPS.items():
    if NUR and m not in NUR: continue
    ziel=f'{ZIEL}/{m}.txt'; alt={}
    if m in('q3dm1','q2dm1'):   # von Hand zugeordnet, hier kommt nur fehlendes dazu
        for z in open(ziel):
            if z[0]!='#': z=z.rstrip('\n').split('\t')[:-1]; alt[z[0]]=z+['-']*(6+len(WELTEN)-len(z))
    lage=collections.defaultdict(list); roh=[]; aus=[]
    for n,f in flaechen(os.environ['DATEN'],m).items(): lage[re.sub('(_[vmga])+$','',n) if w in('u4','tk') else re.sub('_v$','',n) if w in('et','ef') else n]+=f
    ALLES=sum(a for f in lage.values() for _,a,_ in f)
    for name,eigen,licht,b,h in texturen(m,w):
        kurz=eigen.lower(); art=FEST.get(m,{}).get(kurz) or next(a for r,a in REGELN[w] if re.search(r,kurz.removeprefix('textures/et/').removeprefix('textures/ef/'))); f=lage[name.lower()]; A=sum(a for _,a,_ in f) or 1
        if art=='skip' or name.startswith('textures/common/'): continue
        oben,unten=sum(a for n,a,_ in f if n>.6)/A,sum(a for n,a,_ in f if n<-.6)/A
        if art=='K' and oben+unten>.6: art='O'
        elif art in 'SMTFC' and unten>.6: art='C'   # der Name sagt nicht immer, wo die Textur liegt
        elif art in 'SMTC' and oben>.6: art='F'
        elif art in 'FC' and f and oben+unten<.3: art='M'
        if art=='M' and w in('d','q1','q2','duke','h2','bl','hl') and oben+unten<.3 and A>.04*ALLES: art='T'   # grosse Waende aus Metall sind dort Platten mit Fugen
        try: v=mess(w,eigen)
        except (KeyError,StopIteration,ValueError): v=(64,64,[60]*3,10)
        roh.append((name,art,licht,b,h,v,A,':'.join(f'{x:g}' for q in(0,1) for x in raster(f,q)) if f else '*'))
    wahl={}
    for x in WELTEN:
        for art in {r[1] for r in roh if len(r[1])==1}:
            l=[r for r in roh if r[1]==art]
            if x!=w: wahl|={(r[0],x):n+('!' if art in MOTIV else '') for r,n in zip(l,waehle(pool[x,CHARAKTER[m]][art],x,[(r[5],r[6]) for r in l]))}
    for k,l in TREK.get(m,{}).items():
        for i,n in enumerate(l.split()):
            if ('textures/'+n,'ef') not in wahl: raise SystemExit(f'{m}: {n} gibt es nicht')
            c=pool['ef','tech'][k]; wahl['textures/'+n,'ef']=c[i%len(c)]+'!'*(k=='P')
    for x in WELTEN:
        for c,l in HAND.get((m,x),{}).items():
            for n in l.split():
                k=[r[0] for r in roh if (r[0],x) in wahl and re.fullmatch(n,r[0].split('/')[-1])]
                if not k: raise SystemExit(f'{m}: {n} gibt es nicht')
                wahl|={(r,x):avname(re.split('[=!]',c)[0])+c[len(re.split('[=!]',c)[0]):] if x=='av' else c for r in k}
    TEAM=mannschaft(m,w,{x[0].lower():x[5][2] for x in roh})
    for name,art,licht,b,h,v,_,lagen in roh:
        ton=TEAM.get(name.lower(),'')
        hell=round(.3*v[2][0]+.59*v[2][1]+.11*v[2][2]) if w in('q3','et','ef') else '*'
        if art in('keep','mask'): sp=['-']*len(WELTEN); typ=art
        elif art in SONDER: sp=['-' if x==w else y for x,y in zip(WELTEN,SONDER[art])]; typ={'slime':'water','tele':'portal' if w in('ut','u1') else 'water'}.get(art,art)
        else: sp=[wahl.get((name,x),'-') for x in WELTEN]; typ=ARTEN.get(art,'tile')
        if w=='q3' and typ=='lamp': typ='light'
        if m=='ctf-face' and typ=='portal': ton='r' if name.endswith('3c') else 'b'
        if ton and (typ=='portal' or art not in('keep','mask') and art not in SONDER): typ+='^'+ton
        z=[name,typ,licht,str(b),str(h),str(hell)]+sp
        if name in alt and alt[name][1]!='keep' and art not in 'KO': z=alt[name][:10]+z[10:]   # Kisten immer nach der Regel
        elif name in alt and alt[name][1]=='keep': z=alt[name][:6+len(WELTEN)]
        aus.append(z+[lagen])
    if m=='dm-morpheus' or w in('u4','u1') or m in('tkmarsh','tkgraveyard','tkcity5','tkcity4','tkmarshes5','ctf-coret','ctf-face'): aus.append([f'textures/{w}/himmel'+(f'_{m}' if w in('ut','u4','u1') else ''),'sky','lm','*','*','*',*(('-' if x==w else y) for x,y in zip(WELTEN,SONDER['sky'])),'*'])   # der Himmelsraum
    if m=='etbunker':   # offenes Meer: Das dunkle Wasser von Quake 2 sieht auf so großer Fläche aus wie Kies
        for z in aus: z[8]='e3u3/awater' if z[1]=='water' else z[8]
    if m in('q3dm17','dm-morpheus','q3ctf4','q2ctf5','ctf-face'):   # im Weltraum: Sterne statt See
        for z in aus: z[12]='dm-1on1-roughinery' if z[1]=='sky' else z[12]
    for z in aus:   # die Bilder von Quake 3 liest die Engine selbst, deshalb steht ihre Helligkeit hier
        for i,x in((9,'q3'),(15,'et'),(16,'ef')):
            if z[i].count(':')==1: k=z[i].rstrip('!'); q=mess(x,k)[2]; z[i]=k+f':{round(.3*q[0]+.59*q[1]+.11*q[2])}'+'!'*('!' in z[i])
    with open(ziel,'w') as f:
        f.write('# Name\tArt\tLicht\tBreite\tHoehe\tHelligkeit\tDoom\tQuake 1\tQuake 2\tQuake 3:Einheiten je Wiederholung (0 = einmal je Original):Helligkeit\tUT\tDuke\tUT2004\tTurok 2\tHexen II\tEnemy Territory, wie Quake 3\tElite Force II, wie Quake 3\tBlood\tHalf-Life\tUnreal\tBlood II\tAvP\tSiN\tRaster: groesste Breite und Hoehe eines Motivs und sein Anfang in Wiederholungen des Originals. * = steht in der eigenen Textur, - = bleibt wie im Original, ! = nicht anschneiden\n')
        f.writelines('\t'.join(z)+'\n' for z in aus)
    print(m,len(aus),*(f'{x}:{len({z[6+i] for z in aus if z[1][:4]=="tile"}-{"-"})}' for i,x in enumerate(WELTEN)))
