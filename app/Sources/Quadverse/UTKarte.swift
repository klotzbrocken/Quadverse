import Foundation
#if canImport(simd)
import simd
#endif

/// Rechnet eine Map aus Unreal Tournament oder dem ersten Unreal um. Ihr Raumbaum trennt fest und leer wie der von Quake 1: Jedes feste Blatt wird ein Brush.
/// Unreal misst 400 Einheiten Laufweg je Sekunde, Quake 320. Mit Faktor 0,8 passen Wege, Sprünge und Türen zueinander.
struct UTKarte {
    static let mass: Float = 0.8
    struct Knoten { var n: V3, d: Float; let flags: Int, ecken: Int, flaeche: Int, hinten: Int, vorn: Int, gleich: Int, zahl: Int, zonen: (Int, Int) }
    struct Flaeche { let bild: Int, flags: Int, ort: Int, normale: Int, u: Int, v: Int, licht: Int, versatz: SIMD2<Float> }
    struct Schatten { let ort: Int, start: V3, w: Int, h: Int, schritt: SIMD2<Float>, lampen: Int }
    struct Teil { var vektoren: [V3] = [], punkte: [V3] = [], knoten: [Knoten] = [], flaechen: [Flaeche] = [], verts: [Int] = [], schatten: [Schatten] = [], bits = Bytes(), lampen: [Int] = [], zonen: [Int] = [], aussen = false }
    let p: UPaket, u: Unreal

    let name: String, aera: String   // jede Map braucht ihren eigenen Shader für den Himmel. `aera`: „ut“, „u1“ oder „dx“
    let mass: Float, welt: simd_float3x3
    /// Ein Agent in Deus Ex ist 95 Einheiten groß, ein Kämpfer in Unreal 78
    static func mass(_ e: String) -> Float { e == "dx" ? 0.64 : mass }
    init(_ p: UPaket, _ u: Unreal, _ name: String, _ e: String = "ut") { self.p = p; self.u = u; self.name = name; self.aera = e; mass = Self.mass(e); welt = Self.welt * (Self.mass(e) / Self.mass) }

    func teil(_ e: UPaket.Export) throws -> Teil {
        var o = p.werte(e).1 + 25 + (p.version > 61 ? 16 : 12), t = Teil(), ablage: [Int] = [], weiter = 0
        if p.version <= 61 { for _ in 0..<6 { ablage.append(p.ci(&o)) }; weiter = o }   // Unreal von 1998: Punkte, Knoten und Flächen sind eigene Objekte, hier stehen nur Verweise
        func feld<T>(_ lies: (inout Int) -> T) throws -> [T] {
            var n = 0
            if ablage.isEmpty { n = try p.anzahl(&o) } else {
                let i = ablage.removeFirst(); guard i > 0, i <= p.exporte.count else { throw p.kaputt }
                o = p.werte(p.exporte[i - 1]).1; n = p.i32(o); o += 8; guard n >= 0, n <= 1 << 22 else { throw p.kaputt }
            }
            var a: [T] = []; a.reserveCapacity(n); for _ in 0..<n { a.append(lies(&o)) }; return a
        }
        func vek(_ o: inout Int) -> V3 { defer { o += 12 }; return p.vek(o) }
        t.vektoren = try feld(vek); t.punkte = try feld(vek)
        t.knoten = try feld { o in
            let n = p.vek(o), d = p.f32(o + 12), f = p.b(o + 24); o += 25; let e = p.ci(&o), s = p.ci(&o), h = p.ci(&o), v = p.ci(&o), g = p.ci(&o); for _ in 0..<2 { _ = p.ci(&o) }
            let zh = p.ci(&o), zv = p.ci(&o), z = p.b(o); o += 9; return Knoten(n: n, d: d, flags: f, ecken: e, flaeche: s, hinten: h, vorn: v, gleich: g, zahl: z, zonen: (zh, zv))
        }
        func raeume() throws { let n = p.version > 61 ? p.i32(o) : p.b(o); o += p.version > 61 ? 4 : 1; guard (0...64).contains(n) else { throw p.kaputt }; for _ in 0..<n { t.zonen.append(p.ci(&o)); o += 16 } }
        if weiter > 0 { try raeume() }   // damals hinter den Knoten
        t.flaechen = try feld { o in
            let b = p.ci(&o), f = p.u32(o); o += 4; let ort = p.ci(&o), n = p.ci(&o), u = p.ci(&o), v = p.ci(&o), l = p.ci(&o); _ = p.ci(&o)
            let pan = SIMD2<Float>(Float(Int16(truncatingIfNeeded: p.u16(o))), Float(Int16(truncatingIfNeeded: p.u16(o + 2)))); o += 4; _ = p.ci(&o); return Flaeche(bild: b, flags: f, ort: ort, normale: n, u: u, v: v, licht: l, versatz: pan)
        }
        t.verts = try feld { o in let v = p.ci(&o); _ = p.ci(&o); return v }
        if weiter > 0 { o = weiter; ablage = [] } else { o += 4; try raeume(); _ = p.ci(&o) }
        t.schatten = try feld { o in let a = p.i32(o), s = p.vek(o + 4); o += 16; let w = p.ci(&o), h = p.ci(&o), q = SIMD2(p.f32(o), p.f32(o + 4)), l = p.i32(o + 8); o += 12; return Schatten(ort: a, start: s, w: w, h: h, schritt: q, lampen: l) }
        let nb = try p.anzahl(&o); t.bits = p.bytes(o, nb); o += nb; let nk = try p.anzahl(&o); o += 25 * nk; let nh = try p.anzahl(&o); o += 4 * nh
        _ = try feld { o in _ = p.ci(&o); _ = p.ci(&o); _ = p.ci(&o); o += 8 }
        t.lampen = try feld { p.ci(&$0) }; t.aussen = p.i32(o) != 0
        return t
    }

    // MARK: Umbau

    struct Lampe { let ort: V3, farbe: V3, radius: Float, effekt: Int, richtung: V3, kegel: Float }
    static func sauber(_ voll: String, _ e: String = "ut") -> String {
        let t = voll.lowercased().split(separator: "."); return "textures/\(e)/" + String("\(t.first ?? "")_\(t.last ?? "")".map { $0.isASCII && ($0.isLetter || $0.isNumber) || $0 == "_" ? $0 : "-" })
    }
    /// Unreal rechnet mit linker Hand, Quake mit rechter: y kippt.
    static let welt = simd_float3x3(diagonal: V3(mass, -mass, mass))
    private func versetzt(_ t: Teil, _ m: simd_float3x3, _ weg: V3) -> Teil {
        var z = t; let q = m.inverse.transpose
        z.punkte = t.punkte.map { m * $0 + weg }; z.vektoren = t.vektoren.map { q * $0 }
        for i in z.knoten.indices { let k = t.knoten[i], n = simd_normalize(q * k.n); z.knoten[i].n = n; z.knoten[i].d = simd_dot(n, m * (k.n * k.d) + weg) }
        return z
    }
    private static func blick(_ r: SIMD3<Int>) -> V3 { let f = Float.pi / 32768, a = Float(r.x) * f, b = Float(r.y) * f; return V3(cos(a) * cos(b), -cos(a) * sin(b), sin(a)) }

