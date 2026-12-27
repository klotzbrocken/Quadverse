"""Baut die elf Modelle der Slipstream (Modus Exile), alles eigene Entwürfe ohne Teile aus den Spielen.
Aufruf: blender -b -P tools/slipstream.py -- <Zielordner>/models/slip [Ära ...], danach im Zielordner: zip -9Xr <Repo>/lib/slipstream.pk3 models
Ergebnis: <Ära>.md3 mit <Ära>.tga, für Doom und Duke (Waffen als Bild) stattdessen <Ära>0.tga bis <Ära>5.tga: so viel vom Ring ist geladen, 5 = Schuss.
Achsen wie im Spiel: x nach vorn, y nach links, z nach oben, Ursprung am Griff. Die Mitte des Rings liegt immer bei RING, dort zeichnet cg_era.c das Leuchten."""
import bpy, bmesh, math, random, struct, sys
from mathutils import Matrix, Vector

RING, RADIUS = (24, 0, 1), 5.2
ZIEL, *NUR = sys.argv[sys.argv.index("--") + 1:]
teile, stil = [], {}


# ---- Werkstoffe: Farbe, dunkle Flecken, helle Kanten und Schatten in den Ecken landen beim Backen in der Textur
def stoff(name, farbe, kante=None, flecken=0.35, korn=1.2, leucht=0):
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    m = bpy.data.materials.new(name); m.use_nodes = True
    n, l = m.node_tree.nodes, m.node_tree.links; n.clear()
    aus, em = n.new("ShaderNodeOutputMaterial"), n.new("ShaderNodeEmission"); l.new(em.outputs[0], aus.inputs[0])
    if leucht:
        em.inputs[0].default_value = (*farbe, 1); em.inputs[1].default_value = leucht; return m

    def misch(a, b, f):
        x = n.new("ShaderNodeMix"); x.data_type = "RGBA"
        for s, w in ((6, a), (7, b), (0, f)):
            if hasattr(w, "is_output"): l.new(w, x.inputs[s])
            else: x.inputs[s].default_value = w
        return x.outputs[2]

    def rechne(art, a, b):
        x = n.new("ShaderNodeMath"); x.operation = art; x.use_clamp = True
        for s, w in ((0, a), (1, b)):
            if hasattr(w, "is_output"): l.new(w, x.inputs[s])
            else: x.inputs[s].default_value = w
        return x.outputs[0]
    ort, geo = n.new("ShaderNodeTexCoord"), n.new("ShaderNodeNewGeometry")
    r = n.new("ShaderNodeTexNoise"); r.inputs["Scale"].default_value = korn; r.inputs["Detail"].default_value = 6; l.new(ort.outputs["Object"], r.inputs["Vector"])
    fleck = rechne("MULTIPLY", rechne("SUBTRACT", r.outputs[0], 0.42), 5 * flecken)
    c = misch((*farbe, 1), (*[x * 0.45 for x in farbe], 1), fleck)
    bev = n.new("ShaderNodeBevel"); bev.samples = 8; bev.inputs[0].default_value = 0.28
    p = n.new("ShaderNodeVectorMath"); p.operation = "DOT_PRODUCT"; l.new(bev.outputs[0], p.inputs[0]); l.new(geo.outputs["Normal"], p.inputs[1])
    kontur = rechne("MULTIPLY", rechne("SUBTRACT", 0.99, p.outputs["Value"]), 7)
    c = misch(c, (*(kante or [min(1, x * 1.9 + 0.06) for x in farbe]), 1), kontur)
    ao = n.new("ShaderNodeAmbientOcclusion"); ao.samples = 16; ao.inputs["Distance"].default_value = 4
    c = misch((0, 0, 0, 1), c, rechne("ADD", rechne("MULTIPLY", ao.outputs["AO"], 0.85), 0.12))
    sep = n.new("ShaderNodeSeparateXYZ"); l.new(geo.outputs["Normal"], sep.inputs[0])   # Licht von oben
    c = misch((0, 0, 0, 1), c, rechne("ADD", rechne("MULTIPLY", sep.outputs[2], 0.22), 0.78))
    l.new(c, em.inputs[0])
    return m


GLUT = lambda: stoff("glut", (0.25, 0.8, 1), leucht=1)
VIOLETT = lambda: stoff("violett", (0.6, 0.35, 1), leucht=1)


# ---- Bauteile
def fertig(bm, m, ecke=0, rund=True):
    if ecke and stil.get("ecken", 1):
        bmesh.ops.bevel(bm, geom=bm.edges[:], offset=ecke, segments=stil.get("stufen", 1), affect="EDGES", clamp_overlap=True)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    me = bpy.data.meshes.new("t"); bm.to_mesh(me); bm.free(); me.materials.append(m)
    o = bpy.data.objects.new("t", me); bpy.context.collection.objects.link(o); teile.append(o)
    me.shade_smooth() if rund and not stil.get("kantig") else me.shade_flat()
    return o


