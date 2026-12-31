import Foundation
#if canImport(simd)
import simd
#endif

/// Rechnet eine Map aus Unreal Tournament 2004 um. Der Raumbaum gibt nur noch die groben Räume vor, das meiste steckt in platzierten Bauteilen (StaticMesh).
/// Die Räume bringen fertige Lichtkarten mit, die Bauteile eine Farbe je Ecke.
struct UT4Karte {
    struct Knoten { var n: V3, d: Float; let flags: Int, flaeche: Int, hinten: Int, vorn: Int, zonen: (Int, Int), zahl: Int, teil: Int, erste: Int }
    struct Ecke { let ort: V3, st: SIMD2<Float>, licht: SIMD2<Float> }
    struct Teil { var knoten: [Knoten] = [], flags: [Int] = [], zonen: [Int] = [], abschnitte: [(ecken: [Ecke], stoff: Int, seite: Int)] = [], seiten: [Bild] = [], aussen = false }
    /// Ein Material der Map: woher das Bild kommt, wie es gezeichnet wird und wie viele Einheiten eine Wiederholung misst
    struct Stoff { let voll: String, grund: String, art: Unreal.Mischung, ecken: Bool; var mass = SIMD2<Float>(128, 128) }
    typealias Werte = [String: [Int: UPaket.Wert]]
    static let mass = Importer.mass4
    static let welt = simd_float3x3(diagonal: V3(mass, -mass, mass))   // Unreal rechnet mit linker Hand, y kippt
    let p: UPaket, u: Unreal

    let name: String   // jede Map braucht ihren eigenen Shader für den Himmel
    init(_ p: UPaket, _ u: Unreal, _ name: String) { self.p = p; self.u = u; self.name = name }

