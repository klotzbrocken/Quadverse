"""Baut die achtzehn Modelle der Slipstream (Modus Exile) und das Werkzeug für Capture the Flag, alles eigene Entwürfe ohne Teile aus den Spielen.
Aufruf: blender -b -P tools/slipstream.py -- <Zielordner>/models/slip [Ära ...], danach im Zielordner: zip -9Xr <Repo>/lib/slipstream.pk3 models scripts
Ergebnis: <Ära>.md3 mit <Ära>.tga, für Doom, Duke und Blood (Waffen als Bild) stattdessen <Ära>0.tga bis <Ära>5.tga: so viel vom Ring ist geladen, 5 = Schuss.
Achsen wie im Spiel: x nach vorn, y nach links, z nach oben, Ursprung am Griff. Die Mitte des Rings liegt immer bei RING, dort zeichnet cg_era.c das Leuchten."""
import bpy, bmesh, math, random, struct, sys
from mathutils import Matrix, Vector

RING, RADIUS = (24, 0, 1), 5.2
ZIEL, *NUR = sys.argv[sys.argv.index("--") + 1:]
teile, stil = [], {}


# ---- Werkstoffe: Farbe, dunkle Flecken, helle Kanten und Schatten in den Ecken landen beim Backen in der Textur
def stoff(name, farbe, kante=None, flecken=0.35, korn=1.2, leucht=0, fugen=0, zug=1):
    """fugen: Länge der Blechplatten, 0 = aus einem Stück. zug: unter 1 ziehen sich die Flecken nach vorn, wie Maserung oder Schleifspuren"""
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
    r = n.new("ShaderNodeTexNoise"); r.inputs["Scale"].default_value = korn; r.inputs["Detail"].default_value = 6
    dehn = n.new("ShaderNodeVectorMath"); dehn.operation = "MULTIPLY"; dehn.inputs[1].default_value = (zug, 1, 1); l.new(ort.outputs["Object"], dehn.inputs[0]); l.new(dehn.outputs[0], r.inputs["Vector"])
    fleck = rechne("MULTIPLY", rechne("SUBTRACT", r.outputs[0], 0.42), 5 * flecken)
    c = misch((*farbe, 1), (*[x * 0.45 for x in farbe], 1), fleck)
    if fugen:   # Nähte der Platten: längs über x, quer über Seite und Oberseite hinweg
        lage, quer, z = n.new("ShaderNodeSeparateXYZ"), n.new("ShaderNodeMath"), n.new("ShaderNodeCombineXYZ"); l.new(ort.outputs["Object"], lage.inputs[0])
        l.new(lage.outputs[1], quer.inputs[0]); l.new(lage.outputs[2], quer.inputs[1]); l.new(lage.outputs[0], z.inputs[0]); l.new(quer.outputs[0], z.inputs[1])
        w = n.new("ShaderNodeTexBrick"); w.inputs["Scale"].default_value = 1; w.inputs["Brick Width"].default_value = fugen; w.inputs["Row Height"].default_value = fugen * 0.62; w.inputs["Mortar Size"].default_value = 0.09; w.inputs["Mortar Smooth"].default_value = 0.2
        w.inputs["Color1"].default_value = w.inputs["Color2"].default_value = (1, 1, 1, 1); w.inputs["Mortar"].default_value = (0, 0, 0, 1); l.new(z.outputs[0], w.inputs["Vector"]); c = misch(c, (*[x * 0.25 for x in farbe], 1), w.outputs["Fac"])
    bev = n.new("ShaderNodeBevel"); bev.samples = 8; bev.inputs[0].default_value = 0.28
    p = n.new("ShaderNodeVectorMath"); p.operation = "DOT_PRODUCT"; l.new(bev.outputs[0], p.inputs[0]); l.new(geo.outputs["Normal"], p.inputs[1])
    kontur = rechne("MULTIPLY", rechne("SUBTRACT", 0.99, p.outputs["Value"]), 7)
    c = misch(c, (*(kante or [min(1, x * 1.9 + 0.06) for x in farbe]), 1), kontur)
    ao = n.new("ShaderNodeAmbientOcclusion"); ao.samples = 16; ao.inputs["Distance"].default_value = 4
    c = misch((0, 0, 0, 1), c, rechne("ADD", rechne("MULTIPLY", ao.outputs["AO"], 0.85), 0.12))
    sep = n.new("ShaderNodeSeparateXYZ"); l.new(geo.outputs["Normal"], sep.inputs[0])   # Licht von oben
    c = misch((0, 0, 0, 1), c, rechne("ADD", rechne("MULTIPLY", sep.outputs[2], 0.36), 0.64))
    l.new(c, em.inputs[0])
    return m


GLUT = lambda: stoff("glut", (0.25, 0.8, 1), leucht=1)
VIOLETT = lambda: stoff("violett", (0.6, 0.35, 1), leucht=1)


# ---- Bauteile
def fertig(bm, m, ecke=0, rund=True, lage=None):
    if ecke and stil.get("ecken", 1):
        bmesh.ops.bevel(bm, geom=bm.edges[:], offset=ecke, segments=stil.get("stufen", 1), affect="EDGES", clamp_overlap=True)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    if lage: bm.transform(lage)   # erst jetzt: An gedrehten Quadern macht Blender beim Fasen einzelne Flächen falsch herum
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
    return fertig(bm, m, min(ecke, min(mass) * 0.3), False, Matrix.Translation(mitte) @ Matrix.Rotation(math.radians(dreh[2]), 4, "Z") @ Matrix.Rotation(math.radians(dreh[1]), 4, "Y") @ Matrix.Rotation(math.radians(dreh[0]), 4, "X"))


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


def schrift(text, ort, hoehe, m, seite=None):
    """Schablonenschrift, flach aufgelegt: auf die linke Seite (seite=1), die rechte (seite=-1), sonst von hinten lesbar auf die Oberseite"""
    k = bpy.data.curves.new("s", "FONT"); k.body = text; k.size = hoehe; k.align_x, k.align_y = "CENTER", "CENTER"; k.resolution_u = 1
    o = bpy.data.objects.new("s", k); bpy.context.collection.objects.link(o); bpy.context.view_layer.update(); me = bpy.data.meshes.new_from_object(o); bpy.data.objects.remove(o); bm = bmesh.new(); bm.from_mesh(me)
    bm.transform(Matrix.Translation(ort) @ (Matrix.Rotation(math.pi if seite > 0 else 0, 4, "Z") @ Matrix.Rotation(math.pi / 2, 4, "X") if seite else Matrix.Rotation(-math.pi / 2, 4, "Z")))
    n = bpy.data.meshes.new("s"); bm.to_mesh(n); bm.free(); n.materials.clear(); n.materials.append(m); o = bpy.data.objects.new("s", n); bpy.context.collection.objects.link(o); teile.append(o); n.shade_flat()


def um_ring(zahl, tu, start=0):
    """Ruft tu(Richtung nach außen, Winkel) für zahl gleich verteilte Stellen am Ring auf"""
    for i in range(zahl):
        w = math.radians(start + 360 * i / zahl); tu(Vector((0, math.cos(w), math.sin(w))), math.degrees(w))


def am_ring(d, r, x=0): return Vector(RING) + Vector((x, 0, 0)) + d * r


# ---- Die dreizehn Entwürfe
def doom():
    """Plump und grau wie aus dem Labor der UAC, mit Kühlrippen und roten Lampen"""
    g, d, r = stoff("grau", (0.30, 0.30, 0.31), fugen=7), stoff("dunkel", (0.09, 0.09, 0.10)), stoff("rot", (0.45, 0.05, 0.03))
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
    e, h, k = stoff("eisen", (0.17, 0.12, 0.085), (0.34, 0.25, 0.17), 0.4, 2.2), stoff("holz", (0.20, 0.10, 0.04), (0.30, 0.16, 0.07), 0.8, 2.5, zug=0.12), stoff("blech", (0.23, 0.19, 0.15), None, 0.4, 2.2)
    kasten((-8, 0, -2.5), (13, 4, 5), h, 0, 0.8, 0.8); kasten((3, 0, -1), (12, 6, 6), e, 0, 0.8, 0.8)
    for y in (-1, 1): kasten((3, 3.3 * y, -0.6), (9, 1, 3.6), k, 0, 1, 0.6); kasten((14, 2.9 * y, 0), (15, 1.2, 1.8), e, 0, 1, 0.7, (0, 0, 7 * y))
    kasten((2, 0, 2.6), (7, 2.2, 1.6), k, 0, 0.6); rohr((9, 0, 0), (16, 0, 0.8), 1.8, k, 1)
    ring(e, dick=1); um_ring(4, lambda v, w: rohr(am_ring(v, 5.6), am_ring(v, 9.4), 0.9, k, 0.05), 45); um_ring(8, lambda v, w: kasten(am_ring(v, 5.2, -1), (0.8, 1.1, 1.1), k, 0), 0)


def q2():
    """Militärisch: olivgrünes Gehäuse, Kabel, Patronenlager und gelbe Warnfarbe"""
    o, s, g, k = stoff("oliv", (0.15, 0.17, 0.09), (0.36, 0.38, 0.25), 0.5, fugen=5.5), stoff("stahl", (0.17, 0.18, 0.19), None, 0.6, zug=0.3), stoff("gelb", (0.55, 0.36, 0.03), flecken=0.6), stoff("kabel", (0.05, 0.05, 0.05))
    a = stoff("anzeige", (1, 0.25, 0.05), leucht=1); kasten((-4, 0, -2.6), (18, 6.4, 5), o, 0.6, 0.9, 0.9); kasten((-4, 0, 0.9), (16, 4.6, 2.4), o, 0, 0.9, 0.7); kasten((-6, 0, 2.6), (8, 3, 1.6), s, 0.3); kasten((-10.1, 0, 2.7), (0.4, 2, 0.7), a, 0)
    for i in range(4):
        for y in (-1, 1): kasten((-1.5 + 1.5 * i, 3.15 * y, -2.2), (0.7, 0.5, 2.8), k, 0)
    for y in (-1, 1): rohr((-11, 2.9 * y, 0.7), (4, 2.9 * y, 0.5), 0.8, s, seiten=6)
    kasten((5.4, 0, -1.6), (1.4, 6.9, 6.4), g, 0.1)
    rohr((6, 0, -0.8), (18, 0, 0.4), 2.3, s, seiten=12)
    for i in range(4): rohr((8 + 2.4 * i, 0, -0.6 + 0.24 * i), (9 + 2.4 * i, 0, -0.5 + 0.24 * i), 3.1, o, seiten=12)
    for y in (-1, 1): schlauch([(-3, 3.4 * y, 1), (6, 5 * y, 2.4), (15, 4.4 * y, 1), (23, 5 * y, 2)], 0.55, k); kasten((20, 3.4 * y, 0.6), (9, 1.4, 2.6), s, 0.2, dreh=(0, 0, 16 * y))
    ring(s, dick=0.9, seiten=16, breit=1.4); um_ring(4, lambda v, w: kasten(am_ring(v, 6), (2.8, 1.8, 1.8), g, 0.2, dreh=(w, 0, 0)), 0)


