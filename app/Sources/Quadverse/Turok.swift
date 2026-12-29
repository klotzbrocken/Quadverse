import Foundation
#if canImport(simd)
import simd
#endif

/// Turok 2: Seeds of Evil, PC-Fassung von 1998. Gelesen wird nur das Archiv DATA1.CAB, direkt aus dem Abbild der CD. Den Remaster liest TurokNeu.
class Turok {
    private let cab: URL, grund: Int
    private var teile: [String: (art: Int, gross: Int, klein: Int, ort: Int)] = [:], offen: [String: Satz] = [:]

    /// Für TurokNeu: ohne Archiv
    init() { cab = URL(filePath: "/"); grund = 0 }
    /// CD oder Remaster, je nachdem, was gewählt ist
    static func offen(_ u: URL) throws -> Turok { try TurokNeu.paket(u).map { try TurokNeu(kpf: $0) } ?? Turok(u) }
    /// `u`: Abbild der CD (.iso) oder DATA1.CAB von der CD
    init(_ u: URL) throws {
        let kaputt = ImportFehler(text: "This is neither the CD image of Turok 2 (DATA1.CAB is missing) nor its remaster (game.kpf is missing)."); var kopf = Bytes()
        if stueck(u, 0, 4) == Bytes("ISc(".utf8) {
            let ordner = u.deletingLastPathComponent(); cab = u; grund = 0
            guard let n = (try? FileManager.default.contentsOfDirectory(atPath: ordner.path))?.first(where: { $0.uppercased() == "DATA1.HDR" }) else { throw ImportFehler(text: "DATA1.HDR has to be next to DATA1.CAB.") }
            kopf = Bytes(try Data(contentsOf: ordner.appending(path: n)))
        } else {
            guard let orte = isoOrdner(u), let c = orte["DATA1.CAB"], let h = orte["DATA1.HDR"], h.lang < 1 << 24, let k = stueck(u, h.ab, h.lang) else { throw kaputt }
            cab = u; grund = c.ab; kopf = k
        }
        // Verzeichnis eines InstallShield-5-Archivs
        guard kopf.name(0, 4) == "ISc(" else { throw kaputt }
        let d = kopf.i32(12), t = d + kopf.i32(d + 12), ordner = kopf.i32(d + 0x1c), n = kopf.i32(d + 0x28); guard d > 0, t > d, ordner >= 0, n >= 0, n < 10000 else { throw kaputt }
        for i in 0..<n {
            let p = t + kopf.i32(t + 4 * (ordner + i)), name = kopf.i32(p), art = kopf.u16(p + 8); if name == 0 || art & 11 != 0 { continue }
            teile[kopf.name(t + name, min(80, max(0, kopf.count - t - name))).lowercased()] = (art, kopf.i32(p + 10), kopf.i32(p + 14), kopf.i32(p + 38))
        }
    }
    func hat(_ n: String) -> Bool { teile[n.lowercased()] != nil }
    func lies(_ n: String) throws -> Bytes {
        let kaputt = ImportFehler(text: "Turok 2: \(n) is missing or damaged.")
        guard let t = teile[n.lowercased()], t.gross >= 0, t.gross < 1 << 27, t.klein >= 0, t.klein < 1 << 27, let roh = stueck(cab, grund + t.ort, t.klein) else { throw kaputt }
        if t.art & 4 == 0 { return roh }
        var aus = Bytes(), o = 0; aus.reserveCapacity(t.gross)
        while o + 2 <= roh.count, aus.count < t.gross { let l = roh.u16(o); o += 2; guard l > 0, o + l <= roh.count else { throw kaputt }; try entpacke(roh, o, o + l, in: &aus); o += l }
        guard aus.count == t.gross else { throw kaputt }; return aus
    }

    /// Eine Levelsammlung: Modelle, Texturen und Karten
    struct Satz { let modelle: [Bytes], bilder: [Bytes], karten: [Bytes] }
    func satz(_ n: String) throws -> Satz {
        if let s = offen[n] { return s }
        let k = Self.kinder(try lies(n)); guard k.count > 5 else { throw ImportFehler(text: "Turok 2: \(n) is damaged.") }
        let s = Satz(modelle: Self.kinder(k[0]), bilder: Self.kinder(k[3]), karten: Self.kinder(k[5])); offen[n] = s; return s
    }
    var figuren: Satz { get throws { try satz("Rok Match Levels.lsm") } }

