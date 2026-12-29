import Foundation
#if canImport(simd)
import simd
#endif

typealias V3 = SIMD3<Float>
typealias D3 = SIMD3<Double>

/// Halbraum: Innen ist, wo n·p <= d.
struct Ebene { var n: D3, d: Double; var gegen: Ebene { Ebene(n: -n, d: -d) } }

/// Baut eine Map im Format von Quake 3 (IBSP 46) aus konvexen Brushes, Flächen und einem Raumbaum. Für Spiele, deren Maps keine Brushes speichern.
struct Q3Bau {
    static let fest = 1, lava = 8, schleim = 16, wasser = 32, spielerClip = 0x10000, meiden = 0x200000, koerperteil = 0x2000000, nurBots = 0x400000, ohneBots = 0x8000001   // nurBots hält nur Bots auf, ohneBots ist fest, zählt aber nicht für ihre Wege (siehe bspc/aas_map.c)
    static let glatt = 2, himmel = 0x4 | 0x10

    /// Eine konvexe Fläche mit fertigen Texturkoordinaten. `licht` liefert die Lichtpunkte, alle 16 Einheiten einen.
    struct Flaeche {
        var shader: String, flags = 0, normale: V3, punkte: [V3], st: [SIMD2<Float>]
        var licht: Licht?
        var dreiecke: [Int]? = nil, farben: [V3] = []   // Bauteil aus freien Dreiecken mit Licht je Ecke statt eines Vielecks
    }
    struct Licht { var w: Int, h: Int, rgb: [V3], luv: [SIMD2<Float>] }   // luv: Lage der Ecken in Lichtpunkten
    struct Blatt { var cluster = -1, area = -1, min = V3(), max = V3(), flaechen: [Int] = [], brushes: [Int] = [] }
    struct Knoten { var ebene: Int, kinder: (Int, Int), min: V3, max: V3 }          // Kind < 0: Blatt -1 - k
    struct Teil { var min: V3, max: V3, flaechen: Range<Int>, brushes: Range<Int> }

    private(set) var ebenen: [Ebene] = [], brushes: [(seiten: [Int], schatten: [Int], inhalt: Int)] = []
    private var ebenenIndex: [SIMD4<Int64>: Int] = [:], schattenIndex: [String: Int] = [:], schattenLump = Bytes()
    var flaechen: [Flaeche] = [], blaetter: [Blatt] = [], knoten: [Knoten] = [], teile: [Teil] = [], objekte = "", sicht = Bytes()
    var drehpunkt = D3()   // Bauteile, die sich drehen, liegen um ihren Drehpunkt. Körper werden beim Anlegen dorthin verschoben.
    var gitterLicht: (V3) -> V3? = { _ in V3(repeating: 60) }       // nil = in der Wand

    mutating func ebene(_ e: Ebene) -> Int {
        let k = SIMD4<Int64>(Int64((e.n.x * 65536).rounded()), Int64((e.n.y * 65536).rounded()), Int64((e.n.z * 65536).rounded()), Int64((e.d * 256).rounded()))
        if let i = ebenenIndex[k] { return i }
        ebenen.append(e); ebenenIndex[k] = ebenen.count - 1; return ebenen.count - 1
    }
    mutating func shader(_ name: String, _ flaeche: Int, _ inhalt: Int) -> Int {
        let k = "\(name)|\(flaeche)|\(inhalt)"; if let i = schattenIndex[k] { return i }
        schattenLump.text(name, 64); schattenLump.le32(flaeche); schattenLump.le32(inhalt); schattenIndex[k] = schattenIndex.count; return schattenIndex.count - 1
    }

