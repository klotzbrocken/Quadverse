import Foundation
#if canImport(simd)
import simd
#endif

/// Rechnet eine Map aus Duke Nukem 3D um. Wie Doom kennt sie Grundrisse mit Boden und Decke, dazu Schrägen und Räume übereinander.
/// 16 Längeneinheiten und 256 Höheneinheiten des Originals sind eine Einheit in Quake 3, mal `mass`. Türen stehen offen.
struct DukeKarte {
    private struct Flach { var z: Double, art: Int, bild: Int, neigung: Double, schatten: Int, farben: Int, dx: Int, dy: Int }
    private struct Sektor { let w0: Int, n: Int; var decke: Flach, boden: Flach; let marke: Int }
    private struct Wand { var p: SIMD2<Double>, naechste: Int, hinten: Int; let art: Int, bild: Int, maske: Int, schatten: Int, farben: Int, rx: Int, ry: Int, dx: Int, dy: Int }
    struct Ding { let p: SIMD2<Double>, z: Double, art: Int, bild: Int, schatten: Int, farben: Int, rx: Int, ry: Int, sektor: Int, winkel: Double, marke: Int, nummer: Int }
    private var sektoren: [Sektor], waende: [Wand]; private(set) var dinge: [Ding]
    private let duke: Duke, map: String
    /// Duke Nukem duckt sich durch viele Gänge und ist im Verhältnis kleiner als unsere Figur. Damit alles passt, wächst die Map: ab 1,34 stimmen Höhe und Augen, ab 1,40 passen die vielen 40 Einheiten hohen Öffnungen, ab 1,46 stimmt die Breite.
    /// Stufen, Sprunghöhe und Greifweite wachsen über die Schlüssel in worldspawn und an den Items mit.
    let mass: Double
    private func name(_ n: Int, _ farben: Int) -> String { "textures/\(duke.blut ? "bl" : "duke")/t\(n)\(duke.blut && farben > 0 ? "p\(farben)" : "")" }   // Farbtabellen kennt nur der Import von Blood

