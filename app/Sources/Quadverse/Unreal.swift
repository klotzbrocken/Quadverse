import Foundation
import simd

/// Ein Unreal-Paket (.u, .utx, .uax, .unr), Version 60 bis 69: Namen, Importe, Exporte und die Objekte, die Quadverse braucht.
/// Gelesen wird über geprüfte Zugriffe: Außerhalb der Datei kommt 0, nie ein Absturz.
final class UPaket {
    struct Export { let klasse: Int, gruppe: Int, name: String, flags: Int, laenge: Int, ort: Int }
    enum Wert { case zahl(Int), komma(Float), ja(Bool), objekt(Int), name(String), text(String), vektor(V3), dreh(SIMD3<Int>), bytes(Int, Int) }
    let datei: URL, version: Int
    private let d: NSData, p: UnsafeRawBufferPointer
    private(set) var namen: [String] = [], importe: [(klasse: String, gruppe: Int, name: String)] = [], exporte: [Export] = []

    init(_ u: URL) throws {
        datei = u; d = try NSData(contentsOf: u, options: .mappedIfSafe); p = UnsafeRawBufferPointer(start: d.bytes, count: d.length)   // `d` hält den Speicher, solange das Paket lebt
        version = p.count > 6 ? Int(p[4]) | Int(p[5]) << 8 : 0
        guard u32(0) == 0x9E2A83C1, (60...69).contains(version) else { throw kaputt }
        var o = i32(16); for _ in 0..<min(max(0, i32(12)), p.count) {
            if version >= 64 { let l = ci(&o); namen.append(String(decoding: bytes(o, max(0, l - 1)), as: UTF8.self)); o += l + 4 }
            else { var s = Bytes(); while o < p.count, b(o) != 0 { s.append(UInt8(b(o))); o += 1 }; namen.append(String(decoding: s, as: UTF8.self)); o += 5 }
        }
        o = i32(32); for _ in 0..<min(max(0, i32(28)), p.count) { _ = ci(&o); let k = nam(ci(&o)), g = i32(o); o += 4; importe.append((k, g, nam(ci(&o)))) }
        o = i32(24); for _ in 0..<min(max(0, i32(20)), p.count) {
            let k = ci(&o); _ = ci(&o); let g = i32(o); o += 4; let n = nam(ci(&o)), f = u32(o); o += 4; let l = ci(&o)
            exporte.append(Export(klasse: k, gruppe: g, name: n, flags: f, laenge: l, ort: l > 0 ? ci(&o) : 0))
        }
    }
    var kaputt: ImportFehler { ImportFehler(text: "\(datei.lastPathComponent) is not a readable Unreal Tournament file.") }

    func b(_ o: Int) -> Int { o >= 0 && o < p.count ? Int(p[o]) : 0 }
    func u16(_ o: Int) -> Int { b(o) | b(o + 1) << 8 }
    func u32(_ o: Int) -> Int { u16(o) | u16(o + 2) << 16 }
    func i32(_ o: Int) -> Int { Int(Int32(truncatingIfNeeded: u32(o))) }
    func f32(_ o: Int) -> Float { Float(bitPattern: UInt32(u32(o))) }
    func vek(_ o: Int) -> V3 { V3(f32(o), f32(o + 4), f32(o + 8)) }
    func bytes(_ o: Int, _ n: Int) -> Bytes { o >= 0 && n >= 0 && o + n <= p.count ? Bytes(p[o..<(o + n)]) : [] }
    /// Kompakte Zahl: 6, dann je 7 Bit.
    func ci(_ o: inout Int) -> Int {
        let a = b(o); o += 1; var v = a & 63, s = 6
        if a & 64 != 0 { while s < 34 { let c = b(o); o += 1; v |= (c & 127) << s; s += 7; if c & 128 == 0 { break } } }
        return a & 128 != 0 ? -v : v
    }
    func anzahl(_ o: inout Int) throws -> Int { let n = ci(&o); guard n >= 0, n <= p.count else { throw kaputt }; return n }
    func nam(_ i: Int) -> String { namen.indices.contains(i) ? namen[i] : "None" }

