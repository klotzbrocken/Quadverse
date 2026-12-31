import Foundation
#if canImport(simd)
import simd
#endif

/// Ein Unreal-Paket (.u, .utx, .uax, .unr), Version 60 bis 69 (Unreal, UT99) oder 100 bis 129 (UT2004): Namen, Importe, Exporte und die Objekte, die Quadverse braucht.
/// Gelesen wird über geprüfte Zugriffe: Außerhalb der Datei kommt 0, nie ein Absturz.
final class UPaket {
    struct Export { let klasse: Int, gruppe: Int, name: String, flags: Int, laenge: Int, ort: Int }
    enum Wert { case zahl(Int), komma(Float), ja(Bool), objekt(Int), name(String), text(String), vektor(V3), dreh(SIMD3<Int>), bytes(Int, Int) }
    let datei: URL, version: Int
    private let d: NSData, p: UnsafeRawBufferPointer
    private(set) var namen: [String] = [], importe: [(klasse: String, gruppe: Int, name: String)] = [], exporte: [Export] = []

    init(_ u: URL) throws {
        datei = u; d = try Quadverse.datei(u); p = UnsafeRawBufferPointer(start: d.bytes, count: d.length)   // `d` hält den Speicher, solange das Paket lebt
        version = p.count > 6 ? Int(p[4]) | Int(p[5]) << 8 : 0
        guard UInt32(truncatingIfNeeded: u32(0)) == 0x9E2A83C1, (60...69).contains(version) || (90...129).contains(version) else { throw kaputt }
        var o = i32(16); for _ in 0..<min(max(0, i32(12)), p.count) {
            if version >= 64 { let l = ci(&o); namen.append(String(decoding: bytes(o, max(0, l - 1)), as: UTF8.self)); o += l + 4 }
            else { var s = Bytes(); while o < p.count, b(o) != 0 { s.append(UInt8(b(o))); o += 1 }; namen.append(String(decoding: s, as: UTF8.self)); o += 5 }
        }
        o = i32(32); for _ in 0..<min(max(0, i32(28)), p.count) { _ = ci(&o); let k = nam(ci(&o)), g = i32(o); o += 4; importe.append((k, g, nam(ci(&o)))) }
        o = i32(24); for _ in 0..<min(max(0, i32(20)), p.count) {
            let k = ci(&o); _ = ci(&o); let g = i32(o); o += 4; let n = nam(ci(&o)), f = u32(o); o += 4; if version < 90, f & 0x100 != 0 { o += 4 }; let l = ci(&o)   // Die UnrealShare.u der neueren Ausgabe hat an dieser Stelle bei einem Eintrag vier Bytes mehr
            exporte.append(Export(klasse: k, gruppe: g, name: n, flags: f, laenge: l, ort: l > 0 ? ci(&o) : 0))
        }
    }
    var kaputt: ImportFehler { ImportFehler(text: "\(datei.lastPathComponent) is not a readable Unreal Tournament file.") }