    init(_ d: Duke, _ map: String) throws {
        duke = d; self.map = map; let mass = d.blut ? 1 : 1.4375; self.mass = mass; let b = try d.blut ? d.blutKarte(map) : d.lies(map + ".MAP"); func kaputt() -> ImportFehler { .init(text: "\(d.titel): \(map) is damaged.") }
        guard b.i32(0) == 7 else { throw kaputt() }
        func i8(_ o: Int) -> Int { o < b.count ? Int(Int8(bitPattern: b[o])) : 0 }; func u8(_ o: Int) -> Int { o < b.count ? Int(b[o]) : 0 }
        let ns = b.u16(20), o1 = 22, nw = b.u16(o1 + 40 * ns), o2 = o1 + 40 * ns + 2, nd = b.u16(o2 + 32 * nw), o3 = o2 + 32 * nw + 2
        guard ns > 0, nw > 0, o3 + 44 * nd <= b.count else { throw kaputt() }
        sektoren = (0..<ns).map { let o = o1 + 40 * $0; func f(_ z: Int, _ s: Int, _ k: Int) -> Flach { .init(z: -Double(b.i32(z)) / 256 * mass, art: b.u16(s), bild: b.u16(k), neigung: -Double(b.i16(k + 2)) / 4096, schatten: i8(k + 4), farben: u8(k + 5), dx: u8(k + 6), dy: u8(k + 7)) }
            return .init(w0: b.u16(o), n: b.u16(o + 2), decke: f(o + 4, o + 12, o + 16), boden: f(o + 8, o + 14, o + 24), marke: b.u16(o + 34)) }
        waende = (0..<nw).map { let o = o2 + 32 * $0; return .init(p: SIMD2(Double(b.i32(o)), -Double(b.i32(o + 4))) / 16 * mass, naechste: b.u16(o + 8), hinten: b.i16(o + 12), art: b.u16(o + 14), bild: b.u16(o + 16), maske: b.u16(o + 18), schatten: i8(o + 20), farben: u8(o + 21), rx: u8(o + 22), ry: u8(o + 23), dx: u8(o + 24), dy: u8(o + 25)) }
        dinge = (0..<nd).map { let o = o3 + 44 * $0; return .init(p: SIMD2(Double(b.i32(o)), -Double(b.i32(o + 4))) / 16 * mass, z: -Double(b.i32(o + 8)) / 256 * mass, art: b.u16(o + 12), bild: b.u16(o + 14), schatten: i8(o + 16), farben: u8(o + 17), rx: u8(o + 20), ry: u8(o + 21), sektor: b.i16(o + 24), winkel: -Double(b.i16(o + 28)) * .pi / 1024, marke: b.i16(o + 38), nummer: b.i16(o + 40)) }.filter { (0..<ns).contains($0.sektor) && simd_reduce_max(simd_abs($0.p)) <= 8192 * mass }   // in E1L7 liegt ein Sprite weit außerhalb der Welt
        guard sektoren.allSatisfy({ $0.n >= 1 && $0.w0 + $0.n <= nw }), waende.allSatisfy({ $0.naechste < nw && $0.hinten < ns }) else { throw kaputt() }
        // Gesprengte Mauern (Marke 13) haben schiefe Bruchkanten, durch die man im Original kriecht. Ducken gibt es hier nicht, also wird das Loch eben und mannshoch.
        for d in dinge where d.bild == 1 && d.marke == 13 && sektoren.indices.contains(d.sektor) {
            let n = wandVon(d.sektor).map { waende[$0].hinten }.filter { $0 >= 0 }, u = n.map { sektoren[$0].boden.z }.min() ?? sektoren[d.sektor].boden.z
            sektoren[d.sektor].boden.neigung = 0; sektoren[d.sektor].decke.neigung = 0; if abs(sektoren[d.sektor].boden.z - u) < 8 * mass { sektoren[d.sektor].boden.z = u }
            if sektoren[d.sektor].decke.z - sektoren[d.sektor].boden.z > 40 * mass { sektoren[d.sektor].decke.z = max(sektoren[d.sektor].decke.z, sektoren[d.sektor].boden.z + 60) }
        }
        // Beweglicher Boden (Marke 31) mit zwei Höhen: Hier steht er still. Ist die untere eine tiefe Grube, käme niemand mehr heraus, dann gilt die obere. Zwei Einheiten tiefer als ringsum, sonst wäre eine ebene Arena für die Bots eine einzige Fläche ohne Wege.
        for d in dinge where d.bild == 1 && d.marke == 31 && sektoren.indices.contains(d.sektor) && d.z - sektoren[d.sektor].boden.z > 200 * mass { sektoren[d.sektor].boden.z = d.z - 2 }
        // Schiebetüren (Marke 25): Das Türblatt ist ein Loch im Sektor, seine freien Ecken rücken zum Öffnen an die Zarge zurück. In E3L4 versperrten sie die Aufzüge.
        for (i, s) in sektoren.enumerated() where s.marke & 0x3fff == 25 {
            let w = Array(wandVon(i)); guard let a = w.first(where: { v in waende[v].hinten < 0 && w.contains { waende[$0].naechste == v && waende[$0].hinten >= 0 } }) else { continue }
            var lauf = [a]; while waende[lauf.last!].hinten < 0, lauf.count <= w.count { lauf.append(waende[lauf.last!].naechste) }
            for k in lauf.indices.dropFirst().dropLast() { waende[lauf[k]].p = waende[2 * k < lauf.count - 1 ? a : lauf.last!].p }
        }
        // Türen sind Sektoren ohne Höhe. Offen heißt: so hoch wie der niedrigste Nachbar.
        for (i, s) in sektoren.enumerated() where s.decke.z - s.boden.z < 40 * mass && (s.marke & 0x3fff != 0 || s.decke.z <= s.boden.z) && s.decke.art & 1 == 0 {
            let n = Set(wandVon(i).map { waende[$0].hinten }).filter { $0 >= 0 }.map { sektoren[$0] }.filter { $0.decke.z - $0.boden.z >= 40 * mass }; guard let u = n.map(\.boden.z).max(), let o = n.map(\.decke.z).min(), o - u >= 56 else { continue }
            sektoren[i].decke.z = o; sektoren[i].boden.z = min(u, max(s.boden.z, n.map(\.boden.z).min()!)); sektoren[i].decke.neigung = 0
        }
    }
    private func wandVon(_ s: Int) -> Range<Int> { sektoren[s].w0..<(sektoren[s].w0 + sektoren[s].n) }
    private func ende(_ w: Int) -> SIMD2<Double> { waende[waende[w].naechste].p }
    /// Höhe an einer Stelle: Schrägen kippen um die erste Wand des Sektors.
    private func ebene(_ s: Int, _ f: Flach) -> Ebene {
        guard f.art & 2 != 0, f.neigung != 0 else { return Ebene(n: D3(0, 0, 1), d: f.z) }
        let a = waende[sektoren[s].w0].p, r = simd_normalize(ende(sektoren[s].w0) - a), q = SIMD2(r.y, -r.x) * f.neigung   // im Original zählt der Abstand nach rechts, y ist gespiegelt
        let n = D3(-q.x, -q.y, 1), l = simd_length(n); return Ebene(n: n / l, d: (f.z - simd_dot(q, a)) / l)
    }
    private static func hoehe(_ e: Ebene, _ p: SIMD2<Double>) -> Double { (e.d - e.n.x * p.x - e.n.y * p.y) / e.n.z }
    /// Der Teil eines Vielecks mit n·x <= d
    private func schneide(_ p: [SIMD2<Double>], _ n: SIMD2<Double>, _ d: Double) -> [SIMD2<Double>] {
        var z: [SIMD2<Double>] = []; for i in p.indices { let a = p[i], b = p[(i + 1) % p.count], x = simd_dot(n, a) - d, y = simd_dot(n, b) - d; if x <= 0.01 { z.append(a) }; if (x > 0.01 && y < -0.01) || (x < -0.01 && y > 0.01) { z.append(a + (b - a) * (x / (x - y))) } }
        return z
    }
    private func drin(_ s: Int, _ q: SIMD2<Double>) -> Bool {
        wandVon(s).reduce(false) { let a = waende[$1].p, b = ende($1); return (a.y > q.y) != (b.y > q.y) && q.x < a.x + (q.y - a.y) / (b.y - a.y) * (b.x - a.x) ? !$0 : $0 }
    }
    /// Zerlegt den Grundriss an seinen eigenen Wänden in konvexe Stücke. Stücke außerhalb (Säulen) fallen weg.
    private func stuecke(_ s: Int) -> [[SIMD2<Double>]] {
        typealias P = SIMD2<Double>
        func flaeche(_ p: [P]) -> Double { p.count < 3 ? 0 : abs(p.indices.reduce(0.0) { let a = p[$1], b = p[($1 + 1) % p.count]; return $0 + a.x * b.y - b.x * a.y }) / 2 }
        var aus: [[P]] = []
        func teile(_ region: [P], _ w: [(P, P)], _ tiefe: Int) {
            guard flaeche(region) > 0.5 else { return }
            var best: (n: P, d: Double)?, wert = Int.max
            for (a, b) in w where simd_distance(a, b) > 0.05 {
                let r = simd_normalize(b - a), n = P(-r.y, r.x), d = simd_dot(n, a), l = region.map { simd_dot(n, $0) - d }
                guard l.max()! > 0.05, l.min()! < -0.05 else { continue }   // liegt auf dem Rand
                let quer = w.filter { let x = simd_dot(n, $0.0) - d, y = simd_dot(n, $0.1) - d; return min(x, y) < -0.05 && max(x, y) > 0.05 }.count
                if quer < wert { wert = quer; best = (n, d) }
            }
            guard let (n, d) = best, tiefe < 200 else { let m = region.reduce(P(), +) / Double(region.count); if drin(s, m) { aus.append(region) }; return }
            for (n, d) in [(n, d), (-n, -d)] {
                teile(schneide(region, n, d), w.compactMap { let x = simd_dot(n, $0.0) - d, y = simd_dot(n, $0.1) - d; if min(x, y) >= -0.02 { return nil }; if max(x, y) <= 0.02 { return $0 }; let m = $0.0 + ($0.1 - $0.0) * (x / (x - y)); return x < 0 ? ($0.0, m) : (m, $0.1) }, tiefe + 1)
            }
        }
        let w = wandVon(s).map { (waende[$0].p, ende($0)) }, a = w.reduce(w[0].0) { simd_min($0, $1.0) }, b = w.reduce(w[0].0) { simd_max($0, $1.0) }
        teile([a, P(b.x, a.y), b, P(a.x, b.y)], w, 0); return aus
    }

