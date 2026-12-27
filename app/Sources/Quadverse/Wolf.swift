import Foundation
#if canImport(simd)
import simd
#endif

/// pk3-Dateien von Spielen, die auf Quake 3 beruhen: Enemy Territory und Elite Force II. Die von Quake 3 liest die Engine selbst, hier muss der Importer hinein.
final class Wolf {
    private(set) var inhalt: [String: (paket: URL, ort: Int, gepackt: Int, lang: Int, art: Int)] = [:]
    let kurz: String, titel: String; private var skripte: [String: String]?

    init(_ u: URL) throws {
        kurz = "et"; titel = Spiel.et.titel; guard let f = fopen(u.path, "rb") else { throw ImportFehler(text: "\(u.lastPathComponent) is missing.") }; fseek(f, 0, SEEK_END); let n = Int(ftell(f)); fclose(f); try dazu(u, 0, n)
    }
    /// Mehrere Pakete, auch mitten in einem CD-Abbild. Die hinteren gehen vor.
    init(_ pakete: [(u: URL, ab: Int, lang: Int)], _ kurz: String, _ titel: String) throws { self.kurz = kurz; self.titel = titel; for p in pakete { try dazu(p.u, p.ab, p.lang) } }

    private func dazu(_ u: URL, _ ab: Int, _ n: Int) throws {
        let l = min(n, 65557); guard let e = stueck(u, ab + n - l, l), let q = stride(from: l - 22, through: 0, by: -1).first(where: { e.i32($0) == 0x06054b50 }), let v = stueck(u, ab + e.i32(q + 16), e.i32(q + 12)) else { throw ImportFehler(text: "\(u.lastPathComponent) is damaged.") }
        var o = 0
        while v.i32(o) == 0x02014b50 {
            let a = v.u16(o + 28); inhalt[Self.sauber(v.name(o + 46, a))] = (u, ab + v.i32(o + 42), v.i32(o + 20), v.i32(o + 24), v.u16(o + 10)); o += 46 + a + v.u16(o + 30) + v.u16(o + 32)
        }
    }
    /// pak0.pk3 im gewählten Ordner oder in etmain darunter
    static func pak(_ o: URL) -> URL { [o, o.appending(path: "etmain")].map { $0.appending(path: "pak0.pk3") }.first { FileManager.default.fileExists(atPath: $0.path) } ?? o.appending(path: "pak0.pk3") }
    /// Die Daten schreiben Namen uneinheitlich: Groß und klein, verkehrte Schrägstriche, einer am Anfang.
    static func sauber(_ n: String) -> String { let s = n.lowercased().replacingOccurrences(of: "\\", with: "/").replacingOccurrences(of: "//", with: "/"); return s.hasPrefix("/") ? String(s.dropFirst()) : s }
    static func ohneEndung(_ n: String) -> String { let s = sauber(n); return s.lastIndex(of: ".").map { String(s[..<$0]) } ?? s }
    func hat(_ n: String) -> Bool { inhalt[n] != nil }
    func lies(_ n: String) throws -> Bytes {
        guard let e = inhalt[Self.sauber(n)], let k = stueck(e.paket, e.ort, 30), k.i32(0) == 0x04034b50, let b = stueck(e.paket, e.ort + 30 + k.u16(26) + k.u16(28), e.gepackt) else { throw ImportFehler(text: "\(titel): \(n) is missing.") }
        if e.art == 0 { return b }
        guard e.art == 8, let z = Self.entpacke(b, e.lang) else { throw ImportFehler(text: "\(titel): \(n) is damaged.") }; return z
    }
    /// Bilddatei zu einem Namen ohne Endung. Die Engine liest beide Arten, deshalb wandert die Datei unverändert in den Import.
    func bild(_ n: String) -> String? { let s = Self.ohneEndung(n); return [".tga", ".jpg", ".dds"].map { s + $0 }.first(where: hat) }
    /// Breite und Höhe aus dem Kopf der Datei
    static func groesse(_ b: Bytes) -> (Int, Int) {
        if b.starts(with: Bytes("DDS ".utf8)) { return (b.i32(16), b.i32(12)) }
        guard b.starts(with: [0xff, 0xd8]) else { return (b.u16(12), b.u16(14)) }
        var o = 2; while o + 9 < b.count, b[o] == 0xff { let m = b[o + 1]; if m >= 0xc0, m <= 0xcf, m != 0xc4, m != 0xc8, m != 0xcc { return (Int(b[o + 7]) << 8 | Int(b[o + 8]), Int(b[o + 5]) << 8 | Int(b[o + 6])) }; o += 2 + Int(b[o + 2]) << 8 + Int(b[o + 3]) }
        return (0, 0)
    }
    /// Unkomprimiertes TGA als Bildpunkte rot, grün, blau, Deckung, von oben nach unten
    static func tga(_ b: Bytes) throws -> (w: Int, h: Int, px: Bytes) {
        let w = b.u16(12), h = b.u16(14), t = Int(b.count > 17 ? b[16] : 0) / 8, o = 18 + Int(b.first ?? 0); guard b.count > 17, b[2] == 2, t == 3 || t == 4, w > 0, h > 0, w <= 4096, h <= 4096, o + w * h * t <= b.count else { throw ImportFehler(text: "Enemy Territory: a picture is damaged.") }
        var z = Bytes(); z.reserveCapacity(w * h * 4); let oben = b[17] & 0x20 != 0
        for y in 0..<h { for x in 0..<w { let q = o + ((oben ? y : h - 1 - y) * w + x) * t; z.append(b[q + 2]); z.append(b[q + 1]); z.append(b[q]); z.append(t == 4 ? b[q + 3] : 255) } }
        return (w, h, z)
    }
    /// Rumpf eines Shaders, je Zeile ein Befehl oder eine Klammer. nil, wenn ihn kein Skript kennt
    func skript(_ n: String) -> String? {
        if let s = skripte { return s[n] }
        var s: [String: String] = [:]
        for d in inhalt.keys.sorted() where (d.hasPrefix("scripts/") || d.hasPrefix("shaders/")) && d.hasSuffix(".shader") {
            guard let b = try? lies(d) else { continue }; var t = "", tief = 0, name = "", rumpf = ""
            for z in String(decoding: b, as: UTF8.self).split(whereSeparator: \.isNewline) { let k = z.range(of: "//").map { z[..<$0.lowerBound] } ?? z[...]; t += k.replacingOccurrences(of: "{", with: "\n{\n").replacingOccurrences(of: "}", with: "\n}\n") + "\n" }
            while let a = t.range(of: "/*") { t.removeSubrange(a.lowerBound..<(t.range(of: "*/", range: a.upperBound..<t.endIndex)?.upperBound ?? t.endIndex)) }
            var aus = false   // Elite Force II kennt Fassungen für alte Grafikkarten: Licht nur in den Ecken, zwei Bilder in einem Schritt
            for z in t.split(separator: "\n") {
                let z = z.trimmingCharacters(in: .whitespaces); if z.isEmpty { continue }
                if kurz == "ef", let a = z.lowercased().split(whereSeparator: \.isWhitespace).first, a == "if" || a == "endif" { aus = a == "if" && ["vertexlight", "mtex", "nodetail"].contains(z.lowercased().split(whereSeparator: \.isWhitespace).last!); continue }; if aus { continue }
                if z == "{" { tief += 1; if tief == 1 { rumpf = ""; continue } }
                if z == "}" { tief -= 1; if tief <= 0 { tief = 0; if s[name] == nil { s[name] = rumpf }; continue } }
                if tief == 0 { name = Self.sauber(String(z.split(whereSeparator: \.isWhitespace)[0])) } else { rumpf += z + "\n" }
            }
        }
        skripte = s; return s[n]
    }
    /// Textdateien, die Flächen eines Modells Bilder zuordnen
    func haut(_ n: String) throws -> [String: String] {
        Dictionary(String(decoding: try lies(n), as: UTF8.self).split(whereSeparator: \.isNewline).compactMap { z in let t = z.split(separator: ",", maxSplits: 1).map { $0.trimmingCharacters(in: .whitespaces) }; return t.count == 2 ? (t[0].lowercased(), Self.sauber(t[1].replacingOccurrences(of: "\"", with: ""))) : nil }) { a, _ in a }
    }

