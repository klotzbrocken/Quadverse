import Foundation
#if canImport(simd)
import simd
#endif

struct ImportFehler: LocalizedError { let text: String; var errorDescription: String? { text } }

/// Große Datei, nur zum Lesen. WebAssembly kann keine Dateien einblenden und liest höchstens Stücke, dort kommt sie ganz in den Speicher.
func datei(_ u: URL) throws -> NSData {
    #if os(WASI)
    guard let f = fopen(u.path, "rb") else { throw ImportFehler(text: "\(u.lastPathComponent) cannot be opened.") }; defer { fclose(f) }
    fseek(f, 0, SEEK_END); let n = Int(ftell(f)); rewind(f)
    guard n >= 0, let p = malloc(max(1, n)) else { throw ImportFehler(text: "\(u.lastPathComponent) is too large.") }
    var o = 0; while o < n { let k = fread(p + o, 1, min(n - o, 1 << 24), f); if k == 0 { free(p); throw ImportFehler(text: "\(u.lastPathComponent) cannot be read.") }; o += k }
    return NSData(bytesNoCopy: p, length: n, freeWhenDone: true)
    #else
    return try NSData(contentsOf: u, options: .mappedIfSafe)
    #endif
}

/// Ein Stück einer Datei. nil, wenn sie nicht so weit reicht.
func stueck(_ u: URL, _ o: Int, _ n: Int) -> Bytes? {
    guard o >= 0, n >= 0, let f = fopen(u.path, "rb") else { return nil }; defer { fclose(f) }
    var b = Bytes(repeating: 0, count: n); return fseek(f, o, SEEK_SET) == 0 && fread(&b, 1, n, f) == n ? b : nil
}

/// Dateien eines Ordners auf einem CD-Abbild (ISO 9660), Namen groß geschrieben. nil: Es ist kein Abbild, oder den Ordner gibt es nicht
func isoOrdner(_ u: URL, _ pfad: [String] = []) -> [String: (ab: Int, lang: Int)]? {
    guard let p = stueck(u, 16 * 2048, 2048), p.name(1, 5) == "CD001" else { return nil }; var ort = (ab: p.i32(158) * 2048, lang: p.i32(166))
    for i in 0...pfad.count {
        guard ort.lang < 1 << 20, let w = stueck(u, ort.ab, ort.lang) else { return nil }; var o = 0, z: [String: (ab: Int, lang: Int)] = [:]
        while o < w.count {
            let l = Int(w[o]); if l == 0 { o = (o / 2048 + 1) * 2048; continue }; guard l > 33, o + l <= w.count else { break }
            z[String(w.name(o + 33, min(Int(w[o + 32]), l - 33)).prefix { $0 != ";" }).uppercased()] = (w.i32(o + 2) * 2048, w.i32(o + 10)); o += l
        }
        if i == pfad.count { return z }; guard let n = z[pfad[i]] else { return nil }; ort = n
    }
    return nil
}

typealias Bytes = [UInt8]
extension Array where Element == UInt8 {
    func u16(_ o: Int) -> Int { o >= 0 && o + 2 <= count ? Int(self[o]) | Int(self[o+1]) << 8 : 0 }
    func i16(_ o: Int) -> Int { Int(Int16(truncatingIfNeeded: u16(o))) }
    func i32(_ o: Int) -> Int { Int(Int32(truncatingIfNeeded: u16(o) | u16(o+2) << 16)) }
    func f32(_ o: Int) -> Float { Float(bitPattern: UInt32(truncatingIfNeeded: i32(o))) }
    func name(_ o: Int, _ n: Int) -> String {
        guard o >= 0, o + n <= count else { return "" }
        return String(decoding: self[o..<(o+n)].prefix { $0 != 0 }, as: UTF8.self)
    }
    func teil(_ o: Int, _ n: Int) throws -> Bytes {
        guard o >= 0, n >= 0, o + n <= count else { throw ImportFehler(text: "The file is damaged or incomplete.") }
        return Bytes(self[o..<(o+n)])
    }
    mutating func le32(_ v: Int) { for s in [0, 8, 16, 24] { append(UInt8(truncatingIfNeeded: v >> s)) } }
    mutating func le16(_ v: Int) { append(UInt8(truncatingIfNeeded: v)); append(UInt8(truncatingIfNeeded: v >> 8)) }
    mutating func f(_ v: Float) { le32(Int(Int32(bitPattern: v.bitPattern))) }
    mutating func text(_ s: String, _ n: Int) { let b = Bytes(s.utf8.prefix(n - 1)); append(contentsOf: b); append(contentsOf: Bytes(repeating: 0, count: n - b.count)) }
}

/// Palettenbild; index -1 ist durchsichtig. `tafel`: Farbtabelle, mit der `px` schon umgerechnet ist, das Bild aus dem HD-Paket noch nicht
struct Bild {
    var w: Int, h: Int, px: [Int16]; var links = 0, oben = 0, deck = Bytes(), hd: String?, umgefaerbt = 0, tafel = Bytes(); var weltW: Float, weltH: Float   // weltW, weltH: Größe an der Wand in Einheiten des Spiels
    init(_ w: Int, _ h: Int) { self.w = w; self.h = h; weltW = Float(w); weltH = Float(h); px = Array(repeating: -1, count: w * h) }
    init(_ w: Int, _ h: Int, _ b: Bytes, durchsichtig: Int = -1) { self.w = w; self.h = h; weltW = Float(w); weltH = Float(h); px = b.map { Int($0) == durchsichtig ? -1 : Int16($0) } }