    func b(_ o: Int) -> Int { o >= 0 && o < p.count ? Int(p[o]) : 0 }
    func u16(_ o: Int) -> Int { b(o) | b(o + 1) << 8 }
    func u32(_ o: Int) -> Int { u16(o) | u16(o + 2) << 16 }
    func i32(_ o: Int) -> Int { Int(Int32(truncatingIfNeeded: u32(o))) }
    func f32(_ o: Int) -> Float { Float(bitPattern: UInt32(truncatingIfNeeded: u32(o))) }
    func vek(_ o: Int) -> V3 { V3(f32(o), f32(o + 4), f32(o + 8)) }
    func bytes(_ o: Int, _ n: Int) -> Bytes { o >= 0 && n >= 0 && o + n <= p.count ? Bytes(p[o..<(o + n)]) : [] }
    /// Kompakte Zahl: 6, dann je 7 Bit.
    func ci(_ o: inout Int) -> Int {
        let a = b(o); o += 1; var v = a & 63, s = 6
        if a & 64 != 0 { while s < 34 { let c = b(o); o += 1; v |= (c & 127) << s; s += 7; if c & 128 == 0 { break } } }
        return a & 128 != 0 ? 0 &- v : v   // in Grendelkeep steht −2³¹, dessen Gegenzahl passt bei 32 Bit nicht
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
        var o = e.ort; if e.flags & 0x0200_0000 != 0, ci(&o) != 0 { _ = ci(&o); o += 12; _ = ci(&o) }   // Zustand laufender Skripte
        return werte(ab: o)
    }
    func werte(ab start: Int) -> ([String: [Int: Wert]], Int) {
        var o = start, w: [String: [Int: Wert]] = [:]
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
            case 7: v = .text(String(decoding: bytes(o, max(0, l - 1)), as: UTF8.self))   // Text in den ersten Fassungen, endet mit 0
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
    func dreh(_ n: String, _ i: Int = 0) -> SIMD3<Int>? { if case .dreh(let v)? = self[n]?[i] { v } else { nil } }
}

/// Alle Pakete einer Installation. Die Mac-Fassung trennt Programm und Spieldaten, deshalb kommen die Klassen notfalls aus der App.
final class Unreal {
    private var orte: [String: URL] = [:], stuecke: [String: URL] = [:], offen: [String: UPaket] = [:]
    /// Alle Bilder kommen in eine gemeinsame Palette mit 32.768 Farben, dann passen sie in dieselben Wege wie die der anderen Spiele.
    static let palette: Bytes = (0..<32768).flatMap { c in [c >> 10, c >> 5 & 31, c & 31].map { UInt8($0 << 3 | $0 >> 2) } }
    static func farbe(_ r: Int, _ g: Int, _ b: Int) -> Int16 { Int16(min(31, (r + 4) >> 3) << 10 | min(31, (g + 4) >> 3) << 5 | min(31, (b + 4) >> 3)) }

    init(_ ordner: URL, ut4: Bool = false, erstes: Bool = false, dx: Bool = false) {   // erstes: das Unreal von 1998, dx: Deus Ex
        #if os(WASI)
        let app = ordner
        #else
        let app = dx ? ordner : URL(filePath: erstes ? "/Applications/Unreal.app/Contents/Resources" : ut4 ? "/Applications/UT2004.app/Contents/Resources" : "/Applications/UnrealTournament.app/Contents/MacOS")
        #endif
        for (w, teile) in [(app, ["System", "Textures"]), (ordner, ["System", "Textures", "Sounds", "Maps", "Animations", "StaticMeshes"])] { for t in teile {   // Dateien im gewählten Ordner gehen vor
            for u in (try? FileManager.default.contentsOfDirectory(at: w.appending(path: t), includingPropertiesForKeys: nil)) ?? [] where ["u", "utx", "uax", "unr", "ut2", "ukx", "usx", "dx"].contains(u.pathExtension.lowercased()) { orte[u.deletingPathExtension().lastPathComponent.lowercased()] = u }
        } }
        for w in [app, ordner] { for u in (try? FileManager.default.contentsOfDirectory(at: w.appending(path: "Music"), includingPropertiesForKeys: nil)) ?? [] where u.pathExtension.lowercased() == (ut4 ? "ogg" : "umx") { stuecke[u.deletingPathExtension().lastPathComponent.lowercased()] = u } }
    }
    func hat(_ n: String) -> Bool { orte[n.lowercased()] != nil }
    func musik(_ n: String) -> URL? {   // CTF-Geothermal nennt „KR-SniperTime“, die Datei heißt „KR-Sniper-Time“
        func glatt(_ n: String) -> String { n.lowercased().replacingOccurrences(of: "-", with: "") }
        return stuecke[n.lowercased()] ?? stuecke.first { glatt($0.key) == glatt(n) }?.value
    }
    func paket(_ n: String) throws -> UPaket {
        if let p = offen[n.lowercased()] { return p }
        guard let u = orte[n.lowercased()] else { throw ImportFehler(text: "Unreal Tournament: \(n) is missing.") }
        let p = try UPaket(u); offen[n.lowercased()] = p; return p
    }