    func name(_ i: Int) -> String { i > 0 && i <= exporte.count ? exporte[i - 1].name : i < 0 && -i <= importe.count ? importe[-i - 1].name : "" }
    func klasse(_ e: Export) -> String { e.klasse == 0 ? "Class" : name(e.klasse) }
    /// „Paket.Gruppe.Name“
    func voll(_ i: Int) -> String {
        var n: [String] = [], k = i
        while k != 0, n.count < 20 { n.append(name(k)); k = k > 0 ? (k <= exporte.count ? exporte[k - 1].gruppe : 0) : (-k <= importe.count ? importe[-k - 1].gruppe : 0) }
        return n.reversed().joined(separator: ".")
    }
    func export(_ n: String, _ k: String) -> Export? { exporte.first { $0.name.caseInsensitiveCompare(n) == .orderedSame && klasse($0).hasSuffix(k) } }

    /// Eigenschaften eines Objekts und die Stelle dahinter.
    func werte(_ e: Export) -> ([String: [Int: Wert]], Int) {
        var o = e.ort, w: [String: [Int: Wert]] = [:]
        if e.flags & 0x0200_0000 != 0, ci(&o) != 0 { _ = ci(&o); o += 12; _ = ci(&o) }   // Zustand laufender Skripte
        while o < p.count {
            let n = nam(ci(&o)); if n == "None" { break }
            let i = b(o); o += 1; let art = i & 15, g = i >> 4 & 7; var st = "", feld = 0
            if art == 10 { st = nam(ci(&o)) }
            var l = [1, 2, 4, 12, 16, 0, 0, 0][g]
            if g == 5 { l = b(o); o += 1 } else if g == 6 { l = u16(o); o += 2 } else if g == 7 { l = u32(o); o += 4 }
            if i & 128 != 0, art != 3 {
                let a = b(o); o += 1
                if a & 128 == 0 { feld = a } else if a & 64 == 0 { feld = (a & 127) << 8 | b(o); o += 1 } else { feld = (a & 63) << 24 | b(o) << 16 | b(o + 1) << 8 | b(o + 2); o += 3 }
            }
            var q = o; let v: Wert
            switch art {
            case 1: v = .zahl(b(o)); case 2: v = .zahl(i32(o)); case 3: v = .ja(i & 128 != 0); case 4: v = .komma(f32(o)); case 5: v = .objekt(ci(&q)); case 6: v = .name(nam(ci(&q)))
            case 10 where st == "Vector": v = .vektor(vek(o)); case 10 where st == "Rotator": v = .dreh(SIMD3(i32(o), i32(o + 4), i32(o + 8)))
            case 13: _ = ci(&q); v = .text(String(decoding: bytes(q, max(0, o + l - q - 1)), as: UTF8.self))
            default: v = .bytes(o, l)
            }
            w[n, default: [:]][feld] = v; o += l
        }
        return (w, o)
    }
}
extension [String: [Int: UPaket.Wert]] {
    func zahl(_ n: String, _ i: Int = 0) -> Int? { if case .zahl(let v)? = self[n]?[i] { v } else { nil } }
    func komma(_ n: String) -> Float? { if case .komma(let v)? = self[n]?[0] { v } else { nil } }
    func ja(_ n: String) -> Bool { if case .ja(let v)? = self[n]?[0] { v } else { false } }
    func objekt(_ n: String) -> Int? { if case .objekt(let v)? = self[n]?[0] { v } else { nil } }
    func name(_ n: String) -> String? { switch self[n]?[0] { case .name(let v)?, .text(let v)?: v; default: nil } }
    func vektor(_ n: String, _ i: Int = 0) -> V3? { if case .vektor(let v)? = self[n]?[i] { v } else { nil } }
    func dreh(_ n: String) -> SIMD3<Int>? { if case .dreh(let v)? = self[n]?[0] { v } else { nil } }
}

/// Alle Pakete einer Installation. Die Mac-Fassung trennt Programm und Spieldaten, deshalb kommen die Klassen notfalls aus der App.
final class Unreal {
    private var orte: [String: URL] = [:], offen: [String: UPaket] = [:]
    /// Alle Bilder kommen in eine gemeinsame Palette mit 32.768 Farben, dann passen sie in dieselben Wege wie die der anderen Spiele.
    static let palette: Bytes = (0..<32768).flatMap { c in [c >> 10, c >> 5 & 31, c & 31].map { UInt8($0 << 3 | $0 >> 2) } }
    static func farbe(_ r: Int, _ g: Int, _ b: Int) -> Int16 { Int16(min(31, (r + 4) >> 3) << 10 | min(31, (g + 4) >> 3) << 5 | min(31, (b + 4) >> 3)) }