    /// `deko`: legt ein Modell der Einrichtung an (Name, Netz, Punkte)
    func alsQ3(deko: (String, Unreal.Netz, [V3]) throws -> Void) throws -> (karte: Bytes, himmel: [Bild]?) {
        guard let e = p.exporte.filter({ p.klasse($0) == "Model" }).max(by: { $0.laenge < $1.laenge }) else { throw p.kaputt }
        let t = versetzt(try teil(e), welt, V3())
        let dinge = p.exporte.filter { !["Model", "Polys", "Texture", "Palette", "Brush", "Vectors", "BspNodes", "BspSurfs", "Verts", "Bounds", "LightMapIndex", "Bits"].contains(p.klasse($0)) }.map { (art: p.klasse($0).lowercased(), w: p.werte($0).0) }
        func art(_ zone: Int) -> String { t.zonen.indices.contains(zone) && t.zonen[zone] > 0 && t.zonen[zone] <= p.exporte.count ? p.klasse(p.exporte[t.zonen[zone] - 1]).lowercased() : "" }
        func ort(_ w: [String: [Int: UPaket.Wert]]) -> V3 { welt * (w.vektor("Location") ?? V3()) }
        // Facing Worlds hat zwei Himmel. Unreal zeigt mit vollen Details den, der dafür markiert ist. Kein Himmelsraum gehört in die Map.
        let himmelZonen = Set(t.zonen.indices.filter { art($0) == "skyzoneinfo" }), himmelDinge = dinge.filter { $0.art == "skyzoneinfo" }
        let himmelAuge = (himmelDinge.first { $0.w["bHighDetail"] != nil } ?? himmelDinge.first).map { ort($0.w) }
        func zone(_ q: V3) -> Int { var k = 0, z = 0; while k >= 0 { let n = t.knoten[k]; if simd_dot(n.n, q) >= n.d { z = n.zonen.1; k = n.vorn } else { z = n.zonen.0; k = n.hinten } }; return z }
        var lampen: [Int: Lampe] = [:]
        for (i, x) in p.exporte.enumerated() where t.lampen.contains(i + 1) {
            let w = p.werte(x).0, h = Float(w.zahl("LightHue") ?? 0) / 255 * 6, s = Float(w.zahl("LightSaturation") ?? 255) / 255, l = Float(w.zahl("LightBrightness") ?? 64) / 255
            let bunt = simd_clamp(V3(abs(h - 3) - 1, 2 - abs(h - 2), 2 - abs(h - 4)), V3(), V3(repeating: 1))
            lampen[i + 1] = Lampe(ort: ort(w), farbe: (bunt + (V3(repeating: 1) - bunt) * s) * l, radius: 25 * (Float(w.zahl("LightRadius") ?? 64) + 1) * mass, effekt: w.zahl("LightEffect") ?? 0, richtung: Self.blick(w.dreh("Rotation") ?? SIMD3()), kegel: Float(w.zahl("LightCone") ?? 128) / 255)
        }
        // Hinter dem Himmel von CMD stehen abgeschlossene Räume, in denen das Original Figuren abstellt. Quake 3 zeigt sie vor dem Himmel, also fallen Räume ohne Wegpunkt weg.
        let begehbar = Set(dinge.filter { ["pathnode", "playerstart", "inventoryspot", "patrolpoint", "liftexit", "liftcenter"].contains($0.art) }.map { zone(ort($0.w)) })
        var z = Q3Bau(), masse: [Int: (String, SIMD2<Float>, V3)] = [:], licht: [Int64: [V3]] = [:]
        func stoff(_ i: Int) -> (String, SIMD2<Float>, V3) { if let m = masse[i] { return m }; let feuer = aera != "ut" && i < 0 && -i <= p.importe.count && p.importe[-i - 1].klasse == "FireTexture", b = feuer ? nil : try? u.bild(p, i), m = b.map { (Self.sauber(p.voll(i), aera), SIMD2($0.weltW, $0.weltH), Self.mittel($0)) } ?? ("textures/sfx/flame1side", SIMD2(128, 128), V3()); masse[i] = m; return m }   // Feuer rechnet Unreal erst beim Spielen aus, hier brennt das von Quake 3

        /// Eine Fläche je sichtbarem Knoten. Liefert je Knoten die Nummer oder -1.
        func flaechen(_ t: Teil, _ schluessel: Int) throws -> [Int] {
            try t.knoten.map { k in
                guard k.zahl >= 3, t.flaechen.indices.contains(k.flaeche), k.ecken >= 0, k.ecken + k.zahl <= t.verts.count, schluessel != 0 || !himmelZonen.contains(k.zonen.1) && (aera != "dx" || begehbar.contains(k.zonen.1)) else { return -1 }
                let s = t.flaechen[k.flaeche]; if s.flags & 0x81 == 1 { return -1 }   // unsichtbarer Himmel ist auf Facing Worlds der Boden des Abgrunds, ohne ihn wäre es dort schwarz
                var pt = try t.verts[k.ecken..<(k.ecken + k.zahl)].map { i -> V3 in guard t.punkte.indices.contains(i) else { throw p.kaputt }; return t.punkte[i] }
                var kreuz = V3(); for i in 1..<(pt.count - 1) { kreuz += simd_cross(pt[i] - pt[0], pt[i + 1] - pt[0]) }
                if simd_length(kreuz) < 0.01 { return -1 }; if simd_dot(kreuz, k.n) > 0 { pt.reverse() }   // Vorderseite läuft im Uhrzeigersinn
                let himmel = s.flags & 0x80 != 0, uu = t.vektoren[s.u], vv = t.vektoren[s.v], o = t.punkte[s.ort], roh = pt.map { SIMD2(simd_dot($0 - o, uu), simd_dot($0 - o, vv)) }
                let (name, m, _) = himmel ? ("textures/\(aera)/himmel_" + self.name, SIMD2<Float>(256, 256), V3()) : stoff(s.bild)
                var f = Q3Bau.Flaeche(shader: name, flags: himmel ? Q3Bau.himmel : 0, normale: k.n, punkte: pt, st: roh.map { ($0 + s.versatz) / m })
                if name.contains("spacefx_worm") { let mitte = f.st.reduce(.zero, +) / Float(f.st.count); f.st = f.st.map { $0 - mitte.rounded(.down) } }   // das Wurmloch wiederholt sich nicht (clampmap)
                if !himmel, s.flags & 0x400000 == 0, t.schatten.indices.contains(s.licht) {
                    let l = t.schatten[s.licht], key = Int64(schluessel) << 24 | Int64(s.licht)
                    if licht[key] == nil { licht[key] = lichtkarte(t, s, l, lampen, hell: stoff(s.bild).2) }
                    let q = roh.map { ($0 - SIMD2(l.start.x, l.start.y)) / l.schritt }, a = simd_max(q.reduce(q[0]) { simd_min($0, $1) }.rounded(.down), .zero), b = simd_min(q.reduce(q[0]) { simd_max($0, $1) }.rounded(.up), SIMD2(Float(l.w - 1), Float(l.h - 1)))
                    let w = Int(b.x - a.x) + 1, h = Int(b.y - a.y) + 1
                    if w > 0, h > 0 {   // sehr feine Lichtkarten werden vergröbert, damit sie auf eine Seite passen
                        let g = max(1, (max(w, h) + 126) / 127), nw = (w + g - 1) / g + (g > 1 ? 1 : 0), nh = (h + g - 1) / g + (g > 1 ? 1 : 0)
                        f.licht = .init(w: nw, h: nh, rgb: (0..<nw*nh).map { i in licht[key]![min(l.h - 1, Int(a.y) + i / nw * g) * l.w + min(l.w - 1, Int(a.x) + i % nw * g)] }, luv: q.map { simd_clamp(($0 - a) / Float(g), .zero, SIMD2(Float(nw - 1), Float(nh - 1))) })
                    }
                }
                z.flaechen.append(f); return z.flaechen.count - 1
            }
        }

        // Welt: Raumbaum mit einem Blatt je Raumstück, feste Stücke werden Brushes
        let nr = try flaechen(t, 0), ecken = z.flaechen.filter { $0.flags == 0 }.flatMap(\.punkte); guard let e0 = ecken.first, !t.knoten.isEmpty else { throw p.kaputt }
        let lo = ecken.reduce(e0) { simd_min($0, $1) }, hi = ecken.reduce(e0) { simd_max($0, $1) }, rand = t.punkte.reduce((e0, e0)) { (simd_min($0.0, $1), simd_max($0.1, $1)) }
        func kiste(_ a: V3, _ b: V3) -> [Ebene] { (0..<3).flatMap { k -> [Ebene] in var e = D3(); e[k] = 1; return [Ebene(n: -e, d: -Double(a[k])), Ebene(n: e, d: Double(b[k]))] } }
        var frei: [Int: Int] = [:]   // Knoten*2 + Seite -> Blatt
        func gehe(_ t: Teil, _ k: Int, _ von: Int, _ weg: [Ebene], _ leer: Bool, _ zone: Int, _ himmel: Bool, _ welt: Bool, _ tiefe: Int) throws -> Int {
            guard tiefe < 2000, k < t.knoten.count else { throw p.kaputt }
            if k < 0 {
                if !leer {
                    let b = himmelZonen.contains(zone) && welt ? nil : z.brush(weg, Q3Bau.fest, flags: himmel ? Q3Bau.himmel : 0); if !welt { return -1 }
                    z.blaetter.append(.init(min: rand.0, max: rand.1, brushes: b.map { [$0] } ?? [])); return -z.blaetter.count
                }
                if !welt { return -1 }
                let inhalt = ["slimezone": Q3Bau.schleim, "lavazone": Q3Bau.lava, "waterzone": Q3Bau.wasser][art(zone)]
                z.blaetter.append(.init(cluster: 0, area: 0, min: rand.0, max: rand.1, brushes: inhalt.flatMap { z.brush(weg, $0) }.map { [$0] } ?? [])); frei[von] = z.blaetter.count - 1; return -z.blaetter.count
            }
            let n = t.knoten[k], e = Ebene(n: D3(n.n), d: Double(n.d)), teilt = n.zahl > 0 && n.flags & 0x21 == 0; var hier = 0
            if welt { hier = z.knoten.count; z.knoten.append(.init(ebene: z.ebene(e), kinder: (0, 0), min: rand.0, max: rand.1)) }
            let vorn = try gehe(t, n.vorn, 2*k, weg + [e.gegen], leer || teilt, n.zonen.1, himmel && !teilt, welt, tiefe + 1)
            let hinten = try gehe(t, n.hinten, 2*k + 1, weg + [e], leer && !teilt, n.zonen.0, teilt ? t.flaechen[n.flaeche].flags & 0x80 != 0 : himmel, welt, tiefe + 1)
            if welt { z.knoten[hier].kinder = (vorn, hinten) }
            return hier
        }
        // Facing Worlds ist über 50000 Einheiten groß, so weite Wände rechnet bspc falsch. Dort endet die Welt 2000 Einheiten hinter den letzten Wegpunkten.
        let wege = dinge.filter { ["pathnode", "playerstart", "inventoryspot", "flagbase"].contains($0.art) }.map { ort($0.w) }, weit = simd_reduce_max(rand.1 - rand.0) > 30000 && !wege.isEmpty
        let grenze = weit ? (wege.reduce(wege[0]) { simd_min($0, $1) } - 2000, wege.reduce(wege[0]) { simd_max($0, $1) } + 2000) : (rand.0 - 64, rand.1 + 64)
        var huelle: [Int] = []
        if weit { for k in 0..<3 { for oben in [false, true] { var a = grenze.0, b = grenze.1; if oben { a[k] = b[k] - 64 } else { b[k] = a[k] + 64 }; if let b = z.brush(kiste(a, b), Q3Bau.fest, flags: Q3Bau.himmel) { huelle.append(b) } } } }
        _ = try gehe(t, 0, -1, kiste(grenze.0, grenze.1), t.aussen, 0, false, true, 0)
        for b in frei.values { z.blaetter[b].brushes += huelle }   // sonst kennt sie nur bspc und ein Toter fiele ewig
        // Absturz zwischen den Türmen. Der Quader mit „donotenter“ hält die Wegsuche der Bots davon ab, dort hinunterzuspringen.
        let leere = Set(t.zonen.indices.filter { art($0) == "vacuumzone" }), pt = t.knoten.filter { leere.contains($0.zonen.1) && $0.zahl > 0 }.flatMap { k in t.verts[k.ecken..<(k.ecken + k.zahl)].map { t.punkte[$0] } }
        // Unreal tötet am Rand der Welt, hier ab 600 Einheiten unter dem tiefsten Wegpunkt.
        let tief = pt.first.map { e in (pt.reduce(e) { simd_min($0, $1) }, pt.reduce(e) { simd_max($0, $1) }) } ?? (weit ? (grenze.0, V3(grenze.1.x, grenze.1.y, grenze.0.z + 1400)) : nil)
        if let (a, b) = tief { _ = z.brush(kiste(a, b), 0x200000, "textures/common/donotenter") }
        z.teile.append(.init(min: simd_max(lo, grenze.0), max: simd_min(hi, grenze.1), flaechen: 0..<z.flaechen.count, brushes: 0..<z.brushes.count))
        // Jede Fläche steht in allen Blättern, an die sie grenzt.
        func verteile(_ f: Int, _ pt: [V3], _ n: V3, _ k: Int, _ von: Int) {
            guard k >= 0 else { if let b = frei[von] { z.blaetter[b].flaechen.append(f) }; return }
            let q = t.knoten[k], d = pt.map { simd_dot(q.n, $0) - q.d }, a = d.min()!, b = d.max()!, auf = a > -0.1 && b < 0.1
            if auf ? simd_dot(n, q.n) > 0 : b > 0.1 { verteile(f, pt, n, q.vorn, 2*k) }
            if auf ? simd_dot(n, q.n) <= 0 : a < -0.1 { verteile(f, pt, n, q.hinten, 2*k + 1) }
        }
        for f in nr where f >= 0 { verteile(f, z.flaechen[f].punkte, z.flaechen[f].normale, 0, -1) }
        // Minimal schiefe Wände (Rückwände der Türme auf Facing Worlds) landen dabei nur auf der festen Seite und blieben unsichtbar. Für sie zählt, was knapp vor ihnen liegt.
        func blatt(_ q: V3) -> Int? { var k = 0, von = -1; while k >= 0 { let n = t.knoten[k], vorn = simd_dot(n.n, q) >= n.d; von = 2*k + (vorn ? 0 : 1); k = vorn ? n.vorn : n.hinten }; return frei[von] }
        let gezeigt = Set(z.blaetter.flatMap(\.flaechen))
        for f in nr where f >= 0 && !gezeigt.contains(f) {
            let q = z.flaechen[f], m = q.punkte.reduce(V3(), +) / Float(q.punkte.count)
            for b in Set(([m] + q.punkte.map { $0 + (m - $0) * 0.1 }).compactMap { blatt($0 + q.normale) }) { z.blaetter[b].flaechen.append(f) }
        }
        // Leuchtbilder, die frei in der Luft stehen: die Wurmlöcher der Teleporter. Der Shader dreht sie zum Betrachter.
        for a in dinge where a.w.zahl("Style") == 3 && a.w.zahl("DrawType") == 1 {
            guard let i = a.w.objekt("Texture"), p.voll(i).lowercased().contains("worm") else { continue }
            let (name, m, _) = stoff(i), r = m.x * (a.w.komma("DrawScale") ?? 1) * mass / 2, q = ort(a.w), n = V3(-1, 0, 0)
            let ecken = [V3(0, r, r), V3(0, -r, r), V3(0, -r, -r), V3(0, r, -r)].map { q + $0 }
            z.flaechen.append(.init(shader: name, normale: n, punkte: ecken, st: [SIMD2(0, 0), SIMD2(1, 0), SIMD2(1, 1), SIMD2(0, 1)])); verteile(z.flaechen.count - 1, ecken, n, 0, -1)
        }
        // Nicht im Original: Auf den oberen Ring von Radikus führt sonst kein Weg. Die Öffnung in der Mitte ist für ein Sprungfeld zu eng, darum versetzt das Feld den Spieler senkrecht nach oben.
        let aufstieg: V3? = name == "dmradikus" ? V3(360, -200, 333) : nil
        if let f = aufstieg {
            let r: Float = 28, h = f.z + 1.5, ecken: [V3] = [V3(f.x - r, f.y - r, h), V3(f.x - r, f.y + r, h), V3(f.x + r, f.y + r, h), V3(f.x + r, f.y - r, h)]
            z.flaechen.append(.init(shader: "textures/u1/spacefx_worm3a", normale: V3(0, 0, 1), punkte: ecken, st: [SIMD2(0, 0), SIMD2(0, 1), SIMD2(1, 1), SIMD2(1, 0)])); verteile(z.flaechen.count - 1, ecken, V3(0, 0, 1), 0, -1)
        }
        z.teile[0].flaechen = 0..<z.flaechen.count

        func fest(_ q: V3) -> Bool { var k = 0, leer = t.aussen; while k >= 0 { let n = t.knoten[k], teilt = n.zahl > 0 && n.flags & 0x21 == 0; if simd_dot(n.n, q) >= n.d { leer = leer || teilt; k = n.vorn } else { leer = leer && !teilt; k = n.hinten } }; return !leer }
        let boden = z.flaechen.filter { $0.licht != nil && $0.normale.z > 0.5 }
        z.gitterLicht = { fest($0) ? nil : Q1Karte.bodenlicht(boden, $0) }

        // Dinge
        let kraft = aera != "ut" ? -950 : dinge.compactMap { $0.art == "zoneinfo" ? $0.w.vektor("ZoneGravity")?.z : nil }.filter { $0 < 0 }.max() ?? -950   // shortcut: eine Schwerkraft je Map, Unreal kennt eine je Zone. In den alten Maps gilt eine andere nur in kleinen Schwebezonen
        var o = [("classname", "worldspawn"), ("message", dinge.first { $0.art == "levelinfo" }?.w.name("Title")?.replacingOccurrences(of: "\"", with: "") ?? ""), ("era_step", "20"), ("gravity", "\(Int(-kraft / 950 * 800))")], aus = Q3Bau.eintrag(o)
        func schreib(_ e: [(String, String)]) { aus += Q3Bau.eintrag(e) }
        func punkt(_ q: V3) -> String { "\(Int(q.x.rounded())) \(Int(q.y.rounded())) \(Int(q.z.rounded()))" }
        func winkel(_ w: [String: [Int: UPaket.Wert]]) -> String { "\(Int((-Float(w.dreh("Rotation")?.y ?? 0) / 65536 * 360).rounded()))" }
        /// Unsichtbarer Kasten als Auslöser.
        func ausloeser(_ n: String, _ a: V3, _ b: V3, _ mehr: [(String, String)]) {
            let s = z.brushes.count; guard z.brush(kiste(a, b), Q3Bau.fest) != nil else { return }
            z.teile.append(.init(min: a, max: b, flaechen: 0..<0, brushes: s..<z.brushes.count)); schreib([("classname", n), ("model", "*\(z.teile.count - 1)")] + mehr)
        }
        if let a = aufstieg {
            ausloeser("trigger_teleport", a - V3(18, 18, 0), a + V3(18, 18, 18), [("target", "ring")])
            schreib([("classname", "misc_teleporter_dest"), ("targetname", "ring"), ("origin", punkt(V3(a.x, a.y, 718))), ("angle", "150")])
        }
        /// Baut das Teil eines Movers an der Stelle `hub` und liefert seine Grenzen.
        @discardableResult func bewegt(_ w: [String: [Int: UPaket.Wert]], _ x: UPaket.Export, _ i: Int, _ hub: V3, _ mehr: SIMD3<Int> = .zero) throws -> (V3, V3)? {
            func skala(_ n: String) -> V3 { if case .bytes(let o, let l)? = w[n]?[0], l >= 12 { p.vek(o) } else { V3(repeating: 1) } }
            let r = ((aera == "dx" ? w.dreh("BaseRot") : nil) ?? w.dreh("Rotation") ?? SIMD3()) &+ mehr, g = Float(r.y) * .pi / 32768, eben = simd_float3x3(columns: (V3(cos(g), sin(g), 0), V3(-sin(g), cos(g), 0), V3(0, 0, 1))), dreh = aera != "ut" ? simd_float3x3(columns: (Self.voll(r, V3(1, 0, 0)), Self.voll(r, V3(0, 1, 0)), Self.voll(r, V3(0, 0, 1)))) : eben
            let m = welt * simd_float3x3(diagonal: skala("PostScale")) * dreh * simd_float3x3(diagonal: skala("MainScale")), weg = welt * ((w.vektor("BasePos") ?? w.vektor("Location") ?? V3()) + hub) - m * (w.vektor("PrePivot") ?? V3())
            let mt = versetzt(try teil(x), m, weg), s = z.brushes.count, f = z.flaechen.count
            _ = try flaechen(mt, i + 1); let ecken = mt.knoten.filter { $0.zahl > 0 }.flatMap { k in mt.verts[k.ecken..<(k.ecken + k.zahl)].map { mt.punkte[$0] } }   // unbenutzte Punkte der Liste machten Teile von 1998 viel zu groß, mit ihnen den Auslöser der Aufzüge
            guard let e0 = ecken.first else { return nil }
            let lo = ecken.reduce(e0) { simd_min($0, $1) }, hi = ecken.reduce(e0) { simd_max($0, $1) }; _ = try gehe(mt, 0, -1, kiste(lo - 8, hi + 8), true, 0, false, false, 0)
            z.teile.append(.init(min: lo, max: hi, flaechen: f..<z.flaechen.count, brushes: s..<z.brushes.count)); return (lo, hi)
        }
        /// Das zuletzt gebaute Teil fährt als Tür um `hub`
        func tuer(_ hub: V3, _ zeit: Float, _ lo: V3, _ hi: V3, _ w: [String: [Int: UPaket.Wert]], _ mehr: [(String, String)]) {
            let r = welt * hub, l = simd_length(r), n = r / l, winkel = n.z > 0.99 ? "0 -1 0" : n.z < -0.99 ? "0 -2 0" : "\(-asin(n.z) * 180 / .pi) \(atan2(n.y, n.x) * 180 / .pi) 0"
            schreib([("classname", "func_door"), ("model", "*\(z.teile.count - 1)"), ("angles", winkel), ("lip", "\(simd_dot(simd_abs(n), hi - lo + 2) - l)"), ("speed", "\(Int(l / zeit))"), ("wait", "\(w.komma("StayOpenTime") ?? 4)")] + mehr)
        }
        // Warpzonen: Unreal zeigt durch das Tor den Raum dahinter. Hier ist es ein Teleporter mit dem Wurmloch, das im Original auf der Rückwand liegt.
        for i in t.zonen.indices where art(i) == "warpzoneinfo" {
            let w = p.werte(p.exporte[t.zonen[i] - 1]).0, ecken = t.knoten.filter { ($0.zonen.0 == i || $0.zonen.1 == i) && $0.zahl > 0 && t.flaechen[$0.flaeche].flags & 0x4000000 != 0 }.flatMap { k in t.verts[k.ecken..<(k.ecken + k.zahl)].map { t.punkte[$0] } }
            guard let hier = w.name("ThisTag"), let nach = w.name("OtherSideURL"), case .bytes(let o, let l)? = w["WarpCoords"]?[0], l >= 48, let e0 = ecken.first else { continue }
            let tor = welt * p.vek(o); var n = simd_normalize(welt * p.vek(o + 36)); if simd_dot(tor - ort(w), n) < 0 { n = -n }
            let lo = ecken.reduce(e0) { simd_min($0, $1) }, hi = ecken.reduce(e0) { simd_max($0, $1) }, a = lo - n * 8, b = hi - n * 8, c = lo - n * 40, d = hi - n * 40
            ausloeser("trigger_teleport", simd_min(a, c), simd_max(b, d), [("target", nach)])
            schreib([("classname", "misc_teleporter_dest"), ("targetname", hier), ("origin", punkt((lo + hi) / 2 + n * (abs(n.z) > 0.5 ? 48 : 34))), ("angle", "\(Int((atan2(n.y, n.x) * 180 / .pi).rounded()))")])
        }
        for (i, a) in dinge.enumerated() {
            let w = a.w, q = ort(w); if aera == "dx", w.ja("bDeleteMe") { continue }   // im Mehrspieler entfernt
            switch a.art {
            case "playerstart": schreib([("classname", "info_player_deathmatch"), ("origin", punkt(q)), ("angle", winkel(w))])
            case "flagbase": schreib([("classname", "team_CTF_\(w.zahl("Team") ?? 0 == 0 ? "red" : "blue")flag"), ("origin", punkt(q + V3(0, 0, 16)))])
            case "camera" where simd_reduce_min(q - grenze.0) > 64 && simd_reduce_min(grenze.1 - q) > 64: schreib([("classname", "info_player_intermission"), ("origin", punkt(q)), ("angles", "\(-(w.dreh("Rotation")?.x ?? 0) * 360 / 65536) \(winkel(w)) 0")])
            case "teleporter":
                let r = (w.komma("CollisionRadius") ?? 18) * mass * 0.7, h = (w.komma("CollisionHeight") ?? 40) * mass, nach = w.name("URL") ?? "", g = -Float(w.dreh("Rotation")?.y ?? 0) / 32768 * .pi
                // Führt der Teleporter auch zurück, kommt man davor an: Quake 3 schickt jeden, der im Auslöser steht, sofort wieder los, Unreal erst beim nächsten Betreten.
                if let n = w.name("Tag"), n != "Teleporter" { schreib([("classname", "misc_teleporter_dest"), ("targetname", n), ("origin", punkt(nach.isEmpty ? q : q + V3(cos(g), sin(g), 0) * (r + 15) * 1.5)), ("angle", winkel(w))]) }
                if !nach.isEmpty { ausloeser("trigger_teleport", q - V3(r, r, h), q + V3(r, r, h), [("target", nach)]) }
            case "kicker" where w.name("KickedClasses") != "Bot":   // die übrigen sind Sprunghilfen für Bots
                let r = (w.komma("CollisionRadius") ?? 40) * mass * 0.8, h = (w.komma("CollisionHeight") ?? 40) * mass, v = welt * (w.vektor("KickVelocity") ?? V3())
                let nah = dinge.filter { $0.art == "liftexit" }.min { simd_distance(ort($0.w), q) < simd_distance(ort($1.w), q) }?.w.name("LiftTag"), spitze = v.z * v.z / 2 / (-kraft * mass)
                let ziel = dinge.first { $0.art == "jumpspot" && $0.w.name("LiftTag") == nah && nah != nil }.map { ort($0.w) }
                ausloeser("trigger_push", q - V3(r, r, h), q + V3(r, r, h), [("target", "sprung\(i)")]); schreib([("classname", "target_position"), ("targetname", "sprung\(i)"), ("origin", punkt(ziel.map { V3($0.x, $0.y, max($0.z + 90, q.z + spitze)) } ?? q + V3(0, 0, spitze)))])
            case let c where aera == "dx" && (c.hasSuffix("mover") || c == "breakableglass"):
                guard c != "breakableglass", let b = w.objekt("Brush"), b > 0, b <= p.exporte.count else { continue }   // Glas gilt als zerbrochen
                func baue(_ hub: V3, _ dreh: SIMD3<Int> = .zero) throws -> (V3, V3)? { try bewegt(w, p.exporte[b - 1], i, hub, dreh) }
                let n = max(2, w.zahl("NumKeys") ?? 2), halte = (0..<n).map { w.vektor("KeyPos", $0) ?? V3() }, zeit = max(0.1, w.komma("MoveTime") ?? 1), tag = w.name("Tag") ?? "", dreht = w.dreh("KeyRot", 1) ?? .zero
                let oben = halte.max { $0.z < $1.z }!, unten = halte.min { $0.z < $1.z }!, weit = halte[n - 1], schrank = tag.lowercased().hasPrefix("bot")   // in den Schränken warten im Original Roboter
                if c == "elevatormover" {   // shortcut: Ein Aufzug mit drei Halten fährt durch bis ganz oben
                    if let (_, hi) = try baue(oben) { let h = (oben.z - unten.z) * mass; schreib([("classname", "func_plat"), ("model", "*\(z.teile.count - 1)"), ("height", "\(Int(h))"), ("speed", "\(Int(max(120, h / zeit)))"), ("lip", "8")]); _ = hi }
                } else if simd_length(weit) > 16, !schrank { if let (lo, hi) = try baue(V3()) { tuer(weit, zeit, lo, hi, w, tag == "" || c == tag.lowercased() ? [] : [("team", tag)]) }
                } else if try baue(V3(), schrank ? .zero : dreht) != nil { schreib([("classname", "func_static"), ("model", "*\(z.teile.count - 1)")]) }   // Drehtüren stehen offen, Gitter vor Schächten bleiben zu
            case "mover":
                let lift = w.name("InitialState")?.hasPrefix("StandOpen") ?? true   // alles andere ist eine Tür. shortcut: sie fährt gerade zum letzten Halt, nötig erst mit einer Tür, die um die Ecke fährt
                guard let b = w.objekt("Brush"), b > 0, b <= p.exporte.count, let hub = w.vektor("KeyPos", lift ? 1 : max(1, (w.zahl("NumKeys") ?? 2) - 1)), lift ? hub.z > 32 : simd_length(hub) > 16 else {
                    if aera == "u1", let b = w.objekt("Brush"), b > 0, b <= p.exporte.count, try bewegt(w, p.exporte[b - 1], i, V3()) != nil { schreib([("classname", "func_static"), ("model", "*\(z.teile.count - 1)")]) }   // Klappen im Boden, die sich nur drehen, bleiben zu
                    continue
                }
                guard let (lo, hi) = try bewegt(w, p.exporte[b - 1], i, lift ? hub : V3()) else { continue }
                let zeit = w.komma("MoveTime") ?? 1
                if !lift {   // die Tür geht beim Näherkommen auf, auch wenn man im Original auf sie schießen musste
                    tuer(hub, zeit, lo, hi, w, []); continue
                }
                schreib([("classname", "func_plat"), ("model", "*\(z.teile.count - 1)"), ("height", "\(Int(hub.z * mass))"), ("speed", "\(Int(hub.z * mass / zeit))")])
            case let c where aera == "dx" && Self.wareDx[c] == nil:   // Einrichtung: das Modell zeichnet Quake 3 selbst, zum Anstoßen steht ein Kasten da, so breit wie der Fuß
                for n in c == "autoturret" ? ["AutoTurretBase", "AutoTurretGun"] : [c] {
                    guard let m = try? u.netz("DeusExDeco." + n) else { continue }
                    let r = w.dreh("Rotation") ?? .zero, s = mass * (w.komma("DrawScale") ?? 1), pt = m.punkte(0).map { e -> V3 in let v = Self.voll(r, V3(e.x, -e.y, e.z)); return V3(v.x, -v.y, v.z) * s }; guard let e0 = pt.first else { continue }
                    let name = "deko_\(n.lowercased())_\(r.x & 65535)_\(r.y & 65535)_\(Int(s * 100))"; try deko(name, m, pt)
                    let unten = pt.map(\.z).min()!, oben = pt.map(\.z).max()!, fuss = pt.filter { $0.z < unten + (oben - unten) * 0.2 }, klein = ["light", "keypad", "switch", "button", "camera", "turret", "pillow"].contains { c.contains($0) }
                    let a = klein ? V3(repeating: -1) : simd_min(fuss.reduce(e0) { simd_min($0, $1) }, V3(100, 100, unten)), b = klein ? V3(repeating: 1) : V3(fuss.map(\.x).max()!, fuss.map(\.y).max()!, oben), von = z.brushes.count
                    guard z.brush(kiste(a, b), Q3Bau.fest) != nil else { continue }; z.teile.append(.init(min: a, max: b, flaechen: 0..<0, brushes: von..<z.brushes.count))
                    schreib([("classname", "func_static"), ("model", "*\(z.teile.count - 1)"), ("model2", "gen/dx/\(name).md3"), ("origin", punkt(q))])
                }
            default:
                guard let (n, menge, pause) = (aera == "dx" ? Self.wareDx : aera == "u1" ? Self.ware98 : Self.ware)[a.art], !n.isEmpty else { continue }
                let oben = a.art.hasSuffix("bot") ? nil : Fund.haengt(q, fest), r = w.dreh("Rotation") ?? .zero
                o = [("classname", n), ("origin", punkt(oben ?? q + V3(0, 0, a.art == "repairbot" ? 0 : 16))), ("angles", Fund.winkel { Self.voll(r, $0) }), ("wait", "\(pause)")] + Fund.gun(aera == "dx" ? 17 : aera == "u1" ? 13 : 4, a.art); if oben != nil { o.append(("spawnflags", "1")) }   // 1: schwebt. Roboter stehen in niedrigen Nischen
                if aera == "dx" { o.append(("reach", "24")) }   // im Original greift man mit der Hand in Schränke und Nischen, hier berührt der Körper
                if let menge { o.append(("count", "\(menge)")) }; if a.art.hasSuffix("shieldbelt") { o.append(("tier", "5")) }; schreib(o)   // armorTier_t
            }
        }
        if let (a, b) = tief { ausloeser("trigger_hurt", a, b, [("dmg", "10000"), ("spawnflags", "8")]) }
        z.objekte = aus
        return (z.datei(), try himmelAuge.map { try himmel(t, zone($0), $0) })
    }
    /// Name in Quake 3, Menge, Sekunden bis zur Wiederkehr
    private static let ware: [String: (String, Int?, Int)] = ["ut_eightball": ("weapon_rocketlauncher", nil, 30), "ut_flakcannon": ("weapon_shotgun", nil, 30), "ut_biorifle": ("weapon_grenadelauncher", nil, 30), "sniperrifle": ("weapon_railgun", nil, 30), "shockrifle": ("weapon_lightning", nil, 30), "pulsegun": ("weapon_plasmagun", nil, 30), "minigun2": ("weapon_machinegun", nil, 30), "ripper": ("weapon_shotgun", nil, 30), "warheadlauncher": ("weapon_bfg", nil, 60),
        "rocketpack": ("ammo_rockets", nil, 30), "flakammo": ("ammo_shells", nil, 30), "bioammo": ("ammo_grenades", nil, 30), "bulletbox": ("ammo_slugs", nil, 30), "shockcore": ("ammo_lightning", nil, 30), "pammo": ("ammo_cells", nil, 30), "miniammo": ("ammo_bullets", nil, 30), "bladehopper": ("ammo_shells", nil, 30),
        "medbox": ("item_health", 20, 20), "healthvial": ("item_health_small", 5, 30), "healthpack": ("item_health_mega", nil, 100), "armor2": ("item_armor_body", nil, 30), "thighpads": ("item_armor_combat", nil, 30), "ut_shieldbelt": ("item_armor_body", 150, 60), "udamage": ("item_quad", nil, 120), "ut_jumpboots": ("item_haste", nil, 60), "ut_invisibility": ("item_invis", nil, 120)]

