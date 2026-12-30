import Foundation
#if canImport(simd)
import simd
#endif

/// Liest der Reihe nach. Hinter dem Ende kommt nur noch 0, `voll` prüft Anzahlen, bevor danach Platz belegt wird.
struct Strom {
    let b: Bytes; var o: Int
    init(_ b: Bytes, _ o: Int = 0) { self.b = b; self.o = o }
    mutating func u8() -> Int { defer { o += 1 }; return b.indices.contains(o) ? Int(b[o]) : 0 }
    mutating func u16() -> Int { defer { o += 2 }; return b.u16(o) }
    mutating func i32() -> Int { defer { o += 4 }; return b.i32(o) }
    mutating func f() -> Float { defer { o += 4 }; let v = b.f32(o); return v.isFinite ? v : 0 }
    mutating func v3() -> V3 { V3(f(), f(), f()) }
    mutating func text() -> String { let n = u16(); defer { o += n }; return b.name(o, n) }
    /// `n` Einträge zu mindestens `je` Bytes müssen noch in die Datei passen.
    func voll(_ n: Int, _ je: Int) throws -> Int { guard n >= 0, o >= 0, n <= (b.count - o) / je else { throw ImportFehler(text: "Blood II: a file is damaged.") }; return n }
    mutating func springe(_ n: Int) throws { o += try voll(n, 1) }
}

/// Die Archive von Blood II (REZ der LithTech-Engine). Spätere überschreiben frühere: Grundspiel, Klänge, zwei Patches, Nightmare Levels.
final class Blut2 {
    private var ort: [String: (URL, Int, Int)] = [:]
    static let archive = ["BLOOD2.REZ", "SOUND.REZ", "BLOOD2P.REZ", "BLOOD2P2.REZ", "BLOOD2NM.REZ"]
    /// Caleb ist im Original 80 Einheiten groß, hier 56 wie sein Treffkasten. So passen Türen und Gänge.
    static let mass: Float = 0.7
    init(_ ordner: URL) throws {
        let da = try FileManager.default.contentsOfDirectory(at: ordner, includingPropertiesForKeys: nil)
        for a in Self.archive {
            guard let u = da.first(where: { $0.lastPathComponent.uppercased() == a }) else { if a == "BLOOD2.REZ" || a == "SOUND.REZ" { throw ImportFehler(text: "\(a) is missing. Please choose the folder with BLOOD2.REZ and SOUND.REZ.") }; continue }
            guard let k = stueck(u, 127, 12), k.i32(0) == 1 else { throw ImportFehler(text: "\(a) is damaged.") }
            func verzeichnis(_ ab: Int, _ n: Int, _ pfad: String, _ tiefe: Int) throws {
                guard tiefe < 12, n < 1 << 24, let b = stueck(u, ab, n) else { throw ImportFehler(text: "\(a) is damaged.") }; var s = Strom(b)
                func wort(_ s: inout Strom) -> String { let a = s.o; while s.o < b.count, b[s.o] != 0 { s.o += 1 }; s.o += 1; return b.name(a, s.o - 1 - a).uppercased() }
                while s.o + 16 <= b.count {
                    let art = s.i32(), p = s.i32(), g = s.i32(); s.o += 4
                    if art == 1 { try verzeichnis(p, g, pfad + wort(&s) + "/", tiefe + 1); continue }
                    s.o += 4; let endung = String(b.name(s.o, 4).reversed()).uppercased(); s.o += 4; let k = s.i32(), name = wort(&s); _ = wort(&s); s.o += 4 * (try s.voll(k, 4)); ort[pfad + name + "." + endung] = (u, p, g)
                }
            }
            try verzeichnis(k.i32(4), k.i32(8), "", 0)
        }
    }
    func hat(_ n: String) -> Bool { ort[n.uppercased()] != nil }
    func lies(_ n: String) throws -> Bytes { guard let (u, a, l) = ort[n.uppercased()], let b = stueck(u, a, l) else { throw ImportFehler(text: "Blood II: \(n) is missing.") }; return b }
    func klang(_ n: String) throws -> ([Float], Int) { try leseWav(lies((n.hasPrefix("SOUNDS_") ? "" : "SOUNDS/") + n + ".WAV")) }