    // MARK: Behälter

    /// Anzahl, Orte, dann die Teile. Kein Verzeichnis: leere Liste.
    static func kinder(_ b: Bytes) -> [Bytes] {
        let n = b.i32(0), k = 8 + 4 * n; guard b.count >= 12, n > 0, n < 20000, k <= b.count else { return [] }
        var o = (0...n).map { b.i32(4 + 4 * $0) }; if o[n] < o[n - 1] || o[n] > b.count { o[n] = b.count }   // manche lassen das Ende weg
        guard 0..<16 ~= o[0] - k, zip(o, o.dropFirst()).allSatisfy({ $0 <= $1 }) else { return [] }
        return (0..<n).map { Bytes(b[o[$0]..<o[$0 + 1]]) }
    }
    /// Tabelle gleich langer Sätze. In Karten und bei Eckpunkten liegen erst alle ersten Bytes, dann alle zweiten und so weiter.
    static func tabelle(_ b: Bytes, verschraenkt: Bool = true) -> [Bytes] {
        let s = b.i32(0), n = b.i32(4); guard s > 0, s < 4096, n > 0, n < 1 << 20, 8 + s * n <= b.count else { return [] }
        return (0..<n).map { i in verschraenkt ? (0..<s).map { b[8 + $0 * n + i] } : Bytes(b[(8 + i * s)..<(8 + i * s + s)]) }
    }

    // MARK: Bilder

    private lazy var fein: (Bytes, [String: (Int, Int)]) = {   // Name und Bild: Ort des Bildes und seiner Maske in hires.agf
        guard let t = try? lies("hires.txt"), let d = try? lies("hires.agf") else { return ([], [:]) }; var z: [String: (Int, Int)] = [:]
        for l in String(decoding: t, as: UTF8.self).split(whereSeparator: \.isNewline) {
            let p = l.split(separator: " "); guard p.count >= 5, p[0] == "on", let o = Int(p[3].dropFirst(2), radix: 16) else { continue }
            z[p[1].lowercased() + " " + p[2]] = (o, Int(p[4].dropFirst(2), radix: 16) ?? -1)
        }
        return (d, z)
    }()
    struct Textur { let name: String, bilder: Int, leuchtet: Bool }
    func textur(_ s: Satz, _ i: Int) throws -> Textur { let q = try kopf(s, i); return Textur(name: name(q[3]), bilder: max(1, Self.kinder(q[1]).count), leuchtet: q[0][0] == 3) }
    /// Texturen nach Namen, für die Texturtabellen der Maps
    private(set) lazy var stoffe = namen()
    func namen() -> [String: String] {
        var z: [String: String] = [:]
        for d in ["Rok Match Levels.lsm", "Arena Levels.lsm"] { if let s = try? satz(d) { for i in s.bilder.indices { if let t = try? textur(s, i), !t.leuchtet, z[t.name] == nil { z[t.name] = "\(d)|\(i)" } } } }
        return z
    }
    private func name(_ b: Bytes) -> String { b.name(0, b.count).lowercased().replacing(".gif", with: "") }
    private func kopf(_ s: Satz, _ i: Int) throws -> [Bytes] {
        guard s.bilder.indices.contains(i) else { throw ImportFehler(text: "Turok 2: texture \(i) is missing.") }
        let q = Self.kinder(try rnc(s.bilder[i])); guard q.count > 3, q[0].count > 3, q[0][2] < 11, q[0][3] < 11 else { throw ImportFehler(text: "Turok 2: texture \(i) is damaged.") }; return q
    }
    /// Bild einer Textur. Leuchtende Bilder bestehen nur aus Helligkeit und bekommen `farbe`, Schwarz ist dort durchsichtig.
    func bild(_ s: Satz, _ i: Int, _ k: Int = 0, farbe: V3 = V3(1, 1, 1)) throws -> Bild {
        let q = try kopf(s, i), art = q[0][0], w = 1 << Int(q[0][2]), h = 1 << Int(q[0][3]), px = Self.kinder(q[1]), pal = Self.kinder(q[2]); guard px.indices.contains(k) else { throw ImportFehler(text: "Turok 2: picture \(k) of texture \(i) is missing.") }
        let p = px[k], f = pal.isEmpty ? q[2] : pal[min(k, pal.count - 1)]; guard p.count * (art == 0 ? 1 : 2) >= w * h else { throw ImportFehler(text: "Turok 2: texture \(i) is damaged.") }
        var z = Bild(w, h)
        for j in 0..<w * h {
            let c = art == 0 ? Int(p[j]) : Int(j & 1 == 0 ? p[j / 2] >> 4 : p[j / 2] & 15); guard 2 * c + 1 < f.count else { continue }
            let a = Int(f[2 * c]), b = Int(f[2 * c + 1]), e = a << 8 | b, ziel = (h - 1 - j / w) * w + j % w   // von unten nach oben
            if art == 3 { let v = Float(a * b) / 255 * farbe; z.px[ziel] = Unreal.farbe(Int(min(255, v.x)), Int(min(255, v.y)), Int(min(255, v.z))) } else { z.px[ziel] = e & 1 == 0 ? -1 : Int16(e >> 1) }
        }
        if art == 3 { return z }
        // Dazu liegen vielen Texturen feinere Bilder bei, mit eigener Maske
        let n = name(q[3]); guard let o = fein.1[(n.split(separator: " ").first.map(String.init) ?? n) + " \(k)"], var g = gif(fein.0, o.0) else { return z }
        let maske = o.1 >= 0 ? gif(fein.0, o.1) : nil
        for j in g.px.indices { let x = j % g.w, y = j / g.w; if let m = maske, m.w == g.w, m.h == g.h { if m.px[j] & 31 < 16 { g.px[j] = -1 } } else if z.px[y * h / g.h * w + x * w / g.w] < 0 { g.px[j] = -1 } }
        g.weltW = Float(w); g.weltH = Float(h); return g
    }