    /// Gibt die geöffneten Pakete frei, `paket` liest sie bei Bedarf neu.
    func vergiss() { offen = [:] }

    // MARK: Bilder

    private func offenes(_ n: String) throws -> (UPaket, UPaket.Export) {
        let t = n.split(separator: ".").map(String.init); let p = try paket(t.first ?? ""); if p.version >= 90 { let r = try textur(n); return (r.p, r.e) }
        guard let e = p.export(t.last!, "Texture") else { throw ImportFehler(text: "Unreal Tournament: texture \(n) is missing.") }; return (p, e)
    }
    /// „Paket.Name“. Nimmt die größte Stufe bis `bis` Bildpunkte; die Maße in der Welt stehen im Bild.
    func bild(_ n: String, bis: Int = 256, maske: Bool = false, weich: Bool = false) throws -> Bild { let (p, e) = try offenes(n); return try bild(p, e, bis, maske, weich: weich) }
    func bild(_ p: UPaket, _ i: Int, bis: Int = 256, maske: Bool = false) throws -> Bild {
        if p.version >= 90 { guard let r = textur(p, i) else { throw ImportFehler(text: "Unreal Tournament 2004: texture \(p.voll(i)) is missing.") }; return try bild(r.p, r.e, bis, maske && r.durch) }
        return try i > 0 && i <= p.exporte.count ? try bild(p, p.exporte[i - 1], bis, maske) : try bild(p.voll(i), bis: bis, maske: maske) }
    /// Feine Struktur, die das Spiel aus der Nähe über eine Textur legt. `mal`: Wiederholungen je Textur (UT2004), 0 = nach der eigenen Größe (UT99).
    func detail(_ n: String) throws -> (name: String, mal: Float)? {
        let (p, e) = try offenes(n), w = p.werte(e).0; guard let i = w.objekt("DetailTexture") ?? w.objekt("Detail"), i != 0 else { return nil }
        return ((i > 0 ? p.datei.deletingPathExtension().lastPathComponent + "." : "") + p.voll(i), p.version >= 90 ? w.komma("DetailScale") ?? 8 : 0)
    }
    /// Druckbare Zeichen einer Schrift. Jede Seite ist ein Bild mit einer Liste der Ausschnitte.
    func schrift(_ n: String) throws -> [(Int, Bild)] {
        let t = n.split(separator: ".").map(String.init), p = try paket(t[0]); guard let e = p.export(t[1], "Font") else { throw ImportFehler(text: "Unreal Tournament: font \(n) is missing.") }
        var o = p.werte(e).1, z: [(Int, Bild)] = [], c = 0
        func zeichen(_ s: Bild, _ o: Int) {
            let (x, y, w, h) = (p.i32(o), p.i32(o + 4), p.i32(o + 8), p.i32(o + 12)); c += 1
            guard 33..<127 ~= c - 1, w > 0, h > 0, x >= 0, y >= 0, x + w <= s.w, y + h <= s.h else { return }
            let i = (0..<w * h).map { (y + $0 / w) * s.w + x + $0 % w }; var b = Bild(w, h); b.px = i.map { s.px[$0] }; if !s.deck.isEmpty { b.deck = i.map { s.deck[$0] } }; z.append((c - 1, b))
        }
        if p.version >= 90 {   // erst alle Zeichen mit ihrer Seite, dann die Seiten
            let n = try p.anzahl(&o), start = o; o += 17 * n
            let seiten = try (0..<(try p.anzahl(&o))).map { _ -> Bild in let i = p.ci(&o); return i > 0 && i <= p.exporte.count ? try bild(p, p.exporte[i - 1], 4096, false, weich: true) : try bild(p, i, bis: 4096) }
            for i in 0..<n where p.b(start + 17*i + 16) < seiten.count { zeichen(seiten[p.b(start + 17*i + 16)], start + 17*i) }
            return z
        }
        for _ in 0..<(try p.anzahl(&o)) {
            let s = try bild(p, p.ci(&o), bis: 4096)
            for _ in 0..<(try p.anzahl(&o)) { zeichen(s, o); o += 16 }
        }
        return z
    }
    private func bild(_ p: UPaket, _ e: UPaket.Export, _ bis: Int, _ maske: Bool, _ tiefe: Int = 0, weich: Bool = false) throws -> Bild {
        let (w, start) = p.werte(e); var o = start
        if let q = w.objekt("SourceTexture"), q != 0, tiefe < 4 {   // Wellen und Laufschrift rechnen auf einem ruhenden Bild
            if q > 0, q <= p.exporte.count { return try bild(p, p.exporte[q - 1], bis, maske, tiefe + 1) }; let (p2, e2) = try offenes(p.voll(q)); return try bild(p2, e2, bis, maske, tiefe + 1)
        }
        var b = 0, h = 0, ort = 0, laenge = 0
        for _ in 0..<(try p.anzahl(&o)) { if p.version >= 63 { o += 4 }; laenge = p.ci(&o); ort = o; o += laenge; b = p.i32(o); h = p.i32(o + 4); o += 10; if max(b, h) <= bis && laenge > 0 { break } }   // manche Stufen sind leer
        // 3: DXT1, 5: RGBA, 7 und 8: DXT3 und DXT5 mit Deckkraft vor den Farben. `weich` behält sie, `maske` schneidet bei der Hälfte.
        let art = w.zahl("Format") ?? 0, dxt = [3, 7, 8].contains(art), neu = p.version >= 90, vorweg = art > 3 ? 8 : 0
        if laenge == 0, b > 0, h > 0, b * h <= 1 << 16, art == 0, let pi = w.objekt("Palette"), pi > 0, pi <= p.exporte.count {   // GreatFire.AncPurp hat kein Bild, nur seine Farben: die mittlere
            var q = p.werte(p.exporte[pi - 1]).1; let n = max(1, min(256, try p.anzahl(&q))), m = (0..<3).map { k in (0..<n).reduce(0) { $0 + p.b(q + 4*$1 + k) } / n }; var z = Bild(b, h); z.px = z.px.map { _ in Self.farbe(m[0], m[1], m[2]) }; return z
        }
        guard b > 0, h > 0, b <= 4096, h <= 4096, laenge >= (dxt ? (b + 3) / 4 * ((h + 3) / 4) * (8 + vorweg) : art == 5 ? b * h * 4 : b * h) else { throw ImportFehler(text: "Unreal Tournament: texture \(e.name) cannot be read.") }
        var z = Bild(b, h); if weich { z.deck = Bytes(repeating: 255, count: b * h) }; let mass = w.komma("DrawScale") ?? 1; z.weltW = Float(w.zahl("USize") ?? b) * mass; z.weltH = Float(w.zahl("VSize") ?? h) * mass
        if dxt { bloecke(p, ort, art, maske, weich, neu, &z)
        } else if art == 5 {
            for i in 0..<(b * h) { let q = ort + 4*i, a = p.b(q + 3); z.px[i] = maske && !weich && a < 128 ? -1 : Self.farbe(p.b(q + 2), p.b(q + 1), p.b(q)); if weich { z.deck[i] = UInt8(a) } }
        } else {
            guard let pi = w.objekt("Palette") else { throw ImportFehler(text: "Unreal Tournament: texture \(e.name) has no colors.") }
            let (pp, pe) = pi > 0 && pi <= p.exporte.count ? (p, p.exporte[pi - 1]) : try { let t = p.voll(pi).split(separator: ".").map(String.init); let q = try paket(t.first ?? ""); guard let x = q.export(t.last ?? "", "Palette") else { throw p.kaputt }; return (q, x) }()
            var q = pp.werte(pe).1; let n = min(256, try pp.anzahl(&q)), f = (0..<n).map { Self.farbe(pp.b(q + 4*$0), pp.b(q + 4*$0 + 1), pp.b(q + 4*$0 + 2)) }
            for i in 0..<(b * h) { let c = p.b(ort + i); z.px[i] = c == 0 && maske || c >= n ? -1 : f[c] }
        }
        return z
    }

