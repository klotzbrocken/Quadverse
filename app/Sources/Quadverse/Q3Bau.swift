import Foundation
import simd

typealias V3 = SIMD3<Float>
typealias D3 = SIMD3<Double>

/// Halbraum: Innen ist, wo n·p <= d.
struct Ebene { var n: D3, d: Double; var gegen: Ebene { Ebene(n: -n, d: -d) } }

/// Baut eine Map im Format von Quake 3 (IBSP 46) aus konvexen Brushes, Flächen und einem Raumbaum. Für Spiele, deren Maps keine Brushes speichern.
struct Q3Bau {
    static let fest = 1, lava = 8, schleim = 16, wasser = 32, spielerClip = 0x10000
    static let glatt = 2, himmel = 0x4 | 0x10

    /// Eine konvexe Fläche mit fertigen Texturkoordinaten. `licht` liefert die Lichtpunkte, alle 16 Einheiten einen.
    struct Flaeche {
        var shader: String, flags = 0, normale: V3, punkte: [V3], st: [SIMD2<Float>]
        var licht: Licht?
    }
    struct Licht { var w: Int, h: Int, rgb: [V3], luv: [SIMD2<Float>] }   // luv: Lage der Ecken in Lichtpunkten
    struct Blatt { var cluster = -1, area = -1, min = V3(), max = V3(), flaechen: [Int] = [], brushes: [Int] = [] }
    struct Knoten { var ebene: Int, kinder: (Int, Int), min: V3, max: V3 }          // Kind < 0: Blatt -1 - k
    struct Teil { var min: V3, max: V3, flaechen: Range<Int>, brushes: Range<Int> }

    private(set) var ebenen: [Ebene] = [], brushes: [(seiten: [Int], schatten: [Int], inhalt: Int)] = []
    private var ebenenIndex: [SIMD4<Int64>: Int] = [:], schattenIndex: [String: Int] = [:], schattenLump = Bytes()
    var flaechen: [Flaeche] = [], blaetter: [Blatt] = [], knoten: [Knoten] = [], teile: [Teil] = [], objekte = "", sicht = Bytes()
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
    mutating func brush(_ grenzen: [Ebene], _ inhalt: Int, _ name: String = "textures/common/caulk", flags: Int = 0) -> Int? {
        var seiten: [Ebene] = [], ecken: [[D3]] = []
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
        for p in ecken { for i in p.indices {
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

    /// Setzt alles zur fertigen Datei zusammen.
    mutating func datei() -> Bytes {
        var o = [Bytes](repeating: [], count: 17)
        func v(_ l: Int, _ p: V3) { for k in 0..<3 { o[l].f(p[k]) } }
        func ganz(_ l: Int, _ w: [Int]) { for x in w { o[l].le32(x) } }

        // Lichtkarten reihenweise auf Seiten mit 128 x 128 packen
        var seiten: [Bytes] = [], x = 0, y = 0, zeile = 128, punkte = 0, indizes = 0
        for f in flaechen {
            var lm = -1, lx = 0, ly = 0, w = 0, h = 0
            if let l = f.licht, l.w <= 128, l.h <= 128 {
                if x + l.w > 128 { x = 0; y += zeile; zeile = 0 }
                if y + l.h > 128 || seiten.isEmpty { seiten.append(Bytes(repeating: 0, count: 128*128*3)); x = 0; y = 0; zeile = 0 }
                for r in 0..<l.h { for q in 0..<l.w { let c = simd_clamp(l.rgb[r * l.w + q], V3(), V3(repeating: 255)); for k in 0..<3 { seiten[seiten.count - 1][((y + r) * 128 + x + q) * 3 + k] = UInt8(c[k]) } } }
                lm = seiten.count - 1; lx = x; ly = y; w = l.w; h = l.h; x += l.w; zeile = max(zeile, l.h)
            }
            let n = f.punkte.count
            ganz(13, [shader(f.shader, f.flags, 0), -1, 1, punkte, n, indizes, (n - 2) * 3, lm, lx, ly, w, h])
            for _ in 0..<9 { o[13].f(0) }; v(13, f.normale); ganz(13, [0, 0])
            for (i, p) in f.punkte.enumerated() {
                let l = f.licht.map { $0.luv[i] } ?? SIMD2<Float>()
                v(10, p); o[10].f(f.st[i].x); o[10].f(f.st[i].y); o[10].f((l.x + Float(lx) + 0.5) / 128); o[10].f((l.y + Float(ly) + 0.5) / 128); v(10, f.normale); o[10] += [255, 255, 255, 255]
            }
            for k in 1..<(n - 1) { ganz(11, [0, k, k + 1]) }
            punkte += n; indizes += (n - 2) * 3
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
            guard let l = gitterLicht((V3(Float(ix), Float(iy), Float(iz)) + u0) * g) else { o[15] += [0, 0, 0, 0, 0, 0, 0, 0]; continue }
            for _ in 0..<2 { for k in 0..<3 { o[15].append(UInt8(max(0, min(255, l[k])))) } }; o[15] += [20, 32]
        } } }
        o[16] = sicht; o[0] = Bytes(objekte.utf8) + [0]; o[1] = schattenLump

        var aus = Bytes("IBSP".utf8); aus.le32(46); var pos = 8 + 17 * 8
        for l in o { aus.le32(pos); aus.le32(l.count); pos += (l.count + 3) & ~3 }
        for l in o { aus += l; aus += Bytes(repeating: 0, count: (4 - l.count % 4) % 4) }
        return aus
    }

    static func eintrag(_ e: [(String, String)]) -> String { "{\n" + e.map { "\"\($0.0)\" \"\($0.1)\"\n" }.joined() + "}\n" }
    /// Zerlegt die Objektliste einer Quake-Map.
    static func objekte(_ t: String) -> [[String: String]] {
        t.components(separatedBy: "}").compactMap { b in
            let w = b.components(separatedBy: "\""); var e: [String: String] = [:]
            for i in stride(from: 1, to: w.count - 2, by: 4) { e[w[i]] = w[i + 2] }
            return e["classname"] == nil ? nil : e
        }
    }
}