    /// Textur mit 256 Farben. Wo sie Deckkraft hat: `.farbe` lässt sie weg, `.licht` rechnet sie in die Farbe (für Leuchtendes), `.deck` behält sie, `.loch` macht daraus durchsichtige Bildpunkte
    enum Art { case farbe, licht, deck, loch }
    func dtx(_ n: String, _ art: Art = .farbe) throws -> Bild {
        let b = try lies(n), w = b.u16(8), h = b.u16(10), typ = b.i32(16); guard b.i32(4) == -2, w > 0, h > 0, w <= 1024, h <= 1024, b.count >= 1068 + w * h else { throw ImportFehler(text: "Blood II: texture \(n) is damaged.") }
        let alpha = 1068 + w * h * 85 / 64, hat = art != .farbe && (typ == 10 || typ == 11) && b.count >= alpha + w * h / 2; var z = Bild(w, h); if art == .deck { z.deck = Bytes(repeating: 255, count: w * h) }
        for i in 0..<w * h {
            let p = 45 + 4 * Int(b[1068 + i]), a = hat ? Int(b[alpha + i / 2]) >> (i % 2 * 4) & 15 : 15, m = art == .licht ? a : 15
            z.px[i] = art == .loch && a < 8 ? -1 : Unreal.farbe(Int(b[p]) * m / 15, Int(b[p + 1]) * m / 15, Int(b[p + 2]) * m / 15); if art == .deck { z.deck[i] = UInt8(a * 17) }
        }
        return z
    }
    /// Bild der Anzeige. Die Farbe der Ecke `leer` (Rosa oder Schwarz) ist durchsichtig, mit nil deckt alles.
    func pcx(_ n: String, leer: (Int, Int, Int)? = (255, 0, 255)) throws -> Bild {
        let b = try lies(n), q = try Quadverse.pcx(b), pal = b.count - 768; var z = q; z.deck = Bytes(repeating: 255, count: q.px.count)
        for i in q.px.indices { let p = pal + 3 * Int(q.px[i]), c = (Int(b[p]), Int(b[p + 1]), Int(b[p + 2])); z.px[i] = Unreal.farbe(c.0, c.1, c.2); if let l = leer, abs(c.0 - l.0) + abs(c.1 - l.1) + abs(c.2 - l.2) < 24 { z.deck[i] = 0; z.px[i] = 0 } }
        return z
    }
    /// Schrift: ein Streifen mit allen Zeichen von 33 an, daneben eine Datei mit ihren Breiten
    func schrift(_ n: String) throws -> [(Int, Bild)] {
        let t = try pcx(n + ".PCX"), b = try lies(n + ".FNT"); var x = 0
        return (33..<127).compactMap { c in let w = b.u16(2 + 2 * (c - 33)); defer { x += w }; guard w > 0, x + w <= t.w else { return nil }; var z = Bild(w, t.h); z.deck = Bytes(repeating: 0, count: w * t.h); for i in 0..<w * t.h { let q = i / w * t.w + x + i % w; z.px[i] = t.px[q]; z.deck[i] = t.deck[q] }; return (c, z) }
    }
    func netz(_ n: String) throws -> Abc { try Abc(lies("MODELS/" + n + ".ABC"), n) }
}

/// Modell der LithTech-Engine (ABC, Version 6): Knochen und je Bewegung ihre Lagen, dazu Ecken, die sich frei bewegen. Nur die feinste Stufe.
struct Abc {
    struct Folge { let zeiten: [Int]; let knochen: [(lage: Int, ecken: Int, mal: V3, weg: V3)] }
    let datei: Bytes, name: String; var ecken: [(ort: V3, knoten: Int)] = [], knoten: [(name: String, eltern: Int, frei: [Int])] = [], folgen: [String: Folge] = [:]
    /// Ecken mit eigener Stelle auf der Haut, daraus die Dreiecke
    var st: [(Float, Float)] = [], quelle: [Int] = [], tri: [Int] = []