    // MARK: Modelle

    struct Netz { var bild: Int, art: Int, farbe: Int, ecken: [(p: V3, st: (Float, Float), n: V3, knochen: Int)], tri: [Int] }
    /// Netze eines Modells in einer Ausführung. Jede Ecke hängt an genau einem Knochen.
    func netze(_ s: Satz, _ m: Int, _ v: Int = 0) throws -> [Netz] {
        let kaputt = ImportFehler(text: "Turok 2: model \(m) is damaged."); guard s.modelle.indices.contains(m) else { throw kaputt }
        let q = Self.kinder(s.modelle[m]); guard q.count > 1 else { return [] }; let g = Self.kinder(q[1]); guard g.count > 2 else { return [] }
        let ecken = Self.kinder(g[0]), netze = Self.kinder(g[2]); guard !ecken.isEmpty, !netze.isEmpty else { return [] }
        let k = min(v, netze.count - 1), punkte = Self.tabelle(ecken[min(k, ecken.count - 1)]); var von = 0, aus: [Netz] = []
        for n in Self.kinder(netze[k]) {
            let t = Self.kinder(n); guard t.count > 1 else { continue }
            var z = Netz(bild: t[0].i32(0), art: t[0].i32(8), farbe: t[0].i32(12), ecken: [], tri: []), knochen = 0, platz = Array(repeating: 0, count: 32), o = 0; let c = t[1]
            schleife: while o + 1 < c.count {
                let a = Int(c[o]) << 8 | Int(c[o + 1]); o += 2
                switch a {
                case 0x8000...: for e in [a >> 10 & 31, a >> 5 & 31, a & 31] { z.tri.append(platz[e]) }
                case 0x2000..<0x2400:
                    let ab = a >> 5 & 31, n = a & 31 == 0 ? 32 : a & 31; guard von + n <= punkte.count, ab + n <= 32 else { throw kaputt }
                    for j in 0..<n { let p = punkte[von + j]; platz[ab + j] = z.ecken.count; func b(_ i: Int) -> Float { Float(Int8(bitPattern: p[i])) / 127 }
                        z.ecken.append((V3(Float(p.i16(0)), Float(p.i16(2)), Float(p.i16(4))), (p.f32(8), 1 - p.f32(12)), V3(b(16), b(17), b(18)), knochen)) }
                    von += n
                case 0x4000..<0x4100: knochen = a & 255
                case 0: break schleife
                default: throw kaputt
                }
            }
            guard z.tri.allSatisfy({ $0 < z.ecken.count }) else { throw kaputt }; if !z.tri.isEmpty { aus.append(z) }
        }
        return aus
    }
    /// Nummern der Bewegungen, in der Reihenfolge der Datei
    func folgen(_ s: Satz, _ m: Int) -> [Int] { let h = Self.kinder(Self.kinder(s.modelle[m]).first ?? []); guard h.count > 1 else { return [] }; return Self.tabelle(h[1], verschraenkt: false).map { $0.i32(0) } }

