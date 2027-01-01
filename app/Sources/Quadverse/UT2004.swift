import Foundation
#if canImport(simd)
import simd
#endif

/// Figur, Waffen, Waren, Anzeige und Klänge aus Unreal Tournament 2004. Namen und Bildfolgen kennt cg_era.c.
extension Importer {
    /// Laufen 440 Einheiten je Sekunde, in Quake 3 sind es 317.
    static let mass4: Float = 0.72

    /// Bilder, aus denen die zusammengesetzten Stoffe unten bestehen
    static let bilder4 = [("flamme", "EpicParticles.FlameGradient"), ("streif", "PickupSkins.SuperShieldPan"), ("glas", "CubeMaps.anubisshot1"), ("plasma", "EpicParticles.PlasmFace1"), ("welle", "PickupSkins.Grad_panner2"), ("linien", "PickupSkins.Panskin"), ("dam", "PickupSkins.Dam_Env"),
                          ("geo", "CubeMaps.geothermal00"), ("gel", "UT2004Weapons.PowerGel"), ("link", "UT2004Weapons.LinkPowerGreen"), ("shock", "UT2004Weapons.ShockGlass"), ("goo", "WeaponSkins.BRInnerGoo"), ("bio", "WeaponSkins.BioRifleGlass0")]
    /// UT2004 mischt diese Stoffe aus Spiegelungen, Farben und laufenden Bildern. Hier dieselben Schichten als Shader von Quake 3.
    static let stoffe4: [String: String] = {
        func s(_ bild: String, _ rest: String...) -> String { " {\n  map \(bild.hasPrefix("$") ? bild : "gen/u4/m_\(bild).tga")\n" + rest.map { "  \($0)\n" }.joined() + " }\n" }
        let hell = "rgbGen identityLighting", dazu = "blendFunc add", spiegel = "tcGen environment"
        let kern = s("$whiteimage", "rgbGen const ( 0 0 0.28 )") + s("plasma", dazu, spiegel, hell) + s("welle", dazu, "tcMod scale 2 2", "tcMod scroll -0.7 -0.7", hell)
        let strom = s("link", "tcMod scale 2 2", "tcMod scroll -0.18 -0.08", hell) + s("link", dazu, "tcMod scale 2 2", "tcMod scroll -0.18 0.08", "tcMod rotate 6", hell)
        let schock = s("shock", "rgbGen const ( 0.5 0.35 0.6 )") + s("gel", dazu, "tcMod scroll 0 -1", "tcMod rotate 11", "rgbGen const ( 0.4 0 0.55 )") + s("geo", dazu, spiegel, "rgbGen const ( 0.25 0.25 0.25 )")
        return ["shieldfinal": s("flamme", spiegel, "tcMod rotate 30", hell), "shieldpanfinal": s("streif", dazu, "tcMod scroll -1 0", hell), "finalhealthglass": s("glas", dazu, spiegel, hell), "finalhealthcore": kern,
                "finaldamshader": s("dam", "blendFunc blend", spiegel, hell) + s("linien", dazu, "tcMod scroll 0 0.5", "rgbGen const ( 0.47 0.25 0.46 )"),
                "brpickupc": s("goo", "tcMod scroll 0.3 0", hell), "biorifleglassref": s("bio", "blendFunc blend", "rgbGen lightingDiffuse") + s("geo", dazu, spiegel, "rgbGen const ( 0.4 0.4 0.4 )"),
                "powerpulseshader": strom, "linkprojgreenfb": s("muz_link", dazu, hell), "linkglassshader": s("geo", dazu, spiegel, hell), "shockpowerfinal": schock, "purpleshockfinal": schock]
    }()
    /// Waffe: Bild, Knochen an der Mündung, Größe als Teil des Abstands vom Auge
    static let blitze4: [String: (String, String, Float)] = ["mini": ("mini", "bone flash", 0.34), "flak": ("flak", "bone_flash", 0.48), "eight": ("flak", "bone_flash", 0.37), "bio": ("bio", "bone_flash", 0.34), "sniper": ("sniper", "bone_flash", 0.34), "enforcer": ("mini", "bone_flash b", 0.29), "four": ("mini", "bone_flash b", 0.29), "shock": ("shock", "bone flasha", 0.34), "pulse": ("link", "bone flasha", 0.34)]