    /// Vieleck auf einer Ebene, beschnitten von allen anderen. Leer, wenn die Ebene den Körper nicht begrenzt.
    static func vieleck(_ e: Ebene, _ rest: [Ebene], gross: Double = 20000) -> [D3] {
        let a = abs(e.n.z) > 0.9 ? D3(1, 0, 0) : D3(0, 0, 1), u = simd_normalize(simd_cross(a, e.n)), v = simd_cross(e.n, u), m = e.n * e.d
        var p = [m - u * gross - v * gross, m + u * gross - v * gross, m + u * gross + v * gross, m - u * gross + v * gross]
        for r in rest { p = schnitt(p, r); if p.count < 3 { return [] } }
        return p
    }
    static func schnitt(_ p: [D3], _ e: Ebene, _ eps: Double = 0.02) -> [D3] {
        var z: [D3] = []; let d = p.map { simd_dot(e.n, $0) - e.d }
        if d.allSatisfy({ $0 <= eps }) { return p }
        for i in p.indices {
            let j = (i + 1) % p.count
            if d[i] <= eps { z.append(p[i]) }
            if (d[i] > eps && d[j] < -eps) || (d[i] < -eps && d[j] > eps) { z.append(p[i] + (p[j] - p[i]) * (d[i] / (d[i] - d[j]))) }
        }
        return z.count < 3 ? [] : z
    }

    /// Fügt einen konvexen Körper hinzu, samt Hilfsebenen an schrägen Kanten: Ohne sie bliebe die Spielerkiste an unsichtbaren Ecken hängen.
    /// Liefert die Nummer oder nil, wenn der Körper kein Volumen hat.
    mutating func brush(_ grenzen: [Ebene], _ inhalt: Int, _ name: String = "textures/common/caulk", flags: Int = 0, schraegen: Bool = true) -> Int? {
        let grenzen = grenzen.map { Ebene(n: $0.n, d: $0.d - simd_dot($0.n, drehpunkt)) }; var seiten: [Ebene] = [], ecken: [[D3]] = []
        for (i, e) in grenzen.enumerated() {
            if seiten.contains(where: { simd_dot($0.n, e.n) > 0.99999 && abs($0.d - e.d) < 0.01 }) { continue }
            let p = Self.vieleck(e, grenzen.enumerated().filter { $0.offset != i && !(simd_dot($0.element.n, e.n) > 0.99999 && abs($0.element.d - e.d) < 0.01) }.map(\.element))
            if p.count >= 3 { seiten.append(e); ecken.append(p) }
        }
        guard seiten.count >= 4 else { return nil }
        let alle = ecken.flatMap { $0 }, a = alle.reduce(alle[0]) { simd_min($0, $1) }, b = alle.reduce(alle[0]) { simd_max($0, $1) }
        guard simd_reduce_min(b - a) > 0.05, simd_reduce_max(b - a) < 30000 else { return nil }
        var fertig: [Ebene] = [], achsen: [Ebene] = []
        for k in 0..<3 { var n = D3(); n[k] = 1; achsen += [Ebene(n: -n, d: -a[k]), Ebene(n: n, d: b[k])] }
        fertig = achsen
        func neu(_ e: Ebene) { if !fertig.contains(where: { simd_dot($0.n, e.n) > 0.9999 && abs($0.d - e.d) < 0.05 }) { fertig.append(e) } }
        seiten.forEach(neu)
        for p in schraegen ? ecken : [] { for i in p.indices {
            let kante = p[(i + 1) % p.count] - p[i], l = simd_length(kante); if l < 0.5 { continue }
            let r = kante / l; if simd_reduce_max(simd_abs(r)) > 0.9999 { continue }
            for k in 0..<3 { for vz in [-1.0, 1.0] {
                var h = D3(); h[k] = vz; var n = simd_cross(r, h); let q = simd_length(n); if q < 0.5 { continue }; n /= q
                let d = simd_dot(n, p[i]); if alle.allSatisfy({ simd_dot(n, $0) <= d + 0.1 }) { neu(Ebene(n: n, d: d)) }
            } }
        } }
        let s = shader(name, flags, inhalt)
        brushes.append((fertig.map { ebene($0) }, Array(repeating: s, count: fertig.count), inhalt)); return brushes.count - 1
    }

