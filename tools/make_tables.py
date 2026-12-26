"""Schreibt die Texturtabellen der Maps: Welche Textur steht in welcher Welt fuer welche?
Ordnet nach Art (Stein, Metall, Boden ...) und nimmt dann aus dem Stil der Map in dieser Welt die farblich naechste, je Art so wenige wie moeglich.
Die Tabellen enthalten nur Namen und Messwerte, keine Bilder.
Aufruf: make_tables.py <Ordner mit Doom, Quake, Quake2-Yamagi, Quake 3 Arena, UT99, Duke3D, UT2004> <Zielordner> [Map ...]
Welche Texturen eine Map aus UT2004 braucht, weiss nur der Umrechner: vorher `Quadverse --stoffe <UT2004> <Datei>`, dann U4LISTE=<Datei>.
Wie die Texturen in der Map liegen, wird an einer schon umgewandelten Fassung gemessen: DATEN=<Datenordner des Starters>."""
import sys,struct,zipfile,re,io,glob,os,math,statistics as st,collections
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from PIL import Image
from unreal import P
from flaechen import flaechen,raster
G=sys.argv[1]; ZIEL=sys.argv[2]; NUR=sys.argv[3:]
WELTEN=['d','q1','q2','q3','ut','duke','u4']
MAPS={'map01':'d','map07':'d','map11':'d','map16':'d','dm3':'q1','dm4':'q1','dm6':'q1','dm2':'q1','q2dm1':'q2','q2dm3':'q2','q2dm8':'q2','q3dm1':'q3','q3dm6':'q3','q3dm17':'q3','dm-deck16':'ut','dm-morpheus':'ut','dm-turbine':'ut','e1l1':'duke','e3l4':'duke','e3l9':'duke','e1l7':'duke','dm-rankin':'u4','dm-deck17':'u4','dm-1on1-roughinery':'u4','q2dm2':'q2','q3dm13':'q3','dm-curse':'ut','dm-compressed':'u4'}
UTMAP={'dm-deck16':'DM-Deck16][','dm-morpheus':'DM-Morpheus','dm-turbine':'DM-Turbine','dm-curse':'DM-Curse]['}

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
N: DM-Deck17.deck17_screen1_BIGGER AbaddonArchitecture.wal46go'''}
# Ein Stil je Map, damit in jeder Welt alles aus einem Guss ist. Arten, die hier fehlen, kommen aus dem Vorrat oben. O ist die Oberseite der Kisten.
CHARAKTER={'map01':'tech','map07':'stein','map11':'stein','map16':'stadt','dm3':'tech','dm4':'industrie','dm6':'stein','dm2':'tech','q2dm1':'tech','q2dm3':'tech','q2dm8':'industrie','q3dm1':'stein','q3dm6':'stein','q3dm17':'tech','dm-deck16':'tech','dm-morpheus':'stadt','dm-turbine':'industrie','e1l1':'stadt','e3l4':'stadt','e3l9':'stadt','e1l7':'stein','dm-rankin':'industrie','dm-deck17':'tech','dm-1on1-roughinery':'industrie','q2dm2':'industrie','q3dm13':'stein','dm-curse':'stein','dm-compressed':'industrie'}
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
T: STONE3 BIGBRIK1 BRICK7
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
O: +deckel+Construction_S.Spoon_wood_crate+Shiptech.bas01CS'''}
OBEN={'d':'~CRATOP1 ~CRATOP2','q1':'crate0_top crate1_top','q2':'e1u1/box3_4 e1u1/box3_5 e1u1/box3_6','q3':'base_object/boxq3_3b:0 base_object/boxq3_4b:0'}
SEITEN={'d':'CRATE1 CRATE2','q1':'crate0_side crate1_side','q2':'e1u1/box3_1 e1u1/box3_2 e1u1/box3_3','q3':'base_object/boxq3_3:0 base_object/boxq3_4:0'}
MOTIV='TPBC'   # Arten mit einem Bild, das man nicht anschneiden darf, der Import passt es in die Flaechen der Map ein
SONDER={  # Art: Textur je Welt
'sky':('RSKY1','sky4','space1','skies/tim_hell','ShaneSky.STARS','89','u4sky'),'water':('~FWATER1','*water0','e1u1/bluwter','liquids/pool2:128','GenFluid.WATER3','336','SC_Animated.SC_Water5'),
'lava':('~LAVA1','*lava1','e1u2/brlava','liquids/lavahell:128','GenFluid.Lava1','1082','SC_Volcano_T.SC_Lava1_T'),'slime':('~NUKAGE1','*slime0','e1u1/sewer1','liquids/slime7:128','GenFluid.Goopm','200','CorrosionTextures.GreenSlime1'),
'tele':('BFALL1','*teleport','e1u1/bluwter','liquids/pool2:64','GenFluid.water6','336','SC_Animated.SC_Water5'),'flame':('FIRE','-','-','-','-','-','-'),'cloth':('FIREMAG1','azwall1_5','e1u1/tram01_1','-','city.Danger','787','XGameShaders.TeamBannerRed')}
# Textur der Map -> Art. Die erste passende Regel gilt. „keep“ bleibt in jeder Welt, wie es ist, „skip“ ist unsichtbar.
REGELN={
'd':[('^~f_sky','sky'),('fwater','water'),('nukage|slime0','slime'),('lava','lava'),('midbars|midgrate','mask'),('bigdoor|spcdoor|exitdoor','D'),('gate','Z'),('comp|spacew3|^sw[12](comp|brcom|brngn)','P'),('lite|exitsign','L'),('^~ceil','C'),('^~(rrock|grass|mflr8_3)','G'),('^~','F'),('step','R'),('support|pipe|doortrak','B'),('tek|star','T'),('skin|sp_face','H'),('crat','K'),('stone|brick|ash|marb|cement|sw1(garg|satyr|skin|dirt)|vine','S'),('wood','W'),('','M')],
'q1':[(r'^\*tele','tele'),(r'^\*(04)?a?water|^\*04mwat','water'),(r'^\*slime','slime'),(r'^\*lava','lava'),('^sky','sky'),('^trigger|^clip','skip'),('light','L'),('exit','N'),('tele_top','Z'),('comp','P'),('sfloor|afloor|metflor','F'),('ground|rock','G'),('crate','K'),('plat_|column','B'),('tech|twall','T'),('ceil','C'),('door|^dr0','D'),('wood','W'),('city|wall|brick|stone','S'),('','M')],
'q2':[('sky','sky'),('clip|hint|skip|origin|trigger','skip'),('bluwter|brwater|/water','water'),('sewer|slime','slime'),('lava','lava'),('ceil1_[1457]|light|wslt|lt1_|ceil1_1','L'),('box|crate|dump','K'),('subdr|/dr0','D'),('comp','P'),('stair|stflr','R'),('support|angle|yellow|sprt|green3|green2|wplat','B'),('floor|florr|plate|grate|troof|grnx','F'),('ceil','C'),('grass|rock|flat1','G'),('blum|wall|c_met','T'),('','M')],
'q3':[('common/|noshader|flareshader|beam|glass|flare|bot_|kmlamp|spotlamp|teleporter|slamp|gratelamp_|gratetorch2b|chain|banner|eagleban|zap_|conduit|_trans$','keep'),('skies/','sky'),('flame','flame'),('lava','lava'),('pool|water','water'),('protobanner$','cloth'),
      ('jumppad|launchpad|bounce|padwall|pent','Z'),('_light/|light|proto_light|lt2_','L'),('q3abanner|skull4|skullarch_b','N'),('door/.*(tall|small)door','D'),('skin/|tongue','H'),('stair|step','R'),('support|archpart|xian_dm3arch|cable','B'),
      ('metalfloor_wall|steed|atech|metaltech|c_met|metalblack|spiderbit|border1','T'),('base_floor|metalbridge|metfloor|metalfloor|center2|clang|largerblock3b3','F'),('ceiling','W'),('dirt|grass|rock','G'),('pewter|rust|metal|gratetorch|storch','M'),('block|wall|iron|trim|door|mapobjects','S'),('','M')],
'ut':[('^flame','flame'),('mask|mesh','mask'),('lens|flare|haze|dot_|fibretst|gradient','keep'),('skybox|earth|newneb|moon|nghsky|horizon|skyline','keep'),('goop','slime'),('water|liquid','water'),('light|lit[0-9e]|^.*lt_','L'),('lanpad|jptrim|davejump','Z'),('movie|news|scroll|bill|danger|dangass|xan|screen|win-','N'),('crate|box','K'),('worm','tele'),('floor|flor|flr|plates|runway|pavmt','F'),('ceil|clg','C'),('trim|trm|pillar|plr|cable|sewer','B'),('conc|brick|alley','S'),('wall|panel|wl[0-9]','T'),('','M')]}
_kacheln={'sky':'89','water':'336','lava':'1082','slime':'200','P':'260 268 294 297 327 421 422 423 451 875','L':'128 197 443 701 702 704 707 785 1206','D':'151 245 354 459 462 879','K':'242 744','B':'225 353 355 442 473','Z':'626 709','M':'340 371 372 382 897 1192',
 'T':'161 318 346 395 396 435 739 743 797 877','F':'332 342 417 755 756 790 811 814 815 823 857 876 898 899 900 1204 1205','G':'770 772 780 796 800 803 852 893 3401','W':'735 745 749 786 880 884','N':'264 784 789 821 822 871 872 965 966 1075 1306 3392 3402 3403','mask':'198 407 501 504 561 575 1280 1289'}
