import Foundation
#if canImport(simd)
import simd
#endif

/// Figuren, Waffen, Waren, Anzeige und Klänge aus Turok 2. Die Dateien heißen wie bei UT2004, cg_era.c behandelt beide Ären weitgehend gleich.
extension Importer {
    /// Eine Figur ist 242 Einheiten hoch, ein Spieler in Quake 3 rund 60.
    static let massT: Float = 0.25

    /// Shader einer Fläche. Flaggen: 2 leuchtet selbst, 16 spiegelt die Umgebung. Ohne Bild: glattes Metall in einer Farbe
    func hautT(_ t: Turok, _ s: Turok.Satz, _ n: Turok.Netz, farbe: V3? = nil) throws -> String {
        let f = V3(Float(n.farbe & 255), Float(n.farbe >> 8 & 255), Float(n.farbe >> 16 & 255)) / 255, hex = String(format: "%06x", n.farbe & 0xffffff); func c(_ v: V3) -> String { "( \(v.x) \(v.y) \(v.z) )" }
        let glanz = " {\n  map gen/tk/m_env.tga\n  blendFunc add\n  tcGen environment\n  rgbGen const ( 0.22 0.22 0.24 )\n }\n"
        if n.bild < 0 {
            let sh = "gen/tk/c_" + hex; if erledigt[sh] == nil { erledigt[sh] = sh; shader += "\(sh)\n{\n cull disable\n {\n  map $whiteimage\n  rgbGen lightingDiffuse\n }\n {\n  map $whiteimage\n  blendFunc filter\n  rgbGen const \(c(simd_max(f, V3(repeating: 0.05))))\n }\n\(glanz)}\n" }
            return sh
        }
        let b = try t.textur(s, n.bild), name = b.name.map { $0.isLetter || $0.isNumber ? String($0) : "_" }.joined(), leuchtet = b.leuchtet && n.art & 16 == 0, sh = "gen/tk/\(name)" + (leuchtet ? "_" + hex : "") + (n.art & 16 != 0 ? "_e" : n.art & 2 != 0 ? "_h" : "")
        if erledigt[sh] == nil {
            let p = try t.bild(s, n.bild, farbe: leuchtet ? farbe ?? simd_max(f, V3(repeating: 0.3)) : V3(1, 1, 1)); erledigt[sh] = sh; try schreib(sh + ".tga", p.tga(Unreal.palette, mal: 1).0)
            shader += "\(sh)\n{\n cull disable\n {\n  map \(sh).tga\n" + (leuchtet ? "  blendFunc add\n  rgbGen identity\n" : (p.px.contains { $0 < 0 } ? "  alphaFunc GE128\n  depthWrite\n" : "") + "  rgbGen \(n.art & 2 != 0 ? "identityLighting" : "lightingDiffuse")\n" + (n.art & 16 != 0 ? "  tcGen environment\n" : "")) + " }\n}\n"
        }
        return sh
    }
    /// Netze mit den Lagen ihrer Knochen in jedem Bild, zusammengefasst nach Shader. `lage` rechnet in die Achsen von Quake 3 um.
    func formT(_ t: Turok, _ s: Turok.Satz, _ netze: [Turok.Netz], _ posen: [[Pose]], farbe: V3? = nil, nur: Set<Int>? = nil, _ lage: (V3) -> V3) throws -> Modell {
        var f: [Modell.Flaeche] = [], platz: [String: Int] = [:]
        for n in netze {
            let tri = stride(from: 0, to: n.tri.count, by: 3).filter { i in nur.map { w in (0..<3).allSatisfy { w.contains(n.ecken[n.tri[i + $0]].knochen) } } ?? true }.flatMap { Array(n.tri[$0..<($0 + 3)]) }; if tri.isEmpty { continue }
            let sh = try hautT(t, s, n, farbe: farbe), k = platz[sh] ?? f.count; if k == f.count { platz[sh] = k; f.append(.init(shader: sh)); f[k].bilder = Array(repeating: [], count: max(1, posen.count)) }
            let ab = f[k].st.count; f[k].tri += tri.map { $0 + ab }; f[k].st += n.ecken.map(\.st)
            for i in f[k].bilder.indices { f[k].bilder[i] += n.ecken.map { e in lage(posen.isEmpty || !posen[i].indices.contains(e.knochen) ? e.p : posen[i][e.knochen].act(e.p)) } }
        }
        guard !f.isEmpty else { throw ImportFehler(text: "Turok 2: a model has no surface.") }; return Modell(flaechen: f)
    }