    init(_ ordner: URL) {
        let app = URL(filePath: "/Applications/UnrealTournament.app/Contents/MacOS")
        for (w, teile) in [(app, ["System", "Textures"]), (ordner, ["System", "Textures", "Sounds", "Maps"])] { for t in teile {   // Dateien im gewählten Ordner gehen vor
            for u in (try? FileManager.default.contentsOfDirectory(at: w.appending(path: t), includingPropertiesForKeys: nil)) ?? [] where ["u", "utx", "uax", "unr"].contains(u.pathExtension.lowercased()) { orte[u.deletingPathExtension().lastPathComponent.lowercased()] = u }
        } }
    }
    func hat(_ n: String) -> Bool { orte[n.lowercased()] != nil }
    func paket(_ n: String) throws -> UPaket {
        if let p = offen[n.lowercased()] { return p }
        guard let u = orte[n.lowercased()] else { throw ImportFehler(text: "Unreal Tournament: \(n) is missing.") }
        let p = try UPaket(u); offen[n.lowercased()] = p; return p
    }

    // MARK: Bilder

    private func offenes(_ n: String) throws -> (UPaket, UPaket.Export) {
        let t = n.split(separator: ".").map(String.init); let p = try paket(t.first ?? "")
        guard let e = p.export(t.last!, "Texture") else { throw ImportFehler(text: "Unreal Tournament: texture \(n) is missing.") }; return (p, e)
    }
    /// „Paket.Name“. Nimmt die größte Stufe bis `bis` Bildpunkte; die Maße in der Welt stehen im Bild.
    func bild(_ n: String, bis: Int = 256, maske: Bool = false) throws -> Bild { let (p, e) = try offenes(n); return try bild(p, e, bis, maske) }
    func bild(_ p: UPaket, _ i: Int, bis: Int = 256, maske: Bool = false) throws -> Bild { i > 0 && i <= p.exporte.count ? try bild(p, p.exporte[i - 1], bis, maske) : try bild(p.voll(i), bis: bis, maske: maske) }
    private func bild(_ p: UPaket, _ e: UPaket.Export, _ bis: Int, _ maske: Bool, _ tiefe: Int = 0) throws -> Bild {
        let (w, start) = p.werte(e); var o = start
        if let q = w.objekt("SourceTexture"), q != 0, tiefe < 4 {   // Wellen und Laufschrift rechnen auf einem ruhenden Bild
            if q > 0, q <= p.exporte.count { return try bild(p, p.exporte[q - 1], bis, maske, tiefe + 1) }; let (p2, e2) = try offenes(p.voll(q)); return try bild(p2, e2, bis, maske, tiefe + 1)
        }
        var b = 0, h = 0, ort = 0, laenge = 0
        for _ in 0..<(try p.anzahl(&o)) { if p.version >= 63 { o += 4 }; laenge = p.ci(&o); ort = o; o += laenge; b = p.i32(o); h = p.i32(o + 4); o += 10; if max(b, h) <= bis { break } }
        let dxt = w.zahl("Format") == 3; guard b > 0, h > 0, b <= 4096, h <= 4096, laenge >= (dxt ? max(8, b * h / 2) : b * h) else { throw ImportFehler(text: "Unreal Tournament: texture \(e.name) cannot be read.") }
        var z = Bild(b, h); let mass = w.komma("DrawScale") ?? 1; z.weltW = Float(w.zahl("USize") ?? b) * mass; z.weltH = Float(w.zahl("VSize") ?? h) * mass
        if dxt {
            for by in 0..<((h + 3) / 4) { for bx in 0..<((b + 3) / 4) {
                let q = ort + (by * ((b + 3) / 4) + bx) * 8, c0 = p.u16(q), c1 = p.u16(q + 2), bits = p.u32(q + 4)
                func rgb(_ c: Int) -> SIMD3<Int> { SIMD3((c >> 11) * 255 / 31, (c >> 5 & 63) * 255 / 63, (c & 31) * 255 / 31) }
                let a = rgb(c0), e = rgb(c1), voll = c0 > c1, f = [a, e, voll ? (a &* 2 &+ e) / 3 : (a &+ e) / 2, voll ? (a &+ e &* 2) / 3 : .zero].map { Self.farbe($0.x, $0.y, $0.z) }
                for k in 0..<16 { let x = bx * 4 + k % 4, y = by * 4 + k / 4, i = bits >> (2 * k) & 3; if x < b, y < h { z.px[y * b + x] = !voll && i == 3 ? -1 : f[i] } }
            } }
        } else {
            guard let pi = w.objekt("Palette") else { throw ImportFehler(text: "Unreal Tournament: texture \(e.name) has no colors.") }
            let (pp, pe) = pi > 0 && pi <= p.exporte.count ? (p, p.exporte[pi - 1]) : try { let t = p.voll(pi).split(separator: ".").map(String.init); let q = try paket(t.first ?? ""); guard let x = q.export(t.last ?? "", "Palette") else { throw p.kaputt }; return (q, x) }()
            var q = pp.werte(pe).1; let n = min(256, try pp.anzahl(&q)), f = (0..<n).map { Self.farbe(pp.b(q + 4*$0), pp.b(q + 4*$0 + 1), pp.b(q + 4*$0 + 2)) }
            for i in 0..<(b * h) { let c = p.b(ort + i); z.px[i] = c == 0 && maske || c >= n ? -1 : f[c] }
        }
        return z
    }