    func helligkeit(_ pal: Bytes) -> Float {
        var s: Float = 0, n: Float = 0
        for p in px where p >= 0 { let i = Int(p) * 3; s += 0.3 * Float(pal[i]) + 0.59 * Float(pal[i+1]) + 0.11 * Float(pal[i+2]); n += 1 }
        return n > 0 ? s / n : 0
    }
    /// Ohne Sprung an den Kanten aneinanderzulegen: Zum Rand hin geht das Bild in eine um die Hälfte versetzte Kopie über. Für Bilder in den Farben von Unreal.palette ohne Löcher
    var nahtlos: Bild {
        var z = self
        for quer in [true, false] { let q = z.px; for y in 0..<h { for x in 0..<w {
            let (i, n) = quer ? (x, w) : (y, h), k = min(1, Float(min(i, n - 1 - i)) / Float(n) * 4), a = Int(q[y * w + x]), b = Int(quer ? q[y * w + (x + w / 2) % w] : q[(y + h / 2) % h * w + x])
            func misch(_ s: Int) -> Int { Int(Float(a >> s & 31) * k + Float(b >> s & 31) * (1 - k) + 0.5) }
            if a >= 0, b >= 0 { z.px[y * w + x] = Int16(misch(10) << 10 | misch(5) << 5 | misch(0)) }
        } } }
        return z
    }
    /// Weniger Kontrast um die mittlere Farbe, für Bilder in den Farben von Unreal.palette
    func gedaempft(_ k: Float) -> Bild {
        let voll = px.filter { $0 >= 0 }.map(Int.init); guard !voll.isEmpty else { return self }
        func anteil(_ c: Int, _ s: Int) -> Float { Float(c >> s & 31) * 255 / 31 }
        let m = [10, 5, 0].map { s in voll.reduce(Float(0)) { $0 + anteil($1, s) } / Float(voll.count) }; var z = self
        z.px = px.map { p in guard p >= 0 else { return p }; let c = [10, 5, 0].enumerated().map { Int(m[$0] + (anteil(Int(p), $1) - m[$0]) * k) }; return Unreal.farbe(c[0], c[1], c[2]) }; return z
    }
    /// Dasselbe Bild in einem anderen Farbton, jeder Punkt behält seine Helligkeit. Ergebnis in den Farben von Unreal.palette
    func getoent(_ pal: Bytes, _ ton: V3) -> Bild {
        var z = self; z.hd = nil; let l = 0.3 * ton.x + 0.59 * ton.y + 0.11 * ton.z
        z.px = px.map { p in guard p >= 0 else { return p }; let i = Int(p) * 3, h = (0.3 * Float(pal[i]) + 0.59 * Float(pal[i+1]) + 0.11 * Float(pal[i+2])) / l; return Unreal.farbe(Int(min(255, ton.x * h)), Int(min(255, ton.y * h)), Int(min(255, ton.z * h))) }
        return z
    }
    /// Doom II Enhanced bringt Schirmbilder und Statusleiste 426 Punkte breit mit, das Spiel rechnet mit 320: die Mitte bleibt. Manche Fassungen gleichen die Breite über `links` aus, das entfällt dann.
    var auf320: Bild {
        guard w > 320 else { return self }
        var z = Bild(320, h); let x = (w - 320) / 2; z.oben = oben; z.hd = hd
        for y in 0..<h { z.px.replaceSubrange(y * 320..<(y + 1) * 320, with: px[y * w + x..<y * w + x + 320]) }
        return z
    }
    /// `hd`: So weit liegt der neue Verlauf unter Dooms Grün, siehe HDPaket.rot
    func farben(hd: Int = 0x50, _ f: (Int16) -> Int16) -> Bild { var z = self; z.px = px.map(f); z.umgefaerbt = hd; return z }
    /// Abdruck auf der Wand: Unreal multipliziert ihn mit der Fläche (Mittelgrau ändert nichts), hier wird daraus Farbe mit Deckkraft.
    var abdruck: Bild {
        var z = self; z.deck = Bytes(repeating: 0, count: px.count)
        for i in px.indices where px[i] >= 0 {
            let c = Int(px[i]), f = [c >> 10, c >> 5 & 31, c & 31].map { min(1, Float($0) / 15.5) }, a = 1 - f.min()!
            z.deck[i] = a < 0.06 ? 0 : UInt8(a * 255); z.px[i] = Unreal.farbe(Int((f[0] - 1 + a) * 120), Int((f[1] - 1 + a) * 120), Int((f[2] - 1 + a) * 120))
        }
        return z
    }
    /// Unbenutzte Stellen einer Skin (Rosa der Palette, bei `ecke` auch die Fläche um die erste Ecke) bekommen die Farbe des nächsten Nachbarn.
    /// Sonst schimmert die Füllfarbe an den Kanten des Modells durch, siehe R_FloodFillSkin in Quake 2.
    func ohneFuellfarbe(_ pal: Bytes, ecke: Bool) -> Bild {
        let rosa = (0..<pal.count / 3).map { i in let r = Int(pal[i*3]), g = Int(pal[i*3+1]), b = Int(pal[i*3+2]); return ecke ? i == 255 : min(r, b) - g > 110 && abs(r - b) < 90 }
        var leer = px.map { $0 >= 0 && rosa[Int($0)] }
        func nachbarn(_ i: Int) -> [Int] { let x = i % w; return [x > 0 ? i - 1 : -1, x < w - 1 ? i + 1 : -1, i - w, i + w].filter { $0 >= 0 && $0 < px.count } }
        if ecke, let farbe = px.first { var offen = [0]; leer[0] = true; while let i = offen.popLast() { for j in nachbarn(i) where !leer[j] && px[j] == farbe { leer[j] = true; offen.append(j) } } }
        var z = self, rand = px.indices.filter { !leer[$0] }; if rand.isEmpty { return self }
        while !rand.isEmpty { var neu: [Int] = []; for i in rand { for j in nachbarn(i) where leer[j] { leer[j] = false; z.px[j] = z.px[i]; neu.append(j) } }; rand = neu }
        return z
    }
    /// Harte Pixel: vierfach vergrößert, damit die weiche Filterung der Engine die Kanten erhält.
    /// `rand` füllt auf Zweierpotenzen auf, sonst rechnet der Renderer das Bild um und verwischt es.
    func tga(_ pal: Bytes, mal: Int = 4, faktor: Float = 1, rand: Bool = false) -> (Bytes, Float, Float) {
        func pot(_ n: Int) -> Int { var p = 1; while p < n { p *= 2 }; return p }
        let W = rand ? pot(w * mal) : w * mal, H = rand ? pot(h * mal) : h * mal
        let dicht = deck.isEmpty && W == w * mal && H == h * mal && !px.contains { $0 < 0 }   // ohne Löcher reichen drei Bytes je Bildpunkt
        var o = Bytes(); o.reserveCapacity(18 + W * H * 4)
        o += [0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0]; o.le16(W); o.le16(H); o += dicht ? [24, 0] : [32, 8]
        // Der hellste Kanal begrenzt den Faktor, sonst verschiebt sich der Farbton heller Stellen.
        let hell = pal.indices.map { i in let k = i / 3 * 3; return UInt8(min(255, Float(pal[i]) * min(faktor, 255 / max(1, Float(max(pal[k], pal[k + 1], pal[k + 2])))))) }
        for y in (0..<H).reversed() { for x in 0..<W {   // TGA läuft von unten nach oben
            let i = x < w * mal && y < h * mal ? Int(px[(y / mal) * w + x / mal]) : -1
            if i < 0 { o += [0, 0, 0, 0] } else { o.append(hell[i*3+2]); o.append(hell[i*3+1]); o.append(hell[i*3]); if !dicht { o.append(deck.isEmpty ? 255 : deck[(y / mal) * w + x / mal]) } }
        } }
        return (o, Float(w * mal) / Float(W), Float(h * mal) / Float(H))
    }
    /// TGA in vierfacher Größe mit nachgezogenen Kanten, für kleine Häute, die beim Vergrößern verwaschen: weich vergrößern, zu den Kanten hin zusammenziehen,
    /// schärfen, ohne die Farben der Umgebung zu verlassen, und feines Korn gegen glatte Flecken. Erfindet keine Einzelheiten. Löcher gehen verloren.
    func geschaerft(_ pal: Bytes) -> Bytes {
        let W = w * 4, H = h * 4, quelle = (0..<3).map { k in px.map { $0 < 0 ? 0 : Float(pal[Int($0) * 3 + k]) } }
        func an(_ a: [Float], _ b: Int, _ x: Int, _ y: Int) -> Float { a[min(max(y, 0), a.count / b - 1) * b + min(max(x, 0), b - 1)] }
        func kubisch(_ p: (Int) -> Float, _ t: Float) -> Float { let a = p(-1), b = p(0), c = p(1), d = p(2); return 0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t * t * t) }
        func lage(_ i: Int) -> (Int, Float) { let p = (Float(i) + 0.5) / 4 - 0.5, f = p.rounded(.down); return (Int(f), p - f) }
        func gross(_ a: [Float]) -> [Float] {
            var z = [Float](repeating: 0, count: W * h), e = [Float](repeating: 0, count: W * H)
            for y in 0..<h { for x in 0..<W { let (i, t) = lage(x); z[y * W + x] = kubisch({ an(a, w, i + $0, y) }, t) } }
            for y in 0..<H { let (i, t) = lage(y); for x in 0..<W { e[y * W + x] = kubisch({ an(z, W, x, i + $0) }, t) } }
            return e
        }
        func weich(_ a: [Float], _ s: Float) -> [Float] {
            let r = Int(s * 3 + 0.5); var k = (-r...r).map { exp(-Float($0 * $0) / (2 * s * s)) }; let summe = k.reduce(0, +); k = k.map { $0 / summe }
            var z = a, e = a
            for y in 0..<H { for x in 0..<W { var v: Float = 0; for i in -r...r { v += k[i + r] * a[y * W + min(max(x + i, 0), W - 1)] }; z[y * W + x] = v } }
            for y in 0..<H { for x in 0..<W { var v: Float = 0; for i in -r...r { v += k[i + r] * z[min(max(y + i, 0), H - 1) * W + x] }; e[y * W + x] = v } }
            return e
        }
        func steigung(_ a: [Float], _ x: Int, _ y: Int) -> (Float, Float) {
            func p(_ i: Int, _ j: Int) -> Float { an(a, W, x + i, y + j) }
            return (p(1, -1) + 2 * p(1, 0) + p(1, 1) - p(-1, -1) - 2 * p(-1, 0) - p(-1, 1), p(-1, 1) + 2 * p(0, 1) + p(1, 1) - p(-1, -1) - 2 * p(0, -1) - p(1, -1))
        }
        let b = quelle.map(gross), l = (0..<W * H).map { 0.3 * b[0][$0] + 0.59 * b[1][$0] + 0.11 * b[2][$0] }
        let kanten = (0..<W * H).map { i in let s = steigung(l, i % W, i / W); return (s.0 * s.0 + s.1 * s.1).squareRoot() }
        let misch = weich(kanten, 1.5).map { min(1, max(0.35, $0 / 60)) }, wall = weich(kanten.map { min($0 / 4, 40) }, 1.5)
        var zufall: UInt32 = 1; let rausch = (0..<W * H).map { _ in (0..<12).reduce(Float(-6)) { s, _ in zufall = zufall &* 1664525 &+ 1013904223; return s + Float(zufall >> 8) / 16777216 } }, tief = weich(rausch, 1.2)
        var zug = [(Float, Float)](); zug.reserveCapacity(W * H)
        for i in 0..<W * H { let s = steigung(wall, i % W, i / W), d = (s.0 / 8, s.1 / 8), m = max(1, (d.0 * d.0 + d.1 * d.1).squareRoot() / 0.8) / 1.1; zug.append((d.0 / m, d.1 / m)) }
        var o = Bytes([0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0]); o.le16(W); o.le16(H); o += [24, 0]; let kopf = o.count; o += Bytes(repeating: 0, count: W * H * 3)
        for k in 0..<3 {
            let warp = (0..<W * H).map { i -> Float in
                let x = Float(i % W) - zug[i].0, y = Float(i / W) - zug[i].1, a = Int(x.rounded(.down)), c = Int(y.rounded(.down)), u = x - Float(a), v = y - Float(c)
                return (an(b[k], W, a, c) * (1 - u) + an(b[k], W, a + 1, c) * u) * (1 - v) + (an(b[k], W, a, c + 1) * (1 - u) + an(b[k], W, a + 1, c + 1) * u) * v
            }
            let warpWeich = weich(warp, 2), glatt = weich(b[k], 2)
            for y in 0..<H { for x in 0..<W {
                let i = y * W + x; var lo: Float = 255, hi: Float = 0
                for q in -1...1 { for p in -1...1 { let v = an(quelle[k], w, x / 4 + p, y / 4 + q); lo = min(lo, v); hi = max(hi, v) } }
                func scharf(_ v: Float, _ m: Float) -> Float { min(hi, max(lo, v + 0.8 * (v - m))) }
                let g = scharf(b[k][i], glatt[i]), v = g + (scharf(warp[i], warpWeich[i]) - g) * misch[i]
                o[kopf + ((H - 1 - y) * W + x) * 3 + 2 - k] = UInt8(min(255, max(0, v * (1 + 0.05 * (rausch[i] - tief[i])))))
            } }
        }
        return o
    }
}