FEUER={'NaliFX.TORCHES3'}   # ohne eigenes Bild, brennt wie in Quake 3 (UTKarte.swift)
REGELN['duke']=[('^m','mask')]+[('^(%s)$'%v.replace(' ','|'),k) for k,v in _kacheln.items()]+[('','S')]
REGELN['u4']=[('defaulttexture|lampshine|moon|star|nebula|sky|cloud|branch|spider|spinne','keep'),('water','water'),('magma|lava','lava'),('nameplate|caution|screen','N'),('lit0|light|lamp','L'),('door','D'),('box|crate|barrel|pickup','K'),('wood|bark','W'),('brick','S'),('terrain|rock|geowall|cliff','G'),
      ('flr|floor|grt|grat|walkway','F'),('cel[0-9]|cieling|ceil','C'),('bdr|trim|pipe|pillar|girder|rail|brace','B'),('lift|charger|weaponbase','M'),('humanoidarchitecture2?\\..*bas|concrete|nightmare|window','S'),('wal|panel','T'),('','M')]
FEST={'map16':{n:k for k,t in {'S':'stucco1 stucco2 stucco3 tanrock4 rock1 rock3 sw1rock sw2satyr modwall1 modwall3 modwall4 blakwal1 sp_hot1','W':'panel1 panel9 panbook panbord1 panbord2 pancase1 pancase2','O':'~cratop1 ~cratop2'}.items() for n in t.split()},
'q3dm13':{'textures/skin/skin5_trans':'H','textures/skin/skin6_trans':'H','textures/base_trim/dirty_pewter':'M','textures/base_floor/rusty_pentagrate':'F','textures/gothic_light/pentagram_light1_5k':'L','models/mapobjects/storch/storch_tall':'M'},
'dm-curse':{'utcrypt.wall.utalanwal2b':'S','utcrypt.wall.distex4a':'S','indus6.woods.decksm1':'W','nalicast.panel.wood1':'W','nalicast.panel.wood1a':'W','utcrypt.pillar.nuwood':'W','utcrypt.arch.utgreydoor':'B'}}  # map -> {name: Art}, wenn die Regel danebenliegt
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
q1=pak(finde('Quake/id1/pak0.pak'))|pak(finde('Quake/id1/pak1.pak')); q2={}
for p in sorted(glob.glob(finde('Quake2-Yamagi/baseq2')+'/pak*.pak')): q2|=pak(p)
q3={}
for i in range(9):
    z=zipfile.ZipFile(finde('Quake 3 Arena/baseq3')+f'/pak{i}.pk3')
    for n in z.namelist(): q3[n.lower()]=(z,n)