    /// Eine Bewegung: Dauer in Sekunden und die Lage aller Knochen zu einer Zeit
    struct Folge {
        fileprivate var kanal: [(ort: Int, dreh: Int, ruhe: Pose)] = [], eltern: [Int] = [], ort: [[Kurve]] = [], dreh: [[Kurve]] = []
        fileprivate var lagen: [[Pose]] = []   // Remaster: je Bild die Lage jedes Knochens am Elternknochen
        /// Der Remaster hat die Kurven in gleich weite Bilder zerlegt, das erste am Anfang, das letzte am Ende
        init(lagen: [[Pose]], eltern: [Int]) { self.lagen = lagen; self.eltern = eltern; kanal = (lagen.first ?? []).map { (-1, -1, $0) }; bilder = Float(max(1, lagen.count - 1)) }
        fileprivate init() {}
        fileprivate(set) var bilder: Float = 0, takt: Float = 15; var dauer: Float { bilder / takt }
        fileprivate struct Kurve { var teile: [(Float, SIMD4<Float>)] = []
            func wert(_ zeit: Float) -> Float {
                var t = zeit
                for (i, (d, q)) in teile.enumerated() { if t <= d || i == teile.count - 1 { let u = d > 0 ? min(1, t / d) : 0, v = 1 - u; return q.x * v * v * v + 3 * q.y * v * v * u + 3 * q.z * v * u * u + q.w * u * u * u }; t -= d }
                return 0
            }
        }
        func lage(_ sekunde: Float) -> [Pose] {
            let t = min(bilder, sekunde * takt); var fertig = Array<Pose?>(repeating: nil, count: kanal.count)
            func welt(_ i: Int, _ tiefe: Int = 0) -> Pose {
                if let p = fertig[i] { return p }
                let k = kanal[i]; var p = k.ruhe
                if !lagen.isEmpty { let j = min(lagen.count - 1, Int(max(0, t))), a = lagen[j][i], b = lagen[min(j + 1, lagen.count - 1)][i], u = t - Float(j); p = Pose(q: simd_slerp(a.q, b.q, u), t: a.t + (b.t - a.t) * u) }
                if ort.indices.contains(k.ort) { let c = ort[k.ort]; p.t = V3(c[0].wert(t), c[1].wert(t), c[2].wert(t)) }
                if dreh.indices.contains(k.dreh) { let c = dreh[k.dreh]; p.q = simd_quatf(ix: c[0].wert(t), iy: c[1].wert(t), iz: c[2].wert(t), r: c[3].wert(t)).normalized }
                if eltern[i] >= 0, tiefe < 64 { p = welt(eltern[i], tiefe + 1) * p }; fertig[i] = p; return p
            }
            return kanal.indices.map { welt($0) }
        }
    }
    func folge(_ s: Satz, _ m: Int, _ nummer: Int) throws -> Folge {
        let kaputt = ImportFehler(text: "Turok 2: animation \(nummer) of model \(m) is missing."), q = Self.kinder(s.modelle[m]); guard q.count > 2, let i = folgen(s, m).firstIndex(of: nummer) else { throw kaputt }
        let alle = Self.kinder(q[2]); guard alle.indices.contains(i) else { throw kaputt }
        let y = Self.kinder(alle[i].name(0, 3) == "RNC" ? try rnc(alle[i]) : alle[i]); guard y.count > 5 else { throw kaputt }; let w = Self.kinder(y[5]); guard w.count > 2 else { throw kaputt }
        var f = Folge(); f.bilder = Float(w[0].i32(4)); f.takt = max(1, y[3].f32(24))
        for (k, r) in zip(Self.tabelle(y[1], verschraenkt: false), Self.tabelle(y[2], verschraenkt: false)) {
            f.kanal.append((k.i16(0), k.i16(2), Pose(q: simd_quatf(vector: SIMD4(Float(r.i16(12)), Float(r.i16(14)), Float(r.i16(16)), Float(r.i16(18)))).normalized, t: V3(r.f32(0), r.f32(4), r.f32(8)))))
        }
        f.eltern = Array(repeating: -1, count: f.kanal.count); let g = Self.kinder(q[1])
        if g.count > 3 { for (v, e) in Self.kinder(g[3]).enumerated() { for k in Self.tabelle(Self.kinder(e).first ?? [], verschraenkt: false) { let c = k.i32(0); if f.eltern.indices.contains(c), c != v { f.eltern[c] = v } } } }
        guard 0..<512 ~= w[0].i32(16), 0..<512 ~= w[0].i32(20) else { throw kaputt }
        func lese(_ b: Bytes, _ kanaele: Int, _ breit: Bool) throws -> [[Folge.Kurve]] {
            var o = 0
            func u(_ n: Int) -> Int { var v = 0; for j in 0..<n where o + j < b.count * 8 { v |= Int(b[(o + j) >> 3] >> UInt8((o + j) & 7) & 1) << j }; o += n; return v }
            func grenze() -> Float { breit ? Float(bitPattern: UInt32(truncatingIfNeeded: u(32))) : Float(u(6)) / 31.5 - 1 }
            return try (0..<kanaele).map { _ in try (0..<(breit ? 3 : 4)).map { _ in
                guard u(31) == 123454321 else { throw kaputt }
                let n = u(6), a = grenze(), e = grenze(), w = u(6); var k = Folge.Kurve()
                for _ in 0..<n { let d = Float(u(6)); var p = SIMD4<Float>(repeating: a); for c in 0..<4 { let v = u(w); if w > 0 { p[c] = a + (e - a) * Float(v) / Float((1 << w) - 1) } }; k.teile.append((d, p)) }
                return k
            } }
        }
        f.ort = try lese(w[1], w[0].i32(20), true); f.dreh = try lese(w[2], w[0].i32(16), false); return f
    }

