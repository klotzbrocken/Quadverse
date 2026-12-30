import Foundation

/// Blood (1997) läuft auf der Engine von Duke Nukem 3D. Bilder und Aufbau der Maps sind gleich, der Rest steckt in zwei eigenen Archiven (BLOOD.RFF, SOUNDS.RFF),
/// teilweise verschleiert. Hier wird daraus ein `Duke`, und eine Map wird in dessen Format übersetzt.
extension Duke {
    convenience init(blood ordner: URL) throws {
        let da = Dictionary(((try? FileManager.default.contentsOfDirectory(atPath: ordner.path)) ?? []).map { ($0.uppercased(), ordner.appending(path: $0)) }) { a, _ in a }
        func lies(_ n: String) throws -> Bytes { guard let u = da[n] else { throw ImportFehler(text: "Blood: \(n) is missing.") }; return Bytes(try Data(contentsOf: u)) }
        var d = try Self.rff(lies("BLOOD.RFF")); d.merge(try Self.rff(lies("SOUNDS.RFF"))) { a, _ in a }
        for n in da.keys where n.hasPrefix("TILES") && n.hasSuffix(".ART") { d[n] = try lies(n) }
        guard let p = d["BLOOD.PAL"], p.count >= 768 else { throw ImportFehler(text: "Blood: BLOOD.PAL is missing.") }
        try self.init(d, Array(p[..<768]), "Blood", blut: true)
    }

    /// Archiv: Kopf, Dateien, am Ende das Verzeichnis. Ab Fassung 3 ist das Verzeichnis mit einem mitlaufenden Schlüssel verschleiert, bei markierten Dateien auch der Anfang.
    private static func rff(_ b: Bytes) throws -> [String: Bytes] {
        let neu = b.u16(4) >= 0x300, o = b.i32(8), n = b.i32(12); guard b.name(0, 3) == "RFF", o > 0, n > 0, n < 100_000 else { throw ImportFehler(text: "Blood: this is not an RFF archive.") }
        var v = try b.teil(o, 48 * n), aus: [String: Bytes] = [:]
        if neu { let k = (o + (b.u16(4) & 255) * o) & 0xffff; for i in v.indices { v[i] ^= UInt8(truncatingIfNeeded: (k + i) >> 1) } }
        for i in 0..<n {
            let e = 48 * i; var d = try b.teil(v.i32(e + 16), v.i32(e + 20)); if v[e + 32] & 16 != 0 { for j in 0..<min(256, d.count) { d[j] ^= UInt8(j >> 1) } }
            let art = v.name(e + 33, 3).uppercased(); aus["\(v.name(e + 36, 8).uppercased()).\(art)"] = d; if art == "SFX" { aus["#\(v.i32(e + 44))"] = Bytes(v.name(e + 36, 8).uppercased().utf8) }   // Maps nennen Klänge nach Nummer
        }
        return aus
    }
    /// SFX: Lautstärke, Tonhöhe, Streuung, Format, Schleife und der Name der Aufnahme (RAW, 8 Bit ohne Vorzeichen, Stille ist 128)
    func blutKlang(_ n: String) throws -> ([Float], Int) {
        let s = try lies(n + ".SFX"), r = try lies(s.name(20, s.count - 20).uppercased() + ".RAW"), hoehe = Double(s.i32(4)) / 65536
        guard !r.isEmpty else { throw ImportFehler(text: "Blood: sound \(n) is empty.") }
        return (r.map { (Float($0) - 128) / 128 }, Int((s.i32(12) == 5 ? 22050 : 11025) * (hoehe > 0.1 && hoehe < 4 ? hoehe : 1)))
    }