    func teil(_ p: UPaket, _ e: UPaket.Export) throws -> Teil {
        var o = p.werte(e).1 + 41, t = Teil(); let ende = e.ort + e.laenge
        func weiter(_ n: Int) throws { o += n; guard n >= 0, o <= ende else { throw p.kaputt } }
        for g in [12, 12] { try weiter(g * p.anzahl(&o)) }
        for _ in 0..<(try p.anzahl(&o)) {
            let n = p.vek(o), d = p.f32(o + 12), f = p.b(o + 24); try weiter(25); _ = p.ci(&o); let s = p.ci(&o), h = p.ci(&o), v = p.ci(&o); for _ in 0..<3 { _ = p.ci(&o) }
            t.knoten.append(Knoten(n: n, d: d, flags: f, flaeche: s, hinten: h, vorn: v, zonen: (p.b(o + 16), p.b(o + 17)), zahl: p.b(o + 18), teil: p.i32(o + 27), erste: p.i32(o + 31))); try weiter(39)
        }
        for _ in 0..<(try p.anzahl(&o)) { _ = p.ci(&o); t.flags.append(p.u32(o)); o += 4; for _ in 0..<6 { _ = p.ci(&o) }; try weiter(20) }
        for _ in 0..<(try p.anzahl(&o)) { _ = p.ci(&o); _ = p.ci(&o) }
        let zonen = p.i32(o + 4); try weiter(8); guard (0...64).contains(zonen) else { throw p.kaputt }; for _ in 0..<zonen { t.zonen.append(p.ci(&o)); try weiter(20) }
        _ = p.ci(&o); for g in [25, 4] { try weiter(g * p.anzahl(&o)) }
        for _ in 0..<(try p.anzahl(&o)) { for _ in 0..<3 { _ = p.ci(&o) }; try weiter(8) }
        for _ in 0..<(try p.anzahl(&o)) { _ = p.ci(&o) }
        t.aussen = p.i32(o) != 0; try weiter(8)
        for _ in 0..<(try p.anzahl(&o)) {
            let n = try p.anzahl(&o), a = o; try weiter(40 * n + 4); let s = p.ci(&o), seite = p.i32(o + 8); try weiter(12)
            t.abschnitte.append(((0..<n).map { let q = a + 40 * $0; return Ecke(ort: p.vek(q), st: SIMD2(p.f32(q + 12), p.f32(q + 16)), licht: SIMD2(p.f32(q + 20), p.f32(q + 24))) }, s, seite))
        }
        for _ in 0..<(try p.anzahl(&o)) {   // welche Lampe welchen Punkt erreicht, steckt schon fertig verrechnet in den Seiten
            for _ in 0..<7 { _ = p.ci(&o) }; try weiter(100); for _ in 0..<(try p.anzahl(&o)) { _ = p.ci(&o); try weiter(p.anzahl(&o) + 28) }; _ = p.ci(&o); try weiter(4)
        }
        for _ in 0..<(try p.anzahl(&o)) {
            _ = p.ci(&o); try weiter(4 * p.anzahl(&o) + 12 + 4); let l = try p.anzahl(&o), a = o; try weiter(l + 4); try weiter(p.anzahl(&o)); let art = p.b(o), w = p.i32(o + 1), h = p.i32(o + 5); try weiter(13)
            guard l > 0, (1...4096).contains(w), (1...4096).contains(h) else { throw p.kaputt }; t.seiten.append(try u.dxt(p, a, w, h, art, l))
        }
        return t
    }
    private func versetzt(_ t: Teil, _ m: simd_float3x3, _ weg: V3) -> Teil {
        var z = t; let q = m.inverse.transpose
        for i in z.knoten.indices { let k = t.knoten[i], n = simd_normalize(q * k.n); z.knoten[i].n = n; z.knoten[i].d = simd_dot(n, m * (k.n * k.d) + weg) }
        return z
    }
    /// Skalierung, Drehung und Ort eines Dings. Punkte eines Bauteils laufen durch `m * p + weg`.
    private func lage(_ w: Werte, _ dazu: V3 = V3()) -> (m: simd_float3x3, weg: V3) {
        let s = (w.vektor("DrawScale3D") ?? V3(repeating: 1)) * (w.komma("DrawScale") ?? 1), m = Self.welt * simd_float3x3(Pose.dreh(w.dreh("Rotation") ?? SIMD3())) * simd_float3x3(diagonal: s)
        return (m, Self.welt * ((w.vektor("BasePos") ?? w.vektor("Location") ?? V3()) + dazu) - m * (w.vektor("PrePivot") ?? V3()))
    }
    static func lot(_ p: [V3]) -> V3 { (1..<(p.count - 1)).reduce(V3()) { $0 + simd_cross(p[$1] - p[0], p[$1 + 1] - p[0]) } }
    /// Fasst Dreiecke in derselben Ebene zu gewölbten Vielecken zusammen. Sonst besteht ein fein unterteiltes Bauteil aus Tausenden Körpern, und bspc verkraftet nur 131072 Seiten je Map.
    static func vielecke(_ dreiecke: [[V3]]) -> [[V3]] {
        func k(_ a: V3, _ b: V3) -> [SIMD3<Int32>] { [a, b].map { SIMD3<Int32>(($0 * 8).rounded(.toNearestOrAwayFromZero)) } }
        var p: [[V3]?] = dreiecke.filter { simd_length(lot($0)) >= 8 }, wer: [[SIMD3<Int32>]: Int] = [:]   // Kante mit ihrer Laufrichtung -> Vieleck
        for i in p.indices {
            var q = p[i]!, e = 0
            while e < q.count {
                let a = q[e], b = q[(e + 1) % q.count], n = simd_normalize(lot(q)); e += 1
                guard let j = wer[k(b, a)], j != i, let r = p[j], r.count + q.count <= 14, simd_dot(simd_normalize(lot(r)), n) > 0.9995, r.allSatisfy({ abs(simd_dot(n, $0 - a)) < 0.25 }), let s = r.indices.first(where: { k(r[$0], r[($0 + 1) % r.count]) == k(b, a) }) else { continue }
                var m = q.indices.map { q[(e + $0) % q.count] } + (2..<r.count).map { r[(s + $0) % r.count] }   // von b um q herum bis a, dann um r herum
                m = m.indices.filter { x in let v = m[(x + m.count - 1) % m.count], w = m[(x + 1) % m.count]; return simd_length(simd_cross(m[x] - v, w - m[x])) > 0.01 * simd_length(w - v) }.map { m[$0] }
                guard m.count >= 3, m.indices.allSatisfy({ x in let w = m[(x + 1) % m.count]; return simd_dot(simd_cross(w - m[x], m[(x + 2) % m.count] - w), n) > 0 }) else { continue }
                p[j] = nil; q = m; e = 0
            }
            p[i] = q; for e in q.indices { wer[k(q[e], q[(e + 1) % q.count])] = i }
        }
        return p.compactMap { $0 }
    }
    static func kiste(_ a: V3, _ b: V3) -> [Ebene] { (0..<3).flatMap { k -> [Ebene] in var e = D3(); e[k] = 1; return [Ebene(n: -e, d: -Double(a[k])), Ebene(n: e, d: Double(b[k]))] } }