    // MARK: Schrift und Titelbild

    /// Bild aus den Ressourcen der Programmdatei. Sie wird nur gelesen, nie ausgeführt.
    private lazy var programm: Bytes = (try? lies(teile.keys.filter { $0.hasPrefix("turok2mp") }.sorted().first ?? "")) ?? []
    func ressource(_ name: String) -> Bild? {
        let d = programm, pe = d.i32(60); guard pe > 0, pe + 200 < d.count, d.name(pe, 2) == "PE" else { return nil }
        let t = pe + 24 + d.u16(pe + 20), teile = (0..<d.u16(pe + 6)).map { t + 40 * $0 }
        func ort(_ v: Int) -> Int { teile.first { v >= d.i32($0 + 12) && v < d.i32($0 + 12) + d.i32($0 + 16) }.map { v - d.i32($0 + 12) + d.i32($0 + 20) } ?? d.count }
        let g = ort(d.i32(pe + 136)); var o = 0   // Verzeichnis in drei Stufen: Art (2 = Bild), Name, Sprache
        for stufe in 0..<3 {
            guard g + o + 16 <= d.count, let e = (0..<(d.u16(g + o + 12) + d.u16(g + o + 14))).map({ g + o + 16 + 8 * $0 }).first(where: { e in
                let k = d.i32(e), w = g + k & 0x7fffffff; return stufe == 0 ? k == 2 : stufe == 2 ? true : k < 0 && d.u16(g + k & 0x7fffffff) == name.count && (0..<name.count).allSatisfy { d.u16(w + 2 + 2 * $0) == Int(Array(name.utf8)[$0]) }
            }) else { return nil }
            o = d.i32(e + 4) & 0x7fffffff
        }
        let b = ort(d.i32(g + o)), w = d.i32(b + 4), h = d.i32(b + 8), zahl = d.i32(b + 32) == 0 ? 256 : d.i32(b + 32), px = b + 40 + 4 * zahl, zeile = (w + 3) / 4 * 4
        guard w > 0, h > 0, w <= 1024, h <= 1024, d.u16(b + 14) == 8, zahl <= 256, px + zeile * h <= d.count else { return nil }; var z = Bild(w, h)
        for y in 0..<h { for x in 0..<w { let c = b + 40 + 4 * Int(d[px + (h - 1 - y) * zeile + x]); z.px[y * w + x] = Unreal.farbe(Int(d[c + 2]), Int(d[c + 1]), Int(d[c])) } }
        return z
    }
    /// Die Schrift der Menüs: Zeichen und Bild, schwarz ist durchsichtig. Es gibt nur Großbuchstaben.
    func schrift() -> [(Int, Bild)] {
        guard let f = try? lies("fontbmp.bmf"), let b = ressource("TFONT1") else { return [] }; var o = 12, aus: [(Int, Bild)] = []
        for _ in 0..<3 {
            var n = ""; for i in 0..<3 { let e = f[min(o, f.count)...].firstIndex(of: 0) ?? f.count; if i == 0 { n = f.name(o, e - o) }; o = e + 1 }
            guard o + 5128 <= f.count else { return [] }
            if n == "TFONT" { for c in 33..<127 {
                let e = o + 8 + 20 * c, x = f.i32(e + 4), y = f.i32(e + 8), w = f.i32(e + 12), h = f.i32(e + 16); guard f.i32(e) == 1, x >= 0, y >= 0, w > 0, h > 0, x + w <= b.w, y + h <= b.h else { continue }
                func hell(_ i: Int) -> Bool { let k = Int(b.px[i]) * 3; return Unreal.palette[k] > 40 }
                let sp = (0..<w).filter { s in (0..<h).contains { hell((y + $0) * b.w + x + s) } }; guard let a = sp.first, let l = sp.last else { continue }
                var z = Bild(l - a + 3, h); for i in 0..<h { for j in a...l { z.px[i * z.w + j - a] = b.px[(y + i) * b.w + x + j] } }; aus.append((c, z))
            } }
            o += 5136
        }
        return aus
    }