def q3():
    """Gotisch: schwarzes Eisen, Bronze, Dornen, ein rot glühender Kern"""
    e, b, r = stoff("schwarzeisen", (0.085, 0.08, 0.09), (0.36, 0.34, 0.33), 0.6, zug=0.35), stoff("bronze", (0.38, 0.19, 0.07), (0.72, 0.45, 0.20)), stoff("kern", (1, 0.22, 0.05), leucht=1)
    drehteil((-14, 0, -2.6), (10, 0, -0.6), [(0, 2.4), (0.1, 3.8), (0.55, 4.2), (0.7, 3), (1, 2.6)], e, 16)
    for x in (-10, -4, 2): rohr((x, 0, -2.2 + (x + 10) * 0.08), (x + 1.2, 0, -2.1 + (x + 10) * 0.08), 4.6, b, seiten=16)
    for i in range(4):
        for y in (-1, 1): kasten((-8.2 + 1.3 * i, 3.6 * y, 0.6), (0.5, 1.6, 1.8), r, 0.1, dreh=(-45 * y, 0, 0))
    kasten((6, 0, 1.6), (6, 2.6, 1.8), stoff("lack", (0.36, 0.03, 0.02), (0.7, 0.35, 0.25), 0.7), 0.4, 0.5)
    for i in range(3): schlauch([(-7 + 5 * i, 0, 1.6), (-8 + 5 * i, 0, 4), (-10 + 5 * i, 0, 5.8)], 0.95, b, 6, 0.1)
    rohr((10, 0, -0.5), (14, 0, 0), 1.7, r)
    for w in (90, 210, 330): a = math.radians(w); schlauch([(6, 2.6 * math.cos(a), 2.6 * math.sin(a) - 1), (14, 6.6 * math.cos(a), 6.6 * math.sin(a)), (24, 6 * math.cos(a), 1 + 6 * math.sin(a)), (29, 3.6 * math.cos(a), 1 + 3.6 * math.sin(a))], 1.2, e, 8, 0.15)
    ring(b, dick=0.8, breit=1.3, welle=0.18, zahl=12)


def ut():
    """Klobiger Industriestahl mit grünem Kristall im Magazin"""
    s, b, k, o = stoff("graublau", (0.19, 0.22, 0.27), None, 0.55, fugen=6), stoff("blau", (0.06, 0.11, 0.26), (0.30, 0.36, 0.48), 0.5, zug=0.4), stoff("kristall", (0.15, 0.85, 0.45), leucht=0.9), stoff("orange", (0.62, 0.24, 0.03))
    kasten((-3, 0, -1.6), (20, 7, 7.4), s, 1, 0.85, 0.8); kasten((-5, 0, 2.6), (12, 4.4, 3), b, 0.7, 0.7); kasten((8.6, 0, -0.6), (4, 8, 8), b, 1.2)
    z, w_ = stoff("schwarz", (0.03, 0.03, 0.035)), stoff("weiss", (0.55, 0.56, 0.58), flecken=0.1)
    for i in range(5): kasten((-9.4 + 1.5 * i, 0, 3.75), (0.7, 3.2, 0.9), z, 0)   # Lüftung
    for i in range(4): kasten((8.6, 4 * (1 if i % 2 else -1), 1.6 if i < 2 else -2.8), (3, 0.5, 1), o, 0.1)
    kasten((-12.6, 0, -1.4), (2.4, 6, 6), z, 0.6); schrift("07", (2.6, 0, 3.4), 2.4, w_)
    for i in range(3): kasten((-6 + 3.4 * i, 4, -1), (1.7, 1.4, 3.6), k, 0.5, dreh=(0, 18, 0)); kasten((-6 + 3.4 * i, -4, -1), (1.7, 1.4, 3.6), k, 0.5, dreh=(0, 18, 0))
    rohr((10, 0, -0.2), (17, 0, 0.6), 2.4, s, 1.7, 8)
    for w in (0, 90, 180, 270): a = math.radians(w); kasten((17, 5 * math.cos(a), 1 + 5 * math.sin(a)), (15, 1.8, 1.8), s, 0.4, 0.7, 0.7)
    ring(b, dick=1.1, seiten=6, breit=1.3, r=5.7); um_ring(6, lambda v, w: kasten(am_ring(v, 6.2), (1.6, 1.2, 2), o, 0.2, dreh=(w, 0, 0)), 30)


def u4():
    """Schweres Feldgerät: abgewetztes Olivgrau mit Schablonenschrift, Kolben, Tragegriff, rote Bänder und offene Kabel"""
    o, s, d = stoff("olivgrau", (0.155, 0.155, 0.115), (0.42, 0.41, 0.35), 0.8, 0.9, fugen=6.5), stoff("stahl", (0.27, 0.265, 0.25), (0.62, 0.60, 0.56), 0.8, 1.6, zug=0.2), stoff("gummi", (0.045, 0.045, 0.048), (0.14, 0.14, 0.14))
    r, k, w_, l = stoff("rot", (0.42, 0.035, 0.025), (0.62, 0.22, 0.16), 0.7), stoff("kabel", (0.55, 0.13, 0.03)), stoff("schrift", (0.62, 0.60, 0.52), (0.62, 0.60, 0.52), 0.1), stoff("licht", (0.35, 1, 0.3), leucht=0.9)
    kasten((-4, 0, -1.6), (17, 7.6, 7), o, 1.1, 0.95, 0.92); kasten((-13.4, 0, -2.4), (3, 5.6, 5), d, 0.8); kasten((-3, 0, 2.2), (12, 4.6, 1.8), s, 0.5, 0.8)
    kasten((6.4, 0, -0.6), (4.4, 8.8, 8.4), s, 1.2); kasten((9.2, 0, -0.4), (1.3, 9, 8.6), r, 0.9); drehteil((9, 0, -0.2), (18, 0, 0.6), [(0, 3.4), (0.45, 3.4), (0.5, 2.6), (0.9, 2.4), (1, 1.6)], o, 16)
    for x in (11, 12.3): rohr((x, 0, 0), (x + 0.6, 0, 0.05), 3.7, d, seiten=16)
    schlauch([(-3.4, 0, 2.6), (-2.8, 0, 4.3), (0.6, 0, 4.7), (4, 0, 4.5), (5.4, 0, 3)], 0.5, d, 8)   # Tragegriff
    rohr((-6.5, 4.4, -2.6), (2.5, 4.4, -2.2), 1.7, s, seiten=14); rohr((-5, 4.4, -2.55), (-3.4, 4.4, -2.45), 1.95, r, seiten=14); rohr((-1.8, 4.4, -2.4), (0.4, 4.4, -2.3), 1.95, l, seiten=14)   # Druckflasche mit Schauglas
    for i in range(3): schlauch([(3, 3.7, 1.4 - 0.9 * i), (6, 5.6 + 0.3 * i, 2 - 0.9 * i), (10, 5.2, 1.6 - 0.8 * i), (13, 3, 1 - 0.6 * i)], 0.38, k, 6)
    for w in (90, 210, 330): a = math.radians(w); c, z = math.cos(a), math.sin(a); rohr((8, 4.2 * c, 4.2 * z), (17, 5.6 * c, 0.6 + 5.6 * z), 1.25, d, seiten=12); rohr((15, 5.3 * c, 0.5 + 5.3 * z), (24, 5.9 * c, 1 + 5.9 * z), 0.75, s, seiten=12)
    ring(s, r=5.6, dick=1.15, seiten=30, breit=1.5); um_ring(3, lambda v, w: kasten(am_ring(v, 6), (4.4, 2.6, 3.4), o, 0.5, dreh=(w, 0, 0)), 90); um_ring(3, lambda v, w: kasten(am_ring(v, 6), (3.8, 2, 2), r, 0.4, dreh=(w, 0, 0)), 30)
    schrift("QV-10", (-4, 3.84, 0.4), 2.7, w_, 1)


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
    h, s, k, p, m = stoff("nussbaum", (0.23, 0.105, 0.04), (0.40, 0.21, 0.09), 0.9, 2, zug=0.1), stoff("bruniert", (0.075, 0.08, 0.09), (0.30, 0.31, 0.33), 0.5, fugen=6), stoff("kupfer", (0.50, 0.20, 0.08), (0.85, 0.45, 0.24), 0.3), stoff("porzellan", (0.60, 0.57, 0.48), None, 0.2), stoff("messing", (0.48, 0.34, 0.10))
    kasten((-10, 0, -3.6), (13, 3, 5.4), h, 0.9, 1, 0.65, (0, -8, 0)); kasten((0, 0, -1), (13, 3.6, 4.2), s, 0.4); kasten((5, 0, -3), (10, 3, 2.4), h, 0.7)
    rohr((-3, 0, 2), (4, 0, 2), 1.5, m); rohr((4, 0, 0), (20, 0, 0.8), 1.1, s)
    for i in range(7): rohr((7 + 1.35 * i, 0, 0.1 + 0.07 * i), (8 + 1.35 * i, 0, 0.17 + 0.07 * i), 2.5, k, seiten=14)
    schlauch([(1, 0, 3.4), (6, 0, 5.2), (14, 0, 6.8), (23, 0, 6.6)], 0.45, k)
    for y in (-1, 1): schlauch([(3, 1.8 * y, 0), (12, 4.6 * y, 0), (23, 5.4 * y, 1)], 0.6, s)
    ring(k, dick=0.75, welle=0.22, zahl=30, seiten=60)
    um_ring(4, lambda v, w: [rohr(am_ring(v, 5.8 + 0.9 * i), am_ring(v, 6.4 + 0.9 * i), 1.3 - 0.25 * i, p, seiten=10) for i in range(3)], 45)


