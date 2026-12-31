import Foundation
#if canImport(simd)
import simd
#endif

/// Rechnet eine Doom-Map um. Doom kennt nur Grundrisse mit Boden- und Deckenhöhen; jedes Unterstück wird zu einem Boden- und einem Deckenkörper.
struct DoomKarte {
    private struct Linie { let a: Int, b: Int, flags: Int, art: Int, marke: Int, rechts: Int, links: Int }
    private struct Seite { let x: Int, y: Int, oben: String, unten: String, mitte: String, sektor: Int }
    private struct Sektor { var boden: Double, decke: Double, bodenbild: String, deckenbild: String, licht: Int, marke: Int; var tuer = false, lift: Double? = nil }   // lift: obere Lage
    private let punkte: [SIMD2<Double>], linien: [Linie], seiten: [Seite], abschnitte: [(linie: Int, seite: Int)], stuecke: [(Int, Int)], knoten: Bytes, dinge: Bytes
    private var sektoren: [Sektor]
    private let groesse: (String) throws -> (Int, Int)

    static func wand(_ n: String) -> String { "textures/doom/" + n.lowercased() }
    static func flach(_ n: String) -> String { "textures/doom/f_" + n.lowercased() }

    /// `groesse` liefert Breite und Höhe einer Wandtextur.
    init(_ w: Wad, _ map: String, groesse: @escaping (String) throws -> (Int, Int)) throws {
        self.groesse = groesse
        guard let i = w.teile.firstIndex(where: { $0.0 == map }), i + 10 < w.teile.count else { throw ImportFehler(text: "Doom II: \(map) is missing.") }
        var l: [String: Bytes] = [:]; for t in w.teile[(i + 1)...(i + 10)] { l[t.0] = try w.d.teil(t.1, t.2) }
        func lump(_ n: String) throws -> Bytes { guard let b = l[n] else { throw ImportFehler(text: "Doom II: \(map) is damaged.") }; return b }
        func je<T>(_ n: String, _ g: Int, _ f: (Bytes, Int) -> T) throws -> [T] { let b = try lump(n); return (0..<b.count / g).map { f(b, $0 * g) } }
        punkte = try je("VERTEXES", 4) { SIMD2(Double($0.i16($1)), Double($0.i16($1 + 2))) }
        linien = try je("LINEDEFS", 14) { Linie(a: $0.u16($1), b: $0.u16($1 + 2), flags: $0.u16($1 + 4), art: $0.u16($1 + 6), marke: $0.u16($1 + 8), rechts: $0.i16($1 + 10), links: $0.i16($1 + 12)) }
        seiten = try je("SIDEDEFS", 30) { Seite(x: $0.i16($1), y: $0.i16($1 + 2), oben: $0.name($1 + 4, 8).uppercased(), unten: $0.name($1 + 12, 8).uppercased(), mitte: $0.name($1 + 20, 8).uppercased(), sektor: $0.u16($1 + 28)) }
        abschnitte = try je("SEGS", 12) { ($0.u16($1 + 6), $0.u16($1 + 8)) }
        stuecke = try je("SSECTORS", 4) { ($0.u16($1), $0.u16($1 + 2)) }
        sektoren = try je("SECTORS", 26) { Sektor(boden: Double($0.i16($1)), decke: Double($0.i16($1 + 2)), bodenbild: $0.name($1 + 4, 8).uppercased(), deckenbild: $0.name($1 + 12, 8).uppercased(), licht: $0.u16($1 + 20), marke: $0.u16($1 + 24)) }
        knoten = try lump("NODES"); dinge = try lump("THINGS")
        let s = sektoren.count, p = punkte.count, q = seiten.count, a = linien.count
        guard s > 0, !knoten.isEmpty, seiten.allSatisfy({ $0.sektor < s }), linien.allSatisfy({ $0.a < p && $0.b < p && $0.rechts >= 0 && $0.rechts < q && $0.links < q }),
              abschnitte.allSatisfy({ $0.linie < a }), stuecke.allSatisfy({ $0.0 > 0 && $0.0 + $0.1 <= abschnitte.count }) else { throw ImportFehler(text: "Doom II: \(map) is damaged.") }
        mechanik()
    }
    private func sektor(_ l: Linie, _ seite: Int) -> Int? { let s = seite == 0 ? l.rechts : l.links; return s < 0 ? nil : seiten[s].sektor }
    private func nachbarn(_ s: Int) -> [Sektor] { linien.compactMap { l in guard let a = sektor(l, 0), let b = sektor(l, 1), a != b else { return nil }; return a == s ? sektoren[b] : b == s ? sektoren[a] : nil } }