def kasten(mitte, mass, m, ecke=0.25, vorn=1, hoch=1, dreh=(0, 0, 0)):
    """vorn, hoch: so viel der Breite und Höhe bleibt am vorderen Ende"""
    bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1)
    for v in bm.verts:
        k = (vorn, hoch) if v.co.x > 0 else (1, 1)
        v.co = Vector((v.co.x * mass[0], v.co.y * mass[1] * k[0], v.co.z * mass[2] * k[1]))
    bm.transform(Matrix.Translation(mitte) @ Matrix.Rotation(math.radians(dreh[2]), 4, "Z") @ Matrix.Rotation(math.radians(dreh[1]), 4, "Y") @ Matrix.Rotation(math.radians(dreh[0]), 4, "X"))
    return fertig(bm, m, min(ecke, min(mass) * 0.3), False)


def drehteil(a, b, profil, m, seiten=16):
    """Dreht ein Profil [(Weg 0 bis 1, Radius), ...] um die Strecke von a nach b"""
    n = stil.get("seiten", 0) or seiten; a, b = Vector(a), Vector(b); q = (b - a).to_track_quat("X", "Z"); bm = bmesh.new(); reihen = []
    for w, r in profil:
        reihen.append([bm.verts.new(a.lerp(b, w) + q @ Vector((0, r * math.cos(2 * math.pi * (i + 0.5) / n), r * math.sin(2 * math.pi * (i + 0.5) / n)))) for i in range(n)])
    for u, v in zip(reihen, reihen[1:]):
        for i in range(n): bm.faces.new((u[i], u[(i + 1) % n], v[(i + 1) % n], v[i]))
    bm.faces.new(reihen[0]); bm.faces.new(reversed(reihen[-1]))
    o = fertig(bm, m); o.data.set_sharp_from_angle(angle=math.radians(40)); return o


rohr = lambda a, b, r, m, r2=None, seiten=16: drehteil(a, b, [(0, r), (1, r if r2 is None else r2)], m, seiten)


def ring(m, r=RADIUS, dick=0.7, mitte=RING, seiten=24, quer=8, von=0, bis=360, breit=1, welle=0, zahl=0):
    """Ring quer zur Laufrichtung, auch als Bogen. welle und zahl: wulstig wie ein Tau"""
    n = stil.get("ring", seiten); quer = stil.get("quer", quer); bm = bmesh.new(); reihen = []; zu = bis - von >= 360
    for i in range(n if zu else n + 1):
        w = math.radians(von + (bis - von) * i / n); d = dick * (1 + welle * math.sin(zahl * w)); reihe = []
        for k in range(quer):
            u = 2 * math.pi * k / quer; s = r + d * math.cos(u)
            reihe.append(bm.verts.new((mitte[0] + d * breit * math.sin(u), mitte[1] + s * math.cos(w), mitte[2] + s * math.sin(w))))
        reihen.append(reihe)
    for i in range(len(reihen) if zu else len(reihen) - 1):
        u, v = reihen[i], reihen[(i + 1) % len(reihen)]
        for k in range(quer): bm.faces.new((u[k], v[k], v[(k + 1) % quer], u[(k + 1) % quer]))
    if not zu: bm.faces.new(reihen[0]); bm.faces.new(reversed(reihen[-1]))
    return fertig(bm, m)


def schlauch(punkte, r, m, seiten=8, ende=None, stuecke=6):
    """Weicher Bogen durch die Punkte, r bis ende dick: Kabel, Hörner, Klauen"""
    p = [Vector(x) for x in punkte]; p = [2 * p[0] - p[1]] + p + [2 * p[-1] - p[-2]]; weg = []
    stuecke = stil.get("stuecke", stuecke); seiten = min(seiten, stil.get("seiten", seiten))
    for i in range(1, len(p) - 2):
        for k in range(stuecke):
            t = k / stuecke; weg.append(0.5 * (2 * p[i] + (p[i + 1] - p[i - 1]) * t + (2 * p[i - 1] - 5 * p[i] + 4 * p[i + 1] - p[i + 2]) * t * t + (3 * p[i] - p[i - 1] - 3 * p[i + 1] + p[i + 2]) * t ** 3))
    weg.append(p[-2]); bm = bmesh.new(); reihen = []
    for i, o in enumerate(weg):
        q = (weg[min(i + 1, len(weg) - 1)] - weg[max(i - 1, 0)]).to_track_quat("X", "Z"); d = r + ((r if ende is None else ende) - r) * i / (len(weg) - 1)
        reihen.append([bm.verts.new(o + q @ Vector((0, d * math.cos(2 * math.pi * k / seiten), d * math.sin(2 * math.pi * k / seiten)))) for k in range(seiten)])
    for u, v in zip(reihen, reihen[1:]):
        for k in range(seiten): bm.faces.new((u[k], u[(k + 1) % seiten], v[(k + 1) % seiten], v[k]))
    bm.faces.new(reihen[0]); bm.faces.new(reversed(reihen[-1]))
    return fertig(bm, m)


