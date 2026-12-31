import Foundation
#if canImport(simd)
import simd
#endif

/// Rechnet eine Quake-2-Map (IBSP 38) in das Format von Quake 3 (IBSP 46) um: gleiche Geometrie, gleiches Licht, gleiche Sichtdaten.
/// `groesse` liefert Breite und Höhe einer Textur.
struct Q2Karte {
    let d: Bytes, groesse: (String) throws -> (Int, Int)
    private var teile: [(Int, Int)] = [], schatten: [String: Int] = [:], schattenLump = Bytes()
    var fertig = false, kaesten: [(V3, V3)] = []   // SiN: Die Objekte stehen schon so da, wie Quake 3 sie liest, und zu jedem Kasten gehört ein Bauteil hinter denen der Map

    init(_ d: Bytes, groesse: @escaping (String) throws -> (Int, Int)) throws {
        self.d = d; self.groesse = groesse
        guard d.count > 160, d.name(0, 4) == "IBSP", d.i32(4) == 38 else { throw ImportFehler(text: "This is not a Quake 2 map.") }
        teile = (0..<19).map { (d.i32(8 + 8*$0), d.i32(12 + 8*$0)) }
        guard teile.allSatisfy({ $0.0 >= 0 && $0.1 >= 0 && $0.0 + $0.1 <= d.count }) else { throw ImportFehler(text: "The Quake 2 map is damaged.") }
    }
    private func anzahl(_ l: Int, _ g: Int) -> Int { teile[l].1 / g }
    private func vek(_ o: Int) -> SIMD3<Float> { SIMD3(d.f32(o), d.f32(o + 4), d.f32(o + 8)) }

    private struct Tex {
        let s: SIMD4<Float>, t: SIMD4<Float>, flags: Int, name: String
        /// Texturkoordinaten in Pixeln
        func st(_ p: SIMD3<Float>) -> SIMD2<Float> { let q = SIMD4<Float>(p, 1); return SIMD2<Float>(simd_dot(s, q), simd_dot(t, q)) }
    }
    private struct Flaeche { let normale: SIMD3<Float>, dist: Float, tex: Int, punkte: [SIMD3<Float>]; var lm = -1, x = 0, y = 0, w = 0, h = 0, s0: Float = 0, t0: Float = 0, daten = -1 }

    /// Lichtpunkt: Schatten angehoben, Farbton bleibt. Quake 2 war nur mit aufgedrehtem Gamma spielbar, Quake 3 rechnet Licht mal vier.
    private func hell(_ o: Int) -> SIMD3<Float> {
        let c = SIMD3<Float>(Float(d[o]), Float(d[o + 1]), Float(d[o + 2])) / 255, m = c.max()
        return m > 0 ? c * (powf(m, 0.7) / m * 190) : c
    }
    /// Nummer in der Shader-Liste; Quake 3 merkt sich dort auch Oberfläche und Inhalt.
    private mutating func shader(_ name: String, _ flaeche: Int, _ inhalt: Int) -> Int {
        let k = "\(name)|\(flaeche)|\(inhalt)"; if let i = schatten[k] { return i }
        schattenLump.text(name, 64); schattenLump.le32(flaeche); schattenLump.le32(inhalt); schatten[k] = schatten.count; return schatten.count - 1
    }
    private static func oberflaeche(_ f: Int) -> Int { (f & 2) | (f & 4 != 0 ? 0x4 | 0x10 : 0) }   // glatt; Himmel schluckt Geschosse
    private static func inhalt(_ c: Int) -> Int { (c & 0x0003_0039) | (c & 2 != 0 ? 1 : 0) }         // fest, Lava, Schleim, Wasser, Clips; Glas ist fest. Ohne DETAIL, sonst hält bspc es für Luft

