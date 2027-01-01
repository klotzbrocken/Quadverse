import Foundation
#if canImport(simd)
import simd
#endif

/// Figuren, Waffen, Waren, Anzeige und Klänge aus Hexen II. Die Dateien heißen wie bei UT2004, cg_era.c behandelt diese Ären weitgehend gleich. Die Formate sind die von Quake 1, die Palette ist eine andere.
extension Importer {
    func hexen(_ p: Paks) throws {
        var p = p; p.ergaenze(try? Paks(p.ordner.standardizedFileURL.deletingLastPathComponent().appending(path: "portals")))   // Portal of Praevus liegt neben data1, daraus kommt nur die Firestorm
        func fein(_ b: Bild, _ n: String...) -> Bild { guard let h = hd["h2"] else { return b }; return n.map { h.hdFuer(b, $0, "textures/" + $0) }.first { $0.hd != nil } ?? b }
        /// Kennzeichen eines Modells: 0x1000 und 0x4000 heißen, dass Farbe 0 ein Loch ist
        func modellH(_ name: String, _ datei: String, _ folge: [Int]? = nil, gross: Float = 1, hoch: Float = 0, leuchtet: Bool = false) throws {
            let b = try p.lies("models/\(datei).mdl"), sh = "gen/h2/\(datei)" + (leuchtet ? "_h" : ""); var (m, s) = try mdl(b, shader: sh); let loch = b.i32(76) & 0x5000 != 0
            for i in m.flaechen.indices {
                let alle = m.flaechen[i].bilder; if let folge { m.flaechen[i].bilder = try folge.map { n in guard alle.indices.contains(n) else { throw ImportFehler(text: "Hexen II: \(datei).mdl has too few frames.") }; return alle[n] } }
                if gross != 1 || hoch != 0 { m.flaechen[i].bilder = m.flaechen[i].bilder.map { $0.map { $0 * gross + V3(0, 0, hoch) } } }
            }
            try modell("h2", name, m, []); guard erledigt[sh] == nil, let haut = s.first.map({ fein($0, "models/\(datei)_0", "models/\(datei).mdl_0") }) else { return }; erledigt[sh] = sh
            var z = loch || leuchtet ? Bild(haut.w, haut.h, haut.px.map { UInt8($0) }, durchsichtig: 0) : haut; z.hd = haut.hd; try schreibBild("h2", sh, z, mal: 2)
            shader += "\(sh)\n{\n cull disable\n {\n  map \(sh).tga\n  \(leuchtet ? "blendFunc add\n  rgbGen identity" : (loch ? "alphaFunc GE128\n  depthWrite\n  " : "") + "rgbGen lightingDiffuse")\n }\n}\n"
        }
        func gfx(_ n: String, _ ziel: String? = nil) throws { let l = try p.lies("gfx/\(n).lmp"); try bild("h2", ziel ?? n, fein(Bild(l.i32(0), l.i32(4), l.teil(8, l.i32(0) * l.i32(4)), durchsichtig: 255), "gfx/\(n)"), welt: false) }
        func sprite(_ ziel: String, _ n: String, _ gross: Float = 1) throws {
            let b = try p.lies("models/\(n).spr"); var o = 36
            for i in 0..<b.i32(24) { let w = b.i32(o + 12), h = b.i32(o + 16); try bild("h2", "\(ziel)\(i)", fein(Bild(w, h, b.teil(o + 20, w * h), durchsichtig: 255), "models/\(n)_\(i)", "models/\(n).spr_\(i)"), welt: true, mass: (gross, gross)); o += 20 + w * h }
        }
        /// n Bilder gleichmäßig aus a...b, b < a läuft rückwärts
        func wahl(_ a: Int, _ b: Int, _ n: Int) -> [Int] { (0..<n).map { a + Int((Float(b - a) * Float($0) / Float(max(1, n - 1))).rounded()) } }

        // Figuren stehen auf ihrem Ursprung. Bilder wie bei UT2004, der dritte Tod ist der ohne Kopf
        for (n, d, ruhe, lauf, hieb, schmerz, sprung, tod, kopf) in [("player", "paladin", 235, 197, (15, 26), 166, 140, 47, 67), ("player2", "assassin", 227, 189, (15, 18), 158, 132, 39, 59), ("player3", "necro", 216, 205, (174, 181), 197, 203, 20, 40)] {
            let a = wahl(ruhe, ruhe + 12, 7) + (0..<6).map { lauf + 2 * $0 }, b = wahl(hieb.0, hieb.1, 6) + wahl(hieb.0, hieb.1, 3) + [sprung + 5, schmerz + 3]
            let schritte = a.suffix(6), rest = Array(schritte.reversed()) + schritte + schritte + schritte + [sprung + 9]   // seitwärts und im Wasser lief man im Original wie vorwärts
            try modellH(n, d, a + b + rest + wahl(tod, tod + 19, 13) + wahl(tod, tod + 19, 12) + wahl(kopf, kopf + (d == "necro" ? 19 : 27), 13), hoch: -24)
        }
        try modellH("head", "h_pal"); try modellH("head2", "h_ass"); try modellH("head3", "h_nec"); for (n, d) in [("gib1", "flesh1"), ("gib2", "flesh2"), ("gib3", "flesh3"), ("gib4", "flesh2")] { try modellH(n, d) }
        // In der Hand: Schuss, ein Bild Ruhe, 5 Ziehen, 5 Wegstecken (gab es nicht, das Ziehen rückwärts), dahinter die Bewegung in der Ruhe. Alles 20 Bilder je Sekunde
        for (n, d, schuss, ruhe, zieh, spiel) in [("hammer", "gauntlet", (1, 13), 0, (56, 68), nil), ("mini", "purifier", (1, 12), 0, (25, 36), nil), ("flak", "spllbook", (0, 11), 39, (111, 117), (39, 60)), ("pulse", "spllbook", (61, 68), 69, (91, 110), (69, 90)), ("eight", "meteor", (19, 27), 0, (1, 18), nil),
                                                  ("bio", "v_assgr", (7, 18), 6, (0, 6), nil), ("sun", "sunstaff", (0, 9), 14, (45, 58), (14, 44)), ("sniper", "scarabst", (0, 14), 24, (32, 43), nil), ("war", "ravenstf", (1, 4), 0, (5, 16), nil), ("ripper", "crossbow", (15, 32), 33, (0, 14), nil),
                                                  ("enforcer", "icestaff", (0, 14), 15, (40, 49), (15, 30)), ("shock", "axe", (1, 19), 0, (19, 1), nil),
                                                  ("four", "vorpal", (23, 35), 0, (5, 1), nil), ("five", "warhamer", (0, 11), 0, (50, 58), nil)] as [(String, String, (Int, Int), Int, (Int, Int), (Int, Int)?)] {
            try modellH("v_" + n, d, Array(schuss.0...schuss.1) + [ruhe] + wahl(zieh.0, zieh.1, 5) + wahl(zieh.1, zieh.0, 5) + (spiel.map { Array($0.0...$0.1) } ?? []))
        }
        // Instagib: die Firestorm der Dämonin. Beim Schuss schlagen die Klappen des Feuerkorbs zu und gehen wieder auf, danach die Ruhe
        if p.hat("models/sucwp3.mdl"), p.hat("sound/succubus/flampow.wav") { try modellH("v_storm", "sucwp3", Array(54...131)); try klang("h2", "storm", leseWav(p.lies("sound/succubus/flampow.wav")), schuss: true) }
        // Womit Assassine und Nekromant zuschlagen: der Katar und die Sichel. So viele Bilder wie die Panzerhandschuhe
        for (n, d, hieb, zieh) in [("v2_hammer", "punchdgr", 1...8, (53, 46)), ("v3_hammer", "sickle", 1...9, (39, 30))] { try modellH(n, d, Array(hieb) + Array(repeating: 0, count: 14 - hieb.count) + wahl(zieh.0, zieh.1, 5) + wahl(zieh.1, zieh.0, 5)) }
        // Fundstücke. Die vierte Waffe bestand aus zwei Hälften, hier liegt die größere
        for (n, d) in [("mini", "w_l41_c1"), ("flak", "w_l3_c3"), ("pulse", "w_l2_c3"), ("eight", "w_l3_c2"), ("bio", "w_l3_c4"), ("sun", "w_l42_c2"), ("sniper", "w_l41_c4"), ("war", "w_l41_c3"), ("ripper", "w_l2_c4"), ("enforcer", "w_l2_c2"), ("shock", "w_l3_c1"), ("four", "w_l2_c1")] { try modellH("g_" + n, d) }
        for (n, d) in [("vial", "i_hboost"), ("medbox", "a_hboost"), ("keg", "a_shbost"), ("shard", "i_bracer"), ("thigh", "i_helmet"), ("armor", "i_bplate"), ("udamage", "a_tome"), ("a_mini", "i_btmana"), ("a_flak", "i_gmana"), ("a_pulse", "i_bmana"), ("a_rocket", "i_gmana"), ("a_bio", "i_gmana"), ("a_sniper", "i_btmana"), ("a_shock", "i_btmana"), ("a_war", "i_btmana"),
                       ("rocket", "tempmetr"), ("gel", "assgren"), ("warhead", "vindsht1"), ("chunk", "boneshrd"), ("arrow", "arrow"), ("fire", "purfir1"), ("ice", "iceshot1"), ("blade", "axblade"), ("bore", "scrbstp1"), ("chain", "stchain")] { try modellH(n, d) }
        try modellH("medbox_l", "a_hboost", gross: 1.4); try modellH("ball", "ball", gross: 0.6, leuchtet: true); try modellH("star", "star", gross: 0.3, leuchtet: true)

        // Anzeige und Schrift
        for n in ["topbar1", "topbar2", "topbumpl", "topbumpm", "topbumpr", "hpchain", "hpgem", "chnlcov", "chnrcov", "bmana", "gmana", "bmanacov", "gmanacov"] + (1...16).map({ "pwrbook\($0)" }) { try gfx(n) }
        try gfx("cport1", "face"); try gfx("cport4", "face2"); try gfx("cport3", "face3"); try gfx("menu/title8", "RANKING")
        let wad = try Wad(p.lies("gfx.wad")); for i in 0...9 { let d = try wad.lies("NUM_\(i)"); try bild("h2", "NUM_\(i)", Bild(d.i32(0), d.i32(4), d.teil(8, d.i32(0) * d.i32(4)), durchsichtig: 255), welt: false) }
        func schriftH(_ t: Bytes, _ breit: Int, _ name: String, _ ab: Int, _ zeichen: Range<Int>) throws {
            for c in zeichen { var b = Bild(8, 8); let k = c - ab; for i in 0..<64 { let q = Int(t[(k / breit * 8 + i / 8) * breit * 8 + k % breit * 8 + i % 8]); b.px[i] = q == 0 ? -1 : Int16(q) }; try bild("h2", "\(name)\(c)", b, welt: false) }
        }
        try schriftH(p.lies("gfx/menu/conchars.lmp").teil(0, 32768), 32, "f", 0, 33..<127); try schriftH(wad.lies("TINYFONT").teil(0, 4096), 16, "t", 32, 48..<58)
        try sprite("boom", "bg_expld", 1.3); try sprite("magic", "mm_expld"); try sprite("spark", "sm_expld"); try sprite("raven", "xpspblue", 1.6); try sprite("frost", "icehit", 0.5); try sprite("smoke", "whtsmk1", 0.5)

        // Klänge
        func ton(_ n: String) throws -> ([Float], Int) { try leseWav(p.lies("sound/\(n).wav")) }
        for (n, q) in [("hammer", "weapons/gaunt1"), ("mini", "paladin/purfire"), ("flak", "necro/bonefnrm"), ("pulse", "necro/mmfire"), ("eight", "crusader/metfire"), ("bio", "misc/whoosh"), ("sun", "crusader/sunstart"), ("sniper", "assassin/pincer"), ("war", "raven/rfire1"), ("ripper", "assassin/firebolt"), ("enforcer", "crusader/icefire"), ("shock", "paladin/axgen"), ("four", "weapons/vorpswng"), ("five", "weapons/vorpswng")] { try klang("h2", n, ton(q), schuss: true) }
        for (n, q) in [("boom", "weapons/explode"), ("nuke", "raven/split"), ("plasmahit", "weapons/expsmall"), ("shockhit", "crusader/sunhit"), ("gelhit", "weapons/explode"), ("bladehit", "paladin/axric1"), ("icehit", "crusader/icehit"), ("bonehit", "necro/bonenwal"), ("arrowhit", "assassin/arr2wood"), ("fist", "weapons/gauntht1"), ("vorpal", "weapons/vorpht1"), ("vorpalpower", "weapons/vorppwr"), ("fistwall", "weapons/hitwall"), ("bounce", "assassin/gbounce"), ("bladefly", "paladin/axblade"), ("sunhum", "crusader/sunhum"), ("scarab", "assassin/scarab"),
                       ("tele", "misc/teleprt1"), ("w_pkup", "weapons/weappkup"), ("am_pkup", "weapons/ammopkup"), ("ar_pkup", "items/armrpkup"), ("health", "items/itempkup"), ("bighealth", "items/artpkup"), ("amp", "items/artpkup"), ("gib", "player/megagib"),
                       ("jump", "player/paljmp"), ("land", "player/pallnd"), ("death1", "player/paldie1"), ("death2", "player/paldie2"), ("death3", "player/paldie1"), ("death4", "player/paldie2"), ("pain1", "player/palpain1"), ("pain2", "player/palpain2"), ("pain3", "player/palpain1"), ("pain4", "player/palpain2"), ("behead", "player/paldieh2"), ("gasp", "player/palgasp1"),
                       ("jumpb", "player/assjmp"), ("landb", "player/asslnd"), ("death1b", "player/assdie1"), ("death2b", "player/assdie2"), ("death3b", "player/assdie1"), ("death4b", "player/assdie2"), ("pain1b", "player/asspain1"), ("pain2b", "player/asspain2"), ("pain3b", "player/asspain1"), ("pain4b", "player/asspain2"), ("beheadb", "player/assdieh2"), ("gaspb", "player/assgasp1")] { try klang("h2", n, ton(q)) }
        for (n, q) in [("door", "doors/stonslid"), ("doorend", "doors/doorstop"), ("lift", "plats/medplat1"), ("liftend", "plats/medplat2"), ("button", "buttons/airbut1"), ("pad", "ambience/windpush"), ("quad", "raven/fire1"), ("respawn", "items/itmspawn"), ("splash", "player/swim1"), ("waterin", "raven/inh2o"), ("waterout", "raven/outwater"), ("ampout", "misc/fout")] { try beiwerk("h2", n, ton(q)) }
    }
}