def um_ring(zahl, tu, start=0):
    """Ruft tu(Richtung nach außen, Winkel) für zahl gleich verteilte Stellen am Ring auf"""
    for i in range(zahl):
        w = math.radians(start + 360 * i / zahl); tu(Vector((0, math.cos(w), math.sin(w))), math.degrees(w))


def am_ring(d, r, x=0): return Vector(RING) + Vector((x, 0, 0)) + d * r


# ---- Die elf Entwürfe
def doom():
    """Plump und grau wie aus dem Labor der UAC, mit Kühlrippen und roten Lampen"""
    g, d, r = stoff("grau", (0.30, 0.30, 0.31)), stoff("dunkel", (0.09, 0.09, 0.10)), stoff("rot", (0.45, 0.05, 0.03))
    kasten((-2, 0, -2), (24, 9, 7), g, 0.8); kasten((-4, 0, 2.2), (16, 5, 2.4), d, 0.5)
    for i in range(6): kasten((3 + 1.7 * i, 0, 2.2), (0.8, 7.4, 2.2), g, 0.2)
    for y in (-1, 1): rohr((-6, 5 * y, -1), (14, 5 * y, -1), 1.3, d); kasten((-8, 4.7 * y, 1.6), (3, 0.8, 1.4), r, 0.1); schlauch([(13, 5 * y, -1), (19, 6.5 * y, -1), (24, 5.6 * y, 0)], 0.9, g)
    rohr((10, 0, -1), (17, 0, 0), 2.7, d, 1.4); ring(g, dick=1.1); um_ring(4, lambda v, w: rohr(am_ring(v, 4.6), am_ring(v, 7.4), 0.9, d), 45)


def duke():
    """Glänzend und protzig: Chrom, Messing, ein roter Streifen und ein Drehknopf"""
    c, g, r, d = stoff("chrom", (0.46, 0.48, 0.55), flecken=0.15), stoff("messing", (0.55, 0.34, 0.07)), stoff("rot", (0.62, 0.05, 0.04), flecken=0.1), stoff("gummi", (0.05, 0.05, 0.06))
    drehteil((-14, 0, -2), (13, 0, 0), [(0, 3.4), (0.15, 4.6), (0.6, 4.6), (0.75, 3.2), (1, 2.6)], c, 20)
    for x in (-9, -1.5, 5): rohr((x, 0, -1.4), (x + 1.4, 0, -1.3), 5, g, seiten=20)
    kasten((-3, 0, 3.4), (15, 2.4, 1.2), r, 0.3); kasten((-10, 0, 4), (4, 3.4, 2.6), d, 0.4); rohr((-9.6, 0, 5), (-9.6, 0, 6.4), 1.3, g)
    for w in (35, 145, 270): a = math.radians(w); schlauch([(12, 2.4 * math.cos(a), 2.4 * math.sin(a)), (18, 7 * math.cos(a), 1 + 7 * math.sin(a)), (24, 5.6 * math.cos(a), 1 + 5.6 * math.sin(a))], 0.8, g)
    ring(c, dick=0.9); um_ring(6, lambda v, w: rohr(am_ring(v, 5, -0.8), am_ring(v, 5, 0.9), 1.2, g), 0)


def q1():
    """Rostiges Eisen und Holz, von Hand geschmiedet, mit Nägeln statt Schrauben"""
    e, h, k = stoff("eisen", (0.17, 0.12, 0.085), (0.34, 0.25, 0.17), 0.7), stoff("holz", (0.20, 0.10, 0.04), (0.30, 0.16, 0.07), 0.6, 2.5), stoff("blech", (0.23, 0.19, 0.15), None, 0.7)
    kasten((-8, 0, -2.5), (13, 4, 5), h, 0, 0.8, 0.8); kasten((3, 0, -1), (12, 6, 6), e, 0, 0.8, 0.8)
    for y in (-1, 1): kasten((3, 3.3 * y, -0.6), (9, 1, 3.6), k, 0, 1, 0.6); kasten((14, 2.9 * y, 0), (15, 1.2, 1.8), e, 0, 1, 0.7, (0, 0, 7 * y))
    kasten((2, 0, 2.6), (7, 2.2, 1.6), k, 0, 0.6); rohr((9, 0, 0), (16, 0, 0.8), 1.8, k, 1)
    ring(e, dick=1); um_ring(4, lambda v, w: rohr(am_ring(v, 5.6), am_ring(v, 9.4), 0.9, k, 0.05), 45); um_ring(8, lambda v, w: kasten(am_ring(v, 5.2, -1), (0.8, 1.1, 1.1), k, 0), 0)


