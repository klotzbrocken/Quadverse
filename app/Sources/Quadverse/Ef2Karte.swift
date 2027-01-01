import Foundation
#if canImport(simd)
import simd
#endif

/// Map aus Elite Force II. Das Format ist bis auf die Reihenfolge das von Quake 3. Spieler sind dort 96 Einheiten hoch statt 56, deshalb schrumpft die ganze Map.
struct Ef2Karte {
    static let mass: Float = 0.65
    struct Ecke { var p: V3, st: (Float, Float), lm: (Float, Float) = (0, 0), n = V3(0, 0, 1), rgba = SIMD4<UInt8>(repeating: 255) }
    /// Was die Kamera im Himmelsraum sieht, in den Einheiten des Originals
    struct Himmelsteil { let stoff: String, licht: Importer.LichtE, karte: Int, ecken: [Ecke], tri: [Int] }

    let d: Bytes, w: Wolf, id: String, titel: String; private let l: [(Int, Int)]
    /// Shader der Map: Name in der Map -> Name im Original, und ob das Licht in den Ecken steckt
    private(set) var stoffe: [String: (String, Bool)] = [:], himmelsteile: [Himmelsteil] = [], auge = V3(), drehung: Float = 0

    init(_ w: Wolf, _ id: String, _ titel: String) throws {
        self.w = w; self.id = id; self.titel = titel; d = try w.lies("maps/\(id).bsp"); let d = d; l = (0..<24).map { (d.i32(12 + 8 * $0), d.i32(16 + 8 * $0)) }
        guard d.starts(with: Bytes("EF2!".utf8)), d.i32(4) == 20, l.allSatisfy({ $0.0 >= 0 && $0.1 >= 0 && $0.0 + $0.1 <= d.count }) else { throw ImportFehler(text: "Elite Force II: \(id) is damaged.") }
    }
    private func vek(_ o: Int) -> V3 { V3(d.f32(o), d.f32(o + 4), d.f32(o + 8)) }
    func eintraege() -> [[String: String]] { Q3Bau.objekte(d.name(l[16].0, l[16].1)) }
    static func ort(_ e: [String: String]) -> V3? { let o = (e["origin"] ?? "").split(separator: " ").compactMap { Float($0) }; return o.count == 3 ? V3(o[0], o[1], o[2]) : nil }
    static func name(_ n: String, ecken: Bool) -> String { "textures/ef/" + (n.hasPrefix("textures/") ? String(n.dropFirst(9)) : n.hasPrefix("models/") ? "m/" + n.dropFirst(7) : n) + (ecken ? "_v" : "") }

    /// Dreiecke einer gewölbten Fläche, vier Stufen je Stück
    private static func gewoelbt(_ e: [Ecke], _ pw: Int, _ ph: Int) -> ([Ecke], [Int]) {
        guard pw > 2, ph > 2, e.count >= pw * ph else { return ([], []) }; var z: [Ecke] = [], tri: [Int] = []; let w = (pw - 1) / 2 * 4 + 1, h = (ph - 1) / 2 * 4 + 1
        for y in 0..<h { for x in 0..<w {
            let a = min(x / 4, (pw - 1) / 2 - 1), b = min(y / 4, (ph - 1) / 2 - 1), u = Float(x - 4 * a) / 4, v = Float(y - 4 * b) / 4, fu = [(1 - u) * (1 - u), 2 * u * (1 - u), u * u], fv = [(1 - v) * (1 - v), 2 * v * (1 - v), v * v]; var s = Ecke(p: V3(), st: (0, 0))
            for j in 0..<3 { for i in 0..<3 { let q = e[(2 * b + j) * pw + 2 * a + i], g = fu[i] * fv[j]; s.p += q.p * g; s.st.0 += q.st.0 * g; s.st.1 += q.st.1 * g; s.lm.0 += q.lm.0 * g; s.lm.1 += q.lm.1 * g } }
            s.rgba = e[(2 * b + 1) * pw + 2 * a + 1].rgba; z.append(s); if x > 0, y > 0 { let i = y * w + x; tri += [i, i - 1, i - w, i - w, i - 1, i - w - 1] }
        } }
        return (z, tri)
    }

    /// Ein Modell, das in der Map steht, als Flächen mit fertigen Punkten
    private func bauteil(_ e: [String: String]) throws -> [(String, [V3], [(Float, Float)], [Int])] {
        guard let o = Self.ort(e), let m = e["model"], m.hasSuffix(".tik"), let t = try? w.tiki("models/" + m) else { return [] }; let r = try w.rumpf(t), k = t.mass * (Float(e["scale"] ?? "") ?? 1)
        let wi = (e["angles"] ?? "0 \(e["angle"] ?? "0") 0").split(separator: " ").compactMap { Float($0) }, dreh = Pose(q: simd_quatf(Wolf.achsen(wi.count == 3 ? V3(wi[0], wi[1], wi[2]) : V3()).transpose), t: o)
        let a = (t.folgen[(e["anim"] ?? "").lowercased()] ?? t.folgen["open"] ?? t.folgen["idle"]).flatMap { try? w.bewegung($0) }, lage = r.lage(a, m.contains("tricorder") ? 999 : 0)   // der Tricorder steht aufgeklappt da
        return r.flaechen.compactMap { f in guard !f.tri.isEmpty, !t.weg.contains(f.name), let s = t.stoffe[f.name], !s.hasSuffix("notexture") else { return nil }; return (s, r.punkte(f, lage).map { dreh.act($0 * k) }, f.st, f.tri) }
    }