    func turok(_ t: Turok) throws {
        let s = try t.figuren, namen = Dictionary(s.bilder.indices.compactMap { i in (try? t.textur(s, i)).map { ($0.name, i) } }) { a, _ in a }
        func bild(_ n: String, _ k: Int = 0, _ f: V3 = V3(1, 1, 1)) throws -> Bild { guard let i = namen[n] else { throw ImportFehler(text: "Turok 2: texture \(n) is missing.") }; return try t.bild(s, i, k, farbe: f) }
        func pic(_ n: String, _ b: Bild, _ gross: Float = 0) throws { let m = gross > 0 ? gross / Float(b.w) : 1; try self.bild("tk", n, b, welt: gross > 0, mass: (m, m)) }
        try schreib("gen/tk/m_env.tga", bild("env").tga(Unreal.palette, mal: 1).0)
        try himmelT(bild("sky2"), bild("clouds-1"))

        // Figuren: Turok, Adon und der Fireborn teilen sich ein Skelett. Bilder wie bei UT2004: 7 Ruhe, 6 Laufen, 6 Laufen mit Schuss, 3 Schuss, Sprung, Treffer, je 6 rückwärts, links, rechts und schwimmen, Fallen, Tode zu 13, 12 und 13
        let folgen: [(Int, Int, Bool)] = [(1, 7, true), (2010, 6, true), (2010, 6, true), (1, 3, false), (2010, 1, false), (4400, 1, false), (2015, 6, true), (2050, 6, true), (2060, 6, true), (2210, 6, true), (2010, 1, false), (7000, 13, false), (7200, 12, false), (7505, 13, false)]; var haltung: [[Pose]] = []
        for (nr, (id, n, kreis)) in folgen.enumerated() {
            let f = try t.folge(s, 551, id)
            for i in 0..<n {
                var p = f.lage(n == 1 ? f.dauer / 2 : nr == 3 ? 0 : f.dauer * Float(i) / Float(kreis ? n : n - 1))
                let stoss: Float = nr == 2 ? Float(i % 2) * 10 : nr == 3 ? Float(2 - i) * 8 : 0; for k in 15..<min(23, p.count) { p[k].t.y += stoss }   // Rückstoß in den Armen, eine eigene Bewegung dafür gibt es nicht
                haltung.append(p)
            }
        }
        func figur(_ v: V3) -> V3 { V3(-v.y, v.x, v.z) * Self.massT + V3(0, 0, -24) }
        for (n, v) in [("player", 0), ("player2", 1), ("player3", 5)] { try modell("tk", n, formT(t, s, t.netze(s, 551, v), haltung, figur), []) }
        for (n, teile) in [("gib1", [13, 14]), ("gib2", [16, 17, 18]), ("gib3", [8, 9]), ("gib4", [11, 12])] as [(String, Set<Int>)] {
            var m = try formT(t, s, t.netze(s, 551), [haltung[0]], nur: teile) { V3(-$0.y, $0.x, $0.z) * Self.massT }; mittig(&m); try modell("tk", n, m, [])
        }

        // Waffe: Modell vor dem Auge, Augpunkt darin, Bilder beim Schuss (20 je Sekunde) und welchen Teil der Bewegung sie zeigen, Ausführung in der Hand der Figur, Modell am Boden, dessen Länge
        let waffen: [(String, Int, V3, Int, Float, Int?, Int, Float)] = [
            ("hammer", 1212, V3(490, 1300, 1450), 18, 1, nil, 0, 0), ("mini", 790, V3(650, 750, 1350), 4, 0.2, 22, 791, 32), ("flak", 986, V3(750, 850, 1450), 17, 1, 25, 985, 46), ("pulse", 545, V3(750, 2000, 700), 8, 1, 12, 582, 46), ("enforcer", 909, V3(650, 900, 1550), 12, 1, 20, 908, 42),
            ("eight", 974, V3(950, 1000, 1500), 14, 0.4, 17, 973, 42), ("bio", 612, V3(350, 800, 1600), 14, 1, 16, 613, 44), ("sniper", 336, V3(420, 800, 1500), 17, 1, 15, 335, 42), ("war", 863, V3(700, 1300, 2000), 21, 1, 23, 0, 0),
            ("four", 987, V3(750, 850, 1450), 20, 1, 26, 162, 46), ("sun", 563, V3(-180, -440, 670), 4, 0.2, 21, 562, 62)]
        for (n, m, auge, zahl, teil, hand, boden, lang) in waffen {
            let schuss = try t.folge(s, m, 20210), ruhe = try t.folge(s, m, 20100), zieh = try t.folge(s, m, 20000), weg = try t.folge(s, m, 20010)
            let posen = (0..<zahl).map { schuss.lage(schuss.dauer * teil * Float($0) / Float(zahl)) } + [ruhe.lage(0)] + (0..<5).map { zieh.lage(zieh.dauer * Float($0) / 4) } + (0..<5).map { weg.lage(weg.dauer * Float($0) / 4) } + (0..<Self.spiel).map { ruhe.lage(ruhe.dauer * Float($0) / Float(Self.spiel)) }
            var v = try formT(t, s, t.netze(s, m), posen) { V3(auge.y - $0.y, $0.x - auge.x, $0.z - auge.z) / 30 }
            if !["hammer", "sniper", "sun"].contains(n) { v.flaechen.append(try blitzT(v, zahl, n == "enforcer" ? V3(0.5, 1, 0.6) : V3(1, 0.8, 0.45), bild("muzflsh"), n == "enforcer")) }
            try modell("tk", "v_" + n, v, [])
            if let hand { let w = try formT(t, s, t.netze(s, 551, hand), haltung, figur); try modell("tk", "w_" + n, w, []) /* für alle Figuren */ }
            if boden > 0 { try fund("g_" + n, boden, lang) }
        }
        /// Was am Boden liegt oder fliegt: um die Mitte, die längste Seite bekommt die Länge `lang`
        func fund(_ n: String, _ m: Int, _ lang: Float, _ farbe: V3? = nil, variante: Int = 0, achsen lage: (V3) -> V3 = { V3(-$0.y, $0.x, $0.z) }) throws {
            var z = try formT(t, s, t.netze(s, m, variante), [], farbe: farbe, lage); mittig(&z, lang); try modell("tk", n, z, [])
        }
        // Razor Wind hat vor dem Auge kein eigenes Modell: Die Scheibe liegt rechts unten, ist nach dem Wurf fort und kommt zurück
        let scheibe = try t.netze(s, 971), hoch: [Float] = [0, -40, -40, -40, -40, -40, -40, -20, -8] + [0] + [-24, -18, -12, -6, 0] + [0, -6, -12, -18, -24]
        let kipp = simd_quatf(angle: -0.5, axis: V3(0, 1, 0)) * simd_quatf(angle: 0.35, axis: V3(1, 0, 0)), blatt = hoch.enumerated().map { i, h in Array(repeating: Pose(q: kipp * simd_quatf(angle: Float(i) * 0.7, axis: V3(0, 0, 1)), t: V3(48, -26, -26 + h)), count: 1) }
        try modell("tk", "v_shock", formT(t, s, scheibe.map { n in var z = n; for i in z.ecken.indices { let p = z.ecken[i].p; z.ecken[i].p = V3(p.x, -p.z, p.y) * 0.62; z.ecken[i].knochen = 0 }; return z }, blatt) { $0 }, [])
        let rasier = try formT(t, s, t.netze(s, 551, 24), haltung, figur); try modell("tk", "w_shock", rasier, [])
        // Der PFM Layer ebenso: eine Mine in der Hand, nach dem Wurf kommt die nächste von unten
        let wurf: [Float] = [0, -40, -40, -40, -40, -40, -40, -30, -20, -10] + [0] + [-24, -18, -12, -6, 0] + [0, -6, -12, -18, -24] + Array(repeating: 0, count: Self.spiel)
        try modell("tk", "v_ripper", formT(t, s, t.netze(s, 897).map { n in var z = n; for i in z.ecken.indices { z.ecken[i].p = z.ecken[i].p * 0.3; z.ecken[i].knochen = 0 }; return z }, wurf.enumerated().map { i, h in [Pose(q: kipp, t: V3(40, -16, -16 + h + (i > 20 ? sin(Float(i - 21) / Float(Self.spiel) * 2 * .pi) * 0.4 : 0)))] }) { $0 }, [])
        let griff = try t.netze(s, 551, 24).flatMap(\.ecken), faust = griff.reduce(V3()) { $0 + $1.p } / Float(griff.count)
        try modell("tk", "w_ripper", formT(t, s, t.netze(s, 897).map { n in var z = n; for i in z.ecken.indices { z.ecken[i].p += faust; z.ecken[i].knochen = griff[0].knochen }; return z }, haltung, figur), [])
        let flach: (V3) -> V3 = { V3($0.x, -$0.z, $0.y) }, vorn: (V3) -> V3 = { V3($0.z, $0.x, $0.y) }
        try fund("g_shock", 971, 36, achsen: flach); try fund("g_war", 551, 56, variante: 23); try fund("blade", 971, 26, achsen: flach)
        for (n, m, lang, farbe) in [("medbox", 231, 22, nil), ("medbox_l", 604, 26, nil), ("vial", 993, 16, nil), ("keg", 869, 34, nil), ("shard", 984, 14, V3(0.3, 0.6, 1)), ("thigh", 984, 26, V3(0.3, 0.6, 1)), ("armor", 983, 36, V3(1, 0.45, 0.2)), ("udamage", 867, 44, V3(0.55, 0.35, 1)),
                                    ("a_mini", 386, 22, nil), ("a_flak", 541, 16, nil), ("a_pulse", 910, 22, nil), ("a_rocket", 975, 28, nil), ("a_bio", 614, 26, nil), ("a_sniper", 237, 18, nil), ("a_war", 864, 28, nil)] as [(String, Int, Float, V3?)] { try fund(n, m, lang, farbe) }
        try fund("a_shock", 971, 20, achsen: flach); try fund("rocket", 396, 26, achsen: vorn); try fund("warhead", 396, 48, achsen: vorn); try fund("gel", 525, 12); try fund("g_ripper", 899, 30); try fund("mine", 897, 22); try fund("bore", 237, 14)

        // Anzeige und Schrift
        for (n, q) in [("hammer", "warbl"), ("mini", "mag"), ("flak", "shtgn"), ("pulse", "fire"), ("enforcer", "plasm"), ("eight", "scorp"), ("bio", "gren"), ("sniper", "bore"), ("war", "nuke"), ("shock", "blade"), ("four", "shred"), ("sun", "flame"), ("ripper", "pfm")] { var b = try bild("qs-" + q); b.deck = Bytes(repeating: 255, count: b.px.count); try pic("i_" + n, b) }
        for (c, b) in t.schrift() { try pic("f\(c)", b) }
        for (n, q) in [("face", "faceturk2"), ("face2", "dm-ad-face"), ("face3", "f1head2")] { let b = try bild(q); var z = Bild(b.w, b.w); z.px = Array(b.px[(b.px.count - b.w * b.w)...]); z.deck = Bytes(repeating: 255, count: z.px.count); try pic(n, z) }   // Der Fireborn hat keine Vorderseite, nur die Seite mit dem Auge. Adons Haut zeigt das Gesicht zweimal, die untere Hälfte steht aufrecht
        // Druckstellen: Das Bild ist seine eigene Deckkraft
        func fleck(_ n: String, _ b: Bild, _ f: V3, _ kraft: Float) throws { var z = b; z.deck = b.px.map { let k = max(0, Int($0)) * 3; return UInt8(min(255, Float(max(Unreal.palette[k], Unreal.palette[k + 1], Unreal.palette[k + 2])) * kraft)) }; z.px = Array(repeating: Unreal.farbe(Int(f.x), Int(f.y), Int(f.z)), count: b.px.count); try marke("tk", n, z) }
        try fleck("burn", bild("scorch"), V3(12, 10, 8), 1.2); try fleck("bullet", bild("ballsoft"), V3(16, 14, 12), 1); var blut = try bild("bdpool01", 7); blut.deck = blut.px.map { $0 < 0 ? 0 : 220 }; try marke("tk", "blood", blut)
        // Feuer: aus Helligkeit wird Glut, erst rot, dann gelb, dann weiß
        let glut = V3(3.2, 1.6, 0.6), gruen = V3(0.5, 1.6, 0.8), blau = V3(0.6, 0.9, 2)
        for (n, q, zahl, gross, f) in [("uboomA", "kaboom01", 8, 150, glut), ("uboomB", "firbal01", 8, 130, glut), ("unukex", "plodel01", 8, 640, glut), ("uplasm", "plmshm01", 5, 56, gruen), ("ushock", "ring01", 12, 90, blau)] as [(String, String, Int, Float, V3)] {
            let bilder = try t.textur(s, namen[q] ?? 0).bilder; for i in 0..<zahl { try pic("\(n)\(i)", bild(q, min(bilder - 1, i * bilder / zahl), f), gross) }
        }
        try pic("bolt", bild("bllglw01", 0, V3(0.45, 1.4, 0.7)), 26)

        // Klänge, die Nummern stehen mit Namen in t2snd.spc
        for (n, q) in [("hammer", 8), ("hammer2", 10), ("mini", 556), ("pulse", 551), ("enforcer", 18), ("eight", 162), ("bio", 28), ("sniper", 103), ("war", 717), ("shock", 9), ("ripper", 26), ("sun", 27)] { try klang("tk", n, t.klang(q), schuss: true) }
        try klang("tk", "flak", gemischt(t.klang(19), [(t.klang(38), ab: 0.6), (t.klang(4), ab: 0.8)]), schuss: true)   // Durchladen, Zeiten aus der Animation
        try klang("tk", "four", gemischt(t.klang(19), [(t.klang(770), ab: 0.12)]), schuss: true)   // der Shredder schießt wie die Schrotflinte, dazu seine Querschläger
        try beiwerk("tk", "pulsedown", t.klang(23))
        for (n, q) in [("boom", 30), ("nuke", 716), ("plasmahit", 899), ("shockhit", 703), ("gelhit", 31), ("bladehit", 702), ("bounce", 95), ("tele", 546), ("w_pkup", 491), ("am_pkup", 4), ("ar_pkup", 889), ("health", 174), ("bighealth", 174), ("amp", 120), ("gib", 168), ("jump", 218), ("land", 213),
                       ("death1", 184), ("death2", 185), ("death3", 186), ("death4", 192), ("pain1", 208), ("pain2", 209), ("pain3", 210), ("pain4", 211),
                       ("death1b", 606), ("death2b", 607), ("death3b", 606), ("death4b", 607), ("pain1b", 733), ("pain2b", 734), ("pain3b", 608), ("pain4b", 609), ("jumpb", 731), ("landb", 213), ("rocketfly", 550), ("bladefly", 552), ("boring", 104)] { try klang("tk", n, t.klang(q)) }   // Adon stirbt im Original stumm, hier leiht ihr Nala die Stimme
        for (n, q) in [("door", 865), ("doorend", 811), ("lift", 789), ("liftend", 790), ("button", 888), ("pad", 479), ("quad", 895), ("respawn", 480), ("splash", 161), ("waterin", 160), ("waterout", 159), ("step1", 523), ("step2", 527), ("step3", 524), ("step4", 528), ("metal1", 908), ("metal2", 909), ("metal3", 910), ("metal4", 908)] { try beiwerk("tk", n, t.klang(q)) }
    }
    private func mittig(_ m: inout Modell, _ lang: Float? = nil) {
        let p = m.flaechen.flatMap { $0.bilder[0] }, a = p.reduce(p[0]) { simd_min($0, $1) }, b = p.reduce(p[0]) { simd_max($0, $1) }, k = lang.map { $0 / max(1, (b - a).max()) } ?? 1
        for i in m.flaechen.indices { m.flaechen[i].bilder[0] = m.flaechen[i].bilder[0].map { ($0 - (a + b) / 2) * k } }
    }
    /// Mündungsfeuer: ein Stern vor der vordersten Stelle der Waffe, nur kurz nach dem Schuss, sonst auf einen Punkt geschrumpft
    private func blitzT(_ v: Modell, _ zahl: Int, _ farbe: V3, _ b: Bild, _ gruen: Bool) throws -> Modell.Flaeche {
        let sh = "gen/tk/m_muz"; if erledigt[sh] == nil { erledigt[sh] = sh; try schreib(sh + ".tga", b.tga(Unreal.palette, mal: 1).0) }
        let fl = sh + (gruen ? "_g" : "_f"); if erledigt[fl] == nil { erledigt[fl] = fl; shader += "\(fl)\n{\n cull disable\n {\n  map \(sh).tga\n  blendFunc add\n  rgbGen const ( \(farbe.x) \(farbe.y) \(farbe.z) )\n }\n}\n" }
        var f = Modell.Flaeche(shader: fl, tri: [0, 1, 2, 0, 2, 3], st: [(0, 0), (1, 0), (1, 1), (0, 1)])
        f.bilder = v.flaechen[0].bilder.indices.map { i in
            let p = v.flaechen.flatMap { $0.bilder[i] }, x = p.map(\.x).max() ?? 0, spitze = p.filter { $0.x > x - 4 }, m = spitze.reduce(V3(), +) / Float(max(1, spitze.count)), an = i < zahl && (zahl < 6 ? i % 2 == 0 : i < 2)
            return (0..<4).map { let w = (Float($0) + 0.5) * .pi / 2 + Float(i) * 0.8; return m + (an ? V3(0, cos(w), sin(w)) * 0.3 * m.x : V3()) }
        }
        return f
    }
    /// Himmel über den Maps der anderen Spiele. Im Original zogen zwei Wolkenbilder über eine Farbe, hier als fester Würfel
    private func himmelT(_ a: Bild, _ b: Bild) throws {
        func hell(_ q: Bild, _ u: Float, _ v: Float) -> Float {   // zwischen den Bildpunkten gemittelt
            let x = u * Float(q.w), y = v * Float(q.h), x0 = x.rounded(.down), y0 = y.rounded(.down), fx = x - x0, fy = y - y0; func p(_ i: Float, _ j: Float) -> Float { let m = ((Int(i) % q.w) + q.w) % q.w, n = ((Int(j) % q.h) + q.h) % q.h; return Float(Unreal.palette[Int(max(0, q.px[n * q.w + m])) * 3 + 1]) / 255 }
            return (p(x0, y0) * (1 - fx) + p(x0 + 1, y0) * fx) * (1 - fy) + (p(x0, y0 + 1) * (1 - fx) + p(x0 + 1, y0 + 1) * fx) * fy
        }
        let n = 256, unten = V3(150, 128, 96), oben = V3(38, 58, 82), wolke = V3(235, 205, 160)
        for (s, vorn, rechts, hoch) in [("rt", V3(1, 0, 0), V3(0, -1, 0), V3(0, 0, 1)), ("lf", V3(-1, 0, 0), V3(0, 1, 0), V3(0, 0, 1)), ("bk", V3(0, 1, 0), V3(1, 0, 0), V3(0, 0, 1)), ("ft", V3(0, -1, 0), V3(-1, 0, 0), V3(0, 0, 1)), ("up", V3(0, 0, 1), V3(0, -1, 0), V3(-1, 0, 0)), ("dn", V3(0, 0, -1), V3(0, -1, 0), V3(1, 0, 0))] {
            var z = Bild(n, n)
            for i in 0..<n * n {
                let r = simd_normalize(vorn + rechts * (2 * (Float(i % n) + 0.5) / Float(n) - 1) + hoch * (1 - 2 * (Float(i / n) + 0.5) / Float(n))), h = max(0, r.z), k = min(1, h * 1.6), grund = unten * (1 - k) + oben * k
                let u = r.x / (h + 0.12), v = r.y / (h + 0.12), d = min(1, (hell(a, u * 0.35, v * 0.35) * 1.4 + hell(b, u * 0.9, v * 0.9) * 0.7) * min(1, h * 5)), f = grund + (wolke - grund) * d * 0.75
                z.px[i] = Unreal.farbe(Int(f.x), Int(f.y), Int(f.z))
            }
            try schreib("gen/env/tksky_\(s).tga", z.tga(Unreal.palette, mal: 1).0)
        }
    }
}