def q2():
    """Militärisch: olivgrünes Gehäuse, Kabel, Patronenlager und gelbe Warnfarbe"""
    o, s, g, k = stoff("oliv", (0.15, 0.17, 0.09), (0.36, 0.38, 0.25)), stoff("stahl", (0.17, 0.18, 0.19)), stoff("gelb", (0.55, 0.36, 0.03), flecken=0.6), stoff("kabel", (0.05, 0.05, 0.05))
    kasten((-4, 0, -2), (18, 6.4, 6.4), o, 0.6, 0.9, 0.85); kasten((-5, 0, 2.2), (10, 4, 2.6), s, 0.3); kasten((5.4, 0, -1.6), (1.4, 6.9, 6.4), g, 0.1)
    rohr((6, 0, -0.8), (18, 0, 0.4), 2.3, s, seiten=12)
    for i in range(4): rohr((8 + 2.4 * i, 0, -0.6 + 0.24 * i), (9 + 2.4 * i, 0, -0.5 + 0.24 * i), 3.1, o, seiten=12)
    for y in (-1, 1): schlauch([(-3, 3.4 * y, 1), (6, 5 * y, 2.4), (15, 4.4 * y, 1), (23, 5 * y, 2)], 0.55, k); kasten((20, 3.4 * y, 0.6), (9, 1.4, 2.6), s, 0.2, dreh=(0, 0, 16 * y))
    ring(s, dick=0.9, seiten=16, breit=1.4); um_ring(4, lambda v, w: kasten(am_ring(v, 6), (2.8, 1.8, 1.8), g, 0.2, dreh=(w, 0, 0)), 0)


def q3():
    """Gotisch: schwarzes Eisen, Bronze, Dornen, ein rot glühender Kern"""
    e, b, r = stoff("schwarzeisen", (0.085, 0.08, 0.09), (0.36, 0.34, 0.33)), stoff("bronze", (0.38, 0.19, 0.07), (0.72, 0.45, 0.20)), stoff("kern", (1, 0.22, 0.05), leucht=1)
    drehteil((-14, 0, -2.6), (10, 0, -0.6), [(0, 2.4), (0.1, 3.8), (0.55, 4.2), (0.7, 3), (1, 2.6)], e, 16)
    for x in (-10, -4, 2): rohr((x, 0, -2.2 + (x + 10) * 0.08), (x + 1.2, 0, -2.1 + (x + 10) * 0.08), 4.6, b, seiten=16)
    for i in range(3): schlauch([(-7 + 5 * i, 0, 1.6), (-8 + 5 * i, 0, 4), (-10 + 5 * i, 0, 5.8)], 0.95, b, 6, 0.1)
    rohr((10, 0, -0.5), (14, 0, 0), 1.7, r)
    for w in (90, 210, 330): a = math.radians(w); schlauch([(6, 2.6 * math.cos(a), 2.6 * math.sin(a) - 1), (14, 6.6 * math.cos(a), 6.6 * math.sin(a)), (24, 6 * math.cos(a), 1 + 6 * math.sin(a)), (29, 3.6 * math.cos(a), 1 + 3.6 * math.sin(a))], 1.2, e, 8, 0.15)
    ring(b, dick=0.8, breit=1.3, welle=0.18, zahl=12)