    /// Feuer hat kein Bild in der Datei, nur Funken und Farben: Das Spiel rechnet es. Hier brennt es kurz vor, dann kommen `bilder` Aufnahmen.
    /// Nachgebaut sind ruhende Funken und die Quelle (Art 13), deren Teilchen treiben und verglühen. Das Abkühlen ist nach Augenmaß gewählt.
    func feuer(_ n: String, bilder: Int) throws -> [Bild] {
        let (p, e) = try offenes(n), (w, start) = p.werte(e); var o = start, wurf: Int64 = 1
        for _ in 0..<(try p.anzahl(&o)) { o += 4; o += p.ci(&o); o += 10 }
        let zahl = try p.anzahl(&o), funken = o, b = w.zahl("USize") ?? 0, h = w.zahl("VSize") ?? 0
        guard b > 0, h > 0, b * h <= 1 << 16, zahl <= 1024, let pi = w.objekt("Palette"), pi > 0, pi <= p.exporte.count else { throw ImportFehler(text: "Unreal Tournament: texture \(e.name) cannot be read.") }
        var q = p.werte(p.exporte[pi - 1]).1; let farben = try p.anzahl(&q); guard farben == 256 else { throw p.kaputt }
        let kalt = Float(255 - (w.zahl("RenderHeat") ?? 255)) / 16; var glut = [Float](repeating: 0, count: b * h), teile: [(x: Float, y: Float, dx: Float, dy: Float, heiss: Int, ab: Int)] = [], fertig: [Bild] = []
        for lauf in 1...(80 + 4 * bilder) {
            for i in 0..<zahl {
                let s = (0..<8).map { p.b(funken + 8 * i + $0) }; guard s[2] < b, s[3] < h else { continue }
                if s[0] != 13 { glut[s[3] * b + s[2]] = Float(s[1]); continue }
                wurf = wurf * 16807 % 2147483647   // immer dieselbe Folge, damit jeder Import gleich ist. Int64, weil Int unter Windows (wasm32) nur 32 Bit hat
                if Int(wurf >> 8 & 255) < s[1] { teile.append((Float(s[2]), Float(s[3]), Float(s[4] - 128) / 128, Float(s[5] - 128) / 128, s[6], max(1, s[7]))) }
            }
            for i in teile.indices {
                glut[(Int(teile[i].y) + h) % h * b + (Int(teile[i].x) + b) % b] = Float(teile[i].heiss)
                teile[i].x += teile[i].dx; teile[i].y += teile[i].dy; teile[i].heiss -= teile[i].ab
            }
            teile.removeAll { $0.heiss <= 0 }
            let alt = glut
            for y in 0..<h { let u = (y + 1) % h * b, uu = (y + 2) % h * b; for x in 0..<b { glut[y * b + x] = max(0, (alt[u + (x + b - 1) % b] + alt[u + x] + alt[u + (x + 1) % b] + alt[uu + x]) / 4 - kalt) } }
            if lauf > 80, lauf % 4 == 0 { var z = Bild(b, h); z.px = glut.map { let f = q + 4 * min(255, Int($0)); return Self.farbe(p.b(f), p.b(f + 1), p.b(f + 2)) }; fertig.append(z) }
        }
        return fertig
    }