    init(_ b: Bytes, _ n: String) throws {
        datei = b; name = n; let kaputt = ImportFehler(text: "Blood II: model \(n) is damaged.")
        var o = 0, teile: [String: Int] = [:]; while o >= 0, o < b.count { var s = Strom(b, o); let t = s.text(), weiter = s.i32(); teile[t] = s.o; guard weiter < 0 || weiter > o else { throw kaputt }; o = weiter }
        guard let g = teile["Geometry"], let k = teile["Nodes"], let a = teile["Animation"] else { throw kaputt }
        var s = Strom(b, g); s.o += 24; s.o += 2 * (try s.voll(s.i32() + 1, 2)); var neu: [String: Int] = [:]
        for _ in 0..<(try s.voll(s.i32(), 33)) {
            let uv = (0..<3).map { _ in (s.f(), s.f()) }
            for i in 0..<3 { let v = s.u16(), m = "\(v) \(uv[i])"; if neu[m] == nil { neu[m] = st.count; st.append(uv[i]); quelle.append(v) }; tri.append(neu[m]!) }; s.o += 3
        }
        let alle = s.i32(), fein = s.i32(); _ = try s.voll(alle, 20); guard fein > 0, fein <= alle, quelle.allSatisfy({ $0 < fein }) else { throw kaputt }
        for _ in 0..<fein { let p = s.v3(); s.o += 3; ecken.append((p, s.u8())); s.o += 4 }
        s = Strom(b, k)
        func ast(_ eltern: Int) throws { s.o += 24; let n = s.text(); s.o += 3; let frei = (0..<(try s.voll(s.i32(), 2))).map { _ in s.u16() }, kinder = try s.voll(s.i32(), 30), ich = knoten.count; guard ich < 256 else { throw kaputt }; knoten.append((n, eltern, frei)); for _ in 0..<kinder { try ast(ich) } }
        try ast(-1); guard ecken.allSatisfy({ $0.knoten < knoten.count }) else { throw kaputt }
        s = Strom(b, a)
        for _ in 0..<(try s.voll(s.i32(), 30)) {
            let n = s.text(); s.o += 28; var zeiten: [Int] = []; for _ in 0..<(try s.voll(s.i32(), 28)) { zeiten.append(s.i32()); s.o += 24; _ = s.text() }
            let l = try knoten.map { k in let p = s.o; try s.springe(28 * zeiten.count); let e = s.o; try s.springe(3 * k.frei.count * zeiten.count); return (p, e, s.v3(), s.v3()) }
            if !zeiten.isEmpty { folgen[n] = Folge(zeiten: zeiten, knochen: l) }
        }
    }
    func folge(_ namen: String) throws -> Folge { for n in namen.split(separator: "|") { if let f = folgen[String(n)] { return f } }; throw ImportFehler(text: "Blood II: model \(name) lacks the movement \(namen).") }
    func dauer(_ namen: String) throws -> Float { try Float(folge(namen).zeiten.last!) }

    /// Knochen und Ecken einer Bewegung nach so vielen Millisekunden, in den Achsen der Datei
    func lage(_ namen: String, _ ms: Float) throws -> (knochen: [Pose], punkte: [V3]) {
        let f = try folge(namen), j = max(0, (f.zeiten.firstIndex { Float($0) > ms } ?? f.zeiten.count) - 1), n = min(j + 1, f.zeiten.count - 1), a = Float(f.zeiten[j]), weit = Float(f.zeiten[n]) - a, t = weit > 0 ? min(1, max(0, (ms - a) / weit)) : 0
        var z: [Pose] = []
        for (i, k) in knoten.enumerated() {
            func pose(_ b: Int) -> Pose { var s = Strom(datei, f.knochen[i].lage + 28 * b); let p = s.v3(), q = SIMD4(-s.f(), -s.f(), -s.f(), s.f()); return Pose(q: simd_dot(q, q) > 0 ? simd_quatf(vector: q).normalized : Pose().q, t: p) }   // die Datei dreht andersherum
            let x = pose(j), y = pose(n), p = Pose(q: simd_slerp(x.q, y.q, t), t: x.t + (y.t - x.t) * t); z.append(k.eltern < 0 ? p : z[k.eltern] * p)
        }
        var orte = ecken.map(\.ort)
        for (i, k) in knoten.enumerated() { let g = f.knochen[i]
            func frei(_ b: Int, _ e: Int) -> V3 { let o = g.ecken + 3 * (b * k.frei.count + e); return V3(Float(datei[o]), Float(datei[o + 1]), Float(datei[o + 2])) * g.mal + g.weg }
            for (e, v) in k.frei.enumerated() where v < orte.count { let x = frei(j, e); orte[v] = x + (frei(n, e) - x) * t }
        }
        return (z, zip(orte, ecken).map { z[$1.knoten].act($0) })
    }
    /// Achsen der Datei (rechtshändig, Blick nach −z) in die von Quake
    static func quake(_ p: V3) -> V3 { V3(-p.z, -p.x, p.y) }
    /// Fertiges Modell aus den Punkten je Bild
    func modell(_ haut: String, _ bilder: [[V3]]) -> Modell { Modell(flaechen: [.init(shader: haut, tri: tri, st: st, bilder: bilder.map { p in quelle.map { p[$0] } })]) }
    /// Nur die Dreiecke, deren Ecken alle an diesem Knochen oder seinen Kindern hängen
    func nur(_ knochen: String) -> Abc {
        var z = self; let drin = knoten.indices.map { i in var j = i; while j >= 0 { if knoten[j].name == knochen { return true }; j = knoten[j].eltern }; return false }
        z.tri = stride(from: 0, to: tri.count, by: 3).filter { t in (0..<3).allSatisfy { drin[ecken[quelle[tri[t + $0]]].knoten] } }.flatMap { [tri[$0], tri[$0 + 1], tri[$0 + 2]] }
        let da = Array(Set(z.tri)).sorted(), neu = Dictionary(uniqueKeysWithValues: da.enumerated().map { ($1, $0) }); z.tri = z.tri.map { neu[$0]! }; z.st = da.map { st[$0] }; z.quelle = da.map { quelle[$0] }; return z
    }
}