def ut():
    """Klobiger Industriestahl mit grünem Kristall im Magazin"""
    s, b, k, o = stoff("graublau", (0.19, 0.22, 0.27)), stoff("blau", (0.06, 0.11, 0.26)), stoff("kristall", (0.15, 0.85, 0.45), leucht=0.9), stoff("orange", (0.62, 0.24, 0.03))
    kasten((-3, 0, -1.6), (20, 7, 7.4), s, 1, 0.85, 0.8); kasten((-5, 0, 2.6), (12, 4.4, 3), b, 0.7, 0.7); kasten((8.6, 0, -0.6), (4, 8, 8), b, 1.2)
    for i in range(3): kasten((-6 + 3.4 * i, 4, -1), (1.7, 1.4, 3.6), k, 0.5, dreh=(0, 18, 0)); kasten((-6 + 3.4 * i, -4, -1), (1.7, 1.4, 3.6), k, 0.5, dreh=(0, 18, 0))
    rohr((10, 0, -0.2), (17, 0, 0.6), 2.4, s, 1.7, 8)
    for w in (0, 90, 180, 270): a = math.radians(w); kasten((17, 5 * math.cos(a), 1 + 5 * math.sin(a)), (15, 1.8, 1.8), s, 0.4, 0.7, 0.7)
    ring(b, dick=1.1, seiten=6, breit=1.3, r=5.7); um_ring(6, lambda v, w: kasten(am_ring(v, 6.2), (1.6, 1.2, 2), o, 0.2, dreh=(w, 0, 0)), 30)


def u4():
    """Schlank und geschwungen, helle Schalen über dunkler Technik, Gold am Rand"""
    w_, d, g, l = stoff("schale", (0.38, 0.39, 0.42), (0.7, 0.71, 0.74), 0.15), stoff("technik", (0.07, 0.08, 0.10)), stoff("gold", (0.62, 0.40, 0.10), (0.95, 0.75, 0.35), 0.2), stoff("licht", (0.25, 1, 0.5), leucht=0.9)
    drehteil((-14, 0, -2.4), (15, 0, 0.2), [(0, 1.6), (0.12, 3), (0.5, 3.2), (0.8, 2), (1, 1.4)], d, 18)
    for y in (-1, 1): schlauch([(-13, 2 * y, 0), (-4, 4.4 * y, 1.4), (6, 4.2 * y, 1.4), (15, 6 * y, 1.4), (23, 5.8 * y, 1)], 1.9, w_, 10, 0.7); schlauch([(-8, 2.4 * y, -3), (4, 3.8 * y, -4), (15, 4 * y, -5), (23, 2.6 * y, -4)], 1.1, w_, 8, 0.5); schlauch([(-9, 1.4 * y, 2.4), (0, 1.8 * y, 2.6), (9, 1.2 * y, 2.2)], 0.4, l, 6)
    schlauch([(-11, 0, 1.4), (-3, 0, 3.8), (7, 0, 3.4), (16, 0, 6), (23, 0, 6.4)], 1.7, w_, 10, 0.6)
    ring(g, dick=0.6, seiten=32, breit=2); ring(d, r=6, dick=0.5, seiten=32)


def tk():
    """Halb gewachsen, halb gebaut: Knochenrippen, Sehnen und Klauen um dunkle Haut"""
    h, k, s = stoff("haut", (0.13, 0.16, 0.10), (0.27, 0.32, 0.18), 0.8, 2), stoff("knochen", (0.50, 0.42, 0.27), (0.78, 0.70, 0.50), 0.5), stoff("sehne", (0.33, 0.09, 0.06), None, 0.5)
    drehteil((-14, 0, -3), (14, 0, 0), [(0, 1.4), (0.14, 3.6), (0.32, 4.4), (0.5, 3.3), (0.72, 3.8), (0.88, 2.2), (1, 1.6)], h, 14)
    for x, r in ((-9, 4.6), (-5, 5.1), (-0.6, 4.4), (4, 4.4)): ring(k, r, 0.75, (x, 0, -3 + (x + 14) * 0.107), 14, 6, -30, 210, 1.2)
    for y in (-1, 1): schlauch([(-12, 2 * y, -2), (-2, 4.8 * y, -2.6), (8, 3.6 * y, -1), (16, 4.4 * y, -1.6), (23, 5 * y, 0)], 0.6, s)
    for w in (50, 130, 200, 270, 340): a = math.radians(w); c, z = math.cos(a), math.sin(a); schlauch([(11, 2 * c, 2 * z), (17, 7 * c, 1 + 7 * z), (24, 6.6 * c, 1 + 6.6 * z), (30, 3.4 * c, 1 + 3.4 * z)], 1.3, k, 7, 0.12)
    ring(k, dick=0.65, welle=0.25, zahl=9)