def ef():
    """Sternenflotte: fast schwarzes Gehäuse unter silbernen Schalen, LCARS-Tafel zum Schützen hin, der Ring sitzt zwischen zwei Warpgondeln"""
    d, s, g = stoff("schwarz", (0.05, 0.052, 0.06), (0.20, 0.21, 0.23), 0.2), stoff("silber", (0.33, 0.34, 0.36), (0.74, 0.76, 0.80), 0.3, 0.8, fugen=7.5, zug=0.4), stoff("grau", (0.13, 0.135, 0.15), (0.34, 0.35, 0.38), 0.3)
    b, r = stoff("warpblau", (0.16, 0.42, 1), leucht=1), stoff("kollektor", (1, 0.13, 0.04), leucht=1)
    farben = [stoff(f"lcars{i}", c, leucht=0.95) for i, c in enumerate(((1, 0.52, 0.12), (0.72, 0.50, 0.86), (0.45, 0.58, 1), (0.95, 0.70, 0.42), (0.78, 0.20, 0.14)))]
    kasten((-3, 0, -2), (22, 5.6, 5), d, 1.1, 0.8, 0.8); kasten((-14, 0, -2.6), (4, 4.4, 6), d, 1, dreh=(0, 14, 0)); kasten((2, 0, 1.2), (14, 4.8, 2), s, 0.8, 0.6, 0.6); kasten((-2, 0, -5), (8, 2.6, 2.4), g, 0.7)
    for y in (-1, 1): kasten((-4, 2.7 * y, -0.7), (15, 1, 1.9), s, 0.4, 0.7, 0.6); kasten((-3, 2.95 * y, -2.7), (10, 0.5, 0.5), b, 0.1)
    for i in range(5): kasten((5.4 + 1.5 * i, 0, 1.9 - 0.12 * i), (0.7, 3.4 - 0.22 * i, 1.6), d, 0.2)   # Kühlrippen
    # LCARS-Tafel, hinten tiefer als vorn, damit sie im Blick liegt
    lage = Matrix.Translation((-0.6, 0, 3)) @ Matrix.Rotation(math.radians(-22), 4, "Y")
    feld = lambda x, y, l, q, m, z=0.36, h=0.1: kasten(lage @ Vector((x, y, z)), (l, q, h), m, 0.03, dreh=(0, -22, 0))
    feld(0, 0, 7, 4.4, s, 0, 0.6); feld(0, 0, 6.4, 3.9, d, 0.24, 0.24)
    feld(2.7, 0.2, 0.5, 3.1, farben[0]); feld(1.8, 1.5, 1.4, 0.5, farben[0])   # der Winkel oben links
    for x, l, f in ((0.4, 1.1, 1), (-0.8, 1, 3), (-2.2, 1.5, 0)): feld(x, 1.5, l, 0.5, farben[f])
    for i, (a, b2, f, g2) in enumerate(((0.9, 1.2, 2, 3), (1.5, 0.4, 3, 4), (0.5, 1.7, 1, 2), (1.1, 0.8, 2, 0), (1.8, 0.3, 1, 3), (0.7, 1.2, 0, 2))):   # Zeilen aus je zwei Balken
        x = 2 - 0.8 * i; feld(x, 0.95 - a / 2, 0.34, a, farben[f]); feld(x, 0.75 - a - b2 / 2, 0.34, b2, farben[g2])
    # Gondeln: vorn die roten Kollektoren, außen und oben das blaue Gitter
    for y in (-1, 1):
        drehteil((6, 7.3 * y, 1), (25, 7.3 * y, 1), [(0, 0.5), (0.1, 1.15), (0.3, 1.5), (0.9, 1.75), (1, 1.6)], s, 16); drehteil((24.8, 7.3 * y, 1), (27, 7.3 * y, 1), [(0, 1.5), (0.45, 1.35), (0.8, 0.85), (1, 0.2)], r, 16)
        kasten((16, 7.3 * y, 2.55), (11, 0.9, 0.5), b, 0.1, 1.2); kasten((16, 8.75 * y, 1), (11, 0.5, 0.9), b, 0.1, 1.2)
        for i in range(5): kasten((11.8 + 2.1 * i, 7.3 * y, 2.6), (0.3, 1.2, 0.62), d, 0); kasten((11.8 + 2.1 * i, 8.8 * y, 1), (0.3, 0.62, 1.2), d, 0)
        kasten((7.6, 4.4 * y, -0.2), (6.5, 6, 0.9), g, 0.3, 0.8, 0.8, (0, 0, 28 * y)); kasten((23.6, 6 * y, 1), (2.6, 1.6, 2), g, 0.4)
    drehteil((11, 0, -0.6), (14.6, 0, 0), [(0, 1.4), (0.5, 1.8), (1, 2.6)], g, 20); rohr((14, 0, -0.1), (15.2, 0, 0), 1.2, b, 0.7)   # Deflektor
    ring(d, dick=0.95, seiten=36, breit=1.5); ring(s, r=5.9, dick=0.5, seiten=36, breit=1.6); um_ring(8, lambda v, w: kasten(am_ring(v, 5.3), (3, 1.5, 0.8), s, 0.2, dreh=(w, 0, 0)), 22.5)


def blood():
    """Aus dem Beinhaus: Schaft aus Sargholz, schwarzes Eisen, der Ring sitzt in Rippen und trägt Dornen"""
    h, e, b, r = stoff("sargholz", (0.16, 0.065, 0.035), (0.30, 0.14, 0.08), 0.8, 2.4, zug=0.12), stoff("eisen", (0.10, 0.095, 0.10), (0.30, 0.28, 0.28), 0.5, 2), stoff("knochen", (0.56, 0.48, 0.32), (0.80, 0.73, 0.55), 0.5, 2.2), stoff("blut", (0.42, 0.01, 0.015), leucht=1)
    kasten((-9, 0, -3), (13, 5, 5.5), h, 0.8, 0.9, 0.8); kasten((2, 0, -1), (12, 6, 6), e, 0.5, 0.8, 0.8); rohr((7, 0, -0.6), (16, 0, 0.6), 2.2, e, 1.4, 12)
    for x in (-4, 0, 4): rohr((x, 0, -1.2), (x + 1.1, 0, -1.1), 3.9, e, seiten=12)
    for y in (-1, 1): kasten((-8, 2.6 * y, -2.4), (9, 0.6, 1), e, 0.2); rohr((-3, 3 * y, 1.4), (5, 3 * y, 1.4), 0.7, r, seiten=8)
    for i in range(5): kasten((-2 + 2.1 * i, 0, 2.7 - 0.15 * i), (1.3, 2.6 - 0.2 * i, 1.8), b, 0.5)   # Wirbel
    for w in (30, 90, 150, 210, 330): a = math.radians(w); schlauch([(11, 1.6 * math.cos(a), 1.6 * math.sin(a)), (16, 6.4 * math.cos(a), 1 + 6.4 * math.sin(a)), (21, 7.4 * math.cos(a), 1 + 7.4 * math.sin(a)), (24.5, 5.4 * math.cos(a), 1 + 5.4 * math.sin(a))], 0.95, b, ende=0.45)
    ring(e, dick=0.95); um_ring(8, lambda v, w: rohr(am_ring(v, 5.6), am_ring(v, 8.6), 0.7, e, 0.05, 8), 22.5)


def hl():
    """Black Mesa: Prototyp aus dem Labor, orange wie der Schutzanzug, mit Spulen, Schläuchen und offener Elektronik"""
    o, g, d, k, m = stoff("orange", (0.62, 0.23, 0.03), (0.86, 0.50, 0.20), 0.45, fugen=7), stoff("grau", (0.24, 0.25, 0.25), (0.48, 0.50, 0.50), 0.4), stoff("gummi", (0.045, 0.045, 0.05)), stoff("kupfer", (0.50, 0.21, 0.08), (0.85, 0.46, 0.24), 0.3), stoff("gelb", (0.62, 0.45, 0.05), flecken=0.5)
    a, p = stoff("anzeige", (1, 0.62, 0.08), leucht=1), stoff("platine", (0.05, 0.16, 0.08), None, 0.5)
    kasten((-5, 0, -2.6), (17, 6, 5), g, 0.7, 0.9, 0.85); kasten((-7, 0, 1), (11, 5, 2.6), o, 0.7, 0.8, 0.7); kasten((-12.6, 0, 1.2), (0.4, 3, 1.4), a, 0.05); kasten((2.4, 0, 0.6), (6, 4, 0.6), p, 0.05)
    for i in range(4): kasten((0.4 + 1.3 * i, 0.9 * (-1) ** i, 1.2), (0.8, 1.2, 0.8), d, 0.1)
    rohr((5, 0, -0.8), (18, 0, 0.4), 1.7, d, seiten=12)
    for i in range(5): rohr((6.4 + 2 * i, 0, -0.6 + 0.18 * i), (7.7 + 2 * i, 0, -0.5 + 0.18 * i), 2.8, k, seiten=16)
    for y in (-1, 1):
        rohr((-11, 3.7 * y, -1.4), (0, 3.7 * y, -1.4), 1.25, m, seiten=12); schlauch([(0, 3.7 * y, -1.4), (6, 5.4 * y, -0.6), (14, 5.2 * y, 1.6), (22.5, 5.4 * y, 1.2)], 0.6, d); kasten((19.5, 3.2 * y, 0.6), (9, 1.3, 2.2), o, 0.4, dreh=(0, 0, 17 * y))
    ring(g, dick=0.85, seiten=32, breit=1.3); um_ring(6, lambda v, w: kasten(am_ring(v, 5.7), (3, 2.2, 1.7), o, 0.3, dreh=(w - 90, 0, 0)), 30); um_ring(6, lambda v, w: rohr(am_ring(v, 5.2, -1.2), am_ring(v, 5.2, 1.2), 1.05, k, seiten=10), 0)


def u1():
    """Fremdes Fundstück: angelaufene Bronze mit Rippen, blaue Kristalle in Fassungen, vorn halten Klauen den Ring"""
    b, d, k, g = stoff("bronze", (0.30, 0.20, 0.09), (0.66, 0.50, 0.27), 0.6, zug=0.4), stoff("panzer", (0.10, 0.12, 0.13), (0.30, 0.34, 0.35), 0.6), stoff("kristall", (0.12, 0.38, 1), leucht=0.9), stoff("gruenspan", (0.10, 0.24, 0.19), (0.26, 0.42, 0.34), 0.8)
    drehteil((-14, 0, -1.6), (12, 0, -0.4), [(0, 1.6), (0.06, 3.2), (0.3, 4), (0.62, 3.2), (0.86, 2.6), (1, 1.6)], d, 14)
    for i in range(6): x = -10.6 + 3 * i; rohr((x, 0, -1.4 + 0.12 * i), (x + 1, 0, -1.35 + 0.12 * i), 4.5 - 0.26 * i, b, seiten=14)   # Rippen
    for x in (-7.6, -1.6, 4.4): drehteil((x, 0, 1.6), (x, 0, 5.4), [(0, 1.5), (0.55, 1.2), (1, 0.1)], k, 6); ring(b, r=1.5, dick=0.4, mitte=(x + 0.1, 0, 2.6), seiten=12, quer=6)
    for y in (-1, 1): schlauch([(-12, 2.4 * y, -1), (-4, 4.8 * y, 0.6), (5, 4.2 * y, 0.8), (12, 2 * y, 0)], 0.7, g)
    rohr((11, 0, -0.4), (17, 0, 0.6), 1.5, d, 1, 12)
    for w in (45, 135, 225, 315): a = math.radians(w); schlauch([(9, 1.8 * math.cos(a), 1.8 * math.sin(a)), (15, 6.8 * math.cos(a), 1 + 6.8 * math.sin(a)), (21, 7.6 * math.cos(a), 1 + 7.6 * math.sin(a)), (25.5, 5.6 * math.cos(a), 1 + 5.6 * math.sin(a))], 1.1, b, ende=0.35)
    ring(d, dick=0.9, breit=1.2); um_ring(4, lambda v, w: drehteil(am_ring(v, 5.6), am_ring(v, 8), [(0, 1), (0.5, 0.85), (1, 0.1)], k, 6), 0)