r3=lambda n:q3[n][0].read(q3[n][1])
UT=finde('UT99/Unreal Tournament'); pakete={}
def paket(n):
    if n.lower() not in pakete: pakete[n.lower()]=P(next(p for p in glob.glob(UT+'/Textures/*.utx') if os.path.basename(p).lower()==n.lower()+'.utx'))
    return pakete[n.lower()]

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
Q1T={}
for k in sorted(q1):
    if k.startswith('maps/') and k.endswith('.bsp'):
        b=q1[k]; o,=struct.unpack('<i',b[20:24]); n,=struct.unpack('<i',b[o:o+4])
        for q in struct.unpack(f'<{n}i',b[o+4:o+4+4*n]):
            if q>=0: Q1T.setdefault(b[o+q:o+q+16].split(b'\0')[0].decode('latin1').lower(),(b,o+q))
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
def unreal(n):
    a=n.split('.'); w,h,px,pal=paket(a[0]).textur(a[-1])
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
MESS=dict(zip(WELTEN,(doom,quake1,quake2,quake3,unreal,duke,ut4))); cache={}
def mess(w,n):
    if n[0]=='+' and (w,n) not in cache: a,b=(mess(w,x) for x in n.split('+')[2:]); cache[w,n]=(512,512,[.7*x+.3*y for x,y in zip(a[2],b[2])],a[3]+6)   # selbst gebaut, siehe Bauform.swift
    if (w,n) not in cache: cache[w,n]=MESS[w](n)
    return cache[w,n]