    mutating func alsQ3() throws -> Bytes {
        var o = [Bytes](repeating: [], count: 17)
        let himmelsname = (0..<anzahl(5, 76)).lazy.map { [d, teile] in d.name(teile[5].0 + 76*$0 + 40, 32).lowercased() }.first { $0.contains("sky") } ?? "e1u1/sky1"
        let tex = (0..<anzahl(5, 76)).map { i -> Tex in let p = teile[5].0 + 76*i
            return Tex(s: SIMD4(vek(p), d.f32(p + 12)), t: SIMD4(vek(p + 16), d.f32(p + 28)), flags: d.i32(p + 32), name: "textures/" + d.name(p + 40, 32).lowercased()) }.map { t in   // manche Himmel tragen den Namen einer Wand
            t.flags & 4 != 0 && !t.name.contains("sky") ? Tex(s: t.s, t: t.t, flags: t.flags, name: "textures/" + himmelsname) : t }
        let masse = try tex.map { t in t.flags & 4 != 0 ? (64, 64) : try groesse(t.name) }
        func gueltig(_ i: Int, _ n: Int) throws -> Int { guard i >= 0, i < n else { throw ImportFehler(text: "The Quake 2 map is damaged.") }; return i }

        for i in 0..<anzahl(1, 20) { let p = teile[1].0 + 20*i; o[2] += d[p..<(p + 16)] }

        // Flächen
        let ebenen = anzahl(1, 20), ecken = anzahl(2, 12), kanten = anzahl(11, 4), kantenliste = anzahl(12, 4)
        var fl: [Flaeche] = []
        for i in 0..<anzahl(6, 20) {
            let p = teile[6].0 + 20*i, e = teile[1].0 + 20 * (try gueltig(d.u16(p), ebenen)), vz: Float = d.i16(p + 2) != 0 ? -1 : 1, erste = d.i32(p + 4), n = d.i16(p + 8)
            guard erste >= 0, n >= 3, erste + n <= kantenliste else { throw ImportFehler(text: "The Quake 2 map is damaged.") }
            let punkte = try (0..<n).map { k -> SIMD3<Float> in
                let s = d.i32(teile[12].0 + 4 * (erste + k)), kante = try gueltig(abs(s), kanten)
                return vek(teile[2].0 + 12 * (try gueltig(d.u16(teile[11].0 + 4*kante + (s < 0 ? 2 : 0)), ecken)))
            }
            var f = Flaeche(normale: vek(e) * vz, dist: d.f32(e + 12) * vz, tex: try gueltig(d.i16(p + 10), tex.count), punkte: punkte)
            let ofs = d.i32(p + 16); if d[p + 12] == 0, ofs >= 0, tex[f.tex].flags & 0xC == 0 { f.daten = ofs }
            fl.append(f)
        }

        // Lichtkarten: ein Lichtpunkt je 16 Einheiten, reihenweise auf Seiten mit 128 x 128 gepackt
        var seiten: [Bytes] = [], x = 0, y = 0, zeile = 128
        for i in fl.indices where fl[i].daten >= 0 {
            let t = tex[fl[i].tex], st: [SIMD2<Float>] = fl[i].punkte.map { t.st($0) / 16 }
            let klein: SIMD2<Float> = st.reduce(st[0]) { simd_min($0, $1) }.rounded(.down), gross: SIMD2<Float> = st.reduce(st[0]) { simd_max($0, $1) }.rounded(.up)
            let s0 = klein.x, t0 = klein.y, w = Int(gross.x - s0) + 1, h = Int(gross.y - t0) + 1
            guard w > 0, h > 0, w <= 128, h <= 128, fl[i].daten + w*h*3 <= teile[7].1 else { throw ImportFehler(text: "The light data of the Quake 2 map is damaged.") }
            if x + w > 128 { x = 0; y += zeile; zeile = 0 }
            if y + h > 128 || seiten.isEmpty { seiten.append(Bytes(repeating: 0, count: 128*128*3)); x = 0; y = 0; zeile = 0 }
            let von = teile[7].0 + fl[i].daten, seite = seiten.count - 1
            for r in 0..<h { let nach = ((y + r) * 128 + x) * 3; for q in 0..<w { let l = hell(von + (r * w + q) * 3); for k in 0..<3 { seiten[seite][nach + q * 3 + k] = UInt8(l[k]) } } }
            fl[i].lm = seiten.count - 1; fl[i].x = x; fl[i].y = y; fl[i].w = w; fl[i].h = h; fl[i].s0 = s0; fl[i].t0 = t0
            x += w; zeile = max(zeile, h)
        }
        o[14] = seiten.flatMap { $0 }

        var neu = [Int](repeating: -1, count: fl.count), flaechen = 0, punkte = 0, indizes = 0
        for (i, f) in fl.enumerated() where tex[f.tex].flags & 0x80 == 0 || tex[f.tex].flags & 4 != 0 {
            let t = tex[f.tex], (tw, th) = masse[f.tex], n = f.punkte.count
            neu[i] = flaechen; flaechen += 1
            let kopf: [Int] = [shader(t.name, Self.oberflaeche(t.flags), 0), -1, 1, punkte, n, indizes, (n - 2) * 3, f.lm, f.x, f.y, f.w, f.h]
            for v in kopf { o[13].le32(v) }
            for _ in 0..<9 { o[13].f(0) }; for k in 0..<3 { o[13].f(f.normale[k]) }; o[13].le32(0); o[13].le32(0)
            for p in f.punkte {
                let st = t.st(p), ls: Float = st.x / 16 - f.s0 + Float(f.x) + 0.5, lt: Float = st.y / 16 - f.t0 + Float(f.y) + 0.5
                for k in 0..<3 { o[10].f(p[k]) }; o[10].f(st.x / Float(tw)); o[10].f(st.y / Float(th)); o[10].f(ls / 128); o[10].f(lt / 128)
                for k in 0..<3 { o[10].f(f.normale[k]) }; o[10] += [255, 255, 255, 255]
            }
            for k in 1..<(n - 1) { o[11].le32(0); o[11].le32(k); o[11].le32(k + 1) }
            punkte += n; indizes += (n - 2) * 3
        }

        // Baum und Blätter
        for i in 0..<anzahl(4, 28) { let p = teile[4].0 + 28*i; o[3] += d[p..<(p + 12)]; for k in 0..<6 { o[3].le32(d.i16(p + 12 + 2*k)) } }
        var blattFlaechen = 0
        for i in 0..<anzahl(8, 28) {
            let p = teile[8].0 + 28*i, cluster = d.i16(p + 4), erste = d.u16(p + 20), n = d.u16(p + 22)
            var liste: [Int] = []
            for k in 0..<n { let q = try gueltig(erste + k, anzahl(9, 2)), g = neu[try gueltig(d.u16(teile[9].0 + 2*q), fl.count)]; if g >= 0 { liste.append(g) } }
            o[4].le32(cluster); o[4].le32(cluster < 0 ? -1 : d.i16(p + 6)); for k in 0..<6 { o[4].le32(d.i16(p + 8 + 2*k)) }
            for v in [blattFlaechen, liste.count, d.u16(p + 24), d.u16(p + 26)] { o[4].le32(v) }
            liste.forEach { o[5].le32($0) }; blattFlaechen += liste.count
        }
        for i in 0..<anzahl(10, 2) { o[6].le32(d.u16(teile[10].0 + 2*i)) }

        // Brushes. Quake 3 erwartet zuerst die sechs achsparallelen Seiten; Quake 2 schreibt sie schon so.
        for i in 0..<anzahl(14, 12) { let p = teile[14].0 + 12*i; o[8].le32(d.i32(p)); o[8].le32(d.i32(p + 4)); o[8].le32(shader("textures/common/caulk", 0, Self.inhalt(d.i32(p + 8)))) }
        var kletter = Set<Int>()   // Quake 2 nennt Leitern im Inhalt des Brushes, Quake 3 an der Oberfläche (8)
        for i in 0..<anzahl(14, 12) { let p = teile[14].0 + 12*i, s = d.i32(p), n = d.i32(p + 4); if d.i32(p + 8) & 0x2000_0000 != 0, n > 0 { kletter.formUnion(s..<(s + n)) } }
        for i in 0..<anzahl(15, 4) {
            let p = teile[15].0 + 4*i, t = d.i16(p + 2), leiter = kletter.contains(i) ? 8 : 0
            o[9].le32(d.u16(p)); o[9].le32(t < 0 ? shader("textures/common/caulk", leiter, 1) : shader(tex[try gueltig(t, tex.count)].name, Self.oberflaeche(tex[t].flags) | leiter, 1))
        }

        // Modelle: Quake 2 nennt ihre Brushes nicht, sie stehen in den Blättern unter dem jeweiligen Baum.
        for i in 0..<anzahl(13, 48) {
            let p = teile[13].0 + 48*i, erste = d.i32(p + 40), n = d.i32(p + 44); var brushes = Set<Int>(), offen = [d.i32(p + 36)], schritte = 0
            while let k = offen.popLast() {
                schritte += 1; guard schritte < 1_000_000 else { throw ImportFehler(text: "The Quake 2 map is damaged.") }
                if k >= 0 { let q = teile[4].0 + 28 * (try gueltig(k, anzahl(4, 28))); offen += [d.i32(q + 4), d.i32(q + 8)]; continue }
                let q = teile[8].0 + 28 * (try gueltig(-1 - k, anzahl(8, 28)))
                for b in 0..<d.u16(q + 26) { brushes.insert(d.u16(teile[10].0 + 2 * (try gueltig(d.u16(q + 24) + b, anzahl(10, 2))))) }
            }
            guard erste >= 0, n >= 0, erste + n <= fl.count else { throw ImportFehler(text: "The Quake 2 map is damaged.") }
            let da = neu[erste..<(erste + n)].filter { $0 >= 0 }, b0 = brushes.min() ?? 0
            o[7] += d[p..<(p + 24)]; for v in [da.first ?? 0, da.count, b0, (brushes.max() ?? -1) - b0 + 1] { o[7].le32(v) }
        }

        // Teleporter: Quake 2 baut sie erst im Spiel, hier bekommt jeder ein Bauteil aus Auslöser und leuchtender Platte. Quake 3 leuchtet Flächen ohne Lichtkarte voll aus.
        func kasten(_ lo: V3, _ hi: V3, _ inhalt: Int) -> Int {   // Brush aus sechs Ebenen, zurück kommt seine Nummer
            let b = o[8].count / 12, erste = o[9].count / 8
            for k in 0..<3 { for (vz, w) in [(Float(-1), -lo[k]), (1, hi[k])] {   // Ebenen stehen in Paaren mit umgekehrtem Vorzeichen
                o[9].le32(o[2].count / 16); o[9].le32(shader("textures/common/caulk", 0, inhalt))
                for u in [vz, -vz] { for q in 0..<3 { o[2].f(q == k ? u : 0) }; o[2].f(u == vz ? w : -w) }
            } }
            o[8].le32(erste); o[8].le32(6); o[8].le32(shader("textures/common/caulk", 0, inhalt)); return b
        }
        let lampe = tex.first { $0.name.contains("ceil1_") }?.name ?? "textures/common/caulk"
        for e in eintraege() where e["classname"] == "misc_teleporter" {
            let m = Ef2Karte.ort(e) ?? V3(), lo = m - SIMD3<Float>(8, 8, 16), hi = m + SIMD3<Float>(8, 8, 24), ecke = o[10].count / 44, index = o[11].count / 4, r: Float = 24
            let b = kasten(lo, hi, 0x4000_0000)
            for v in [shader(lampe, 0, 0), -1, 1, ecke, 4, index, 6, -1, 0, 0, 0, 0] { o[13].le32(v) }
            for v: Float in [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1] { o[13].f(v) }; o[13].le32(0); o[13].le32(0)
            for (x, y) in [(-r, -r), (-r, r), (r, r), (r, -r)] {
                for v in [m.x + x, m.y + y, m.z - 23, x > 0 ? 1 : 0, y > 0 ? 1 : 0, 0, 0, 0, 0, 1] { o[10].f(v) }; o[10] += [255, 255, 255, 255]
            }
            for v in [0, 1, 2, 0, 2, 3] { o[11].le32(v) }
            for v in [m.x - r, m.y - r, m.z - 23, m.x + r, m.y + r, m.z + 24] { o[7].f(v) }
            for v in [flaechen, 1, b, 1] { o[7].le32(v) }; flaechen += 1
        }
        for (lo, hi) in kaesten { let b = kasten(lo, hi, 1); for v in [lo.x, lo.y, lo.z, hi.x, hi.y, hi.z] { o[7].f(v) }; for v in [0, 0, b, 1] { o[7].le32(v) } }

        // Sichtdaten: bei Quake 2 lauflängenkodiert, bei Quake 3 roh
        if teile[3].1 > 4 {
            let v0 = teile[3].0, n = d.i32(v0), roh = (n + 7) / 8, breit = ((n + 63) & ~63) / 8, ende = v0 + teile[3].1
            guard n > 0, 4 + 8*n <= teile[3].1 else { throw ImportFehler(text: "The visibility data of the Quake 2 map is damaged.") }
            o[16].le32(n); o[16].le32(breit)
            for c in 0..<n {
                var z = Bytes(), q = v0 + d.i32(v0 + 4 + 8*c)
                while z.count < roh { guard q >= v0, q + 1 < ende || (q < ende && d[q] != 0) else { throw ImportFehler(text: "The visibility data of the Quake 2 map is damaged.") }
                    if d[q] != 0 { z.append(d[q]); q += 1 } else { z += Bytes(repeating: 0, count: max(1, Int(d[q + 1]))); q += 2 } }
                o[16] += z.prefix(roh) + Bytes(repeating: 0, count: breit - roh)
            }
        }

        o[15] = lichtgitter(fl, tex)
        o[0] = try (fertig ? d.teil(teile[0].0, teile[0].1 - 1) : objekte()) + [0]
        o[1] = schattenLump

        var aus = Bytes("IBSP".utf8); aus.le32(46); var pos = 8 + 17 * 8
        for l in o { aus.le32(pos); aus.le32(l.count); pos += (l.count + 3) & ~3 }
        for l in o { aus += l; aus += Bytes(repeating: 0, count: (4 - l.count % 4) % 4) }
        return aus
    }