    // MARK: Klang

    private lazy var klaenge: Bytes = (try? lies("t2snd.11k")) ?? []
    /// Klang nach seiner Nummer. Was er ist, steht mit Namen in t2snd.spc.
    func klang(_ i: Int) throws -> ([Float], Int) {
        let b = klaenge, n = b.i32(0); guard 0..<n ~= i, n < 10000 else { throw ImportFehler(text: "Turok 2: sound \(i) is missing.") }
        let grund = b.count - b.i32(4), von = grund + (i == 0 ? 0 : b.i32(12 + 8 * i - 4)); return try leseWav(b.teil(von, grund + b.i32(12 + 8 * i + 4) - von))
    }
    var zahlDerKlaenge: Int { klaenge.i32(0) }
}

// MARK: Packverfahren

/// Roher Deflate-Strom (RFC 1951)
func entpacke(_ d: Bytes, _ von: Int, _ bis: Int, in aus: inout Bytes) throws {
    let kaputt = ImportFehler(text: "The archive is damaged."); var o = von, puffer = 0, zahl = 0
    func nimm(_ n: Int) throws -> Int { while zahl < n { guard o < bis else { throw kaputt }; puffer |= Int(d[o]) << zahl; o += 1; zahl += 8 }; let v = puffer & (1 << n - 1); puffer >>= n; zahl -= n; return v }
    struct Code {   // Anzahl je Länge und die Zeichen in der Reihenfolge ihrer Codes
        var zahl = Array(repeating: 0, count: 16), zeichen: [Int] = []
        init(_ laengen: some Collection<Int>) { for l in laengen { zahl[l] += 1 }; zahl[0] = 0; for l in 1..<16 { for (i, k) in laengen.enumerated() where k == l { zeichen.append(i) } } }
    }
    func wert(_ c: Code) throws -> Int {
        var code = 0, erster = 0, ab = 0
        for l in 1..<16 { code |= try nimm(1); let n = c.zahl[l]; if code - n < erster { return c.zeichen[ab + code - erster] }; ab += n; erster = (erster + n) << 1; code <<= 1 }
        throw kaputt
    }
    let laenge = [3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258], mehr = [0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0]
    let weit = [1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577], dazu = [0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13]
    let anfang = aus.count; var letzter = false
    while !letzter {
        letzter = try nimm(1) == 1; let art = try nimm(2); var a: Code, b: Code
        switch art {
        case 0:
            puffer = 0; zahl = 0; guard o + 4 <= bis else { throw kaputt }; let n = d.u16(o); o += 4; guard o + n <= bis else { throw kaputt }; aus += d[o..<(o + n)]; o += n; continue
        case 1: a = Code((0..<288).map { $0 < 144 ? 8 : $0 < 256 ? 9 : $0 < 280 ? 7 : 8 }); b = Code(Array(repeating: 5, count: 30))
        case 2:
            let n = try nimm(5) + 257, m = try nimm(5) + 1, k = try nimm(4) + 4; var l = Array(repeating: 0, count: 19); for i in 0..<k { l[[16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15][i]] = try nimm(3) }
            let c = Code(l); l = []
            while l.count < n + m { let z = try wert(c); if z < 16 { l.append(z) } else { guard z > 16 || !l.isEmpty else { throw kaputt }; l += Array(repeating: z == 16 ? l[l.count - 1] : 0, count: z == 16 ? 3 + (try nimm(2)) : z == 17 ? 3 + (try nimm(3)) : 11 + (try nimm(7))) } }
            guard l.count == n + m else { throw kaputt }; a = Code(l[..<n]); b = Code(Array(l[n...]))
        default: throw kaputt
        }
        while true {
            let z = try wert(a); if z < 256 { aus.append(UInt8(z)); continue }; if z == 256 { break }; guard z < 286 else { throw kaputt }
            let l = laenge[z - 257] + (try nimm(mehr[z - 257])), w = try wert(b); guard w < 30 else { throw kaputt }; let zurueck = weit[w] + (try nimm(dazu[w])); guard zurueck <= aus.count - anfang else { throw kaputt }
            for _ in 0..<l { aus.append(aus[aus.count - zurueck]) }
        }
    }
}