// MARK: Archive

struct Wad {
    let d: Bytes; var teile: [(String, Int, Int)] = []; var idx: [String: Int] = [:]
    init() { d = [] }
    init(_ d: Bytes) throws {
        self.d = d
        guard d.count > 12, ["IWAD", "PWAD", "WAD2", "WAD3"].contains(d.name(0, 4)) else { throw ImportFehler(text: "This is not a WAD file.") }
        let zwei = d.name(0, 3) == "WAD", o = d.i32(8)
        for i in 0..<max(0, d.i32(4)) {
            let e = zwei ? (d.name(o + 32*i + 16, 16).uppercased(), d.i32(o + 32*i), d.i32(o + 32*i + 4))
                         : (d.name(o + 16*i + 8, 8).uppercased(), d.i32(o + 16*i), d.i32(o + 16*i + 4))
            idx[e.0] = teile.count; teile.append(e)
        }
    }
    func hat(_ n: String) -> Bool { idx[n] != nil }
    func lies(_ n: String) throws -> Bytes {
        guard let i = idx[n] else { throw ImportFehler(text: "\(n) is missing from the WAD file.") }
        return try d.teil(teile[i].1, teile[i].2)
    }
}

/// Spielordner mit PAK-Dateien. Lose Dateien haben Vorrang, wie im Original.
struct Paks {
    let ordner: URL; var inhalt: [String: (URL, Int, Int)] = [:]
    init() { ordner = URL(filePath: "/dev/null") }
    init(_ ordner: URL) throws {
        self.ordner = ordner
        let paks = ((try? FileManager.default.contentsOfDirectory(at: ordner, includingPropertiesForKeys: nil)) ?? [])
            .filter { $0.pathExtension.lowercased() == "pak" && $0.lastPathComponent.lowercased().hasPrefix("pak") }
            .sorted { $0.lastPathComponent.lowercased() < $1.lastPathComponent.lowercased() }
        for p in paks {
            guard let k = stueck(p, 0, 12), k.starts(with: Bytes("PACK".utf8)) else { continue }
            guard let v = stueck(p, k.i32(4), k.i32(8)) else { throw ImportFehler(text: "\(p.lastPathComponent) is damaged.") }
            for i in stride(from: 0, to: v.count - 63, by: 64) { inhalt[v.name(i, 56).lowercased()] = (p, v.i32(i + 56), v.i32(i + 60)) }
        }
    }
    /// Capture the Flag lag bei Quake und Quake II in einem eigenen Paket. Der Ordner mit dieser Map liegt neben den Daten des Spiels, heißt aber nicht überall gleich.
    static func neben(_ ordner: String, _ map: String) -> Paks? {
        let fm = FileManager.default, u = URL(filePath: ordner).standardizedFileURL.deletingLastPathComponent(); guard !ordner.isEmpty else { return nil }
        return ["ctf", "rerelease/ctf"].map { u.appending(path: $0) }.lazy.compactMap { try? Paks($0) }.first { $0.hat(map) }
            ?? ((try? fm.contentsOfDirectory(at: u, includingPropertiesForKeys: nil)) ?? []).filter { fm.fileExists(atPath: $0.appending(path: "pak0.pak").path) }.sorted { $0.path < $1.path }.lazy.compactMap { try? Paks($0) }.first { $0.hat(map) }
    }
    /// Nimmt dazu, was hier fehlt.
    mutating func ergaenze(_ p: Paks?) { inhalt.merge(p?.inhalt ?? [:]) { a, _ in a } }
    func hat(_ n: String) -> Bool { inhalt[n] != nil || FileManager.default.fileExists(atPath: ordner.appending(path: n).path) }
    func lies(_ n: String) throws -> Bytes {
        if let d = try? Data(contentsOf: ordner.appending(path: n)) { return Bytes(d) }
        guard let (d, o, l) = inhalt[n], let b = stueck(d, o, l) else { throw ImportFehler(text: "\(n) is missing from \(ordner.lastPathComponent).") }
        return b
    }
}