    /// Bild mit einer der Farbtabellen (PLU) des Spiels, die Maps nennen sie nach Nummer. Die erste Zeile ist volle Helligkeit.
    func bild(_ n: Int, farben k: Int) throws -> Bild {
        var b = try bild(n); guard k > 0, k < Self.farbtafeln.count else { return b }; let t = try lies(Self.farbtafeln[k] + ".PLU").teil(0, 256)
        b.px = b.px.map { $0 < 0 ? $0 : Int16(t[Int($0)]) }; b.tafel = t; return b
    }
    private static let farbtafeln = ["NORMAL", "SATURATE", "BEAST", "TOMMY", "SPIDER3", "GRAY", "GRAYISH", "SPIDER1", "SPIDER2", "FLAME", "COLD", "P1", "P2", "P3", "P4"]

    /// Waffen in der Hand sind kleine Trickfilme (QAV) aus bis zu acht Bildern je Schritt, gesetzt auf einem Schirm von 320 x 200. Links und rechts bleiben 100 Punkte mehr stehen, sonst wäre die Faust der Voodoo-Puppe auf breiten Schirmen abgeschnitten. Zurück kommt ein fertiges Bild je Schritt.
    func film(_ n: String) throws -> [Bild] {
        let q = try lies(n + ".QAV"), rand = 100, breit = 320 + 2 * rand, x0 = q.i32(20) + rand, y0 = q.i32(24)
        return try (0..<max(0, q.i32(8))).map { k in
            var z = Bild(breit, 200)
            for t in 0..<8 {
                let o = 48 + 204 * k + 24 * t; guard o + 24 <= q.count, q.i32(o) > 0, hat(bild: q.i32(o)) else { continue }
                let b = try bild(q.i32(o)), art = q.i32(o + 16), eckig = art & 16 != 0, m = Double(q.i32(o + 12)) / 65536, w = eckig ? 0 : Double(q.u16(o + 22) & 2047) * .pi / 1024, c = cos(w), s = sin(w)
                let mx = Double(x0 + q.i32(o + 4)), my = Double(y0 + q.i32(o + 8)), ax = eckig ? 0 : Double(b.links), ay = eckig ? 0 : Double(b.oben); guard m > 0.01 else { continue }
                for y in 0..<200 { for x in 0..<breit {
                    let dx = (Double(x) + 0.5 - mx) / m, dy = (Double(y) + 0.5 - my) / m, u = Int((dx * c + dy * s + ax).rounded(.down)), v = Int((dy * c - dx * s + ay).rounded(.down))
                    if u >= 0, v >= 0, u < b.w, v < b.h, b.px[v * b.w + u] >= 0 { z.px[y * breit + x] = b.px[v * b.w + u] }
                } }
            }
            let da = z.px.indices.filter { z.px[$0] >= 0 }; guard let a = da.first else { return Bild(1, 1) }   // leere Hand
            let x1 = da.map { $0 % breit }.min()!, x2 = da.map { $0 % breit }.max()!, y1 = a / breit, y2 = da.last! / breit
            var e = Bild(x2 - x1 + 1, y2 - y1 + 1); for y in 0..<e.h { for x in 0..<e.w { e.px[y * e.w + x] = z.px[(y + y1) * breit + x + x1] } }; e.links = rand - x1; e.oben = -y1; return e
        }
    }
    /// Schrift (QFN): je Zeichen Ort, Breite, Höhe, Vorschub und Lage. Alle Zeichen kommen gleich hoch zurück, damit sie auf einer Linie stehen.
    /// Ab Fassung 1.21 (One Unit Whole Blood, Fresh Supply) fehlen die QFN, dort sind die Zeichen gewöhnliche Bilder ab der Nummer `ab` für das Leerzeichen. Ihr Versatz zählt nicht, alle beginnen oben.
    func schrift(_ n: String, ab: Int) throws -> [Int: Bild] {
        guard hat(n + ".QFN") else {
            let alle = try (33..<127).filter { hat(bild: ab + $0 - 32) }.map { ($0, try bild(ab + $0 - 32)) }; guard let hoch = alle.map(\.1.h).max() else { throw ImportFehler(text: "Blood: the font is missing. Versions from 1.21 on need TILES016.ART in the same folder.") }
            return Dictionary(uniqueKeysWithValues: alle.map { c, q in var b = Bild(q.w, hoch); b.px.replaceSubrange(0..<q.px.count, with: q.px); return (c, b) })
        }
        let q = try lies(n + ".QFN"), leer = q[16]; var aus: [Int: Bild] = [:]
        func z(_ c: Int) -> (o: Int, w: Int, h: Int, vor: Int, y: Int) { let e = 32 + 8 * c; return (2080 + q.i32(e), Int(q[e + 4]), Int(q[e + 5]), Int(q[e + 6]), Int(Int8(bitPattern: q[e + 7]))) }
        guard q.count > 2080 else { throw ImportFehler(text: "Blood: font \(n) is damaged.") }
        let alle = (33..<127).map { ($0, z($0)) }.filter { $0.1.w > 0 && $0.1.h > 0 && $0.1.o + $0.1.w * $0.1.h <= q.count }, oben = alle.map(\.1.y).min() ?? 0, hoch = (alle.map { $0.1.y + $0.1.h }.max() ?? 1) - oben
        for (c, e) in alle { var b = Bild(max(e.w, e.vor), hoch); for x in 0..<e.w { for y in 0..<e.h { let p = q[e.o + x * e.h + y]; if p != leer, p != 255 { b.px[(y + e.y - oben) * b.w + x] = Int16(p) } } }; aus[c] = b }
        return aus
    }

