import Foundation
#if canImport(ImageIO)
import ImageIO
#endif

/// Bilder in höherer Auflösung, die der Spieler selbst mitbringt: ein Ordner, eine .zip oder .pk3. Die Bilder wandern unverändert in den Import, Größe und Lage im Spiel
/// kommen weiter vom Original. Was dem Paket fehlt, bleibt, wie es war. Gelesen werden die Anordnungen der üblichen Ports:
/// Doom (GZDoom): alles unter hires/, der Dateiname ist der Name im WAD. Duke (EDuke32) und Blood (NBlood, Raze): .def-Dateien ordnen Bildnummern zu. Hexen II (UQE, FTEQW): textures/, models/, gfx/.
final class HDPaket {
    private enum Quelle { case lose(URL), archiv(Wolf, String) }
    private var bilder: [String: (Quelle, String)] = [:], texte: [String: Quelle] = [:]   // Pfad klein geschrieben, bei Bildern ohne Endung (die steht dahinter)
    private var namen: [String: String] = [:], genutzt = Set<String>(), hell: [String: Float] = [:]   // Name im Spiel -> Pfad
    let spiel: Spiel
    var zahl: Int { namen.count }
    var treffer: Int { genutzt.count }

    init(_ spiel: Spiel, _ ort: String) throws {
        self.spiel = spiel; let u = URL(filePath: ort); var ordner: ObjCBool = false
        guard FileManager.default.fileExists(atPath: ort, isDirectory: &ordner) else { throw ImportFehler(text: "Not found. Is the drive connected?") }
        if ordner.boolValue { try sammle(u, "", 0) } else {
            guard stueck(u, 0, 2) == Bytes("PK".utf8) else { throw ImportFehler(text: "Only folders, .zip and .pk3 files can be read. Please unpack the pack first and choose its folder.") }
            try archiv(u, "")
        }
        switch spiel { case .doom: doom(); case .duke, .blood: duke(); default: hexen() }
        if namen.isEmpty { throw ImportFehler(text: "No pictures for \(spiel.titel) were found in here.") }
    }
    private func sammle(_ o: URL, _ davor: String, _ tief: Int) throws {
        guard tief < 12 else { return }
        for d in try FileManager.default.contentsOfDirectory(at: o.resolvingSymlinksInPath(), includingPropertiesForKeys: nil).sorted(by: { $0.lastPathComponent < $1.lastPathComponent }) where !d.lastPathComponent.hasPrefix(".") {
            var ordner: ObjCBool = false; _ = FileManager.default.fileExists(atPath: d.path, isDirectory: &ordner); let n = davor + d.lastPathComponent
            if ordner.boolValue { try sammle(d, n + "/", tief + 1) } else if ["zip", "pk3"].contains(d.pathExtension.lowercased()) { try? archiv(d, davor + d.deletingPathExtension().lastPathComponent + "/") } else { try nimm(n, .lose(d)) }
        }
    }
    private func archiv(_ u: URL, _ davor: String) throws { let w = try Wolf(u); for n in w.inhalt.keys.sorted() { try nimm(davor + n, .archiv(w, n)) } }
    private func nimm(_ n: String, _ q: Quelle) throws {
        guard bilder.count < 100_000 else { throw ImportFehler(text: "Too many files. Please choose the folder of the pack itself.") }
        let n = Wolf.sauber(n), e = n.split(separator: ".").last.map(String.init) ?? ""
        if ["png", "tga", "jpg", "jpeg"].contains(e) { bilder[String(n.dropLast(e.count + 1))] = (q, e == "jpeg" ? "jpg" : e) } else if e == "def" { texte[n] = q }
    }
    private func lies(_ q: Quelle) -> Bytes? { switch q { case .lose(let u): (try? Data(contentsOf: u)).map { Bytes($0) }; case .archiv(let w, let n): try? w.lies(n) } }

    // MARK: Namen