def h2():
    """Kein Gewehr, sondern ein Stab: gewundenes Holz, Gold und eine Fassung mit Edelsteinen"""
    h, g, b, t = stoff("holz", (0.17, 0.085, 0.035), (0.34, 0.19, 0.08), 0.6, 2.5), stoff("gold", (0.52, 0.33, 0.06), (0.9, 0.68, 0.25), 0.4), stoff("rubin", (0.9, 0.08, 0.12), leucht=0.8), stoff("leder", (0.10, 0.05, 0.03))
    for i in range(2): schlauch([(-18 + 4.5 * k, 1.1 * math.cos(k * 1.1 + math.pi * i), -4.6 + 0.55 * k + 1.1 * math.sin(k * 1.1 + math.pi * i)) for k in range(9)], 1.25, h, 7, 1)
    for x in (-12, -10.4, -8.8, -7.2): rohr((x, 0, -4.6 + (x + 18) * 0.122), (x + 1.2, 0, -4.4 + (x + 18) * 0.122), 2.5, t, seiten=10)
    for x, r in ((-3, 2.7), (12, 2.6), (16.5, 2.2)): rohr((x, 0, -4.6 + (x + 18) * 0.122), (x + 1.5, 0, -4.4 + (x + 18) * 0.122), r, g, seiten=12)
    for y in (-1, 1): schlauch([(17, 0, -0.4), (18, 4 * y, -3.5), (22, 6.6 * y, -3), (24, 6.8 * y, 1), (24, 7.8 * y, 6), (22, 9.6 * y, 9)], 0.95, g, 8, 0.12)
    ring(g, dick=0.8, welle=0.2, zahl=16); um_ring(6, lambda v, w: rohr(am_ring(v, 5.3, -1.4), am_ring(v, 5.3, 1.4), 0.95, b, seiten=6), 30)


def et():
    """Eine Wunderwaffe von 1943: Nussbaumschaft, brünierter Stahl, Kupferspulen und Isolatoren"""
    h, s, k, p, m = stoff("nussbaum", (0.23, 0.105, 0.04), (0.40, 0.21, 0.09), 0.5, 2), stoff("bruniert", (0.075, 0.08, 0.09), (0.30, 0.31, 0.33)), stoff("kupfer", (0.50, 0.20, 0.08), (0.85, 0.45, 0.24), 0.3), stoff("porzellan", (0.60, 0.57, 0.48), None, 0.2), stoff("messing", (0.48, 0.34, 0.10))
    kasten((-10, 0, -3.6), (13, 3, 5.4), h, 0.9, 1, 0.65, (0, -8, 0)); kasten((0, 0, -1), (13, 3.6, 4.2), s, 0.4); kasten((5, 0, -3), (10, 3, 2.4), h, 0.7)
    rohr((-3, 0, 2), (4, 0, 2), 1.5, m); rohr((4, 0, 0), (20, 0, 0.8), 1.1, s)
    for i in range(7): rohr((7 + 1.35 * i, 0, 0.1 + 0.07 * i), (8 + 1.35 * i, 0, 0.17 + 0.07 * i), 2.5, k, seiten=14)
    schlauch([(1, 0, 3.4), (6, 0, 5.2), (14, 0, 6.8), (23, 0, 6.6)], 0.45, k)
    for y in (-1, 1): schlauch([(3, 1.8 * y, 0), (12, 4.6 * y, 0), (23, 5.4 * y, 1)], 0.6, s)
    ring(k, dick=0.75, welle=0.22, zahl=30, seiten=60)
    um_ring(4, lambda v, w: [rohr(am_ring(v, 5.8 + 0.9 * i), am_ring(v, 6.4 + 0.9 * i), 1.3 - 0.25 * i, p, seiten=10) for i in range(3)], 45)


def ef():
    """Sternenflotte: glatte helle Schale, schwarzer Griff, blaue Lichtleisten, der Ring in zwei Bögen"""
    w_, d, b, o = stoff("schale", (0.42, 0.44, 0.48), (0.75, 0.77, 0.80), 0.08), stoff("griff", (0.045, 0.05, 0.06)), stoff("leiste", (0.2, 0.5, 1), leucht=1), stoff("orange", (1, 0.45, 0.1), leucht=1)
    kasten((-3, 0, -1.4), (22, 5.4, 5), w_, 1.4, 0.7, 0.75); kasten((-5, 0, -4.4), (12, 3.4, 3), d, 0.8); kasten((-6, 0, 1.6), (10, 3.2, 1.8), d, 0.6); kasten((-6, 0, 2.7), (5, 1.6, 0.5), o, 0.1)
    for y in (-1, 1): kasten((-2, 2.7 * y, -0.8), (13, 0.7, 0.7), b, 0.1, dreh=(0, 0, -4 * y)); schlauch([(6, 1.6 * y, -1), (13, 4.2 * y, -0.6), (19, 6 * y, 0.6), (24, 6 * y, 1)], 1.1, w_, 10, 0.8)
    rohr((7, 0, -0.8), (15, 0, 0.4), 1.5, d, 0.9)
    for a in (20, 200): ring(w_, dick=0.9, von=a, bis=a + 140, breit=1.6, seiten=18); ring(b, r=6.1, dick=0.3, von=a + 15, bis=a + 125, seiten=14)


