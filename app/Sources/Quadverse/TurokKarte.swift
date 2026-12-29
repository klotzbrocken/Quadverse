import Foundation
#if canImport(simd)
import simd
#endif

/// Rechnet eine Arena aus Turok 2 um. Ein Level besteht nur aus platzierten Bauteilen, Lampen und einem Laufnetz aus Dreiecken: Das Original prüft Schritte allein am Netz.
/// Startplätze und Waren stehen nicht in der Datei, sie werden hier gleichmäßig auf die ebenen Felder des Netzes verteilt.
struct TurokKarte {
    static let mass: Float = 0.52
    struct Feld { let p: [V3], steil: Bool, klettern: Bool, nachbar: [Int]; var mitte: V3 { (p[0] + p[1] + p[2]) / 3 }; var flaeche: Float { simd_length(simd_cross(p[1] - p[0], p[2] - p[0])) / 2 } }
    private struct Lampe { let ort: V3, weite: V3, farbe: V3 }
    let t: Turok, s: Turok.Satz, datei: String, teile: [Bytes]; var himmel = false

    /// `ort`: Datei im Archiv und Nummer der Map darin
    init(_ t: Turok, _ ort: String) throws {
        let w = ort.split(separator: "|").map(String.init); self.t = t; datei = w[0]; s = try t.satz(datei); let n = Int(w.last ?? "") ?? -1
        guard s.karten.indices.contains(n) else { throw ImportFehler(text: "Turok 2: map \(ort) is missing.") }
        teile = Turok.kinder(s.karten[n]); guard teile.count > 6, teile[0].count >= 20 else { throw ImportFehler(text: "Turok 2: map \(ort) is damaged.") }
    }
    /// Turok zählt die Höhe in y
    private static func q3(_ v: V3) -> V3 { V3(v.x, v.z, v.y) * mass }

    func netz() throws -> [Feld] {
        let k = Turok.kinder(try rnc(teile[1])); guard k.count > 2 else { throw ImportFehler(text: "Turok 2: the walk mesh is damaged.") }
        let p = Turok.tabelle(k[1]).map { Self.q3(V3(Float($0.i32(0)), Float($0.i32(4)), Float($0.i32(8))) * 0.03 / 1.024) }
        return try Turok.tabelle(k[2]).map { f in let e = (0..<3).map { f.u16(10 + 2 * $0) }; guard e.allSatisfy(p.indices.contains) else { throw ImportFehler(text: "Turok 2: the walk mesh is damaged.") }
            return Feld(p: e.map { p[$0] }, steil: f[0] & 8 != 0, klettern: f[0] & 16 != 0 && f[0] & 8 != 0, nachbar: (0..<3).map { f.u16(4 + 2 * $0) }) }
    }

    /// Schneidet ein schräges Feld in waagerechte Stufen von 8 Einheiten Höhe
    static func stufen(_ p: [V3]) -> [[V3]] {
        let hoch = D3(0, 0, 1), oben = Double(p.map(\.z).max()!), k = Int((Double(p.map(\.z).min()!) / 8).rounded(.down))
        return (k...max(k, Int((oben / 8).rounded(.up)) - 1)).map { i in let h = Double(i) * 8
            return Q3Bau.schnitt(Q3Bau.schnitt(p.map { D3($0) }, Ebene(n: hoch, d: h + 8)), Ebene(n: -hoch, d: -h)).map { V3(Float($0.x), Float($0.y), Float(min(h + 8, oben))) }
        }.filter { $0.count >= 3 }
    }