liste=lambda t:{z[0]:z[3:].split() for z in t.split('\n')}
pool={(w,c):liste(t)|({'K':SEITEN[w].split(),'O':OBEN[w].split()} if w in OBEN else {})|liste(STIL[w,c]) for w,t in VORRAT.items() for c in set(CHARAKTER.values())}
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
    if w=='q1':
        b=q1[f'maps/{m}.bsp']; o,=struct.unpack('<i',b[20:24]); n,=struct.unpack('<i',b[o:o+4])
        N=[b[o+q:o+q+16].split(b'\0')[0].decode().lower() for q in struct.unpack(f'<{n}i',b[o+4:o+4+4*n]) if q>=0]
        return [('textures/q1/'+re.sub(r'[^a-z0-9_]','-',n),n,'lm','*','*') for n in N]
    if w=='q2':
        b=q2[f'maps/{m}.bsp']; o,l=struct.unpack('<ii',b[48:56]); return [('textures/'+n,n,'lm','*','*') for n in sorted({b[i+40:i+72].split(b'\0')[0].decode() for i in range(o,o+l,76)})]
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
    if w=='u4': return [(a,b,'lm','*','*') for k,a,b in (z.rstrip('\n').split('\t') for z in open(os.environ['U4LISTE'])) if k==m]
    if w=='ut':
        x=P(f'{UT}/Maps/{UTMAP[m]}.unr'); N=sorted({x.voll(-i-1) for i,e in enumerate(x.imp) if e[1].endswith('Texture')})
        return [('textures/sfx/flame1side','flame1side','vx','32','48') if n in FEUER else ('textures/ut/'+re.sub(r'[^a-z0-9_]','-',(n.split('.')[0]+'_'+n.split('.')[-1]).lower()),n,'lm','*','*') for n in N]
    d=r3(f'maps/{m}.bsp'); L=[struct.unpack('<ii',d[8+8*i:16+8*i]) for i in range(17)]; lu=lambda i:d[L[i][0]:sum(L[i])]
    sh=[lu(1)[j:j+64].split(b'\0')[0].decode().lower() for j in range(0,L[1][1],72)]; V,I,F=lu(10),lu(11),lu(13); R=collections.defaultdict(list); lit={}
    for j in range(0,len(F),104):
        s,_,t,fv,nv,fi,ni,lm=struct.unpack('<8i',F[j:j+32]); pw,ph=struct.unpack('<2i',F[j+96:j+104]); lit[s]=lm>=0
        Q=[struct.unpack('<5f',V[(fv+k)*44:(fv+k)*44+20]) for k in range(nv)]; tri=struct.unpack(f'<{ni}i',I[fi*4:(fi+ni)*4])
        if t==2: tri=[q for y in range(ph-1) for x in range(pw-1) for q in(y*pw+x,y*pw+x+1,(y+1)*pw+x)]
        for q in range(0,len(tri)-2,3):
            a,b,c=(Q[k] for k in tri[q:q+3]); e1=[b[i]-a[i] for i in range(5)]; e2=[c[i]-a[i] for i in range(5)]; det=e1[3]*e2[4]-e2[3]*e1[4]
            if abs(det)<1e-9: continue
            R[s].append((math.hypot(*[(e1[i]*e2[4]-e2[i]*e1[4])/det for i in range(3)]),math.hypot(*[(e2[i]*e1[3]-e1[i]*e2[3])/det for i in range(3)])))
    return [(sh[i],sh[i],'lm' if lit[i] else 'vx',*((max(8,round(st.median(x[q] for x in R[i])/8)*8) if R[i] else 128) for q in(0,1))) for i in lit if sh[i]!='noshader']