def b2():
    """Aus den Waffenkammern der Cabal: schwarzes Metall, ein Tank mit Napalm, Teslaspulen, der Ring sitzt in einer Zange mit roten Rohren"""
    s, g, r, c, n = stoff("schwarz", (0.07, 0.07, 0.085), (0.26, 0.26, 0.30), 0.5, zug=0.3), stoff("stahl", (0.24, 0.25, 0.28), (0.55, 0.56, 0.60), 0.4), stoff("rot", (0.42, 0.03, 0.03), (0.70, 0.16, 0.10), 0.6), stoff("kupfer", (0.46, 0.20, 0.08), (0.82, 0.46, 0.24), 0.3), stoff("napalm", (1, 0.36, 0.04), leucht=0.95)
    kasten((-3, 0, -2.4), (20, 5.4, 4.6), s, 0.7, 0.9, 0.8); kasten((-2, 0, 0.8), (14, 3.6, 2.2), g, 0.4, 0.9, 0.7)
    drehteil((-9, 0, 4), (3, 0, 4), [(0, 0.8), (0.08, 2.2), (0.9, 2.2), (1, 0.8)], r, 16); rohr((-6.4, 0, 4), (-4.6, 0, 4), 2.45, n, seiten=16); rohr((-1.6, 0, 4), (0.2, 0, 4), 2.45, n, seiten=16)
    rohr((6, 0, -0.6), (18, 0, 0.4), 1.6, s, 1.2, 12)
    for i in range(6): rohr((7 + 1.7 * i, 0, -0.5 + 0.14 * i), (7.8 + 1.7 * i, 0, -0.43 + 0.14 * i), 2.7, c, seiten=16)
    for y in (-1, 1):
        schlauch([(2, 1.8 * y, 4), (7, 4.2 * y, 3.6), (13, 4.4 * y, 2.4), (19, 5.4 * y, 1.4)], 0.55, r); kasten((-3, 3.1 * y, -2), (13, 0.6, 1.4), r, 0.2); kasten((19.5, 4.4 * y, 0.8), (8, 1.5, 2.6), s, 0.4, dreh=(0, 0, 14 * y))
    ring(g, dick=0.9, breit=1.3); um_ring(6, lambda v, w: kasten(am_ring(v, 5.8), (2.8, 2, 1.8), s, 0.3, dreh=(w - 90, 0, 0)), 0); um_ring(6, lambda v, w: rohr(am_ring(v, 5.4, -1.1), am_ring(v, 5.4, 1.1), 0.9, n, seiten=10), 30)


def av():
    """Vom Jäger: gewachsen wirkende Bronze mit Rippen, ein Stachel über dem Lauf, der Ring sitzt in drei Klauen, grünes Plasma glimmt dazwischen"""
    b, k, h, p = stoff("bronze", (0.17, 0.13, 0.08), (0.52, 0.42, 0.26), 0.5, zug=0.4), stoff("dunkel", (0.06, 0.06, 0.055), (0.22, 0.21, 0.18), 0.4), stoff("horn", (0.34, 0.28, 0.18), (0.66, 0.58, 0.42), 0.5), stoff("plasma", (0.35, 1, 0.45), leucht=0.95)
    drehteil((-13, 0, -1.6), (19, 0, 0), [(0, 1.2), (0.12, 3.6), (0.45, 4.4), (0.8, 2.6), (1, 1.4)], b, 12); rohr((-9, 0, 2.2), (6, 0, 2.6), 1.1, p, seiten=10)
    for i in range(7): rohr((-10 + 2.6 * i, 0, -1.4 + 0.12 * i), (-9.1 + 2.6 * i, 0, -1.36 + 0.12 * i), (3.9, 4.6, 5, 5, 4.7, 4.2, 3.5)[i], k, seiten=12)
    schlauch([(-8, 0, 3.4), (0, 0, 6.2), (9, 0, 6.6), (18, 0, 5.2)], 0.9, h, ende=0.2)
    for w in (90, 210, 330): a = math.radians(w); schlauch([(8, 2.2 * math.cos(a), 2.2 * math.sin(a)), (15, 7.2 * math.cos(a), 1 + 7.2 * math.sin(a)), (21, 8.2 * math.cos(a), 1 + 8.2 * math.sin(a)), (27, 5.2 * math.cos(a), 1 + 5.2 * math.sin(a))], 1.15, h, ende=0.25)
    ring(b, dick=0.95, breit=1.2); um_ring(6, lambda v, w: rohr(am_ring(v, 5.5, -1.1), am_ring(v, 5.5, 1.1), 0.8, p, seiten=10), 30)


def si():
    """Von der HardCorps: gebürsteter Stahl mit dunkelroten Schalen wie an Magnum und Quantum Destabilizer, ein Zielrohr obenauf, blaue Zellen, der Ring sitzt in vier roten Backen"""
    s, r, d, z = stoff("stahl", (0.30, 0.32, 0.36), (0.68, 0.71, 0.76), 0.35, zug=0.4), stoff("rot", (0.32, 0.03, 0.04), (0.62, 0.10, 0.11), 0.45), stoff("schwarz", (0.06, 0.06, 0.07), (0.22, 0.22, 0.25), 0.4), stoff("zelle", (0.25, 0.5, 1), leucht=0.95)
    kasten((-3, 0, -1.8), (20, 4.6, 5), s, 0.6, 0.9, 0.85); kasten((-8, 0, 1.4), (8, 5.4, 2.6), r, 0.5, 0.9, 0.8); rohr((6, 0, -0.4), (18, 0, 0.6), 1.8, d, 1.4, 14)
    rohr((-9, 0, 4.6), (5, 0, 4.6), 1.3, d, seiten=16); rohr((5, 0, 4.6), (7.4, 0, 4.6), 1.8, s, seiten=16); rohr((7.4, 0, 4.6), (7.6, 0, 4.6), 1.3, z, seiten=16)
    for x in (-6, 2): kasten((x, 0, 3.1), (1.4, 1.2, 2.2), s, 0.2)
    for y in (-1, 1):
        kasten((8, 2.7 * y, -0.4), (9, 0.8, 3), r, 0.25); schlauch([(4, 2.2 * y, -2.6), (10, 4.4 * y, -3), (17, 5.2 * y, -1.4), (21, 5.6 * y, 0.4)], 0.5, d)
        for i in range(4): kasten((-9 + 2.8 * i, 2.4 * y, -1.6), (1.6, 0.7, 1.8), z, 0.15)
    ring(s, dick=0.95, breit=1.3); um_ring(4, lambda v, w: kasten(am_ring(v, 6), (3.4, 3, 2), r, 0.35, dreh=(w - 90, 0, 0)), 45); um_ring(4, lambda v, w: rohr(am_ring(v, 5.5, -1.2), am_ring(v, 5.5, 1.2), 0.9, z, seiten=10), 0)


def dx():
    """Aus dem Labor von MJ12: mattes Anthrazit mit Messingkanten wie in den Menüs des Spiels, eckige Kästen, ein blauer Bildschirm obenauf, der Ring sitzt in drei kantigen Backen"""
    s, m, d, z = stoff("anthrazit", (0.13, 0.135, 0.15), (0.40, 0.41, 0.43), 0.35, zug=0.6), stoff("messing", (0.36, 0.29, 0.14), (0.66, 0.56, 0.32), 0.3), stoff("schwarz", (0.04, 0.045, 0.05), (0.18, 0.18, 0.2), 0.3), stoff("bild", (0.15, 0.45, 1), leucht=0.95)
    kasten((-3, 0, -1.6), (21, 5, 5.4), s, 0.5, 0.95, 0.8); kasten((-10, 0, 1.6), (9, 5.6, 2.8), d, 0.4, 0.9, 0.85); kasten((6, 0, 0.6), (17, 3, 3), d, 0.4); kasten((-2, 0, -4.4), (12, 3.4, 1.2), m, 0.25)
    kasten((-4, 0, 3.6), (7, 4.6, 1.6), s, 0.3); kasten((-4, 0, 4.5), (5.4, 3.4, 0.3), z, 0.05); kasten((3, 0, 3), (6, 1.4, 1.6), m, 0.25)
    for y in (-1, 1):
        kasten((9, 2.6 * y, 0.6), (11, 0.7, 3.4), s, 0.2); kasten((-4, 2.7 * y, -0.2), (15, 0.5, 0.7), m, 0.1); schlauch([(5, 2.2 * y, -2.8), (11, 4.2 * y, -3), (17, 5 * y, -1.2), (21, 5.6 * y, 0.6)], 0.45, d)
        for i in range(3): kasten((-10 + 3 * i, 2.75 * y, 1.7), (1.8, 0.4, 1), z if i == 2 else m, 0.1)
    ring(s, dick=0.95, breit=1.3); um_ring(3, lambda v, w: kasten(am_ring(v, 6.1), (4, 4.2, 2), s, 0.3, dreh=(w - 90, 0, 0)), 90); um_ring(3, lambda v, w: kasten(am_ring(v, 7.2), (2.6, 2.4, 0.6), m, 0.1, dreh=(w - 90, 0, 0)), 90); um_ring(3, lambda v, w: rohr(am_ring(v, 5.5, -1.2), am_ring(v, 5.5, 1.2), 0.9, z, seiten=8), 30)


# ---- Instagib: ein Impulsgewehr, in jeder Ära aus deren Werkstoffen. Alle teilen den Umriss und die Leuchtanzeige bei ANZEIGE, auf der cg_era.c das Nachladen zeigt
ANZEIGE = (-0.55, 0, 6.3)
b_ = lambda *p: [((x - 390) * 0.0517, (230 - y) * 0.0517) for x, y in p]   # Punkte in einer Seitenansicht von 890 Bildpunkten Länge, der Griff liegt bei 390, 230


def platte(punkte, breite, m, ecke=0.22, y=0):
    """Ein Umriss aus der Seitenansicht (x, z), quer zur Waffe auf die Breite gezogen"""
    bm = bmesh.new(); f = bm.faces.new([bm.verts.new((x, y - breite / 2, z)) for x, z in punkte]); r = bmesh.ops.extrude_face_region(bm, geom=[f])
    for v in r["geom"]:
        if isinstance(v, bmesh.types.BMVert): v.co.y += breite
    return fertig(bm, m, ecke, False)