    func alsQ3() throws -> (karte: Bytes, stoffe: [String: UT4Karte.Stoff]) {
        var z = Q3Bau(), stoffe: [String: UT4Karte.Stoff] = [:], masse: [String: SIMD3<Float>] = [:], lampen: [Lampe] = [], bekannt = Set<Bytes>()
        let raster = teile[0].f32(0), grund = V3(Float(teile[0][15]), Float(teile[0][14]), Float(teile[0][13])) / 255, felder = try netz()
        var dinge: [(modell: Int, ort: V3, mass: V3, dreh: simd_quatf)] = []
        for zelle in Turok.kinder(teile[5]) {
            let q = Turok.kinder(zelle); guard q.count > 1 else { continue }
            for x in Turok.tabelle(q[0]) where x.count >= 27 {   // Bauteile auf dem Raster, in Vierteldrehungen
                let f = x[24], w = Float(x[10] & 3) * .pi / 4, s = x.f32(4)
                dinge.append((x.u16(14), V3(Float(x[25]) * raster * (f & 16 != 0 ? -1 : 1), Float(x.i16(16)) * 5.12, Float(x[26]) * raster * (f & 32 != 0 ? -1 : 1)), V3(repeating: s), simd_quatf(ix: 0, iy: sin(w), iz: 0, r: cos(w))))
            }
            for x in Turok.tabelle(q[1]) where x.count >= 51 {   // frei gestellte
                func b(_ i: Int) -> Float { Float(Int8(bitPattern: x[47 + i])) / 127 }
                dinge.append((x.u16(40), V3(x.f32(16), x.f32(20), x.f32(24)), V3(x.f32(4), x.f32(8), x.f32(12)), simd_quatf(ix: b(0), iy: b(1), iz: b(2), r: b(3)).normalized))
            }
            if q.count > 3 { for x in Turok.tabelle(q[3]) where x.count >= 72 && bekannt.insert(x).inserted {   // jede Lampe steht in allen Zellen, die sie erreicht
                func i(_ n: Int) -> Float { Float(x.i32(4 * n)) }; let r = V3(i(6), i(7), i(8)); guard simd_reduce_min(r) > 0 else { continue }
                lampen.append(Lampe(ort: Self.q3(V3(i(0), i(1), i(2)) / 65536), weite: Self.q3(V3(repeating: 4294967296) / r), farbe: V3(i(15), i(16), i(17)) / 1_073_741_824))
            } }
        }
        /// Grundlicht der Map und alle Lampen, 128 zeigt die Textur unverändert
        func licht(_ p: V3, _ n: V3?) -> V3 {
            var l = grund * 0.9 + 0.1
            for a in lampen { let d = (a.ort - p) / a.weite, w = simd_length(d); if w >= 1 { continue }; let e = a.ort - p, seite = n.map { 0.4 + 0.6 * max(0, simd_dot($0, e) / max(1, simd_length(e))) } ?? 0.7; l += a.farbe * (1 - w * w) * seite * 3.2 }
            let h = max(l.x, l.y, l.z); return l / h * min(1.9, powf(h, 0.7) * 1.5) * 128
        }

        var lo = V3(repeating: 1e9), hi = V3(repeating: -1e9), becken: [(V3, V3)] = []
        for d in dinge where simd_reduce_max(simd_abs(d.ort)) < 20000 {
            func ort(_ p: V3) -> V3 { Self.q3(d.dreh.act(V3(p.x * d.mass.x, p.z * d.mass.z, p.y * d.mass.y)) + d.ort) }
            var fest: [[V3]] = [], nass: [[V3]] = []
            for n in try t.netze(s, d.modell) {
                guard n.bild >= 0, let b = try? t.textur(s, n.bild) else { continue }
                let bild = try t.bild(s, n.bild), art: Unreal.Mischung = b.leuchtet ? .licht : bild.px.contains(-1) ? .maske : .dicht
                let grundname = "textures/tk/" + b.name.lowercased().map { $0.isLetter || $0.isNumber ? String($0) : "_" }.joined(), farbe = String(format: "%06x", (n.farbe & 255) << 16 | n.farbe & 0xff00 | n.farbe >> 16 & 255), name = grundname + (art == .licht ? "_\(farbe)_a" : art == .maske ? "_m" : "")
                stoffe[name] = .init(voll: "\(datei)|\(n.bild)" + (art == .licht ? "|\(farbe)" : ""), grund: grundname, art: art, ecken: true)
                var ec = n.ecken.map { e -> (p: V3, st: SIMD2<Float>, n: V3) in let r = d.dreh.act(V3(e.n.x, e.n.z, e.n.y)); return (ort(e.p), SIMD2(e.st.0, e.st.1), V3(r.x, r.z, r.y)) }, tri: [[Int]] = stride(from: 0, to: n.tri.count, by: 3).map { [n.tri[$0], n.tri[$0 + 1], n.tri[$0 + 2]] }
                for i in tri.indices { let e = tri[i].map { ec[$0] }; if simd_dot(simd_cross(e[1].p - e[0].p, e[2].p - e[0].p), e[0].n + e[1].n + e[2].n) > 0 { tri[i].swapAt(1, 2) } }   // Quake 3 dreht andersherum
                for f in tri {
                    let e = f.map { ec[$0] }; if b.name.lowercased().hasPrefix("wter") { nass.append(e.map(\.p)) } else if art == .dicht || b.name.hasPrefix("ladder") { fest.append(e.map(\.p)) }
                    let e1 = e[1].p - e[0].p, e2 = e[2].p - e[0].p, a1 = e[1].st - e[0].st, a2 = e[2].st - e[0].st, det = a1.x * a2.y - a2.x * a1.y
                    if abs(det) > 1e-6 { let g = simd_length(simd_cross(e1, e2)); masse[name, default: .zero] += SIMD3(log(max(0.01, simd_length((e1 * a2.y - e2 * a1.y) / det))), log(max(0.01, simd_length((e2 * a1.x - e1 * a2.x) / det))), 1) * g }
                }
                // Lange Kanten halbieren, bis das Licht der Lampen genug Ecken findet. Beide Nachbarn teilen dieselbe Kante, es entstehen keine Lücken.
                var mitte: [SIMD2<Int>: Int] = [:], alle = tri, lang = true
                while lang { lang = false; var neu: [[Int]] = []
                    for f in alle {
                        let m = (0..<3).map { i -> Int? in let a = f[i], b = f[(i + 1) % 3]; guard simd_distance(ec[a].p, ec[b].p) > 110 else { return nil }; let k = SIMD2(min(a, b), max(a, b)); if let j = mitte[k] { return j }
                            ec.append(((ec[a].p + ec[b].p) / 2, (ec[a].st + ec[b].st) / 2, ec[a].n + ec[b].n)); mitte[k] = ec.count - 1; return ec.count - 1 }
                        let zahl = m.compactMap { $0 }.count; if zahl == 0 { neu.append(f); continue }; lang = true
                        if zahl == 3 { neu += [[f[0], m[0]!, m[2]!], [m[0]!, f[1], m[1]!], [m[2]!, m[1]!, f[2]], [m[0]!, m[1]!, m[2]!]]; continue }
                        let r = (0..<3).first { m[$0] != nil && (zahl == 1 || m[($0 + 1) % 3] != nil) }!, g = (0..<3).map { f[(r + $0) % 3] }, u = m[r]!
                        if zahl == 1 { neu += [[g[0], u, g[2]], [u, g[1], g[2]]] } else { let v = m[(r + 1) % 3]!; neu += [[u, g[1], v], [g[0], u, v], [g[0], v, g[2]]] }
                    }; alle = neu
                }
                var fl = Q3Bau.Flaeche(shader: name, normale: V3(0, 0, 1), punkte: [], st: []), platz: [Int: Int] = [:]; fl.dreiecke = []
                func ab() { if !fl.punkte.isEmpty { z.flaechen.append(fl) }; fl.punkte = []; fl.st = []; fl.farben = []; fl.dreiecke = []; platz = [:] }
                for f in alle { if fl.punkte.count > 990 { ab() }
                    for k in f { if platz[k] == nil { platz[k] = fl.punkte.count; let e = ec[k]; fl.punkte.append(e.p); fl.st.append(e.st); fl.farben.append(n.art & 2 != 0 ? V3(repeating: 128) : licht(e.p, simd_length(e.n) > 0 ? simd_normalize(e.n) : nil)); lo = simd_min(lo, e.p); hi = simd_max(hi, e.p) }; fl.dreiecke!.append(platz[k]!) }
                }; ab()
            }
            for p in UT4Karte.vielecke(nass) {   // Wasser trägt nicht: bis zum Boden des Laufnetzes darunter füllen. Bots gehen außen herum, sie halten Schwimmen sonst für die Abkürzung. shortcut: rechteckig, bei schrägen Ufern nach Vieleck
                let a = p.reduce(p[0]) { simd_min($0, $1) }, b = p.reduce(p[0]) { simd_max($0, $1) }
                let grund = felder.filter { !$0.steil && $0.mitte.x > a.x && $0.mitte.x < b.x && $0.mitte.y > a.y && $0.mitte.y < b.y && $0.mitte.z < a.z - 16 }.map(\.mitte.z).min() ?? a.z - 64
                _ = z.brush(UT4Karte.kiste(V3(a.x, a.y, grund - 8), b), Q3Bau.wasser | Q3Bau.meiden); becken.append((V3(a.x, a.y, grund - 8), b))
            }
            guard let p0 = fest.first?.first else { continue }
            let v = UT4Karte.vielecke(fest), a = fest.joined().reduce(p0) { simd_min($0, $1) }, b = fest.joined().reduce(p0) { simd_max($0, $1) }
            if v.count > 40, simd_reduce_max(b - a) < 90 { _ = z.brush(UT4Karte.kiste(a, b), Q3Bau.ohneBots) } else { for p in v { z.platte(p, klein: p.allSatisfy { simd_distance($0, p[0]) < 24 }, Q3Bau.ohneBots) } }
        }
        guard lo.x < hi.x else { throw ImportFehler(text: "Turok 2: the map is empty.") }
        for k in 0..<3 { for oben in [false, true] { var a = lo - 80, b = hi + 80; if oben { a[k] = hi[k] + 64 } else { b[k] = lo[k] - 64 }; _ = z.brush(UT4Karte.kiste(a, b), Q3Bau.fest) } }   // eine Hülle um alles

        // Die Wege der Bots folgen dem Laufnetz: ebene Felder sind Boden für alle, Steilwände und der Rand halten nur Bots auf. Die vielen schiefen Flächen der Höhlen würden bspc Minuten kosten.
        // Turok läuft bis 60 Grad hinauf, Quake 3 rutscht ab 45 ab: Solche Felder werden zu Stufen, sonst kommt im Tempel niemand über die Treppen nach oben.
        func jaeh(_ f: Feld) -> Bool { let n = UT4Karte.lot(f.p); return !f.steil && abs(n.z) < 0.72 * simd_length(n) }
        for steil in [false, true] { for p in UT4Karte.vielecke(felder.filter { $0.steil == steil && !jaeh($0) }.map(\.p)) { z.platte(p, klein: false, steil ? Q3Bau.nurBots : Q3Bau.fest) } }
        for f in felder where jaeh(f) { for p in Self.stufen(f.p) { z.platte(p, klein: false, Q3Bau.fest) } }
        // Neben den Tempeltreppen führt das Laufnetz geradewegs durch die Wange nach unten; dort blieben Bots hängen.
        func rand(_ f: Feld, _ i: Int) -> Bool { let n = f.nachbar[i]; guard felder.indices.contains(n) else { return true }; let l = UT4Karte.lot(f.p); return abs(l.z) < 0.95 * simd_length(l) && ![f.p[i], f.p[(i + 1) % 3]].allSatisfy { e in felder[n].p.contains { simd_distance($0, e) < 1 } } }
        for f in felder where !f.steil { for i in 0..<3 where rand(f, i) { let a = f.p[i], b = f.p[(i + 1) % 3], h = V3(0, 0, 120); if simd_distance(a, b) > 1 { z.platte([a, b, b + h, a + h], klein: false, Q3Bau.nurBots) } } }

        if himmel {   // unter freiem Himmel: ein Kasten um die Map, jede Ära zeigt darauf ihren eigenen
            let a = lo - 60, b = hi + 60, e = [V3(a.x, a.y, a.z), V3(b.x, a.y, a.z), V3(b.x, b.y, a.z), V3(a.x, b.y, a.z), V3(a.x, a.y, b.z), V3(b.x, a.y, b.z), V3(b.x, b.y, b.z), V3(a.x, b.y, b.z)]
            for f in [[4, 5, 6, 7], [0, 1, 5, 4], [1, 2, 6, 5], [2, 3, 7, 6], [3, 0, 4, 7]] { var p = f.map { e[$0] }; let n = simd_normalize((a + b) / 2 - (p[0] + p[2]) / 2); if simd_dot(UT4Karte.lot(p), n) > 0 { p.reverse() }; z.flaechen.append(.init(shader: "textures/tk/himmel", flags: Q3Bau.himmel, normale: n, punkte: p, st: p.map { _ in SIMD2(0, 0) })) }
        }

        /// Der Punkt auf dem Laufnetz unter oder knapp über `p`
        func boden(_ p: V3) -> V3? {
            felder.compactMap { f -> V3? in
                let a = f.p[0], n = simd_cross(f.p[1] - a, f.p[2] - a); guard !f.steil, abs(n.z) > 1e-3, (0..<3).allSatisfy({ i in let a = f.p[i], b = f.p[(i + 1) % 3]; return ((b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x)) * n.z >= 0 }) else { return nil }
                let q = V3(p.x, p.y, a.z - ((p.x - a.x) * n.x + (p.y - a.y) * n.y) / n.z); return abs(q.z - p.z) < 90 ? q : nil
            }.min { abs($0.z - p.z) < abs($1.z - p.z) }
        }
        // Kletterwände: Quadverse kennt kein Klettern, am Fuß hebt ein leuchtendes Feld nach oben. Damit kommen auch Bots hinauf.
        var spruenge: [(fuss: V3, ziel: V3, blick: Int?)] = [], offen = Set(felder.indices.filter { felder[$0].klettern })
        while let erstes = offen.min() {
            var gruppe = [erstes], i = 0; offen.remove(erstes)
            while i < gruppe.count { for n in felder[gruppe[i]].nachbar where offen.remove(n) != nil { gruppe.append(n) }; i += 1 }
            let p = gruppe.flatMap { felder[$0].p }, unten = p.map(\.z).min()!, oben = p.map(\.z).max()!; if oben - unten < 40 { continue }
            func rand(_ h: Float) -> (V3, V3)? {   // Mitte der Kante und Richtung in das ebene Feld daneben
                let f = gruppe.flatMap { felder[$0].nachbar }.filter { felder.indices.contains($0) && !felder[$0].steil && felder[$0].p.contains { abs($0.z - h) < 6 } }; guard !f.isEmpty else { return nil }
                let k = p.filter { abs($0.z - h) < 6 }, m = k.reduce(V3(), +) / Float(k.count), nah = f.min { simd_distance(felder[$0].mitte, m) < simd_distance(felder[$1].mitte, m) }!; var r = felder[nah].mitte - m; r.z = 0; return simd_length(r) > 1 ? (m, simd_normalize(r)) : nil
            }
            guard let u = rand(unten), let o = rand(oben) else { continue }
            // Die Bahn muss an Überhängen vorbei. Geht keine, versetzt das Feld den Spieler nach oben.
            let unter = [Float(62), 44, 90, 120, 30].compactMap { boden(u.0 + u.1 * $0) }, ueber = [Float(44), 70, 100, 30, 130].compactMap { boden(o.0 + o.1 * $0) }; guard let fuss = unter.first else { continue }
            let wege = unter.flatMap { f in [Float(84), 60, 120, 160].flatMap { h in ueber.map { (f, $0 + V3(0, 0, h)) } } }
            let nass = becken.contains { simd_reduce_min(fuss - $0.0) >= 0 && simd_reduce_min($0.1 - fuss) >= 0 }   // Sprungfelder unter Wasser finden Bots nicht
            if !nass, let w = wege.first(where: { z.bahnFrei($0.0 + V3(0, 0, 27), $0.1 + V3(0, 0, 15)) }) { spruenge.append((w.0, w.1, nil)) } else {
                guard let oben = ueber.flatMap({ q in [Float(28), 36, 44].map { q + V3(0, 0, $0) } }).first(where: { z.bahnFrei($0, $0) }) else { continue }
                spruenge.append((fuss, oben, Int(atan2(o.1.y, o.1.x) * 180 / .pi)))
            }
        }
        // In die Gruben des Tempels fällt man hinein, ihre Wände sind zu steil. Dort liegt nichts, und ein Sprungfeld führt wieder hinaus.
        func grube(_ i: Int) -> Set<Int>? { var weg = [i], schon: Set<Int> = [i], k = 0
            while k < weg.count, k < 40 { for n in felder[weg[k]].nachbar where felder.indices.contains(n) && (!felder[n].steil || felder[n].klettern) && schon.insert(n).inserted { weg.append(n) }; k += 1 }
            return weg.count < 5 ? schon : nil }   // shortcut: kleine Gruben, bei größeren über die Fläche rechnen
        var gruben = Set<Set<Int>>(); for i in felder.indices where !felder[i].steil && felder[i].flaeche > 900 { if let g = grube(i) { gruben.insert(g) } }
        for g in gruben.sorted(by: { $0.min()! < $1.min()! }) {
            let fuss = g.map { felder[$0].mitte }.reduce(V3(), +) / Float(g.count), wand = Set(g.flatMap { felder[$0].nachbar }.filter { felder.indices.contains($0) && felder[$0].steil }), hoch = wand.union(wand.flatMap { felder[$0].nachbar }.filter { felder.indices.contains($0) && felder[$0].steil })
            let rand = Set(hoch.flatMap { felder[$0].nachbar }).filter { felder.indices.contains($0) && !felder[$0].steil && felder[$0].mitte.z > fuss.z + 40 }.flatMap { felder[$0].nachbar }.filter { felder.indices.contains($0) && !felder[$0].steil && felder[$0].mitte.z > fuss.z + 40 }
            let wege = rand.sorted().flatMap { r in [Float(84), 60, 120, 160].map { felder[r].mitte + V3(0, 0, $0) } }
            if let w = wege.first(where: { z.bahnFrei(fuss + V3(0, 0, 27), $0 + V3(0, 0, 15)) }) { spruenge.append((fuss, w, nil)) }
        }
        func insWasser(_ f: Int) -> Bool { felder[f].steil && felder[f].p.contains { p in becken.contains { p.z < $0.1.z && p.x > $0.0.x - 60 && p.x < $0.1.x + 60 && p.y > $0.0.y - 60 && p.y < $0.1.y + 60 } } }   // auch hier ein Zaun, sonst rutschen Bots dauernd hinein. Erst jetzt und etwas über der Kante, sonst steht er den Zielen der Teleporter im Weg
        for f in felder where !f.steil { for i in 0..<3 where felder.indices.contains(f.nachbar[i]) && insWasser(f.nachbar[i]) {
            var a = f.p[i], b = f.p[(i + 1) % 3], quer = V3(b.y - a.y, a.x - b.x, 0); let h = V3(0, 0, 120); if simd_length(quer) < 1 { continue }
            quer = simd_normalize(quer) * (simd_dot(quer, (a + b) / 2 - f.mitte) < 0 ? -12 : 12); a += quer; b += quer; do { z.platte([a, b, b + h, a + h], klein: false, Q3Bau.nurBots) } } }
        for s in spruenge {
            let r: Float = 28, h = s.fuss.z + 1.5; stoffe["textures/tk/ring01_a"] = .init(voll: "Rok Match Levels.lsm|845", grund: "textures/tk/ring01", art: .licht, ecken: true); masse["textures/tk/ring01_a"] = SIMD3(log(2 * r), log(2 * r), 1)
            var f = Q3Bau.Flaeche(shader: "textures/tk/ring01_a", normale: V3(0, 0, 1), punkte: [V3(-r, -r, 0), V3(-r, r, 0), V3(r, r, 0), V3(r, -r, 0)].map { V3(s.fuss.x, s.fuss.y, h) + $0 }, st: [SIMD2(0, 0), SIMD2(0, 1), SIMD2(1, 1), SIMD2(1, 0)]); f.dreiecke = [0, 1, 2, 0, 2, 3]; f.farben = Array(repeating: V3(repeating: 128), count: 4); z.flaechen.append(f)
        }
        z.raumbaum(); z.gitterLicht = { licht($0, nil) }

        var aus = Q3Bau.eintrag([("classname", "worldspawn"), ("message", (teile.last ?? []).name(0, 40))])
        func punkt(_ q: V3) -> String { "\(Int(q.x.rounded())) \(Int(q.y.rounded())) \(Int(q.z.rounded()))" }
        func ausloeser(_ n: String, _ a: V3, _ b: V3, _ mehr: [(String, String)]) {
            let s = z.brushes.count; guard z.brush(UT4Karte.kiste(a, b), Q3Bau.fest) != nil else { return }
            z.teile.append(.init(min: a, max: b, flaechen: 0..<0, brushes: s..<z.brushes.count)); aus += Q3Bau.eintrag([("classname", n), ("model", "*\(z.teile.count - 1)")] + mehr)
        }
        let tief = felder.flatMap(\.p).map(\.z).min() ?? 0
        ausloeser("trigger_hurt", lo - 60, V3(hi.x + 60, hi.y + 60, min(tief - 90, max(lo.z - 40, tief - 200))), [("dmg", "10000")])   // wer durch eine Lücke fällt, kommt neu ins Spiel
        for (i, s) in spruenge.enumerated() {
            ausloeser(s.blick == nil ? "trigger_push" : "trigger_teleport", s.fuss - V3(18, 18, 2), s.fuss + V3(18, 18, 20), [("target", "sprung\(i)")])
            aus += Q3Bau.eintrag([("classname", s.blick == nil ? "target_position" : "misc_teleporter_dest"), ("targetname", "sprung\(i)"), ("origin", punkt(s.ziel)), ("angle", "\(s.blick ?? 0)")])
        }
        // Plätze: ebene, große Felder. Immer das, was am weitesten von allen vergebenen entfernt liegt
        // Nur der größte zusammenhängende Teil des Netzes: Auf Dächern und Simsen ohne Aufgang käme niemand an die Waffen
        var insel = [Int](repeating: -1, count: felder.count), groesse: [Float] = []
        for i in felder.indices where insel[i] < 0 && !felder[i].steil {
            var weg = [i], k = 0, summe: Float = 0; insel[i] = groesse.count
            while k < weg.count { summe += felder[weg[k]].flaeche; for n in felder[weg[k]].nachbar where felder.indices.contains(n) && insel[n] < 0 && (!felder[n].steil || felder[n].klettern) { insel[n] = groesse.count; weg.append(n) }; k += 1 }
            groesse.append(summe)
        }
        let haupt = groesse.indices.max { groesse[$0] < groesse[$1] }
        let eben = felder.indices.filter { let f = felder[$0]; return !f.steil && insel[$0] == haupt && f.flaeche > 900 && f.p.allSatisfy { $0.z > -80 } && grube($0) == nil }.map { felder[$0].mitte }, platz = eben.filter { m in spruenge.allSatisfy { simd_distance($0.fuss, m) > 70 } }
        var flaggenplatz = ""; guard var letzter = platz.first else { throw ImportFehler(text: "Turok 2: the walk mesh is empty.") }
        let mitte = platz.reduce(V3(), +) / Float(platz.count); letzter = platz.max { simd_distance($0, mitte) < simd_distance($1, mitte) }!
        var vergeben: [V3] = [letzter]; func naechster(_ alle: [V3]) -> V3 { let n = alle.max { a, b in vergeben.reduce(Float(1e9)) { min($0, simd_distance($1, a)) } < vergeben.reduce(Float(1e9)) { min($0, simd_distance($1, b)) } }!; vergeben.append(n); return n }
        // Capture the Flag: Die Flaggenplätze stehen in der Datei (Nummer 31 und 32), alles andere wird gerecht auf beide Hälften verteilt
        let flaggen = Turok.tabelle(teile[3]).filter { $0.count >= 34 && $0.u16(32) == 1604 && 31...32 ~= $0.u16(28) }.sorted { $0.u16(28) < $1.u16(28) }.map { Self.q3(V3($0.f32(4), $0.f32(8), $0.f32(12))) }.map { boden($0) ?? $0 }
        let haelften = flaggen.count != 2 ? [platz] : [0, 1].map { i in platz.filter { simd_distance($0, flaggen[i]) < simd_distance($0, flaggen[1 - i]) && simd_distance($0, flaggen[i]) > 80 } }
        guard haelften.allSatisfy({ !$0.isEmpty }) else { throw ImportFehler(text: "Turok 2: one side of \(datei) has no room.") }
        if flaggen.count == 2 { vergeben = flaggen; for (p, f) in zip(flaggen, ["red", "blue"]) { flaggenplatz += Q3Bau.eintrag([("classname", "team_CTF_\(f)flag"), ("origin", punkt(p + V3(0, 0, 18)))]) } }
        let start = flaggen.count == 2 ? (0..<12).map { naechster(haelften[$0 % 2]) } : [letzter] + (1..<10).map { _ in naechster(platz) }
        // Blick dorthin, wo das Laufnetz am weitesten geradeaus führt, sonst schaut man vor eine Säule
        func weit(_ p: V3, _ w: Int) -> Int {
            let r = V3(cosf(Float(w) * .pi / 180), sinf(Float(w) * .pi / 180), 0)
            return (1..<40).first { n in let q = p + r * Float(n) * 30; return !felder.contains { f in !f.steil && abs(f.mitte.z - p.z) < 40 && (0..<3).allSatisfy { i in let a = f.p[i], e = f.p[(i + 1) % 3], c = f.mitte; let s = (e.x - a.x) * (q.y - a.y) - (e.y - a.y) * (q.x - a.x), t = (e.x - a.x) * (c.y - a.y) - (e.y - a.y) * (c.x - a.x); return s * t >= 0 } } } ?? 40
        }
        var seite = 0; for p in start { let w = stride(from: 0, to: 360, by: 30).max { weit(p, $0) < weit(p, $1) }!; aus += Q3Bau.eintrag([("classname", "info_player_deathmatch"), ("origin", punkt(p + V3(0, 0, 28))), ("angle", "\(w)")]) }
        aus += Q3Bau.eintrag([("classname", "info_player_intermission"), ("origin", punkt(start[0] + V3(0, 0, 90))), ("angles", "15 \(Int(atan2(mitte.y - start[0].y, mitte.x - start[0].x) * 180 / .pi)) 0")])
        aus += flaggenplatz
        for (n, pause) in haelften.count == 1 ? Self.waren : Self.waren.filter({ $0.0 != "weapon_bfg" && $0.0 != "item_quad" }).flatMap({ [$0, $0] }).enumerated().filter({ $0.offset < 44 }).map(\.element) { let p = naechster(haelften[seite % haelften.count]); seite += 1; let f = z.frei(D3(p + V3(0, 0, 18))) { _ in true }; aus += Q3Bau.eintrag([("classname", n), ("origin", punkt(V3(f))), ("wait", "\(pause)")]) }
        z.objekte = aus; for (n, m) in masse where m.z > 0 { stoffe[n]?.mass = SIMD2(exp(m.x / m.z), exp(m.y / m.z)) }
        return (z.datei(), stoffe)
    }
    /// Reihenfolge = Vergabe: Zuerst kommt, was weit auseinander liegen soll
    private static let waren: [(String, Int)] = [("item_quad", 120), ("item_health_mega", 60), ("item_armor_body", 60), ("weapon_bfg", 60), ("weapon_rocketlauncher", 30), ("weapon_plasmagun", 30), ("weapon_shotgun", 30), ("weapon_railgun", 30), ("weapon_lightning", 30), ("weapon_grenadelauncher", 30), ("item_armor_combat", 30),
        ("weapon_rocketlauncher", 30), ("weapon_plasmagun", 30), ("weapon_shotgun", 30), ("ammo_rockets", 30), ("ammo_cells", 30), ("ammo_shells", 30), ("ammo_bullets", 30), ("ammo_slugs", 30), ("ammo_lightning", 30), ("ammo_grenades", 30), ("item_health_large", 30), ("item_health_large", 30), ("item_health", 30), ("item_health", 30), ("item_health", 30), ("item_health", 30), ("item_health_small", 30), ("item_health_small", 30), ("item_health_small", 30), ("item_armor_shard", 30), ("item_armor_shard", 30), ("item_armor_shard", 30)]
}