// MARK: Bilder

func doomPatch(_ b: Bytes, in z: inout Bild, x ox: Int, y oy: Int) {
    for x in 0..<b.u16(0) {
        var c = b.i32(8 + 4*x)
        while c >= 0, c + 1 < b.count, b[c] != 255 {
            let t = Int(b[c]), l = Int(b[c+1]); guard c + 3 + l < b.count else { return }
            for k in 0..<l { let X = ox + x, Y = oy + t + k; if X >= 0, X < z.w, Y >= 0, Y < z.h { z.px[Y*z.w + X] = Int16(b[c+3+k]) } }
            c += l + 4
        }
    }
}
func doomKlang(_ b: Bytes) -> ([Float], Int) { let l = max(0, min(b.i32(4), b.count - 8)); return (b[8..<(8 + l)].map { (Float($0) - 128) / 128 }, b.u16(2)) }
func doomBild(_ b: Bytes) -> Bild {
    var z = Bild(b.u16(0), b.u16(2)); z.links = b.i16(4); z.oben = b.i16(6); doomPatch(b, in: &z, x: 0, y: 0); return z
}
func doomWand(_ wad: Wad, _ name: String) throws -> Bild {
    if name.hasPrefix("~") { return Bild(64, 64, try wad.lies(String(name.dropFirst())).teil(0, 4096)) }
    let t = try wad.lies("TEXTURE1"), pn = try wad.lies("PNAMES")
    for q in 0..<t.i32(0) {
        let o = t.i32(4 + 4*q); guard t.name(o, 8).uppercased() == name else { continue }
        var z = Bild(t.u16(o + 12), t.u16(o + 14))
        for k in 0..<t.u16(o + 20) {
            let p = o + 22 + 10*k, patch = pn.name(4 + 8 * t.u16(p + 4), 8).uppercased()
            doomPatch(try wad.lies(patch), in: &z, x: t.i16(p), y: t.i16(p + 2))
        }
        return z
    }
    throw ImportFehler(text: "Doom II: texture \(name) is missing.")
}
/// PCX, 8 Bit. Farbe 255 ist bei Quake-2-Bildern durchsichtig.
func pcx(_ b: Bytes, durchsichtig: Int = -1) throws -> Bild {
    let w = b.u16(8) - b.u16(4) + 1, h = b.u16(10) - b.u16(6) + 1, zeile = b.u16(66)
    guard b.count > 128, w > 0, h > 0, w <= 1024, h <= 1024, zeile >= w else { throw ImportFehler(text: "Damaged PCX image.") }
    var roh = Bytes(); var o = 128
    while roh.count < zeile * h, o < b.count {
        if b[o] >= 0xC0, o + 1 < b.count { roh += Bytes(repeating: b[o+1], count: Int(b[o] & 63)); o += 2 } else { roh.append(b[o]); o += 1 }
    }
    guard roh.count >= zeile * h else { throw ImportFehler(text: "Damaged PCX image.") }
    return Bild(w, h, (0..<h).flatMap { roh[($0*zeile)..<($0*zeile + w)] }, durchsichtig: durchsichtig)
}
func miptex(_ b: Bytes, _ o: Int) throws -> (String, Bild) {
    let w = b.i32(o + 16), h = b.i32(o + 20); guard w > 0, h > 0, w <= 1024, h <= 1024 else { throw ImportFehler(text: "Damaged Quake texture.") }
    return (b.name(o, 16).lowercased(), Bild(w, h, try b.teil(o + b.i32(o + 24), w * h)))
}