    private func doom() {
        let fremd = ["doom1", "plut", "tnt", "heretic", "hexen", "strife", "chex"], hires = bilder.keys.contains { $0.split(separator: "/").dropLast().contains("hires") }; var rang: [String: Int] = [:]
        for p in bilder.keys.sorted() {
            let t = p.split(separator: "/").map(String.init), o = t.dropLast(); guard !o.contains(where: { o in fremd.contains(where: o.contains) }), hires ? o.contains("hires") : o.contains("textures") || o.contains("flats") else { continue }
            let n = String(t.last!.uppercased().replacingOccurrences(of: "^", with: "\\").prefix(8)), r = o.contains { $0.hasPrefix("doom.doom2") || $0 == "doom2" } ? 2 : o.contains("filter") ? 1 : 0
            if r >= rang[n] ?? 0 { rang[n] = r; namen[n] = p }
        }
    }
    private func hexen() {
        for p in bilder.keys.sorted() {
            let n = ["data1/", "portals/"].compactMap { p.range(of: $0, options: .backwards)?.upperBound }.max().map { String(p[$0...]) } ?? p; namen[n] = p
            if !n.contains("models/"), !n.contains("gfx/"), let l = n.split(separator: "/").last, namen["=\(l)"] == nil { namen["=\(l)"] = p }   // gleicher Name, andere Map
        }
    }
    private func duke() {
        func ebene(_ p: String) -> Int { p.filter { $0 == "/" }.count }
        let oben = texte.keys.map(ebene).min() ?? 0, start = texte.keys.filter { ebene($0) == oben }.sorted(), haupt = start.filter { $0.hasSuffix(spiel == .blood ? "blood.def" : "duke3d.def") }
        var marken: [String: Int] = [:]; for d in haupt.isEmpty ? start : haupt { lies(def: d, String(d.dropLast(d.split(separator: "/").last!.count)), &marken, 0) }
        if namen.isEmpty {   // ohne Zuordnung: Dateien, die wie ihre Bildnummer heißen. Unter sprites/ liegen dort die Häute von Modellen
            for p in bilder.keys.sorted() where !p.contains("sprites/") { var n = p.split(separator: "/").last.map(String.init) ?? ""; if n.hasPrefix("tile") { n.removeFirst(4) }; if n.hasSuffix("_d") { n.removeLast(2) }; if let i = Int(n), (0..<20000).contains(i) { namen["\(i)"] = p } }
        }
    }
    private func lies(def: String, _ davor: String, _ marken: inout [String: Int], _ tief: Int) {
        guard tief < 16, let q = texte[def], let b = lies(q) else { return }
        let t = Self.worte(String(decoding: b, as: UTF8.self)); var i = 0
        func wort(_ k: Int) -> String { k < t.count ? t[k] : "" }
        func ort(_ n: String) -> String { let s = Wolf.sauber(n); return Wolf.sauber(davor + (s.hasPrefix("./") ? String(s.dropFirst(2)) : s)) }
        func setze(_ n: Int?, _ datei: String) { let p = Wolf.ohneEndung(ort(datei)); if let n, bilder[p] != nil { namen["\(n)"] = p } }
        while i < t.count {
            let w = t[i].lowercased(); func zahl(_ k: Int) -> Int? { Int(wort(k)) ?? marken[wort(k).lowercased()] }
            if w == "include" { lies(def: ort(wort(i + 1)), davor, &marken, tief + 1); i += 2; continue }
            if w == "define" { marken[wort(i + 1).lowercased()] = Int(wort(i + 2)); i += 3; continue }
            if w == "definetexture" { if zahl(i + 2) == 0 { setze(zahl(i + 1), wort(i + 7)) }; i += 8; continue }
            guard w == "{" else { i += 1; continue }
            // Ein Block. Gebraucht wird nur die Datei zur gewöhnlichen Palette 0, alles andere (Modelle, Glanz, Umfärbungen) wird überlesen
            let art = i > 1 ? t[i - 2].lowercased() : "", nr = zahl(i - 1); var offen = [["texture", "tile", "tilefromtexture"].contains(art)], direkt = art == "tilefromtexture"; i += 1
            while i < t.count, !offen.isEmpty {
                let w = t[i].lowercased()
                if w == "{" { offen.append(offen.last! && wort(i - 2).lowercased() == "pal" && zahl(i - 1) == 0); direkt = false } else if w == "}" { offen.removeLast(); direkt = art == "tilefromtexture" && offen.count == 1 }
                else if w == "file" || w == "name", offen.last!, direkt || offen.count == 2 { setze(nr, wort(i + 1)); i += 1 }
                i += 1
            }
        }
    }
    /// Zerlegt eine .def-Datei: Klammern stehen für sich, Anführungszeichen halten zusammen, Kommentare fallen weg
    static func worte(_ s: String) -> [String] {
        var z: [String] = [], w = "", zitat = false; let c = Array(s.unicodeScalars); var i = 0
        func ende() { if !w.isEmpty { z.append(w); w = "" } }
        while i < c.count {
            let a = c[i], b = i + 1 < c.count ? c[i + 1] : " "
            if zitat { if a == "\"" || a == "\n" { zitat = false; ende() } else { w.unicodeScalars.append(a) } }
            else if a == "/", b == "/" { ende(); while i < c.count, c[i] != "\n" { i += 1 }; continue }
            else if a == "/", b == "*" { ende(); i += 2; while i + 1 < c.count, !(c[i] == "*" && c[i + 1] == "/") { i += 1 }; i += 2; continue }
            else if a == "\"" { ende(); zitat = true } else if a == "{" || a == "}" { ende(); z.append(String(a)) }
            else if a.properties.isWhitespace { ende() } else { w.unicodeScalars.append(a) }
            i += 1
        }
        ende(); return z
    }