    func alsQ3() throws -> (karte: Bytes, himmel: [Bild]?, stoffe: [String: Stoff]) {
        guard let e = p.exporte.filter({ p.klasse($0) == "Model" }).max(by: { $0.laenge < $1.laenge }) else { throw p.kaputt }
        let t = versetzt(try teil(p, e), Self.welt, V3()); guard !t.knoten.isEmpty else { throw p.kaputt }
        let dinge = p.exporte.filter { !["Model", "Polys", "Texture", "Palette", "Brush", "StaticMesh", "StaticMeshInstance", "Light", "ReachSpec", "PathNode", "InventorySpot"].contains(p.klasse($0)) }.map { (art: p.klasse($0).lowercased(), w: p.werte($0).0) }.filter { $0.w.vektor("Location") != nil || $0.art.hasSuffix("info") || $0.art.hasSuffix("volume") }   // Grendelkeep trägt eine gelöschte Kopie ohne Orte mit sich
        func ort(_ w: Werte) -> V3 { Self.welt * (w.vektor("Location") ?? V3()) }
        let himmelZone = t.zonen.indices.first { t.zonen[$0] > 0 && t.zonen[$0] <= p.exporte.count && p.klasse(p.exporte[t.zonen[$0] - 1]) == "SkyZoneInfo" }
        func wo(_ q: V3) -> (fest: Bool, zone: Int) {
            var k = 0, leer = t.aussen, zone = 0
            while k >= 0 { let n = t.knoten[k], teilt = n.zahl > 0 && n.flags & 0x21 == 0; if simd_dot(n.n, q) >= n.d { leer = leer || teilt; zone = n.zonen.1; k = n.vorn } else { leer = leer && !teilt; zone = n.zonen.0; k = n.hinten } }
            return (!leer, zone)
        }

        // Stoffe: Name im Spiel sagt, wie gezeichnet wird. _v Licht je Ecke, _m mit Löchern, _g mit Deckkraft, _a leuchtet auf den Hintergrund
        var z = Q3Bau(), stoffe: [String: (name: String, bild: Bild)?] = [:], bilder: [String: Stoff] = [:], masse: [String: SIMD3<Float>] = [:]
        func stoff(_ p: UPaket, _ i: Int, _ ecken: Bool) -> (name: String, bild: Bild)? {
            let k = "\(p.datei.path)|\(i)|\(ecken)"; if let s = stoffe[k] { return s }
            var z: (String, Bild)?
            if let r = u.textur(p, i), let j = r.p.exporte.firstIndex(where: { $0.ort == r.e.ort }), let art = u.mischung(p, i), let b = try? u.bild(r.p, j + 1, bis: 256, maske: true) {
                let voll = r.p.datei.deletingPathExtension().lastPathComponent + "." + r.p.voll(j + 1), grund = Self.kurz(voll), n = grund + (ecken ? "_v" : "") + (art == .licht ? "_a" : art == .glas ? "_g" : art == .maske && b.px.contains(-1) ? "_m" : "")
                bilder[n] = Stoff(voll: voll, grund: grund, art: n.hasSuffix("_m") || art != .maske ? art : .dicht, ecken: ecken); z = (n, b)
            }
            stoffe[k] = .some(z); return z
        }

        // Räume
        struct Dreieck { let a: V3, b: V3, c: V3, st: [SIMD2<Float>], farbe: [V3], bild: Bild, durch: Bool }
        var hinten: [Dreieck] = [], hell: [SIMD2<Int32>: [(z: Float, farbe: V3)]] = [:]   // Himmelsraum; Licht auf dem Boden für Figuren und Waren
        func merke(_ q: V3, _ c: V3) { hell[SIMD2(Int32((q.x / 64).rounded(.down)), Int32((q.y / 64).rounded(.down))), default: []].append((q.z, c)) }
        var lo = V3(repeating: 1e9), hi = V3(repeating: -1e9)
        for k in t.knoten where k.zahl >= 3 && t.flags.indices.contains(k.flaeche) && t.abschnitte.indices.contains(k.teil) {
            let s = t.abschnitte[k.teil], flags = t.flags[k.flaeche]; guard k.erste >= 0, k.erste + k.zahl <= s.ecken.count, flags & 1 == 0 else { continue }
            var ec = Array(s.ecken[k.erste..<(k.erste + k.zahl)]); let himmel = flags & 0x80 != 0
            var kreuz = V3(); let roh = ec.map { Self.welt * $0.ort }; for i in 1..<(roh.count - 1) { kreuz += simd_cross(roh[i] - roh[0], roh[i + 1] - roh[0]) }
            if simd_length(kreuz) < 0.01 { continue }; if simd_dot(kreuz, k.n) > 0 { ec.reverse() }
            let pt = ec.map { Self.welt * $0.ort }, m = himmel ? nil : stoff(p, s.stoff, false); if !himmel, m == nil { continue }
            if let h = himmelZone, k.zonen.1 == h {
                if let m { for i in 1..<(pt.count - 1) { hinten.append(.init(a: pt[0], b: pt[i], c: pt[i + 1], st: [ec[0].st, ec[i].st, ec[i + 1].st], farbe: [], bild: m.bild, durch: m.name.hasSuffix("_a"))) } }; continue
            }
            var f = Q3Bau.Flaeche(shader: m?.name ?? "textures/u4/himmel_" + name, flags: himmel ? Q3Bau.himmel : 0, normale: k.n, punkte: pt, st: ec.map(\.st))
            if !himmel, t.seiten.indices.contains(s.seite) { f.licht = lichtkarte(t.seiten[s.seite], ec.map(\.licht)) }
            if let l = f.licht, k.n.z > 0.5 { for i in pt.indices { let c = l.rgb[min(l.rgb.count - 1, Int(l.luv[i].y) * l.w + Int(l.luv[i].x))]; merke(pt[i], c); merke((pt[i] + pt[0]) / 2, c) } }
            z.flaechen.append(f); for q in pt { lo = simd_min(lo, q); hi = simd_max(hi, q) }
        }
        guard lo.x < hi.x else { throw p.kaputt }
        /// Feste Blätter eines Raumbaums werden Brushes.
        func koerper(_ t: Teil, _ inhalt: Int, _ k: Int, _ weg: [Ebene], _ leer: Bool, _ zone: Int, _ tiefe: Int) throws {
            guard tiefe < 2000, k < t.knoten.count else { throw p.kaputt }
            if k < 0 { if !leer, himmelZone == nil || zone != himmelZone { _ = z.brush(weg, inhalt) }; return }
            let n = t.knoten[k], e = Ebene(n: D3(n.n), d: Double(n.d)), teilt = n.zahl > 0 && n.flags & 0x21 == 0
            try koerper(t, inhalt, n.vorn, weg + [e.gegen], leer || teilt, n.zonen.1, tiefe + 1); try koerper(t, inhalt, n.hinten, weg + [e], leer && !teilt, n.zonen.0, tiefe + 1)
        }
        try koerper(t, Q3Bau.fest, 0, Self.kiste(lo - 64, hi + 64), t.aussen, 0, 0)

        // Bauteile. Das Grundlicht der Zone steckt in den Lichtkarten schon drin, in den Farben der Ecken nicht.
        let grund = simd_max((dinge.first { $0.art == "zoneinfo" && $0.w.vektor("AmbientVector") != nil }?.w.vektor("AmbientVector") ?? V3()) * 255, V3(repeating: 14))
        var formen: [String: (UPaket, Unreal.Festes, Teil?)?] = [:]
        func form(_ i: Int) throws -> (UPaket, Unreal.Festes, Teil?)? {
            let n = p.voll(i); if let f = formen[n] { return f }; guard let (q, e) = u.objekt(p, i, "StaticMesh") else { formen[n] = .some(nil); return nil }
            let f = try u.festes(q, e), h = f.huelle > 0 && f.huelle <= q.exporte.count ? try teil(q, q.exporte[f.huelle - 1]) : nil; let z = (q, f, h?.knoten.isEmpty == false ? h : nil); formen[n] = z; return z
        }
        func stelle(_ w: Werte, _ dazu: V3 = V3(), fest: Bool, himmel: Bool = false) throws -> (V3, V3)? {
            guard let i = w.objekt("StaticMesh"), let (q, f, huelle) = try form(i) else { return nil }
            let (m, weg) = lage(w, dazu), pt = f.punkte.map { m * $0 + weg }, spiegel = m.determinant < 0; var farbe = [V3](repeating: V3(repeating: 110), count: pt.count)
            if let n = w.objekt("StaticMeshInstance"), n > 0, n <= p.exporte.count { var o = p.werte(p.exporte[n - 1]).1; if try p.anzahl(&o) == pt.count { for k in pt.indices { farbe[k] = Self.licht(V3(Float(p.b(o + 4*k + 2)), Float(p.b(o + 4*k + 1)), Float(p.b(o + 4*k))) + grund) } } }
            if w.ja("bUnlit") { farbe = farbe.map { _ in V3(repeating: 128) } }
            var haeute: [Int] = []; if case .bytes(let a, _)? = w["Skins"]?[0] { var o = a; haeute = try (0..<p.anzahl(&o)).map { _ in p.ci(&o) } }
            for (nr, s) in f.stoffe.enumerated() {
                let eigen = haeute.indices.contains(nr) ? haeute[nr] : 0; guard let st = eigen != 0 ? stoff(p, eigen, true) : stoff(q, s.ref, true) else { continue }
                let dr = f.dreiecke.filter { $0.stoff == nr }
                if himmel { for d in dr { hinten.append(.init(a: pt[d.0], b: pt[d.1], c: pt[d.2], st: [d.0, d.1, d.2].map { SIMD2(f.st[$0].0, f.st[$0].1) }, farbe: w.ja("bUnlit") ? [] : [farbe[d.0], farbe[d.1], farbe[d.2]], bild: st.bild, durch: st.name.hasSuffix("_a"))) }; continue }
                var fl = Q3Bau.Flaeche(shader: st.name, normale: V3(0, 0, 1), punkte: [], st: []), neu: [Int: Int] = [:]; fl.dreiecke = []
                func ab() { if !fl.punkte.isEmpty { z.flaechen.append(fl) }; fl.punkte = []; fl.st = []; fl.farben = []; fl.dreiecke = []; neu = [:] }
                for d in dr {
                    if fl.punkte.count > 990 || fl.dreiecke!.count > 5990 { ab() }
                    for k in spiegel ? [d.0, d.2, d.1] : [d.0, d.1, d.2] {
                        if neu[k] == nil { neu[k] = fl.punkte.count; fl.punkte.append(pt[k]); fl.st.append(SIMD2(f.st[k].0, f.st[k].1)); fl.farben.append(farbe[k]) }
                        fl.dreiecke!.append(neu[k]!)
                    }
                    let e1 = pt[d.1] - pt[d.0], e2 = pt[d.2] - pt[d.0], a1 = SIMD2(f.st[d.1].0 - f.st[d.0].0, f.st[d.1].1 - f.st[d.0].1), a2 = SIMD2(f.st[d.2].0 - f.st[d.0].0, f.st[d.2].1 - f.st[d.0].1), det = a1.x * a2.y - a2.x * a1.y
                    if abs(det) > 1e-6 { let g = simd_length(simd_cross(e1, e2)); masse[st.name, default: .zero] += SIMD3(log(max(0.01, simd_length((e1 * a2.y - e2 * a1.y) / det))), log(max(0.01, simd_length((e2 * a1.x - e1 * a2.x) / det))), 1) * g }
                    let n = simd_cross(e1, e2) * (spiegel ? -1 : 1), g = simd_length(n); if g > 0, abs(n.z) / g > 0.7 { for k in [d.0, d.1, d.2] { merke(pt[k], farbe[k]) } }
                }
                ab()
            }
            guard fest, let e0 = pt.first else { return nil }
            if let huelle { let h = versetzt(huelle, m, weg), a = pt.reduce(e0) { simd_min($0, $1) }, b = pt.reduce(e0) { simd_max($0, $1) }; try koerper(h, Q3Bau.fest, 0, Self.kiste(a - 4, b + 4), h.aussen, -1, 0) }
            else {
                // Fein ausgeformte Bauteile: kleine (Lampen) sind ein Kasten. An größeren halten Kleinteile unter 64 Einheiten Spieler und Schüsse auf, aber bspc übergeht sie, sonst rechnet es Minuten.
                // shortcut: Bots kennen diese Kleinteile nicht, ein Hüllkörper je Bauteil hilft, falls sie daran hängen bleiben
                let v = Self.vielecke(f.dreiecke.filter { f.stoffe[$0.stoff].fest }.map { [pt[$0.0], pt[$0.1], pt[$0.2]] }), mass = v.map { p in p.reduce(Float(0)) { max($0, simd_distance($1, p[0])) } }, zier = mass.filter { $0 < 32 }.count > 60
                let a = pt.reduce(e0) { simd_min($0, $1) }, b = pt.reduce(e0) { simd_max($0, $1) }
                if v.count > 60, simd_reduce_max(b - a) < 90 { _ = z.brush(Self.kiste(a, b), Q3Bau.fest) } else { for (p, k) in zip(v, mass) { z.platte(p, klein: k < 32, zier && k < 64 ? Q3Bau.koerperteil : Q3Bau.fest) } }
            }
            return (pt.reduce(e0) { simd_min($0, $1) }, pt.reduce(e0) { simd_max($0, $1) })
        }
        func an(_ w: Werte, _ n: String) -> Bool { w[n] == nil || w.ja(n) }
        for a in dinge where a.w.objekt("StaticMesh") != nil {
            var w = a.w; if a.art == "xweaponbase", w["DrawScale"] == nil { w["DrawScale"] = [0: .komma(0.5)] }   // die Map nennt nur Abweichungen, 0,5 steht in der Klasse
            let fern = himmelZone != nil && wo(ort(w)).zone == himmelZone, lift = a.art == "mover" && (w.vektor("KeyPos", 1)?.z ?? 0) > 32
            if !["staticmeshactor", "mover", "xweaponbase"].contains(a.art) || lift || w.ja("bHidden") { continue }
            _ = try stelle(w, fest: a.art != "xweaponbase" && an(w, "bCollideActors") && an(w, "bBlockActors") && an(w, "bBlockNonZeroExtentTraces"), himmel: fern)
        }
        for a in dinge where a.art == "blockingvolume" || a.art == "lavavolume" || a.art == "watervolume" {
            guard let b = a.w.objekt("Brush"), b > 0, b <= p.exporte.count else { continue }; let (m, weg) = lage(a.w), h = versetzt(try teil(p, p.exporte[b - 1]), m, weg)
            if h.knoten.isEmpty { continue }; try koerper(h, a.art == "blockingvolume" ? Q3Bau.spielerClip : a.art == "lavavolume" ? Q3Bau.lava : Q3Bau.wasser, 0, Self.kiste(lo - 64, hi + 64), true, -1, 0)
        }
        z.raumbaum()
        z.gitterLicht = { q in
            if wo(q).fest { return nil }; var best: (Float, V3)?
            for r in 0...2 { for y in -r...r { for x in -r...r where max(abs(x), abs(y)) == r { for l in hell[SIMD2(Int32((q.x / 64).rounded(.down)) + Int32(x), Int32((q.y / 64).rounded(.down)) + Int32(y))] ?? [] where l.z <= q.z + 24 && l.z > (best?.0 ?? -1e9) { best = (l.z, l.farbe) } } }; if best != nil { break } }
            return best.map { simd_max($0.1, V3(repeating: 24)) } ?? V3(repeating: 50)
        }

        // Dinge
        var aus = Q3Bau.eintrag([("classname", "worldspawn"), ("message", dinge.first { $0.art == "levelinfo" }?.w.name("Title")?.replacingOccurrences(of: "\"", with: "") ?? ""), ("era_step", "26")])   // MaxStepHeight 35 mal 0,72
        func schreib(_ e: [(String, String)]) { aus += Q3Bau.eintrag(e) }
        func punkt(_ q: V3) -> String { "\(Int(q.x.rounded())) \(Int(q.y.rounded())) \(Int(q.z.rounded()))" }
        func winkel(_ w: Werte) -> String { "\(Int((-Float(w.dreh("Rotation")?.y ?? 0) / 65536 * 360).rounded()))" }
        func ausloeser(_ n: String, _ a: V3, _ b: V3, _ mehr: [(String, String)]) {
            let s = z.brushes.count; guard z.brush(Self.kiste(a, b), Q3Bau.fest) != nil else { return }
            z.teile.append(.init(min: a, max: b, flaechen: 0..<0, brushes: s..<z.brushes.count)); schreib([("classname", n), ("model", "*\(z.teile.count - 1)")] + mehr)
        }
        for (i, a) in dinge.enumerated() {
            let w = a.w, q = ort(w), r = (w.komma("CollisionRadius") ?? 40) * Self.mass * 0.8, h = (w.komma("CollisionHeight") ?? 40) * Self.mass
            switch a.art {
            case "playerstart": schreib([("classname", "info_player_deathmatch"), ("origin", punkt(q)), ("angle", winkel(w))])
            case "xredflagbase", "xblueflagbase": schreib([("classname", "team_CTF_\(a.art == "xredflagbase" ? "red" : "blue")flag"), ("origin", punkt(q + V3(0, 0, 16)))])
            case "camera": schreib([("classname", "info_player_intermission"), ("origin", punkt(q)), ("angles", "\(-(w.dreh("Rotation")?.x ?? 0) * 360 / 65536) \(winkel(w)) 0")])
            case "teleporter":
                if let n = w.name("Tag"), n != "Teleporter" { schreib([("classname", "misc_teleporter_dest"), ("targetname", n), ("origin", punkt(q)), ("angle", winkel(w))]) }
                if let n = w.name("URL"), !n.isEmpty { ausloeser("trigger_teleport", q - V3(r, r, h), q + V3(r, r, h), [("target", n)]) }
            case "utjumppad", "jumppad":   // das Ziel in Quake 3 ist der höchste Punkt der Flugbahn
                let v = w.vektor("JumpVelocity") ?? V3(0, 0, 800), zeit = v.z / 950
                ausloeser("trigger_push", q - V3(r, r, h), q + V3(r, r, h), [("target", "sprung\(i)")]); schreib([("classname", "target_position"), ("targetname", "sprung\(i)"), ("origin", punkt(q + Self.welt * V3(v.x * zeit, v.y * zeit, v.z * zeit / 2)))])
            case "mover":
                guard let hub = w.vektor("KeyPos", 1), hub.z > 32 else { continue }; let s = z.brushes.count, f = z.flaechen.count
                guard let (a, b) = try stelle(w, hub, fest: true) else { continue }; z.teile.append(.init(min: a, max: b, flaechen: f..<z.flaechen.count, brushes: s..<z.brushes.count))
                // Ein Geländer ragt über die Plattform. Als Boden zählt die mittlere Höhe der Flächen, die nach oben zeigen, sonst suchen die Bots den Ausstieg über dem Geländer.
                var boden = SIMD2<Float>(); for t in z.flaechen[f...] { for i in stride(from: 0, to: t.dreiecke?.count ?? 0, by: 3) { let q = (0..<3).map { t.punkte[t.dreiecke![i + $0]] }, n = -Self.lot(q); if n.z > 0.7 * simd_length(n) { boden += SIMD2((q[0].z + q[1].z + q[2].z) / 3, 1) * n.z } } }
                schreib([("classname", "func_plat"), ("model", "*\(z.teile.count - 1)"), ("height", "\(Int(hub.z * Self.mass))"), ("speed", "\(Int(hub.z * Self.mass / (w.komma("MoveTime") ?? 1)))"), ("rail", "\(boden.y > 0 ? max(0, Int(b.z - boden.x / boden.y)) : 0)")])
            default:
                let n = a.art == "xweaponbase" ? p.name(w.objekt("WeaponType") ?? 0).lowercased() : a.art; guard let (name, menge, pause) = Self.ware[n] else { continue }
                var o = [("classname", name), ("origin", punkt(q + V3(0, 0, 16))), ("angle", winkel(w)), ("wait", "\(pause)")] + Fund.gun(6, n); if let menge { o.append(("count", "\(menge)")) }; schreib(o)
            }
        }
        z.objekte = aus; for (n, m) in masse where m.z > 0 { bilder[n]?.mass = SIMD2(exp(m.x / m.z), exp(m.y / m.z)) }
        return (z.datei(), himmelZone == nil ? nil : himmel(hinten.map { ($0.a, $0.b, $0.c, $0.st, $0.farbe, $0.bild, $0.durch) }, ort(dinge.first { $0.art == "skyzoneinfo" }!.w)), bilder)
    }
    /// Name in Quake 3, Menge, Sekunden bis zur Wiederkehr
    private static let ware: [String: (String, Int?, Int)] = ["rocketlauncher": ("weapon_rocketlauncher", nil, 30), "flakcannon": ("weapon_shotgun", nil, 30), "biorifle": ("weapon_grenadelauncher", nil, 30), "sniperrifle": ("weapon_railgun", nil, 30), "classicsniperrifle": ("weapon_railgun", nil, 30), "shockrifle": ("weapon_lightning", nil, 30), "linkgun": ("weapon_plasmagun", nil, 30), "minigun": ("weapon_machinegun", nil, 30), "redeemer": ("weapon_bfg", nil, 60), "painter": ("weapon_bfg", nil, 60),
        "rocketammopickup": ("ammo_rockets", nil, 30), "flakammopickup": ("ammo_shells", nil, 30), "bioammopickup": ("ammo_grenades", nil, 30), "sniperammopickup": ("ammo_slugs", nil, 30), "classicsniperammopickup": ("ammo_slugs", nil, 30), "shockammopickup": ("ammo_lightning", nil, 30), "linkammopickup": ("ammo_cells", nil, 30), "minigunammopickup": ("ammo_bullets", nil, 30), "assaultammopickup": ("ammo_bullets", nil, 30),
        "healthcharger": ("item_health", 25, 30), "minihealthpack": ("item_health_small", 5, 30), "superhealthcharger": ("item_health_mega", nil, 60), "shieldcharger": ("item_armor_combat", nil, 30), "supershieldcharger": ("item_armor_body", nil, 60), "udamagecharger": ("item_quad", nil, 90)]

