import Foundation

/// Archiv von Duke Nukem 3D (DUKE3D.GRP): Bilder, Klänge und Maps in einer Datei. Blood nutzt dieselbe Engine und dieselben Bildtafeln, siehe Blood.swift.
final class Duke {
    let palette: Bytes, titel: String, blut: Bool; var hd: HDPaket?
    private let dateien: [String: Bytes]; private var tafeln: [Int: (w: Int, h: Int, lage: Int, d: Bytes)] = [:]

    convenience init(_ d: Bytes) throws {
        guard d.name(0, 12) == "KenSilverman" else { throw ImportFehler(text: "This is not a GRP file.") }
        var o = 16 + 16 * d.i32(12), dateien: [String: Bytes] = [:]
        for i in 0..<max(0, d.i32(12)) { let e = 16 + 16 * i, l = d.i32(e + 12); dateien[d.name(e, 12).uppercased()] = try d.teil(o, l); o += l }
        guard let p = dateien["PALETTE.DAT"] else { throw ImportFehler(text: "Duke Nukem 3D: PALETTE.DAT is missing.") }
        try self.init(dateien, try p.teil(0, 768).map { UInt8(min(255, Int($0) * 255 / 63)) }, "Duke Nukem 3D")
    }
    init(_ dateien: [String: Bytes], _ palette: Bytes, _ titel: String, blut: Bool = false) throws {
        self.dateien = dateien; self.palette = palette; self.titel = titel; self.blut = blut
        for i in 0..<20 {
            guard let a = dateien[String(format: "TILES%03d.ART", i)] else { continue }
            let von = a.i32(8), n = a.i32(12) - von + 1; guard n > 0, n <= 4096 else { throw ImportFehler(text: "\(titel): damaged pictures.") }
            var q = 16 + 8 * n
            for k in 0..<n { let w = a.u16(16 + 2*k), h = a.u16(16 + 2*(n + k)); if w > 0, h > 0 { tafeln[von + k] = (w, h, a.i32(16 + 4*(n + k)), try a.teil(q, w * h)) }; q += w * h }
        }
    }
    func hat(_ n: String) -> Bool { dateien[n] != nil }
    func hat(bild n: Int) -> Bool { tafeln[n] != nil }
    var namen: Dictionary<String, Bytes>.Keys { dateien.keys }
    func lies(_ n: String) throws -> Bytes { guard let b = dateien[n] else { throw ImportFehler(text: "\(titel): \(n) is missing.") }; return b }

    /// Bild Nummer n. Der Ankerpunkt ist die Mitte plus der Versatz aus der Datei. Farbe 255 ist durchsichtig.
    func bild(_ n: Int) throws -> Bild {
        guard let t = tafeln[n] else { throw ImportFehler(text: "\(titel): picture \(n) is missing.") }
        var b = Bild(t.w, t.h); for x in 0..<t.w { for y in 0..<t.h { let p = t.d[x * t.h + y]; b.px[y * t.w + x] = p == 255 ? -1 : Int16(p) } }
        b.links = t.w / 2 + Int(Int8(truncatingIfNeeded: t.lage >> 8)); b.oben = t.h / 2 + Int(Int8(truncatingIfNeeded: t.lage >> 16)); return hd?.hdFuer(b, "\(n)") ?? b
    }
    /// Farben des Titelbilds: LOOKUP.DAT hat hinter den Farbtabeln fünf Paletten, die dritte gehört ihm.
    func titelfarben() throws -> Bytes { let l = try lies("LOOKUP.DAT"); return try l.teil(1 + 257 * Int(l.first ?? 0) + 2 * 768, 768).map { UInt8(min(255, Int($0) * 255 / 63)) } }
    func groesse(_ n: Int) -> (Int, Int) { tafeln[n].map { ($0.w, $0.h) } ?? (64, 64) }

    /// VOC: Kopf, dann Blöcke. Alle Klänge des Spiels sind 8 Bit, Mono.
    func klang(_ n: String) throws -> ([Float], Int) {
        if blut { return try blutKlang(n) }; let b = try lies(n + ".VOC"); var o = b.u16(20), rate = 11025, aus: [Float] = []
        while o + 4 <= b.count, b[o] != 0 {
            let l = b.i32(o) >> 8 & 0xffffff, kopf = b[o] == 1 ? 2 : b[o] == 9 ? 12 : -1
            if kopf > 0, l > kopf { rate = kopf == 2 ? 1_000_000 / max(1, 256 - Int(b[o + 4])) : b.i32(o + 4); aus += b[(o + 4 + kopf)..<min(b.count, o + 4 + l)].map { (Float($0) - 128) / 128 } }
            o += 4 + l
        }
        guard !aus.isEmpty else { throw ImportFehler(text: "Duke Nukem 3D: damaged sound \(n).") }; return (aus, rate)
    }

    /// Himmel: acht Tafeln nebeneinander ergeben einen Rundblick. Reihenfolge wie pskyoff im Original.
    func himmel(_ n: Int) throws -> Bild {
        let folge = blut ? Array(0..<16) : n == 89 ? [1, 2, 1, 3, 4, 0, 2, 3] : n == 80 ? [0, 1, 2, 3, 2, 0, 1, 0] : [0, 0, 0, 0, 0, 0, 0, 0], t = try folge.map { try bild(n + $0) }
        var z = Bild(t[0].w * t.count, t[0].h); for (i, b) in t.enumerated() { for y in 0..<z.h { for x in 0..<b.w { z.px[y * z.w + i * b.w + x] = b.px[y * b.w + x] } } }
        return z
    }
}