    static let aufzug = 9000, ware = 20000   // Marke eines Aufzugs, erstes Bild der Waren, beide nur hier vergeben
    /// Fundstücke nach ihrer Art im Original und was dafür in Quadverse liegt
    static let blutWaren: [Int: (String, Int?)] = Dictionary(uniqueKeysWithValues: ([
        (41, "weapon_shotgun", nil), (42, "weapon_machinegun", nil), (43, "ammo_bullets", 12), (44, "weapon_railgun", nil), (70, "weapon_railgun", nil), (45, "weapon_plasmagun", nil), (46, "weapon_rocketlauncher", nil), (50, "weapon_bfg", nil),
        (60, "weapon_lightning", nil), (62, "weapon_grenadelauncher", nil), (63, "ammo_grenades", 5), (64, "ammo_grenades", 1), (65, "ammo_grenades", 1), (66, "ammo_bfg", 15), (67, "ammo_shells", 4), (68, "ammo_shells", 15), (69, "ammo_bullets", 15), (72, "ammo_bullets", 100),
        (73, "ammo_cells", 25), (76, "ammo_bullets", 12), (79, "ammo_rockets", 5), (107, "item_health_large", nil), (108, "item_health", nil), (109, "item_health", 20), (110, "item_health_mega", nil), (117, "item_quad", nil),
        (140, "item_armor_combat", nil), (141, "item_armor_combat", nil), (142, "item_armor_combat", nil), (143, "item_armor_combat", nil), (144, "item_armor_body", nil)] as [(Int, String, Int?)]).map { (ware + $0.0, ($0.1, $0.2)) })