for m,w in MAPS.items():
    if NUR and m not in NUR: continue
    ziel=f'{ZIEL}/{m}.txt'; alt={}
    if m in('q3dm1','q2dm1'):   # von Hand zugeordnet, hier kommt nur fehlendes dazu
        for z in open(ziel):
            if z[0]!='#': z=z.rstrip('\n').split('\t'); alt[z[0]]=z+['-']*(6+len(WELTEN)-len(z))
    lage=collections.defaultdict(list); roh=[]; aus=[]
    for n,f in flaechen(os.environ['DATEN'],m).items(): lage[re.sub('(_[vmga])+$','',n) if w=='u4' else n]+=f
    ALLES=sum(a for f in lage.values() for _,a,_ in f)
    for name,eigen,licht,b,h in texturen(m,w):
        kurz=eigen.lower(); art=FEST.get(m,{}).get(kurz) or next(a for r,a in REGELN[w] if re.search(r,kurz)); f=lage[name.lower()]; A=sum(a for _,a,_ in f) or 1
        if art=='skip' or name.startswith('textures/common/'): continue
        oben,unten=sum(a for n,a,_ in f if n>.6)/A,sum(a for n,a,_ in f if n<-.6)/A
        if art=='K' and oben+unten>.6: art='O'
        elif art in 'SMTFC' and unten>.6: art='C'   # der Name sagt nicht immer, wo die Textur liegt
        elif art in 'SMTC' and oben>.6: art='F'
        elif art in 'FC' and f and oben+unten<.3: art='M'
        if art=='M' and w in('d','q1','q2','duke') and oben+unten<.3 and A>.04*ALLES: art='T'   # grosse Waende aus Metall sind dort Platten mit Fugen
        try: v=mess(w,eigen)
        except (KeyError,StopIteration,ValueError): v=(64,64,[60]*3,10)
        roh.append((name,art,licht,b,h,v,A,':'.join(f'{x:g}' for q in(0,1) for x in raster(f,q)) if f else '*'))
    wahl={}
    for x in WELTEN:
        for art in {r[1] for r in roh if len(r[1])==1}:
            l=[r for r in roh if r[1]==art]
            if x!=w: wahl|={(r[0],x):n+('!' if art in MOTIV else '') for r,n in zip(l,waehle(pool[x,CHARAKTER[m]][art],x,[(r[5],r[6]) for r in l]))}
    for name,art,licht,b,h,v,_,lagen in roh:
        hell=round(.3*v[2][0]+.59*v[2][1]+.11*v[2][2]) if w=='q3' else '*'
        if art in('keep','mask'): sp=['-']*len(WELTEN); typ=art
        elif art in SONDER: sp=['-' if x==w else y for x,y in zip(WELTEN,SONDER[art])]; typ={'slime':'water','tele':'water'}.get(art,art)
        else: sp=[wahl.get((name,x),'-') for x in WELTEN]; typ=ARTEN.get(art,'tile')
        if w=='q3' and typ=='lamp': typ='light'
        z=[name,typ,licht,str(b),str(h),str(hell)]+sp
        if name in alt and alt[name][1]!='keep' and art not in 'KO': z=alt[name][:10]+z[10:]   # Kisten immer nach der Regel
        elif name in alt and alt[name][1]=='keep': z=alt[name][:13]
        aus.append(z+[lagen])
    if m=='dm-morpheus' or w=='u4': aus.append([f'textures/{w}/himmel','sky','lm','*','*','*',*(('-' if x==w else y) for x,y in zip(WELTEN,SONDER['sky'])),'*'])   # der Himmelsraum
    if m in('q3dm17','dm-morpheus'):   # im Weltraum: Sterne statt See
        for z in aus: z[12]='dm-1on1-roughinery' if z[1]=='sky' else z[12]
    for z in aus:   # die Bilder von Quake 3 liest die Engine selbst, deshalb steht ihre Helligkeit hier
        if ':' in z[9]: k=z[9].rstrip('!'); q=mess('q3',k)[2]; z[9]=':'.join(k.split(':')[:2])+f':{round(.3*q[0]+.59*q[1]+.11*q[2])}'+'!'*('!' in z[9])
    with open(ziel,'w') as f:
        f.write('# Name\tArt\tLicht\tBreite\tHoehe\tHelligkeit\tDoom\tQuake 1\tQuake 2\tQuake 3:Einheiten je Wiederholung (0 = einmal je Original):Helligkeit\tUT\tDuke\tUT2004\tRaster: groesste Breite und Hoehe eines Motivs und sein Anfang in Wiederholungen des Originals. * = steht in der eigenen Textur, - = bleibt wie im Original, ! = nicht anschneiden\n')
        f.writelines('\t'.join(z)+'\n' for z in aus)
    print(m,len(aus),*(f'{x}:{len({z[6+i] for z in aus if z[1]=="tile"}-{"-"})}' for i,x in enumerate(WELTEN)))