    func ut2004(_ u: Unreal) throws {
        func haut(_ n: String) -> String { "gen/u4/" + UTKarte.sauber(n).dropFirst("textures/ut/".count) }
        func netz(_ n: String) throws -> (UPaket, Unreal.Netz) { (try u.paket(String(n.split(separator: ".")[0])), try u.netz(n)) }
        for (n, q) in Self.bilder4 { try schreib("gen/u4/m_\(n).tga", u.bild(q, weich: true).tga(Unreal.palette, mal: 1).0) }
        func baue(_ name: String, _ p: UPaket, _ m: Unreal.Netz, _ punkte: [[V3]], _ dazu: [Modell.Flaeche] = []) throws {
            var haeute: [String: Bild] = [:]
            var fertig = u.modell(m, punkte) { t in
                let art = (t > 0 && t <= p.exporte.count ? p.exporte[t - 1].name : p.voll(t).split(separator: ".").last.map(String.init) ?? "").lowercased()
                if let k = Self.stoffe4[art] { let n = "gen/u4/m_" + art; if erledigt[n] == nil { erledigt[n] = n; shader += "\(n)\n{\n cull disable\n\(k)}\n" }; return n }
                guard let r = u.textur(p, t), let i = r.p.exporte.firstIndex(where: { $0.ort == r.e.ort }) else { return nil }
                let n = haut(r.p.datei.deletingPathExtension().lastPathComponent + "." + r.p.voll(i + 1)); if haeute[n] == nil { haeute[n] = try? u.bild(r.p, i + 1, bis: 1024) }; return haeute[n] == nil ? nil : n
            }
            guard !fertig.flaechen.isEmpty else { throw ImportFehler(text: "Unreal Tournament 2004: model \(name) has no texture.") }
            fertig.flaechen += dazu
            try modell("u4", name, fertig, haeute.sorted { $0.key < $1.key }, glanz: ["v_", "w_", "g_"].contains { name.hasPrefix($0) } ? " {\n  map gen/u4/m_geo.tga\n  blendFunc GL_DST_COLOR GL_ONE\n  tcGen environment\n  rgbGen const ( 0.6 0.6 0.6 )\n }\n" : "")
        }
        func nimm(_ name: String, _ n: String, _ mass: Float) throws { let (p, m) = try netz(n); try baue(name, p, m, [m.punkte(0).map { $0 * mass * Self.mass4 }]) }

        // Himmel über den Maps der anderen Spiele: der See mit den Türmen. Dach und Boden liegen um 90 Grad gedreht.
        for (s, n) in [("rt", "north"), ("ft", "east"), ("lf", "south"), ("bk", "west"), ("up", "roof"), ("dn", "floor")] {
            let b = try u.bild("SkyRenders.halfsky" + n, bis: 1024); var z = b
            if s == "up" { for y in 0..<b.h { for x in 0..<b.w { z.px[y * b.w + x] = b.px[(b.w - 1 - x) * b.w + y] } } }
            if s == "dn" { for y in 0..<b.h { for x in 0..<b.w { z.px[y * b.w + x] = b.px[x * b.w + b.w - 1 - y] } } }
            try schreib("gen/env/u4sky_\(s).tga", z.tga(Unreal.palette, mal: 1).0)
        }

        // Figur: Malcolm. Das Modell ist 92 Einheiten hoch, hier so groß wie sein Treffkasten.
        let fp = try u.paket("HumanMaleA"); guard let fe = fp.export("MercMaleD", "SkeletalMesh") else { throw ImportFehler(text: "Unreal Tournament 2004: Malcolm is missing.") }
        let folgen4 = [("idle_rifle", 7), ("runf", 6), ("runf+rifle_burst", 6), ("rifle_burst", 3), ("jumpf_mid", 1), ("hitf", 1), ("runb", 6), ("runl", 6), ("runr", 6), ("swimf", 6), ("jumpf_land", 1), ("deathb", 13), ("deathf", 12), ("deathl", 13)]
        let (f, hand, _) = try Skelett(fp, fe, u).netz(["runf+rifle_burst"]), mass: Float = 0.62, hoch = V3(0, 0, 4.5), haltung = try u.stellungen(f, folgen4)
        try baue("player", fp, f, haltung.map { f.punkte($0).map { $0 * mass + hoch } })
        // Zweite und dritte Figur: ein Skaarj und Lauren, auf dieselbe Größe gebracht, die Füße auf derselben Höhe
        func z(_ m: Unreal.Netz, _ i: Int) -> (Float, Float) { let h = m.punkte(i).map(\.z); return (h.min()!, h.max()!) }
        let andere = try [("SkaarjAnims", "SkaarjUT2004"), ("HumanFemaleA", "MercFemaleC")].enumerated().map { nr, wer in
            let sp = try u.paket(wer.0); guard let se = sp.export(wer.1, "SkeletalMesh") else { throw ImportFehler(text: "Unreal Tournament 2004: \(wer.1) is missing.") }
            let (s, hand, _) = try Skelett(sp, se, u).netz(["runf+rifle_burst"]), haltung2 = try u.stellungen(s, folgen4)
            let gross1 = z(f, haltung[0]), gross2 = z(s, haltung2[0]), mass2 = mass * (gross1.1 - gross1.0) / (gross2.1 - gross2.0), hoch2 = V3(0, 0, gross1.0 * mass + hoch.z - gross2.0 * mass2)
            try baue("player\(nr + 2)", sp, s, haltung2.map { s.punkte($0).map { $0 * mass2 + hoch2 } }); return (nr + 2, hand, haltung2, mass2, hoch2)
        }

        // Name, Modell vor dem Auge (Größe, Lage, Drehung, Blickwinkel, Folge und Bilder beim Schuss, 20 je Sekunde), Modell in der Hand (Größe, Drehung), am Boden
        typealias Dreh = SIMD3<Int>
        let waffen: [(String, String, Float, V3, Dreh, Float, (String, Int), String, Float, Dreh, String?, Float)] = [
            ("hammer", "Weapons.ShieldGun_1st", 0.4, V3(10, 3.3, -6.7), Dreh(500, 500, 0), 60, ("fire", 10), "Weapons.ShieldGun_3rd", 0.4, Dreh(), nil, 1),
            ("mini", "Weapons.Minigun_1st", 0.4, V3(8, 1, -2), Dreh(0, 500, 0), 60, ("fireloop@bone barrels", 10), "Weapons.Minigun_3rd", 0.4, Dreh(), "WeaponStaticMesh.MinigunPickup", 0.5),
            ("flak", "Weapons.Flak_1st", 1, V3(5, 14, -6), Dreh(0, 500, 200), 60, ("fire", 17), "Weapons.Flak_3rd", 0.4, Dreh(), "WeaponStaticMesh.FlakCannonPickup", 0.55),
            ("pulse", "NewWeapons2004.FatLinkGun", 1, V3(2, 0, -1.5), Dreh(0, 500, 0), 60, ("fire", 8), "NewWeapons2004.NewLinkGun_3rd", 0.4, Dreh(32768, 0, 0), "NewWeaponPickups.LinkPickupSM", 0.65),
            ("eight", "Weapons.RocketLauncher_1st", 1, V3(12, 14, -6), Dreh(0, 500, 1000), 60, ("fire", 13), "Weapons.RocketLauncher_3rd", 0.4, Dreh(), "WeaponStaticMesh.RocketLauncherPickup", 0.45),
            ("bio", "Weapons.BioRifle_1st", 1, V3(19, 9, -6), Dreh(), 60, ("fire", 7), "Weapons.BioRifle_3rd", 0.4, Dreh(), "WeaponStaticMesh.BioRiflePickup", 0.6),
            ("sniper", "Weapons.Sniper_1st", 0.4, V3(8, 6.3, -4), Dreh(), 60, ("fire", 40), "Weapons.Sniper_3rd", 0.4, Dreh(), "WeaponStaticMesh.SniperRiflePickup", 0.45),
            ("war", "Weapons.Redeemer_1st", 1.2, V3(26, 6, -34), Dreh(1000, -400, 0), 60, ("fire", 11), "Weapons.Redeemer_3rd", 0.6, Dreh(0, 49152, 32768), "WeaponStaticMesh.RedeemerPickup", 0.9),
            ("enforcer", "NewWeapons2004.AssaultRifle", 0.8, V3(13, 12, -10), Dreh(400, 0, 0), 70, ("fire", 9), "NewWeapons2004.NewAssaultRifle_3rd", 0.3, Dreh(32768, 0, 0), "NewWeaponPickups.AssaultPickupSM", 0.5),
            ("shock", "NewWeapons2004.ShockRifle", 0.7, V3(11, 11.5, -4), Dreh(-1000, 0, 0), 70, ("fire", 9), "NewWeapons2004.NewShockRifle_3rd", 0.4, Dreh(32768, 0, 0), "NewWeaponPickups.ShockPickupSM", 0.55),
            ("ripper", "SniperAnims.SniperRifle_1st", 0.48, V3(36.9, 10, -14), Dreh(0, 16384, 0), 60, ("fire1", 14), "NewWeapons2004.Sniper3rd", 0.16, Dreh(32768, 0, 0), "NewWeaponStatic.newsniperpickup", 0.21),
            ("four", "NewWeapons2004.AssaultRifle", 0.8, V3(13, 12, -10), Dreh(400, 0, 0), 70, ("fire", 9), "NewWeapons2004.NewAssaultRifle_3rd", 0.3, Dreh(32768, 0, 0), "NewWeaponPickups.AssaultPickupSM", 0.5)] // das zweite in der linken Hand, gespiegelt
        // Bewegungen des zweiten Feuers, wie in Importer.ut
        let zweites: [String: [(String, Int)]] = ["enforcer": [("altfire", 9)], "four": [("altfire", 9)], "flak": [("altfire", 16)], "shock": [("altfire", 15)], "bio": [("altfire", 20)], "pulse": (0..<4).map { _ in ("idle", 1) }, "eight": [("load%bone_barrel", 12)]]
        for (n, vorn, gross, weg, dreh, winkel, schuss, dritte, klein, anbau, boden, bodenMass) in waffen {
            let t = vorn.split(separator: ".").map(String.init), p = try u.paket(t[0]); guard let e = p.export(t[1], "SkeletalMesh") else { throw ImportFehler(text: "Unreal Tournament 2004: \(vorn) is missing.") }
            let (m, _, ort) = try Skelett(p, e, u).netz(["fireloop@bone barrels", "load%bone_barrel"]), d = Pose.dreh(dreh), breit = 1 / tan(winkel * .pi / 360)
            func lage(_ a: V3) -> V3 { let v = d.act(V3(a.x, -a.y, a.z) * gross) + weg * (90 / winkel); return V3(v.x, (n == "four" ? v.y : -v.y) * breit, v.z * breit) * 3 }   // Pawn.CalcDrawOffset; der engere Blickwinkel steckt in der Breite
            // Schuss, Ruhe, Ziehen, Wegstecken, Ruhebewegung: So zählt sie CG_EraViewWeapon ab.
            let bilder = try u.stellungen(m, [schuss, ("idle", 1), (m.folgen["select"] == nil ? "pickup" : "select", 5), ("putdown", 5), ("idle", Self.spiel)])
            func feuer(_ bilder: [Int], _ an: (Int) -> Bool) -> [Modell.Flaeche] {   // nur kurz nach dem Schuss zu sehen, sonst auf einen Punkt geschrumpft
                guard let (art, knochen, r) = Self.blitze4[n] else { return [] }
                let sh = "gen/u4/m_muz_" + art; if erledigt[sh] == nil { erledigt[sh] = sh; shader += "\(sh)\n{\n cull disable\n {\n  map \(sh).tga\n  blendFunc add\n  rgbGen identity\n }\n}\n" }
                var f = Modell.Flaeche(shader: sh, tri: [0, 1, 2, 0, 2, 3], st: [(0, 0), (1, 0), (1, 1), (0, 1)])
                f.bilder = bilder.enumerated().map { i, b in
                    let mitte = lage(ort(knochen, b) ?? V3()); return (0..<4).map { let w = (Float($0) + 0.5) * .pi / 2 + Float(i); return mitte + (an(i) ? V3(0, cos(w), sin(w)) * r * mitte.x : V3()) } }
                return [f]
            }
            try baue("v_" + n, p, m, bilder.map { m.punkte($0).map(lage) }, feuer(bilder) { schuss.0 == "fire" && n != "pulse" ? $0 < 2 : $0 < schuss.1 && $0 % 3 == 0 })
            if let zwei = zweites[n] { let b = try u.stellungen(m, zwei); try baue("v_\(n)a", p, m, b.map { m.punkte($0).map(lage) }, feuer(b) { n == "pulse" || (!["bio", "eight"].contains(n) && $0 < 2) }) }
            let (q, w) = try netz(dritte), r = Pose.dreh(anbau), ruhe = w.punkte(0).map { a in let v = r.act(V3(a.x, -a.y, a.z) * klein); return V3(v.x, -v.y, v.z) }
            try baue("w_" + n, q, w, haltung.map { i in let g = hand(i); return ruhe.map { g($0) * mass + hoch } }); for (z, hand, lagen, _, hoch) in andere { try baue("w\(z)_" + n, q, w, lagen.map { i in let g = hand(i); return ruhe.map { g($0) * mass + hoch } }) }
            if let boden { try nimm("g_" + n, boden, bodenMass) }
        }
        for (n, q, m) in [("medbox", "E_Pickups.MidHealth", 0.3), ("medbox_l", "E_Pickups.MidHealth", 0.4), ("vial", "XPickups_rc.MiniHealthPack", 0.06), ("keg", "E_Pickups.SuperKeg", 0.4), ("shard", "E_Pickups.RegShield", 0.4), ("thigh", "E_Pickups.RegShield", 0.8), ("armor", "E_Pickups.SuperShield", 0.6), ("udamage", "E_Pickups.Udamage", 0.9),
                          ("a_mini", "WeaponStaticMesh.MinigunAmmoPickup", 1), ("a_flak", "WeaponStaticMesh.FlakAmmoPickup", 0.8), ("a_pulse", "WeaponStaticMesh.LinkAmmoPickup", 1), ("a_rocket", "WeaponStaticMesh.RocketAmmoPickup", 0.7), ("a_bio", "WeaponStaticMesh.BioAmmoPickup", 1), ("a_sniper", "WeaponStaticMesh.SniperAmmoPickup", 1), ("a_shock", "WeaponStaticMesh.ShockAmmoPickup", 0.8), ("a_war", "WeaponStaticMesh.RedeemerPickup", 0.9),
                          ("rocket", "WeaponStaticMesh.RocketProj", 1), ("warhead", "WeaponStaticMesh.RedeemerMissile", 0.5), ("chunk", "WeaponStaticMesh.FlakChunk", 14), ("link", "WeaponStaticMesh.LinkProjectile", 1.8), ("disc", "WeaponStaticMesh.NEWTranslocatorPUCK", 0.35), ("gib1", "Humangibs.head", 1), ("gib2", "Humangibs.forearm", 1), ("gib3", "Humangibs.calf", 1), ("gib4", "Humangibs.torso", 1)] as [(String, String, Float)] { try nimm(n, q, m) }
        try modell("u4", "gel", Self.kugel(7, haut("XEffectMat.goop.goop_green_a")), [(haut("XEffectMat.goop.goop_green_a"), u.bild("XEffectMat.goop.goop_green_a", bis: 128))])

        // Mündungsfeuer: der passende Ausschnitt aus den Bildtafeln
        for (n, q, x, y, w, h) in [("flak", "XGameShaders.flak_flash", 128, 0, 128, 256), ("bio", "XGameShaders.bio_flash", 128, 0, 128, 256), ("mini", "XGameShaders.minigunflash", 0, 0, 256, 128), ("shock", "XGameShaders.shock_muzflash_1st", 0, 128, 128, 64), ("link", "XEffectMat.link_muz_green", 0, 0, 256, 256), ("sniper", "XEffectMat.shock_flare_b", 0, 0, 0, 0)] {
            let b = try u.bild(q); try schreib("gen/u4/m_muz_\(n).tga", Self.teil(b, x, y, w == 0 ? b.w : w, h == 0 ? b.h : h, auf: 128).tga(Unreal.palette, mal: 1).0) }

        // Anzeige mit Deckkraft, leuchtende Bilder werden addiert
        for (n, q) in [("hud", "HudContent.Generic.HUD"), ("cross", "Crosshairs.HUD.Crosshair_Cross1")] { try bild("u4", n, u.bild(q, bis: 512, weich: true), welt: false) }
        try bild("u4", "face", Self.teil(u.bild("PlayerPictures.cMercMaleAD", bis: 512, weich: true), 28, 10, 200, 200, auf: 64), welt: false)
        let kopf = try u.bild("UT2004PlayerSkins.skaarj_portrait", bis: 512, weich: true); try bild("u4", "face2", Self.teil(kopf, 28, 10, 200, 200, auf: 64), welt: false)
        try bild("u4", "face3", Self.teil(u.bild("PlayerPictures.cMercFemaleBC", bis: 512, weich: true), 28, 10, 200, 200, auf: 64), welt: false)
        let zack = try u.bild("XEffects.LightningBoltT", bis: 256)   // unten im Bild liegt ein Leuchtfleck, der nicht zum Strahl gehört
        try bild("u4", "ublitz0", Self.teil(zack, 0, 0, zack.w, zack.h / 2, auf: 256), welt: true)   // leuchtet, siehe Bolt in cg_era.c
        for (n, q) in [("bullet", "XEffects.bulletpock"), ("burn", "XEffects.rocketblastmark"), ("blood", "XEffects.BloodSplat1")] { let b = try u.bild(q, weich: true); try marke("u4", n, n == "bullet" ? b : b.abdruck) }
        for (c, b) in try u.schrift("2K4Fonts.Verdana34") { try bild("u4", "f\(c)", b, welt: false) }
        for (n, q, spalten, folge, gross) in [("uboomA", "ExplosionTex.Framed.exp7_frames", 4, [0, 1, 2, 3, 4, 5, 6, 7], 128), ("uboomB", "ExplosionTex.Framed.exp2_frames", 4, [2, 3, 4, 5, 6, 7, 9, 11], 128), ("unukex", "ExplosionTex.Framed.we1_frames", 4, [1, 2, 3, 4, 5, 6, 7, 8], 512)] {
            let b = try u.bild(q, bis: 512, weich: true), w = b.w / spalten, h = b.h / 4
            for (i, k) in folge.enumerated() { try bild("u4", "\(n)\(i)", Self.teil(b, k / 4 * w, k % 4 * h, w, h, auf: 128), welt: true, mass: (Float(gross) / 128, Float(gross) / 128)) }
        }
        let strahl = try u.bild("XEffectMat.Link.link_muz_green", bis: 256), ring = try u.bild("XEffectMat.Link.Link_projectile_splash", bis: 256, weich: true), blitz = try u.bild("XEffectMat.Shock.shock_flare_a", bis: 256)
        try bild("u4", "uplasm0", Self.teil(strahl, 0, 0, strahl.w, strahl.h, auf: 48), welt: true)
        for i in 0..<4 {   // die Ringe blenden aus, sonst steht am Rand der Tafel eine Kante im Raum
            var b = Self.teil(ring, i % 2 * ring.w / 2, i / 2 * ring.h / 2, ring.w / 2, ring.h / 2, auf: 48)
            for k in b.deck.indices { let r = simd_length(SIMD2(Float(k % 48) - 23.5, Float(k / 48) - 23.5)) / 24; b.deck[k] = UInt8(Float(b.deck[k]) * max(0, min(1, (1 - r) * 4)) * (1 - Float(i) / 5)) }
            try bild("u4", "uplasm\(i + 1)", b, welt: true)
        }
        // Zielfernrohre: das der Lightning Gun füllt den Bildschirm, das des alten Gewehrs liegt im Spiel viermal gespiegelt
        try bild("u4", "scope", u.bild("XGameShaders.ZoomFB", bis: 512, weich: true), welt: false)
        shader += "gen/u4/pic/zoom\n{\n nopicmip\n {\n  clampmap gen/u4/pic/scope.tga\n  blendFunc GL_DST_COLOR GL_SRC_COLOR\n }\n}\n"   // Grau lässt das Bild, wie es ist
        try bild("u4", "scope2", u.bild("newsniperrifle.COGAssaultZoomedCrosshair", bis: 512, weich: true), welt: false)
        try bild("u4", "link", u.bild("XEffectMat.Link.link_beam_green", bis: 256), welt: true)
        for i in 0..<12 { try bild("u4", "ushock\(i)", Self.teil(blitz, 0, 0, blitz.w, blitz.h, auf: 96, hell: 1 - Float(i) / 12), welt: true) }

        for (n, q) in [("hammer", "BShieldGunFire"), ("mini", "NewWeaponSounds.NewMinigunFire"), ("flak", "BFlakCannonFire"), ("pulse", "BPulseRifleFire"), ("eight", "BRocketLauncherFire"), ("bio", "BBioRifleFire"), ("sniper", "BLightningGunFire"), ("war", "redeemer_shoot"), ("enforcer", "BAssaultRifleFire"), ("shock", "BShockRifleFire"),
                       ("minialt", "minialtfireb"), ("flakalt", "BFlakCannonAltFire"), ("pulsealt", "BLinkGunBeam1"), ("enforceralt", "NewWeaponSounds.NewGrenadeShoot"), ("shockalt", "BShockRifleAltFire"), ("ripper", "NewWeaponSounds.NewSniperShot")] { try klang("u4", n, u.klang(q.contains(".") ? q : "WeaponSounds." + q), schuss: true) }
        for (n, q) in [("boom", "WeaponSounds.BExplosion3"), ("nuke", "WeaponSounds.redeemer_explosionsound"), ("plasmahit", "WeaponSounds.BBioRifleGoo2"), ("shockhit", "WeaponSounds.ShockRifleExplosion"), ("gelhit", "WeaponSounds.BBioRifleGoo1"), ("bladehit", "WeaponSounds.BGrenfloor1"), ("tele", "WeaponSounds.item_respawn"),
                       ("w_pkup", "PickupSounds.FlakCannonPickup"), ("am_pkup", "PickupSounds.FlakAmmoPickup"), ("ar_pkup", "PickupSounds.ShieldPack"), ("health", "PickupSounds.HealthPack"), ("bighealth", "PickupSounds.LargeHealthPickup"), ("amp", "PickupSounds.UDamagePickup"),
                       ("gib", "PlayerSounds.NewGib1"), ("jump", "PlayerSounds.MaleJump1"), ("land", "PlayerSounds.BFootstepMetal1"), ("death1", "NewDeath.mm_death04"), ("death2", "NewDeath.mm_death05"), ("death3", "NewDeath.mm_death09"), ("death4", "NewDeath.mm_death10"), ("pain1", "NewDeath.mm_hit01"), ("pain2", "NewDeath.mm_hit03"), ("pain3", "NewDeath.mm_hit04"), ("pain4", "NewDeath.mm_hit05"),
                       ("death1b", "NewDeath.mn_death01"), ("death2b", "NewDeath.mn_death02"), ("death3b", "NewDeath.mn_death03"), ("death4b", "NewDeath.mn_death04"), ("pain1b", "NewDeath.mn_hit02"), ("pain2b", "NewDeath.mn_hit03"), ("pain3b", "NewDeath.mn_hit04"), ("pain4b", "NewDeath.mn_hit05"), ("jumpb", "PlayerSounds.MaleJump1"), ("landb", "PlayerSounds.BFootstepMetal1"), ("rocketfly", "WeaponSounds.RocketLauncherProjectile"), ("death1c", "NewDeath.fm_death01"), ("death2c", "NewDeath.fm_death03"), ("death3c", "NewDeath.fm_death04"), ("death4c", "NewDeath.fm_death05"), ("pain1c", "NewDeath.fm_hit02"), ("pain2c", "NewDeath.fm_hit03"), ("pain3c", "NewDeath.fm_hit05"), ("pain4c", "NewDeath.fm_hit06"), ("jumpc", "PlayerSounds.FemaleJump1"), ("landc", "PlayerSounds.BFootstepMetal1")] { try klang("u4", n, u.klang(q)) }
        let laden = try u.klang("WeaponSounds.biorifle_charge"); try beiwerk("u4", "gload", (Array(laden.0.prefix(laden.1 * 8 / 5)), laden.1))   // so lange lädt man
        for (n, q) in [("door", "CustomMovers.Mover_14a_Start"), ("doorend", "CustomMovers.Mover_14c_End"), ("button", "IndoorAmbience.clank1"), ("minidown", "WeaponSounds.miniempty"), ("rload", "WeaponSounds.BRocketLauncherLoad"), ("rturn", "WeaponSounds.RocketLauncherPlunger"), ("zoomin", "WeaponSounds.BZoomIn1"), ("zoomout", "WeaponSounds.BZoomOut1"), ("nukefly", "WeaponSounds.redeemer_flight"), ("pad", "GameSounds.ComboActivated"), ("quad", "GameSounds.UDamageFire"), ("splash", "PlayerSounds.FootstepWater1"), ("waterin", "GeneralImpacts.ImpactSplash1"), ("waterout", "GeneralImpacts.WaterExit"),
                       ("three", "announcermale2k4.three"), ("two", "announcermale2k4.two"), ("one", "announcermale2k4.one"), ("play", "announcermale2k4.Play"), ("prepare", "AnnouncerClassic.prepare"), ("lead", "AnnouncerClassic.takenlead"), ("lost", "AnnouncerClassic.lostlead"),
                       ("min1", "announcermale2k4.1_minute_remains"), ("min5", "announcermale2k4.5_minute_warning"), ("overtime", "announcermale2k4.sudden_death"), ("denied", "announcermale2k4.Denied"), ("first", "announcermale2k4.first_blood"),
                       ("multi1", "announcermale2k4.Double_Kill"), ("multi2", "announcermale2k4.MultiKill"), ("multi3", "announcermale2k4.MegaKill"), ("multi4", "announcermale2k4.UltraKill"), ("multi5", "announcermale2k4.MonsterKill_F"), ("multi6", "announcermale2k4.LudicrousKill_F"), ("multi7", "announcermale2k4.HolyShit_F"),
                       ("spree1", "announcermale2k4.Killing_Spree"), ("spree2", "announcermale2k4.Rampage"), ("spree3", "announcermale2k4.Dominating"), ("spree4", "announcermale2k4.Unstoppable"), ("spree5", "announcermale2k4.GodLike"), ("spree6", "announcermale2k4.WhickedSick")]
            + (1...4).flatMap({ [("step\($0)", "PlayerSounds.BFootstepRock\($0)"), ("metal\($0)", "PlayerSounds.BFootstepMetal\($0)")] }) { try beiwerk("u4", n, u.klang(q)) }
    }