    // MARK: Bilder

    /// Hängt dem Bild den ersten Ersatz an, den das Paket kennt.
    func hdFuer(_ b: Bild, _ n: String...) -> Bild { var b = b; b.hd = n.compactMap { namen[$0] }.first; return b }
    func hexenWand(_ b: Bild, _ n: String, _ map: String) -> Bild { let n = n.lowercased().replacingOccurrences(of: "*", with: "#"); return hdFuer(b, "textures/\(map)/\(n)", "textures/\(map)/textures/\(n)", "\(map)/\(n)", "textures/\(n)", n, "=\(n)") }

    /// Die Bilddatei und ihre Endung. nil, wenn die Engine sie nicht lesen könnte oder ihr die Löcher des Originals fehlen.
    func datei(_ b: Bild, _ pal: Bytes) -> (Bytes, String)? {
        guard let p = b.hd, let (q, e) = bilder[p], let d = lies(q) else { return nil }
        let loch = b.px.contains { $0 < 0 }; var w = 0, h = 0
        switch e {
        case "png":
            guard d.count > 33, d.starts(with: [137, 80, 78, 71, 13, 10, 26, 10]) else { return nil }; w = Self.gross(d, 16); h = Self.gross(d, 20)
            if loch, d[25] == 0 || d[25] == 2 || d[25] == 3, !d.prefix(4096).contains(teil: Bytes("tRNS".utf8)) { return nil }
        case "tga": guard d.count > 18, [2, 3, 10].contains(d[2]), d[1] == 0, d[16] == 24 || d[16] == 32 || (d[2] == 3 && d[16] == 8), !loch || d[16] == 32 else { return nil }; w = d.u16(12); h = d.u16(14)
        default: guard !loch, d.starts(with: [0xff, 0xd8]) else { return nil }; (w, h) = Wolf.groesse(d)
        }
        guard w > 0, h > 0, w <= 4096, h <= 4096 else { return nil }
        if b.umgefaerbt != 0 { guard e == "png", let z = Self.rot(d, pal, ab: b.umgefaerbt) else { return nil }; genutzt.insert(p); return (z, "tga") }
        if !b.tafel.isEmpty { guard e == "png", let z = Self.getauscht(d, pal, b.tafel) else { return nil }; genutzt.insert(p); return (z, "tga") }
        if e == "tga", d[17] & 0x20 != 0 { guard let z = Self.gekippt(d) else { return nil }; genutzt.insert(p); return (z, e) }
        genutzt.insert(p); return (d, e)
    }
    /// Mittlere Helligkeit des Ersatzbildes, gerechnet wie Bild.helligkeit. nil, wenn das Original gilt.
    /// shortcut: nur mit ImageIO, unter Windows und im Browser zählt weiter das Original. Nachrüsten, wenn es dort einen Leser für JPEG gibt.
    func helligkeit(_ b: Bild, _ pal: Bytes) -> Float? {
        #if canImport(ImageIO)
        guard let p = b.hd else { return nil }; if let h = hell[p] { return h }
        guard let (d, _) = datei(b, pal), let q = CGImageSourceCreateWithData(Data(d) as CFData, nil),
              let i = CGImageSourceCreateThumbnailAtIndex(q, 0, [kCGImageSourceCreateThumbnailFromImageAlways: true, kCGImageSourceThumbnailMaxPixelSize: 64] as CFDictionary) else { return nil }
        var px = Bytes(repeating: 0, count: 32 * 32 * 4)
        guard px.withUnsafeMutableBytes({ z in CGContext(data: z.baseAddress, width: 32, height: 32, bitsPerComponent: 8, bytesPerRow: 128, space: i.colorSpace?.model == .rgb ? i.colorSpace! : CGColorSpaceCreateDeviceRGB(), bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue).map { $0.draw(i, in: CGRect(x: 0, y: 0, width: 32, height: 32)) } }) != nil else { return nil }
        var s: Float = 0, n: Float = 0; for i in stride(from: 0, to: px.count, by: 4) { s += 0.3 * Float(px[i]) + 0.59 * Float(px[i + 1]) + 0.11 * Float(px[i + 2]); n += Float(px[i + 3]) / 255 }
        guard n > 0 else { return nil }; hell[p] = s / n; return s / n
        #else
        return nil
        #endif
    }
    /// Die Engine liest TGA nur von unten nach oben. Was andersherum steht, wird entpackt und gewendet.
    static func gekippt(_ d: Bytes) -> Bytes? {
        let t = Int(d[16]) / 8, w = d.u16(12), h = d.u16(14); var o = 18 + Int(d[0]), px = Bytes(); px.reserveCapacity(w * h * t)
        while px.count < w * h * t {
            if d[2] != 10 { guard o + w * h * t <= d.count else { return nil }; px += d[o..<(o + w * h * t)]; break }
            guard o < d.count else { return nil }; let n = Int(d[o] & 127) + 1, gleich = d[o] > 127, l = gleich ? t : n * t; o += 1; guard o + l <= d.count else { return nil }
            for _ in 0..<(gleich ? n : 1) { px += d[o..<(o + l)] }; o += l
        }
        guard px.count == w * h * t else { return nil }
        var z = Bytes(d[..<18]); z[0] = 0; z[2] = d[2] == 3 ? 3 : 2; z[17] &= 0x0f; for y in (0..<h).reversed() { z += px[(y * w * t)..<((y + 1) * w * t)] }; return z
    }
    private static func gross(_ d: Bytes, _ o: Int) -> Int { Int(d[o] & 0x7f) << 24 | Int(d[o + 1]) << 16 | Int(d[o + 2]) << 8 | Int(d[o + 3]) }