    static let waren: [String: (String, Int)] = [
        "weapons_federation-photon-launcher": ("weapon_rocketlauncher", 30), "weapons_federation-assault-rifle": ("weapon_shotgun", 30), "weapons_federation-burst-rifle": ("weapon_plasmagun", 30), "weapons_attrexian-rifle": ("weapon_plasmagun", 30), "weapons_federation-i-mod": ("weapon_lightning", 30), "weapons_klingon-tetryon": ("weapon_lightning", 30),
        "weapons_federation-grenade-launcher": ("weapon_grenadelauncher", 30), "weapons_federation-sniper-rifle": ("weapon_railgun", 30), "weapons_romulan-radgun": ("weapon_bfg", 60),
        "item_armor_large-shield": ("item_armor_body", 60), "item_armor_medium-shield": ("item_armor_combat", 30), "item_armor_small-shield": ("item_armor_shard", 20), "item_health_large-hypospray": ("item_health_large", 30), "item_health_small-hypospray": ("item_health", 20),
        "item_powerup_strength": ("item_quad", 120), "item_powerup_regen": ("item_regen", 120), "item_powerup_speed": ("item_haste", 90), "item_holdable_transporter": ("holdable_teleporter", 60), "item_rune_ammoregen": ("item_health_mega", 60)]
    /// Dort füllt jede Kiste alle Waffen eines Volkes, hier bekommt reihum jede Waffe ihre eigene
    static let kisten: [(String, [String])] = [("item_ammo_fed", ["ammo_rockets", "ammo_shells", "ammo_cells", "ammo_slugs", "ammo_bullets"]), ("item_ammo_plasma", ["ammo_lightning", "ammo_grenades", "ammo_cells"]), ("item_ammo_idryll", ["ammo_cells", "ammo_lightning"])]