    /// Dünner Keil hinter einem Vieleck
    mutating func platte(_ p: [V3], klein: Bool, _ inhalt: Int) {
        let k = D3(UT4Karte.lot(p)), l = simd_length(k); if l < 8 { return }; let n = k / l, m = D3(p.reduce(V3(), +)) / Double(p.count)
        _ = brush([Ebene(n: n, d: simd_dot(n, D3(p[0])) + 0.5), Ebene(n: -n, d: 0.5 - simd_dot(n, D3(p[0])))] + p.indices.map { i in
            let a = p[i], b = p[(i + 1) % p.count]; var e = simd_normalize(simd_cross(D3(b - a), n)); if simd_dot(e, m - D3(a)) > 0 { e = -e }; return Ebene(n: e, d: simd_dot(e, D3(a))) }, inhalt, schraegen: !klein)   // an so kleinen Stücken bleibt niemand hängen
    }

    /// Nächster Platz, an dem ein Item nicht in der Wand steckt: Quake 3 löscht es sonst. Findet sich keiner, bleibt der Ort. `drin` hält es davon ab, durch eine dünne Wand nach draußen zu rutschen.
    func frei(_ p: D3, drin: (D3) -> Bool) -> D3 {
        let r = 15.25, nah = brushes.filter { b in (b.inhalt == Self.fest || b.inhalt == Self.ohneBots) && b.seiten.prefix(6).allSatisfy { let e = ebenen[$0]; return simd_dot(e.n, p) - e.d < 64 } }.map { $0.seiten.map { ebenen[$0] } }
        func passt(_ q: D3) -> Bool { !nah.contains { $0.allSatisfy { simd_dot($0.n, q) - $0.d - r * simd_reduce_add(simd_abs($0.n)) < 0 } } }
        for weite in stride(from: 0.0, through: 40, by: 4) { for dz in [0.0, 8, 16] { for k in 0..<(weite == 0 ? 1 : 16) {
            let w = Double(k) * .pi / 8, q = D3((p.x + cos(w) * weite).rounded(), (p.y + sin(w) * weite).rounded(), p.z + dz); if passt(q), drin(q) { return q }
        } } }
        return p
    }

    /// Kommt ein Spieler auf der Bahn eines Sprungfelds (trigger_push in g_trigger.c: am Ziel ist der höchste Punkt) ohne anzustoßen ans Ziel?
    func bahnFrei(_ von: V3, _ ziel: V3) -> Bool {
        let a = D3(von), b = D3(ziel), h = D3(15.25, 15.25, 28), lo = simd_min(a, b) - 60, hi = simd_max(a, b) + 60
        let nah = brushes.filter { b in (b.inhalt == Self.fest || b.inhalt == Self.ohneBots) && b.seiten.prefix(6).allSatisfy { let e = ebenen[$0]; return simd_dot(e.n, D3(e.n.x > 0 ? lo.x : hi.x, e.n.y > 0 ? lo.y : hi.y, e.n.z > 0 ? lo.z : hi.z)) < e.d } }.map { $0.seiten.map { ebenen[$0] } }
        return (0...40).allSatisfy { i in let t = Double(i) / 40, q = D3(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * (1 - (1 - t) * (1 - t)) + 4)   // der Körper reicht von 24 unter bis 32 über den Ursprung
            return !nah.contains { $0.allSatisfy { simd_dot($0.n, q) - $0.d - simd_dot(h, simd_abs($0.n)) < 0 } } }
    }

