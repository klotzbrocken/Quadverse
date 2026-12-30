import Foundation
#if canImport(simd)
import simd
#endif

/// Archive von SiN: vorn die Kennung SPAK, sonst wie bei Quake, nur dass die Namen 120 Zeichen lang sein dürfen
final class Sin {
    static let mass: Float = 0.78   // Karten und Waren: Dort ist die Figur 72 Einheiten groß, hier 56
    static let kaputt = ImportFehler(text: "SiN: a file is damaged.")
    private var inhalt: [String: (URL, Int, Int)] = [:]
    init(_ u: URL) throws {
        let fm = FileManager.default, orte = ["", "base", "BASE", "Base", "data/base", "setup/data/base", "SETUP/DATA/BASE"].map { $0.isEmpty ? u : u.appending(path: $0) }
        for o in orte where inhalt.isEmpty {
            for p in ((try? fm.contentsOfDirectory(at: o, includingPropertiesForKeys: nil)) ?? []).filter({ $0.pathExtension.lowercased() == "sin" }).sorted(by: { $0.lastPathComponent.lowercased() < $1.lastPathComponent.lowercased() }) {
                guard let k = stueck(p, 0, 12), k.name(0, 4) == "SPAK" else { continue }
                guard k.i32(8) < 1 << 26, let v = stueck(p, k.i32(4), k.i32(8)) else { throw ImportFehler(text: "SiN: \(p.lastPathComponent) is damaged.") }
                for i in stride(from: 0, to: v.count - 127, by: 128) { inhalt[v.name(i, 120).lowercased()] = (p, v.i32(i + 120), v.i32(i + 124)) }
            }
        }
    }
    func hat(_ n: String) -> Bool { inhalt[n.lowercased()] != nil }
    func lies(_ n: String) throws -> Bytes {
        guard let (u, o, l) = inhalt[n.lowercased()] else { throw ImportFehler(text: "SiN: \(n) is missing.") }
        guard l < 1 << 26, let b = stueck(u, o, l) else { throw Self.kaputt }; return b
    }

    // MARK: Bilder und Klänge