    /// Licht für Figuren und Items: Quake 2 nimmt es vom Boden darunter, Quake 3 aus einem Gitter von 64 x 64 x 128 Einheiten.
    private func lichtgitter(_ fl: [Flaeche], _ tex: [Tex]) -> Bytes {
        let g = SIMD3<Float>(64, 64, 128), p = teile[13].0, u0: SIMD3<Float> = (vek(p) / g).rounded(.up), n: SIMD3<Float> = (vek(p + 12) / g).rounded(.down) - u0 + SIMD3<Float>(repeating: 1)
        let nx = Int(n.x), ny = Int(n.y), nz = Int(n.z); var boden = [[(Float, SIMD3<Float>)]](repeating: [], count: nx * ny)
        for f in fl where f.lm >= 0 && f.normale.z > 0.5 {
            let a: SIMD3<Float> = f.punkte.reduce(f.punkte[0]) { simd_min($0, $1) }, b: SIMD3<Float> = f.punkte.reduce(f.punkte[0]) { simd_max($0, $1) }, t = tex[f.tex]
            let von: SIMD3<Float> = (a / g).rounded(.up) - u0, bis: SIMD3<Float> = (b / g).rounded(.down) - u0
            for iy in stride(from: max(0, Int(von.y)), through: min(ny - 1, Int(bis.y)), by: 1) { for ix in stride(from: max(0, Int(von.x)), through: min(nx - 1, Int(bis.x)), by: 1) {
                let q = SIMD2<Float>((Float(ix) + u0.x) * 64, (Float(iy) + u0.y) * 64); var links = false, rechts = false
                for k in f.punkte.indices { let v = f.punkte[k], w = f.punkte[(k + 1) % f.punkte.count], s: Float = (w.x - v.x) * (q.y - v.y) - (w.y - v.y) * (q.x - v.x); if s > 0.01 { links = true }; if s < -0.01 { rechts = true } }
                if links && rechts { continue }
                let z: Float = (f.dist - f.normale.x * q.x - f.normale.y * q.y) / f.normale.z, st: SIMD2<Float> = t.st(SIMD3<Float>(q.x, q.y, z)) / 16
                let s = min(f.w - 1, max(0, Int(st.x - f.s0))), u = min(f.h - 1, max(0, Int(st.y - f.t0))), l = teile[7].0 + f.daten + (u * f.w + s) * 3
                boden[iy * nx + ix].append((z, hell(l)))
            } }
        }
        var aus = Bytes(); aus.reserveCapacity(nx * ny * nz * 8)
        for iz in 0..<nz { for iy in 0..<ny { for ix in 0..<nx {
            let q: SIMD3<Float> = (SIMD3<Float>(Float(ix), Float(iy), Float(iz)) + u0) * g
            // Mitten in der Wand bleibt es schwarz, die Engine lässt solche Punkte beim Mischen weg.
            let unten = boden[iy * nx + ix].filter { $0.0 <= q.z + 8 }.max { $0.0 < $1.0 }?.1
            guard Q3Bau.freiesLicht(q, { fest($0) ? nil : .zero }) != nil else { aus += [0, 0, 0, 0, 0, 0, 0, 0]; continue }
            // Aufhellen ohne den Farbton zu kippen: ein Mindestwert je Kanal machte aus dem orangen Licht Rosa. Halb entfärbt, sonst wären blaue und grüne Skins schwarz.
            let c: SIMD3<Float> = unten ?? SIMD3<Float>(repeating: 40), m: Float = max(c.max(), 1), ziel: Float = max(m, 110)
            let l: SIMD3<Float> = (c * (ziel / m) + SIMD3<Float>(repeating: ziel)) * Float(0.3)
            for _ in 0..<2 { for k in 0..<3 { aus.append(UInt8(min(255, l[k]))) } }
            aus += [20, 32]   // Licht schräg von oben
        } } }
        return aus
    }
    private func fest(_ q: SIMD3<Float>) -> Bool {
        var k = d.i32(teile[13].0 + 36), schritte = 0
        while k >= 0, k < anzahl(4, 28), schritte < 10_000 { let p = teile[4].0 + 28*k, e = teile[1].0 + 20 * d.i32(p); let vorn = simd_dot(vek(e), q) >= d.f32(e + 12); k = d.i32(vorn ? p + 4 : p + 8); schritte += 1 }
        return k < 0 && d.i32(teile[8].0 + 28 * (-1 - k)) & 1 != 0
    }