    /// Eine Map (Fassung 7, mit den Kartenteilen verschlüsselt) im Format von Duke Nukem 3D. Türen stehen offen, Aufzüge bekommen eine Marke.
    func blutKarte(_ n: String) throws -> Bytes {
        let m = try lies(n + ".MAP"); func kaputt() -> ImportFehler { .init(text: "Blood: \(n) is damaged.") }
        guard m.name(0, 3) == "BLM", m.count > 200 else { throw kaputt() }
        let zu = m.u16(4) >> 8 == 7; func klar(_ o: Int, _ l: Int, _ k: Int) throws -> Bytes { var b = try m.teil(o, l); if zu { for i in b.indices { b[i] ^= UInt8(truncatingIfNeeded: k + i) } }; return b }
        let geheim = 0x7474614d, kopf = try klar(6, 37, geheim), rev = kopf.i32(27), anzahl = [kopf.u16(31), kopf.u16(33), kopf.u16(35)]; var o = 43, mehr = [60, 24, 56]
        if zu { let k = try klar(o, 128, anzahl[1]); mehr = [k.i32(0x48), k.i32(0x44), k.i32(0x40)]; o += 128 }
        guard mehr.allSatisfy({ (0...512).contains($0) }), kopf.i16(16) >= 0, kopf.i16(16) < 8 else { throw kaputt() }; o += 2 << kopf.i16(16)   // Reihenfolge der Himmelstafeln
        func liste(_ k: Int, _ breit: Int, _ schluessel: Int) throws -> [(Bytes, Bytes)] { try (0..<anzahl[k]).map { _ in   // auf manche Einträge folgt ein zweiter mit dem Verhalten
            let b = try klar(o, breit, schluessel); o += breit; guard b.i16(breit - 2) > 0 else { return (b, []) }; let x = try m.teil(o, mehr[k]); o += mehr[k]; return (b, x) } }
        var sektoren = try liste(0, 40, rev * 40), waende = try liste(1, 32, rev * 40 | geheim), dinge = try liste(2, 44, rev * 44 | geheim)
        func setze(_ b: inout Bytes, _ o: Int, _ v: Int, _ l: Int = 4) { for i in 0..<l { b[o + i] = UInt8(truncatingIfNeeded: v >> (8 * i)) } }
        // Einzelne Sektoren ohne Verbindung sind Schriftzüge und Schaltkästen am Rand
        var gruppe = Array(sektoren.indices); func kern(_ i: Int) -> Int { var i = i; while gruppe[i] != i { i = gruppe[i] }; return i }
        for (i, s) in sektoren.enumerated() { for w in s.0.u16(0)..<(s.0.u16(0) + s.0.u16(2)) where w < waende.count { let h = waende[w].0.i16(12); if sektoren.indices.contains(h) { gruppe[kern(i)] = kern(h) } } }
        let starts = dinge.filter { $0.0.i16(38) == 2 }.map { $0.0.i16(24) }.filter(sektoren.indices.contains), welt = Set(starts.map(kern))
        var aufzuege: [Bytes] = []
        for i in sektoren.indices {
            var s = sektoren[i].0; let x = sektoren[i].1
            if !welt.contains(kern(i)) { setze(&s, 4, s.i32(8)) } else if s.i16(34) == 600, x.count >= 44 {   // hebt und senkt sich: Decke zu, Decke auf, Boden zu, Boden auf. Höhen zählen nach unten.
                let d = [x.i32(28), x.i32(32)], b = [x.i32(36), x.i32(40)], frei = [b[0] - d[0], b[1] - d[1]], platz = 40 * 256
                if b[0] != b[1], min(frei[0], frei[1]) >= platz {
                    setze(&s, 8, max(b[0], b[1])); setze(&s, 4, min(d[0], d[1])); let w = waende[s.u16(0)].0
                    var e = Bytes(repeating: 0, count: 44); setze(&e, 0, w.i32(0)); setze(&e, 4, w.i32(4)); setze(&e, 8, min(b[0], b[1])); setze(&e, 14, 1, 2); setze(&e, 24, i, 2); setze(&e, 38, Self.aufzug, 2); aufzuege.append(e)
                } else if frei[0] != frei[1] { let k = frei[0] > frei[1] ? 0 : 1; setze(&s, 4, d[k]); setze(&s, 8, b[k]) }
            }
            setze(&s, 34, 0); sektoren[i].0 = s
        }
        for i in waende.indices { setze(&waende[i].0, 26, 0) }
        for i in dinge.indices {
            var d = dinge[i].0; let x = dinge[i].1, art = d.i16(38), bild = d.u16(14); setze(&d, 38, 0)
            switch art {
            case 2: setze(&d, 14, 1405, 2)
            case 710 where x.count >= 22: setze(&d, 14, 5, 2); setze(&d, 38, x.u16(20), 2); setze(&d, 40, x.u16(18), 2)   // Geräusch: Nummer und Reichweite
            case _ where Self.blutWaren[Self.ware + art] != nil: setze(&d, 14, Self.ware + art, 2); setze(&d, 12, 0, 2)
            case _ where (art == 0 || (20..<40).contains(art) || (400..<450).contains(art)) && bild > 10 && bild != 1405: break
            default: setze(&d, 14, 0, 2); setze(&d, 12, 0x8000, 2)
            }
            dinge[i].0 = d
        }
        var z = Bytes(); z.le32(7); z += Array(kopf[0..<16]); z.le16(sektoren.count); for s in sektoren { z += s.0 }; z.le16(waende.count); for w in waende { z += w.0 }
        z.le16(dinge.count + aufzuege.count); for d in dinge.map(\.0) + aufzuege { z += d }; return z
    }
}