    /// Textur einer Wand mit eigener Palette, Pfad ohne textures und Endung. `maske`: Magenta ist ein Loch, am Rand ist es dunkler
    func swl(_ n: String, maske: Bool = false) throws -> Bild {
        let b = try lies("textures/\(n).swl"), w = b.i32(64), h = b.i32(68), o = b.i32(1100); guard w > 0, h > 0, w <= 1024, h <= 1024 else { throw Self.kaputt }
        let px = try b.teil(o, w * h), farben = (0..<256).map { (i: Int) -> Int16 in let q = 72 + 4 * i; let r = Int(b[q]), g = Int(b[q + 1]), u = Int(b[q + 2]); return maske && min(r, u) > 100 && 5 * g < 2 * min(r, u) ? -1 : Unreal.farbe(r, g, u) }
        var z = Bild(w, h); z.px = px.map { farben[Int($0)] }; z.weltW = Float(w) * Self.mass; z.weltH = Float(h) * Self.mass; return z
    }
    /// TGA mit Farbtabelle oder mit 24 und 32 Bit. `deck`: mit der Deckkraft des Bildes, sonst zählt nur die Farbe
    func tga(_ n: String, deck: Bool = false) throws -> Bild {
        let b = try lies(n); guard b.count > 18 else { throw Self.kaputt }
        if b[2] != 1 { let t = try Wolf.tga(b); var z = Bild(t.w, t.h); for i in z.px.indices { z.px[i] = Unreal.farbe(Int(t.px[4*i]), Int(t.px[4*i + 1]), Int(t.px[4*i + 2])) }; if deck { z.deck = (0..<t.w * t.h).map { t.px[4*$0 + 3] } }; return z }
        let erste = b.u16(3), zahl = b.u16(5), w = b.u16(12), h = b.u16(14), p = 18 + Int(b[0]); guard b[7] == 24, b[16] == 8, w > 0, h > 0, w <= 2048, h <= 2048, p + 3 * zahl + w * h <= b.count else { throw Self.kaputt }
        let farben = (0..<256).map { i -> Int16 in let q = p + 3 * (i - erste); return i >= erste && i < erste + zahl ? Unreal.farbe(Int(b[q + 2]), Int(b[q + 1]), Int(b[q])) : 0 }, oben = b[17] & 0x20 != 0
        var z = Bild(w, h); for y in 0..<h { for x in 0..<w { z.px[y * w + x] = farben[Int(b[p + 3 * zahl + (oben ? y : h - 1 - y) * w + x])] } }; return z
    }
    /// Pfad ohne sound und Endung. Etwa ein Viertel der Klänge und alle Musik sind mit IMA ADPCM gepackt
    func klang(_ n: String) throws -> ([Float], Int) {
        let b = try lies("sound/\(n).wav"); guard b.count > 44, b.name(12, 4) == "fmt ", b.u16(20) == 17 else { return try leseWav(b) }
        let kanaele = b.u16(22), rate = b.i32(24), block = b.u16(32); guard kanaele == 1 || kanaele == 2, block > 4 * kanaele else { throw Self.kaputt }
        var o = 12; while o + 8 <= b.count, b.name(o, 4) != "data" { o += 8 + max(0, b.i32(o + 4)) + (b.i32(o + 4) & 1) }
        guard o + 8 <= b.count else { throw Self.kaputt }; let ende = min(b.count, o + 8 + max(0, b.i32(o + 4))); var aus: [Float] = []; aus.reserveCapacity((ende - o) * 2 / kanaele)
        // Vom Stereoton reicht der linke Kanal
        for q in stride(from: o + 8, to: ende - 4 * kanaele, by: block) {
            var wert = b.i16(q), stufe = min(88, Int(b[q + 2])); aus.append(Float(wert) / 32768)
            for w in stride(from: q + 4 * kanaele, to: min(ende, q + block) - 3, by: 4 * kanaele) { for i in 0..<8 {
                let k = Int(b[w + i / 2] >> (i % 2 * 4)) & 15, s = Self.schritte[stufe]; let d = (s >> 3) + (k & 4 != 0 ? s : 0) + (k & 2 != 0 ? s >> 1 : 0) + (k & 1 != 0 ? s >> 2 : 0)
                wert = max(-32768, min(32767, wert + (k & 8 != 0 ? -d : d))); stufe = max(0, min(88, stufe + [-1, -1, -1, -1, 2, 4, 6, 8][k & 7])); aus.append(Float(wert) / 32768)
            } }
        }
        return (aus, rate)
    }
    private static let schritte = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767]

    // MARK: Modelle

    /// Ein Ding aus models: Die .def nennt Netz, Haut, Bewegungen, Maßstab und Ursprung
    func ding(_ n: String) throws -> SinDing { try SinDing(self, n) }
}
struct SinDing {
    private let g: Sin, name: String; private var folgen: [String: String] = [:]
    let haut: String; private(set) var teile: [Int: [(p: SIMD3<Int>, st: SIMD3<Int>)]] = [:]; private let st: [(Float, Float)], punkte: Int
    let mass: Float, ursprung: V3