    /// Blood ist im Original sehr dunkel und hellt nur auf, was nah ist. Unser Licht kennt keinen Abstand, deshalb bekommen die Schatten mehr
    private func hell(_ schatten: Int) -> V3 { V3(repeating: 64 * powf(max(0.08, 1 - Float(max(0, schatten)) / (duke.blut ? 64 : 34)), duke.blut ? 0.5 : 0.8)) }
    private func licht(_ s: Int, _ n: Int) -> Q3Bau.Licht { .init(w: 1, h: 1, rgb: [hell(s)], luv: Array(repeating: SIMD2(0, 0), count: n)) }

    func alsQ3() throws -> Bytes {
        var z = Q3Bau(); let hoch = D3(0, 0, 1)
        func quer(_ n: SIMD2<Double>, _ p: SIMD2<Double>) -> Ebene { Ebene(n: D3(n.x, n.y, 0), d: simd_dot(n, p)) }
        func eben(_ h: Double) -> Ebene { Ebene(n: hoch, d: h) }
        /// Fläche in der richtigen Drehrichtung ablegen
        func lege(_ p: [D3], _ n: D3, _ shader: String, _ schatten: Int?, flags: Int = 0, _ st: (D3) -> SIMD2<Double>) {
            var q: [D3] = []; for e in p where q.last.map({ simd_distance($0, e) > 0.02 }) ?? true { q.append(e) }; if q.count > 1, simd_distance(q[0], q.last!) <= 0.02 { q.removeLast() }
            guard q.count >= 3 else { return }; if simd_dot((1..<(q.count - 1)).reduce(D3()) { $0 + simd_cross(q[$1] - q[0], q[$1 + 1] - q[0]) }, n) > 0 { q.reverse() }
            z.flaechen.append(.init(shader: shader, flags: flags, normale: V3(n), punkte: q.map { V3($0 - z.drehpunkt) }, st: q.map { SIMD2<Float>(st($0)) }, licht: schatten.map { licht($0, q.count) }))
        }
        let himmel = "textures/\(duke.blut ? "bl" : "duke")/himmel", urBoeden = sektoren.indices.map { ebene($0, sektoren[$0].boden) }, urDecken = sektoren.indices.map { ebene($0, sektoren[$0].decke) }, teile = sektoren.indices.map(stuecke)
        // Drehende Sektoren (Marke 0 dreht um das Gegenstück mit Marke 1) und stampfende Decken (Marke 25), beide mit nur einem Nachbarn. In der festen Welt hat der Drehsektor Boden und Decke seines Nachbarn.
        func nachbarn(_ s: Int) -> Set<Int> { Set(wandVon(s).map { waende[$0].hinten }) }
        let beweglich = dinge.filter { $0.bild == 1 && nachbarn($0.sektor).count == 1 && nachbarn($0.sektor).first! >= 0 }, stampfer = beweglich.filter { $0.marke == 25 }
        let dreher = beweglich.filter { $0.marke == 0 }.compactMap { d in dinge.first { $0.bild == 1 && $0.marke == 1 && $0.nummer == d.nummer }.map { (sektor: d.sektor, um: $0) } }
        var sektoren = self.sektoren, boeden = urBoeden, decken = urDecken
        for d in dreher { let n = nachbarn(d.sektor).first!; sektoren[d.sektor].boden = sektoren[n].boden; sektoren[d.sektor].decke = sektoren[n].decke; boeden[d.sektor] = boeden[n]; decken[d.sektor] = decken[n] }
        func grenze(_ s: Int, _ e: Ebene) -> (Double, Double) { let h = wandVon(s).map { Self.hoehe(e, waende[$0].p) }; return (h.min()!, h.max()!) }
        let tief = sektoren.indices.map { grenze($0, boeden[$0]) }, oben = sektoren.indices.map { grenze($0, decken[$0]) }, kisten = sektoren.indices.map { s in let p = wandVon(s).map { waende[$0].p }; return (p.reduce(p[0]) { simd_min($0, $1) }, p.reduce(p[0]) { simd_max($0, $1) }) }
        func umriss(_ p: [SIMD2<Double>]) -> [Ebene] {
            let m = p.reduce(SIMD2(), +) / Double(p.count); var g: [Ebene] = []
            for i in p.indices { let kante = p[(i + 1) % p.count] - p[i]; guard simd_length(kante) > 0.05 else { continue }; let e = simd_normalize(kante); var n = SIMD2(-e.y, e.x); if simd_dot(n, m - p[i]) > 0 { n = -n }; g.append(quer(n, p[i])) }
            return g
        }
        func trifft(_ p: [SIMD2<Double>], _ b: Int) -> Bool {   // Stück und Sektor im Grundriss
            teile[b].contains { q in
                var r = p.map { D3($0.x, $0.y, 0) }; let m = q.reduce(SIMD2(), +) / Double(q.count)
                for i in q.indices { let k = q[(i + 1) % q.count] - q[i]; guard simd_length(k) > 0.05 else { continue }; let e = simd_normalize(k); var n = SIMD2(-e.y, e.x); if simd_dot(n, m - q[i]) > 0 { n = -n }; r = Q3Bau.schnitt(r, quer(n, q[i] - n * 0.5)); if r.count < 3 { return false } }
                return true
            }
        }
        /// Liegen zwei Sektoren übereinander? Dann darf der Körper des einen nicht in den Raum des anderen ragen.
        func ueberlappt(_ a: Int, _ b: Int) -> Bool {
            guard a != b, simd_reduce_max(simd_max(kisten[a].0, kisten[b].0) - simd_min(kisten[a].1, kisten[b].1)) < -1 else { return false }
            return teile[a].contains { trifft($0, b) }
        }
        let zu = sektoren.indices.map { oben[$0].1 <= tief[$0].0 + 0.5 || teile[$0].isEmpty }   // Buchstaben, Trennflächen und entartete Sektoren: massiv
        var enge = Array(repeating: (-1e9, 1e9), count: sektoren.count)   // so weit reicht der Körper unter dem Boden und über der Decke
        /// Boden und Decke eines Sektors. Ein Stampfer ist nur die Decke, und die reicht `hoeher` hinauf.
        func raum(_ s: Int, hoeher: Double? = nil, ab: Double? = nil) {   // ab: nur der Boden als Klotz, der so tief reicht
            let k = sektoren[s]

            let nachbar = Set(wandVon(s).map { waende[$0].hinten }).filter { $0 >= 0 }, fremd = sektoren.indices.filter { !nachbar.contains($0) && ueberlappt(s, $0) }
            var u = nachbar.map { tief[$0].0 }.reduce(tief[s].0, min) - 16, o = nachbar.map { oben[$0].1 }.reduce(oben[s].1, max) + 16
            for f in fremd { if oben[f].0 <= tief[s].1 { u = max(u, min(oben[f].1, tief[s].0 - 1)) }; if tief[f].1 >= oben[s].0 { o = min(o, max(tief[f].0, oben[s].1 + 1)) } }; if let ab { u = ab } else { enge[s] = (u, o) }; o += hoeher ?? 0
            // Zwei Räume, die sich in der Höhe etwas durchdringen (in Build erlaubt): Der untere bekommt dort seine feste Decke am Boden des oberen, sonst liegt oben eine unsichtbare Platte über dem Boden
            let ganz = hoeher == nil && ab == nil, drueber = ganz ? fremd.filter { oben[$0].1 > oben[s].1 && tief[$0].1 < oben[s].0 && tief[$0].0 > tief[s].1 + 60 * mass } : [], drunter = ganz ? fremd.filter { oben[s].1 > oben[$0].1 && tief[s].1 < oben[$0].0 && tief[s].0 > tief[$0].1 + 60 * mass } : [], (u0, o0) = (u, o)
            if ganz { enge[s] = (drunter.isEmpty ? u : max(u, tief[s].0 - 4), drueber.map { tief[$0].0 }.reduce(o, min)) }   // Stufen daneben bekommen dann eine eigene Platte
            for p in teile[s] {
                let h = drueber.filter { trifft(p, $0) }.map { tief[$0].0 }.min(), dach = h.map { eben($0 - 4) } ?? decken[s]; o = min(o0, h ?? o0); u = drunter.contains { trifft(p, $0) } ? max(u0, tief[s].0 - 4) : u0
                let g = umriss(p)
                if zu[s] { _ = z.brush(g + [eben(o), eben(u).gegen], Q3Bau.fest, flags: k.decke.art & 1 != 0 ? Q3Bau.himmel : 0); continue }
                if hoeher == nil, stampfer.contains(where: { $0.sektor == s }) { _ = z.brush(g + [decken[s], boeden[s].gegen], Q3Bau.meiden) }   // Bots gehen nicht darunter
                if k.marke == 2 { _ = z.brush(g + [decken[s], boeden[s].gegen], Q3Bau.wasser) }   // unter Wasser
                if hoeher == nil { _ = z.brush(g + [boeden[s], eben(u).gegen], Q3Bau.fest) }; if ab == nil {
                    // Die tiefere Decke gilt nur, wo der obere Raum wirklich liegt. Daneben bliebe sonst über ihr ein Loch ins Freie, an dem die Botwege scheitern können.
                    // shortcut: Blood behält die Platte über das ganze Stück, umstellen, wenn dort Botwege an einem Loch scheitern
                    if h != nil, !duke.blut {
                        var rest = [p]
                        for f in drueber where trifft(p, f) { for q in teile[f] {
                            rest = rest.flatMap { r in
                                var r = r, neben: [[SIMD2<Double>]] = []
                                for e in umriss(q) where r.count > 2 { let n = SIMD2(e.n.x, e.n.y); neben.append(schneide(r, -n, -e.d)); r = schneide(r, n, e.d) }
                                guard r.count > 2 else { return neben.filter { $0.count > 2 } }
                                _ = z.brush(umriss(r) + [eben(tief[f].0), eben(tief[f].0 - 4).gegen], Q3Bau.fest); return neben.filter { $0.count > 2 }
                            }
                        } }
                        for r in rest { _ = z.brush(umriss(r) + [eben(o0), decken[s].gegen], Q3Bau.fest, flags: k.decke.art & 1 != 0 ? Q3Bau.himmel : 0) }
                    } else { _ = z.brush(g + [eben(o), dach.gegen], Q3Bau.fest, flags: k.decke.art & 1 != 0 ? Q3Bau.himmel : 0) }
                }
                for (f, e, n) in [(k.boden, boeden[s], boeden[s].n), (k.decke, decken[s], -decken[s].n)].dropFirst(hoeher == nil ? 0 : 1).prefix(ab == nil ? 2 : 1) {
                    let q = p.map { D3($0.x, $0.y, Self.hoehe(e, $0)) }; if f.art & 1 != 0 { lege(q, n, himmel, nil, flags: Q3Bau.himmel) { SIMD2($0.x, $0.y) / 64 }; continue }
                    let (w, h) = duke.groesse(f.bild), a = waende[k.w0].p, r = simd_normalize(ende(k.w0) - a), steil = 1 / e.n.z
                    lege(q, n, name(f.bild, f.farben), f.schatten) { v in   // Lage der Kacheln wie im Original: 4 tauscht, 8 halbiert, 16 und 32 spiegeln, 64 richtet an der ersten Wand aus
                        var t = f.art & 64 != 0 ? { let d = SIMD2(v.x, v.y) - a; return SIMD2(simd_dot(d, r), simd_dot(d, SIMD2(r.y, -r.x)) * steil) }() : SIMD2(v.x, -v.y); t /= mass
                        if f.art & 4 != 0 { t = SIMD2(t.y, t.x) }; if f.art & 8 != 0 { t *= 2 }; if f.art & 16 != 0 { t.x = -t.x }; if f.art & 32 != 0 { t.y = -t.y }
                        return SIMD2(t.x / Double(w) + Double(f.dx) / 256, t.y / Double(h) + Double(f.dy) / 256)
                    }
                }
            }
        }
        sektoren.indices.forEach { raum($0) }

        // Wände: Flächen und hinter jeder geschlossenen Wand ein dünner Körper, an den Ecken auf Gehrung
        struct Ort: Hashable { let x: Int, y: Int; init(_ p: SIMD2<Double>) { x = Int((p.x * 16).rounded()); y = Int((p.y * 16).rounded()) } }
        func aussen(_ w: Int) -> SIMD2<Double> { let r = simd_normalize(ende(w) - waende[w].p); return SIMD2(-r.y, r.x) }
        var von: [Ort: [Int]] = [:], bis: [Ort: [Int]] = [:]; let echt = waende.indices.filter { simd_distance(waende[$0].p, ende($0)) > 0.05 }
        for w in echt where waende[w].hinten < 0 { von[Ort(waende[w].p), default: []].append(w); bis[Ort(ende(w)), default: []].append(w) }
        func gehrung(_ p: SIMD2<Double>, _ w: Int) -> SIMD2<Double> {
            let n = aussen(w), k = Ort(p); guard von[k]?.count == 1, bis[k]?.count == 1 else { return p + n * 4 }
            let a = aussen(bis[k]![0]), b = aussen(von[k]![0]), c = 1 + simd_dot(a, b); return c < 0.3 ? p + n * 4 : p + (a + b) / c * 4
        }
        func wand(_ s: Int, _ w: Int) {
            let l = waende[w], a = l.p, b = ende(w), lang = simd_distance(a, b), n = aussen(w), innen = D3(-n.x, -n.y, 0), k = sektoren[s]; guard !zu[s] else { return }
            func h(_ e: Ebene, _ p: SIMD2<Double>) -> Double { Self.hoehe(e, p) }
            /// Streifen zwischen zwei Ebenen. Schneiden sie sich, bleibt das Dreieck, in dem die obere oben liegt.
            func tafel(_ unten: Ebene, _ ob: Ebene, _ q: Wand, _ bild: Int, _ anker: Double, himmlisch: Bool = false, weg: Double = 0) {
                var p: [D3] = [D3(a.x, a.y, h(unten, a)), D3(b.x, b.y, h(unten, b)), D3(b.x, b.y, h(ob, b)), D3(a.x, a.y, h(ob, a))]
                let da = p[3].z - p[0].z, db = p[2].z - p[1].z; if da <= 0.02 && db <= 0.02 { return }
                if da < 0 || db < 0 { let t = da / (da - db), m = a + (b - a) * t, mz = D3(m.x, m.y, h(ob, m)); p = da < 0 ? [mz, p[1], p[2]] : [p[0], mz, p[3]] }
                if himmlisch { lege(p, innen, himmel, nil, flags: Q3Bau.himmel) { SIMD2($0.x + $0.y, $0.z) / 64 }; return }
                let (bw, bh) = duke.groesse(bild)
                lege(p.map { $0 + innen * weg }, innen, name(bild, q.farben), q.schatten) { v in
                    var t = simd_dot(SIMD2(v.x, v.y) - a, b - a) / (lang * lang); if l.art & 8 != 0 { t = 1 - t }; var y = (anker - v.z) / mass * Double(q.ry) / 8; if q.art & 256 != 0 { y = -y }
                    return SIMD2((t * Double(l.rx) * 8 + Double(q.dx)) / Double(bw), y / Double(bh) + Double(q.dy) / 256)
                }
            }
            if l.hinten < 0 || zu[l.hinten] {
                tafel(boeden[s], decken[s], l, l.bild, l.art & 4 != 0 ? k.boden.z : k.decke.z)
                let a2 = gehrung(a, w), b2 = gehrung(b, w); var g = [quer(-n, a), quer(n, a + n * 4), eben(oben[s].1 + 16), eben(tief[s].0 - 16).gegen]
                for (p, q, i) in [(a, a2, b), (b, b2, a)] { let r = simd_normalize(q - p); var m = SIMD2(-r.y, r.x); if simd_dot(m, i - p) > 0 { m = -m }; g.append(quer(m, p)) }
                _ = z.brush(g, Q3Bau.fest, flags: k.decke.art & 1 != 0 ? Q3Bau.himmel : 0); return
            }
            let v = sektoren[l.hinten], frei = k.decke.art & 1 != 0 && v.decke.art & 1 != 0
            // Liegt über oder unter dem Nachbarn ein anderer Raum, fehlt dessen Körper hinter der Stufe. Dann steht hier eine dünne Platte.
            let laengs = (b - a) / lang, rand = [quer(-n, a), quer(n, a + n), quer(laengs, b + laengs), quer(-laengs, a - laengs)]
            if enge[l.hinten].1 < oben[s].1, oben[l.hinten].0 < oben[s].1 - 1 { _ = z.brush(rand + [eben(oben[s].1 + 1), decken[l.hinten].gegen], Q3Bau.fest) }
            if enge[l.hinten].0 > tief[s].0, tief[l.hinten].1 > tief[s].0 + 1 { _ = z.brush(rand + [boeden[l.hinten], eben(tief[s].0 - 1).gegen], Q3Bau.fest) }
            // Obere Stufe, untere Stufe. Bit 2 heißt: Unten zählt die Wand der Gegenseite.
            tafel(decken[l.hinten], decken[s], l, l.bild, l.art & 4 != 0 ? k.decke.z : v.decke.z, himmlisch: frei)
            let gegen = wandVon(l.hinten).first { simd_distance(waende[$0].p, b) < 0.05 && simd_distance(ende($0), a) < 0.05 }, q = l.art & 2 != 0 ? gegen.map { waende[$0] } ?? l : l
            tafel(boeden[s], boeden[l.hinten], q, q.bild, q.art & 4 != 0 ? k.decke.z : v.boden.z)
            if l.art & (16 | 32) != 0, l.maske > 0 {   // Gitter und Scheiben. Glas gilt als zerschossen.
                let u = max(k.boden.z, v.boden.z), o = min(k.decke.z, v.decke.z); if duke.blut || ![503, 663].contains(l.maske) { tafel(eben(u), eben(o), l, l.maske, l.art & 4 != 0 ? u : o, weg: 0.2) }
            }
            if l.art & 1 != 0, l.art & 16 != 0, duke.blut || ![503, 663, 560, 1280].contains(l.maske) { let r = (b - a) / lang; _ = z.brush([quer(n, a), quer(-n, a - n), quer(r, b), quer(-r, a), eben(min(oben[s].1, oben[l.hinten].1)), eben(max(tief[s].0, tief[l.hinten].0)).gegen], l.art & 64 != 0 ? Q3Bau.fest : Q3Bau.spielerClip) }
        }
        func waendeVon(_ s: Int, zu n: Int? = nil) { for w in wandVon(s) where simd_distance(waende[w].p, ende(w)) > 0.05 && (n == nil || waende[w].hinten == n) { wand(s, w) } }
        sektoren.indices.forEach { waendeVon($0) }

        // Bilder an der Wand und auf dem Boden, Bildpunkt je 1/64 der Dehnung
        for d in dinge where d.art & 48 != 0 && d.art & 0x8000 == 0 && d.rx > 0 && d.bild > 10 {
            let (bw, bh) = duke.groesse(d.bild), b = Double(bw * d.rx) / 64 * mass, h = Double(bh * d.ry) / 64 * mass, r = SIMD2(cos(d.winkel), sin(d.winkel)), l = SIMD2(-r.y, r.x), wand = d.art & 48 == 16
            let mitte = D3(d.p.x + (wand ? r.x * 0.3 : 0), d.p.y + (wand ? r.y * 0.3 : 0), d.z + (wand ? (d.art & 128 != 0 ? -h / 2 : 0) : 0.3)), x = D3(l.x, l.y, 0), y = wand ? hoch : D3(-r.x, -r.y, 0), u0 = wand ? 0.0 : -h / 2
            let p = [mitte - x * b / 2 + y * u0, mitte + x * b / 2 + y * u0, mitte + x * b / 2 + y * (u0 + h), mitte - x * b / 2 + y * (u0 + h)]
            for n in d.art & 64 != 0 ? [wand ? D3(r.x, r.y, 0) : hoch] : wand ? [D3(r.x, r.y, 0)] : [hoch, -hoch] {
                lege(p, n, name(d.bild, d.farben), d.schatten) { v in let q = v - p[0]; var s = simd_dot(q, x) / b, t = 1 - simd_dot(q, y) / h; if d.art & 4 != 0 { s = 1 - s }; if d.art & 8 != 0 { t = 1 - t }; return SIMD2(s, t) }
            }
            if !wand, d.art & 1 != 0 { _ = z.brush([quer(r, d.p + r * h / 2), quer(-r, d.p - r * h / 2), quer(l, d.p + l * b / 2), quer(-l, d.p - l * b / 2), eben(d.z), eben(d.z - 4).gegen], Q3Bau.fest) }
        }
        // Nicht im Original: Auf den Sims im Westen von BB7 führt sonst kein Weg, im Original vermutlich nur mit Sprungstiefeln. Die Bahn bleibt frei, auch wenn man am Rand des Feldes auftritt. Das Feld ist klein und liegt an der Mauer, damit man im Gang daran vorbeikommt.
        let sprung: D3? = duke.blut && map == "BB7" ? D3(1730, -1728, -96) : nil
        if let f = sprung {
            let r = 14.0, p: [D3] = [D3(f.x - r, f.y - r, f.z + 1.5), D3(f.x - r, f.y + r, f.z + 1.5), D3(f.x + r, f.y + r, f.z + 1.5), D3(f.x + r, f.y - r, f.z + 1.5)]
            lege(p, hoch, name(501, 0), nil) { v in SIMD2<Double>((v.x - p[0].x) / 28, (v.y - p[0].y) / 28) }
        }
        z.raumbaum()
        z.objekte = Q3Bau.eintrag([("classname", "worldspawn"), ("era_step", "\(Int((24 * mass).rounded(.up)))")] + (mass > 1 ? [("gravity", "\(Int(800 / mass))"), ("scale", "\(mass)")] : []))   // leichter, damit Sprünge mit der Map wachsen und Stürze so viel schaden wie vorher
             + tore(&z, urBoeden, teile)
        /// Was `bau` anlegt, wird ein bewegliches Bauteil.
        func bauteil(_ was: [(String, String)], _ bau: () -> Void) {
            let b = z.brushes.count, f = z.flaechen.count; bau(); let p = z.flaechen[f...].flatMap(\.punkte); guard let e = p.first, z.brushes.count > b else { return }
            z.teile.append(.init(min: p.reduce(e) { simd_min($0, $1) }, max: p.reduce(e) { simd_max($0, $1) }, flaechen: f..<z.flaechen.count, brushes: b..<z.brushes.count)); z.objekte += Q3Bau.eintrag(was + [("model", "*\(z.teile.count - 1)")])
        }
        if let s = sprung { let m = V3(s), a: V3 = m - V3(8, 8, 0), b: V3 = m + V3(8, 8, 18), k = z.brushes.count
            if z.brush(UT4Karte.kiste(a, b), 0x40000000) != nil {
                z.teile.append(.init(min: a, max: b, flaechen: 0..<0, brushes: k..<z.brushes.count))
                z.objekte += Q3Bau.eintrag([("classname", "trigger_push"), ("model", "*\(z.teile.count - 1)"), ("target", "sims")]) + Q3Bau.eintrag([("classname", "target_position"), ("targetname", "sims"), ("origin", "1710 -1650 110")])
            }
        }
        for d in dreher { let s = d.sektor, n = nachbarn(s).first!, tempo = dinge.first { $0.bild == 10 && $0.sektor == s }?.marke ?? 256   // je Schritt ein Achtel davon, 26 Schritte je Sekunde, 2048 sind eine Umdrehung
            sektoren[s] = self.sektoren[s]; boeden[s] = urBoeden[s]; decken[s] = urDecken[s]; z.drehpunkt = D3(d.um.p.x, d.um.p.y, 0)
            bauteil([("classname", "func_rotating"), ("origin", "\(d.um.p.x) \(d.um.p.y) 0"), ("speed", "\((d.um.winkel < -.pi ? 1 : -1) * (tempo / 8) * 26 * 360 / 2048)")]) { raum(s); waendeVon(n, zu: s) }; z.drehpunkt = D3()
        }
        for d in stampfer { let s = d.sektor, n = nachbarn(s).first!, hub = (self.sektoren[s].decke.z - self.sektoren[s].boden.z) / 2, alt = decken[n]; guard hub > 8 else { continue }   // gebaut in halber Höhe
            sektoren[s].decke.z -= hub; decken[s].d -= hub * decken[s].n.z; decken[n] = eben(oben[s].1 + hub)
            bauteil([("classname", "func_bobbing"), ("height", "\(hub)"), ("speed", "\(4 * hub / 416 / mass)"), ("phase", "\(asin(max(-1, min(1, (d.z - self.sektoren[s].boden.z) / hub - 1))) / 2 / .pi)")]) { raum(s, hoeher: 2 * hub); waendeVon(n, zu: s) }; decken[n] = alt
        }
        for d in dinge where d.bild == 1 && d.marke == Duke.aufzug {   // Blood: ein Klotz mit dem Boden des Sektors, der von seiner oberen Lage herunterfährt. Der feste Boden liegt in der unteren.
            let s = d.sektor, unten = sektoren[s].boden.z, alt = (sektoren[s], boeden[s], decken[s]); sektoren[s].boden.z = d.z; boeden[s] = eben(d.z); decken[s] = eben(1e5)
            bauteil([("classname", "func_plat"), ("height", "\(d.z - unten - 1)"), ("speed", "200")]) { raum(s, ab: unten - 1); for n in nachbarn(s) where n >= 0 { waendeVon(n, zu: s) } }
            (sektoren[s], boeden[s], decken[s]) = alt
        }
        z.objekte += ware(z, urBoeden)
        z.gitterLicht = { q in
            let p = SIMD2(Double(q.x), Double(q.y)), h = Double(q.z)
            for s in sektoren.indices where p.x >= kisten[s].0.x && p.y >= kisten[s].0.y && p.x <= kisten[s].1.x && p.y <= kisten[s].1.y && drin(s, p) && h > Self.hoehe(boeden[s], p) && h < Self.hoehe(decken[s], p) { return hell((sektoren[s].boden.schatten + min(sektoren[s].boden.schatten, sektoren[s].decke.schatten)) / 2) }
            return nil
        }
        return z.datei()
    }