extension Importer {
    /// Ziehen und Wegstecken: UP und DOWN hinter diesem Namen. Die Spraydose hat zum Ziehen keinen eigenen Film
    static let blutHand = ["FORK": "FORK", "SHOT": "SHOT", "TOMM": "TOM", "NAPA": "NAP", "BUND": "BUN", "SPRA": "CAN", "TESL": "SGUN", "LEEC": "STAF", "VOOD": "VD", "FLAR": "FLAR", "PROX": "PROX", "REMO": "REM1", "REMD": "REM2"]   // die Ziffer steht im Film hinter UP und DOWN
    /// Waffen in der Hand: Filme für Ruhe und Schuss, jeder wievielte Schritt gebraucht wird. Dieselbe Tabelle steht in cg_era.c (bloodGuns)
    static let blutWaffen: [(String, String, Int, [String], Int)] = [("FORK", "FORKIDLE", 1, ["PFORK"], 1), ("SHOT", "SHOTI1", 1, ["SHOTF3", "SHOTL1"], 1), ("TOMM", "TOMIDLE", 1, ["TOMFIRE"], 1), ("NAPA", "NAPIDLE", 2, ["NAPFIRE"], 1), ("BUND", "BUNIDLE", 2, ["BUNTHRO"], 1),
        ("SPRA", "CANIDLE", 2, ["CANFIRE"], 1), ("TESL", "SGUNIDL1", 2, ["SGUNFIR1"], 1), ("LEEC", "STAFIDL1", 1, ["STAFIRE1"], 1), ("VOOD", "VDIDLE1", 1, ["VDFIRE1"], 1), ("FLAR", "FLARIDLE", 1, ["FLARFIR2"], 1),
        ("PROX", "PROXIDLE", 2, ["PROXTHRO"], 1), ("REMO", "REMIDLE1", 1, ["REMTHRO"], 1), ("REMD", "REMIDLE2", 1, ["REMFIRE"], 1)]
    /// Bild und Art der Fundstücke, die in Blood herumliegen
    static let blutBilder = [559, 558, 524, 525, 539, 526, 800, 618, 589, 809, 810, 811, 820, 619, 812, 813, 817, 548, 816, 801, 519, 2169, 2433, 829, 2628, 2586, 2578, 2602, 2594]