    init(_ g: Sin, _ n: String) throws {
        self.g = g; name = n; var t = String(decoding: try g.lies("models/\(n).def"), as: UTF8.self).replacingOccurrences(of: "\r", with: "\n").split(separator: "\n").map { z in String(z[..<(z.range(of: "//")?.lowerBound ?? z.endIndex)]) }.joined(separator: "\n")
        while let a = t.range(of: "/*") { t.removeSubrange(a.lowerBound..<(t.range(of: "*/", range: a.upperBound..<t.endIndex)?.upperBound ?? t.endIndex)) }
        var pfad = "", netz = "", mal: Float = 1, null = V3(), bild = ""
        for z in t.split(separator: "\n") {
            let w = z.split(whereSeparator: \.isWhitespace).map(String.init); guard let a = w.first else { continue }; if a.hasPrefix("!init") { break }
            if a == "path", w.count > 1 { pfad = w[1] + "/" } else if a == "scale", w.count > 1 { mal = Float(w[1]) ?? 1 } else if a == "origin", w.count > 3 { null = V3(Float(w[1]) ?? 0, Float(w[2]) ?? 0, Float(w[3]) ?? 0) }
            else if a.lowercased().hasSuffix(".sbm") { netz = pfad + a }
            else if let d = w.prefix(2).first(where: { $0.lowercased().hasSuffix(".tga") }) { if bild.isEmpty { bild = pfad + d } }
            else if let d = w.prefix(2).first(where: { $0.lowercased().hasSuffix(".sam") }) { let k = d == a ? "idle" : a.lowercased(); if folgen[k] == nil { folgen[k] = pfad + d } }
        }
        haut = bild; mass = mal; ursprung = null
        let b = try g.lies(netz), ns = b.i32(12); guard b.name(0, 4) == "SBM ", ns > 0, ns < 65536, b.i32(16) < 256 else { throw ImportFehler(text: "SiN: model \(n) is damaged.") }
        punkte = b.i32(8); st = (0..<ns).map { (b.f32(b.i32(20) + 8*$0), b.f32(b.i32(20) + 8*$0 + 4)) }
        for k in 0..<max(0, b.i32(16)) {   // Gruppen aus einem Dreieck sind Knochen, an denen das Spiel Waffen befestigt
            let o = 28 + 24*k, zahl = b.i32(o + 4), q = o + b.i32(o + 16); guard zahl >= 0, zahl < 65536, q >= 0, q + 16 * zahl <= b.count else { throw ImportFehler(text: "SiN: model \(n) is damaged.") }
            teile[b.i32(o)] = (0..<zahl).map { let t = q + 16*$0; return (SIMD3(b.u16(t), b.u16(t + 2), b.u16(t + 4)), SIMD3(b.u16(t + 6), b.u16(t + 8), b.u16(t + 10))) }
        }
        let np = punkte; guard teile.values.joined().allSatisfy({ $0.p.max() < np && $0.st.max() < ns }) else { throw ImportFehler(text: "SiN: model \(n) is damaged.") }
    }
    var shader: String { "gen/si/m/" + (haut.lowercased().split(separator: "/").suffix(2).joined(separator: "_").split(separator: ".").first.map(String.init) ?? "leer") }
    func hat(_ folge: String) -> Bool { folgen[folge] != nil }
    /// Alle Bilder einer Bewegung, 10 je Sekunde
    func bilder(_ folge: String) throws -> [[V3]] {
        guard let d = folgen[folge] ?? (folge.isEmpty ? folgen.sorted { $0.key < $1.key }.first?.value : nil) else { throw ImportFehler(text: "SiN: \(name) lacks the movement \(folge).") }
        let b = try g.lies(d), n = b.i32(112), f = b.i32(116), o = b.i32(120); guard b.name(0, 4) == "SAM ", n == punkte, f > 0, f < 1024, o >= 0, o + 44 * f <= b.count else { throw ImportFehler(text: "SiN: movement \(d) is damaged.") }
        return try (0..<f).map { k in
            let q = o + 44*k, s = V3(b.f32(q + 16), b.f32(q + 20), b.f32(q + 24)), t = V3(b.f32(q + 28), b.f32(q + 32), b.f32(q + 36)), v = try b.teil(q + b.i32(q + 40), 4*n)
            return (0..<n).map { (V3(Float(v[4*$0]), Float(v[4*$0 + 1]), Float(v[4*$0 + 2])) * s + t + ursprung) * mass }
        }
    }
    /// `t` in Bildern, dazwischen gemischt. `kreis`: Auf das letzte Bild folgt das erste
    static func lage(_ b: [[V3]], _ t: Float, kreis: Bool = false) -> [V3] {
        let i = Int(t.rounded(.down)), r = t - Float(i), a = b[kreis ? i % b.count : min(b.count - 1, i)], z = b[kreis ? (i + 1) % b.count : min(b.count - 1, i + 1)]; return zip(a, z).map { $0 + ($1 - $0) * r }
    }
    /// `nur`: diese Gruppen, sonst alle außer den Knochen und `ohne`
    func modell(_ shader: String, _ bilder: [[V3]], nur: Set<Int>? = nil, ohne: Set<Int> = []) -> Modell {
        var f = Modell.Flaeche(shader: shader), ecken: [Int: Int] = [:], quelle: [Int] = []
        for (i, t) in teile.sorted(by: { $0.key < $1.key }) where nur?.contains(i) ?? (t.count > 1 && !ohne.contains(i)) { for d in t { for k in 0..<3 {
            let s = d.p[k] << 16 | d.st[k]; if ecken[s] == nil { ecken[s] = quelle.count; quelle.append(d.p[k]); f.st.append(st[d.st[k]]) }; f.tri.append(ecken[s]!)
        } } }
        f.bilder = bilder.map { b in quelle.map { b[$0] } }; return Modell(flaechen: [f])
    }
    /// Achsen und Ort des Dreiecks, an dem die Figur ihre Waffe hält
    static func griff(_ t: SIMD3<Int>, _ p: [V3]) -> (simd_float3x3, V3) {
        let a = p[t.x], b = p[t.y], c = p[t.z], x = simd_normalize(b - a), z = simd_normalize(simd_cross(b - a, c - a)); return (simd_float3x3(columns: (x, simd_cross(z, x), z)), (a + b + c) / 3)
    }
}