    /// Dasselbe für die Maps von 1998. Verstärker der Dispersion Pistol, Dämpfer und Lampen kennt Quadverse nicht
    private static let ware98: [String: (String, Int?, Int)] = ["eightball": ("weapon_rocketlauncher", nil, 30), "flakcannon": ("weapon_shotgun", nil, 30), "gesbiorifle": ("weapon_grenadelauncher", nil, 30), "rifle": ("weapon_railgun", nil, 30), "asmd": ("weapon_lightning", nil, 30), "stinger": ("weapon_plasmagun", nil, 30), "minigun": ("weapon_machinegun", nil, 30), "razorjack": ("weapon_shotgun", nil, 30), "automag": ("ammo_bullets", nil, 30),
        "rocketcan": ("ammo_rockets", nil, 30), "flakbox": ("ammo_shells", nil, 30), "flakshellammo": ("ammo_shells", 1, 30), "sludge": ("ammo_grenades", nil, 30), "rifleammo": ("ammo_slugs", nil, 30), "rifleround": ("ammo_slugs", 1, 30), "asmdammo": ("ammo_lightning", nil, 30), "stingerammo": ("ammo_cells", nil, 30), "shellbox": ("ammo_bullets", nil, 30), "clip": ("ammo_bullets", 20, 30), "razorammo": ("ammo_shells", nil, 30),
        "health": ("item_health", 20, 20), "nalifruit": ("item_health_small", 5, 5), "bandages": ("item_health_small", 5, 5), "superhealth": ("item_health_mega", nil, 100), "armor": ("item_armor_body", nil, 30), "kevlarsuit": ("item_armor_combat", nil, 30), "asbestossuit": ("item_armor_combat", 50, 30), "toxinsuit": ("item_armor_combat", 50, 30), "shieldbelt": ("item_armor_body", 100, 60), "powershield": ("item_armor_body", 200, 100),
        "amplifier": ("item_quad", nil, 90), "jumpboots": ("item_haste", nil, 30), "invisibility": ("item_invis", nil, 100)]
    /// Dasselbe für Deus Ex. Nahkampfwaffen und Dietriche liegen dort auch herum, die braucht hier niemand
    private static let wareDx: [String: (String, Int?, Int)] = ["weapongepgun": ("weapon_rocketlauncher", nil, 30), "weaponsawedoffshotgun": ("weapon_shotgun", nil, 30), "weaponassaultshotgun": ("weapon_shotgun", nil, 30), "weaponrifle": ("weapon_railgun", nil, 30), "weaponminicrossbow": ("weapon_lightning", nil, 30), "weaponflamethrower": ("weapon_lightning", nil, 30), "weaponplasmarifle": ("weapon_plasmagun", nil, 30),
        "weaponassaultgun": ("weapon_machinegun", nil, 30), "weaponpistol": ("weapon_machinegun", nil, 30), "weaponstealthpistol": ("weapon_machinegun", nil, 30), "weaponlaw": ("weapon_bfg", nil, 60), "weaponlam": ("weapon_grenadelauncher", nil, 30), "weapongasgrenade": ("ammo_grenades", nil, 30), "weaponempgrenade": ("ammo_cells", nil, 30),
        "ammocrate": ("ammo_bullets", nil, 20), "ammo20mm": ("ammo_grenades", nil, 30), "ammorocketwp": ("ammo_rockets", nil, 30), "ammorocket": ("ammo_rockets", nil, 30), "ammoshell": ("ammo_shells", nil, 30), "ammo3006": ("ammo_slugs", nil, 30), "ammoplasma": ("ammo_cells", nil, 30), "ammo10mm": ("ammo_bullets", nil, 30), "ammo762mm": ("ammo_bullets", nil, 30), "ammonapalm": ("ammo_lightning", nil, 30), "ammodartpoison": ("ammo_lightning", nil, 30),
        "medkit": ("item_health", nil, 30), "medicalbot": ("item_health_mega", nil, 90), "bioelectriccell": ("item_armor_combat", nil, 30), "repairbot": ("item_armor_body", nil, 60), "adaptivearmor": ("item_invis", nil, 120),
        "weaponshuriken": ("", nil, 0), "weaponcombatknife": ("", nil, 0), "weaponcrowbar": ("", nil, 0), "weaponbaton": ("", nil, 0), "weaponsword": ("", nil, 0), "weaponnanosword": ("", nil, 0), "weaponprod": ("", nil, 0), "weaponpeppergun": ("", nil, 0), "multitool": ("", nil, 0), "lockpick": ("", nil, 0)]
    /// Drehung eines Movers um alle drei Achsen (Unreal: Rollen, Neigen, Gieren)
    private static func voll(_ r: SIMD3<Int>, _ v: V3) -> V3 {
        let f = Float.pi / 32768, (sp, cp) = (sin(Float(r.x) * f), cos(Float(r.x) * f)), (sy, cy) = (sin(Float(r.y) * f), cos(Float(r.y) * f)), (sr, cr) = (sin(Float(r.z) * f), cos(Float(r.z) * f))
        return V3(cp * cy, cp * sy, sp) * v.x + V3(sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp) * v.y + V3(-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp) * v.z
    }