    func blood(_ g: Duke) throws {
        func buchstabe(_ i: Int) -> String { String(UnicodeScalar(65 + i)!) }
        func steht(_ n: Int) throws -> Bild { var b = try g.bild(n); b.oben = b.h; return b }
        func figur(_ n: String, _ b: Bild, spiegel: String? = nil, mass: Float) throws {   // dazu in Rot und Blau, wie bei Duke
            try bild("bl", n, b, welt: true, spiegel: spiegel, mass: (mass, mass))
            for t in Self.teams { try bild("bl", t.kurz + n, gefaerbt("bl", b) { c in c * 0.35 + t.ton * (0.3 * c.x + 0.59 * c.y + 0.11 * c.z) * 1.4 }, welt: true, spiegel: spiegel.map { t.kurz + $0 }, mass: (mass, mass)) }
        }
        // Caleb, ein Kultist und ein Zombie, so groß wie ihr Treffkasten: Stehen, sechs Schritte, Angriff, Schmerz, dann sieben Bilder im Fallen
        for (n, folge, tod) in [("CAL", [3870, 3840, 3845, 3850, 3855, 3860, 3865, 3870, 3875], Array(3880...3886)), ("CUL", [2825, 2860, 2865, 2870, 2875, 2880, 2885, 2820, 2925], Array(2930...2936)), ("ZOM", [1224, 1170, 1175, 1180, 1185, 1190, 1195, 1239, 1200], [1216, 1217, 1218, 1219, 1221, 1222, 1223])] {
            let hoch = 56.5 / Float(try g.bild(folge[0]).h)
            for (i, q) in folge.enumerated() { for k in 0..<5 { try figur("\(n)S\(buchstabe(i))\(k + 1)", steht(q + k), spiegel: (1...3).contains(k) ? "\(n)S\(buchstabe(i))\(9 - k)" : nil, mass: hoch) } }
            for (i, q) in tod.enumerated() { try figur("\(n)D\(buchstabe(i))0", steht(q), mass: hoch) }
            let kopf = try g.bild(folge[0]); try bild("bl", "FACE\(n)", Self.teil(kopf, (kopf.w - 26) / 2, 0, 26, 26, auf: 26), welt: false)
        }
        for (n, k) in [("blood", 731), ("bullet", 1128)] { try marke("bl", n, g.bild(k)) }
        for (n, k) in [("SHLA", 2633), ("SHLB", 2603)] { try bild("bl", n + "A0", g.bild(k), welt: true, mass: (0.1, 0.1)) }
        for (name, folge, m) in [("BOOM", Array(2378...2390), 0.9), ("NAPB", Array(3479...3489), 1), ("FIRB", stride(from: 3281, through: 3306, by: 5).map { $0 }, 0.45), ("TESB", Array(2130...2134), 0.6), ("TESH", Array(1855...1859), 0.7), ("FLAR", Array(2123...2128), 0.6), ("FLAM", Array(2101...2114), 0.6),
                                 ("SPAR", Array(2063...2068), 0.7), ("DUST", Array(2636...2643), 0.6), ("BLUD", Array(2610...2614), 0.8), ("STAR", Array(2057...2062), 1), ("LEEB", [2446, 2427], 0.35), ("JIBS", [3405, 3515, 3519, 3407, 3523], 0.5), ("TNTB", [3433, 3435, 3437, 3439], 0.35), ("PRXB", [3449, 3451, 3453, 3452], 0.35), ("PROX", [3444, 3447], 0.35), ("REMB", [3459, 3461, 3463, 3462], 0.35), ("REMO", [3457, 3458], 0.35), ("SMOK", Array(672...675), 0.35)] as [(String, [Int], Float)] {
            for (i, n) in folge.enumerated() { try bild("bl", "\(name)\(buchstabe(i))0", g.bild(n), welt: true, mass: (m, m)) }
        }
        for n in Self.blutBilder { try bild("bl", "s\(n)", steht(n), welt: true, mass: (0.55, 0.55)) }
        try bild("bl", "s2628k", steht(2628), welt: true, mass: (0.28, 0.28)); try bild("bl", "s519k", steht(519), welt: true, mass: (0.3, 0.3))   // Splitter und kleine Heilung kannte Blood nicht
        for (n, ruhe, r, schuss, s) in Self.blutWaffen {
            let h = Self.blutHand[n]!; func hand(_ was: String) -> String { h.last!.isNumber ? h.dropLast() + was + String(h.last!) : h + was }
            for (z, filme, weite) in [("I", [ruhe], r), ("F", schuss, s), ("D", [hand("DOWN")], 1)] + (g.hat(hand("UP") + ".QAV") ? [("U", [hand("UP")], 1)] : []) { for (i, b) in try filme.flatMap(g.film).enumerated() where i % weite == 0 { try bild("bl", "v\(n)\(z)\(i / weite)", b, welt: false, mal: 2) } }
        }
        func flach(_ n: String, _ k: Int) throws { var b = try g.bild(k); b.links = 0; b.oben = 0; try bild("bl", n, b, welt: false) }
        try flach("BAR", 2200); for i in 0..<10 { try flach("DIGI\(i)", 2190 + i); try flach("BLUE\(i)", 2240 + i); try flach("SMAL\(i)", 2230 + i); if i < 3 { try flach("ARMR\(i)", 2207 + i) } }
        for (c, b) in try g.schrift("PFONT2O", ab: 4096) { try bild("bl", "f\(c)", b, welt: false) }
        for (c, b) in try g.schrift("FONTBLOD", ab: 4192) { try bild("bl", "titel\(c)", b, welt: false) }
        try rundblick(g.himmel(2500), "bl", "blsky", breite: 1024, horizont: 330, brennweite: 163)
        for (n, q, schuss) in [("fork", "PUNT", true), ("shotgun", "SHOTFIR2", true), ("tommy", "_TOM", true), ("napalm", "NAPLMEX2", true), ("toss", "TNTTOSS", true), ("spray", "SPRAYFIR", true), ("tesla", "TESSNGFR", true), ("leech", "LLSNGFR3", true), ("voodoo", "VOOSTAB", true), ("flare", "FLAREF", true),
                               ("load", "SHOTLOAD", false), ("fuse", "TNTFUSE", false), ("arm", "PROXARM", false), ("det", "PROXDET", false), ("remote", "REMFIRE", false), ("boom", "EXPLODCM", false), ("naphit", "EXPLODFM", false), ("teshit", "TESSNGHT", false), ("leechhit", "LLSNGHT2", false), ("flarehit", "SIZZLE1", false), ("forkhit", "PFLESH", false), ("forkwall", "PSTONE", false), ("laugh", "VOOLAUGH", false),
                               ("ricochet", "RICOCHT1", false), ("ricochet2", "RICOCHT2", false), ("ricochet3", "RICOCHT3", false), ("bounce", "FFWOOD1", false), ("get", "PICKUP", false), ("ammo", "AMMO", false), ("weapon", "WEAPONUP", false), ("armor", "PICKARMR", false), ("heal", "PICKHEAL", false), ("power", "POWERUP", false),
                               ("tele", "RESPAWN", false), ("respawn", "RESPAWN2", false), ("gib", "GIBSQ", false), ("land", "LAND", false), ("jump", "JUMP", false), ("gasp", "GASP", false)] { try klang("bl", n, g.klang(q), schuss: schuss) }
        for i in 1...4 { try klang("bl", "pain\(i)", g.klang("PAIN\(i)")); try klang("bl", "pain\(i)b", g.klang("CULTPAN\(i)")); try klang("bl", "pain\(i)c", g.klang("AZOMPAIN")); let t = min(3, i); try klang("bl", "death\(i)", g.klang("DIE\(t)")); try klang("bl", "death\(i)b", g.klang("CULTDIE\(t)")); try klang("bl", "death\(i)c", g.klang("AZOMDIE\(t)")) }
        for (n, q) in [("door", "DOORSLID"), ("lift", "ELEVMOVE"), ("liftend", "ELEVSTOP"), ("button", "SWITCH1"), ("splash", "FFWATER1"), ("waterin", "SUBMERGE"), ("waterout", "EMERGE")] { try beiwerk("bl", n, g.klang(q)) }
        // Die Stimme, die in BloodBath den Todesstoß kommentiert
        for (i, q) in ["BONED", "CREAMED", "DECIMAT", "DESTRO", "DICED", "DISEMBO", "FLATTE", "JUSTICE", "KILLED", "MADNESS", "MASSACR", "MINCMEAT", "MUTILA", "REAMED", "RIPPED", "SLAUGHT", "SLICED", "SMASHED", "SPLATT", "SQUASH", "THROTTL", "WASTED"].enumerated() { try beiwerk("bl", "kill\(i + 1)", g.klang(q)) }
    }
}