// MARK: Modelle

struct Modell {
    struct Flaeche { var shader: String; var tri: [Int] = []; var st: [(Float, Float)] = []; var bilder: [[SIMD3<Float>]] = [] }
    var flaechen: [Flaeche]; var anzahl: Int { flaechen.first?.bilder.count ?? 0 }

    /// Für die linke Hand: an der Blickachse gespiegelt, mit umgedrehten Dreiecken.
    var gespiegelt: Modell { var m = self; for f in m.flaechen.indices { m.flaechen[f].tri.reverse(); m.flaechen[f].bilder = m.flaechen[f].bilder.map { $0.map { SIMD3($0.x, -$0.y, $0.z) } } }; return m }

    mutating func zentriere() {
        let p = flaechen.flatMap { $0.bilder[0] }; guard let e = p.first else { return }
        let mi = p.reduce(e) { simd_min($0, $1) }, ma = p.reduce(e) { simd_max($0, $1) }, m = (mi + ma) / 2
        for f in flaechen.indices { for b in flaechen[f].bilder.indices { for v in flaechen[f].bilder[b].indices { flaechen[f].bilder[b][v] -= SIMD3(m.x, m.y, mi.z) } } }
    }
    func md3() throws -> Bytes {
        // Die Engine zeichnet höchstens 1000 Ecken und 2000 Dreiecke auf einmal, große Flächen werden geteilt.
        let flaechen = flaechen.flatMap { f -> [Flaeche] in
            if f.st.count < 1000, f.tri.count < 6000 { return [f] }
            var z: [Flaeche] = [], neu: [Int: Int] = [:]
            for t in stride(from: 0, to: f.tri.count, by: 3) {
                if z.isEmpty || neu.count > 990 || z[z.count - 1].tri.count > 5990 { z.append(.init(shader: f.shader)); z[z.count - 1].bilder = Array(repeating: [], count: f.bilder.count); neu = [:] }
                for e in f.tri[t..<(t + 3)] {
                    if neu[e] == nil { neu[e] = neu.count; z[z.count - 1].st.append(f.st[e]); for b in f.bilder.indices { z[z.count - 1].bilder[b].append(f.bilder[b][e]) } }
                    z[z.count - 1].tri.append(neu[e]!)
                }
            }
            return z
        }
        var o = Bytes(); let n = anzahl; let ofsFl = 108 + 56 * n
        var koerper = Bytes()
        for (nr, f) in flaechen.enumerated() {
            guard f.st.count <= 4096, f.tri.count <= 8192 * 3, n <= 1024 else { throw ImportFehler(text: "Model \(f.shader) is too large.") }
            let nv = f.st.count, nt = f.tri.count / 3, oTri = 108, oSh = oTri + 12*nt, oSt = oSh + 68, oXyz = oSt + 8*nv, ende = oXyz + 8*nv*n
            koerper.text("IDP3", 5); koerper.removeLast(); koerper.text("f\(nr)", 64); koerper.le32(0)
            for v in [n, 1, nv, nt, oTri, oSh, oSt, oXyz, ende] { koerper.le32(v) }
            f.tri.forEach { koerper.le32($0) }; koerper.text(f.shader, 64); koerper.le32(0)
            f.st.forEach { koerper.f($0.0); koerper.f($0.1) }
            for p in f.bilder {
                var nor = Array(repeating: SIMD3<Float>.zero, count: nv)
                for t in stride(from: 0, to: f.tri.count, by: 3) {
                    let (a, b, c) = (f.tri[t], f.tri[t+1], f.tri[t+2]), k = simd_cross(p[c] - p[a], p[b] - p[a]); nor[a] += k; nor[b] += k; nor[c] += k
                }
                // Wicklung unbekannt: Normalen müssen im Mittel nach außen zeigen.
                let mitte = p.reduce(.zero, +) / Float(max(1, nv)); let aussen = zip(p, nor).reduce(Float(0)) { $0 + simd_dot($1.0 - mitte, $1.1) }
                for i in 0..<nv {
                    for k in 0..<3 { koerper.le16(Int(max(-32767, min(32767, p[i][k] * 64)))) }
                    let v = (aussen < 0 ? -1 : 1) * nor[i], l = simd_length(v), u = l > 0 ? v / l : SIMD3(0, 0, 1)
                    koerper.append(UInt8(Int(acos(max(-1, min(1, u.z))) * 255 / (2 * .pi)) & 255))
                    koerper.append(UInt8(Int((atan2(u.y, u.x) + 2 * .pi) * 255 / (2 * .pi)) & 255))
                }
            }
        }
        o.text("IDP3", 5); o.removeLast(); o.le32(15); o.text("gen", 64); o.le32(0)
        for v in [n, 0, flaechen.count, 0, 108, ofsFl, ofsFl, ofsFl + koerper.count] { o.le32(v) }
        for i in 0..<n {
            let p = flaechen.flatMap { $0.bilder[i] }, e = p.first ?? .zero, mi = p.reduce(e) { simd_min($0, $1) }, ma = p.reduce(e) { simd_max($0, $1) }
            for v in [mi, ma, .zero] { o.f(v.x); o.f(v.y); o.f(v.z) }
            o.f(p.map { simd_length($0) }.max() ?? 0); o.text("f\(i)", 16)
        }
        return o + koerper
    }
}