    /// Türen und Aufzüge bleiben beweglich. Alles, was in Doom nur einmal schaltet, steht von Anfang an offen: Im Mehrspieler wäre es nach Sekunden offen.
    private mutating func mechanik() {
        let alt = sektoren
        for l in linien where l.art != 0 {
            let ziele = [1, 26, 27, 28, 31, 32, 33, 34, 117, 118].contains(l.art) ? [sektor(l, 1)].compactMap { $0 } : alt.indices.filter { l.marke != 0 && alt[$0].marke == l.marke }
            for s in ziele {
                let n = nachbarn(s); guard !n.isEmpty else { continue }
                let offen = n.map(\.decke).min()! - 4
                switch l.art {
                case 1, 26, 27, 28, 117, 63, 90, 105, 114, 4, 108, 29, 111: if alt[s].decke - alt[s].boden < 56 { sektoren[s].tuer = alt[s].decke <= alt[s].boden; sektoren[s].decke = offen }
                case 31, 32, 33, 34, 118, 2, 61, 86, 103, 106, 109, 112, 115, 46: if alt[s].decke - alt[s].boden < 56 { sektoren[s].decke = offen }
                case 62, 88, 10, 21, 120, 121, 122, 123: let tief = min(alt[s].boden, n.map(\.boden).min()!); if tief < alt[s].boden { sektoren[s].lift = alt[s].boden; sektoren[s].boden = tief }
                case 23, 38, 60, 82, 19, 45, 83, 102: sektoren[s].boden = min(alt[s].boden, l.art == 23 || l.art == 38 || l.art == 60 || l.art == 82 ? n.map(\.boden).min()! : n.map(\.boden).max()!)
                case 36, 70, 71, 98: sektoren[s].boden = min(alt[s].boden, n.map(\.boden).max()! + 8)
                default: break
                }
            }
        }
        // Ein Aufzug, der oben an die Decke stößt, ist eine Tür nach unten: In MAP16 verschließt so einer den Teleporter. Er bleibt unten.
        for s in sektoren.indices { if let h = sektoren[s].lift, sektoren[s].decke - h < 56 { sektoren[s].lift = nil } }
        // Marke 666 senkt sich in „Dead Simple“, sobald die Mancubi tot sind. Hier gibt es keine.
        for s in alt.indices where alt[s].marke == 666 { if let t = nachbarn(s).map(\.boden).min() { sektoren[s].boden = min(alt[s].boden, t); if sektoren[s].decke <= sektoren[s].boden { sektoren[s].decke = nachbarn(s).map(\.decke).min()! } } }
    }

    /// 64 ist in Quake 3 die volle Helligkeit einer Textur. Doom hellt nahe Wände auf, deshalb sinkt der Wert langsamer als das Sektorlicht.
    private func hell(_ licht: Int) -> V3 { V3(repeating: 64 * powf(Float(max(0, min(255, licht))) / 255, 0.6)) }
    private func licht(_ l: Int, _ n: Int) -> Q3Bau.Licht { .init(w: 1, h: 1, rgb: [hell(l)], luv: Array(repeating: SIMD2(0, 0), count: n)) }
    private static func ordne(_ p: [D3], _ n: D3) -> [D3] { simd_dot(simd_cross(p[1] - p[0], p[2] - p[0]), n) > 0 ? p.reversed() : p }