def impuls(s, d, g, r, l, z=None, text="QV", ohne=(), breit=1, rippen=9, gr=2.2):
    """s: Schale, d: dunkles Metall, g: Griff und Pumpe, r: Band und Zeichen, l: Anzeige, z: Schrauben. ohne: Teile, die eine Ära selbst baut"""
    z = z or d; w = 4.6 * breit; q = lambda x, y: b_((x, y))[0]
    if "haube" not in ohne:
        platte(b_((368, 192), (368, 132), (405, 97), (450, 88), (560, 95), (868, 103), (868, 124), (506, 124), (482, 150), (482, 192)), w - 0.4, s, 0.35)
        kasten((15.5, 0, 6.75), (17, 1.3, 0.5), d, 0.1)   # Schiene obenauf
    kasten((14.6, 0, 3), (20.4, w - 0.7, 2.5), s, 0.3)   # Laufmantel, darüber bleibt der Schlitz offen
    for i in range(5):
        for y in (-1, 1): kasten((17.6 + 1.5 * i, (w / 2 - 0.35) * y, 3.5), (0.8, 0.2, 0.7), d, 0, dreh=(0, 25, 0))
    kasten((23.4, 0, 1.9), (7.4, w + 0.1, 1.5), d, 0.15)
    for i in range(3): kasten((23.4, 0, 1.45 + 0.45 * i), (7.5, w + 0.35, 0.16), d, 0)
    if "kopf" not in ohne:
        platte(b_((868, 100), (935, 100), (948, 118), (948, 235), (930, 282), (880, 282), (868, 262)), w + 0.4, s, 0.4); platte(b_((893, 97), (923, 97), (923, 285), (893, 285)), w + 0.65, r, 0.15)
    rohr((28, 0, 3.2), (30.2, 0, 3.2), 1.05, d, seiten=12); rohr((30.1, 0, 3.2), (30.3, 0, 3.2), 0.6, l, seiten=12); rohr((28, 0, -1), (29.6, 0, -1), 1.35, d, seiten=12)
    platte(b_((290, 142), (368, 136), (508, 150), (508, 236), (440, 236), (375, 224), (290, 200)), w, s, 0.4)
    for y in (-1, 1):   # Anzeige, Gitter und Schrauben auf beiden Seiten
        kasten((9.2, (w / 2) * y, 1.15), (3.4, 0.5, 1.5), d, 0.1)
        for i in range(3): kasten((8.3 + 0.75 * i, (w / 2 + 0.25) * y, 1.15), (0.55, 0.15, 0.95), l, 0)
        for i in range(4): kasten((12 + 0.55 * i, (w / 2 - 0.1) * y, 1.1), (0.25, 0.4, 1.5), d, 0)
        for x, h in ((437, 126), (318, 187), (395, 205), (470, 205)): a = q(x, h); rohr((a[0], (w / 2 - 0.3) * y, a[1]), (a[0], (w / 2 + 0.2) * y, a[1]), 0.5, z, seiten=8)
    for x, h in ((910, 128), (910, 250)): a = q(x, h); rohr((a[0], -w / 2 - 0.6, a[1]), (a[0], w / 2 + 0.6, a[1]), 0.5, z, seiten=8)
    if "kolben" not in ohne:
        rohr((-9, 0, 3.3), (-4.5, 0, 3.3), 1.75, s); rohr((-7.6, 0, 3.3), (-6.9, 0, 3.3), 1.95, z)
        platte(b_((68, 138), (232, 138), (232, 198), (132, 200), (120, 300), (70, 300)), 2.9, s, 0.35); platte(b_((57, 142), (70, 136), (72, 302), (62, 296)), 3.1, g, 0.1)
        for y in (-1, 1): kasten((-11.5, 1.45 * y, 3.2), (6, 0.3, 0.5), d, 0); kasten((-15.1, 1.45 * y, -0.6), (1, 0.3, 3), d, 0)
    if "griff" not in ohne:
        platte(b_((372, 222), (437, 232), (430, 258), (418, 268), (420, 290), (405, 300), (403, 322), (388, 332), (384, 362), (346, 362), (315, 328)), gr, g, 0.25)
        if "buegel" not in ohne: platte(b_((380, 348), (442, 394), (432, 413), (402, 411), (346, 364)), 1.5, s, 0.15)
        for i in range(5): a = q(338 + 11 * i, 330 - 20 * i); kasten((a[0] + 0.3, 0, a[1]), (2.4, gr + 0.25, 0.22), d, 0, dreh=(0, -28, 0))
    schlauch([(2.6, 0, 0), (2.5, 0, -2), (5, 0, -2.2), (6, 0, -0.5)], 0.28, d, 6); kasten((3.6, 0, -0.9), (0.4, 0.6, 1.5), d, 0, dreh=(0, 15, 0))
    if "magazin" not in ohne:
        platte(b_((508, 194), (665, 194), (660, 262), (622, 276), (522, 412), (432, 410), (516, 290)), 3.1, s, 0.3); platte(b_((470, 372), (540, 372), (516, 403), (444, 403)), 3.35, d, 0.1)
        for y in (-1, 1): kasten((6.3, 1.6 * y, -3.1), (1.8, 0.3, 0.9), d, 0.05, dreh=(0, -50, 0))
        if text: schrift(text, (7.4, 1.58, -4.6), 2.5, r, 1); schrift(text, (7.4, -1.58, -4.6), 2.5, r, -1)
    if "pumpe" not in ohne:
        kasten((15.1, 0, -1), (1.6, 3.4, 3.2), s, 0.3); p = [(0, 1.1)]
        for i in range(rippen): p += [((i + 0.15) / rippen, 1.15), ((i + 0.3) / rippen, 1.6), ((i + 0.75) / rippen, 1.6), ((i + 0.9) / rippen, 1.15)]
        drehteil((15.8, 0, -1), (25, 0, -1), p + [(1, 1.1)], g, 14)
    if "schlauch" not in ohne: schlauch([(4.6, w / 2 - 0.3, 5), (9, w / 2 + 0.5, 4.1), (15.5, w / 2 + 0.5, 4), (21, w / 2 + 0.8, 1.9), (26.4, w / 2 + 0.4, -0.5)], 0.42, d, 7)
    anzeige(d)


def kurz(x):
    """Die Gewehre entstehen in der Länge des Vorbilds (47 Einheiten). Im Spiel wirken sie so zu lang, also rücken Kolben und Lauf auf die Hälfte zusammen. Griff, Anzeige und Mündungskopf behalten ihre Maße"""
    for (a, b), (c, d) in zip(KURZ, KURZ[1:]):
        if x <= c or c == KURZ[-1][0]: return b + (x - a) * (d - b) / (c - a)


KURZ = ((-17, -9.5), (-2, -2), (9, 9), (25, 17), (30.3, 22.3))


def kuerze():
    for o in teile:
        m = o.matrix_world.copy(); r = m.inverted()
        for v in o.data.vertices: w = m @ v.co; w.x = kurz(w.x); v.co = r @ w


def anzeige(m):
    """Dunkles Fenster auf der hinteren Schräge, zum Schützen hin. Die Bilder von Doom, Duke und Blood malen den Balken selbst (male)"""
    kasten((-0.3, 0, 6.05), (2.1, 3.6, 0.5), m, 0.1, dreh=(0, -43, 0)); kasten((-0.42, 0, 6.18), (1.1, 3, 0.4), stoff("fenster", (0.07, 0.012, 0.01), leucht=1), 0, dreh=(0, -43, 0))


def i_balken():
    """Vier Felder, der Ursprung liegt am linken Ende: cg_era.c staucht sie quer, so weit ist nachgeladen"""
    for i in range(4): kasten((ANZEIGE[0], -0.35 - 0.7 * i, ANZEIGE[2]), (0.85, 0.58, 0.2), stoff("balken", (1, 0.12, 0.06), leucht=1), 0, dreh=(0, -43, 0))


def i_blitz():
    """Mündungsfeuer: gekreuzte Zungen um die Laufrichtung"""
    f, h = stoff("feuer1", (0.9, 0.36, 0.06), leucht=1), stoff("feuer2", (1, 0.85, 0.45), leucht=1); drehteil((0, 0, 0), (9, 0, 0), [(0, 0.6), (0.25, 1.7), (1, 0.05)], h, 6)
    for i in range(5): a = 2 * math.pi * i / 5; drehteil((0, 0, 0), (2.5, 5.5 * math.cos(a), 5.5 * math.sin(a)), [(0, 0.5), (0.3, 1), (1, 0.05)], f, 4)


def i_d():
    """UAC: graugrüne Panzerplatten, plump, rote Lampen"""
    g, d = stoff("panzer", (0.27, 0.30, 0.24), fugen=7), stoff("dunkel", (0.08, 0.08, 0.09)); r = stoff("rot", (0.5, 0.04, 0.03)); impuls(g, d, stoff("braun", (0.24, 0.12, 0.06)), r, stoff("lampe", (1, 0.1, 0.05), leucht=1), breit=1.15, rippen=5, text="")
    for y in (-1, 1): kasten((2, 2.3 * y, 5), (3, 0.8, 1.2), r, 0.1)


def i_duke():
    """Chrom und Messing mit rotem Streifen, für jemanden, der gesehen werden will"""
    c, g, r, d = stoff("chrom", (0.46, 0.48, 0.55), flecken=0.15), stoff("messing", (0.55, 0.34, 0.07)), stoff("rot", (0.62, 0.05, 0.04), flecken=0.1), stoff("gummi", (0.05, 0.05, 0.06)); impuls(c, d, g, r, stoff("lampe", (1, 0.75, 0.1), leucht=1), g, "69", breit=1.05, rippen=6)
    kasten((12, 0, 6.95), (20, 1.7, 0.5), r, 0.1)
    for x in (4, 10): kasten((x, 0, 6.3), (1, 4.6, 1.4), g, 0.2)


def i_bl():
    """Aus dem Beinhaus: Sargholz und schwarzes Eisen, das Magazin aus Rippen, Blut in den Gläsern"""
    h, e, b, r = stoff("sargholz", (0.16, 0.065, 0.035), (0.30, 0.14, 0.08), 0.8, 2.4, zug=0.12), stoff("eisen", (0.15, 0.14, 0.15), (0.36, 0.34, 0.34), 0.5, 2), stoff("knochen", (0.56, 0.48, 0.32), (0.80, 0.73, 0.55), 0.5, 2.2), stoff("blut", (0.5, 0.01, 0.015), leucht=1)
    impuls(e, stoff("dunkel", (0.06, 0.05, 0.05)), h, b, r, b, "", ("magazin", "schlauch"), 1.05, 6); platte(b_((520, 200), (650, 200), (610, 280), (525, 400), (445, 400), (520, 290)), 1.8, r, 0)
    for i in range(6): k = i / 5; ring(b, 2.0, 0.42, (10 - 5 * max(0, k - 0.35), 0, 0.6 - 9 * k), 10, 5)
    for i in range(5): schlauch([(5 + 3.4 * i, 0, 6.6), (4.6 + 3.4 * i, 0, 7.8), (3.4 + 3.4 * i, 0, 8.6)], 0.55, b, 6, 0.08)


def i_q1():
    """Geschmiedetes Rosteisen und Holz, Nägel statt Schrauben, ein Nagelkasten als Magazin"""
    e, h, k = stoff("eisen", (0.20, 0.135, 0.09), (0.36, 0.26, 0.17), 0.45, 2.2), stoff("holz", (0.22, 0.11, 0.045), (0.32, 0.17, 0.07), 0.8, 2.5, zug=0.12), stoff("blech", (0.26, 0.21, 0.16), None, 0.4, 2.2)
    impuls(e, stoff("dunkel", (0.075, 0.06, 0.05)), h, k, stoff("glut1", (1, 0.45, 0.08), leucht=1), k, "", ("schlauch",), rippen=4)
    for i in range(4): rohr((9 + 1.4 * i, -2.1, 1.2 - 1.8 * (i % 2)), (9 + 1.4 * i, 2.1, 1.2 - 1.8 * (i % 2)), 0.4, k)
    for x in (3, 12): kasten((x, 0, 6), (1.6, 4.8, 1.8), k, 0)


def i_q2():
    """Olivgrün vom Heer der Erde: Warnfarbe am Lauf, Kabel, Patronenlager"""
    o, s, y_, k = stoff("oliv", (0.17, 0.19, 0.10), (0.38, 0.40, 0.26), 0.5, fugen=5.5), stoff("stahl", (0.10, 0.105, 0.11), None, 0.6, zug=0.3), stoff("gelb", (0.55, 0.36, 0.03), flecken=0.6), stoff("kabel", (0.05, 0.05, 0.05))
    impuls(o, s, k, y_, stoff("lampe", (1, 0.25, 0.05), leucht=1), s, "2", rippen=6)
    for i in range(4): kasten((-3 + 1.2 * i, 2.5, 3), (0.6, 0.5, 2), y_, 0)
    for y in (-1, 1): schlauch([(-3, 2.2 * y, 1), (4, 3 * y, 2.6), (12, 2.8 * y, 2.4)], 0.35, k)