func mdl(_ b: Bytes, shader: String) throws -> (Modell, [Bild]) {
    let rapo = b.name(0, 4) == "RAPO"   // Raven in Portal of Praevus: Die Texturpunkte zählen für sich, ihre Zahl steht am Ende des Kopfes
    guard rapo || b.name(0, 4) == "IDPO" else { throw ImportFehler(text: "\(shader): not a Quake model.") }
    let sk = SIMD3(b.f32(8), b.f32(12), b.f32(16)), ur = SIMD3(b.f32(20), b.f32(24), b.f32(28))
    let ns = b.i32(48), sw = b.i32(52), sh = b.i32(56), nv = b.i32(60), nt = b.i32(64), nf = b.i32(68), nst = rapo ? b.i32(84) : nv; var o = rapo ? 88 : 84; var skins: [Bild] = []
    guard nst > 0, nst < 8192, sw > 0, sh > 0, nv > 0, nt > 0, nf > 0, nv < 4096, nt < 8192 else { throw ImportFehler(text: "\(shader): damaged model.") }
    for _ in 0..<ns {
        var n = 1; if b.i32(o) != 0 { n = b.i32(o + 4); o += 4 + 4*n }; o += 4
        skins.append(Bild(sw, sh, try b.teil(o, sw * sh))); o += n * sw * sh
    }
    let oSt = o, oTri = o + 12*nst; o = oTri + 16*nt
    // Punkte auf der Naht brauchen für die Rückseite eine zweite Texturkoordinate, deshalb eigene Ecken je (Punkt, Seite).
    var fl = Modell.Flaeche(shader: shader); var ecken: [Int: Int] = [:]; var quelle: [Int] = []
    for t in 0..<nt {
        let vorn = b.i32(oTri + 16*t) != 0
        for k in 0..<3 {
            let v = rapo ? b.u16(oTri + 16*t + 4 + 2*k) : b.i32(oTri + 16*t + 4 + 4*k), q = rapo ? b.u16(oTri + 16*t + 10 + 2*k) : v; guard v >= 0, v < nv, q < nst else { throw ImportFehler(text: "\(shader): damaged model.") }
            let versatz = !vorn && b.i32(oSt + 12*q) != 0, key = (v * 8192 + q) * 2 + (versatz ? 1 : 0)
            if ecken[key] == nil {
                ecken[key] = quelle.count; quelle.append(v)
                fl.st.append(((Float(b.i32(oSt + 12*q + 4)) + (versatz ? Float(sw) / 2 : 0) + 0.5) / Float(sw), (Float(b.i32(oSt + 12*q + 8)) + 0.5) / Float(sh)))
            }
            fl.tri.append(ecken[key]!)
        }
    }
    for _ in 0..<nf {
        var n = 1; if b.i32(o) != 0 { n = b.i32(o + 4); o += 4 + 8 + 4*n }; o += 4
        let p = try b.teil(o + 24, 4 * nv); fl.bilder.append(quelle.map { SIMD3(Float(p[4*$0]), Float(p[4*$0+1]), Float(p[4*$0+2])) * sk + ur }); o += n * (24 + 4*nv)
    }
    return (Modell(flaechen: [fl]), skins)
}