    /// Objekte: gleiche Orte, nur Namen, die Quake 3 anders kennt. Railgun, Granatwerfer und Munition ordnet die Spiellogik selbst zu.
    private func objekte() -> Bytes {
        let namen = ["weapon_supershotgun": "weapon_shotgun", "weapon_chaingun": "weapon_plasmagun", "weapon_hyperblaster": "weapon_plasmagun", "item_armor_jacket": "item_armor_combat", "item_pack": "ammo_shells",
                     "item_flag_team1": "team_CTF_redflag", "item_flag_team2": "team_CTF_blueflag", "info_player_team1": "team_CTF_redplayer", "info_player_team2": "team_CTF_blueplayer"]
        // Menge und Sekunden bis zur Wiederkehr wie in Quake 2; Quake 3 gibt mehr Gesundheit und bringt Waffen schon nach 5 Sekunden zurück.
        let mengen = ["item_health_small": 2, "item_health": 10, "item_health_large": 25, "item_armor_shard": 2, "item_armor_jacket": 25, "ammo_cells": 50]
        let pausen = [("weapon_", 30), ("ammo_", 30), ("item_pack", 30), ("item_armor", 20), ("item_health_mega", 0), ("item_health", 30)]
        var aus = "", tore = anzahl(13, 48)
        for block in d.name(teile[0].0, teile[0].1).components(separatedBy: "}") {
            let w = block.components(separatedBy: "\""); var e: [(String, String)] = []
            for i in stride(from: 1, to: w.count - 2, by: 4) { e.append((w[i], w[i + 2])) }
            guard let k = e.first(where: { $0.0 == "classname" })?.1, k != "light", k != "info_player_start" else { continue }
            if k == "target_speaker", (Int(e.first { $0.0 == "spawnflags" }?.1 ?? "") ?? 0) & 1 != 0 { continue }   // Dauergeräusche spielt cgame, siehe Laute.swift
            if k == "misc_teleporter" {
                let z = e.first { $0.0 == "target" }?.1 ?? ""
                aus += Q3Bau.eintrag([("classname", "trigger_teleport"), ("model", "*\(tore)"), ("target", z)]) + Q3Bau.eintrag([("classname", "func_static"), ("model", "*\(tore)")]); tore += 1; continue
            }
            aus += "{\n"
            // Züge: Quake 2 fährt ihre kleinste Ecke über die Wegpunkte, das sagt Bit 8 dem Spiel. Als Team führe nur der erste. shortcut: Wegpunkte müssen einen Rundkurs bilden, sonst sucht Quake 3 endlos, prüfen bei weiteren Maps
            let zug = k == "func_train", weg = zug || k == "path_corner"
            for (a, b) in e where !["sounds", "nextmap", "_minlight"].contains(a) && (weg || a != "target") && !(["func_plat", "func_train"].contains(k) && a == "spawnflags") && !(zug && a == "team") {
                let wert: String = a == "classname" ? (namen[b] ?? b) : a == "noise" ? "gen/q2/snd/" + Self.klangname(b) : b
                aus += "\"\(a)\" \"\(wert)\"\n"
            }
            if zug { aus += "\"spawnflags\" \"8\"\n" }
            for (a, b) in Fund.gun(2, k) { aus += "\"\(a)\" \"\(b)\"\n" }
            if k == "item_armor_jacket" { aus += "\"tier\" \"2\"\n" }   // armorTier_t
            if let m = mengen[k] { aus += "\"count\" \"\(m)\"\n" }
            if let (_, p) = pausen.first(where: { k.hasPrefix($0.0) }), p > 0 { aus += "\"wait\" \"\(p)\"\n" }
            aus += "}\n"
            // Was ein Zug an einem Wegpunkt auslöst, hängt in Quake 3 am Namen des nächsten.
            if let t = e.first(where: { $0.0 == "pathtarget" })?.1, let n = e.first(where: { $0.0 == "target" })?.1 { aus += Q3Bau.eintrag([("classname", "target_relay"), ("targetname", n), ("target", t)]) }
        }
        return Bytes(Q3Bau.mannschaften(aus).utf8)
    }
    func eintraege() -> [[String: String]] { Q3Bau.objekte(d.name(teile[0].0, teile[0].1)) }
    static func klangname(_ n: String) -> String { n.replacingOccurrences(of: ".wav", with: "").replacingOccurrences(of: "/", with: "_") + ".wav" }
}