    func alsQ3() throws -> Bytes {
        var z = Q3Bau()
        let unten = sektoren.map(\.boden).min()! - 32, oben = sektoren.map(\.decke).max()! + 32
        let lo = punkte.reduce(punkte[0]) { simd_min($0, $1) } - 64, hi = punkte.reduce(punkte[0]) { simd_max($0, $1) } + 64
        func quer(_ n: SIMD2<Double>, _ p: SIMD2<Double>) -> Ebene { Ebene(n: D3(n.x, n.y, 0), d: simd_dot(n, p)) }
        func hoch(_ h: Double) -> Ebene { Ebene(n: D3(0, 0, 1), d: h) }
        func istHimmel(_ s: Int) -> Bool { sektoren[s].deckenbild == "F_SKY1" }

        // Wände: hinter jeder einseitigen Linie steht ein acht Einheiten dicker Körper, an den Ecken auf Gehrung.
        var von: [Int: [Int]] = [:], bis: [Int: [Int]] = [:]
        for (i, l) in linien.enumerated() where l.links < 0 { von[l.a, default: []].append(i); bis[l.b, default: []].append(i) }
        func aussen(_ l: Linie) -> SIMD2<Double> { let r = simd_normalize(punkte[l.b] - punkte[l.a]); return SIMD2(-r.y, r.x) }
        func gehrung(_ v: Int, _ l: Linie) -> SIMD2<Double> {
            let n = aussen(l); guard von[v]?.count == 1, bis[v]?.count == 1 else { return punkte[v] + n * 8 }
            let a = aussen(linien[bis[v]![0]]), b = aussen(linien[von[v]![0]]), c = 1 + simd_dot(a, b); return c < 0.3 ? punkte[v] + n * 8 : punkte[v] + (a + b) / c * 8
        }
        var wandBrush = [Int?](repeating: nil, count: linien.count)
        for (i, l) in linien.enumerated() where punkte[l.a] != punkte[l.b] {
            let n = aussen(l)
            if l.links < 0 {
                let a = punkte[l.a], b = punkte[l.b], a2 = gehrung(l.a, l), b2 = gehrung(l.b, l); var g = [quer(-n, a), quer(n, a + n * 8), hoch(oben), hoch(unten).gegen]
                for (p, q, innen) in [(a, a2, b), (b, b2, a)] { let r = simd_normalize(q - p); var m = SIMD2(-r.y, r.x); if simd_dot(m, innen - p) > 0 { m = -m }; g.append(quer(m, p)) }
                wandBrush[i] = z.brush(g, Q3Bau.fest)
            } else if l.flags & 1 != 0 {   // Gitter: Spieler kommen nicht durch, Schüsse schon
                let r = simd_normalize(punkte[l.b] - punkte[l.a]); wandBrush[i] = z.brush([quer(n, punkte[l.a] + n), quer(-n, punkte[l.a] - n), quer(r, punkte[l.b]), quer(-r, punkte[l.a]), hoch(oben), hoch(unten).gegen], Q3Bau.spielerClip)
            }
        }

        // Wandflächen je Linienseite
        var flaechenVon: [SIMD2<Int>: [Int]] = [:], teilFlaechen: [Int: [Q3Bau.Flaeche]] = [:]
        func tafel(_ l: Linie, _ s: Int, _ bild: String, _ z0: Double, _ z1: Double, _ anker: Double, _ himmel: Bool = false) throws -> Q3Bau.Flaeche? {
            guard z1 > z0 else { return nil }
            let (a, b) = s == 0 ? (punkte[l.a], punkte[l.b]) : (punkte[l.b], punkte[l.a]), n = s == 0 ? -aussen(l) : aussen(l), nz = D3(n.x, n.y, 0), sd = seiten[s == 0 ? l.rechts : l.links]
            let p = Self.ordne([D3(a.x, a.y, z0), D3(a.x, a.y, z1), D3(b.x, b.y, z1), D3(b.x, b.y, z0)], nz), (w, h) = himmel ? (64, 64) : try groesse(bild)
            let st = p.map { q in SIMD2<Float>(Float((simd_distance(SIMD2(q.x, q.y), a) + Double(sd.x)) / Double(w)), Float((anker - q.z + Double(sd.y)) / Double(h))) }
            // Doom macht Wände in Ost-West-Richtung etwas dunkler, sonst verschwänden die Ecken.
            let kontrast = a.y == b.y ? -16 : a.x == b.x ? 16 : 0
            return .init(shader: himmel ? Self.flach("F_SKY1") : Self.wand(bild), flags: himmel ? Q3Bau.himmel : 0, normale: V3(nz), punkte: p.map { V3($0) }, st: st, licht: himmel ? nil : licht(sektoren[sd.sektor].licht + kontrast, 4))
        }
        for (i, l) in linien.enumerated() where punkte[l.a] != punkte[l.b] { for s in 0...1 {
            guard let vorn = sektor(l, s) else { continue }
            let sd = seiten[s == 0 ? l.rechts : l.links], f = sektoren[vorn]; var neu: [Q3Bau.Flaeche?] = []
            guard let hinten = sektor(l, 1 - s) else {
                neu.append(try tafel(l, s, sd.mitte == "-" ? "STONE" : sd.mitte, f.boden, f.decke, l.flags & 16 != 0 ? f.boden + Double(try groesse(sd.mitte == "-" ? "STONE" : sd.mitte).1) : f.decke))
                flaechenVon[SIMD2(i, s)] = neu.compactMap { $0 }.map { z.flaechen.append($0); return z.flaechen.count - 1 }; continue
            }
            let b = sektoren[hinten], ersatz = [sd.oben, sd.unten, sd.mitte].first { $0 != "-" } ?? { let r = seiten[s == 0 ? l.links : l.rechts]; return [r.oben, r.unten, r.mitte].first { $0 != "-" } ?? "STONE" }()
            if b.decke < f.decke {
                if istHimmel(vorn), istHimmel(hinten) { neu.append(try tafel(l, s, "", max(b.decke, f.boden), f.decke, f.decke, true)) }
                else { let t = sd.oben == "-" ? ersatz : sd.oben; neu.append(try tafel(l, s, t, max(b.decke, f.boden), f.decke, l.flags & 8 != 0 ? f.decke : b.decke + Double(try groesse(t).1))) }
            }
            if b.boden > f.boden { neu.append(try tafel(l, s, sd.unten == "-" ? ersatz : sd.unten, f.boden, min(b.boden, f.decke), l.flags & 16 != 0 ? f.decke : b.boden)) }
            if sd.mitte != "-" { let h = Double(try groesse(sd.mitte).1), o = min(f.decke, b.decke) + Double(sd.y), u = max(f.boden, b.boden); neu.append(try tafel(l, s, sd.mitte, max(u, o - h), min(f.decke, b.decke, o), o - Double(sd.y))) }
            flaechenVon[SIMD2(i, s)] = neu.compactMap { $0 }.map { z.flaechen.append($0); return z.flaechen.count - 1 }
            // Seiten des beweglichen Teils, von außen gesehen
            if vorn != hinten, b.tuer { let t = sd.oben == "-" ? ersatz : sd.oben; if let g = try tafel(l, s, t, b.boden, b.decke, b.boden + Double(try groesse(t).1)) { teilFlaechen[hinten, default: []].append(g) } }
            if vorn != hinten, let h = b.lift { if let g = try tafel(l, s, sd.unten == "-" ? ersatz : sd.unten, b.boden, h, h) { teilFlaechen[hinten, default: []].append(g) } }
        } }

        // Raumbaum: Dooms Teilungslinien, darunter je Unterstück Boden, Decke und der Raum dazwischen
        var teilBrushes: [Int: [[Ebene]]] = [:]
        let min3 = V3(Float(lo.x), Float(lo.y), Float(unten)), max3 = V3(Float(hi.x), Float(hi.y), Float(oben))
        func waagerecht(_ poly: [SIMD2<Double>], _ h: Double, auf: Bool, _ bild: String, _ hellig: Int) -> Q3Bau.Flaeche {
            let n = D3(0, 0, auf ? 1 : -1), p = Self.ordne(poly.map { D3($0.x, $0.y, h) }, n), him = bild == "F_SKY1"
            return .init(shader: Self.flach(bild), flags: him ? Q3Bau.himmel : 0, normale: V3(n), punkte: p.map { V3($0) }, st: p.map { SIMD2<Float>(Float($0.x / 64), Float(-$0.y / 64)) }, licht: him ? nil : licht(hellig, p.count))
        }
        func stueck(_ i: Int, _ weg: [Ebene], _ z: inout Q3Bau) -> Int {
            guard stuecke.indices.contains(i) else { return -1 }
            let segs = abschnitte[stuecke[i].1..<(stuecke[i].1 + stuecke[i].0)], s = sektor(linien[segs.first!.linie], segs.first!.seite == 0 ? 0 : 1) ?? 0, k = sektoren[s]
            var g = weg
            for sg in segs { let l = linien[sg.linie]; guard punkte[l.a] != punkte[l.b] else { continue }; let n = aussen(l); g.append(quer(sg.seite == 0 ? n : -n, punkte[l.a])) }
            let poly = Q3Bau.vieleck(hoch(0), g).map { SIMD2($0.x, $0.y) }, a = poly.reduce(poly.first ?? lo) { simd_min($0, $1) }, b = poly.reduce(poly.first ?? lo) { simd_max($0, $1) }
            var bl = Q3Bau.Blatt(cluster: 0, area: 0, min: V3(Float(a.x), Float(a.y), Float(k.boden)), max: V3(Float(b.x), Float(b.y), Float(k.decke)))
            for sg in segs { for f in flaechenVon[SIMD2(sg.linie, sg.seite == 0 ? 0 : 1)] ?? [] where !bl.flaechen.contains(f) { bl.flaechen.append(f) }; if let w = wandBrush[sg.linie], !bl.brushes.contains(w) { bl.brushes.append(w) } }
            var fest: [Int?] = [nil, nil]
            if poly.count >= 3 {
                z.flaechen.append(waagerecht(poly, k.boden, auf: true, k.bodenbild, k.licht)); bl.flaechen.append(z.flaechen.count - 1)
                z.flaechen.append(waagerecht(poly, k.decke, auf: false, k.deckenbild, k.licht)); bl.flaechen.append(z.flaechen.count - 1)
                // Die Decke stößt eine Einheit höher an: In Doom passt die 56 hohe Figur durch 56 hohe Öffnungen, in Quake 3 bleibt sie darin hängen
                fest = [z.brush(g + [hoch(k.boden), hoch(unten).gegen], Q3Bau.fest), z.brush(g + [hoch(oben), hoch(k.decke + 1).gegen], Q3Bau.fest, flags: k.deckenbild == "F_SKY1" ? Q3Bau.himmel : 0)]
                if k.tuer { teilBrushes[s, default: []].append(g + [hoch(k.decke), hoch(k.boden).gegen]); teilFlaechen[s, default: []].append(waagerecht(poly, k.boden, auf: false, k.deckenbild, k.licht)) }
                if let h = k.lift { teilBrushes[s, default: []].append(g + [hoch(h), hoch(k.boden).gegen]); teilFlaechen[s, default: []].append(waagerecht(poly, h, auf: true, k.bodenbild, k.licht)) }
            }
            let e = z.blaetter.count; z.blaetter.append(bl)
            for f in fest { z.blaetter.append(.init(min: min3, max: max3, brushes: [f].compactMap { $0 } + bl.brushes)) }
            let nr = z.knoten.count
            z.knoten.append(.init(ebene: z.ebene(hoch(k.boden)), kinder: (nr + 1, -1 - (e + 1)), min: V3(Float(a.x), Float(a.y), Float(unten)), max: V3(Float(b.x), Float(b.y), Float(oben))))
            z.knoten.append(.init(ebene: z.ebene(hoch(k.decke)), kinder: (-1 - (e + 2), -1 - e), min: V3(Float(a.x), Float(a.y), Float(unten)), max: V3(Float(b.x), Float(b.y), Float(oben))))
            return nr
        }
        func gehe(_ i: Int, _ weg: [Ebene], _ z: inout Q3Bau, _ tiefe: Int = 0) throws -> Int {
            if i & 0x8000 != 0 { return stueck(i & 0x7fff, weg, &z) }
            let p = i * 28; guard p + 28 <= knoten.count, tiefe < 400 else { throw ImportFehler(text: "Doom II: the map is damaged.") }
            let r = SIMD2(Double(knoten.i16(p + 4)), Double(knoten.i16(p + 6))), n = simd_normalize(SIMD2(r.y, -r.x)), e = quer(n, SIMD2(Double(knoten.i16(p)), Double(knoten.i16(p + 2)))), nr = z.knoten.count
            z.knoten.append(.init(ebene: z.ebene(e), kinder: (0, 0), min: min3, max: max3))
            let a = try gehe(knoten.u16(p + 24), weg + [e.gegen], &z, tiefe + 1), b = try gehe(knoten.u16(p + 26), weg + [e], &z, tiefe + 1)
            z.knoten[nr].kinder = (a, b); return nr
        }
        z.blaetter.append(.init())   // Blatt 0 bleibt leer
        _ = try gehe(knoten.count / 28 - 1, [quer(SIMD2(1, 0), hi), quer(SIMD2(-1, 0), lo), quer(SIMD2(0, 1), hi), quer(SIMD2(0, -1), lo)], &z)
        z.teile.append(.init(min: min3, max: max3, flaechen: 0..<z.flaechen.count, brushes: 0..<z.brushes.count))

        // Bewegliche Teile. Drei Schritte je Zeile: Flächen, Brushes, Objekt.
        z.objekte = Q3Bau.eintrag([("classname", "worldspawn"), ("era_step", "24")])
        for s in sektoren.indices where teilBrushes[s] != nil {
            let k = sektoren[s], f0 = z.flaechen.count, b0 = z.brushes.count, h = (k.lift ?? k.decke) - k.boden
            z.flaechen += teilFlaechen[s] ?? []; for g in teilBrushes[s]! { _ = z.brush(g, Q3Bau.fest) }
            let p = z.flaechen[f0...].flatMap(\.punkte), a = p.reduce(p[0]) { simd_min($0, $1) }, b = p.reduce(p[0]) { simd_max($0, $1) }
            z.objekte += Q3Bau.eintrag(k.tuer ? [("classname", "func_door"), ("model", "*\(z.teile.count)"), ("angle", "-1"), ("lip", "4"), ("speed", "150"), ("wait", "4")] : [("classname", "func_plat"), ("model", "*\(z.teile.count)"), ("height", "\(Int(h))"), ("speed", "150")])
            z.teile.append(.init(min: a, max: b, flaechen: f0..<z.flaechen.count, brushes: b0..<z.brushes.count))
        }
        // Teleporter: In Doom muss die Mitte der Figur von vorn über die Linie, in Quake 3 reicht der Rand der Kiste. Darum liegt der Auslöser 16 Einheiten dahinter. 125 und 126 gelten nur für Monster.
        let ziele = (0..<dinge.count / 10).filter { dinge.i16($0 * 10 + 6) == 14 }.map { (sektor: ort(SIMD2(Double(dinge.i16($0 * 10)), Double(dinge.i16($0 * 10 + 2)))), p: $0 * 10) }
        for (i, l) in linien.enumerated() where [39, 97].contains(l.art) && l.links >= 0 {
            guard let d = sektoren.indices.lazy.filter({ self.sektoren[$0].marke == l.marke }).compactMap({ s in ziele.first { $0.sektor == s } }).first else { continue }
            let n = aussen(l), a = punkte[l.a], b = punkte[l.b], r = simd_normalize(b - a), k = sektoren[seiten[l.links].sektor], b0 = z.brushes.count, f = z.flaechen.count
            guard z.brush([quer(-n, a + n * 16), quer(n, a + n * 18), quer(r, b), quer(-r, a), hoch(k.boden + 56), hoch(k.boden).gegen], 0x40000000) != nil else { continue }
            let e = [a + n * 16, a + n * 18, b + n * 16, b + n * 18], lo = e.reduce(e[0]) { simd_min($0, $1) }, hi = e.reduce(e[0]) { simd_max($0, $1) }
            z.objekte += Q3Bau.eintrag([("classname", "trigger_teleport"), ("model", "*\(z.teile.count)"), ("target", "tor\(i)")]) + Q3Bau.eintrag([("classname", "misc_teleporter_dest"), ("targetname", "tor\(i)"), ("origin", "\(dinge.i16(d.p)) \(dinge.i16(d.p + 2)) \(Int(sektoren[d.sektor].boden) + 25)"), ("angle", "\(dinge.i16(d.p + 4))")])
            z.teile.append(.init(min: V3(Float(lo.x), Float(lo.y), Float(k.boden)), max: V3(Float(hi.x), Float(hi.y), Float(k.boden + 56)), flaechen: f..<f, brushes: b0..<z.brushes.count))
        }
        z.gitterLicht = { q in let s = self.sektoren[self.ort(SIMD2(Double(q.x), Double(q.y)))]; return Double(q.z) < s.boden || Double(q.z) > s.decke ? nil : self.hell(s.licht) }
        z.objekte += objekte()
        return z.datei()
    }