    /// Name im Spiel. Die Engine erlaubt 63 Zeichen für den ganzen Pfad, lange Namen enden deshalb auf eine Prüfsumme.
    static func kurz(_ voll: String) -> String {
        let n = UTKarte.sauber(voll).dropFirst("textures/ut/".count); if n.count <= 34 { return "textures/u4/" + n }
        return "textures/u4/" + n.prefix(27) + "_" + String(n.utf8.reduce(5381 as UInt32) { $0 &* 33 &+ UInt32($1) } % 1_000_000)
    }

    // MARK: Licht

    /// Unreal verdoppelt das Licht beim Zeichnen, Quake 3 ebenso. Der Rest gleicht nur die dunklen Stellen an.
    private static func licht(_ v: V3) -> V3 { let h = max(v.x, v.y, v.z, 1) / 255; return simd_max(v / (h * 255) * powf(h, 0.85) * 210, V3(repeating: 8)) }
    /// Ausschnitt einer Lichtseite für eine Fläche, höchstens 127 Punkte breit
    private func lichtkarte(_ s: Bild, _ uv: [SIMD2<Float>]) -> Q3Bau.Licht {
        let q = uv.map { $0 * SIMD2(Float(s.w), Float(s.h)) - 0.5 }, grenze = SIMD2(Float(s.w - 1), Float(s.h - 1)), a = simd_clamp(q.reduce(q[0]) { simd_min($0, $1) }.rounded(.down), .zero, grenze), b = simd_clamp(q.reduce(q[0]) { simd_max($0, $1) }.rounded(.up), a, grenze)
        let w = Int(b.x - a.x) + 1, h = Int(b.y - a.y) + 1, g = max(1, (max(w, h) + 126) / 127), nw = (w + g - 1) / g + (g > 1 ? 1 : 0), nh = (h + g - 1) / g + (g > 1 ? 1 : 0)
        let rgb = (0..<nw * nh).map { i -> V3 in let c = Int(s.px[min(s.h - 1, Int(a.y) + min(h - 1, i / nw * g)) * s.w + min(s.w - 1, Int(a.x) + min(w - 1, i % nw * g))]) * 3; return c < 0 ? V3(repeating: 8) : Self.licht(V3(Float(Unreal.palette[c]), Float(Unreal.palette[c + 1]), Float(Unreal.palette[c + 2]))) }
        if rgb.allSatisfy({ simd_distance($0, rgb[0]) < 3 }) { return .init(w: 2, h: 2, rgb: Array(repeating: rgb[0], count: 4), luv: uv.map { _ in .zero }) }   // eintönig, meist hinter Bauteilen versteckt
        return .init(w: nw, h: nh, rgb: rgb, luv: q.map { simd_clamp(($0 - a) / Float(g), .zero, SIMD2(Float(nw - 1), Float(nh - 1))) })
    }