def i_h2():
    """Hexen II: kein Gewehr. Ein Feuerkorb aus schwarzem Eisen und Gold in der Art der Firestorm, für die Hand des Gegners und wenn Portal of Praevus fehlt"""
    e, g, f, r = stoff("eisen", (0.075, 0.06, 0.055), (0.24, 0.18, 0.13), 0.6, 2.2), stoff("gold", (0.46, 0.29, 0.06), (0.85, 0.62, 0.22), 0.4), stoff("feuer", (1, 0.20, 0.02), leucht=1), stoff("leder", (0.20, 0.03, 0.025))
    schlauch([(-3, 0, -6), (-1, 0, -2), (2, 0, -0.5), (6, 0, 0)], 1.1, r, 8, 0.9); ring(g, 1.3, 0.35, (2, 0, -0.5), 10, 5)
    drehteil((8, 0, -1.2), (8, 0, 1), [(0, 1.2), (0.4, 3.2), (0.8, 4.9), (1, 4.9)], e, 8); drehteil((8, 0, 1), (8, 0, 7), [(0, 3.7), (1, 2.9)], f, 8); drehteil((8, 0, 7), (8, 0, 10.4), [(0, 4.2), (0.15, 4), (0.5, 2.3), (0.75, 1.4), (1, 0.15)], e, 8)
    for i in range(8):
        a = 2 * math.pi * i / 8; c, t = math.cos(a), math.sin(a); rohr((8 + 4.1 * c, 4.1 * t, 0.8), (8 + 3.4 * c, 3.4 * t, 7.2), 0.5, e, seiten=6)
        schlauch([(8 + 4.6 * c, 4.6 * t, 0.6), (8 + 6 * c, 6 * t, 1.4), (8 + 5.8 * c, 5.8 * t, 3.2)], 0.5, g, 6, 0.06)
    for w in (1, 3, 5, 7):   # aufgeklappte Läden, aus denen die Glut scheint
        a = 2 * math.pi * (w + 0.5) / 8; c, t = math.cos(a), math.sin(a); kasten((8 + 5.2 * c, 5.2 * t, 5.6), (0.35, 2.6, 3.2), f, 0, dreh=(0, 42, math.degrees(a))); kasten((8 + 5.5 * c, 5.5 * t, 5.9), (0.3, 2.9, 3.5), e, 0, dreh=(0, 42, math.degrees(a)))


def i_tk():
    """Halb gewachsen: Panzer aus Knochen, darunter Sehnen, das Magazin ein Kokon"""
    h, k, s = stoff("haut", (0.13, 0.16, 0.10), (0.27, 0.32, 0.18), 0.8, 2), stoff("knochen", (0.50, 0.42, 0.27), (0.78, 0.70, 0.50), 0.5), stoff("sehne", (0.33, 0.09, 0.06), None, 0.5); l = stoff("leuchten", (0.55, 1, 0.2), leucht=0.9)
    impuls(k, h, s, h, l, s, "", ("magazin", "pumpe", "schlauch", "kolben", "buegel")); drehteil((11, 0, 1.4), (5, 0, -8.6), [(0, 1.6), (0.2, 2.5), (0.5, 2.6), (0.8, 1.9), (1, 0.4)], h, 10); drehteil((10, 0, -0.4), (6.6, 0, -6), [(0, 2.3), (0.5, 2.72), (1, 2)], l, 5)
    for i in range(6): x = 15.4 + 1.6 * i; ring(k, 1.5, 0.5, (x, 0, -1), 10, 5)
    rohr((14, 0, -1), (26, 0, -1), 1.3, s); schlauch([(-3, 0, 3.4), (-8, 0, 3.6), (-12.5, 0, 2.6), (-15.5, 0, 0.4), (-17, 0, -3)], 1.9, k, 9, 0.9)
    for y in (-1, 1): schlauch([(-12, 1.3 * y, 2.6), (0, 2.9 * y, 3), (10, 2.8 * y, 4.2), (20, 2.9 * y, 2.6), (27, 2.5 * y, 0)], 0.5, s)
    for i in range(4): schlauch([(3 + 4.5 * i, 0, 6.6), (1.6 + 4.5 * i, 0, 8), (-0.6 + 4.5 * i, 0, 8.6)], 0.6, k, 6, 0.08)


def i_ut():
    """Liandri: graublauer Industriestahl, orange Kanten, Nummer auf dem Magazin"""
    s, b, o = stoff("graublau", (0.22, 0.25, 0.31), None, 0.55, fugen=6), stoff("blau", (0.06, 0.11, 0.26), (0.30, 0.36, 0.48), 0.5, zug=0.4), stoff("orange", (0.62, 0.24, 0.03)); impuls(s, stoff("schwarz", (0.04, 0.04, 0.05)), b, o, stoff("lampe", (0.2, 1, 0.5), leucht=1), o, "07", breit=1.12, rippen=6)
    kasten((3, 0, 3.6), (4, 5.8, 2.6), b, 0.6)


def i_q3():
    """Gotisch: schwarzes Eisen, Bronze und Dornen, innen glüht es rot"""
    e, b, r = stoff("schwarzeisen", (0.10, 0.095, 0.105), (0.38, 0.36, 0.35), 0.6, zug=0.35), stoff("bronze", (0.38, 0.19, 0.07), (0.72, 0.45, 0.20)), stoff("kern", (1, 0.22, 0.05), leucht=1); impuls(e, stoff("dunkel", (0.05, 0.045, 0.05)), b, stoff("lack", (0.40, 0.03, 0.02), (0.7, 0.35, 0.25), 0.7), r, b, "", rippen=6)
    for i in range(3): schlauch([(3 + 6 * i, 0, 6.6), (1.8 + 6 * i, 0, 8.4), (-0.6 + 6 * i, 0, 9.4)], 0.75, b, 6, 0.08)
    for y in (-1, 1): schlauch([(25, 2.4 * y, 5), (28, 3.6 * y, 5), (32, 2.2 * y, 4)], 0.8, b, 6, 0.1); kasten((14, 1.95 * y, 3), (5, 0.3, 0.7), r, 0)


def i_et():
    """Geheimprojekt von 1943: Nussbaumschaft, brünierter Stahl, Messing, Trommel unter dem Lauf"""
    h, s, m, k = stoff("nussbaum", (0.25, 0.115, 0.045), (0.42, 0.22, 0.10), 0.9, 2, zug=0.1), stoff("bruniert", (0.10, 0.105, 0.12), (0.34, 0.35, 0.37), 0.5, fugen=6), stoff("messing", (0.48, 0.34, 0.10)), stoff("leder", (0.10, 0.05, 0.03))
    impuls(s, stoff("dunkel", (0.045, 0.045, 0.05)), h, m, stoff("roehre", (1, 0.55, 0.15), leucht=1), m, "", ("kolben", "schlauch"), 0.92, 7); platte(b_((60, 160), (250, 140), (300, 150), (300, 205), (230, 215), (75, 290), (60, 285)), 2.5, h, 0.5); platte(b_((54, 158), (64, 158), (64, 288), (56, 288)), 2.7, s, 0.1)
    schrift("QV 43", (7.4, 1.58, -4.6), 1.7, m, 1); schrift("QV 43", (7.4, -1.58, -4.6), 1.7, m, -1)
    for i in range(3): rohr((5 + 1.7 * i, 0, 6.6), (5 + 1.7 * i, 0, 8), 0.55, stoff("roehre", (1, 0.55, 0.15), leucht=1), seiten=10); rohr((5 + 1.7 * i, 0, 6.4), (5 + 1.7 * i, 0, 7), 0.72, m, seiten=10)
    schlauch([(3, 2, 2), (-3, 2.3, -1), (-10, 1.6, 0.4)], 0.3, k, 6)


def i_u4():
    """Schweres Feldgerät: abgewetztes Olivgrau, Stahl, rote Bänder und Schablonenschrift"""
    o, d, r, s = stoff("olivgrau", (0.20, 0.20, 0.15), (0.46, 0.45, 0.38), 0.8, 0.9, fugen=6.5), stoff("gummi", (0.05, 0.05, 0.053), (0.16, 0.16, 0.16)), stoff("rot", (0.46, 0.035, 0.025), (0.62, 0.22, 0.16), 0.7), stoff("stahl", (0.27, 0.265, 0.25), (0.62, 0.60, 0.56), 0.8, 1.6, zug=0.2)
    impuls(o, d, stoff("hartgummi", (0.13, 0.085, 0.055), (0.26, 0.19, 0.13)), r, stoff("licht", (0.35, 1, 0.3), leucht=1), s, "10", breit=1.1, rippen=11); rohr((-2, 3, 3.4), (4, 3, 3.4), 0.9, s, seiten=14); rohr((-1, 3, 3.4), (0.4, 3, 3.4), 1.05, r, seiten=14)


def i_ef():
    """Sternenflotte: silberne Schalen über Schwarz, blaue Energiezellen, LCARS-Farben an der Seite"""
    d, s = stoff("schwarz", (0.05, 0.052, 0.06), (0.20, 0.21, 0.23), 0.2), stoff("silber", (0.20, 0.205, 0.22), (0.42, 0.43, 0.46), 0.25, 0.8, fugen=7.5, zug=0.4); b = stoff("warpblau", (0.16, 0.42, 1), leucht=1)
    impuls(s, d, stoff("grau", (0.15, 0.155, 0.17), (0.36, 0.37, 0.40), 0.3), stoff("kommando", (0.45, 0.08, 0.06), flecken=0.1), b, text="", ohne=("schlauch", "pumpe")); drehteil((15, 0, -1), (26, 0, -1), [(0, 1), (0.08, 1.6), (0.9, 1.6), (1, 1.2)], d, 18); kasten((20.5, 0, -1), (8, 3.5, 0.7), b, 0.1)
    for y in (-1, 1):
        for i, (x, l, c) in enumerate(((1, 2.6, (1, 0.52, 0.12)), (3.2, 1.2, (0.72, 0.50, 0.86)), (4.9, 1.6, (0.45, 0.58, 1)))): kasten((x, 2.3 * y, 3.4), (l, 0.3, 0.7), stoff(f"lcars{i}", c, leucht=0.95), 0)
        kasten((8, 1.6 * y, -3.6), (1, 0.2, 5), b, 0, dreh=(0, 36, 0))


def i_hl():
    """Black Mesa: Laborprototyp in Anzugorange, offene Platine, Kupferspule statt Pumpe"""
    o, g, d, k = stoff("orange", (0.66, 0.25, 0.03), (0.86, 0.50, 0.20), 0.45, fugen=7), stoff("grau", (0.27, 0.28, 0.28), (0.50, 0.52, 0.52), 0.4), stoff("gummi", (0.045, 0.045, 0.05)), stoff("kupfer", (0.50, 0.21, 0.08), (0.85, 0.46, 0.24), 0.3)
    impuls(g, d, k, o, stoff("lampe", (1, 0.62, 0.08), leucht=1), o, "QV", rippen=12); kasten((3.4, 0, 3.4), (4.6, 5.1, 2.2), o, 0.4); kasten((10, 0, 4.6), (7, 2.6, 0.4), stoff("platine", (0.05, 0.18, 0.08), None, 0.5), 0)
    for i in range(4): kasten((7.6 + 1.5 * i, 0.5 * (-1) ** i, 5), (0.9, 1, 0.6), d, 0)