    /// Raumbaum für Maps ohne eigenen: teilt die Kiste längs der Achsen, bis in jedem Blatt nur noch wenige Körper und Flächen liegen.
    mutating func raumbaum() {
        typealias Kiste = (V3, V3)
        let kb = brushes.map { b -> Kiste in var a = V3(), e = V3(); for k in 0..<3 { a[k] = -Float(ebenen[b.seiten[2*k]].d); e[k] = Float(ebenen[b.seiten[2*k + 1]].d) }; return (a, e) }   // die ersten sechs Seiten sind die Kiste, siehe brush()
        let kf = flaechen.map { f -> Kiste in (f.punkte.reduce(f.punkte[0]) { simd_min($0, $1) }, f.punkte.reduce(f.punkte[0]) { simd_max($0, $1) }) }
        let alle = kb + kf, lo = alle.reduce(alle[0].0) { simd_min($0, $1.0) } - 8, hi = alle.reduce(alle[0].1) { simd_max($0, $1.1) } + 8
        blaetter = [.init()]; knoten = []
        func teile(_ a: V3, _ b: V3, _ br: [Int], _ fl: [Int], _ tiefe: Int, _ z: inout Q3Bau) -> Int {
            let g = b - a, k = g.x >= g.y && g.x >= g.z ? 0 : g.y >= g.z ? 1 : 2
            if br.count + fl.count <= 12 || tiefe >= 16 || g[k] < 48 { z.blaetter.append(.init(cluster: 0, area: 0, min: a, max: b, flaechen: fl, brushes: br)); return -z.blaetter.count }
            let mitte = ((a[k] + b[k]) / 2).rounded(), nr = z.knoten.count; var n = D3(), b1 = b, a2 = a; n[k] = 1; b1[k] = mitte; a2[k] = mitte
            z.knoten.append(.init(ebene: z.ebene(Ebene(n: n, d: Double(mitte))), kinder: (0, 0), min: a, max: b))
            let vorn = teile(a2, b, br.filter { kb[$0].1[k] >= mitte - 1 }, fl.filter { kf[$0].1[k] >= mitte - 1 }, tiefe + 1, &z), hinten = teile(a, b1, br.filter { kb[$0].0[k] <= mitte + 1 }, fl.filter { kf[$0].0[k] <= mitte + 1 }, tiefe + 1, &z)
            z.knoten[nr].kinder = (vorn, hinten); return nr
        }
        _ = teile(lo, hi, Array(brushes.indices), Array(flaechen.indices), 0, &self)
        self.teile = [.init(min: lo, max: hi, flaechen: 0..<flaechen.count, brushes: 0..<brushes.count)]
    }