/// Rob Northen Compression, Verfahren 1 (Huffman) und 2 (Bitfolgen). Die Längen stehen hier andersherum als üblich.
func rnc(_ d: Bytes) throws -> Bytes {   // der Puffer braucht mehr als 32 Bit, Int hat unter WebAssembly nur so viele
    let kaputt = ImportFehler(text: "Turok 2: damaged data."), gross = d.i32(4), klein = d.i32(8); guard d.name(0, 3) == "RNC", gross >= 0, gross < 1 << 26 else { throw kaputt }
    let s = try d.teil(18, klein) + [0, 0, 0, 0]; var aus = Bytes(), p = 0, puffer: Int64 = 0, zahl = 0; aus.reserveCapacity(gross)
    func kopie(_ zurueck: Int, _ n: Int) throws { guard zurueck <= aus.count, aus.count + n <= gross + 64 else { throw kaputt }; for _ in 0..<n { aus.append(aus[aus.count - zurueck]) } }
    func byte() throws -> Int { guard p < s.count else { throw kaputt }; p += 1; return Int(s[p - 1]) }
    if d[3] == 1 {
        func fuell() { while zahl <= 16 { puffer |= Int64(s.u16(p)) << zahl; p += 2; zahl += 16 } }
        func nimm(_ n: Int) -> Int { fuell(); let v = Int(puffer & (1 << n - 1)); puffer >>= n; zahl -= n; return v }
        func tafel() -> [(Int, Int, Int)] {   // Länge, Code (umgedreht), Zeichen
            let l = (0..<nimm(5)).map { _ in nimm(4) }; var t: [(Int, Int, Int)] = [], c = 0
            for b in 1...16 { for (i, k) in l.enumerated() where k == b { t.append((b, (0..<b).reduce(0) { $0 | (c >> $1 & 1) << (b - 1 - $1) }, i)); c += 1 }; c <<= 1 }
            return t
        }
        func wert(_ t: [(Int, Int, Int)]) throws -> Int {
            fuell(); for (b, c, i) in t where Int(puffer & (1 << b - 1)) == c { puffer >>= b; zahl -= b; return i < 2 ? i : 1 << (i - 1) | nimm(i - 1) }; throw kaputt
        }
        _ = nimm(2)
        while aus.count < gross {
            let roh = tafel(), weit = tafel(), lang = tafel(), n = nimm(16); guard p <= s.count + 8, n > 0 else { throw kaputt }
            for k in 0..<n {
                let r = try wert(roh)
                if r > 0 { let q = p - zahl / 16 * 2, rest = zahl % 16; aus += try s.teil(q, r); p = q + r; puffer &= 1 << rest - 1; zahl = rest }   // ganze Bytes liegen hinter den schon geholten Wörtern
                if k < n - 1 { let a = try wert(weit) + 1; try kopie(a, try wert(lang) + 2) }
            }
        }
    } else {
        func bit() throws -> Int { if zahl == 0 { puffer = Int64(try byte()); zahl = 8 }; zahl -= 1; return Int(puffer >> zahl & 1) }
        _ = try bit(); _ = try bit()
        while aus.count < gross {
            if try bit() == 0 { aus.append(UInt8(try byte())); continue }
            var n = 0, fern = true
            if try bit() == 0 {
                n = 4 + (try bit()); if try bit() == 1 { n = (n - 1) << 1 + (try bit()); if n == 9 { var c = 0; for _ in 0..<4 { c = c * 2 + (try bit()) }; c = (c + 3) * 4; aus += try s.teil(p, c); p += c; continue } }
            } else if try bit() == 0 { n = 2; fern = false } else if try bit() == 0 { n = 3 } else { n = try byte() + 8; if n == 8 { if try bit() == 0 { break }; continue } }
            var a = 0
            if fern, try bit() == 1 { a = try bit(); if try bit() == 1 { a = a << 1 | 4 | (try bit()); if try bit() == 0 { a = a << 1 | (try bit()) } } else if a == 0 { a = 2 + (try bit()) } }
            try kopie(a << 8 + (try byte()) + 1, n)
        }
    }
    guard aus.count >= gross else { throw kaputt }; return aus.count > gross ? Bytes(aus[..<gross]) : aus
}