    /// Eine Lichtseite aus einer Map von UT2004: DXT1 (3), DXT3 (7) oder DXT5 (8) ohne eigenen Eintrag im Paket
    func dxt(_ p: UPaket, _ ort: Int, _ w: Int, _ h: Int, _ art: Int, _ laenge: Int) throws -> Bild {
        guard [3, 7, 8].contains(art), laenge >= (w + 3) / 4 * ((h + 3) / 4) * (art > 3 ? 16 : 8) else { throw p.kaputt }; var z = Bild(w, h); bloecke(p, ort, art, false, false, true, &z); return z
    }
    private func bloecke(_ p: UPaket, _ ort: Int, _ art: Int, _ maske: Bool, _ weich: Bool, _ neu: Bool, _ z: inout Bild) {
        let b = z.w, h = z.h, vorweg = art > 3 ? 8 : 0
        for by in 0..<((h + 3) / 4) { for bx in 0..<((b + 3) / 4) {
            let vor = ort + (by * ((b + 3) / 4) + bx) * (8 + vorweg), q = vor + vorweg, c0 = p.u16(q), c1 = p.u16(q + 2), bits = p.u32(q + 4)
            func rgb(_ c: Int) -> SIMD3<Int> { SIMD3((c >> 11) * 255 / 31, (c >> 5 & 63) * 255 / 63, (c & 31) * 255 / 31) }
            let a = rgb(c0), e = rgb(c1), voll = c0 > c1 || vorweg > 0, f = [a, e, voll ? (a &* 2 &+ e) / 3 : (a &+ e) / 2, voll ? (a &+ e &* 2) / 3 : .zero].map { Self.farbe($0.x, $0.y, $0.z) }
            for k in 0..<16 { let x = bx * 4 + k % 4, y = by * 4 + k / 4, i = bits >> (2 * k) & 3; if x < b, y < h { z.px[y * b + x] = !voll && i == 3 && (maske || !neu) ? -1 : f[i] } }
            if vorweg > 0, maske || weich { let a = Self.deckung(p, vor, art); for k in 0..<16 { let i = (by * 4 + k / 4) * b + bx * 4 + k % 4; if bx * 4 + k % 4 < b, by * 4 + k / 4 < h { if weich { z.deck[i] = a[k] } else if a[k] < 128 { z.px[i] = -1 } } } }
        } }
    }