    // MARK: Licht

    /// Unreal speichert je Lampe nur, welche Punkte sie erreicht, Farbe und Abfall rechnet es beim Zeichnen.
    private func lichtkarte(_ t: Teil, _ s: Flaeche, _ l: Schatten, _ lampen: [Int: Lampe], hell: V3) -> [V3] {
        var c = [V3](repeating: V3(), count: max(1, l.w * l.h)); let n = simd_normalize(t.vektoren[s.normale]), o = t.punkte[s.ort], m = simd_float3x3(rows: [t.vektoren[s.u], t.vektoren[s.v], n]); guard abs(m.determinant) > 1e-6, l.w > 0, l.h > 0 else { return c }
        let q = m.inverse, breit = (l.w + 7) / 8; var i = l.lampen, ort = l.ort
        while l.ort >= 0, t.lampen.indices.contains(i), t.lampen[i] != 0, ort + breit * l.h <= t.bits.count {
            defer { i += 1; ort += breit * l.h }; guard let a = lampen[t.lampen[i]] else { continue }
            func an(_ x: Int, _ y: Int) -> Float { let x = max(0, min(l.w - 1, x)), y = max(0, min(l.h - 1, y)); return t.bits[ort + y * breit + x / 8] >> UInt8(x % 8) & 1 != 0 ? 1 : 0 }
            for y in 0..<l.h { for x in 0..<l.w {
                let schatten = (an(x, y) * 4 + 2 * (an(x - 1, y) + an(x + 1, y) + an(x, y - 1) + an(x, y + 1)) + an(x - 1, y - 1) + an(x + 1, y - 1) + an(x - 1, y + 1) + an(x + 1, y + 1)) / 16; if schatten == 0 { continue }
                let punkt = o + q * V3(l.start.x + Float(x) * l.schritt.x, l.start.y + Float(y) * l.schritt.y, 0); var weg = a.ort - punkt
                if a.effekt == 17 { weg.z = 0 }   // Zylinder
                let d = simd_length(weg) / a.radius; if d >= 1 { continue }
                var k = (1 - d * d) * schatten
                if a.effekt != 13, a.effekt != 17 { k *= max(0, simd_dot(simd_normalize(a.ort - punkt), n)) }
                if a.effekt == 8 || a.effekt == 12 { let w = simd_dot(simd_normalize(punkt - a.ort), a.richtung), r = 1 - a.kegel; k *= max(0, min(1, (w - r) / max(0.01, 1 - r) * 2)) }
                c[y * l.w + x] += a.farbe * k
            } }
        }
        return c.map { simd_min($0 * 1.6, V3(repeating: 1)) }.map { v in let h = max(v.x, v.y, v.z, 0.001); return Self.gedeckelt(simd_max(v / h * powf(h, 0.7) * 200, V3(repeating: 10)), hell) }
    }

