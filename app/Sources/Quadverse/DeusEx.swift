import Foundation
#if canImport(simd)
import simd
#endif

/// Deus Ex aus dem Jahr 2000. Dieselbe Technik wie Unreal, die Dateien heißen wie bei UT2004.
extension Importer {
    private func dxBild(_ n: String, maske: Bool = false) throws -> Bild { guard let u = dx1 else { throw ImportFehler(text: "Deus Ex is not set up.") }; return try u.bild(n, maske: maske) }
    /// Gerechnetes Feuer hat kein Bild in der Datei, nur seine Farben. Die mittlere Farbe daraus färbt einen ruhenden Schein.
    private func dxSchein(_ feuer: String, _ form: String = "Effects.Corona.Corona_D") throws -> Bild {
        let c = Int(try dxBild(feuer).px.first ?? 0), f = V3(Float(c >> 10), Float(c >> 5 & 31), Float(c & 31)), hell = max(1, f.max())
        var b = try dxBild(form); b.px = b.px.map { p in let l = Float(max(0, Int(p) >> 5 & 31)) * 8; return Unreal.farbe(Int(min(255, l * f.x / hell)), Int(min(255, l * f.y / hell)), Int(min(255, l * f.z / hell))) }; return b
    }
    /// Haut mit der Zeichenart des Originals: durchscheinend, vervielfachend, mit Löchern, spiegelnd oder selbst leuchtend
    private func dxStoff(_ n: String, _ art: Int) throws -> String {
        let (add, mal, loch, spiegel, hell) = (art & 4 != 0, art & 0x40 != 0, art & 2 != 0, art & 0x10 != 0, art & 0x400000 != 0)
        let sh = "gen/dx/" + UTKarte.sauber(n, "dx").dropFirst("textures/dx/".count) + (add ? "_a" : mal ? "_d" : spiegel ? "_e" : loch ? "_m" : hell ? "_l" : ""); if erledigt[sh] != nil { return sh }
        erledigt[sh] = sh
        let feuer = n.hasPrefix("Effects.") && ["Fire.", "Electricity.", "liquid."].contains { n.contains($0) } && !n.contains("WavyBlade")
        let b = try feuer ? dxSchein(n) : dxBild(n, maske: loch)
        try schreib(sh + ".tga", b.tga(Unreal.palette, mal: 1, faktor: add || mal || hell ? 1 : 1.5).0)
        shader += "\(sh)\n{\n cull disable\n {\n  map \(sh).tga\n" + (add ? "  blendFunc add\n  rgbGen identity\n" : mal ? "  blendFunc GL_DST_COLOR GL_SRC_COLOR\n  rgbGen identity\n" : "  rgbGen \(hell ? "identity" : "lightingDiffuse")\n" + (loch ? "  alphaFunc GE128\n  depthWrite\n" : "") + (spiegel ? "  tcGen environment\n" : "")) + " }\n}\n"
        return sh
    }
    /// Das Modell mit den Texturen aus der Datei oder mit `anzug`. Flächen mit einer Maske als Textur sind im Original unsichtbar.
    func dxModell(_ name: String, _ m: Unreal.Netz, _ lagen: [[V3]], anzug: [String]? = nil) throws {
        guard let u = dx1 else { return }; var stoffe: [Int: String] = [:]
        for t in Set(m.stoffe) {
            let n = (anzug ?? m.texturen).indices.contains(t) ? (anzug ?? m.texturen)[t] : ""; if n.isEmpty || ["BlackMaskTex", "PinkMaskTex", "GrayMaskTex"].contains(where: n.hasSuffix) { continue }
            stoffe[t] = try dxStoff(n, m.stoffe.indices.filter { m.stoffe[$0] == t }.reduce(0) { $0 | m.flaggen[$1] })
        }
        var fertig = u.modell(m, lagen) { stoffe[$0] }
        guard !fertig.flaechen.isEmpty else { throw ImportFehler(text: "Deus Ex: model \(name) has no texture.") }
        if ["gib", "shell"].contains(where: name.hasPrefix) { fertig.zentriere() }
        try modell("dx", name, fertig, [])
    }
    /// Das Bild, das im Original beim Start erschien. Es liegt als BMP mit 256 Farben neben dem Spiel
    func dxTitel() throws -> Bild {
        let d = try Bytes(Data(contentsOf: URL(filePath: daten.deusex).appending(path: "Help/Logo.bmp"))), w = d.i32(18), h = d.i32(22), von = d.i32(10), z = (w + 3) & ~3
        guard (1...2048).contains(w), (1...2048).contains(h), d.count >= 1078, d[28] == 8, von >= 0, von + z * h <= d.count else { throw ImportFehler(text: "Deus Ex: Help/Logo.bmp is damaged.") }
        var b = Bild(w, h); for i in b.px.indices { let o = 54 + 4 * Int(d[von + (h - 1 - i / w) * z + i % w]); b.px[i] = Unreal.farbe(Int(d[o + 2]), Int(d[o + 1]), Int(d[o])) }; return b
    }
    func deusEx(_ u: Unreal) throws {
        let e = "dx", teile = "DeusExItems.", karte: Float = 0.64   // was liegt, ist so groß wie in den Maps, siehe UTKarte.mass. Was es dort nicht gab, ist etwas größer
        func ding(_ name: String, _ netz: String, _ mass: Float) throws { let m = try u.netz(teile + netz); try dxModell(name, m, [m.punkte(0).map { $0 * mass }]) }

        // Figuren aus dem Mehrspieler: JC Denton, UNATCO und NSF, alle so groß wie ihr Treffkasten. Die Anzüge stehen im Original in MultiSkins
        let folgen = ["BreatheLight2H", "Run", "RunShoot2H", "Shoot2H", "Jump", "HitTorso", "-Run", "Strafe2H", "-Strafe2H", "Tread", "Land", "DeathFront", "DeathBack", "WaterDeath"], c = "DeusExCharacters.Skins."
        let figuren = try [("", "DeusExCharacters.GM_Trench", ["JCDentonTex0", "JCDentonTex2", "JCDentonTex3", "JCDentonTex0", "JCDentonTex1", "JCDentonTex2", "FramesTex4", "LensesTex5"]),
                           ("2", "MPCharacters.mp_jumpsuit", ["MiscTex1", "UNATCOTroopTex1", "UNATCOTroopTex2", "MiscTex1", "MiscTex1", "PinkMaskTex", "UNATCOTroopTex3", "PinkMaskTex"]),
                           ("3", "MPCharacters.mp_jumpsuit", ["TerroristTex0", "TerroristTex2", "TerroristTex1", "TerroristTex0", "TerroristTex0", "GrayMaskTex", "GogglesTex1", "PinkMaskTex"])].map { z, netz, anzug in
            let f = try u.netz(netz), lage = try u.stellungen(f, Array(zip(folgen, Self.figur.map(\.1)))).map(f.punkte), hoehen = lage[0].map(\.z), g = 56.5 / (hoehen.max()! - hoehen.min()!), hoch = V3(0, 0, -24 - hoehen.min()! * g)
            // Der Tod im Wasser schwebt im Original, hier liegt auch er auf dem Boden
            try dxModell("player" + z, f, lage.enumerated().map { i, l in let tief = i >= lage.count - 13 ? max(0, -24 - hoch.z - g * l.map(\.z).min()!) : 0; return l.map { $0 * g + hoch + V3(0, 0, tief) } }, anzug: anzug.map { c + $0 })
            guard let h = f.hand else { throw ImportFehler(text: "Deus Ex: the player model is damaged.") }
            return (z, lage, h, g, hoch)
        }

        // Name, Netz, Lage vor dem Auge (PlayerViewOffset), Folge und Bilder beim Schuss, lädt nach. Dahinter 1 Ruhe, 5 Ziehen, 5 Wegstecken, 20 Ruhebewegung, 20 Nachladen: So zählt sie cg_era.c ab
        let waffen: [(String, String, V3, String, Int, Bool)] = [
            ("hammer", "NanoSword", V3(21, -16, -27), "Attack", 10, false), ("enforcer", "Glock", V3(22, -10, -14), "Shoot", 5, true), ("mini", "AssaultGun", V3(16, -5, -11.5), "Shoot", 8, true),
            ("flak", "Shotgun", V3(11, -4, -13), "Shoot", 20, true), ("shock", "MiniCrossbow", V3(25, -8, -14), "Shoot", 16, true), ("bio", "AssaultGun", V3(16, -5, -11.5), "Shoot", 8, true),
            ("pulse", "PlasmaRifle", V3(18, 0, -7), "Shoot", 8, true), ("eight", "GEPGun", V3(36, -22, -10), "Shoot", 8, true), ("sniper", "SniperRifle", V3(20, -2, -30), "Shoot", 8, true),
            ("war", "LAW", V3(13, -18, -7), "Shoot", 14, false), ("ripper", "AssaultShotgun", V3(30, -10, -12), "Shoot", 8, true), ("four", "LAM", V3(24, -15, -17), "Attack", 10, false), ("sun", "Flamethrower", V3(20, -14, -12), "Shoot", 8, true)]
        // GEP Gun und LAW stehen im Original bei 46 und 18. Im Breitbild sähe man dort ihr offenes Ende neben dem Spieler, deshalb sitzen sie näher am Auge
        for (n, netz, weg, schuss, bilder, laedt) in waffen {
            let m = try u.netz(teile + netz)
            let lagen = try u.stellungen(m, [(schuss, bilder), ("Idle1", 1), ("Select", 5), ("Down", 5)]).map(m.punkte) + u.ruhe(m, "idle1") + (laedt ? u.stellungen(m, [("ReloadBegin", 5), ("Reload", 10), ("ReloadEnd", 5)]).map(m.punkte) : [])
            try dxModell("v_" + n, m, lagen.map { $0.map { $0 + weg * 1.2 } })   // Das Original rückt sie um 90 geteilt durch seinen Blickwinkel von 75 Grad weiter weg
            let h3 = try u.netz(teile + netz + "3rd"), p = h3.punkte(0)
            for (z, lage, h, g, hoch) in figuren { try dxModell("w\(z)_" + n, h3, lage.map { let f = Unreal.hand($0, h); return p.map { f($0) * g + hoch } }) }
            try ding("g_" + n, netz + "Pickup", karte)
        }
        for (n, q, m) in [("vial", "SoyFood", karte), ("medbox", "MedKit", karte), ("medbox_l", "MedKit", 0.85), ("keg", "VialAmbrosia", 1.4), ("shard", "BioCell", karte), ("thigh", "BallisticArmor", 0.5), ("armor", "BallisticArmor", karte), ("belt", "AdaptiveArmor", karte), ("udamage", "AugmentationUpgradeCannister", 1.3),
                          ("a_clip", "Ammo10mm", karte), ("a_mini", "Ammo762mm", karte), ("a_flak", "AmmoShell", karte), ("a_pulse", "AmmoPlasma", karte), ("a_rocket", "GEPAmmo", karte), ("a_bio", "Ammo20mm", karte), ("a_sniper", "Ammo3006", karte), ("a_shock", "AmmoDart", karte), ("a_war", "DXMPAmmobox", 0.6), ("a_sun", "AmmoNapalm", karte),
                          ("rocket", "Rocket", 0.25), ("rakete", "RocketLAW", 0.6), ("grenade", "HECannister20mm", 1), ("mine", "LAMPickup", 0.9), ("dart", "Dart", 0.8), ("shell", "ShellCasing", 1), ("shell2", "ShellCasing2", 0.8),
                          ("gib1", "FleshFragment1", 1), ("gib2", "FleshFragment2", 1.2), ("gib3", "FleshFragment3", 1), ("gib4", "FleshFragment4", 2)] as [(String, String, Float)] { try ding(n, q, m) }

        // Bilder: Schwarz ist durchsichtig
        func pic(_ n: String, _ b: Bild, _ gross: Int) throws { var b = b; b.links = b.w / 2; b.oben = b.h / 2; let g = Float(gross) / Float(b.w); try bild(e, n, b, welt: true, mass: (g, g)) }
        for (n, q, gross) in [("puff", 10...13, 48), ("mittel", 14...19, 96), ("boom", 20...27, 160), ("blitz", 31...37, 32)] { for (i, k) in q.enumerated() { try pic("\(n)\(i)", u.bild("DeusExItems.Skins.FlatFXTex\(k)"), gross) } }
        for (i, k) in [41, 43, 44].enumerated() { try pic("welle\(i)", u.bild("DeusExItems.Skins.FlatFXTex\(k)"), 128) }
        try pic("licht0", u.bild("Effects.Corona.Corona_D"), 32); try pic("kugel0", dxSchein("Effects.Fire.OneFlame_G"), 32); try pic("feuer0", dxSchein("Effects.Fire.OneFlame_J"), 32)
        for (i, b) in try u.feuer("Effects.Fire.flame_b", bilder: 4).enumerated() { try pic("flamme\(i)", b, 32) }
        for (n, k) in [("bullet", 9), ("burn", 39), ("blood", 6)] { try marke(e, n, u.bild("DeusExItems.Skins.FlatFXTex\(k)").abdruck) }

        /// Bild der Anzeige. `farbe`: durchsichtig ist, was die Vorlage dazu erklärt, sonst Schwarz
        func anzeige(_ n: String, _ q: String, farbe: Bool = true, dicht: Float = 1) throws {
            var b = try u.bild("DeusExUI." + q, maske: true)
            if farbe || dicht < 1 { b.deck = b.px.map { $0 < 0 || dicht < 1 && $0 == 0 ? 0 : UInt8(255 * dicht) }; b.px = b.px.map { max(0, $0) } } else { b.px = b.px.map { max(0, $0) } }
            try bild(e, n, b, welt: false)
        }
        for (n, q) in [("enforcer", "Pistol"), ("mini", "AssaultGun"), ("flak", "Shotgun"), ("shock", "Crossbow"), ("bio", "AssaultGun"), ("pulse", "PlasmaRifle"), ("eight", "GEPGun"), ("sniper", "Rifle"), ("war", "LAW"), ("ripper", "AssaultShotgun"), ("four", "LAM"), ("sun", "Flamethrower"), ("hammer", "DragonTooth"), ("armor", "ArmorBallistic")] { try anzeige("m_" + n, "Icons.BeltIcon" + q) }
        try anzeige("cross", "UserInterface.CrossSquare"); try anzeige("fadenkreuz", "UserInterface.HUDScopeCrosshair")
        for (n, q) in [("treffer", "HitDisplay"), ("muni", "AmmoDisplay")] { try anzeige(n + "_grund", "UserInterface.HUD\(q)Background_1", dicht: 0.6); try anzeige(n + "_rand", "UserInterface.HUD\(q)Border_1", farbe: false) }
        for n in ["Head", "Torso", "ArmLeft", "ArmRight", "LegLeft", "LegRight", "Body"] { try anzeige("t_" + n.lowercased(), "UserInterface.HUDHitDisplay_" + n, farbe: false) }
        // Gesichter: der Ausschnitt mit dem Kopf aus den Bildern der Spielerwahl
        for (n, q) in [("face", "jcdenton"), ("face2", "unatco"), ("face3", "nsf")] {
            let b = try u.bild("DeusExUI.UserInterface.menuplayersetup" + q); let s = min(b.w, 100), x0 = (b.w - s) / 2; var z = Bild(s, s)
            for i in 0..<s * s where i / s < b.h { z.px[i] = max(0, b.px[i / s * b.w + x0 + i % s]) }; z.deck = Bytes(repeating: 255, count: s * s); try bild(e, n, z, welt: false)
        }
        for (z, b) in try u.schrift("DeusExUI.FontMenuExtraLarge") { try bild(e, "f\(z)", b, welt: false) }

        for (n, q) in [("hammer", "NanoSword"), ("enforcer", "Pistol"), ("mini", "AssaultGun"), ("flak", "SawedOffShotgun"), ("shock", "MiniCrossbow"), ("pulse", "PlasmaRifle"), ("eight", "GEPGun"), ("sniper", "Rifle"), ("war", "LAW"), ("ripper", "AssaultShotgun"), ("sun", "Flamethrower")] { try klang(e, n, u.klang("DeusExSounds.Weapons.\(q)Fire"), schuss: true) }
        try klang(e, "bio", u.klang("DeusExSounds.Weapons.AssaultGunFire20mm"), schuss: true); try klang(e, "four", u.klang("DeusExSounds.Weapons.LAMSelect"), schuss: true)
        var laute = [("beep", "Generic.Beep4"), ("rocketfly", "Special.RocketLoop"), ("plasmahit", "Weapons.PlasmaRifleHit"), ("nuke", "Generic.LargeExplosion2"), ("dart", "Generic.WoodHit1"), ("arm", "Weapons.LAMSelect"), ("detonate", "Weapons.LAMAmbient"), ("stick", "Generic.MetalHit1"), ("fist", "Weapons.NanoSwordHitFlesh"), ("fistwall", "Weapons.NanoSwordHitHard"), ("bounce", "Generic.MetalBounce1"), ("shell", "Generic.ShellHit"), ("shell2", "Generic.ShellHit"),
                     ("boom", "Generic.LargeExplosion1"), ("boom2", "Generic.MediumExplosion1"), ("boom3", "Generic.SmallExplosion1"), ("tele", "Augmentation.CloakUp"), ("w_pkup", "Generic.WeaponPickup"), ("am_pkup", "Generic.DropSmallWeapon"), ("ar_pkup", "Pickup.PickupActivate"), ("health", "Generic.MedicalHiss"), ("bighealth", "Generic.BioElectricHiss"), ("amp", "Augmentation.AugActivate"), ("ampout", "Augmentation.AugDeactivate"), ("quad", "Augmentation.AugActivate"), ("respawn", "Augmentation.CloakDown"),
                     ("flagtk", "UserInterface.LogGoalAdded"), ("flagcap", "UserInterface.LogGoalCompleted"), ("flagret", "UserInterface.LogSkillPoints"), ("change", "Weapons.PistolSelect"), ("empty", "Generic.DryFire"), ("reload", "Weapons.AssaultGunReload"), ("reloadend", "Weapons.AssaultGunReloadEnd"),
                     ("gib", "Generic.FleshHit2"), ("gasp", "Player.MaleGasp"), ("land", "Player.MaleLand"), ("jump", "Player.MaleJump"), ("taunt", "Player.MaleLaugh"), ("button", "Special.Switch1Click"), ("pad", "Generic.WindGust1"), ("splash", "Generic.SplashSmall"), ("waterin", "Generic.SplashMedium"), ("waterout", "Generic.WaterOut")]
        for i in 1...4 { laute += [("ric\(i)", "Generic.Ricochet\(i)"), ("step\(i)", "Player.StoneStep\(i)"), ("metal\(i)", "Player.MetalStep\(i)"), ("pain\(i)", "Player." + ["MalePainLarge", "MalePainMedium", "MalePainSmall", "MaleGrunt"][i - 1]), ("death\(i)", "Player." + (i % 2 == 1 ? "MaleDeath" : "MaleUnconscious"))] }
        for (n, q) in laute { try beiwerk(e, n, u.klang("DeusExSounds." + q)) }
        for (n, q) in [("door", "Door.MetalDoorOpen"), ("doorend", "Door.MetalDoorClose"), ("lift", "Elevator.LargeElevStart"), ("liftend", "Elevator.LargeElevStop")] { try beiwerk(e, n, u.klang("MoverSFX." + q)) }
    }
}