    /// Deflate, wie in jeder zip-Datei
    static func entpacke(_ b: Bytes, _ lang: Int) -> Bytes? {
        guard lang >= 0, lang < 1 << 28 else { return nil }
        struct Baum {   // Codes bis 9 Bit stehen in einer Tafel, längere werden Bit für Bit gesucht
            var zahl = [Int](repeating: 0, count: 16), zeichen: [Int] = [], tafel = [UInt16](repeating: 0, count: 512)
            init(_ l: ArraySlice<UInt8>) {
                for x in l { zahl[Int(x)] += 1 }; zahl[0] = 0; var ab = [Int](repeating: 0, count: 17), code = ab; for i in 1..<16 { ab[i + 1] = ab[i] + zahl[i]; code[i + 1] = (code[i] + zahl[i]) << 1 }
                zeichen = [Int](repeating: 0, count: l.count)
                for (s, x) in l.enumerated() where x > 0 {
                    let n = Int(x); zeichen[ab[n]] = s; ab[n] += 1; let c = code[n]; code[n] += 1; if n > 9 { continue }
                    var r = 0; for i in 0..<n where c >> i & 1 != 0 { r |= 1 << (n - 1 - i) }; if r < 512 { for i in stride(from: r, to: 512, by: 1 << n) { tafel[i] = UInt16(s << 4 | n) } }
                }
            }
        }
        let laengen = [3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258], lz = [0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0]
        let weiten = [1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577]
        var z = Bytes(repeating: 0, count: lang), n = 0
        let gut: Bool = b.withUnsafeBufferPointer { q in z.withUnsafeMutableBufferPointer { z in
            var o = 0, puffer: UInt32 = 0, voll = 0
            func fuelle() { while voll <= 16 { puffer |= UInt32(o < q.count ? q[o] : 0) << UInt32(voll); o += 1; voll += 8 } }
            func bits(_ k: Int) -> Int { if k == 0 { return 0 }; fuelle(); let v = Int(puffer & (1 << UInt32(k) - 1)); puffer >>= UInt32(k); voll -= k; return v }
            func zeichen(_ t: Baum) -> Int {
                fuelle(); let e = Int(t.tafel[Int(puffer & 511)]); if e > 0 { puffer >>= UInt32(e & 15); voll -= e & 15; return e >> 4 }
                var code = 0, erst = 0, ab = 0; for l in 1..<16 { code |= Int(puffer & 1); puffer >>= 1; voll -= 1; let c = t.zahl[l]; if code - c < erst { return t.zeichen[ab + code - erst] }; ab += c; erst = (erst + c) << 1; code <<= 1 }
                return -1
            }
            let festL = Baum((Bytes(repeating: 8, count: 144) + Bytes(repeating: 9, count: 112) + Bytes(repeating: 7, count: 24) + Bytes(repeating: 8, count: 8))[...]), festW = Baum(Bytes(repeating: 5, count: 30)[...])
            while true {
                let letzter = bits(1), art = bits(2)
                if art == 0 {
                    puffer = 0; o -= voll / 8; voll = 0; guard o + 4 <= q.count else { return false }; let l = Int(q[o]) | Int(q[o + 1]) << 8; o += 4; guard o + l <= q.count, n + l <= z.count else { return false }
                    for i in 0..<l { z[n + i] = q[o + i] }; o += l; n += l
                } else if art == 3 { return false } else {
                    var tl = festL, tw = festW
                    if art == 2 {
                        let hl = bits(5) + 257, hw = bits(5) + 1, hc = bits(4) + 4; var k = Bytes(repeating: 0, count: 19); for i in 0..<hc { k[[16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15][i]] = UInt8(bits(3)) }
                        let t = Baum(k[...]); var l = Bytes(); while l.count < hl + hw { let s = zeichen(t); if s < 0 { return false }; if s < 16 { l.append(UInt8(s)) } else { if s == 16 && l.isEmpty { return false }; let w = s == 16 ? l[l.count - 1] : 0; l += Bytes(repeating: w, count: s == 16 ? 3 + bits(2) : s == 17 ? 3 + bits(3) : 11 + bits(7)) } }
                        guard l.count == hl + hw else { return false }; tl = Baum(l[..<hl]); tw = Baum(l[hl...])
                    }
                    while true {
                        let s = zeichen(tl); if s == 256 { break }; if s < 0 || s > 285 { return false }
                        if s < 256 { guard n < z.count else { return false }; z[n] = UInt8(s); n += 1; continue }
                        let l = laengen[s - 257] + bits(lz[s - 257]), d = zeichen(tw); guard d >= 0, d < 30 else { return false }
                        let w = weiten[d] + bits(max(0, d / 2 - 1)); guard w <= n, n + l <= z.count else { return false }
                        for i in 0..<l { z[n + i] = z[n + i - w] }; n += l
                    }
                }
                if o - voll / 8 > q.count { return false }; if letzter == 1 { return n == z.count }
            }
        } }
        return gut ? z : nil
    }