# ecken: Fasen ja oder nein, tex: Größe der Textur, grob: so viele Bildpunkte wachsen zu einem zusammen, stufen: Farbstufen je Kanal
WELTEN = {
    "d": (doom, dict(bild=True, stufen=1)), "duke": (duke, dict(bild=True, stufen=1)),
    "q1": (q1, dict(ecken=0, kantig=True, seiten=6, ring=10, quer=4, stuecke=2, tex=128, farben=9)),
    "q2": (q2, dict(ecken=0, seiten=8, ring=12, quer=5, stuecke=3, tex=256, farben=20)),
    "h2": (h2, dict(ecken=0, seiten=7, ring=16, quer=5, stuecke=2, tex=128, farben=14)),
    "tk": (tk, dict(ecken=0, seiten=9, ring=18, quer=6, stuecke=3, tex=256)), "ut": (ut, dict(tex=256, farben=32)),
    "q3": (q3, dict(tex=256)), "et": (et, dict(tex=512)), "u4": (u4, dict(tex=512, stufen=2)), "ef": (ef, dict(tex=512, stufen=2)),
}


def stufig(c, stufen, x, y):
    """Rundet die Helligkeit auf wenige Stufen und lässt den Farbton stehen, mit Rasterung statt glatter Verläufe"""
    h = max(c) or 1; n = max(0.5, round(h * stufen + ((x * 2 + y * 3) % 4 / 4 - 0.375) * 0.6)) / stufen
    return [min(1, k * n / h) for k in c]


def tga(pfad, w, h, px):
    """px: RGBA von unten nach oben, Werte 0 bis 1"""
    b = bytearray(struct.pack("<3B5x2H2H2B", 0, 0, 2, 0, 0, w, h, 32, 8))
    for i in range(0, len(px), 4): b += bytes(max(0, min(255, round(px[i + k] * 255))) for k in (2, 1, 0, 3))
    open(pfad, "wb").write(b)


def md3(pfad, name, o):
    """Ein Bild, Eckpunkte getrennt nach Normale und Texturstelle, höchstens 900 je Fläche (die Engine nimmt keine 1000)"""
    me = o.data; me.calc_loop_triangles(); uv = me.uv_layers.active.data; nor = me.corner_normals; flaechen = [({}, [], [])]
    for t in me.loop_triangles:
        if len(flaechen[-1][0]) > 895: flaechen.append(({}, [], []))
        ecken, liste, dreiecke = flaechen[-1]; d = []
        for l in t.loops:
            p, n, s = me.vertices[me.loops[l].vertex_index].co, nor[l].vector, uv[l].uv
            k = (*[round(x * 64) for x in p], *[round(x, 2) for x in n], round(s[0], 4), round(1 - s[1], 4))
            if k not in ecken: ecken[k] = len(liste); liste.append(k)
            d.append(ecken[k])
        dreiecke.append((d[0], d[2], d[1]))
    alle = [k for _, l, _ in flaechen for k in l]; mi, ma = [min(k[i] for k in alle) / 64 for i in range(3)], [max(k[i] for k in alle) / 64 for i in range(3)]
    s = lambda t, n: t.encode().ljust(n, b"\0"); koerper = b""
    for i, (_, l, d) in enumerate(flaechen):
        sh = s(f"models/slip/{name}", 64) + struct.pack("<i", 0); tr = b"".join(struct.pack("<3i", *x) for x in d); st = b"".join(struct.pack("<2f", *k[6:8]) for k in l); xyz = b""
        for k in l:
            lat, lng = math.atan2(k[4], k[3]), math.acos(max(-1, min(1, k[5]))); xyz += struct.pack("<3h2B", *k[:3], round(lng * 255 / (2 * math.pi)) & 255, round(lat * 255 / (2 * math.pi)) & 255)
        a = 108; b = a + len(tr); c = b + len(sh); e = c + len(st)
        koerper += b"IDP3" + s(f"s{i}", 64) + struct.pack("<10i", 0, 1, 1, len(l), len(d), a, b, c, e, e + len(xyz)) + tr + sh + st + xyz
    bild = struct.pack("<10f", *mi, *ma, 0, 0, 0, max(Vector(k[:3]).length for k in alle) / 64) + s("ruhe", 16); an = 108 + len(bild)
    open(pfad, "wb").write(b"IDP3" + struct.pack("<i", 15) + s(name, 64) + struct.pack("<9i", 0, 1, 0, len(flaechen), 0, 108, an, an, an + len(koerper)) + bild + koerper)
    print("MD3", name, len(alle), "Ecken,", sum(len(d) for _, _, d in flaechen), "Dreiecke,", [round(x) for x in mi + ma])