def i_u1():
    """Fundstück der Skaarj: Bronze und Panzer, Kristalle im Schlitz und im Magazin"""
    b, d, k = stoff("bronze", (0.33, 0.22, 0.10), (0.68, 0.52, 0.28), 0.6, zug=0.4), stoff("panzer", (0.10, 0.12, 0.13), (0.30, 0.34, 0.35), 0.6), stoff("kristall", (0.12, 0.42, 1), leucht=0.9); impuls(b, d, stoff("gruenspan", (0.10, 0.24, 0.19), (0.26, 0.42, 0.34), 0.8), d, k, d, "", ("magazin", "schlauch", "buegel"), rippen=5)
    for i in range(3): drehteil((8.5 + 3.4 * i, 0, 4), (8.1 + 3.4 * i, 0, 8.6 - 0.7 * i), [(0, 0.9), (0.6, 0.8), (1, 0.08)], k, 6)
    platte(b_((512, 194), (662, 194), (650, 250), (600, 262), (545, 300), (520, 260)), 3.3, b, 0.3); drehteil((9.5, 0, 0), (5.2, 0, -9), [(0, 2), (0.5, 1.6), (1, 0.1)], k, 6)
    for y in (-1, 1): schlauch([(9, 1.8 * y, 0), (9.2, 2.3 * y, -3.6), (6.4, 1 * y, -7.6)], 0.6, d, 6, 0.15)


def i_b2():
    """Cabal: schwarzes Metall, rote Rohre, ein Napalmtank auf dem Rücken"""
    s, g, r, n = stoff("schwarz", (0.085, 0.085, 0.10), (0.30, 0.30, 0.34), 0.5, zug=0.3), stoff("stahl", (0.24, 0.25, 0.28), (0.55, 0.56, 0.60), 0.4), stoff("rot", (0.46, 0.03, 0.03), (0.70, 0.16, 0.10), 0.6), stoff("napalm", (1, 0.36, 0.04), leucht=0.95)
    impuls(s, stoff("dunkel", (0.04, 0.04, 0.045)), g, r, n, g, "II", ("schlauch",), rippen=7); drehteil((6, 0, 7.6), (16, 0, 7.6), [(0, 0.5), (0.08, 1.4), (0.92, 1.4), (1, 0.5)], r, 14)
    for x in (8, 12.4): rohr((x, 0, 7.6), (x + 1.4, 0, 7.6), 1.55, n, seiten=14)
    for y in (-1, 1): schlauch([(15.6, 0.6 * y, 7.4), (19, 2.6 * y, 5.6), (22, 2.9 * y, 3), (26, 2.7 * y, 0)], 0.4, r)


def i_av():
    """Kolonialmarine: weißer Lack, abgestoßen bis aufs Metall, braune Griffschalen und ein rotes Band"""
    w, d, b, r = stoff("weisslack", (0.56, 0.55, 0.50), (0.20, 0.19, 0.17), 0.45, 1.6), stoff("stahl", (0.07, 0.07, 0.07), (0.24, 0.24, 0.23), 0.5), stoff("bakelit", (0.17, 0.065, 0.03), (0.34, 0.16, 0.09), 0.5), stoff("rot", (0.38, 0.02, 0.025), (0.56, 0.20, 0.17), 0.6); impuls(w, d, b, r, stoff("zahl", (1, 0.09, 0.05), leucht=1), stoff("schraube", (0.33, 0.32, 0.29)), "18", rippen=12)


def i_si():
    """HardCorps: gebürsteter Stahl, dunkelrote Schalen, blaue Zellen, Zielrohr"""
    s, r, d, z = stoff("stahl", (0.33, 0.35, 0.39), (0.70, 0.73, 0.78), 0.35, zug=0.4), stoff("rot", (0.34, 0.03, 0.04), (0.62, 0.10, 0.11), 0.45), stoff("schwarz", (0.06, 0.06, 0.07), (0.22, 0.22, 0.25), 0.4), stoff("zelle", (0.25, 0.5, 1), leucht=0.95)
    impuls(s, d, r, r, z, d, "HC", ("schlauch",), rippen=8); rohr((6, 0, 8.3), (15, 0, 8.3), 1, d, seiten=14); rohr((15, 0, 8.3), (16.6, 0, 8.3), 1.3, s, seiten=14); rohr((16.5, 0, 8.3), (16.75, 0, 8.3), 1, z, seiten=14)
    for x in (8, 13): kasten((x, 0, 7.2), (1, 0.9, 1.4), s, 0.1)
    for y in (-1, 1): kasten((3, 2.3 * y, 3.4), (5, 0.6, 2.2), r, 0.2)


def i_dx():
    """MJ12: mattes Anthrazit, Messingkanten, ein blauer Bildschirm an der Seite"""
    s, m, d, z = stoff("anthrazit", (0.16, 0.165, 0.18), (0.42, 0.43, 0.45), 0.35, zug=0.6), stoff("messing", (0.40, 0.32, 0.15), (0.68, 0.58, 0.34), 0.3), stoff("schwarz", (0.04, 0.045, 0.05), (0.18, 0.18, 0.2), 0.3), stoff("bild", (0.15, 0.45, 1), leucht=0.95); impuls(s, d, d, m, z, m, "12", ("schlauch",), rippen=8)
    for y in (-1, 1): kasten((2.6, 2.3 * y, 3.6), (3.6, 0.5, 2.2), d, 0.1); kasten((2.6, 2.5 * y, 3.6), (2.9, 0.3, 1.5), z, 0); kasten((14, 1.95 * y, 4.1), (18, 0.4, 0.35), m, 0)