    /// Deckkraft von 16 Bildpunkten aus DXT3 (je 4 Bit) oder DXT5 (zwei Werte, dazwischen Stufen)
    private static func deckung(_ p: UPaket, _ o: Int, _ art: Int) -> Bytes {
        if art == 7 { return (0..<16).map { UInt8((p.b(o + $0 / 2) >> ($0 % 2 * 4) & 15) * 17) } }
        let a = p.b(o), b = p.b(o + 1), st = [a, b] + (a > b ? (1...6).map { ((7 - $0) * a + $0 * b) / 7 } : (1...4).map { ((5 - $0) * a + $0 * b) / 5 } + [0, 255]), bits = Int64(p.u16(o + 2)) | Int64(p.u16(o + 4)) << 16 | Int64(p.u16(o + 6)) << 32   // Int hat in WebAssembly 32 Bit
        return (0..<16).map { UInt8(st[Int(bits >> (3 * $0) & 7)]) }
    }

    // MARK: Klang

    func klang(_ n: String) throws -> ([Float], Int) {
        let t = n.split(separator: ".").map(String.init), p = try paket(t[0]); guard let e = p.export(t.last!, "Sound") else { throw ImportFehler(text: "Unreal Tournament: sound \(n) is missing.") }
        var o = p.werte(e).1; _ = p.ci(&o); if p.version >= 63 { o += p.version >= 90 ? 8 : 4 }; let l = p.ci(&o); return try leseWav(p.bytes(o, l))
    }

    // MARK: Modelle