    mutating func alsQ3() throws -> Bytes {
        let d = d, l = l, id = id, k = Self.mass; func zahl(_ t: Int, _ g: Int) -> Int { l[t].1 / g }
        var schatten = Bytes(), nummern: [String: Int] = [:]
        func shader(_ n: String, _ flaeche: Int, _ inhalt: Int) -> Int { let k = "\(n)|\(flaeche)|\(inhalt)"; if let i = nummern[k] { return i }; schatten.text(n, 64); schatten.le32(flaeche); schatten.le32(inhalt); nummern[k] = nummern.count; return nummern.count - 1 }
        // Manche Bits bedeuten in Quake 3 etwas anderes: Metall und Gitter klingen dort beide nach Metall, und was dort nur Schüsse aufhält, ist hier fest
        let alt = (0..<zahl(0, 76)).map { i -> (name: String, f: Int, c: Int) in let o = l[0].0 + 76 * i, f = d.i32(o + 64), c = d.i32(o + 68); return (Wolf.sauber(d.name(o, 64)), f & 0x64bf | (f & 0x120000 != 0 ? 0x1000 : 0), c & 0x00010039 | (c & 0x80000 != 0 ? 1 : 0)) }   // ohne DETAIL, sonst fehlt den Wegen der Bots der Boden

        // Blätter und der Raum, in dem der Himmel steht
        struct Blatt { var cluster: Int, min: V3, max: V3, fl: [Int], br: [Int] }
        var blatt = (0..<zahl(10, 48)).map { i -> Blatt in let o = l[10].0 + 48 * i; func p(_ q: Int) -> V3 { V3(Float(d.i32(q)), Float(d.i32(q + 4)), Float(d.i32(q + 8))) }
            return Blatt(cluster: d.i32(o), min: p(o + 8), max: p(o + 20), fl: (0..<d.i32(o + 32)).map { d.i32(l[9].0 + 4 * (d.i32(o + 36) + $0)) }, br: (0..<d.i32(o + 44)).map { d.i32(l[8].0 + 4 * (d.i32(o + 40) + $0)) }) }
        func ebene(_ i: Int) -> (V3, Float) { (vek(l[1].0 + 16 * i), d.f32(l[1].0 + 16 * i + 12)) }
        /// Alle Blätter, in die ein Kasten ragt
        func blaetter(_ a: V3, _ b: V3) -> [Int] {
            var offen = [0], z: [Int] = []
            while let k = offen.popLast() {
                if k < 0 { z.append(-1 - k); continue }; let o = l[11].0 + 36 * k, (n, a0) = ebene(d.i32(o)), m = (a + b) / 2, h = (b - a) / 2, s = simd_dot(n, m) - a0, r = simd_dot(simd_abs(n), h) + 1
                if s > -r { offen.append(d.i32(o + 4)) }; if s < r { offen.append(d.i32(o + 8)) }
            }
            return z
        }
        // Was nur zu den anderen Teamspielen gehört, bleibt weg: Bomben, Kontrollpunkte, die Kammern der Spezialisten
        let dinge = eintraege().filter { e in let c = (e["classname"] ?? "").lowercased(); return !(c.hasPrefix("item_mp_") && c != "item_mp_weapon-spawn-base") && c != "item_ctf_flagbase-one" && c != "item_ctf_oneflag" && !(e["spawnpoint_type"] ?? "").hasPrefix("specialty") }, vb = d.i32(l[17].0 + 4)
        func sieht(_ p: V3) -> Set<Int> { var z = Set<Int>(); for c in Set(blaetter(p, p).map { blatt[$0].cluster }) where c >= 0 { let o = l[17].0 + 8 + vb * c; for x in 0..<d.i32(l[17].0) where d[o + x >> 3] >> UInt8(x & 7) & 1 != 0 { z.insert(x) } }; return z }
        let kamera = dinge.first { $0["classname"] == "script_skyorigin" }; auge = kamera.flatMap(Self.ort) ?? V3(); let himmel = kamera == nil ? [] : sieht(auge); drehung = id == "dm_quarterdeck" ? 45 : 0   // steht im Skript der Map

        // Flächen
        func ecke(_ i: Int) -> Ecke { let e = l[6].0 + 48 * i; return Ecke(p: vek(e), st: (d.f32(e + 12), d.f32(e + 16)), lm: (d.f32(e + 40), d.f32(e + 44)), n: vek(e + 20), rgba: SIMD4(d[e + 32], d[e + 33], d[e + 34], d[e + 35])) }
        var ecken = Bytes(), zeiger = Bytes(), flaechen = Bytes(), zf = 0, ze = 0, zi = 0
        func schreibe(_ n: String, _ f: Int, _ c: Int, _ art: Int, _ p: [Ecke], _ t: [Int], _ lm: Int, _ kachel: [Int] = [0, 0, 0, 0], _ normale: V3 = V3(), _ pw: Int = 0, _ ph: Int = 0) -> Int {
            for x in [shader(n, f, c), -1, art, ze, p.count, zi, t.count, lm] + kachel { flaechen.le32(x) }; for v in [V3(), V3(), V3(), normale] { for i in 0..<3 { flaechen.f(v[i]) } }; flaechen.le32(pw); flaechen.le32(ph)
            for e in p { for i in 0..<3 { ecken.f(e.p[i] * k) }; for x in [e.st.0, e.st.1, e.lm.0, e.lm.1] { ecken.f(x) }; for i in 0..<3 { ecken.f(e.n[i]) }; for i in 0..<4 { ecken.append(e.rgba[i]) } }
            t.forEach { zeiger.le32($0) }; ze += p.count; zi += t.count; zf += 1; return zf - 1
        }
        // Licht an einem Ort: aus den Leuchtkarten der Umgebung gemittelt. Ein eigenes Lichtgitter hat das Format nicht
        var feld: [SIMD3<Int32>: [(V3, V3)]] = [:]; func fach(_ p: V3) -> SIMD3<Int32> { SIMD3<Int32>((p / 128).rounded(.down)) }
        func leuchtet(_ lm: Int, _ s: Float, _ t: Float) -> V3 { let q = l[2].0 + 49152 * lm + 3 * (max(0, min(127, Int(t * 128))) * 128 + max(0, min(127, Int(s * 128)))); return V3(Float(d[q]), Float(d[q + 1]), Float(d[q + 2])) }
        func hell(_ p: V3) -> V3 {
            let m = fach(p); var s = V3(), g: Float = 0
            for r in 1...3 { for z in -r...r { for y in -r...r { for x in -r...r { for (o, c) in feld[m &+ SIMD3(Int32(x), Int32(y), Int32(z))] ?? [] { let w = o - p, a = 1 / (simd_dot(w, w) + 2500); s += c * a; g += a } } } }; if g > 0 { return s / g } }
            return V3(repeating: 60)
        }
        // Aufzüge: dort Türen, die nach oben fahren, sobald jemand in den Auslöser an ihrem Fuß tritt. Quake 3 zeichnet sie oben, und nur als Aufzug kennen die Bots den Weg hinauf
        let gerufen = Set(dinge.filter { $0["classname"] == "trigger_multiple" }.compactMap { $0["target"] }); var hub: [Int: Float] = [:]
        for e in dinge where e["classname"] == "func_door" && e["angle"] == "-1" && gerufen.contains(e["targetname"] ?? "-") { if let n = Int((e["model"] ?? "").dropFirst()) { let q = l[15].0 + 40 * n; hub[n] = vek(q + 12).z - vek(q).z - (Float(e["lip"] ?? "") ?? 8) } }
        var teile: [Int: V3] = [:]; for e in dinge { if let m = e["model"], m.hasPrefix("*"), let n = Int(m.dropFirst()), n > 0 { teile[n] = (Self.ort(e) ?? V3()) + V3(0, 0, hub[n] ?? 0) } }   // Bauteile liegen um ihren eigenen Ursprung, hier rücken sie an ihren Platz
        var weg = [V3](repeating: V3(), count: zahl(5, 132)); for (n, v) in teile { let o = l[15].0 + 40 * n; for i in 0..<d.i32(o + 28) { weg[d.i32(o + 24) + i] = v } }
        // Leitern: Dort klettert man in einem Auslöser, Quake 3 kennt Leitern an der Oberfläche (8). Das bekommt alles, was in den Auslöser ragt: der unsichtbare Körper, die Sprossen und die Holme
        let leitern = dinge.filter { $0["classname"] == "trigger_ladder" }.compactMap { e -> (V3, V3)? in guard let m = Int((e["model"] ?? "").dropFirst()), let o = Self.ort(e) else { return nil }; let q = l[15].0 + 40 * m; return (vek(q) + o - 12, vek(q + 12) + o + 12) }
        func ragtHinein(_ a: V3, _ b: V3) -> Bool { leitern.contains { u, v in (0..<3).allSatisfy { a[$0] < v[$0] && b[$0] > u[$0] } } }
        let leer = Set((0..<zahl(5, 132)).filter { d.i32(l[5].0 + 132 * $0 + 24) == 0 && d.i32(l[5].0 + 132 * $0 + 8) != 2 || alt[d.i32(l[5].0 + 132 * $0)].name == "textures/notexture" || alt[d.i32(l[5].0 + 132 * $0)].f & 0x84 == 0x80 })
        let imHimmel = Set(blatt.filter { himmel.contains($0.cluster) }.flatMap(\.fl))
        for i in 0..<zahl(5, 132) {
            let o = l[5].0 + 132 * i, sh = alt[d.i32(o)], art = d.i32(o + 8) == 5 ? 3 : d.i32(o + 8), lm = d.i32(o + 28), oben = sh.f & 4 != 0; var p = (0..<d.i32(o + 16)).map { ecke(d.i32(o + 12) + $0) }; for j in p.indices { p[j].p += weg[i] }
            // Art 5 ist Gelände: ein Dreiecksnetz, das Quake 3 nur unter der Nummer 3 kennt
            let t = (0..<d.i32(o + 24)).map { d.i32(l[7].0 + 4 * (d.i32(o + 20) + $0)) }, pw = d.i32(o + 96), ph = d.i32(o + 100), n = oben ? "textures/ef/himmel_" + id : Self.name(sh.name, ecken: lm < 0)
            if !oben, sh.f & 0x80 != 0 || sh.name == "textures/notexture" || d.i32(l[0].0 + 76 * d.i32(o) + 68) & 64 != 0 { _ = schreibe("nichts", 0x80, 0, 3, [], [], -3); continue }   // Nebel (64) hat kein Bild. Die Nummern der übrigen Flächen bleiben
            if !oben { stoffe[n] = (sh.name, lm < 0) }
            if imHimmel.contains(i), !oben { let (e, q) = art == 2 ? Self.gewoelbt(p, pw, ph) : (p, t); himmelsteile.append(.init(stoff: sh.name, licht: lm < 0 ? .ecken : .karte, karte: lm, ecken: e, tri: q)) }
            if lm >= 0, !oben, 49152 * (lm + 1) <= l[2].1 {
                if art == 1 {   // jeder vierte Lichtpunkt, seine Lage steht in der Fläche
                    let a = vek(o + 48) + weg[i], u = vek(o + 60), v = vek(o + 72); for y in stride(from: 1, to: max(2, d.i32(o + 44)), by: 4) { for x in stride(from: 1, to: max(2, d.i32(o + 40)), by: 4) { let q = a + u * Float(x) + v * Float(y) + vek(o + 84) * 8; feld[fach(q), default: []].append((q, leuchtet(lm, (Float(d.i32(o + 32) + x) + 0.5) / 128, (Float(d.i32(o + 36) + y) + 0.5) / 128))) } }
                } else { for e in p { let q = e.p + e.n * 8; feld[fach(q), default: []].append((q, leuchtet(lm, e.lm.0, e.lm.1))) } }
            }
            let klettern = art == 2 && !p.isEmpty && ragtHinein(p.reduce(p[0].p) { simd_min($0, $1.p) }, p.reduce(p[0].p) { simd_max($0, $1.p) })
            _ = schreibe(n, sh.f | (klettern ? 8 : 0), sh.c, art, p, t, lm < 0 ? -3 : lm, (0..<4).map { d.i32(o + 32 + 4 * $0) }, vek(o + 84), pw, ph)
        }

        // Körper unverändert, nur kleiner. Die der Bauteile rücken an ihren Platz
        var ebenen = Bytes(), zp = zahl(1, 16), seiten = Bytes(), brushes = Bytes(); for i in 0..<zp { let (n, a) = ebene(i); for j in 0..<3 { ebenen.f(n[j]) }; ebenen.f(a * k) }
        var wohin = [V3?](repeating: nil, count: zahl(13, 12)); for (n, v) in teile { let o = l[15].0 + 40 * n; for i in 0..<d.i32(o + 36) { wohin[d.i32(o + 32) + i] = v } }; let bauteile = Set(wohin.indices.filter { wohin[$0] != nil })
        // Körper der Leitern, siehe oben
        var kletter = Set<Int>()
        for b in wohin.indices where alt[d.i32(l[13].0 + 12 * b + 8)].c & Q3Bau.spielerClip != 0 {
            let s = d.i32(l[13].0 + 12 * b + 4), n = d.i32(l[13].0 + 12 * b); guard n >= 6 else { continue }; let k = (0..<6).map { ebene(d.i32(l[12].0 + 8 * (s + $0) + 4)).1 }   // die ersten sechs Seiten sind der Kasten
            if ragtHinein(V3(-k[0], -k[2], -k[4]), V3(k[1], k[3], k[5])) { kletter.formUnion(s..<(s + n)) }
        }
        for i in 0..<zahl(12, 8) { let o = l[12].0 + 8 * i; seiten.le32(d.i32(o + 4)); let s = alt[d.i32(o)]; seiten.le32(shader("b", s.f | (kletter.contains(i) ? 8 : 0), s.c)) }
        for b in wohin.indices {
            let o = l[13].0 + 12 * b, sh = alt[d.i32(o + 8)], erste = d.i32(o + 4), viele = d.i32(o); for x in [erste, viele, shader("b", sh.f, sh.c)] { brushes.le32(x) }
            if let v = wohin[b], v != V3() { for s in erste..<(erste + viele) { let (n, a) = ebene(d.i32(l[12].0 + 8 * s + 4)); for j in 0..<3 { ebenen.f(n[j]) }; ebenen.f((a + simd_dot(n, v)) * k); var q = Bytes(); q.le32(zp); seiten.replaceSubrange((8 * s)..<(8 * s + 4), with: q); zp += 1 } }
        }
        for i in blatt.indices { blatt[i].br.removeAll { bauteile.contains($0) || alt[d.i32(l[13].0 + 12 * $0 + 8)].c == 0 }; if himmel.contains(blatt[i].cluster) { blatt[i].fl = [] }; blatt[i].fl.removeAll { leer.contains($0) } }

        // Einrichtung: Pulte und Sessel der Brücke, Sockel der Waffen, die Tricorder auf den Sprungfeldern. Was im Himmelsraum steht, sieht nur dessen Kamera
        for e in dinge where !(e["classname"] ?? "").hasPrefix("weapons_") && (!(e["classname"] ?? "").hasPrefix("item_") || e["classname"]!.hasPrefix("item_mp") || e["classname"]!.hasPrefix("item_ctf_flagbase")) {
            guard let o = Self.ort(e) else { continue }; let oben = !himmel.isEmpty && blaetter(o, o).contains { himmel.contains(blatt[$0].cluster) }
            for (s, p, st, tri) in try bauteil(e) {
                var nor = [V3](repeating: V3(), count: p.count); for t in stride(from: 0, to: tri.count, by: 3) { let (a, b, c) = (tri[t], tri[t + 1], tri[t + 2]), x = simd_cross(p[c] - p[a], p[b] - p[a]); nor[a] += x; nor[b] += x; nor[c] += x }
                let a = p.reduce(p[0]) { simd_min($0, $1) }, b = p.reduce(p[0]) { simd_max($0, $1) }, h = oben ? V3(repeating: 110) : hell((a + b) / 2 + V3(0, 0, 40))
                let q = p.indices.map { i -> Ecke in let n = simd_length(nor[i]) > 0 ? simd_normalize(nor[i]) : V3(0, 0, 1), c = simd_clamp(h * (0.75 + 0.35 * n.z), V3(repeating: 20), V3(repeating: 255)); return Ecke(p: p[i], st: st[i], n: n, rgba: SIMD4(UInt8(c.x), UInt8(c.y), UInt8(c.z), 255)) }
                if oben { himmelsteile.append(.init(stoff: s, licht: .ecken, karte: -1, ecken: q, tri: tri)); continue }
                let n = Self.name(s, ecken: true); stoffe[n] = (s, true)
                for t in stride(from: 0, to: tri.count, by: 900) {   // die Engine nimmt höchstens 1000 Punkte je Fläche
                    let teil = Array(tri[t..<min(tri.count, t + 900)]), da = Array(Set(teil)).sorted(), neu = Dictionary(uniqueKeysWithValues: da.enumerated().map { ($1, $0) }), f = schreibe(n, 0, 1, 3, da.map { q[$0] }, teil.map { neu[$0]! }, -3); for i in blaetter(a, b) { blatt[i].fl.append(f) }
                }
            }
        }

        // Gegenstände
        func punkt(_ q: V3) -> String { let q = (q * k).rounded(.toNearestOrEven); return "\(Int(q.x)) \(Int(q.y)) \(Int(q.z))" }
        let start = dinge.filter { $0["classname"] == "info_player_deathmatch" }, arena = blatt.filter { b in b.cluster >= 0 && !himmel.contains(b.cluster) && start.contains { Self.ort($0).map { sieht($0).contains(b.cluster) } ?? false } }
        guard let erster = arena.first, let mitte = start.first.flatMap(Self.ort) else { throw ImportFehler(text: "Elite Force II: \(id) has no start points.") }
        let lo = arena.reduce(erster.min) { simd_min($0, $1.min) } * k, hi = arena.reduce(erster.max) { simd_max($0, $1.max) } * k, g = V3(64, 64, 96)
        var aus = Q3Bau.eintrag([("classname", "worldspawn"), ("message", titel), ("gridsize", "64 64 96")] + (id == "dm_kirk" ? [("gravity", "500")] : []))   // Schwerkraft aus dem Skript der Map
        let tore = dinge.filter { $0["classname"] == "func_door" && $0["angle"] != "-1" }; var rest = [Int](repeating: 0, count: Self.kisten.count), g0: Float = id == "dm_kirk" ? 500 : 800
        for e in dinge {
            let c = (e["classname"] ?? "").lowercased(), o = Self.ort(e) ?? V3(), m = Int((e["model"] ?? "").dropFirst()) ?? 0
            switch c {
            case "info_player_deathmatch": aus += Q3Bau.eintrag([("classname", c), ("origin", punkt(o + V3(0, 0, 40))), ("angle", e["angle"] ?? "0")])
            case "item_ctf_redflag", "item_ctf_blueflag": aus += Q3Bau.eintrag([("classname", "team_CTF_\(c.hasSuffix("redflag") ? "red" : "blue")flag"), ("origin", punkt(o + V3(0, 0, 30)))])
            case "trigger_hurt": aus += Q3Bau.eintrag([("classname", c), ("model", "*\(m)"), ("dmg", e["damage"] ?? "1000")])
            case "func_door" where hub[m] != nil: aus += Q3Bau.eintrag([("classname", "func_plat"), ("model", "*\(m)"), ("height", "\(Int((hub[m]! * k).rounded()))"), ("speed", "\(Int((Float(e["speed"] ?? "") ?? 400) * k))")])
            case "func_door":   // zwei Flügel nebeneinander gehen zusammen auf
                let paar = (tore.firstIndex { Self.ort($0) == o } ?? 0), zu = tore.firstIndex { simd_distance(Self.ort($0) ?? V3(), o) < 250 } ?? paar
                aus += Q3Bau.eintrag([("classname", c), ("model", "*\(m)"), ("angle", e["angle"] ?? "0"), ("lip", "\(Int((Float(e["lip"] ?? "") ?? 8) * k))"), ("wait", e["wait"] ?? "2"), ("speed", "300"), ("team", "tor\(zu)")])
            case "trigger_pushany":   // Dort fliegt man mit festem Tempo durch das Ziel, Quake 3 will den höchsten Punkt der Bahn
                guard let z = dinge.first(where: { $0["targetname"] == e["target"] }).flatMap(Self.ort) else { continue }; let q = l[15].0 + 40 * m, von = o + (vek(q) + vek(q + 12)) / 2
                var flach = z - von; flach.z = 0; let zeit = max(0.05, simd_length(flach) / (Float(e["speed"] ?? "") ?? 1000)), vz = (z.z - von.z) / zeit + g0 * zeit / 2; guard vz > 0 else { continue }
                aus += Q3Bau.eintrag([("classname", "trigger_push"), ("model", "*\(m)"), ("target", "p\(m)")]) + Q3Bau.eintrag([("classname", "target_position"), ("targetname", "p\(m)"), ("origin", punkt(von + flach / zeit * (vz / g0) + V3(0, 0, vz * vz / 2 / g0)))])
            default:
                var ware = Self.waren[c], gun = Fund.gun(10, c); if let i = Self.kisten.firstIndex(where: { c.hasPrefix($0.0) }) { ware = (Self.kisten[i].1[rest[i] % Self.kisten[i].1.count], 30); gun = Fund.gun(10, Self.kisten[i].0); rest[i] += 1 }
                if let (n, pause) = ware { aus += Q3Bau.eintrag([("classname", n), ("origin", punkt(o + V3(0, 0, 30))), ("angle", e["angle"] ?? "0"), ("wait", "\(pause)")] + gun) }
            }
        }
        g0 = 0; let blick = (lo + hi) / 2 / k - mitte; aus += Q3Bau.eintrag([("classname", "info_player_intermission"), ("origin", punkt(mitte + V3(0, 0, 120))), ("angles", "10 \(Int(atan2(blick.y, blick.x) * 180 / .pi)) 0")])

        // Lichtgitter, zur Hälfte von oben
        let von = (lo / g).rounded(.up), viele = (hi / g).rounded(.down) - von + 1; var gitter = Bytes(); gitter.reserveCapacity(8 * Int(viele.x * viele.y * viele.z))
        for z in 0..<Int(viele.z) { for y in 0..<Int(viele.y) { for x in 0..<Int(viele.x) { let c = simd_clamp(hell((V3(Float(x), Float(y), Float(z)) + von) * g / k), V3(repeating: 20), V3(repeating: 255)); for f in [Float(0.6), 0.6] { for i in 0..<3 { gitter.append(UInt8(c[i] * f)) } }; gitter += [0, 0] } } }

        // Modelle: Das Maß der Welt bestimmt das Lichtgitter
        var modelle = Bytes(); for v in [lo, hi] { for i in 0..<3 { modelle.f(v[i]) } }; for x in 6..<10 { modelle.le32(d.i32(l[15].0 + 4 * x)) }
        for n in 1..<zahl(15, 40) { let o = l[15].0 + 40 * n, v = teile[n] ?? V3(); for q in [o, o + 12] { for i in 0..<3 { modelle.f((vek(q)[i] + v[i]) * k) } }; for x in 6..<10 { modelle.le32(d.i32(o + 4 * x)) } }
        var knoten = Bytes(); for i in 0..<zahl(11, 36) { let o = l[11].0 + 36 * i; for x in 0..<3 { knoten.le32(d.i32(o + 4 * x)) }; for x in 3..<9 { let v = Float(d.i32(o + 4 * x)) * k; knoten.le32(Int(x < 6 ? v.rounded(.down) : v.rounded(.up))) } }
        var bl = Bytes(), bf = Bytes(), bb = Bytes(), nf = 0, nb = 0
        for b in blatt {   // alle Blätter in einem Bereich: Die Bereiche hinter den Türen schaltet nur das Original
            bl.le32(b.cluster); bl.le32(b.cluster < 0 ? -1 : 0); for i in 0..<3 { bl.le32(Int((b.min[i] * k).rounded(.down))) }; for i in 0..<3 { bl.le32(Int((b.max[i] * k).rounded(.up))) }; for x in [nf, b.fl.count, nb, b.br.count] { bl.le32(x) }
            b.fl.forEach { bf.le32($0) }; b.br.forEach { bb.le32($0) }; nf += b.fl.count; nb += b.br.count
        }
        func roh(_ t: Int) -> Bytes { Bytes(d[l[t].0..<(l[t].0 + l[t].1)]) }
        let lumps = [Bytes(Q3Bau.mannschaften(aus).utf8) + [0], schatten, ebenen, knoten, bl, bf, bb, modelle, brushes, seiten, ecken, zeiger, Bytes(), flaechen, roh(2), gitter, roh(17)]
        var z = Bytes("IBSP".utf8); z.le32(46); var o = 144; for x in lumps { z.le32(o); z.le32(x.count); o += (x.count + 3) & ~3 }
        for x in lumps { z += x; while z.count % 4 != 0 { z.append(0) } }
        return z
    }
    func leuchtkarte(_ i: Int) -> (w: Int, h: Int, px: Bytes) { var z = Bytes(); for q in stride(from: l[2].0 + 49152 * i, to: l[2].0 + 49152 * (i + 1), by: 3) { z += [d[q], d[q + 1], d[q + 2], 255] }; return (128, 128, z) }
}