# ecken: Fasen ja oder nein, tex: Größe der Textur, grob: so viele Bildpunkte wachsen zu einem zusammen, stufen: Farbstufen je Kanal
WELTEN = {
    "d": (doom, dict(bild=True, stufen=1)), "duke": (duke, dict(bild=True, stufen=1)), "bl": (blood, dict(bild=True, stufen=1)),
    "q1": (q1, dict(ecken=0, kantig=True, seiten=6, ring=10, quer=4, stuecke=2, tex=128, farben=9)),
    "q2": (q2, dict(ecken=0, seiten=8, ring=12, quer=5, stuecke=3, tex=256, farben=20)),
    "h2": (h2, dict(ecken=0, seiten=7, ring=16, quer=5, stuecke=2, tex=128, farben=14)),
    "tk": (tk, dict(ecken=0, seiten=9, ring=18, quer=6, stuecke=3, tex=256)), "ut": (ut, dict(tex=256, farben=32)),
    "q3": (q3, dict(tex=256)), "et": (et, dict(tex=512)), "u4": (u4, dict(tex=512, stufen=2)), "ef": (ef, dict(tex=512, stufen=2)),
    "hl": (hl, dict(tex=256)), "u1": (u1, dict(tex=256, farben=32)), "b2": (b2, dict(tex=256)), "av": (av, dict(tex=256)),
    "si": (si, dict(tex=256)), "dx": (dx, dict(tex=256)),
}
WELTEN.update({"i_" + e: (globals()["i_" + e], {**st, "tex": 512} if st.get("tex") == 256 and e != "q2" else st) for e, (_, st) in list(WELTEN.items())})   # Instagib, gleiche Machart
WELTEN.update({"i_balken": (i_balken, dict(tex=32)), "i_blitz": (i_blitz, dict(tex=64, seiten=6))})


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
    neu, mitte = name.startswith("i_"), name.endswith("d")
    ka.angle = math.radians(50); ko.location = (-20, 0 if mitte else 9, 15); ziel = Vector((9, 0 if mitte else 0.5, -1))
    if neu: ka.clip_start = 9; ko.location = (-15, 0 if mitte else 8, 17); ziel = Vector((11, 0, 2))   # der Kolben liegt hinter dem Auge
    ko.rotation_euler = (ziel - ko.location).to_track_quat("-Z", "Y").to_euler()
    w, h, mal = 128, 128, 4; s.render.resolution_x, s.render.resolution_y = w * mal, h * mal; s.render.film_transparent = True; s.cycles.samples = 24
    s.render.image_settings.file_format = "PNG"; s.render.image_settings.color_mode = "RGBA"
    perlen = []; aus = stoff("aus", (0.10, 0.02, 0.015) if neu else (0.03, 0.10, 0.13), leucht=1)
    for i in range(4 if neu else 0): perlen.append(kasten((ANZEIGE[0], 1.12 - 0.75 * i, ANZEIGE[2]), (0.9, 0.6, 0.3), aus, 0, dreh=(0, -43, 0)))
    if neu: blitz = [drehteil((kurz(30), 0, 3.4), (kurz(30) + 3, 0, 3.4), [(0, r), (1, 0.2)], stoff(n, f, leucht=1), 7) for r, n, f in ((4.6, "feuer1", (1, 0.45, 0.06)), (2.6, "feuer2", (1, 0.92, 0.55)))]; blitz[1].location.x = -0.4
    for i in range(0 if neu else 12):
        a = 2 * math.pi * (3 - i) / 12; perlen.append(rohr(am_ring(Vector((0, math.cos(a), math.sin(a))), 3.5, -0.7), am_ring(Vector((0, math.cos(a), math.sin(a))), 3.5, 0.7), 0.85, aus, seiten=8))
    for stufe in range(6):
        for i, p in enumerate(perlen): p.data.materials[0] = (stoff("balken", (1, 0.12, 0.06), leucht=1) if i < stufe else aus) if neu else VIOLETT() if stufe == 5 and i % 2 else GLUT() if i < stufe * 3 else aus
        if neu:
            for o in blitz: o.hide_render = stufe < 5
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
    if neu:   # in der Hand des Gegners: 48 Einheiten breit aus acht Richtungen, 0 schaut in die Mündung (Rotation in cg_era.c)
        for o in blitz + perlen: o.hide_render = True
        ka.type = "ORTHO"; ka.ortho_scale = 48; ka.clip_start = 0.1; n = 48
        for r in range(8):
            a = math.radians(45 * r); ko.location = Vector((6, 0, -1)) + Vector((60 * math.cos(a), 60 * math.sin(a), 12)); ko.rotation_euler = (Vector((6, 0, -1)) - ko.location).to_track_quat("-Z", "Y").to_euler()
            s.render.resolution_x = s.render.resolution_y = n * mal; s.render.filepath = f"{bpy.app.tempdir}/{name}.png"; bpy.ops.render.render(write_still=True); im = bpy.data.images.load(s.render.filepath, check_existing=False); q = list(im.pixels); px = []
            for y in range(n):
                for x in range(n):
                    d = [z for a in range(mal) for b in range(mal) for i in [((y * mal + b) * n * mal + x * mal + a) * 4] for z in [q[i:i + 4]] if z[3] > 0.5]
                    px.append([0, 0, 0, 0] if len(d) < mal * mal / 2 else stufig([min(1, 1.3 * sum(z[k] for z in d) / len(d)) for k in range(3)], 14, x, y) + [1])
            tga(f"{ZIEL}/{name}_r{r}.tga", 256, 256, [w for y in range(256) for x in range(256) for w in px[y * n // 256 * n + x * n // 256]]); bpy.data.images.remove(im)


# ---- Capture the Flag: Haken und Translocator-Scheibe für alle Ären. Wo ein Spiel sein eigenes Modell mitbringt, gilt das (CtfTeile.swift)
def haken(m, akzent, zacken=4, spitz=0.1):
    """Zeigt nach vorn, der Ursprung liegt an der Spitze. Hinten hängt das Seil an einer Öse"""
    drehteil((-13, 0, 0), (0, 0, 0), [(0, 0.9), (0.12, 1.5), (0.55, 1.2), (0.7, 1.7), (1, 0.12)], m, 10); rohr((-9.5, 0, 0), (-8, 0, 0), 2, akzent, seiten=10); ring(m, 1.3, 0.4, (-13.6, 0, 0), 10, 5)
    for i in range(zacken):
        w = 2 * math.pi * (i + 0.5) / zacken; c, s = math.cos(w), math.sin(w)
        schlauch([(-4, 1.2 * c, 1.2 * s), (-1.4, 3.4 * c, 3.4 * s), (-4.4, 6 * c, 6 * s), (-8.4, 6.4 * c, 6.4 * s)], 0.8, m, 6, spitz)


def scheibe(m, akzent, licht, zacken=6):
    """Flacher Puck, der Ursprung liegt auf der Unterseite"""
    drehteil((0, 0, 0), (0, 0, 2.6), [(0, 4.4), (0.25, 5.6), (0.6, 5.6), (1, 3.8)], m, 16); rohr((0, 0, 2.5), (0, 0, 3.5), 2, licht, 1.4, 12); rohr((0, 0, 2.4), (0, 0, 2.95), 2.9, akzent, seiten=12)
    for i in range(zacken): w = 360 * i / zacken; a = math.radians(w); kasten((5.4 * math.cos(a), 5.4 * math.sin(a), 1.3), (1.6, 1.8, 1.7), akzent, 0.2, dreh=(0, 0, w))


def sprite(name):
    """Doom, Duke und Blood: ein Bild schräg von hinten, 20 Einheiten breit bei 40 Bildpunkten"""
    s = bpy.context.scene; ka = bpy.data.cameras.new("k"); ko = bpy.data.objects.new("k", ka); s.collection.objects.link(ko); s.camera = ko; ka.type = "ORTHO"; ka.ortho_scale = 20
    ziel = Vector((-7, 0, 0) if name.endswith("hook") else (0, 0, 1.5)); ko.location = ziel + Vector((-30, 22, 18)); ko.rotation_euler = (ziel - ko.location).to_track_quat("-Z", "Y").to_euler()
    n, mal = 40, 4; s.render.resolution_x = s.render.resolution_y = n * mal; s.render.film_transparent = True; s.render.image_settings.file_format = "PNG"; s.render.image_settings.color_mode = "RGBA"
    s.render.filepath = f"{bpy.app.tempdir}/{name}.png"; bpy.ops.render.render(write_still=True); q = list(bpy.data.images.load(s.render.filepath).pixels); px = []
    for y in range(n):
        for x in range(n):
            d = [z for a in range(mal) for b in range(mal) for i in [((y * mal + b) * n * mal + x * mal + a) * 4] for z in [q[i:i + 4]] if z[3] > 0.5]
            px.append([0, 0, 0, 0] if len(d) < mal * mal / 2 else stufig([min(1, 1.3 * sum(z[k] for z in d) / len(d)) for k in range(3)], 14, x, y) + [1])
    tga(f"{ZIEL}/{name}.tga", 256, 256, [w for y in range(256) for x in range(256) for w in px[y * n // 256 * n + x * n // 256]])


def werkzeuge():
    metall = {"d": (0.30, 0.30, 0.31), "duke": (0.46, 0.48, 0.55), "q1": (0.17, 0.12, 0.085), "q2": (0.20, 0.21, 0.18), "q3": (0.12, 0.11, 0.12), "ut": (0.19, 0.22, 0.27), "u4": (0.27, 0.265, 0.25), "tk": (0.50, 0.42, 0.27), "h2": (0.30, 0.27, 0.24), "et": (0.10, 0.105, 0.115), "ef": (0.33, 0.34, 0.36), "bl": (0.10, 0.095, 0.10), "hl": (0.24, 0.25, 0.25), "u1": (0.30, 0.20, 0.09), "b2": (0.12, 0.12, 0.14), "av": (0.30, 0.24, 0.15), "si": (0.38, 0.40, 0.44), "dx": (0.13, 0.135, 0.15)}
    akzent = {"d": (0.45, 0.05, 0.03), "duke": (0.55, 0.34, 0.07), "q1": (0.23, 0.19, 0.15), "q2": (0.15, 0.17, 0.09), "q3": (0.38, 0.19, 0.07), "ut": (0.62, 0.24, 0.03), "u4": (0.42, 0.035, 0.025), "tk": (0.33, 0.09, 0.06), "h2": (0.52, 0.33, 0.06), "et": (0.48, 0.34, 0.10), "ef": (0.05, 0.052, 0.06), "bl": (0.56, 0.48, 0.32), "hl": (0.62, 0.23, 0.03), "u1": (0.10, 0.24, 0.19), "b2": (0.42, 0.03, 0.03), "av": (0.12, 0.13, 0.10), "si": (0.45, 0.05, 0.06), "dx": (0.36, 0.29, 0.14)}
    licht = {"d": (0.9, 0.1, 0.05), "duke": (0.2, 0.9, 0.3), "q1": (1, 0.5, 0.1), "q2": (0.2, 0.9, 0.2), "q3": (1, 0.22, 0.05), "ut": (0.95, 0.8, 0.15), "u4": (0.35, 1, 0.3), "tk": (0.9, 0.3, 0.1), "h2": (0.9, 0.08, 0.12), "et": (0.9, 0.75, 0.4), "ef": (0.3, 0.6, 1), "bl": (0.9, 0.04, 0.03), "hl": (1, 0.62, 0.08), "u1": (0.12, 0.38, 1), "b2": (1, 0.36, 0.04), "av": (0.35, 1, 0.45), "si": (0.25, 0.5, 1), "dx": (0.15, 0.45, 1)}
    for e, (_, st) in WELTEN.items():
        if e.startswith("i_"): continue
        m, a, l = (lambda: stoff("wm", metall[e], flecken=0.5)), (lambda: stoff("wa", akzent[e])), (lambda: stoff("wl", licht[e], leucht=1))
        st = {**st, "tex": min(st.get("tex", 128), 256)}; yield e + "_hook", (lambda m=m, a=a, e=e: haken(m(), a(), 3 if e in ("h2", "q1") else 5 if e == "tk" else 4)), st; yield e + "_disc", (lambda m=m, a=a, l=l: scheibe(m(), a(), l())), st


def seil(name, art):
    """Kachelt in Laufrichtung: Kette, Stahlseil, Tau oder Sehne"""
    w, h = 32, 16; px = []
    for y in range(h):
        for x in range(w):
            v = (y + 0.5) / h * 2 - 1; u = x / w; q = math.sqrt(max(0, 1 - (v / 0.62) ** 2)); a = 1
            if art == "kette":   # ein flaches und ein hochkant stehendes Glied
                k = (u * 2) % 1 * 2 - 1; r = math.hypot(k * 0.95, v / 0.8) if u < 0.5 else 9; flach = 0.5 < r < 1; steg = u >= 0.47 and abs(v) < 0.26 or u < 0.06 and abs(v) < 0.26; a = 1 if flach or steg else 0; g = (0.55 if flach else 0.8) - 0.35 * v; c = (g * 0.62, g * 0.58, g * 0.54)
            elif art == "kabel": g = q * (0.55 + 0.45 * math.sin(2 * math.pi * (4 * u + v))); c = (0.10 + g * 0.42, 0.10 + g * 0.44, 0.12 + g * 0.48); a = 1 if abs(v) < 0.62 else 0
            elif art == "tau": g = q * (0.6 + 0.4 * math.sin(2 * math.pi * (3 * u + v))); c = (0.10 + g * 0.55, 0.07 + g * 0.42, 0.03 + g * 0.24); a = 1 if abs(v) < 0.62 else 0
            else: d = 0.42 + 0.2 * math.sin(2 * math.pi * u); g = math.sqrt(max(0, 1 - (v / d) ** 2)); c = (0.16 + g * 0.42, 0.04 + g * 0.16, 0.03 + g * 0.11); a = 1 if abs(v) < d else 0
            px += [*c, a]
    tga(f"{ZIEL}/{name}.tga", w, h, px)


for name, bau, st in werkzeuge():
    if NUR and name not in NUR and "werkzeug" not in NUR: continue
    bpy.ops.wm.read_factory_settings(use_empty=True); teile.clear(); stil.clear(); stil.update(st); random.seed(name)
    s = bpy.context.scene; s.render.engine = "CYCLES"; s.cycles.samples = 24; s.cycles.use_denoising = False; s.view_settings.view_transform = "Standard"; bau()
    sprite(name) if st.get("bild") else backe(name)
if not NUR or "werkzeug" in NUR:
    for n in ("kette", "kabel", "tau", "sehne"): seil("seil_" + n, n)
    import os
    os.makedirs(f"{ZIEL}/../../scripts", exist_ok=True)
    open(f"{ZIEL}/../../scripts/werkzeug.shader", "w").write("".join(f"models/slip/{n}\n{{\n cull disable\n {{\n  {'map' if n.startswith('seil') else 'clampmap'} models/slip/{n}.tga\n  alphaFunc GE128\n  depthWrite\n  rgbGen vertex\n }}\n}}\n" for n in ("seil_kette", "seil_kabel", "seil_tau", "seil_sehne", "d_hook", "d_disc", "duke_hook", "duke_disc", "bl_hook", "bl_disc")))
if not NUR or "i_balken" in NUR:
    import os
    os.makedirs(f"{ZIEL}/../../scripts", exist_ok=True)
    open(f"{ZIEL}/../../scripts/instagib.shader", "w").write("models/slip/i_balken\n{\n {\n  map models/slip/i_balken.tga\n  rgbGen identity\n }\n}\nmodels/slip/i_blitz\n{\n cull disable\n {\n  map models/slip/i_blitz.tga\n  blendFunc add\n  rgbGen identity\n }\n}\n"
        + "".join(f"models/slip/i_{e}_r{r}\n{{\n cull disable\n {{\n  clampmap models/slip/i_{e}_r{r}.tga\n  alphaFunc GE128\n  depthWrite\n  rgbGen vertex\n }}\n}}\n" for e in ("d", "duke", "bl") for r in range(8)))
for name, (bau, st) in WELTEN.items():
    if NUR and name not in NUR: continue
    bpy.ops.wm.read_factory_settings(use_empty=True); teile.clear(); stil.clear(); stil.update(st); random.seed(name)
    s = bpy.context.scene; s.render.engine = "CYCLES"; s.cycles.samples = 24; s.cycles.use_denoising = False; s.view_settings.view_transform = "Standard"; bau()
    if name.startswith("i_") and name not in ("i_h2", "i_balken", "i_blitz"): bpy.context.view_layer.update(); kuerze()
    male(name) if st.get("bild") else backe(name)