func md2(_ b: Bytes, shader: String) throws -> (Modell, [String]) {
    guard b.name(0, 4) == "IDP2" else { throw ImportFehler(text: "\(shader): not a Quake 2 model.") }
    let sw = Float(b.i32(8)), sh = Float(b.i32(12)), fs = b.i32(16), ns = b.i32(20), nv = b.i32(24), nt = b.i32(32), nf = b.i32(40)
    let oSk = b.i32(44), oSt = b.i32(48), oTri = b.i32(52), oF = b.i32(56)
    guard nv > 0, nt > 0, nf > 0, nv < 4096, nt < 8192, sw > 0, sh > 0 else { throw ImportFehler(text: "\(shader): damaged model.") }
    var fl = Modell.Flaeche(shader: shader); var ecken: [Int: Int] = [:]; var quelle: [Int] = []
    for t in 0..<nt { for k in 0..<3 {
        let v = b.u16(oTri + 12*t + 2*k), s = b.u16(oTri + 12*t + 6 + 2*k), key = v << 16 | s; guard v < nv else { throw ImportFehler(text: "\(shader): damaged model.") }
        if ecken[key] == nil { ecken[key] = quelle.count; quelle.append(v); fl.st.append((Float(b.i16(oSt + 4*s)) / sw, Float(b.i16(oSt + 4*s + 2)) / sh)) }
        fl.tri.append(ecken[key]!)
    } }
    for i in 0..<nf {
        let o = oF + fs*i, m = SIMD3(b.f32(o), b.f32(o+4), b.f32(o+8)), t = SIMD3(b.f32(o+12), b.f32(o+16), b.f32(o+20)), p = try b.teil(o + 40, 4*nv)
        fl.bilder.append(quelle.map { SIMD3(Float(p[4*$0]), Float(p[4*$0+1]), Float(p[4*$0+2])) * m + t })
    }
    return (Modell(flaechen: [fl]), (0..<ns).map { b.name(oSk + 64*$0, 64).lowercased() })
}