    /// Sektor an einer Stelle des Grundrisses
    private func ort(_ q: SIMD2<Double>) -> Int {
        var i = knoten.count / 28 - 1
        while i & 0x8000 == 0 { let p = i * 28, d = q - SIMD2(Double(knoten.i16(p)), Double(knoten.i16(p + 2))); i = knoten.u16(d.x * Double(knoten.i16(p + 6)) - d.y * Double(knoten.i16(p + 4)) >= 0 ? p + 24 : p + 26); guard i & 0x8000 != 0 || i * 28 + 28 <= knoten.count else { return 0 } }
        guard stuecke.indices.contains(i & 0x7fff) else { return 0 }
        let sg = abschnitte[stuecke[i & 0x7fff].1]; return sektor(linien[sg.linie], sg.seite == 0 ? 0 : 1) ?? 0
    }

    private func objekte() -> String {
        let ware: [Int: (String, Int?)] = [2001: ("weapon_shotgun", nil), 82: ("weapon_shotgun", nil), 2002: ("weapon_machinegun", nil), 2003: ("weapon_rocketlauncher", nil), 2004: ("weapon_plasmagun", nil), 2006: ("weapon_bfg", nil),
            2007: ("ammo_bullets", 10), 2048: ("ammo_bullets", 50), 2008: ("ammo_shells", 4), 2049: ("ammo_shells", 20), 8: ("ammo_shells", 10), 2010: ("ammo_rockets", 1), 2046: ("ammo_rockets", 5), 2047: ("ammo_cells", 20), 17: ("ammo_cells", 50),
            2011: ("item_health", 10), 2012: ("item_health", 25), 2014: ("item_health_small", 1), 2015: ("item_armor_shard", 1), 2018: ("item_armor_combat", nil), 2019: ("item_armor_body", nil), 2013: ("item_health_mega", nil), 2023: ("item_health_large", nil)]
        var aus = ""
        for i in 0..<dinge.count / 10 {
            let p = i * 10, x = dinge.i16(p), y = dinge.i16(p + 2), art = dinge.i16(p + 6), s = sektoren[ort(SIMD2(Double(x), Double(y)))], z = Int(s.lift ?? s.boden)
            // In MAP11 liegt Munition außerhalb der Wände, daran scheitern die Wege der Bots. Innen heißt: Die nächste Linie rechts davon zeigt ihre Vorderseite. Zählen reicht nicht, in MAP16 schließen nicht alle Außenwände.
            let h = Double(y) + 0.5, rechts = linien.filter { (punkte[$0.a].y > h) != (punkte[$0.b].y > h) }.map { l in let a = punkte[l.a], b = punkte[l.b]; return (x: a.x + (h - a.y) / (b.y - a.y) * (b.x - a.x), innen: l.links >= 0 || a.y > b.y) }.filter { $0.x > Double(x) }
            guard rechts.min(by: { $0.x < $1.x })?.innen == true else { continue }
            if art == 11 { aus += Q3Bau.eintrag([("classname", "info_player_deathmatch"), ("origin", "\(x) \(y) \(z + 24)"), ("angle", "\(dinge.i16(p + 4))")]); continue }
            guard let (n, menge) = ware[art], dinge.u16(p + 8) & 2 != 0 else { continue }   // die Fassung für mittlere Schwierigkeit
            aus += Q3Bau.eintrag([("classname", n), ("origin", "\(x) \(y) \(z + 16)"), ("wait", n.hasPrefix("weapon_") ? "5" : "30"), ("doom", "\(art)")] + (menge.map { [("count", "\($0)")] } ?? []))
        }
        // Zuschauerkamera in der Mitte der Startpunkte
        return aus
    }
}