    // MARK: Himmel

    /// Farbe zwischen vier Bildpunkten. nil: durchsichtig
    static func weich(_ b: Bild, _ st: SIMD2<Float>) -> V3? {
        func punkt(_ x: Int, _ y: Int) -> V3? { let f = Int(b.px[(y % b.h + b.h) % b.h * b.w + (x % b.w + b.w) % b.w]) * 3; return f < 0 ? nil : V3(Float(Unreal.palette[f]), Float(Unreal.palette[f + 1]), Float(Unreal.palette[f + 2])) }
        let u = (st.x - st.x.rounded(.down)) * Float(b.w), v = (st.y - st.y.rounded(.down)) * Float(b.h); guard let mitte = punkt(Int(u), Int(v)) else { return nil }
        let x = Int((u - 0.5).rounded(.down)), y = Int((v - 0.5).rounded(.down)), a = u - 0.5 - Float(x), c = v - 0.5 - Float(y)
        let oben = (punkt(x, y) ?? mitte) * (1 - a) + (punkt(x + 1, y) ?? mitte) * a, unten = (punkt(x, y + 1) ?? mitte) * (1 - a) + (punkt(x + 1, y + 1) ?? mitte) * a
        return oben * (1 - c) + unten * c
    }

    private static func gleichzeitig(_ n: Int, _ tu: (Int) -> Void) {
        #if os(WASI)
        for i in 0..<n { tu(i) }
        #else
        DispatchQueue.concurrentPerform(iterations: n, execute: tu)
        #endif
    }
    /// Der Himmel ist ein eigener kleiner Raum mit Kamera. Quake 3 bekommt sechs Bilder davon.
    private func himmel(_ d: [(V3, V3, V3, [SIMD2<Float>], [V3], Bild, Bool)], _ auge: V3) -> [Bild] {
        let seiten: [(V3, V3, V3)] = [(V3(1, 0, 0), V3(0, -1, 0), V3(0, 0, -1)), (V3(-1, 0, 0), V3(0, 1, 0), V3(0, 0, -1)), (V3(0, 1, 0), V3(1, 0, 0), V3(0, 0, -1)), (V3(0, -1, 0), V3(-1, 0, 0), V3(0, 0, -1)), (V3(0, 0, 1), V3(0, -1, 0), V3(1, 0, 0)), (V3(0, 0, -1), V3(0, -1, 0), V3(-1, 0, 0))], g = 512
        var z = [Int16](repeating: 0, count: 6 * g * g)
        z.withUnsafeMutableBufferPointer { ziel in nonisolated(unsafe) let ziel = ziel; Self.gleichzeitig(6 * g) { zeile in
            let s = seiten[zeile / g]
            for x in 0..<g {
                let r = s.0 + s.1 * ((Float(x) + 0.5) / Float(g) * 2 - 1) + s.2 * ((Float(zeile % g) + 0.5) / Float(g) * 2 - 1); var treffer: [(Float, V3, Bool)] = []
                for q in d {
                    let e1 = q.1 - q.0, e2 = q.2 - q.0, h = simd_cross(r, e2), a = simd_dot(e1, h); if abs(a) < 1e-6 { continue }
                    let k = auge - q.0, u = simd_dot(k, h) / a; if u < 0 || u > 1 { continue }; let c = simd_cross(k, e1), v = simd_dot(r, c) / a; if v < 0 || u + v > 1 { continue }; let t = simd_dot(e2, c) / a; if t <= 0 { continue }
                    let st = q.3[0] * (1 - u - v) + q.3[1] * u + q.3[2] * v, b = q.5; guard var farbe = Self.weich(b, st) else { continue }; if q.4.count == 3 { farbe *= (q.4[0] * (1 - u - v) + q.4[1] * u + q.4[2] * v) / 128 }; treffer.append((t, farbe, q.6))
                }
                var summe = V3(); for q in treffer.sorted(by: { $0.0 < $1.0 }) { summe += q.1; if !q.2 { break } }
                let c = simd_clamp(summe + Float((x & 1) * 2 + (x ^ zeile) & 1) * 2 - 3, V3(), V3(repeating: 255))   // Raster gegen Stufen, die Palette hat 32 je Farbe
                ziel[zeile * g + x] = Unreal.farbe(Int(c.x), Int(c.y), Int(c.z))
            }
        } }
        return (0..<6).map { k in var b = Bild(g, g); b.px = Array(z[(k * g * g)..<((k + 1) * g * g)]); return b }
    }
}