extension Importer {
    /// Figuren, Waffen, Waren, Anzeige und Klänge von Blood II. Die Dateien heißen wie bei UT2004.
    func blood2(_ g: Blut2) throws {
        let e = "b2"
        func haut(_ n: String) throws -> (String, Bild) { ("gen/b2/" + n.split(separator: "/").last!.lowercased(), try g.dtx("SKINS/" + n + ".DTX")) }
        func dazu(_ name: String, _ m: Modell, _ h: (String, Bild)) throws { guard !m.flaechen[0].tri.isEmpty, m.anzahl > 0 else { throw ImportFehler(text: "Blood II: model \(name) is empty.") }; try modell(e, name, m, [h]) }

        // Figuren, alle so groß wie ihr Treffkasten. Zeiten in Millisekunden, Reihenfolge und Anzahl stehen in Importer.figur
        let figuren = try [("", "CALEB", "CALEB1"), ("2", "OPHELIA", "OPHELIA"), ("3", "ISHMAEL", "ISHMAEL")].map { z, netz, anzug in
            let f = try g.netz("CHARACTERS/" + netz); var lagen: [(knochen: [Pose], punkte: [V3])] = []
            func rund(_ s: String, _ n: Int, zurueck: Bool = false) throws { let d = try f.dauer(s); for i in 0..<n { lagen.append(try f.lage(s, d * Float(zurueck ? n - i : i) / Float(n))) } }
            func einmal(_ s: String, _ n: Int, bis: Float) throws { let d = min(bis, try f.dauer(s)); for i in 0..<n { lagen.append(try f.lage(s, d * Float(i) / Float(n - 1))) } }
            for t in [0, 250, 500, 750, 600, 400, 200] as [Float] { lagen.append(try f.lage("idle1", t)) }   // der ganze Atemzug dauert im Original sechs Sekunden
            try rund("run_rifle", 6); try rund("fire_run_rifle", 6); try rund("fire_stand_rifle", 3); let sprung = "jmp_rifle|jump_rifle", hoch = try f.dauer(sprung), treffer = "recoil_chest|recoil_chest1"
            lagen.append(try f.lage(sprung, hoch * 0.35)); lagen.append(try f.lage(treffer, f.dauer(treffer) * 0.35)); try rund("run_rifle", 6, zurueck: true); try rund("strafe_left_rifle", 6); try rund("strafe_right_rifle", 6); try rund("swim_1pistol|swin_1pistol", 6); lagen.append(try f.lage(sprung, hoch * 0.7))
            try einmal("death_head1", 13, bis: 1333); try einmal("death_rchest1", 12, bis: 1600); try einmal("death_lleg1", 13, bis: 1600)
            let h = lagen[0].punkte.map(\.y), k = 56.5 / (h.max()! - h.min()!), weg = V3(0, 0, -24 - h.min()! * k), sh = try haut("CHARACTERS/" + anzug)
            try dazu("player" + z, f.modell(sh.0, lagen.map { $0.punkte.map { Abc.quake($0) * k + weg } }), sh)
            // Der Kopf allein fliegt beim Zerplatzen und steht in der Anzeige
            let kopf = f.nur("head"), p = kopf.quelle.map { lagen[0].punkte[$0] }; guard let oben = p.map(\.y).max(), let unten = p.map(\.y).min(), oben > unten else { throw ImportFehler(text: "Blood II: figure \(netz) lacks a head.") }
            var m = kopf.modell(sh.0, [lagen[0].punkte.map { Abc.quake($0) * (10 / (oben - unten)) }]); m.zentriere(); m.flaechen[0].bilder[0] = m.flaechen[0].bilder[0].map { $0 - V3(0, 0, 5) }; try dazu("head" + z, m, sh)
            guard let hand = f.knoten.firstIndex(where: { $0.name == "r_gun" }) else { throw ImportFehler(text: "Blood II: figure \(netz) has no hand.") }
            return (z: z, hand: lagen.prefix(Self.lebend).map { $0.knochen[hand] }, k: k, weg: weg)
        }

        // Name, Netz und Haut vor dem Auge, Lage dort (rechts, oben, vorn, aus der Tabelle des Spiels), Schussbilder, Netz in der Hand und am Boden. Schuss, 1 Ruhe, 5 Ziehen, 5 Wegstecken, 20 je Sekunde: So zählt sie cg_era.c ab
        let waffen: [(String, String, String, V3, Int, String)] = [
            ("hammer", "C_KNIFE", "KNIFE", V3(-0.4, -1.2, 0.1), 11, "KNIFEC"), ("enforcer", "BERETTA", "BERETTA", V3(0.6, -0.6, 1.9), 4, "BERETTA"), ("mini", "M16", "M16", V3(0.7, -0.9, 1.7), 4, "M16"), ("flak", "SHOTGUN", "SHOT", V3(0.5, -0.5, 0.9), 8, "SHOTGUN"),
            ("pulse", "TESLAROD", "TESLA", V3(0.5, -0.9, 1.4), 4, "TESLACANNON"), ("eight", "NAPALMCANNON", "NAPALM", V3(0.9, -0.8, 2.1), 15, "NAPALMCANNON"), ("bio", "HOWITZER", "HOWITZER", V3(0.7, -0.8, 2), 20, "HOWITZER"), ("sun", "BUGSPRAY", "BUGSPRAY", V3(1.5, -2.1, 4), 6, "BUGSPRAY"),
            ("sniper", "SNIPERRIFLE", "SNIPER", V3(0.6, -0.8, 1.9), 20, "SNIPERRIFLE"), ("war", "SINGULARITY", "SINGLE", V3(1.4, -1.9, 3.4), 10, "SINGULARITY"), ("shock", "DEATHRAY", "DEATHRAY", V3(0.7, -0.9, 1.9), 6, "DEATHRAY"), ("ripper", "FLAREPISTOL", "FLARE", V3(0.8, -0.7, 1.6), 8, "FLAREPISTOL"),
            ("four", "C4PROXIMITY", "C4PROX", V3(0, 0.5, 3), 10, "PROXIMITIES"), ("five", "C4REMOTE", "C4REMOTE", V3(0, 0.5, 3), 10, "REMOTES")]   // Lage der Bomben geschätzt, die Tabelle nennt keine
        for (n, netz, bild, weg, schuss, hand) in waffen {
            let v = try g.netz("WEAPONS/\(netz)_PV"), sh = try haut("WEAPONS/C_\(bild)_PV_T"), bombe = netz.hasPrefix("C4"), feuer = bombe ? [("start_fire", 3), ("fire", 2), ("end_fire", schuss - 5)] : [("fire", schuss)]
            var bilder: [(String, Float)] = []
            for (s, zahl) in feuer { let d = try v.dauer(s); bilder += (0..<zahl).map { (s, !bombe && Float(zahl * 50) >= d ? min(d, Float($0 * 50)) : d * Float($0) / Float(max(1, zahl - 1))) } }
            let zieh = try v.dauer("draw"), ruhe = v.folgen["idle"] != nil ? "idle" : "static_model"; bilder.append((ruhe, 0)); bilder += (0..<5).map { ("draw", zieh * Float($0) / 4) } + (0..<5).map { ("draw", zieh * Float(4 - $0) / 4) }
            if n == "sniper" { let d = try v.dauer("idle"); bilder += (0..<Self.spiel).map { ("idle", d * Float($0) / Float(Self.spiel)) } }   // nur das Gewehr atmet
            try dazu("v_" + n, v.modell(sh.0, bilder.map { s, t in try v.lage(s, t).punkte.map { (Abc.quake($0) + V3(weg.z, -weg.x, weg.y)) * 8 } }), sh)
            let sorten = n == "hammer" ? ["KNIFEC", "KNIFEO", "KNIFEI"] : [hand, hand, hand]   // jeder Erwählte hat sein eigenes Messer
            for (f, w) in zip(figuren, sorten) { let m = try g.netz("POWERUPS/\(w)_PU"), sh = try haut("POWERUPS/\(w)_PU"), p = try m.lage(m.folgen["handheld"] != nil ? "handheld" : "static_model", 0).punkte; try dazu("w\(f.z)_" + n, m.modell(sh.0, f.hand.map { h in p.map { Abc.quake(h.act($0)) * f.k + f.weg } }), sh) }
            if n != "hammer" { try ding("g_" + n, "POWERUPS/\(hand)_PU", 1) }
        }
        /// Ein Ding, das einfach daliegt oder fliegt, im Maßstab der Karten
        func ding(_ name: String, _ netz: String, _ mal: Float, _ bild: String? = nil) throws {
            let m = try g.netz(netz), sh = try haut(bild ?? netz), f = m.folgen["static_model"] != nil ? "static_model" : m.folgen.keys.sorted().first ?? ""; var z = m.modell(sh.0, [try m.lage(f, 0).punkte.map { Abc.quake($0) * Blut2.mass * mal }]); z.zentriere(); try dazu(name, z, sh)
        }
        for (n, q, m) in [("vial", "HEALTH", 0.6), ("medbox", "HEALTH", 1), ("medbox_l", "MEDKIT", 1), ("keg", "MEGAHEALTH", 1), ("shard", "WARD", 0.3), ("thigh", "WARD", 0.5), ("armor", "NECROWARD", 0.6), ("belt", "INVULNERABILITY", 1), ("udamage", "ANGER", 1), ("a_mini", "BULLETAMMO", 1), ("a_flak", "SHELLAMMO", 1), ("a_pulse", "BATTERYAMMO", 1), ("a_rocket", "FUELAMMO", 1), ("a_bio", "HOWITZERAMMO", 1), ("a_sniper", "BMGAMMO", 1), ("a_shock", "DIEBUGDIEAMMO", 1), ("a_war", "BATTERYAMMO", 1.2)] as [(String, String, Float)] { try ding(n, "POWERUPS/\(q)_PU", m) }
        for (n, q, m, b) in [("grenade", "AMMO/GRENADE", 1, nil), ("shell", "AMMO/BSHELL", 1.3, nil), ("shell2", "AMMO/SSHELL", 1, nil), ("mine", "AMMO/C4", 1, "AMMO/C4_PROX"), ("satchel", "AMMO/C4", 1, "AMMO/C4_REMOTE"), ("gib1", "WORLDOBJECTS/HEAD1", 1, nil), ("gib2", "GIBS/GIBGORE1", 1, nil), ("gib3", "GIBS/GIBGORE2", 1, nil), ("gib4", "GIBS/GIBGORE3", 1, nil)] as [(String, String, Float, String?)] { try ding(n, q, m, b) }

        // Geschosse, Blitze und Explosionen leuchten, Rauch und Abdrücke haben Deckkraft
        func reihe(_ n: String, _ q: [String], _ art: Blut2.Art = .licht) throws { for (i, s) in q.enumerated() { var b = try g.dtx("SPRITETEXTURES/\(s).DTX", art); b.links = b.w / 2; b.oben = b.h / 2; try bild(e, "\(n)\(i)", b, welt: true) } }
        try reihe("tesla", [1, 3, 5, 7].map { "TESLAPRIME_\($0)" }); try reihe("kugel", ["01", "05", "09", "13", "19"].map { "TESLABALL_" + $0 }); try reihe("teshit", [1, 3, 5, 7, 9].map { "TESLAIMP_\($0)" }); try reihe("napalm", (0..<7).map { "NAPALMPRIME_\($0 * 2 + 1)" }); try reihe("sing", (0..<13).map { String(format: "SINGLEMUS%02d", $0 * 2) })
        try reihe("brand", (0..<14).map { "FIREBALL128_\($0 * 2 + 1)" }); try reihe("boom", (1...15).map { String(format: "EXP100%02d", $0) }); try reihe("blitz", ["SHOTGUN1_1", "M16_1", "SNIPE_1", "TESLAMUZ_1"])
        for (n, q) in [("funke", "FLRGUN128_1"), ("licht", "WHITELIGHT1"), ("laser", "LASER_1"), ("ring", "SHOCKRING001")] { try reihe(n, [q]) }; try reihe("rauch", ["SMOKE001"], .deck)
        for (n, q) in [("burn", "SCORCH1"), ("bullet", "BULLETHOLE1"), ("blood", "BLOODSPLAT1")] { try marke(e, n, g.dtx("SPRITETEXTURES/\(q).DTX", .deck)) }

        func pic(_ n: String, _ q: String, leer: (Int, Int, Int)? = (255, 0, 255)) throws { try bild(e, n, g.pcx("INTERFACE/" + q + ".PCX", leer: leer), welt: false) }
        for (n, q) in [("health", "ICON_HEALTH"), ("ruest", "ICON_ARMOR"), ("randl", "BORDER_HEALTH"), ("randr", "BORDER_ARMOR"), ("randm", "BORDER_AMMO")] { try pic(n, "STATUSBAR/" + q) }
        for (n, q) in [("hammer", "C_KNIFE"), ("enforcer", "BERETTA"), ("mini", "M16"), ("flak", "SHOTGUN"), ("pulse", "TESLA"), ("eight", "NAPALM"), ("bio", "HOWITZER"), ("sun", "BUGSPRAY"), ("sniper", "SNIPER"), ("war", "SINGULARITY"), ("shock", "DEATHRAY"), ("ripper", "FLAREGUN")] { try pic("m_" + n, "STATUSBAR/WEAPONS/" + q) }
        try pic("m_four", "STATUSBAR/ITEMS/P_BOMBS"); try pic("m_five", "STATUSBAR/ITEMS/R_BOMBS"); try pic("cross", "CROSSHAIRS/CROSSHAIR00", leer: (0, 0, 0))
        for (c, b) in try g.schrift("INTERFACE/STATUSBAR/FONTS/BIG_NUMBERS") where 48..<58 ~= c { try bild(e, "d\(c - 48)", b, welt: false) }
        for (c, b) in try g.schrift("INTERFACE/FONTS/MENUFONT1") { try bild(e, "f\(c)", b, welt: false) }

        for (n, q) in [("hammer", "KNIFE/FIRE"), ("enforcer", "BERETTA/FIRE"), ("mini", "ASSAULT/FIRE"), ("minialt", "ASSAULT/ALT"), ("flak", "SHOTGUN/FIRE"), ("flakalt", "SHOTGUN/ALT"), ("ripper", "FLARE/FIRE"), ("ripperalt", "FLARE/ALT"), ("pulse", "TESLA/FIRE"), ("pulsealt", "TESLA/ALT1"), ("eight", "NAPALM/FIRE"), ("eightalt", "NAPALM/ALT"), ("bio", "HOWITZER/FIRE"), ("bioalt", "HOWITZER/ALT"),
                       ("sun", "BUGBUSTER/FIRE"), ("sunalt", "BUGBUSTER/ALT"), ("sniper", "SNIPER/FIRE"), ("war", "SINGULARITY/FIRE"), ("shock", "LASER/FIRE"), ("four", "PROXIMITIES/FIRE"), ("five", "REMOTES/FIRE")] { try klang(e, n, g.klang("WEAPONS/" + q), schuss: true) }
        var laute = [("hammeralt", "KNIFE/ALT"), ("arm", "PROXIMITIES/ARM"), ("det", "PROXIMITIES/DETECT"), ("detonate", "REMOTES/DETONATE"), ("stick", "PROXIMITIES/STICK"), ("boom", "C4/EXPLOSION_1"), ("boom2", "C4/EXPLOSION_2"), ("boom3", "C4/EXPLOSION_3"), ("naphit", "NAPALM/IMPACT"), ("plasmahit", "TESLA/IMPACT"), ("flarehit", "FLARE/IMPACT"), ("lashit", "LASER/IMPACT"), ("nuke", "SINGULARITY/IMPACT"), ("gelhit", "HOWITZER/IMPACT"),
                     ("rocketfly", "NAPALM/PROJECTILE"), ("teslafly", "TESLA/PROJECTILE"), ("nukefly", "SINGULARITY/PROJECTILE"), ("flarefly", "FLARE/PROJECTILE"), ("shellfly", "ASSAULT/PROJECTILE"), ("bounce", "ASSAULT/ALTBOUNCE"), ("fist", "IMPACTS/FLESH/IMPACT1"), ("fistwall", "IMPACTS/STONE/IMPACT1"), ("shell", "SHELLDROPS/METAL/SHELL1"), ("shell2", "SHELLDROPS/METAL/SHELL2")].map { ($0, "WEAPONS/" + $1) }
        laute += [("tele", "AMBIENT/WARP1"), ("w_pkup", "POWERUPS/WEAPON1"), ("am_pkup", "POWERUPS/AMMO1"), ("ar_pkup", "POWERUPS/ARMOUR1"), ("health", "POWERUPS/HEALTH1A"), ("bighealth", "POWERUPS/HEALTH2"), ("amp", "POWERUPS/SPECIALPOWERUPSTART1"), ("ampout", "POWERUPS/SPECIALPOWERUPEND1"), ("quad", "POWERUPS/POWERUP3"), ("respawn", "POWERUPS/POWERUP2"), ("flagtk", "SOUNDS_MULTIPATCH/CTFFLAGGRAB"), ("flagcap", "SOUNDS_MULTIPATCH/CTFFLAGCAPTURE"), ("flagret", "SOUNDS_MULTIPATCH/CTFFLAGRESPAWN"),
                  ("gib", "GIBS/FLESH/EXPLODE_1"), ("gasp", "PLAYER/UPFORAIR"), ("land", "PLAYER/FOOTSTEPS/STONE/LANDM"), ("jump", "CHOSEN/CALEB/JUMP/CALEBJUMP"), ("jumpb", "CHOSEN/OPHELIA/JUMP/OPHELIAJUMP"), ("jumpc", "CHOSEN/ISHMAEL/JUMP/ISHMAELJUMP"), ("death4b", "CHOSEN/OPHELIA/DEATH/SCREAM1_OPH"),
                  ("door", "DOORS/METALDOORO1"), ("doorend", "DOORS/METALDOORC1"), ("lift", "DOORS/LIFT1"), ("liftend", "DOORS/LIFTSTOP1"), ("button", "AMBIENT/ELEVATORSWITCH1"), ("pad", "AMBIENT/STEAM1"), ("splash", "PLAYER/FOOTSTEPS/WATER/LANDM"), ("waterin", "PLAYER/DOWNINWATER"), ("waterout", "PLAYER/UPFORAIR")]
        for i in 1...4 { laute += [("ric\(i)", "WEAPONS/IMPACTS/STONE/IMPACT\(i + 1)"), ("death\(i)", "CHOSEN/CALEB/DEATH/DIE\(i)_CAL"), ("pain\(i)", "CHOSEN/CALEB/PAIN/PAIN\(i)_CAL"), ("pain\(i)b", "CHOSEN/OPHELIA/PAIN/PN\(i)_OPH"), ("death\(i)c", "CHOSEN/ISHMAEL/DEATH/B2DEATH\(i)_ISH"), ("pain\(i)c", "CHOSEN/ISHMAEL/PAIN/B2PAIN\(i)_ISH")]; if i < 4 { laute.append(("death\(i)b", "CHOSEN/OPHELIA/DEATH/DEATH\(i)_OPH")) } }
        for (i, q) in ["LEFTM", "RIGHTM", "LEFTF", "RIGHTF"].enumerated() { laute += [("step\(i + 1)", "PLAYER/FOOTSTEPS/STONE/" + q), ("metal\(i + 1)", "PLAYER/FOOTSTEPS/METAL/" + q)] }
        for (n, q) in laute { try beiwerk(e, n, g.klang(q)) }
    }
}