    /// Transporter und Aufzüge (Marken 7 und 17 am Sprite Nummer 1) führen zu ihrem Gegenstück mit derselben Nummer.
    /// Verbinden sie ein Becken (Sektor 1) mit dem Raum unter Wasser (Sektor 2), taucht man im Original geduckt ab und schwimmt wieder hinauf. Ducken gibt es hier nicht: Die Mitte des Beckens führt hinab, die Decke des Wassers hinauf neben das Becken.
    private func tore(_ z: inout Q3Bau, _ boeden: [Ebene], _ teile: [[[SIMD2<Double>]]]) -> String {
        var aus = ""; func breit(_ s: Int, _ m: Double? = nil) -> Bool { let m = m ?? 32 * mass, p = wandVon(s).map { waende[$0].p }; return simd_reduce_min(p.reduce(p[0]) { simd_max($0, $1) } - p.reduce(p[0]) { simd_min($0, $1) }) >= m }
        let paare = dinge.indices.filter { dinge[$0].bild == 1 && [7, 17].contains(dinge[$0].marke) && breit(dinge[$0].sektor) }   // winzige Sektoren sind nur Beiwerk im Becken
        for i in paare { guard let j = paare.first(where: { $0 != i && dinge[$0].nummer == dinge[i].nummer && dinge[$0].marke == dinge[i].marke }) else { continue }
            let a = dinge[i], b = dinge[j], unten = Self.hoehe(boeden[a.sektor], a.p), steht = a.z - unten < 32 * mass
            /// Richtung zum offenen Nachbarn: dort kommt man an, das Tor liegt auf der anderen Seite
            func tuer(_ d: Ding) -> Int? { let k = sektoren[d.sektor]; return wandVon(d.sektor).filter { let h = waende[$0].hinten; guard h >= 0 else { return false }; let v = sektoren[h]; return min(k.decke.z, v.decke.z) - max(k.boden.z, v.boden.z) >= 56 && breit(h) }.max { simd_distance(waende[$0].p, ende($0)) < simd_distance(waende[$1].p, ende($1)) } }
            func vorn(_ d: Ding) -> SIMD2<Double> { guard let w = tuer(d) else { return SIMD2(cos(d.winkel), sin(d.winkel)) }; let m = (waende[w].p + ende(w)) / 2 - d.p; return simd_length(m) > 1 ? simd_normalize(m) : SIMD2(1, 0) }
            /// Mitte und Richtung der Öffnung zum breitesten offenen Nachbarn, gemittelt über alle Wände dorthin: Kabinen und Becken sind oft achteckig.
            func oeffnung(_ d: Ding) -> (mitte: SIMD2<Double>, hinaus: SIMD2<Double>)? {
                guard let t = tuer(d) else { return nil }; let w = wandVon(d.sektor).filter { waende[$0].hinten == waende[t].hinten }, l = w.reduce(0) { $0 + simd_distance(waende[$1].p, ende($1)) }
                let q = w.reduce(SIMD2<Double>()) { let r = ende($1) - waende[$1].p; return $0 + SIMD2(-r.y, r.x) }; guard simd_length(q) > 1 else { return nil }
                return (w.reduce(SIMD2()) { $0 + (waende[$1].p + ende($1)) / 2 * simd_distance(waende[$1].p, ende($1)) } / l, simd_normalize(q))
            }
            /// Enge Kabinen (in E1L7 32 Einheiten): Dort kommt man vor der Öffnung an, sonst steckt man in der Seitenwand.
            func davor(_ d: Ding) -> (mitte: SIMD2<Double>, hinaus: SIMD2<Double>)? { steht && !breit(d.sektor, 48) ? oeffnung(d) : nil }
            let hinab = sektoren[a.sektor].marke == 1 && sektoren[b.sektor].marke == 2, hinauf = sektoren[a.sektor].marke == 2 && sektoren[b.sektor].marke == 1, oben = sektoren[a.sektor].decke.z
            let r = vorn(a), b0 = z.brushes.count, z0 = hinauf ? oben - 4 : steht ? unten : a.z - 32, z1 = hinauf ? oben : steht ? unten + 64 : a.z + 32
            var lo = V3(repeating: 1e9), hi = V3(repeating: -1e9)
            for p in teile[a.sektor] { let m = p.reduce(SIMD2(), +) / Double(p.count); var g = [Ebene(n: D3(0, 0, 1), d: z1), Ebene(n: D3(0, 0, -1), d: -z0)]
                for k in p.indices { let e = p[(k + 1) % p.count] - p[k]; guard simd_length(e) > 0.05 else { continue }; let q = simd_normalize(e); var n = SIMD2(-q.y, q.x); if simd_dot(n, m - p[k]) > 0 { n = -n }; g.append(Ebene(n: D3(n.x, n.y, 0), d: simd_dot(n, p[k]))) }
                if hinab { for n in [SIMD2(1.0, 0), SIMD2(-1, 0), SIMD2(0, 1), SIMD2(0, -1)] { g.append(Ebene(n: D3(n.x, n.y, 0), d: simd_dot(n, a.p) + 8)) } } else if let o = davor(a) { g.append(Ebene(n: D3(o.hinaus.x, o.hinaus.y, 0), d: simd_dot(o.hinaus, o.mitte) - 8)) } else if steht, !hinauf { g.append(Ebene(n: D3(r.x, r.y, 0), d: simd_dot(r, a.p) - 4)) }   // nur die hintere Hälfte, sonst käme man beim Aussteigen gleich zurück
                if z.brush(g, 0x40000000) != nil { for q in p { lo = simd_min(lo, V3(Float(q.x), Float(q.y), Float(z0))); hi = simd_max(hi, V3(Float(q.x), Float(q.y), Float(z1))) } }
            }
            guard z.brushes.count > b0 else { continue }
            let rand = davor(b) ?? (hinauf ? oeffnung(b) : nil), s = rand?.hinaus ?? vorn(b), ecken = wandVon(b.sektor).map { waende[$0].p }
            let ziel = rand.map { $0.mitte + s * 32 } ?? (steht || hinab || hinauf ? b.p + s * (hinab ? 0 : 24) : ecken.reduce(SIMD2(), +) / Double(ecken.count))   // in einen Schacht passt man nur in der Mitte
            // Höchster Boden unter der Figur, sonst steckte sie neben einem Becken in der Stufe.
            let boden = rand == nil ? Self.hoehe(boeden[b.sektor], ziel) : [(-15.0, -15.0), (15, -15), (-15, 15), (15, 15), (0, 0)].compactMap { e in let q = ziel + SIMD2(e.0, e.1); return sektoren.indices.filter { drin($0, q) }.map { Self.hoehe(boeden[$0], q) }.filter { abs($0 - sektoren[b.sektor].boden.z) <= 24 * mass }.max() }.max() ?? Self.hoehe(boeden[b.sektor], ziel)
            let hoehe = steht || hinauf ? boden + 25 : max(boden + 25, b.z - 66)   // im Schacht: unter dem Gegentor, sonst ginge es gleich zurück
            let f = z.flaechen.count
            aus += Q3Bau.eintrag([("classname", "trigger_teleport"), ("model", "*\(z.teile.count)"), ("target", "tor\(i)")]) + Q3Bau.eintrag([("classname", "misc_teleporter_dest"), ("targetname", "tor\(i)"), ("origin", "\(Int(ziel.x)) \(Int(ziel.y)) \(Int(hoehe))"), ("angle", "\(Int(atan2(s.y, s.x) * 180 / .pi))")])
            z.teile.append(.init(min: lo, max: hi, flaechen: f..<f, brushes: b0..<z.brushes.count))
        }
        return aus
    }
    private func ware(_ bau: Q3Bau, _ boeden: [Ebene]) -> String {
        let art: [Int: (String, Int?)] = [21: ("ammo_bullets", 48), 22: ("weapon_machinegun", nil), 23: ("weapon_rocketlauncher", nil), 24: ("weapon_plasmagun", nil), 25: ("weapon_railgun", nil), 26: ("weapon_grenadelauncher", nil), 27: ("ammo_grenades", 1), 28: ("weapon_shotgun", nil), 29: ("weapon_bfg", nil), 32: ("weapon_railgun", nil),
            37: ("ammo_cells", 25), 40: ("ammo_bullets", 12), 41: ("ammo_bullets", 50), 42: ("ammo_bfg", 15), 44: ("ammo_rockets", 5), 45: ("ammo_slugs", 5), 46: ("ammo_slugs", 5), 47: ("weapon_grenadelauncher", nil), 49: ("ammo_shells", 10),
            51: ("item_health", 10), 52: ("item_health", 30), 53: ("item_health_large", nil), 54: ("item_armor_combat", 100), 100: ("item_health_mega", nil)].merging(Duke.blutWaren) { a, _ in a }
        return dinge.map { d in
            let unten = Self.hoehe(boeden[d.sektor], d.p), z = Int((duke.blut && d.bild == 1405 ? unten : max(d.z, unten)).rounded(.up)), ort = "\(Int(d.p.x)) \(Int(d.p.y)) "
            if d.bild == 1405 { return d.marke == 0 ? Q3Bau.eintrag([("classname", "info_player_deathmatch"), ("origin", ort + "\(z + 26)"), ("angle", "\(Int(d.winkel * 180 / .pi))")]) : "" }   // Marke 1 gilt nur für das gemeinsame Spiel
            guard let (n, menge) = art[d.bild] else { return "" }
            let q = bau.frei(D3(Double(Int(d.p.x)), Double(Int(d.p.y)), Double(z + 16))) { q in let p = SIMD2(q.x, q.y); return sektoren.indices.contains { drin($0, p) && q.z > Self.hoehe(boeden[$0], p) && q.z < Self.hoehe(ebene($0, sektoren[$0].decke), p) } }
            return Q3Bau.eintrag([("classname", n), ("origin", "\(Int(q.x)) \(Int(q.y)) \(Int(q.z))"), ("wait", n.hasPrefix("weapon_") ? "5" : "30")] + (duke.blut ? Fund.gun(11, "\(d.bild - Duke.ware)") : Fund.gun(5, "\(d.bild)") + [("bild", "\(d.bild)")]) + (menge.map { [("count", "\($0)")] } ?? []) + (mass > 1 ? [("reach", "\(Int(64 * (mass - 1)))")] : []))   // An Items auf Simsen und in Schlitzen greift man von unten oder von der Seite. Beide sind gewachsen, die Figur nicht
        }.joined()
    }
}