/// Quake 1 speichert Kisten als kleine Maps.
func kiste(_ b: Bytes, name: (String) -> String) throws -> (Modell, [(String, Bild)]) {
    func l(_ i: Int) -> (Int, Int) { (b.i32(4 + 8*i), b.i32(8 + 8*i)) }
    let (oT, _) = l(2), (oV, _) = l(3), (oI, _) = l(6), (oF, nF) = l(7), (oE, _) = l(12), (oS, _) = l(13)
    var fl: [Int: Modell.Flaeche] = [:]; var bilder: [Int: (String, Bild)] = [:]
    for f in 0..<(nF / 20) {
        let o = oF + 20*f, ti = oI + 40 * b.u16(o + 10), m = b.i32(ti + 32)
        if bilder[m] == nil { bilder[m] = try miptex(b, oT + b.i32(oT + 4 + 4*m)); fl[m] = .init(shader: name(bilder[m]!.0), bilder: [[]]) }
        let (w, h) = (Float(bilder[m]!.1.w), Float(bilder[m]!.1.h)), start = fl[m]!.st.count, n = b.u16(o + 8)
        for k in 0..<n {
            let e = b.i32(oS + 4 * (b.i32(o + 4) + k)), v = e >= 0 ? b.u16(oE + 4*e) : b.u16(oE - 4*e + 2)
            let p = SIMD3(b.f32(oV + 12*v), b.f32(oV + 12*v + 4), b.f32(oV + 12*v + 8))
            func k4(_ q: Int) -> Float { p.x * b.f32(q) + p.y * b.f32(q+4) + p.z * b.f32(q+8) + b.f32(q+12) }
            fl[m]!.bilder[0].append(p); fl[m]!.st.append((k4(ti) / w, k4(ti + 16) / h))
        }
        for k in 1..<max(2, n - 1) where n > 2 { fl[m]!.tri += [start, start + k, start + k + 1] }
    }
    var mod = Modell(flaechen: fl.keys.sorted().map { fl[$0]! }); mod.zentriere(); return (mod, bilder.keys.sorted().map { bilder[$0]! })
}

// MARK: Klang

/// Alles wird Mono, 16 Bit. `pegel` gleicht die lauteste Zehntelsekunde an, damit keine Ära lauter schießt.
func wav(_ werte: [Float], rate: Int, pegel: Float?, kanaele: Int = 1) -> Bytes {
    var g: Float = 1
    if let pegel, !werte.isEmpty {
        let n = max(1, rate / 10); var laut: Float = 0
        for s in stride(from: 0, to: werte.count, by: n) { let t = werte[s..<min(s + n, werte.count)]; laut = max(laut, (t.reduce(0) { $0 + $1*$1 } / Float(n)).squareRoot()) }
        let spitze = werte.map { abs($0) }.max() ?? 1
        if laut > 0.001 { g = min(pegel / laut, 1 / max(spitze, 0.01)) }
    }
    var o = Bytes(); o.text("RIFF", 5); o.removeLast(); o.le32(36 + werte.count * 2); o += Bytes("WAVEfmt ".utf8); o.le32(16); o.le16(1); o.le16(kanaele)
    o.le32(rate); o.le32(rate * 2 * kanaele); o.le16(2 * kanaele); o.le16(16); o += Bytes("data".utf8); o.le32(werte.count * 2)
    werte.forEach { o.le16(Int(max(-1, min(1, $0 * g)) * 32767)) }
    return o
}
/// Legt weitere Klänge zu einem Schuss, jeden ab seiner Sekunde: Nachladen, das im Original kurz nach dem Schuss kam.
func gemischt(_ a: ([Float], Int), _ dazu: [(([Float], Int), ab: Double)]) -> ([Float], Int) {
    var z = a.0
    for ((w, rate), ab) in dazu {
        let von = Int(ab * Double(a.1)), n = Int(Double(w.count) * Double(a.1) / Double(rate)); if z.count < von + n { z += [Float](repeating: 0, count: von + n - z.count) }
        for i in 0..<n { z[von + i] += w[min(w.count - 1, Int(Double(i) * Double(rate) / Double(a.1)))] }
    }
    return (z, a.1)
}
func leseWav(_ b: Bytes) throws -> ([Float], Int) {
    guard b.name(0, 4) == "RIFF" else { throw ImportFehler(text: "Damaged sound file.") }
    var o = 12, rate = 22050, bit = 8, kan = 1
    while o + 8 <= b.count {
        let id = b.name(o, 4), n = max(0, b.i32(o + 4)); o += 8
        if id == "fmt " { kan = max(1, b.u16(o + 2)); rate = b.i32(o + 4); bit = b.u16(o + 14) }
        if id == "data" {
            let ende = min(b.count, o + n), schritt = bit / 8 * kan
            return (stride(from: o, to: ende - schritt + 1, by: schritt).map { bit == 16 ? Float(b.i16($0)) / 32768 : (Float(b[$0]) - 128) / 128 }, rate)
        }
        o += n + n % 2
    }
    throw ImportFehler(text: "Empty sound file.")
}