/// GIF, nur das erste Bild
func gif(_ d: Bytes, _ start: Int) -> Bild? {
    var o = start, pal = Bytes(); guard o >= 0, o + 13 < d.count, d.name(o, 3) == "GIF" else { return nil }
    let art = Int(d[o + 10]); o += 13; if art & 128 != 0 { let n = 3 << (art & 7 + 1); guard o + n < d.count else { return nil }; pal = Bytes(d[o..<(o + n)]); o += n }
    while o + 2 < d.count, d[o] == 0x21 { o += 2; while o < d.count, d[o] != 0 { o += Int(d[o]) + 1 }; o += 1 }
    guard o + 11 < d.count, d[o] == 0x2c else { return nil }; let w = d.u16(o + 5), h = d.u16(o + 7), f = Int(d[o + 9]); o += 10; guard w > 0, h > 0, w <= 1024, h <= 1024 else { return nil }
    if f & 128 != 0 { let n = 3 << (f & 7 + 1); guard o + n < d.count else { return nil }; pal = Bytes(d[o..<(o + n)]); o += n }
    let klein = Int(d[o]); o += 1; guard 1...8 ~= klein else { return nil }; var roh = Bytes(); while o < d.count, d[o] != 0 { let n = Int(d[o]); guard o + n < d.count else { return nil }; roh += d[(o + 1)...(o + n)]; o += n + 1 }
    let leer = 1 << klein; var vor = Array(repeating: 0, count: 4096), letztes = Bytes(repeating: 0, count: 4096), frei = leer + 2, breite = klein + 1, alt = -1, erstes: UInt8 = 0, puffer = 0, zahl = 0, q = 0, aus = Bytes(), stapel = Bytes()
    for i in 0..<leer { letztes[i] = UInt8(i) }
    while aus.count < w * h {
        while zahl < breite { guard q < roh.count else { return nil }; puffer |= Int(roh[q]) << zahl; q += 1; zahl += 8 }
        let c = puffer & (1 << breite - 1); puffer >>= breite; zahl -= breite
        if c == leer { frei = leer + 2; breite = klein + 1; alt = -1; continue }; if c == leer + 1 { break }
        if alt < 0 { guard c < leer else { return nil }; erstes = letztes[c]; aus.append(erstes); alt = c; continue }
        guard c <= frei else { return nil }; var k = c; if c == frei { stapel.append(erstes); k = alt }
        while k >= leer { stapel.append(letztes[k]); k = vor[k] }
        erstes = letztes[k]; aus.append(erstes); aus += stapel.reversed(); stapel.removeAll(keepingCapacity: true)
        if frei < 4096 { vor[frei] = alt; letztes[frei] = erstes; frei += 1; if frei == 1 << breite, breite < 12 { breite += 1 } }; alt = c
    }
    guard aus.count >= w * h else { return nil }; var z = Bild(w, h)
    let zeilen = f & 64 == 0 ? Array(0..<h) : [(0, 8), (4, 8), (2, 4), (1, 2)].flatMap { Array(stride(from: $0.0, to: h, by: $0.1)) }   // verschachtelt gespeichert
    for (i, y) in zeilen.enumerated() { for x in 0..<w { let c = Int(aus[i * w + x]) * 3; if c + 2 < pal.count { z.px[y * w + x] = Unreal.farbe(Int(pal[c]) - 3, Int(pal[c + 1]) - 3, Int(pal[c + 2]) - 3) } } }
    return z
}