def backe(name):
    for o in bpy.context.selected_objects: o.select_set(False)
    for o in teile: o.select_set(True)
    bpy.context.view_layer.objects.active = teile[0]; bpy.ops.object.join(); o = bpy.context.object
    bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.mesh.quads_convert_to_tris(); bpy.ops.uv.smart_project(angle_limit=math.radians(60), island_margin=0.012); bpy.ops.object.mode_set(mode="OBJECT")
    t = stil["tex"]; im = bpy.data.images.new("b", t, t, alpha=False)
    for m in o.data.materials: n = m.node_tree.nodes.new("ShaderNodeTexImage"); n.image = im; m.node_tree.nodes.active = n
    bpy.ops.object.bake(type="EMIT", margin=6)
    px = list(im.pixels); f = stil.get("farben")
    if f:   # wenige Farben wie zur Zeit des Spiels, mit Rasterung statt glatter Verläufe
        for i in range(0, len(px), 4): px[i:i + 3] = stufig(px[i:i + 3], f, i // 4 % t, i // 4 // t)
    mal = max(1, 512 // t); gross = []   # vergrößert, damit die Punkte im Spiel eckig bleiben
    if mal > 1 and f:
        for y in range(t * mal):
            z = px[(y // mal) * t * 4:(y // mal + 1) * t * 4]
            for x in range(t): gross += z[x * 4:x * 4 + 4] * mal
        px, t = gross, t * mal
    for i in range(3, len(px), 4): px[i] = 1
    tga(f"{ZIEL}/{name}.tga", t, t, px); md3(f"{ZIEL}/{name}.md3", name, o)


def male(name):
    """Blick wie im Spiel auf die Waffe, klein gerechnet und auf wenige Farben gebracht"""
    s = bpy.context.scene; ka = bpy.data.cameras.new("k"); ko = bpy.data.objects.new("k", ka); s.collection.objects.link(ko); s.camera = ko
    ka.angle = math.radians(50); ko.location = (-20, 0 if name == "d" else 9, 15); ziel = Vector((9, 0 if name == "d" else 0.5, -1)); ko.rotation_euler = (ziel - ko.location).to_track_quat("-Z", "Y").to_euler()
    w, h, mal = 128, 128, 4; s.render.resolution_x, s.render.resolution_y = w * mal, h * mal; s.render.film_transparent = True; s.cycles.samples = 24
    s.render.image_settings.file_format = "PNG"; s.render.image_settings.color_mode = "RGBA"
    perlen = []; aus = stoff("aus", (0.03, 0.10, 0.13), leucht=1)
    for i in range(12):
        a = 2 * math.pi * (3 - i) / 12; perlen.append(rohr(am_ring(Vector((0, math.cos(a), math.sin(a))), 3.5, -0.7), am_ring(Vector((0, math.cos(a), math.sin(a))), 3.5, 0.7), 0.85, aus, seiten=8))
    for stufe in range(6):
        for i, p in enumerate(perlen): p.data.materials[0] = VIOLETT() if stufe == 5 and i % 2 else GLUT() if i < stufe * 3 else aus
        s.render.filepath = f"{bpy.app.tempdir}/{name}.png"; bpy.ops.render.render(write_still=True)
        im = bpy.data.images.load(s.render.filepath, check_existing=False); q = list(im.pixels); px = []
        for y in range(h):
            for x in range(w):
                p = [q[i:i + 4] for a in range(mal) for b in range(mal) for i in [((y * mal + b) * w * mal + x * mal + a) * 4]]; d = [z for z in p if z[3] > 0.5]
                if len(d) < mal * mal / 2: px += [0, 0, 0, 0]; continue
                px += stufig([sum(z[k] for z in d) / len(d) for k in range(3)], 14, x, y) + [1]
        gross = []
        for y in range(h * 4):
            z = px[(y // 4) * w * 4:(y // 4 + 1) * w * 4]
            for x in range(w): gross += z[x * 4:x * 4 + 4] * 4
        tga(f"{ZIEL}/{name}{stufe}.tga", w * 4, h * 4, gross); bpy.data.images.remove(im)
    print("BILD", name)


for name, (bau, st) in WELTEN.items():
    if NUR and name not in NUR: continue
    bpy.ops.wm.read_factory_settings(use_empty=True); teile.clear(); stil.clear(); stil.update(st); random.seed(name)
    s = bpy.context.scene; s.render.engine = "CYCLES"; s.cycles.samples = 24; s.cycles.use_denoising = False; s.view_settings.view_transform = "Standard"; bau()
    male(name) if st.get("bild") else backe(name)