    /// Der grüne Marine wird rot: Jedes Grün bekommt die Farbe, die an derselben Stelle in Dooms rotem Verlauf steht (wie `farben` beim Original), oder in dem, der `ab` darunter liegt.
    static func rot(_ d: Bytes, _ pal: Bytes, ab: Int = 0x50) -> Bytes? {
        guard let (w, h, alt) = png(d) else { return nil }; var px = alt
        let ziel = (0..<256).map { g in (0x70...0x7f).min { abs(Int(pal[$0 * 3 + 1]) - g) < abs(Int(pal[$1 * 3 + 1]) - g) }! - ab }
        for i in stride(from: 0, to: px.count, by: 4) { let r = Int(px[i]), g = Int(px[i + 1]), b = Int(px[i + 2]); if g * 10 > r * 11, g * 10 > b * 11 { for k in 0..<3 { px[i + k] = pal[ziel[g] * 3 + k] } } }
        return tga(w, h, px)
    }
    /// Farbtabelle von Blood: Jede Farbe wird zur nächsten der Palette, und an deren Stelle tritt, was die Tabelle dort nennt.
    static func getauscht(_ d: Bytes, _ pal: Bytes, _ tafel: Bytes) -> Bytes? {
        guard let (w, h, alt) = png(d) else { return nil }; var px = alt, neu: [Int: Int] = [:]
        for i in stride(from: 0, to: px.count, by: 4) where px[i + 3] > 0 {
            let c = [Int(px[i]), Int(px[i + 1]), Int(px[i + 2])], s = c[0] << 16 | c[1] << 8 | c[2]
            if neu[s] == nil { func fern(_ k: Int) -> Int { (0..<3).reduce(0) { let u = Int(pal[k * 3 + $1]) - c[$1]; return $0 + u * u } }; neu[s] = Int(tafel[(0..<255).min { fern($0) < fern($1) }!]) }   // 255 ist durchsichtig
            for k in 0..<3 { px[i + k] = pal[neu[s]! * 3 + k] }
        }
        return tga(w, h, px)
    }
    private static func tga(_ w: Int, _ h: Int, _ px: Bytes) -> Bytes {
        var z = Bytes([0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0]); z.le16(w); z.le16(h); z += [32, 8]; z.reserveCapacity(18 + px.count)
        for y in (0..<h).reversed() { for i in stride(from: y * w * 4, to: (y + 1) * w * 4, by: 4) { z.append(px[i + 2]); z.append(px[i + 1]); z.append(px[i]); z.append(px[i + 3]) } }
        return z
    }
    /// PNG mit 8 Bit je Kanal oder Palette, ohne Zeilensprung: rot, grün, blau, Deckung
    static func png(_ d: Bytes) -> (Int, Int, Bytes)? {
        guard d.count > 33, d[28] == 0, let k = [2: 3, 3: 1, 6: 4][Int(d[25])], d[24] == 8 else { return nil }
        let w = gross(d, 16), h = gross(d, 20); guard w > 0, h > 0, w <= 4096, h <= 4096 else { return nil }
        var o = 8, daten = Bytes(), farben = Bytes(), klar = Bytes()
        while o + 12 <= d.count { let l = gross(d, o); guard o + 12 + l <= d.count else { return nil }; let t = d[(o + 8)..<(o + 8 + l)]; switch d.name(o + 4, 4) { case "IDAT": daten += t; case "PLTE": farben = Bytes(t); case "tRNS": klar = Bytes(t); default: break }; o += 12 + l }
        let zeile = w * k; guard daten.count > 2, var r = Wolf.entpacke(Bytes(daten[2...]), (zeile + 1) * h) else { return nil }
        var z = Bytes(); z.reserveCapacity(w * h * 4)
        for y in 0..<h {
            let a = y * (zeile + 1) + 1, f = r[a - 1]; guard f < 5 else { return nil }
            for x in 0..<zeile {
                let l = x >= k ? Int(r[a + x - k]) : 0, u = y > 0 ? Int(r[a + x - zeile - 1]) : 0, s = x >= k && y > 0 ? Int(r[a + x - zeile - 1 - k]) : 0; var v = 0
                switch f { case 1: v = l; case 2: v = u; case 3: v = (l + u) / 2; case 4: let p = l + u - s, pl = abs(p - l), pu = abs(p - u), ps = abs(p - s); v = pl <= pu && pl <= ps ? l : pu <= ps ? u : s; default: break }
                r[a + x] = r[a + x] &+ UInt8(v)
            }
            for x in 0..<w { let q = a + x * k
                if k == 1 { let c = Int(r[q]); guard c * 3 + 2 < farben.count else { return nil }; z += farben[(c * 3)..<(c * 3 + 3)]; z.append(c < klar.count ? klar[c] : 255) } else { z += r[q..<(q + 3)]; z.append(k == 4 ? r[q + 3] : 255) } }
        }
        return (w, h, z)
    }
}
extension ArraySlice where Element == UInt8 { func contains(teil t: Bytes) -> Bool { indices.contains { $0 + t.count <= endIndex && self[$0..<($0 + t.count)].elementsEqual(t) } } }
extension Spiel {
    /// Schlüssel in Spieldaten.hd. nil: Für dieses Spiel gibt es keine HD-Pakete
    var hd: String? { [.doom: "doom", .duke: "duke", .hexen: "hexen", .blood: "blood"][self] }
}