    /// Setzt alles zur fertigen Datei zusammen.
    mutating func datei() -> Bytes {
        objekte = Self.mannschaften(objekte)
        var o = [Bytes](repeating: [], count: 17)
        func v(_ l: Int, _ p: V3) { for k in 0..<3 { o[l].f(p[k]) } }
        func ganz(_ l: Int, _ w: [Int]) { for x in w { o[l].le32(x) } }

        // Fehlt einer Fläche die Lichtkarte, nimmt die Engine sie allen Flächen mit demselben Stoff: solche bekommen eine kleine, voll helle.
        let belichtet = Set(flaechen.filter { $0.licht != nil }.map(\.shader))
        for i in flaechen.indices where flaechen[i].licht == nil && flaechen[i].dreiecke == nil && belichtet.contains(flaechen[i].shader) { flaechen[i].licht = .init(w: 2, h: 2, rgb: Array(repeating: V3(repeating: 128), count: 4), luv: flaechen[i].punkte.map { _ in .zero }) }
        // Lichtkarten auf Seiten mit 128 x 128 packen: hohe zuerst, jede in die erste Reihe mit Platz. Ab 226 Seiten zeichnet die Engine Flächen schwarz.
        var seiten: [Bytes] = [], frei: [Int] = [], reihen: [(seite: Int, y: Int, h: Int, x: Int)] = [], platz: [Int: (Int, Int, Int)] = [:], punkte = 0, indizes = 0
        for i in flaechen.indices.filter({ (flaechen[$0].licht?.w ?? 999) <= 128 && flaechen[$0].licht!.h <= 128 }).sorted(by: { (flaechen[$0].licht!.h, $1) > (flaechen[$1].licht!.h, $0) }) {
            let l = flaechen[i].licht!; var r = reihen.firstIndex { $0.x + l.w <= 128 && $0.h >= l.h }
            if r == nil {
                let s = frei.firstIndex { $0 >= l.h } ?? { seiten.append(Bytes(repeating: 0, count: 128*128*3)); frei.append(128); return frei.count - 1 }()
                reihen.append((s, 128 - frei[s], l.h, 0)); frei[s] -= l.h; r = reihen.count - 1
            }
            let (s, y, _, x) = reihen[r!]; reihen[r!].x += l.w; platz[i] = (s, x, y)
            for r in 0..<l.h { for q in 0..<l.w { let c = simd_clamp(l.rgb[r * l.w + q], V3(), V3(repeating: 255)); for k in 0..<3 { seiten[s][((y + r) * 128 + x + q) * 3 + k] = UInt8(c[k]) } } }
        }
        for (nr, f) in flaechen.enumerated() {
            let (lm, lx, ly) = platz[nr] ?? (-1, 0, 0), w = lm < 0 ? 0 : f.licht!.w, h = lm < 0 ? 0 : f.licht!.h
            let n = f.punkte.count, ecken = f.dreiecke ?? (1..<max(1, n - 1)).flatMap { [0, $0, $0 + 1] }
            ganz(13, [shader(f.shader, f.flags, 0), -1, f.dreiecke == nil ? 1 : 3, punkte, n, indizes, ecken.count, lm, lx, ly, w, h])
            for _ in 0..<9 { o[13].f(0) }; v(13, f.normale); ganz(13, [0, 0])
            for (i, p) in f.punkte.enumerated() {
                let l = f.licht.map { $0.luv[i] } ?? SIMD2<Float>()
                v(10, p); o[10].f(f.st[i].x); o[10].f(f.st[i].y); o[10].f((l.x + Float(lx) + 0.5) / 128); o[10].f((l.y + Float(ly) + 0.5) / 128); v(10, f.normale)
                if f.farben.isEmpty { o[10] += [255, 255, 255, 255] } else { for k in 0..<3 { o[10].append(UInt8(max(0, min(255, f.farben[i][k])))) }; o[10].append(255) }
            }
            ganz(11, ecken); punkte += n; indizes += ecken.count
        }
        o[14] = seiten.flatMap { $0 }

        let knotenEbenen = knoten.map(\.ebene)
        for (i, k) in knoten.enumerated() { ganz(3, [knotenEbenen[i], k.kinder.0, k.kinder.1]); for g in [k.min, k.max] { for a in 0..<3 { o[3].le32(Int(g[a])) } } }
        var fl = 0, br = 0
        for b in blaetter {
            ganz(4, [b.cluster, b.area]); for g in [b.min, b.max] { for a in 0..<3 { o[4].le32(Int(g[a])) } }
            ganz(4, [fl, b.flaechen.count, br, b.brushes.count]); fl += b.flaechen.count; br += b.brushes.count; ganz(5, b.flaechen); ganz(6, b.brushes)
        }
        var seite = 0
        for b in brushes { ganz(8, [seite, b.seiten.count, b.schatten[0]]); seite += b.seiten.count; for (e, s) in zip(b.seiten, b.schatten) { ganz(9, [e, s]) } }
        for t in teile { v(7, t.min); v(7, t.max); ganz(7, [t.flaechen.lowerBound, t.flaechen.count, t.brushes.lowerBound, t.brushes.count]) }
        for e in ebenen { for k in 0..<3 { o[2].f(Float(e.n[k])) }; o[2].f(Float(e.d)) }

        // Licht für Figuren und Items: Gitter von 64 x 64 x 128 Einheiten, Punkte in der Wand bleiben schwarz
        let g = V3(64, 64, 128), u0 = (teile[0].min / g).rounded(.up), n = (teile[0].max / g).rounded(.down) - u0 + 1
        for iz in 0..<Int(n.z) { for iy in 0..<Int(n.y) { for ix in 0..<Int(n.x) {
            guard let l = Self.freiesLicht((V3(Float(ix), Float(iy), Float(iz)) + u0) * g, gitterLicht) else { o[15] += [0, 0, 0, 0, 0, 0, 0, 0]; continue }
            for _ in 0..<2 { for k in 0..<3 { o[15].append(UInt8(max(0, min(255, l[k])))) } }; o[15] += [20, 32]
        } } }
        o[16] = sicht; o[0] = Bytes(objekte.utf8) + [0]; o[1] = schattenLump

        var aus = Bytes("IBSP".utf8); aus.le32(46); var pos = 8 + 17 * 8
        for l in o { aus.le32(pos); aus.le32(l.count); pos += (l.count + 3) & ~3 }
        for l in o { aus += l; aus += Bytes(repeating: 0, count: (4 - l.count % 4) % 4) }
        return aus
    }