    /// Ausschnitt, auf eine quadratische Größe gebracht
    static func teil(_ b: Bild, _ x: Int, _ y: Int, _ w: Int, _ h: Int, auf g: Int, hell: Float = 1) -> Bild {
        var z = Bild(g, g); if !b.deck.isEmpty { z.deck = Bytes(repeating: 0, count: g * g) }
        for i in 0..<g * g { let k = min(b.px.count - 1, (y + i / g * h / g) * b.w + x + i % g * w / g); z.px[i] = b.px[k]; if !b.deck.isEmpty { z.deck[i] = b.deck[k] }
            if hell < 1, b.px[k] >= 0 { let c = Int(b.px[k]) * 3; z.px[i] = Unreal.farbe(Int(Float(Unreal.palette[c]) * hell), Int(Float(Unreal.palette[c + 1]) * hell), Int(Float(Unreal.palette[c + 2]) * hell)) } }
        return z
    }
    /// Klumpen der Bio-Rifle: Das Original rechnet ihn im Spiel aus, hier genügt eine Kugel.
    static func kugel(_ r: Float, _ shader: String) -> Modell {
        var f = Modell.Flaeche(shader: shader), p: [V3] = []; let n = 10, m = 6
        for i in 0...m { for j in 0...n { let a = Float(i) / Float(m) * .pi, b = Float(j) / Float(n) * 2 * .pi; p.append(V3(sin(a) * cos(b), sin(a) * sin(b), cos(a)) * r); f.st.append((Float(j) / Float(n), Float(i) / Float(m))) } }
        for i in 0..<m { for j in 0..<n { let k = i * (n + 1) + j; f.tri += [k, k + n + 1, k + 1, k + 1, k + n + 1, k + n + 2] } }
        f.bilder = [p]; return Modell(flaechen: [f])
    }
}
