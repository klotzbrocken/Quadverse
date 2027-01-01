import Foundation
#if canImport(simd)
import simd
#endif

/// Das erste Unreal von 1998. Dieselbe Technik wie Unreal Tournament, aber eigene Waffen, Figuren und Klänge.
extension Importer {
    func unreal98(_ u: Unreal) throws {
        let e = "u1"
        func haut(_ n: String) -> String { "gen/u1/" + UTKarte.sauber(n, e).dropFirst("textures/u1/".count) }
        // Flächen mit gerechnetem Feuer (Mündung, Glut im Lauf) leuchten nur, sie bekommen ein stehendes Bild
        for (n, q) in [("glut", "UnrealShare.MainEffect.e1_a02"), ("glutblau", "UnrealShare.DispExpl.dseb_A02")] {
            let sh = "gen/u1/" + n; try schreib(sh + ".tga", u.bild(q).tga(Unreal.palette, mal: 1).0); shader += "\(sh)\n{\n cull disable\n {\n  map \(sh).tga\n  blendFunc add\n  rgbGen identity\n }\n}\n"
        }
        /// Ein Modell mit den Texturen aus der Datei. `ersatz` gilt für Flächen, denen erst das Spiel eine Textur gibt.
        func nimm(_ name: String, _ netz: String, ersatz: String? = nil, _ punkte: (Unreal.Netz) throws -> [[V3]]) throws {
            let m = try u.netz(netz); var haeute: [(String, Bild)] = []
            var fertig = u.modell(m, try punkte(m)) { t in
                let q = m.texturen.indices.contains(t) ? m.texturen[t] : "", n = q.isEmpty ? ersatz ?? "" : q
                if n.contains("FireEffect") || n.contains("SmokeEffect") { return name.hasPrefix("v_") ? "gen/u1/" + (netz.contains("DPistol") || netz.contains("ASMD") ? "glutblau" : "glut") : nil }
                guard let b = try? u.bild(n) else { return nil }; haeute.append((haut(n), b)); return haut(n)
            }
            guard !fertig.flaechen.isEmpty else { throw ImportFehler(text: "Unreal: model \(netz) has no texture.") }
            if ["gib", "shell", "chunk", "head"].contains(where: name.hasPrefix) { fertig.zentriere() }
            try modell(e, name, fertig, haeute)
        }
        func ding(_ name: String, _ netz: String, _ mass: Float, ersatz: String? = nil) throws { try nimm(name, netz, ersatz: ersatz) { m in [m.punkte(0).map { $0 * mass }] } }

        // Figuren: Dante, Gina und ein Skaarj Trooper, alle so groß wie ihr Treffkasten. Bilder wie bei Unreal Tournament
        let mensch = Self.figur.map { ["backrun": "-runlg", "strafel": "runlg", "strafer": "runlg"][$0.0] ?? $0.0 }   // seitwärts lief man im Original wie vorwärts
        let skaarj = ["breath", "jog", "jogfire", "firing", "inair", "guthit", "-jog", "straferight", "strafeleft", "swim", "landed", "death", "death2", "death3"]
        let figuren = try [("", "UnrealShare.Male3", "UnrealShare.Skins.Dante", mensch), ("2", "UnrealShare.Female1", "UnrealShare.Skins.Gina", mensch.map { $0 == "dead1" ? "dead4" : $0 }), ("3", "UnrealI.sktrooper", "UnrealI.Skins.sktrooper1", skaarj)].map { z, netz, anzug, folgen in
            let f = try u.netz(netz), lage = try u.stellungen(f, Array(zip(folgen, Self.figur.map(\.1)))).map(f.punkte), hoehen = lage[0].map(\.z), g = 56.5 / (hoehen.max()! - hoehen.min()!), hoch = V3(0, 0, -24 - hoehen.min()! * g)
            // Der Schild des Skaarj ist gerechnet und bleibt weg
            try modell(e, "player" + z, u.modell(f, lage.map { $0.map { $0 * g + hoch } }) { f.texturen.indices.contains($0) && f.texturen[$0].contains("STShield") ? nil : haut(anzug) }, [(haut(anzug), u.bild(anzug))])
            guard let h = f.hand else { throw ImportFehler(text: "Unreal: the player model is damaged.") }
            return (z, lage, h, g, hoch)
        }
        // Keine Bilder für die Anzeige im Original, darum die Köpfe selbst. Sie fliegen auch beim Zerplatzen
        for (z, n) in [("", "Male1Head"), ("2", "FemHead1"), ("3", "SkaarjHead")] { try nimm("head" + z, "UnrealShare." + n) { m in let p = m.punkte(0), h = p.map(\.z), g = 10 / (h.max()! - h.min()!); return [p.map { $0 * g }] } }

        // Name, vor dem Auge (Netz, Größe, Lage, Schuss, Ruhe, Ziehen), in der Hand, am Boden. Schuss, 1 Ruhe, 5 Ziehen, 5 Wegstecken, 20 je Sekunde, dahinter die Ruhebewegung: So zählt sie cg_era.c ab
        let waffen: [(String, String, Float, V3, [(String, Int)], String, String, String, String?)] = [
            ("hammer", "UnrealShare.DPistol", 1, V3(3.8, -2, -2), [("shoot1", 6)], "idle1", "select1", "UnrealShare.DPistol3rd", nil),
            ("mini", "UnrealI.minigunM", 1, V3(5.6, -1.5, -1.8), [("shoot1", 10)], "still", "select", "UnrealI.SMini3", "UnrealI.minipick"),
            ("flak", "UnrealI.Flak", 1.2, V3(2.1, -1.5, -1.25), [("fire", 7), ("loading", 10)], "sway", "select", "UnrealI.Flak3rd", "UnrealI.FlakPick"),
            ("bio", "UnrealI.BRifle", 1, V3(2, -0.7, -1.15), [("fire", 8)], "still", "select", "UnrealI.BRifle3", "UnrealI.BRiflePick"),
            ("eight", "UnrealShare.EightB", 1, V3(1.9, 0, -1.89), [("fire", 6), ("loading", 10)], "idle", "select", "UnrealShare.8Ball3rd", "UnrealShare.EightPick"),
            ("sniper", "UnrealI.RifleM", 1, V3(3.2, -1.2, -1.7), [("fire", 10)], "still", "select", "UnrealI.Rifle3rd", "UnrealI.RiPick"),
            ("pulse", "UnrealShare.StingerM", 1.7, V3(4.2, -3, -4), [("fireone", 4)], "still", "select", "UnrealShare.Stinger3rd", "UnrealShare.StingerPickup"),
            ("ripper", "UnrealI.Razor", 1, V3(2, 0, -0.9), [("fire", 10)], "idle", "select", "UnrealI.Razor3rd", "UnrealI.RazPick"),
            ("enforcer", "UnrealShare.AutoMagR", 1, V3(4.8, -1.7, -2.7), [("shoot", 6)], "sway1", "select", "UnrealShare.auto3rd", "UnrealShare.AutoMagPickup"),
            ("shock", "UnrealShare.ASMDM", 1, V3(3.5, -1.8, -2), [("fire1", 9)], "sway", "select", "UnrealShare.ASMD3", "UnrealShare.ASMDPick")]
        let zweites: [String: [(String, Int)]] = ["enforcer": [("t1", 3), ("shot2a", 4), ("t2", 3)], "pulse": [("firethree", 7)], "flak": [("altfire", 5), ("loading", 10)], "shock": [("fire2", 10)], "bio": [("charging", 20)], "ripper": [("altfire1", 6), ("altfire2", 4), ("altfire3", 4)],
            "eight": (1...6).map { _ in ("loading", 8) }, "hammer": [("idle1", 4)] + (1...4).map { ("powerup\($0)", 4) }]   // wie in Importer.ut
        for (n, netz, gross, weg, schuss, ruhe, zieh, hand, boden) in waffen {
            try nimm("v_" + n, netz) { m in try (u.stellungen(m, schuss + [(ruhe, 1), (zieh, 5), (zieh.hasSuffix("1") ? "down1" : "down", 5)]).map(m.punkte) + (ruhe == "still" ? [] : u.ruhe(m, ruhe))).map { $0.map { $0 * 8 * gross + weg * 8 } } }
            if let zwei = zweites[n] { try nimm("v_\(n)a", netz) { m in try u.stellungen(m, zwei).map(m.punkte).map { $0.map { $0 * 8 * gross + weg * 8 } } } }
            for (z, lage, h, g, hoch) in figuren { try nimm("w\(z)_" + n, hand) { m in let p = m.punkte(0); return lage.map { let f = Unreal.hand($0, h); return p.map { f($0) * g + hoch } } } }
            if let boden { try ding("g_" + n, boden, UTKarte.mass) }
        }
        for (n, q, m) in [("vial", "NaliFruitMesh", 0.8), ("medbox", "HealthM", 0.8), ("medbox_l", "HealthM", 1.1), ("keg", "SuperHealthMesh", 0.8), ("armor", "ArmorM", 0.8), ("belt", "ShieldBeltMesh", 0.8), ("udamage", "AmplifierM", 0.8), ("a_mini", "ShellBoxMesh", 0.8), ("a_clip", "ClipM", 0.8), ("a_rocket", "RocketCanMesh", 0.8), ("a_pulse", "TarydiumPickup", 0.8), ("a_shock", "AsmdAmmoM", 0.8),
                          ("rocket", "RocketM", 0.04), ("grenade", "GrenadeM", 0.02), ("gel", "BioRGel", 1), ("star", "TarydiumProjectile", 0.5), ("gib2", "Arm1M", 0.8), ("gib3", "ThighM", 0.8), ("gib4", "Body1", 0.6), ("shell", "Shell", 0.6)] as [(String, String, Float)] { try ding(n, "UnrealShare." + q, m) }
        for (n, q, m) in [("shard", "KevSuit", 0.4), ("thigh", "KevSuit", 0.8)] as [(String, String, Float)] { try ding(n, "UnrealShare." + q, m) }
        for (n, q, m) in [("a_flak", "flakboxMesh", 0.8), ("a_bio", "sludgemesh", 0.8), ("a_ripper", "RazorAmmoMesh", 0.8), ("a_sniper", "RifleBullets", 0.8), ("chunk", "Chnk1", 0.5), ("flakshell", "FlakSh", 0.5), ("blade", "razorb", 0.5)] as [(String, String, Float)] { try ding(n, "UnrealI." + q, m) }

        // Bilder: Schwarz ist durchsichtig
        func pic(_ n: String, _ q: String, _ gross: Int? = nil) throws { let b = try u.bild(q); let g = gross.map { Float($0) / Float(b.w) } ?? 1; try bild(e, n, b, welt: gross != nil, mass: (g, g)) }
        for (n, q) in [("health", "Health"), ("armor", "Armor"), ("belt", "ShieldBelt"), ("amp", "Amp"), ("m_hammer", "Dispersion"), ("m_mini", "ShellAmmo"), ("m_pulse", "StingerAmmo"), ("m_shock", "ASMD"), ("m_eight", "RocketAmmo")] { try pic(n, "UnrealShare.Icons.I_" + q) }
        for (n, q) in [("m_flak", "FlakAmmo"), ("m_ripper", "RazorAmmo"), ("m_bio", "SludgeAmmo"), ("m_sniper", "RIFLEAmmo")] { try pic(n, "UnrealI.Icons.I_" + q) }
        try pic("skull", "UnrealShare.Icons.IconSkull"); try pic("cross", "UnrealShare.Icons.Crosshair2")
        for (n, q) in [("bullet", "pock0_t"), ("burn", "RocketBlast"), ("shock", "shockmark"), ("blood", "BloodSplat1")] { try marke(e, n, u.bild("UnrealShare." + q).abdruck) }
        for (c, b) in try u.schrift("Engine.LargeFont") { try bild(e, "f\(c)", b, welt: false) }
        for (n, q, zahl, gross) in [("uboomA", "MainEffect.e1_a%02d", 8, 128), ("uboomB", "MainEffect.e5_a%02d", 8, 128), ("uplasm", "DispExpl.dseb_A%02d", 10, 48), ("ushock", "DispExpl.dseb_A%02d", 10, 96), ("udisp", "DispExpl.dseY_A%02d", 10, 28)] { for i in 0..<zahl { try pic("\(n)\(i)", String(format: "UnrealShare." + q, i), gross) } }

        for (n, q) in [("hammer", "UnrealShare.DispShot"), ("mini", "UnrealI.RegF1"), ("flak", "UnrealShare.shot1"), ("pulse", "UnrealShare.StingerFire"), ("eight", "UnrealShare.Ignite"), ("bio", "UnrealI.GelShot"), ("sniper", "UnrealI.RifleShot"), ("ripper", "UnrealI.StartBlade"), ("enforcer", "UnrealShare.shot"), ("shock", "UnrealShare.TazerFire"),
                       ("hammeralt", "UnrealShare.PowerUp3"), ("minialt", "UnrealI.AltF1"), ("flakalt", "UnrealShare.Explode1"), ("pulsealt", "UnrealShare.StingerAltFire"), ("eightalt", "UnrealShare.EightAltFire"), ("ripperalt", "UnrealI.StartBlade"), ("shockalt", "UnrealShare.TazerAltFire")] { try klang(e, n, u.klang(q), schuss: true) }
        for (n, q) in [("boom", "UnrealShare.Expl04"), ("plasmahit", "UnrealShare.DispEX1"), ("shockhit", "UnrealShare.Expla02"), ("gelhit", "UnrealShare.GelHit"), ("bladehit", "UnrealShare.BladeHit"), ("w_pkup", "UnrealShare.WeaponPickup"), ("am_pkup", "UnrealShare.AmmoSnd"), ("ar_pkup", "UnrealShare.ArmorSnd"), ("health", "UnrealShare.Health2"), ("bighealth", "UnrealShare.HEALTH1"), ("amp", "UnrealShare.AmpAct"), ("tele", "UnrealShare.Teleport1"), ("gib", "UnrealShare.Gib1"),
                       ("jump", "UnrealShare.MJump1"), ("land", "UnrealShare.lland01"), ("death1", "UnrealShare.MDeath1"), ("death2", "UnrealShare.MDeath3"), ("death3", "UnrealShare.MDeath4"), ("death4", "UnrealShare.MDeath1"), ("pain1", "UnrealShare.MInjur1"), ("pain2", "UnrealShare.MInjur2"), ("pain3", "UnrealShare.MInjur3"), ("pain4", "UnrealShare.MInjur4"),
                       ("jumpb", "UnrealShare.jump1fem"), ("landb", "UnrealShare.lland1fem"), ("death1b", "UnrealShare.death1dfem"), ("death2b", "UnrealShare.death2afem"), ("death3b", "UnrealShare.death3cfem"), ("death4b", "UnrealShare.death4cfem"), ("pain1b", "UnrealShare.linjur1fem"), ("pain2b", "UnrealShare.linjur2fem"), ("pain3b", "UnrealShare.linjur3fem"), ("pain4b", "UnrealShare.hinjur4fem"),
                       ("jumpc", "UnrealI.SKPJump1"), ("landc", "UnrealI.Land1SK"), ("death1c", "UnrealI.SKPDeath1"), ("death2c", "UnrealI.SKPDeath2"), ("death3c", "UnrealI.SKPDeath3"), ("death4c", "UnrealI.SKPDeath1"), ("pain1c", "UnrealI.SKPInjur1"), ("pain2c", "UnrealI.SKPInjur2"), ("pain3c", "UnrealI.SKPInjur3"), ("pain4c", "UnrealI.SKPInjur4")] { try klang(e, n, u.klang(q)) }
        for (n, q) in [("rocketfly", "UnrealShare.BRocket"), ("bladefly", "UnrealI.RazorHum"), ("dispfly", "UnrealShare.DispFly"), ("minidown", "UnrealI.WindD2"), ("pulsedown", "UnrealShare.EndFire"), ("starhit", "UnrealShare.Ricochet"), ("rload", "UnrealShare.Loading"), ("rturn", "UnrealShare.BarrelMove"), ("gload", "UnrealI.GelLoad"), ("bounce", "UnrealShare.GrenadeFloor"), ("shell", "UnrealShare.Shell2"), ("door", "DoorsAnc.sdoorS4"), ("doorend", "DoorsAnc.sdoorE1"), ("lift", "DoorsMod.mlift6start"), ("liftend", "DoorsMod.mlift6end"), ("button", "Activates.start11"), ("pad", "UnrealI.BootJmp"), ("respawn", "UnrealShare.RespawnSound"), ("quad", "UnrealShare.AmpAct"), ("ampout", "UnrealShare.Sbelthe2"),
                       ("step1", "UnrealShare.stwalk1"), ("step2", "UnrealShare.stwalk2"), ("step3", "UnrealShare.stwalk3"), ("step4", "UnrealShare.stwalk1"), ("metal1", "UnrealI.metwalk1"), ("metal2", "UnrealI.metwalk2"), ("metal3", "UnrealI.metwalk3"), ("metal4", "UnrealI.metwalk1"),
                       ("splash", "UnrealShare.LSplash"), ("waterin", "UnrealShare.DSplash"), ("waterout", "UnrealShare.WtrExit1"), ("gasp", "UnrealShare.MGasp1"), ("gaspb", "UnrealShare.lgasp1fem"), ("gaspc", "UnrealI.SKPGasp1")] { try beiwerk(e, n, u.klang(q)) }
    }
}