    /// Liegt der Punkt in der Wand, zählt der nächste freie Platz daneben, wie im Werkzeug von Quake 3. Sonst wären Figuren in engen Gängen schwarz.
    static func freiesLicht(_ q: V3, _ licht: (V3) -> V3?) -> V3? {
        if let l = licht(q) { return l }
        for r in [Float(20), 44] { for z in [Float(0), -1, 1] { for (x, y) in [(1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (-1, -1), (1, -1), (-1, 1), (0, 0)] as [(Float, Float)] {
            if let l = licht(q + V3(x * r, y * r, z * r * 1.4)) { return l }
        } } }
        return nil
    }
    /// Capture the Flag: Wer neu ins Spiel kommt, steht auf der Seite der eigenen Flagge. Eigene Startplätze der Map (team_CTF_…player) gelten für den ersten Einstieg.
    static func mannschaften(_ t: String) -> String {
        let e = objekte(t); func ort(_ e: [String: String]) -> V3 { let o = (e["origin"] ?? "").split(separator: " ").compactMap { Float($0) }; return o.count == 3 ? V3(o[0], o[1], o[2]) : V3() }
        guard let rot = e.first(where: { $0["classname"] == "team_CTF_redflag" }).map(ort), let blau = e.first(where: { $0["classname"] == "team_CTF_blueflag" }).map(ort) else { return t }
        var z = t
        for (farbe, hier, dort) in [("red", rot, blau), ("blue", blau, rot)] {
            let nah = e.filter { $0["classname"] == "info_player_deathmatch" && simd_distance(ort($0), hier) < simd_distance(ort($0), dort) }, viele = min(32, nah.count)   // mehr liest das Spiel nicht
            let wahl = (0..<viele).map { nah[$0 * nah.count / viele] }, eigene = e.contains { $0["classname"] == "team_CTF_\(farbe)player" }
            for n in eigene ? ["spawn"] : ["player", "spawn"] { for s in wahl { z += eintrag([("classname", "team_CTF_\(farbe)\(n)"), ("origin", s["origin"] ?? ""), ("angle", s["angle"] ?? "0")]) } }
        }
        return z
    }
    /// Namen von Zielen klein: Dem Spiel ist die Schreibweise gleich, bspc nicht, sonst fehlt den Bots das Warp-Tor in DmRadikus.
    static func eintrag(_ e: [(String, String)]) -> String { "{\n" + e.map { "\"\($0.0)\" \"\(["target", "targetname"].contains($0.0) ? $0.1.lowercased() : $0.1)\"\n" }.joined() + "}\n" }
    /// Zerlegt die Objektliste einer Quake-Map.
    static func objekte(_ t: String) -> [[String: String]] {
        t.components(separatedBy: "}").compactMap { b in
            let w = b.components(separatedBy: "\""); var e: [String: String] = [:]
            for i in stride(from: 1, to: w.count - 2, by: 4) { e[w[i]] = w[i + 2] }
            return e["classname"] == nil ? nil : e
        }
    }
}