extension Importer {
    /// Figuren, Waffen, Waren, Anzeige und Klänge von SiN. Die Dateien heißen wie bei UT2004.
    func sinSpiel(_ g: Sin) throws {
        let e = "si"
        func dazu(_ name: String, _ m: Modell, _ d: SinDing) throws { guard !m.flaechen[0].tri.isEmpty, m.anzahl > 0 else { throw ImportFehler(text: "SiN: model \(name) is empty.") }; try modell(e, name, m, [(d.shader, g.tga(d.haut))]) }

        // Figuren, alle so groß wie ihr Treffkasten: Blade, JC, Elexis. `hand`: Gruppe mit dem Dreieck, an dem die Waffe hängt. Reihenfolge und Anzahl der Bilder stehen in Importer.figur
        let figuren: [(z: String, hand: [(simd_float3x3, V3)], k: Float, weg: V3)] = try [
            ("", "pl_blade", 199, [4, 6], ["hi2hand_idle1", "hi2hand_run1", "hi2hand_run_fire1", "hi2hand_fire1", "jump1", "pain1", "swim_hi2hand_run1", "death1", "death2", "death3"]),
            ("2", "pl_jc", 199, [4, 99], ["hi2hand_idle1", "hi2hand_run", "hi2hand_run_fire1", "hi2hand_fire", "jump", "pain1", "swim_hi2hand_run", "death1", "death2", "death3"]),
            ("3", "pl_elexis", 1, [4, 6], ["hi2hand_idle1", "hi2hand_run", "hi2hand_run_fire", "hi2hand_fire", "jump", "pain1", "swim_hi2hand_run", "death1", "death3", "death4"])
        ].map { (z: String, netz: String, hand: Int, kopf: Set<Int>, f: [String]) in
            let d = try g.ding(netz); let b = try f.map(d.bilder); var lagen: [[V3]] = []
            func rund(_ i: Int, _ n: Int, zurueck: Bool = false) { let l = Float(b[i].count); for j in 0..<n { lagen.append(SinDing.lage(b[i], l * Float(zurueck ? n - j : j) / Float(n), kreis: true)) } }
            func einmal(_ i: Int, _ n: Int) { let l = Float(b[i].count - 1); for j in 0..<n { lagen.append(SinDing.lage(b[i], l * Float(j) / Float(n - 1))) } }
            rund(0, 7); rund(1, 6); rund(2, 6); rund(3, 3); lagen.append(SinDing.lage(b[4], Float(b[4].count) * 0.4)); lagen.append(SinDing.lage(b[5], 1)); rund(1, 6, zurueck: true); rund(1, 6); rund(1, 6); rund(6, 6); lagen.append(b[4].last!)   // seitlich laufen kannten die Figuren nicht
            einmal(7, 13); einmal(8, 12); einmal(9, 13)
            let alle = d.modell(d.shader, lagen, ohne: [149, 159, 499]), h = alle.flaechen[0].bilder[0].map(\.z); guard let oben = h.max(), let unten = h.min(), oben > unten else { throw Sin.kaputt }
            let k = 56.5 / (oben - unten), weg = V3(0, 0, -24 - unten * k); var m = alle
            // Im Sprung hebt das Original die Punkte mit, hier tut das schon das Spiel
            var tiefer = [Float](repeating: 0, count: lagen.count); for i in [22, 48] { tiefer[i] = (alle.flaechen[0].bilder[i].map(\.z).min() ?? unten) - unten }
            for i in lagen.indices { m.flaechen[0].bilder[i] = m.flaechen[0].bilder[i].map { ($0 - V3(0, 0, tiefer[i])) * k + weg } }; try dazu("player" + z, m, d)
            // Der Kopf allein fliegt beim Zerplatzen und steht in der Anzeige
            var c = d.modell(d.shader, [lagen[0]], nur: kopf); let ch = c.flaechen[0].bilder[0].map(\.z); guard let co = ch.max(), let cu = ch.min(), co > cu, let griff = d.teile[hand]?.first?.p else { throw ImportFehler(text: "SiN: figure \(netz) lacks a head or a hand.") }
            c.flaechen[0].bilder[0] = c.flaechen[0].bilder[0].map { $0 * (10 / (co - cu)) }; c.zentriere(); c.flaechen[0].bilder[0] = c.flaechen[0].bilder[0].map { $0 - V3(0, 0, 5) }; try dazu("head" + z, c, d)
            let gerade = SinDing.griff(griff, b[3][0]).0.transpose   // beim Schießen zeigt der Lauf nach vorn
            return (z: z, hand: (0..<Self.lebend).map { i in let (a, o) = SinDing.griff(griff, lagen[i]); return (a * gerade, o - V3(0, 0, tiefer[i])) }, k: k, weg: weg)
        }

        // Name, Ding vor dem Auge, Ding in der Hand und am Boden, Folgen für Ruhe, Schuss, Ziehen und Wegstecken, Schussbilder, nicht gezeigte Gruppen. Schuss, 1 Ruhe, 5 Ziehen, 5 Wegstecken, 20 Ruhebewegung, 20 je Sekunde: So zählt sie cg_era.c ab
        let waffen: [(String, String, String, [String], Int, Set<Int>)] = [
            ("hammer", "view_punch", "", ["idle1", "fire1", "ready1", "putaway1"], 6, []), ("enforcer", "view_magnum", "magnum", ["idle1", "fire", "ready", "putaway"], 6, []), ("mini", "view_asrifle", "asrifle", ["idle1", "fire1", "ready1", "putaway1"], 4, []),
            ("flak", "view_shotgun", "shotgun", ["idle1", "fire1", "ready1", "putaway1"], 20, []), ("shock", "view_hvgun", "hvgun", ["primaryidle1", "primaryfire", "ready", "putaway"], 6, [199]), ("bio", "view_hvgun", "hvgun", ["secondaryidle", "secondaryfire", "secondaryready", "secondaryputaway"], 12, []),
            ("pulse", "view_pulse2", "pulse2", ["primaryidle", "primaryfire", "ready", "putaway"], 6, []), ("eight", "view_rlaunch", "rlaunch", ["idle1", "fire1", "ready1", "putaway1"], 12, []), ("sniper", "view_srifle", "sniperrifle", ["idle1", "fire1", "ready1", "putaway1"], 6, []),
            ("war", "view_quantum", "quantum", ["idle", "releasefire", "ready", "putaway"], 20, []), ("ripper", "view_spgun", "speargun", ["idle1", "fire1", "ready1", "putaway1"], 10, []), ("four", "view_mines", "spidermine", ["idle1", "fire1", "ready1", "putaway1"], 10, [])]
        for (n, vorn, hand, f, schuss, ohne) in waffen {
            let v = try g.ding(vorn), b = try f.map(v.bilder); var bilder = (0..<schuss).map { SinDing.lage(b[1], Float($0) / 2) } + [b[0][0]]
            for (i, umgekehrt) in [(2, false), (3, false)] { bilder += (0..<5).map { SinDing.lage(b[i], Float(umgekehrt ? 4 - $0 : $0) / 4 * Float(b[i].count - 1)) } }
            bilder += (0..<Self.spiel).map { SinDing.lage(b[0], Float($0 * b[0].count) / Float(Self.spiel), kreis: true) }
            var m = v.modell(v.shader, bilder, ohne: ohne); guard let weit = m.flaechen[0].bilder[schuss].map(\.x).max(), weit > 0 else { throw ImportFehler(text: "SiN: model \(vorn) is damaged.") }
            for i in m.flaechen[0].bilder.indices { m.flaechen[0].bilder[i] = m.flaechen[0].bilder[i].map { $0 * (40 / weit) } }; try dazu("v_" + n, m, v)   // alle gleich weit vom Auge, sonst schnitte die Kamera manche an
            if hand.isEmpty { continue }
            let w = try g.ding(hand), p = try w.bilder(w.hat("idle1") ? "idle1" : "")[0]
            for f in figuren { try dazu("w\(f.z)_" + n, w.modell(w.shader, f.hand.map { h in p.map { (h.0 * $0 + h.1) * f.k + f.weg } }), w) }
            try ding("g_" + n, hand, 1)
        }
        /// Ein Ding, das einfach daliegt oder fliegt, im Maßstab der Karten
        func ding(_ name: String, _ netz: String, _ mal: Float, liegt: Bool = true) throws {
            let d = try g.ding(netz); var m = d.modell(d.shader, [try d.bilder("")[0].map { $0 * Sin.mass * mal }]); if liegt { m.zentriere() }; try dazu(name, m, d)
        }
        for (n, q, m) in [("vial", "health_small", 1), ("medbox", "health", 1), ("medbox_l", "health_large", 1), ("keg", "health_medkit", 1), ("shard", "riothelm", 0.7), ("thigh", "flakpants", 1), ("armor", "flakjack", 1.2), ("belt", "shield", 1.2), ("udamage", "adren", 1.8),
                          ("a_mini", "10mm", 1), ("a_flak", "shotgunclip", 1.2), ("a_pulse", "pulse_ammo", 1), ("a_rocket", "rocket", 1.3), ("a_bio", "grenade", 1.6), ("a_sniper", "sniper_ammo", 1.4), ("a_shock", "50mm", 1), ("a_war", "plasma", 1),
                          ("grenade", "grenade", 1), ("mine", "spidermine", 1), ("satchel", "spidermine", 1), ("shell", "shell", 1), ("shell2", "sgshell", 1.2), ("gib1", "gibhead", 1), ("gib2", "gibarm", 1), ("gib3", "gibleg", 1), ("gib4", "gibribs", 1)] as [(String, String, Float)] { try ding(n, q, m) }
        try ding("rocket", "rocket", 1, liegt: false); try ding("spear", "spear", 0.6, liegt: false)

        // Geschosse, Blitze und Explosionen leuchten, Rauch und Abdrücke haben Deckkraft
        func reihe(_ n: String, _ q: [String], deck: Bool = false) throws { for (i, s) in q.enumerated() { var b = try g.tga("gfx/sprites/\(s).tga", deck: true); if !deck { for j in b.px.indices { let c = Int(b.px[j]), a = Int(b.deck[j]); b.px[j] = Unreal.farbe((c >> 10) * 8 * a / 255, (c >> 5 & 31) * 8 * a / 255, (c & 31) * 8 * a / 255) }; b.deck = [] }; b.links = b.w / 2; b.oben = b.h / 2; try bild(e, "\(n)\(i)", b, welt: true) } }
        try reihe("boom", (1...11).map { "exp\($0)" }); try reihe("kugel", (0..<10).map { "psp00\($0)" }); try reihe("puls", (1...6).map { "prflare\($0)" }); try reihe("puhit", (4...12).map { String(format: "sexp%04d", $0) }); try reihe("orb", (0..<4).map { "q_orb\($0)" }); try reihe("schweif", (0..<6).map { "qp_glow\($0)" })
        for (n, q) in [("welle", "shockwave"), ("blitz", "gunblast"), ("hvblitz", "muzzleblast"), ("spur", "tracer2"), ("laser", "laser3"), ("licht", "glow")] { try reihe(n, [q]) }; try reihe("rauch", ["smoke1part", "smoke1part2"], deck: true)
        for (n, q) in [("burn", "blastmark"), ("bullet", "bhole1"), ("blood", "blood2_2")] { try marke(e, n, g.tga("gfx/sprites/\(q).tga", deck: true)) }

        func pic(_ n: String, _ q: String) throws { try bild(e, n, g.tga("pics/\(q).tga", deck: true), welt: false) }
        for i in 0..<10 { try pic("d\(i)", "num_\(i)"); try pic("r\(i)", "anum_\(i)") }
        for (n, q) in [("health", "health_title_h"), ("ruest", "armor_title_h"), ("muni", "ammo_title_h"), ("koerper", "hud_body_01"), ("cross", "ch1_on")] { try pic(n, q) }
        for (n, q) in [("enforcer", "magnum"), ("mini", "asrifle"), ("flak", "shotgun"), ("shock", "hvgun"), ("bio", "hvgun"), ("pulse", "pulse"), ("eight", "rocket"), ("sniper", "sniper"), ("war", "quantum"), ("ripper", "speargun"), ("four", "spidermines")] { try pic("m_" + n, "w_" + q) }
        // Die Schrift liegt auf einer Tafel mit 16 mal 16 Zeichen
        let tafel = try g.tga("pics/conchars.tga", deck: true); guard tafel.w == 128, tafel.h == 128 else { throw Sin.kaputt }
        for c in 33..<127 { var z = Bild(8, 8); z.deck = Bytes(repeating: 0, count: 64); for i in 0..<64 { let q = (c / 16 * 8 + i / 8) * 128 + c % 16 * 8 + i % 8; z.px[i] = tafel.px[q]; z.deck[i] = tafel.deck[q] }; try bild(e, "f\(c)", z, welt: false) }

        for s in ["rt", "lf", "bk", "ft", "up", "dn"] { try schreib("gen/env/si_\(s).tga", g.tga("env/intro_\(s).tga").tga(Unreal.palette, mal: 1).0) }

        for (n, q) in [("hammer", "punch/whsh1"), ("hammeralt", "punch/whsh2"), ("enforcer", "magnum/fire3"), ("mini", "asrifle/6"), ("flak", "shotgun/s2"), ("shock", "hvgun/2a"), ("bio", "grenade/fire1"), ("pulse", "pulse/fire2d"), ("eight", "rlaunch/new3"), ("sniper", "srifle/metal1"), ("war", "quantum/fire"), ("ripper", "spgun/spmix2"), ("four", "spiderm/latch&arm")] { try klang(e, n, g.klang("weapons/" + q), schuss: true) }
        var laute = [("rocketfly", "weapons/rlaunch/mssllp3"), ("plasmahit", "weapons/pulse2/spark2"), ("nuke", "weapons/quantum/burst"), ("speerhit", "impact/spear/spear1"), ("arm", "weapons/spiderm/primer3"), ("detonate", "weapons/spiderm/primer3"), ("stick", "weapons/spiderm/latch&arm"), ("fist", "impact/punch/punch1"), ("fistwall", "impact/punch/punch3"), ("bounce", "impact/grenade/hit1"), ("shell", "impact/bulletshell/bllthts1"), ("shell2", "impact/bulletshell/shotshl1"),
                     ("tele", "misc/teleporter"), ("w_pkup", "weapons/pkup/pkup1"), ("am_pkup", "weapons/pkup/ammo/bulletup1"), ("ar_pkup", "weapons/pkup/pkup6"), ("health", "weapons/pkup/pkup2"), ("bighealth", "weapons/pkup/pkup3a"), ("amp", "weapons/quantum/open"), ("ampout", "weapons/pulse2/down"), ("quad", "weapons/pulse2/up"), ("respawn", "misc/itemspawn"), ("flagtk", "misc/menu1"), ("flagcap", "misc/bell"), ("flagret", "misc/menu3"), ("change", "weapons/pulse/open1"), ("empty", "weapons/pulse/close1"),
                     ("gib", "impact/gib/mix1"), ("gasp", "player/blade/gasp/gasp1"), ("land", "impact/landing/land1"), ("jump", "player/blade/jump/jump1"), ("jumpb", "player/jc/jump/jump1"), ("jumpc", "player/elexis/pain4"), ("taunt", "player/blade/taunt/gtrffmys"),
                     ("door", "environment/doors/door1opn"), ("doorend", "environment/switch/sw1"), ("lift", "environment/elevator/elev1loop"), ("liftend", "environment/elevator/elev1end"), ("button", "environment/switch/sw1"), ("pad", "environment/doors/pneu/smlpnu2"), ("splash", "impact/water/splash1"), ("waterin", "impact/water/jmpnwtr"), ("waterout", "impact/water/waterland1")]
        for i in 1...3 { laute += [("boom" + (i == 1 ? "" : "\(i)"), "impact/explosion/lrg\(i)")] }
        for i in 1...4 { laute += [("ric\(i)", "impact/ricochet/tile/rock\(i)"), ("step\(i)", i % 2 == 1 ? "footstep/pave/step1" : "footstep/pave/step2"), ("metal\(i)", "footstep/metal/mstep\(i)"), ("death\(i)", "player/blade/death/death\(i == 1 ? 2 : i % 2 + 2)"), ("pain\(i)", "player/blade/pain/pain\(i)"), ("death\(i)b", "player/jc/death/deth\(i)"), ("pain\(i)b", "player/jc/pain/pain\(i)"), ("death\(i)c", "player/elexis/death\((i - 1) % 2 + 1)"), ("pain\(i)c", "player/elexis/pain\(i)")] }
        for (n, q) in laute { try beiwerk(e, n, g.klang(q)) }
    }
}