extension Importer {
    /// Der Himmel ist ein eigener kleiner Raum mit Kamera: Sterne und ein Mond, oder die Brücke der Enterprise von einem Schreibtisch aus. Quake 3 bekommt sechs Bilder davon.
    /// shortcut: Das Bild steht still, im Original schwenkt die Kamera auf der Brücke ab und zu; bewegt erst mit einer zweiten Szene in der Engine.
    func rundbildEf(_ w: Wolf, _ m: Ef2Karte, _ ziel: String) throws {
        struct Stufe { var bild: (w: Int, h: Int, px: Bytes)?, karte = false, klemmt = false, wege: [[Float]] = [], quelle = "one", drauf = "zero", ecken = false, faktor: Float = 1, maske = false }
        var fertig: [String: [Stufe]] = [:], bilder: [String: (w: Int, h: Int, px: Bytes)] = [:], karten: [Int: (w: Int, h: Int, px: Bytes)] = [:]
        func stufen(_ n: String, _ l: LichtE) throws -> [Stufe] {
            if let s = fertig["\(n) \(l)"] { return s }; var z: [Stufe] = [], drin = false
            for zeile in try stoffE(w, n, l).text.split(separator: "\n") {
                let t = zeile.split(separator: " ").map(String.init), a = t.dropFirst().map { $0.lowercased() }
                switch t[0].lowercased() {
                case "{": drin = true; z.append(Stufe())
                case "}": drin = false
                case "map", "clampmap", "animmap":
                    guard drin, let q = t[0].lowercased() == "animmap" ? t.dropFirst(2).first : t.dropFirst().first else { continue }; z[z.count - 1].klemmt = t[0].lowercased() == "clampmap"
                    if q == "$lightmap" { z[z.count - 1].karte = true } else if !q.hasPrefix("$") { if bilder[q] == nil { bilder[q] = try Wolf.tga(Bytes(Data(contentsOf: self.ziel.appending(path: q)))) }; z[z.count - 1].bild = bilder[q] }
                case "blendfunc": let kurz = ["add": ["gl_one", "gl_one"], "blend": ["gl_src_alpha", "gl_one_minus_src_alpha"], "filter": ["gl_dst_color", "gl_zero"]][a.first ?? ""] ?? a; if kurz.count > 1 { z[z.count - 1].quelle = String(kurz[0].dropFirst(3)); z[z.count - 1].drauf = String(kurz[1].dropFirst(3)) }
                case "alphafunc": z[z.count - 1].maske = true
                case "rgbgen": if a.first?.hasSuffix("vertex") == true { z[z.count - 1].ecken = true } else if a.first == "wave", a.count > 3 { z[z.count - 1].faktor = max(0, min(1, (Float(a[2]) ?? 1) + (Float(a[3]) ?? 0) / 2)) } else if a.first == "const", a.count > 2 { z[z.count - 1].faktor = Float(a[2]) ?? 1 }
                case "tcmod": let f = a.dropFirst().compactMap { Float($0) }; if a.first == "scale", f.count > 1 { z[z.count - 1].wege.append([f[0], 0, 0, f[1], 0, 0]) } else if a.first == "transform", f.count > 5 { z[z.count - 1].wege.append(f) }
                default: break
                }
            }
            fertig["\(n) \(l)"] = z; return z
        }
        func punkt(_ b: (w: Int, h: Int, px: Bytes), _ s: Float, _ t: Float, _ klemmt: Bool) -> SIMD4<Float> {
            let u = s * Float(b.w) - 0.5, v = t * Float(b.h) - 0.5; guard u.isFinite, v.isFinite, abs(u) < 1e7, abs(v) < 1e7 else { return SIMD4() }; let x = Int(u.rounded(.down)), y = Int(v.rounded(.down)), a = u - Float(x), c = v - Float(y)
            func p(_ x: Int, _ y: Int) -> SIMD4<Float> { let i = klemmt ? max(0, min(b.w - 1, x)) : ((x % b.w) + b.w) % b.w, j = klemmt ? max(0, min(b.h - 1, y)) : ((y % b.h) + b.h) % b.h, q = (j * b.w + i) * 4; return SIMD4(Float(b.px[q]), Float(b.px[q + 1]), Float(b.px[q + 2]), Float(b.px[q + 3])) / 255 }
            return (p(x, y) * (1 - a) + p(x + 1, y) * a) * (1 - c) + (p(x, y + 1) * (1 - a) + p(x + 1, y + 1) * a) * c
        }
        let g = 1024, teile = try m.himmelsteile.map { ($0, try stufen($0.stoff, $0.licht)) }.filter { !$0.1.isEmpty }.sorted { a, b in a.1[0].drauf == "zero" && b.1[0].drauf != "zero" }   // erst alles Dichte, dann was leuchtet
        for (t, _) in teile where t.karte >= 0 && karten[t.karte] == nil { karten[t.karte] = m.leuchtkarte(t.karte) }
        let dreh = simd_quatf(angle: m.drehung * .pi / 180, axis: V3(0, 0, 1)), seiten: [(String, V3, V3, V3)] = [("rt", V3(1, 0, 0), V3(0, -1, 0), V3(0, 0, -1)), ("lf", V3(-1, 0, 0), V3(0, 1, 0), V3(0, 0, -1)), ("bk", V3(0, 1, 0), V3(1, 0, 0), V3(0, 0, -1)), ("ft", V3(0, -1, 0), V3(-1, 0, 0), V3(0, 0, -1)), ("up", V3(0, 0, 1), V3(0, -1, 0), V3(1, 0, 0)), ("dn", V3(0, 0, -1), V3(0, -1, 0), V3(-1, 0, 0))]
        typealias P = (x: Float, y: Float, z: Float, w: [Float])   // w: Texturlage, Lage in der Leuchtkarte, Farbe
        for (name, vorn, rechts, unten) in seiten {
            let (vorn, rechts, unten) = (dreh.act(vorn), dreh.act(rechts), dreh.act(unten)); var farbe = [V3](repeating: V3(), count: g * g), tief = [Float](repeating: .infinity, count: g * g)
            for (t, st) in teile {
                let dicht = st[0].drauf == "zero", karte = karten[t.karte], p = t.ecken.map { e -> P in let q = e.p - m.auge; return (simd_dot(q, rechts), simd_dot(q, unten), simd_dot(q, vorn), [e.st.0, e.st.1, e.lm.0, e.lm.1, Float(e.rgba.x), Float(e.rgba.y), Float(e.rgba.z)]) }
                for i in stride(from: 0, to: t.tri.count - 2, by: 3) {
                    var v: [P] = []; let ecken = (0..<3).map { p[t.tri[i + $0]] }, nah: Float = 0.5
                    for j in 0..<3 { let a = ecken[j], b = ecken[(j + 1) % 3]; if a.z >= nah { v.append(a) }; if (a.z >= nah) != (b.z >= nah) { let f = (nah - a.z) / (b.z - a.z); v.append((a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f, nah, zip(a.w, b.w).map { $0 + ($1 - $0) * f })) } }
                    if v.count < 3 { continue }; let s = v.map { (($0.x / $0.z + 1) * Float(g) / 2, ($0.y / $0.z + 1) * Float(g) / 2, 1 / $0.z) }
                    for j in 1..<(v.count - 1) {
                        let (a, b, c) = (s[0], s[j], s[j + 1]), f = (b.0 - a.0) * (c.1 - a.1) - (b.1 - a.1) * (c.0 - a.0); if abs(f) < 1e-4 { continue }
                        let x0 = Int(max(0, min(a.0, b.0, c.0))), x1 = Int(min(Float(g - 1), max(a.0, b.0, c.0))), y0 = Int(max(0, min(a.1, b.1, c.1))), y1 = Int(min(Float(g - 1), max(a.1, b.1, c.1))); if x0 > x1 || y0 > y1 { continue }
                        for y in y0...y1 { for x in x0...x1 {
                            let px = Float(x) + 0.5, py = Float(y) + 0.5, wb = ((px - a.0) * (c.1 - a.1) - (py - a.1) * (c.0 - a.0)) / f, wc = ((b.0 - a.0) * (py - a.1) - (b.1 - a.1) * (px - a.0)) / f, wa = 1 - wb - wc; if wa < 0 || wb < 0 || wc < 0 { continue }
                            let n = wa * a.2 + wb * b.2 + wc * c.2, z = 1 / n, k = y * g + x; if z >= tief[k] { continue }
                            func wert(_ i: Int) -> Float { (wa * a.2 * v[0].w[i] + wb * b.2 * v[j].w[i] + wc * c.2 * v[j + 1].w[i]) * z }
                            var bild = farbe[k], weg = false
                            for q in st {
                                var src = SIMD4<Float>(repeating: 1)
                                if q.karte { if let karte { src = simd_min(punkt(karte, wert(2), wert(3), true) * 4, SIMD4(repeating: 1)) } }
                                else if let b = q.bild { var s = wert(0), t = wert(1); for m in q.wege { (s, t) = (s * m[0] + t * m[2] + m[4], s * m[1] + t * m[3] + m[5]) }; src = punkt(b, s, t, q.klemmt); if q.maske, src.w < 0.5 { weg = true; break } }
                                if q.ecken { let l = simd_min(V3(wert(4), wert(5), wert(6)) * 4 / 255, V3(repeating: 1)); src.x *= l.x; src.y *= l.y; src.z *= l.z }; let rgb = V3(src.x, src.y, src.z) * q.faktor
                                func mal(_ n: String) -> V3 { switch n { case "one": V3(repeating: 1); case "src_alpha": V3(repeating: src.w); case "one_minus_src_alpha": V3(repeating: 1 - src.w); case "dst_color": bild; case "src_color": rgb; case "one_minus_src_color": 1 - rgb; default: V3() } }
                                bild = simd_min(rgb * mal(q.quelle) + bild * mal(q.drauf), V3(repeating: 1))
                            }
                            if weg { continue }; farbe[k] = bild; if dicht { tief[k] = z }
                        } }
                    }
                }
            }
            var px = Bytes(); px.reserveCapacity(g * g * 4); for c in farbe { px += [UInt8(c.x * 255), UInt8(c.y * 255), UInt8(c.z * 255), 255] }; try schreib("\(ziel)_\(name).tga", Wolf.alsTga((g, g, px)))
        }
    }
}