    // MARK: Klang

    func klang(_ n: String) throws -> ([Float], Int) {
        let t = n.split(separator: ".").map(String.init), p = try paket(t[0]); guard let e = p.export(t.last!, "Sound") else { throw ImportFehler(text: "Unreal Tournament: sound \(n) is missing.") }
        var o = p.werte(e).1; _ = p.ci(&o); if p.version >= 63 { o += 4 }; let l = p.ci(&o); return try leseWav(p.bytes(o, l))
    }

    // MARK: Modelle

    struct Netz { var folgen: [String: (start: Int, zahl: Int)], texturen: [String], stoffe: [Int], ecken: [(punkt: Int, st: (Float, Float))], dreiecke: [(Int, Int, Int, stoff: Int)], punkte: (Int) -> [V3], bilder: Int, hand: (Int, Int, Int)? }   // hand: Dreieck, an dem die Waffe hängt
    /// LodMesh in Unreal-Einheiten, Blick nach +x, y nach links wie in Quake.
    func netz(_ n: String) throws -> Netz {
        let t = n.split(separator: ".").map(String.init), p = try paket(t[0]); guard let e = p.export(t[1], "LodMesh") else { throw ImportFehler(text: "Unreal Tournament: model \(n) is missing.") }
        var o = p.werte(e).1 + 25 + 16
        func liste(_ g: Int, faul: Bool = false) throws -> (Int, Int) { if faul, p.version > 61 { o += 4 }; let n = try p.anzahl(&o), s = o; o += n * g; return (s, n) }
        let v = try liste(4, faul: true); _ = try liste(20, faul: true)
        var folgen: [String: (start: Int, zahl: Int)] = [:]
        for _ in 0..<(try p.anzahl(&o)) { let n = p.nam(p.ci(&o)); _ = p.ci(&o); folgen[n.lowercased()] = (p.i32(o), p.i32(o + 4)); o += 8; for _ in 0..<(try p.anzahl(&o)) { o += 4; _ = p.ci(&o) }; o += 4 }
        _ = try liste(8, faul: true); o += 25 + 16; _ = try liste(4, faul: true)
        let tex = (0..<(try p.anzahl(&o))).map { _ in let i = p.ci(&o); return i > 0 ? t[0] + "." + p.voll(i) : p.voll(i) }
        _ = try liste(25); _ = try liste(16)
        let je = p.i32(o), bilder = p.i32(o + 4), mass = p.vek(o + 16), mitte = p.vek(o + 28), dreh = SIMD3(p.i32(o + 40), p.i32(o + 44), p.i32(o + 48)); o += 60
        if p.version == 65 { o += 4 } else if p.version > 65 { _ = try liste(4) }
        _ = try liste(2); _ = try liste(2); let fl = try liste(8); _ = try liste(2); let ec = try liste(4), st = try liste(8), so = try liste(8)
        let sonder = p.i32(o + 4); o += 8 + 24; let neu = try liste(2), alt = p.i32(o)
        guard je > 0, bilder > 0, je * bilder <= v.1 || neu.1 > 0 else { throw p.kaputt }
        // Drehung der Vorlage: erst Neigung und Rollen, dann Gier
        func grad(_ r: Int) -> Float { Float(r) * .pi / 32768 }
        let q = simd_quatf(angle: grad(dreh.y), axis: V3(0, 0, 1)) * simd_quatf(angle: -grad(dreh.x), axis: V3(0, 1, 0)) * simd_quatf(angle: -grad(dreh.z), axis: V3(1, 0, 0))
        let proBild = neu.1 > 0 ? alt : je
        func punkte(_ f: Int) -> [V3] { (0..<je).map { i in
            let k = neu.1 > 0 ? p.u16(neu.0 + 2 * min(i, neu.1 - 1)) : i, w = p.i32(v.0 + 4 * (f * proBild + k))
            let r = V3(Float((w << 53) >> 53), Float((w << 42) >> 53), Float((w << 32) >> 54)), a = q.act((r - mitte) * mass); return V3(a.x, -a.y, a.z)
        } }
        return Netz(folgen: folgen, texturen: tex, stoffe: (0..<st.1).map { p.i32(st.0 + 8*$0 + 4) }, ecken: (0..<ec.1).map { (sonder + p.u16(ec.0 + 4*$0), ((Float(p.b(ec.0 + 4*$0 + 2)) + 0.5) / 256, (Float(p.b(ec.0 + 4*$0 + 3)) + 0.5) / 256)) },
                    dreiecke: (0..<fl.1).map { (p.u16(fl.0 + 8*$0), p.u16(fl.0 + 8*$0 + 2), p.u16(fl.0 + 8*$0 + 4), p.u16(fl.0 + 8*$0 + 6)) }, punkte: punkte, bilder: bilder, hand: so.1 > 0 ? (p.u16(so.0), p.u16(so.0 + 2), p.u16(so.0 + 4)) : nil)
    }
    /// Bildnummern der Folgen. Jede Folge bekommt `zahl` Bilder, egal wie viele das Original hat.
    func stellungen(_ m: Netz, _ folgen: [(String, Int)]) throws -> [Int] {
        try folgen.flatMap { name, zahl in
            guard let g = name == "" ? (0, 1) : m.folgen[name.lowercased()] else { throw ImportFehler(text: "Unreal Tournament: a model has no animation \(name).") }
            return (0..<zahl).map { min(m.bilder - 1, g.0 + (zahl > 1 ? $0 * max(1, g.1) / zahl : 0)) }
        }
    }
    /// Baut das Modell, `punkte` liefert je Bild die fertigen Orte.
    func modell(_ m: Netz, _ punkte: [[V3]], shader: (Int) -> String?) -> Modell {
        var f: [Int: Modell.Flaeche] = [:], neu: [Int: [Int: Int]] = [:], quelle: [Int: [Int]] = [:]
        for d in m.dreiecke { let t = m.stoffe.indices.contains(d.stoff) ? m.stoffe[d.stoff] : 0; guard let s = shader(t), max(d.0, d.1, d.2) < m.ecken.count else { continue }
            if f[t] == nil { f[t] = .init(shader: s); neu[t] = [:]; quelle[t] = [] }
            for e in [d.0, d.2, d.1] {   // gespiegelt, deshalb andersherum
                if neu[t]![e] == nil { neu[t]![e] = quelle[t]!.count; quelle[t]!.append(m.ecken[e].punkt); f[t]!.st.append(m.ecken[e].st) }
                f[t]!.tri.append(neu[t]![e]!)
            }
        }
        for p in punkte { for t in f.keys { f[t]!.bilder.append(quelle[t]!.map { p.indices.contains($0) ? p[$0] : V3() }) } }
        return Modell(flaechen: f.keys.sorted().map { f[$0]! })
    }
    /// Lage der Waffe in der Hand: Das Dreieck der Figur gibt Griff, Lauf und unten vor.
    static func hand(_ p: [V3], _ h: (Int, Int, Int)) -> (V3) -> V3 {
        let a = p[h.0], b = p[h.1], c = p[h.2], x = simd_normalize(b - a), y = simd_normalize(simd_cross(a - c, x)), z = simd_cross(x, y), o = (a + c) / 2
        return { o + x * $0.x + y * $0.y + z * $0.z }
    }
}