    struct Netz { var folgen: [String: (start: Int, zahl: Int)], texturen: [String], stoffe: [Int], ecken: [(punkt: Int, st: (Float, Float))], dreiecke: [(Int, Int, Int, stoff: Int)], punkte: (Int) -> [V3], bilder: Int, hand: (Int, Int, Int)?, flaggen: [Int] = [] }   // hand: Dreieck, an dem die Waffe hängt; flaggen: Zeichenart je Fläche (PolyFlags)
    /// LodMesh in Unreal-Einheiten, Blick nach +x, y nach links wie in Quake.
    func netz(_ n: String) throws -> Netz {
        let t = n.split(separator: ".").map(String.init), p = try paket(t[0])
        if let e = p.export(t.last!, "SkeletalMesh") { return try Skelett(p, e, self).netz().netz }; if let e = p.export(t.last!, "StaticMesh") { return try festesNetz(p, e) }
        guard let e = p.export(t[1], "LodMesh") else { throw ImportFehler(text: "Unreal Tournament: model \(n) is missing.") }
        var o = p.werte(e).1 + 25 + 16
        func liste(_ g: Int, faul: Bool = false) throws -> (Int, Int) { if faul, p.version > 61 { o += 4 }; let n = try p.anzahl(&o), s = o; o += n * g; return (s, n) }
        // Deus Ex speichert jeden Punkt in 8 Bytes statt in 4. Vor der Liste steht, wo sie endet, daraus folgt die Größe
        var kopf = o + 4; let zahl = p.ci(&kopf), gross = p.version > 61 && zahl > 0 && p.i32(o) - kopf == 8 * zahl
        let v = try liste(gross ? 8 : 4, faul: true); _ = try liste(20, faul: true)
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
        let q = Pose.dreh(dreh)
        let proBild = neu.1 > 0 ? alt : je
        func punkte(_ f: Int) -> [V3] { (0..<je).map { i in
            let k = neu.1 > 0 ? p.u16(neu.0 + 2 * min(i, neu.1 - 1)) : i, s = v.0 + (gross ? 8 : 4) * (f * proBild + k), w = Int64(p.i32(s))
            func kurz(_ o: Int) -> Float { Float(Int16(truncatingIfNeeded: p.u16(o))) }
            let r = gross ? V3(kurz(s), kurz(s + 2), kurz(s + 4)) : V3(Float((w << 53) >> 53), Float((w << 42) >> 53), Float((w << 32) >> 54)), a = q.act((r - mitte) * mass); return V3(a.x, -a.y, a.z)
        } }
        return Netz(folgen: folgen, texturen: tex, stoffe: (0..<st.1).map { p.i32(st.0 + 8*$0 + 4) }, ecken: (0..<ec.1).map { (sonder + p.u16(ec.0 + 4*$0), ((Float(p.b(ec.0 + 4*$0 + 2)) + 0.5) / 256, (Float(p.b(ec.0 + 4*$0 + 3)) + 0.5) / 256)) },
                    dreiecke: (0..<fl.1).map { (p.u16(fl.0 + 8*$0), p.u16(fl.0 + 8*$0 + 2), p.u16(fl.0 + 8*$0 + 4), p.u16(fl.0 + 8*$0 + 6)) }, punkte: punkte, bilder: bilder, hand: so.1 > 0 ? (p.u16(so.0), p.u16(so.0 + 2), p.u16(so.0 + 4)) : nil, flaggen: (0..<st.1).map { p.i32(st.0 + 8*$0) })
    }
    /// Bildnummern der Folgen. Jede Folge bekommt `zahl` Bilder, egal wie viele das Original hat. „-name“ läuft rückwärts.
    func stellungen(_ m: Netz, _ folgen: [(String, Int)]) throws -> [Int] {
        try folgen.flatMap { name, zahl in
            let zurueck = name.hasPrefix("-"); guard let g = name == "" ? (0, 1) : m.folgen[name.lowercased().drop { $0 == "-" }.description] else { throw ImportFehler(text: "Unreal Tournament: a model has no animation \(name).") }
            return (0..<zahl).map { zurueck ? zahl - 1 - $0 : $0 }.map { min(m.bilder - 1, g.0 + (zahl > 1 ? $0 * max(1, g.1) / zahl : 0)) }
        }
    }
    /// Ruhebewegung einer Waffe, gleichmäßig und als Schleife. Manche Folgen haben nur zwei Stellungen, dazwischen wird gerechnet.
    func ruhe(_ m: Netz, _ name: String) throws -> [[V3]] {
        guard let g = m.folgen[name] else { throw ImportFehler(text: "Unreal Tournament: a model has no animation \(name).") }
        return (0..<Importer.spiel).map { i in
            let f = Float(i * g.zahl) / Float(Importer.spiel), k = Int(f), r = f - Float(k)
            return zip(m.punkte(g.start + k), m.punkte(g.start + (k + 1) % g.zahl)).map { $0 + ($1 - $0) * r }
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