    /// Ab 128 zeigt die Engine jede Textur doppelt so hell. Heller Stein (der rote Turm auf Facing Worlds) wäre dann nur noch weiß,
    /// deshalb nähert sich eine Fläche im Mittel höchstens 85 % der vollen Helligkeit. Bis 70 % bleibt das Licht, wie es ist.
    static func gedeckelt(_ v: V3, _ hell: V3) -> V3 {
        let w = v * min(1, 127.5 / v.max()), z = (w / 127.5 * hell).max()
        return z <= 0.7 ? v : w * ((0.7 + 0.15 * (1 - expf((0.7 - z) / 0.15))) / z)
    }

    /// Mittlere Farbe einer Textur, 1 = wie gespeichert ganz weiß, mal zwei wegen der doppelten Helligkeit
    private static func mittel(_ b: Bild) -> V3 {
        var s = V3(), n: Float = 0
        for c in b.px where c >= 0 { let f = Int(c) * 3; s += V3(Float(Unreal.palette[f]), Float(Unreal.palette[f + 1]), Float(Unreal.palette[f + 2])); n += 1 }
        return s / max(1, n) / 127.5
    }

    // MARK: Himmel

    /// Der Himmel ist in Unreal ein kleiner Raum mit eigener Kamera. Quake 3 bekommt sechs Bilder davon.
    private func himmel(_ t: Teil, _ zone: Int, _ auge: V3) throws -> [Bild] {
        struct Wand { let n: V3, d: Float, p: [V3], u: V3, v: V3, o: V3, pan: SIMD2<Float>, bild: Bild, durch: Bool, maske: Bool }
        let nebel = Set(t.knoten.compactMap { k in k.zonen.1 == zone && k.zahl >= 3 && t.flaechen[k.flaeche].flags & 4 != 0 ? t.flaechen[k.flaeche].bild : nil })
        let w = try t.knoten.compactMap { k -> Wand? in
            guard k.zonen.1 == zone, k.zahl >= 3 else { return nil }; let s = t.flaechen[k.flaeche]; if s.flags & 0x81 != 0 || s.flags & 4 == 0 && nebel.contains(s.bild) { return nil }   // Nebel ohne Durchsicht sind Rückseiten, die man im Original nicht sieht
            return Wand(n: k.n, d: k.d, p: t.verts[k.ecken..<(k.ecken + k.zahl)].map { t.punkte[$0] }, u: t.vektoren[s.u], v: t.vektoren[s.v], o: t.punkte[s.ort], pan: s.versatz, bild: try u.bild(p, s.bild, bis: 512, maske: s.flags & 2 != 0), durch: s.flags & 4 != 0, maske: s.flags & 2 != 0)
        }
        // rt lf bk ft up dn, Blickrichtung und die Achsen des Bildes nach rechts und unten
        let seiten: [(V3, V3, V3)] = [(V3(1, 0, 0), V3(0, -1, 0), V3(0, 0, -1)), (V3(-1, 0, 0), V3(0, 1, 0), V3(0, 0, -1)), (V3(0, 1, 0), V3(1, 0, 0), V3(0, 0, -1)), (V3(0, -1, 0), V3(-1, 0, 0), V3(0, 0, -1)), (V3(0, 0, 1), V3(0, -1, 0), V3(1, 0, 0)), (V3(0, 0, -1), V3(0, -1, 0), V3(-1, 0, 0))], g = 512
        return seiten.map { s in
            var b = Bild(g, g)
            for y in 0..<g { for x in 0..<g {
                let r = s.0 + s.1 * ((Float(x) + 0.5) / Float(g) * 2 - 1) + s.2 * ((Float(y) + 0.5) / Float(g) * 2 - 1); var treffer: [(Float, V3, Bool)] = []
                for q in w {
                    let nenner = simd_dot(q.n, r); if abs(nenner) < 1e-6 { continue }; let a = (q.d - simd_dot(q.n, auge)) / nenner; if a <= 0 { continue }
                    let h = auge + r * a; var links = false, rechts = false
                    for i in q.p.indices { let k = simd_dot(simd_cross(q.p[(i + 1) % q.p.count] - q.p[i], h - q.p[i]), q.n); if k > 0 { links = true } else if k < 0 { rechts = true } }; if links && rechts { continue }
                    let tu = (simd_dot(h - q.o, q.u) + q.pan.x) / q.bild.weltW, tv = (simd_dot(h - q.o, q.v) + q.pan.y) / q.bild.weltH, i = Int((tv - tv.rounded(.down)) * Float(q.bild.h)) % q.bild.h * q.bild.w + Int((tu - tu.rounded(.down)) * Float(q.bild.w)) % q.bild.w
                    let c = q.bild.px[i]; if c < 0 { continue }; let f = Int(c) * 3; var farbe = V3(Float(Unreal.palette[f]), Float(Unreal.palette[f + 1]), Float(Unreal.palette[f + 2]))
                    if aera == "dx", abs(q.n.z) > 0.9, r.z > 0 { let k = simd_clamp((r.z / simd_length(r) - 0.16) / 0.35, 0, 1); farbe *= k }   // Die Wolkendecke hört vor dem Horizont auf. Auf Maps ohne Häuser davor sähe man die Kante
                    treffer.append((a, farbe, q.durch))
                }
                var summe = V3(); for q in treffer.sorted(by: { $0.0 < $1.0 }) { summe += q.1; if !q.2 { break } }
                let c = simd_min(summe, V3(repeating: 255)); b.px[y * g + x] = Unreal.farbe(Int(c.x), Int(c.y), Int(c.z))
            } }
            return b
        }
    }
}