    // MARK: Modelle

    /// MD3 und MDC: Flächen mit allen Bildern und die Haltepunkte je Bild
    struct Netz {
        var flaechen: [(name: String, shader: String, st: [(Float, Float)], tri: [Int], bilder: [[V3]])] = [], punkte: [[String: Pose]] = []
    }
    private var netze: [String: Netz] = [:]
    /// Die Engine nimmt die gepackte Fassung (.mdc), wenn es sie gibt.
    func netz(_ name: String) throws -> Netz {
        let s = Self.ohneEndung(name); if let n = netze[s] { return n }
        let b = try lies(hat(s + ".mdc") ? s + ".mdc" : s + ".md3"), c = b.starts(with: Bytes("IDPC".utf8)); guard c || b.starts(with: Bytes("IDP3".utf8)) else { throw ImportFehler(text: "Enemy Territory: \(name) is damaged.") }
        let bilder = b.i32(76), zp = b.i32(80), zf = b.i32(84), op = b.i32(c ? 100 : 96), on = b.i32(96); var o = b.i32(c ? 104 : 100), z = Netz(); guard bilder > 0, bilder < 1025, zp < 65, zf < 65 else { throw ImportFehler(text: "Enemy Territory: \(name) is damaged.") }
        func v(_ q: Int) -> V3 { V3(b.f32(q), b.f32(q + 4), b.f32(q + 8)) }
        for f in 0..<bilder { var p: [String: Pose] = [:]; for i in 0..<zp {
            if c { let q = op + 12 * (f * zp + i), w = V3(Float(b.i16(q + 6)), Float(b.i16(q + 8)), Float(b.i16(q + 10))) * 360 / 32700; p[b.name(on + 64 * i, 64).lowercased()] = Pose(q: simd_quatf(Self.achsen(w).transpose), t: V3(Float(b.i16(q)), Float(b.i16(q + 2)), Float(b.i16(q + 4))) / 64) }
            else { let q = op + 112 * (f * zp + i); p[b.name(q, 64).lowercased()] = Pose(q: simd_quatf(simd_float3x3(columns: (v(q + 76), v(q + 88), v(q + 100)))), t: v(q + 64)) }
        }; z.punkte.append(p) }
        for _ in 0..<zf {
            let k = (0..<14).map { b.i32(o + 68 + 4 * $0) }, zs = c ? k[3] : k[2], ze = c ? k[4] : k[3], zt = c ? k[5] : k[4], (ot, os, oe, op) = c ? (k[6], k[7], k[8], k[9]) : (k[5], k[6], k[7], k[8]); guard ze >= 0, ze <= 4096, zt >= 0, zt <= 8192 else { throw ImportFehler(text: "Enemy Territory: \(name) is damaged.") }
            func ecken(_ q: Int) -> [V3] { (0..<ze).map { let r = o + q + 8 * $0; return V3(Float(b.i16(r)), Float(b.i16(r + 2)), Float(b.i16(r + 4))) / 64 } }
            var alle: [[V3]]
            if c {
                let grund = (0..<k[2]).map { ecken(op + 8 * ze * $0) }
                alle = (0..<bilder).map { f in var p = grund[max(0, min(grund.count - 1, b.i16(o + k[11] + 2 * f)))]; let d = b.i16(o + k[12] + 2 * f); if d >= 0 { for i in 0..<ze { let r = o + k[10] + 4 * (d * ze + i); if r + 2 < b.count { p[i] += (V3(Float(b[r]), Float(b[r + 1]), Float(b[r + 2])) - 127) * 0.05 } } }; return p }
            } else { alle = (0..<bilder).map { ecken(op + 8 * ze * $0) } }
            z.flaechen.append((b.name(o + 4, 64).lowercased(), zs > 0 ? Self.sauber(b.name(o + os, 64)) : "", (0..<ze).map { (b.f32(o + oe + 8 * $0), b.f32(o + oe + 8 * $0 + 4)) }, (0..<zt * 3).map { max(0, min(ze - 1, b.i32(o + ot + 4 * $0))) }, alle)); o += c ? k[13] : k[9]
        }
        netze[s] = z; return z
    }
    /// Winkel in Grad (Neigung, Drehung, Rollen), Zeilen: vorn, links, oben
    static func achsen(_ w: V3) -> simd_float3x3 {
        let a = w * .pi / 180, sp = sin(a.x), cp = cos(a.x), sy = sin(a.y), cy = cos(a.y), sr = sin(a.z), cr = cos(a.z)
        return simd_float3x3(rows: [V3(cp * cy, cp * sy, -sp), V3(sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, sr * cp), V3(cr * sp * cy + sr * sy, cr * sp * sy - sr * cy, cr * cp)])
    }
    /// Lage aller Knochen in einem Bild einer Bewegung (MDX). Beine und Rumpf zeigen hier immer dasselbe Bild.
    func knochen(_ b: Bytes, _ bild: Int) throws -> [Pose] {
        let nf = b.i32(72), nb = b.i32(76), ob = b.i32(84), je = 52 + 12 * nb, o = b.i32(80) + je * bild; guard bild < nf, nb < 129, o + je <= b.count else { throw ImportFehler(text: "Enemy Territory: the animation is damaged.") }
        var z: [Pose] = []; let g: Float = 360 / 65536
        for k in 0..<nb {
            let q = o + 52 + 12 * k, m = Self.achsen(V3(Float(b.i16(q)), Float(b.i16(q + 2)), Float(b.i16(q + 4))) * g), r = Self.achsen(V3(Float(b.i16(q + 8)), Float(b.i16(q + 10)), 0) * g), v = b.i32(ob + 80 * k + 64)
            let ort = v < 0 || v >= k ? V3(b.f32(o + 40), b.f32(o + 44), b.f32(o + 48)) : z[v].t + V3(r.columns.0.x, r.columns.1.x, r.columns.2.x) * b.f32(ob + 80 * k + 72); z.append(Pose(q: simd_quatf(m), t: ort))
        }
        return z
    }
    /// Körper am Skelett (MDM) in den verlangten Lagen, dazu seine Haltepunkte
    func koerper(_ name: String, _ lagen: [[Pose]]) throws -> Netz {
        let b = try lies(name); var o = b.i32(84), z = Netz(); guard b.starts(with: Bytes("MDMW".utf8)), b.i32(80) < 33, b.i32(88) < 129 else { throw ImportFehler(text: "Enemy Territory: \(name) is damaged.") }
        for _ in 0..<b.i32(80) {
            let ze = b.i32(o + 144), zt = b.i32(o + 152), ot = b.i32(o + 156); var q = o + b.i32(o + 148), st: [(Float, Float)] = [], p = [[V3]](repeating: [], count: lagen.count); guard ze <= 4096, zt <= 8192 else { throw ImportFehler(text: "Enemy Territory: \(name) is damaged.") }
            for _ in 0..<ze {
                st.append((b.f32(q + 12), b.f32(q + 16))); let n = b.i32(q + 20); guard n > 0, n < 17 else { throw ImportFehler(text: "Enemy Territory: \(name) is damaged.") }
                for (i, l) in lagen.enumerated() { var s = V3(); for j in 0..<n { let r = q + 24 + 20 * j, k = b.i32(r); if l.indices.contains(k) { s += l[k].act(V3(b.f32(r + 8), b.f32(r + 12), b.f32(r + 16))) * b.f32(r + 4) } }; p[i].append(s) }
                q += 24 + 20 * n
            }
            z.flaechen.append((b.name(o + 4, 64).lowercased(), Self.sauber(b.name(o + 68, 64)), st, (0..<zt * 3).map { max(0, min(ze - 1, b.i32(o + ot + 4 * $0))) }, p)); o += b.i32(o + 172)
        }
        o = b.i32(92); z.punkte = Array(repeating: [:], count: lagen.count)
        for _ in 0..<b.i32(88) {
            func v(_ q: Int) -> V3 { V3(b.f32(q), b.f32(q + 4), b.f32(q + 8)) }
            let k = b.i32(o + 100), eigen = Pose(q: simd_quatf(simd_float3x3(columns: (v(o + 64), v(o + 76), v(o + 88)))), t: v(o + 104)); for (i, l) in lagen.enumerated() where l.indices.contains(k) { z.punkte[i][b.name(o, 64).lowercased()] = l[k] * eigen }; o += b.i32(o + 124)
        }
        return z
    }
}
