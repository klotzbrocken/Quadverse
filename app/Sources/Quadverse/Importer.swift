import Foundation

/// Die Orte, die der Nutzer auswählt. Quake III oder OpenArena ist Pflicht, darauf baut das Spiel auf. Dazu gehört mindestens ein weiteres, sonst gäbe es nur eine Ära.
struct Spieldaten: Codable, Equatable {
    var doom = "", q1 = "", q2 = "", q3 = "", ut = "", duke = "", ut4 = "", turok = "", hexen = "", et = "", ef = "", blood = "", hl = "", unreal = "", blood2 = "", avp = "", sin = "", deusex = "", hd: [String: String] = [:]   // hd: eigene Bilder in höherer Auflösung, siehe HDPaket
    /// Die Spiele, die auf diesem Mac eingerichtet sind.
    var spiele: [Spiel] { Spiel.allCases.filter { !$0.freiwillig || !self[$0].isEmpty } }

    /// Prüft den Inhalt, nicht den Dateinamen: „DOOM 2.WAD“ kann auch ein umbenanntes Doom 1 sein.
    static func pruefe(_ spiel: Spiel, _ pfad: String) -> String? {
        guard !pfad.isEmpty else { return "Nothing chosen yet." }
        let u = URL(filePath: pfad)
        guard FileManager.default.fileExists(atPath: pfad) else { return "Not found. Is the drive connected?" }
        do {
            switch spiel {
            case .doom:
                let w = try Wad(Bytes(try Data(contentsOf: u)))
                return w.hat("MAP01") && w.hat("SHT2A0") ? nil : "This is not Doom II (MAP01 or the super shotgun is missing)."
            case .duke:
                let g = try Duke(Bytes(try Data(contentsOf: u)))
                return ["E1L1.MAP", "E1L7.MAP", "E3L4.MAP", "E3L9.MAP", "TILES019.ART"].allSatisfy(g.hat) ? nil : "This is not the full version (episode 3 is missing)."
            case .ut4:
                let p = Unreal(u, ut4: true)
                for n in ["Weapons", "NewWeapons2004", "HumanMaleA", "HumanFemaleA", "WeaponStaticMesh", "XPickups_rc", "WeaponSounds", "HudContent", "DM-Rankin", "DM-Deck17", "DM-1on1-Roughinery", "DM-Compressed"] where !p.hat(n) { return "\(n) is missing. Please choose the folder with Animations, Maps, Sounds, StaticMeshes, System and Textures." }
                return nil
            case .turok:
                let t = try Turok.offen(u)
                if t is TurokNeu { return try ["levels/mp/city-4.map", "levels/mp/city-5.map", "levels/mp/marshes-5.map", "sounds/waves/firestormemultimix01b.wav"].allSatisfy(t.hat) && t.folgen(t.figuren, 551).starts(with: [1, 20, 2010]) ? nil : "This is not the remaster of Turok 2, or a version that is not supported." }
                for n in ["Rok Match Levels.lsm", "Arena Levels.lsm", "t2snd.11k"] where !t.hat(n) { return "\(n) is missing. Please choose the image of the 1998 CD." }
                return try t.zahlDerKlaenge == 916 && t.folgen(t.figuren, 551).starts(with: [1, 20, 2010]) ? nil : "This version is not supported. Please choose the image of the 1998 PC CD."
            case .hexen: return try fehlt(Paks(u), ["models/paladin.mdl", "gfx/palette.lmp", "maps/ravdm5.bsp"], "Please choose the data1 folder of the full version.")
            case .et:
                let w = try Wolf(Wolf.pak(u)); return ["maps/battery.bsp", "maps/goldrush.bsp", "maps/oasis.bsp", "animations/human/base/body.mdx"].allSatisfy(w.hat) ? nil : "This is not the full version. Please choose the etmain folder with the original pak0.pk3."
            case .ef:
                let w = try Wolf.eliteForce(u); return try ["maps/dm_kirk.bsp", "maps/dm_quarterdeck.bsp", "models/char/dm_munro.tik", "models/char/dm_klingon_merc-boss.tik", "models/weapons/viewmodel-photon.tik", "sound/weapons/photon/photon_fire01.wav"].allSatisfy(w.hat) && Wolf.dds(w.lies("sysimg/hud/hud_ammo_bkg.dds")).w == 256 ? nil : "This version is not supported. Please choose the image of one of the two retail CDs."
            case .blood:
                let g = try Duke(blood: u); return ["BB3.MAP", "BB5.MAP", "BB7.MAP", "BB8.MAP", "TOMFIRE.QAV", "CULTPAN1.SFX", "TILES015.ART"].allSatisfy(g.hat) ? nil : "This is not the full version. Please choose the folder with BLOOD.RFF and SOUNDS.RFF."
            case .hl: return try fehlt(HalbesLeben(u).paks, ["models/player/gordon/gordon.mdl", "models/v_9mmar.mdl", "halflife.wad", "liquids.wad", "xeno.wad", "maps/crossfire.bsp", "maps/stalkyard.bsp", "maps/datacore.bsp", "maps/undertow.bsp"], "Please choose the valve folder of the game.")
            case .q1: return try fehlt(Paks(u), ["progs/player.mdl", "gfx/palette.lmp", "maps/e4m1.bsp"], "Please choose the id1 folder of the full version.")
            case .q2: return try fehlt(Paks(u), ["models/weapons/v_shotg2/tris.md2", "pics/colormap.pcx", "players/male/tris.md2"], "Please choose the baseq2 folder including its players subfolder.")
            case .q3:
                let oa = OpenArena.ist(pfad)
                for n in oa ? OpenArena.paks : OpenArena.q3paks where !FileManager.default.fileExists(atPath: u.appending(path: n).path) { return "\(n) is missing. Please choose the \(oa ? "baseoa folder of OpenArena 0.8.8" : "baseq3 folder")." }
                return nil
            case .unreal:
                let p = Unreal(u, erstes: true)
                for n in ["UnrealShare", "UnrealI", "DmAriza", "DmRadikus", "DmTundra", "DmElsinore", "AmbModern"] where !p.hat(n) { return "\(n) is missing. Please choose the folder with Maps, Sounds, System and Textures." }
                return nil
            case .blood2:
                let g = try Blut2(u); return ["WORLDS/MULTI/BB_BODIES.DAT", "WORLDS/MULTI/BB_MIDGARD.DAT", "WORLDS/MULTI/BB_AREA15.DAT", "WORLDS/MULTI/BB_BLOODKEEP.DAT", "MODELS/CHARACTERS/CALEB.ABC", "MODELS/WEAPONS/M16_PV.ABC"].allSatisfy(g.hat) ? nil : "This is not the full version. Please choose the folder with BLOOD2.REZ and SOUND.REZ."
            case .avp:
                let g = try Avp(u); return ["als-dm", "pred_hud", "hnpcpredator"].allSatisfy(g.hatRif) && ["graphics/npcs/predator/mask.rim", "graphics/common/partclfx.rim", "common/pred_pistol_fire.wav"].allSatisfy(g.hat) ? nil : "This is not the Gold or the Classic edition. Please choose the folder with avp_huds, avp_rifs and fastfile."
            case .sin:
                let g = try Sin(u); return ["maps/sincity.bsp", "maps/biodm.bsp", "models/pl_blade.def", "models/pl_elexis.def", "models/view_quantum.def", "sound/weapons/magnum/fire3.wav"].allSatisfy(g.hat) ? nil : "This is not the full version. Please choose the folder with pak0.sin to pak3.sin."
            case .deusex:
                let p = Unreal(u, dx: true)
                for n in ["DeusExItems", "DeusExCharacters", "MPCharacters", "DeusExSounds", "DeusExDeco", "DeusExUI", "Effects", "MoverSFX", "DXMP_Smuggler", "DXMP_CMD"] where !p.hat(n) { return "\(n) is missing. Please choose the folder with Maps, Sounds, System and Textures of the Game of the Year edition." }
                return nil
            case .ut:
                let p = Unreal(u)
                for n in ["Botpack", "UnrealShare", "UnrealI", "CommandoSkins", "DM-Deck16][", "DM-Morpheus", "DM-Turbine", "DM-Curse]["] where !p.hat(n) { return "\(n) is missing. Please choose the folder with Maps, Sounds, System and Textures." }
                return nil
            }
        } catch { return error.localizedDescription }
    }
    private static func fehlt(_ p: Paks, _ namen: [String], _ hilfe: String) -> String? { namen.first { !p.hat($0) }.map { "\($0) is missing. \(hilfe)" } }
    subscript(_ s: Spiel) -> String {
        get { switch s { case .doom: doom; case .q1: q1; case .q2: q2; case .q3: q3; case .ut: ut; case .duke: duke; case .ut4: ut4; case .turok: turok; case .hexen: hexen; case .et: et; case .ef: ef; case .blood: blood; case .hl: hl; case .unreal: unreal; case .blood2: blood2; case .avp: avp; case .sin: sin; case .deusex: deusex } }
        set { switch s { case .doom: doom = newValue; case .q1: q1 = newValue; case .q2: q2 = newValue; case .q3: q3 = newValue; case .ut: ut = newValue; case .duke: duke = newValue; case .ut4: ut4 = newValue; case .turok: turok = newValue; case .hexen: hexen = newValue; case .et: et = newValue; case .ef: ef = newValue; case .blood: blood = newValue; case .hl: hl = newValue; case .unreal: unreal = newValue; case .blood2: blood2 = newValue; case .avp: avp = newValue; case .sin: sin = newValue; case .deusex: deusex = newValue } }
    }
}
enum Spiel: Int, CaseIterable, Identifiable { case doom, q1, q2, q3, ut, duke, ut4, turok, hexen, et, ef, blood, hl, unreal, blood2, avp, sin, deusex; var id: Int { rawValue }; var freiwillig: Bool { self != .q3 } }
extension Spiel {
    /// Nach Erscheinen auf dem PC, ältestes zuerst. Nur für die Anzeige: Die Nummern oben stecken in gespeicherten Einstellungen und importierten Daten
    static let nachJahr: [Spiel] = [.doom, .duke, .q1, .blood, .hexen, .q2, .unreal, .sin, .hl, .blood2, .avp, .turok, .ut, .q3, .deusex, .et, .ef, .ut4]
    /// Kostenlos zu haben: wo, und welchen Ordner man danach wählt
    var gratis: (url: String, mac: String, windows: String)? {
        let alt = "https://github.com/OldUnreal/FullGameInstallers/releases"
        switch self {
        case .unreal: return (alt, "Unreal", "the folder you installed it to"); case .ut: return (alt, "Unreal Tournament", "the folder you installed it to"); case .ut4: return (alt, "UT2004", "the folder you installed it to")
        case .et: return ("https://www.splashdamage.com/games/wolfenstein-enemy-territory/", "", "its etmain folder"); default: return nil
        }
    }
    var istDatei: Bool { [.doom, .duke, .turok, .ef].contains(self) }
    var kachel: String { [.q3: "Quake 3", .ut: "UT 99", .duke: "Duke 3D", .ut4: "UT 2004", .et: "Wolf: ET", .ef: "Trek: EF2", .hl: "Half-Life", .avp: "AvP"][self] ?? titel }
}

final class Importer {
    static let version = 56; static var nur: Set<String>?   // nur diese Maps, für Tests
    var teamhaut: [String: [String]] = [:]   // Bild einer Figur, dazu das rote und das blaue
    var ohne: Set<String> = []   // Maps, die der Spieler nicht hat
    private var gebaut: [String: Bild] = [:]; private(set) var hd: [String: HDPaket] = [:]
    let ziel: URL, daten: Spieldaten, melde: (Double, String) -> Void
    var shader = "", bilder = "", erledigt: [String: String] = [:]
    var pal: [String: Bytes] = [:]
    var unreal: Unreal?, unreal1: Unreal?, unreal4: Unreal?, dx1: Unreal?, duke: Duke?, blut: Duke?, blut2: Blut2?, avp1: Avp?, sin1: Sin?, halb: HalbesLeben?, turok2: Turok?, hexen2: Paks?, wolf: Wolf?, trek: Wolf?, frei: Wolf?   // frei: OpenArena statt Quake III
    private(set) var u4Stoffe: [String: UT4Karte.Stoff] = [:]   // Texturen der UT2004-Map, die gerade dran ist
    private var sinStoffe: [String: (voll: String, maske: Bool, deck: Float)] = [:]   // und für SiN
    private var etStoffe: [String: (grund: String, ecken: Bool, dicht: Bool, himmel: Bool)] = [:]   // dasselbe für Enemy Territory und Elite Force II

    init(_ daten: Spieldaten, ziel: URL, melde: @escaping (Double, String) -> Void) { self.daten = daten; self.ziel = ziel; self.melde = melde }

    /// Schreibt in einen Nachbarordner und tauscht erst am Ende. Ein Abbruch hinterlässt nichts Halbes.
    static func starte(_ daten: Spieldaten, ziel: URL, melde: @escaping (Double, String) -> Void) throws {
        for s in daten.spiele { if let f = Spieldaten.pruefe(s, daten[s]) { throw ImportFehler(text: "\(s.titel): \(f)") } }
        let fm = FileManager.default, neu = ziel.deletingLastPathComponent().appending(path: ziel.lastPathComponent + ".neu")
        try? fm.removeItem(at: neu); try fm.createDirectory(at: neu, withIntermediateDirectories: true)
        do {
            try Importer(daten, ziel: neu, melde: melde).alles()
            if fm.fileExists(atPath: ziel.path) { _ = try fm.replaceItemAt(ziel, withItemAt: neu) } else { try fm.moveItem(at: neu, to: ziel) }
        } catch { try? fm.removeItem(at: neu); throw error }
    }

    func schreib(_ pfad: String, _ b: Bytes) throws {
        let u = ziel.appending(path: pfad); try FileManager.default.createDirectory(at: u.deletingLastPathComponent(), withIntermediateDirectories: true); try Data(b).write(to: u)
    }
    /// Schreibt ein Bild, wenn es geht aus dem HD-Paket des Spielers. In den Shadern steht immer .tga, die Engine findet auch die anderen Endungen. Zurück kommt der belegte Teil.
    @discardableResult func schreibBild(_ e: String, _ pfad: String, _ b: Bild, mal: Int, faktor: Float = 1, rand: Bool = false) throws -> (Float, Float) {
        if let (d, endung) = hd[e]?.datei(b, pal[e]!) { try schreib("\(pfad).\(endung)", d); return (1, 1) }
        let (t, s, r) = b.tga(pal[e]!, mal: mal, faktor: faktor, rand: rand); try schreib(pfad + ".tga", t); return (s, r)
    }
    /// Alle Unreal-Spiele haben feinere Bilder und rechnen Farben frei statt über eine Palette.
    private static func fein(_ e: String) -> Bool { ["ut", "u4", "tk", "hl", "u1", "b2", "av", "si", "dx"].contains(e) }
    /// Sprite oder HUD-Bild. `welt` braucht einen Shader mit Alphatest, 2D-Bilder nimmt die Engine direkt.
    func bild(_ e: String, _ name: String, _ b: Bild, welt: Bool, spiegel: String? = nil, mass: (Float, Float) = (1, 1), mal: Int? = nil) throws {
        let datei = "gen/\(e)/pic/\(name)", (s, r) = try schreibBild(e, datei, b, mal: mal ?? (Self.fein(e) ? 1 : 4), rand: true)
        let sh = welt ? "gen/\(e)/spr/\(name)" : datei
        if !b.deck.isEmpty { if welt { shader += "\(sh)\n{\n cull disable\n nopicmip\n {\n  clampmap \(datei).tga\n  blendFunc blend\n  rgbGen vertex\n  alphaGen vertex\n }\n}\n" } }
        else if Self.fein(e) { shader += "\(sh)\n{\n cull disable\n nopicmip\n {\n  clampmap \(datei).tga\n  blendFunc add\n  rgbGen vertex\n }\n}\n" }   // Schwarz ist in Unreal durchsichtig
        else if welt { shader += "\(sh)\n{\n cull disable\n nopicmip\n {\n  clampmap \(datei).tga\n  alphaFunc GE128\n  depthWrite\n  rgbGen vertex\n }\n}\n" }
        let lage = zip([b.w, b.h, b.links, b.oben], [mass.0, mass.1, mass.0, mass.1]).map { "\(Int((Float($0) * $1).rounded()))" }.joined(separator: " ")
        bilder += "\(e)/\(name) \(sh) \(lage) \(s) \(r) 0\n"
        if let spiegel { bilder += "\(e)/\(spiegel) \(sh) \(lage) \(s) \(r) 1\n" }
    }
    /// Schrift aus einer Tafel mit 16 x 16 Zeichen zu 8 x 8 Bildpunkten, jedes Zeichen als eigenes Bild
    private func schrift(_ e: String, _ t: Bild) throws { for c in 33..<127 { var b = Bild(8, 8); for i in 0..<64 { b.px[i] = t.px[(c / 16 * 8 + i / 8) * t.w + c % 16 * 8 + i % 8] }; try bild(e, "f\(c)", b, welt: false) } }
    func modell(_ e: String, _ name: String, _ m: Modell, _ skins: [(String, Bild)], glanz: String = "") throws {
        try schreib("gen/\(e)/\(name).md3", m.md3()); if e == "q2" || Self.fein(e), name.hasPrefix("v_") { try schreib("gen/\(e)/\(name)_l.md3", m.gespiegelt.md3()) }
        for (sh, b) in skins where erledigt[sh] == nil {
            // Bolzen und Explosionen von Quake 2 leuchten selbst und blenden aus.
            let glut = ["gen/q2/laser", "gen/q2/explode"].contains(sh) || sh.hasPrefix("gen/q2/r_explode")
            // Quake 2 zeigte Skins deutlich heller an (gl_intensity 2), Unreal rechnet Licht ebenfalls hoch.
            if e == "av" { erledigt[sh] = sh; try schreib(sh + ".tga", b.geschaerft(pal[e]!)); shader += "\(sh)\n{\n cull disable\n {\n  map \(sh).tga\n  rgbGen lightingDiffuse\n }\n\(glanz)}\n"; continue }   // 128 Punkte für vier Körperteile
            erledigt[sh] = sh; try schreib(sh + ".tga", b.ohneFuellfarbe(pal[e]!, ecke: e == "q1" || e == "q2").tga(pal[e]!, mal: Self.fein(e) ? 1 : 2, faktor: glut ? 1 : e == "q2" ? 1.7 : e == "ut" || e == "u1" ? 1.5 : 1).0)
            // Die Zacken des Donnerkeils sind auf die Haut gemalt, im Licht des Raums würde alles weiß.
            shader += "\(sh)\n{\n\(glut ? "" : " cull disable\n") {\n  map \(sh).tga\n  \(glut ? "rgbGen entity\n  alphaGen entity\n  blendFunc blend\n  depthWrite" : sh == "gen/q1/bolt2" ? "rgbGen identityLighting" : "rgbGen lightingDiffuse")\n }\n\(glanz)}\n"
        }
    }
    func klang(_ e: String, _ name: String, _ w: ([Float], Int), schuss: Bool = false) throws { try schreib("gen/\(e)/snd/\(name).wav", wav(w.0, rate: w.1, pegel: schuss ? 0.22 : nil)) }

    /// Klänge, ohne die das Spiel vollständig bleibt: Was in dieser Ausgabe fehlt, ist stumm.
    func beiwerk(_ e: String, _ name: String, _ w: @autoclosure () throws -> ([Float], Int)) throws { try klang(e, name, (try? w()) ?? (Array(repeating: 0, count: 200), 22050)) }

    /// Einschuss, Ruß oder Blut an der Wand: liegt über der Fläche und blendet aus.
    func marke(_ e: String, _ name: String, _ b: Bild) throws {
        let n = "gen/\(e)/mark/\(name)"; try schreibBild(e, n, b, mal: Self.fein(e) ? 1 : 4)
        shader += "\(n)\n{\n polygonOffset\n {\n  clampmap \(n).tga\n  blendFunc blend\n  rgbGen vertex\n  alphaGen vertex\n }\n}\n"
    }

    private func alles() throws {
        var wad = Wad(), q1 = Paks(), q2 = Paks()   // leer, wenn das Spiel fehlt
        for (s, e) in [(Spiel.doom, "d"), (.duke, "duke"), (.hexen, "h2"), (.blood, "bl")] where !daten[s].isEmpty { if let p = daten.hd[s.hd!] { melde(0.01, "Reading the HD pack for \(s.titel)"); do { hd[e] = try HDPaket(s, p) } catch { throw ImportFehler(text: "HD pack for \(s.titel): \(error.localizedDescription)") } } }
        try schreib("gen/null.wav", wav(Array(repeating: 0, count: 200), rate: 22050, pegel: nil))
        if OpenArena.ist(daten.q3) { melde(0.01, "OpenArena: characters and sounds"); let o = URL(filePath: daten.q3), p = try Wolf(OpenArena.paks.map { let u = o.appending(path: $0); return (u, 0, try u.resourceValues(forKeys: [.fileSizeKey]).fileSize ?? 0) }, "q3", OpenArena.titel); frei = p; try openArena(p) }
        if !daten.doom.isEmpty { melde(0.02, "Doom II: player, weapons, sounds"); wad = try Wad(Bytes(try Data(contentsOf: URL(filePath: daten.doom)))); pal["d"] = try wad.lies("PLAYPAL").teil(0, 768); try schreib("gen/d.pal", pal["d"]!); try doom(wad) }
        if !daten.q1.isEmpty { melde(0.3, "Quake 1: models and sounds"); q1 = try Paks(URL(filePath: daten.q1)); pal["q1"] = try q1.lies("gfx/palette.lmp").teil(0, 768); try schreib("gen/q1.pal", pal["q1"]!); try quake1(q1); q1.ergaenze(Paks.neben(daten.q1, "maps/ctf2.bsp")) }
        if !daten.q2.isEmpty { melde(0.5, "Quake 2: models and sounds"); q2 = try Paks(URL(filePath: daten.q2)); let farben = try q2.lies("pics/colormap.pcx"); pal["q2"] = try farben.teil(farben.count - 768, 768); try quake2(q2); q2.ergaenze(Paks.neben(daten.q2, "maps/q2ctf2.bsp")) }
        if !daten.ut.isEmpty { melde(0.55, "Unreal Tournament: models and sounds"); let p = Unreal(URL(filePath: daten.ut)); unreal = p; pal["ut"] = Unreal.palette; try ut(p) }
        if !daten.duke.isEmpty { melde(0.57, "Duke Nukem 3D: pictures and sounds"); let g = try Duke(Bytes(try Data(contentsOf: URL(filePath: daten.duke)))); duke = g; g.hd = hd["duke"]; pal["duke"] = g.palette; try schreib("gen/duke.pal", g.palette); try duke3d(g) }
        if !daten.ut4.isEmpty { melde(0.58, "Unreal Tournament 2004: models and sounds"); let p = Unreal(URL(filePath: daten.ut4), ut4: true); unreal4 = p; pal["u4"] = Unreal.palette; try ut2004(p) }
        if !daten.turok.isEmpty { melde(0.6, "Turok 2: models and sounds"); let t = try Turok.offen(URL(filePath: daten.turok)); turok2 = t; pal["tk"] = Unreal.palette; try turok(t) }
        if !daten.hexen.isEmpty { melde(0.61, "Hexen II: models and sounds"); let p = try Paks(URL(filePath: daten.hexen)); hexen2 = p; pal["h2"] = try p.lies("gfx/palette.lmp").teil(0, 768); try schreib("gen/h2.pal", pal["h2"]!); try hexen(p) }
        if !daten.et.isEmpty { melde(0.62, "Enemy Territory: models and sounds"); let p = try Wolf(Wolf.pak(URL(filePath: daten.et))); wolf = p; pal["et"] = Unreal.palette; try enemyTerritory(p) }
        if !daten.ef.isEmpty { melde(0.63, "Elite Force II: models and sounds"); let p = try Wolf.eliteForce(URL(filePath: daten.ef)); trek = p; pal["ef"] = Unreal.palette; try eliteForce(p) }
        if !daten.blood.isEmpty { melde(0.63, "Blood: pictures and sounds"); let g = try Duke(blood: URL(filePath: daten.blood)); blut = g; g.hd = hd["bl"]; pal["bl"] = g.palette; try schreib("gen/bl.pal", g.palette); try blood(g) }
        if !daten.hl.isEmpty { melde(0.635, "Half-Life: models and sounds"); let h = try HalbesLeben(URL(filePath: daten.hl)); halb = h; pal["hl"] = Unreal.palette; try halfLife(h) }
        if !daten.unreal.isEmpty { melde(0.638, "Unreal: models and sounds"); let p = Unreal(URL(filePath: daten.unreal), erstes: true); unreal1 = p; pal["u1"] = Unreal.palette; try unreal98(p) }
        if !daten.blood2.isEmpty { melde(0.639, "Blood II: models and sounds"); let g = try Blut2(URL(filePath: daten.blood2)); blut2 = g; pal["b2"] = Unreal.palette; try blood2(g) }
        if !daten.avp.isEmpty { melde(0.6395, "Aliens versus Predator: models and sounds"); let g = try Avp(URL(filePath: daten.avp)); avp1 = g; pal["av"] = Unreal.palette; try avp(g) }
        if !daten.sin.isEmpty { melde(0.6398, "SiN: models and sounds"); let g = try Sin(URL(filePath: daten.sin)); sin1 = g; pal["si"] = Unreal.palette; try sinSpiel(g) }
        if !daten.deusex.isEmpty { melde(0.6399, "Deus Ex: models and sounds"); let p = Unreal(URL(filePath: daten.deusex), dx: true); dx1 = p; pal["dx"] = Unreal.palette; try deusEx(p) }
        melde(0.64, "Capture the Flag: flags and teams"); try ctfTeile(wad, q1, q2)
        // Eine CTF-Map darf fehlen, sie steht dann nicht zur Wahl. Bei Turok 2 haben CD und Remaster verschiedene Maps
        func da(_ k: Einstellungen.Karte) -> Bool { switch k.heimat { case .q1: q1.hat("maps/\(k.id).bsp"); case .q2: q2.hat("maps/\(k.id).bsp"); case .ut: unreal?.hat(k.datei) == true; case .ut4: unreal4?.hat(k.datei) == true; case .turok: k.neu == (turok2 is TurokNeu); case .q3: frei == nil; default: true } }
        ohne = Set(Einstellungen.maps.filter { ($0.ctf || $0.heimat == .turok || $0.heimat == .q3) && !da($0) }.map(\.id))
        let maps = Einstellungen.maps.filter { daten.spiele.contains($0.heimat) && !ohne.contains($0.id) && Self.nur?.contains($0.id) ?? true }
        for (i, k) in maps.enumerated() {
            #if os(WASI)
            for u in [unreal, unreal1, unreal4, dx1] { u?.vergiss() }   // WebAssembly hat nur 4 GB, und dort liegt jedes offene Paket ganz im Speicher
            #endif
            melde(0.6 + 0.25 * Double(i) / Double(maps.count), "Building \(k.titel)"); try karte(k, wad, q1, q2); try welt(k, wad, q1, q2); try umgebung(k, q1, q2)
        }
        titelbilder(wad, q1, q2); try ladebilder(wad, q1, q2); try ersatzlaute(q1, q2); melde(0.85, "Playing the music"); try musik(wad, q1, q2)
        melde(0.86, "Computing bot paths"); try botwege(maps.filter { $0.heimat != .q3 })
        // Weicher runder Punkt für die Teilchen in Quake 2
        var punkt = Bytes([0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 16, 0, 16, 0, 32, 8])
        for y in 0..<16 { for x in 0..<16 { let d = hypot(Float(x) - 7.5, Float(y) - 7.5); punkt += [255, 255, 255, UInt8(255 * min(1, max(0, (7.5 - d) / 3)))] } }
        try schreib("gen/dot.tga", punkt); shader += "gen/dot\n{\n cull disable\n nopicmip\n {\n  clampmap gen/dot.tga\n  blendFunc blend\n  rgbGen vertex\n  alphaGen vertex\n }\n}\n"
        try mannschaften(); try schreib("scripts/gen.shader", Bytes(shader.utf8)); try schreib("gen/pics.txt", Bytes(bilder.utf8))
        try JSONEncoder().encode(Stand(version: Self.version, daten: daten, hd: Dictionary(uniqueKeysWithValues: hd.values.map { ($0.spiel.hd!, $0.treffer) }))).write(to: ziel.appending(path: "import.json"))
        melde(1, "Done")
    }
    struct Stand: Codable { let version: Int; let daten: Spieldaten; var hd: [String: Int]? }   // hd: übernommene Bilder je Paket

    // MARK: Doom

    private func doomHD(_ w: Wad, _ n: String) throws -> Bild { let b = try doomBild(w.lies(n)); return hd["d"]?.hdFuer(b, n) ?? b }
    private func doomWandHD(_ w: Wad, _ n: String) throws -> Bild { let b = try doomWand(w, n); return hd["d"]?.hdFuer(b, n.replacingOccurrences(of: "~", with: "")) ?? b }
    private func doom(_ w: Wad) throws {
        let weltSprites = Set("PLAY MISL PLSS PLSE PUFF BLUD TFOG IFOG BON1 STIM MEDI SOUL BON2 ARM1 ARM2 PSTR AMMO CLIP SBOX SHEL CELP CELL BROK ROCK BPAK MGUN SGN2 PLAS LAUN SHOT BFUG CSAW BAL1 BFS1 BFE1".split(separator: " ").map(String.init))
        let waffen = Set("PUNG CHGG CHGF SHT2 PLSG PLSF MISG MISF PISG PISF SHTG SHTF SAWG BFGG BFGF".split(separator: " ").map(String.init))
        for (n, _, _) in w.teile {
            let art = String(n.prefix(4))
            if weltSprites.contains(art), n.count == 6 || n.count == 8 {
                let b = try doomHD(w, n); try bild("d", String(n.prefix(6)), b, welt: true, spiegel: n.count == 8 ? art + n.suffix(2) : nil)
                // Zweite und dritte Figur und das blaue Team: der rote, der dunkle und ein blauer Spieler, umgefärbt wie im Netzspiel des Originals (R_InitTranslationTables)
                if art == "PLAY" { for (f, weg) in [("PLY2", 0x50), ("PLY3", 0x10), ("PLYB", -0x50)] { try bild("d", f + n.dropFirst(4).prefix(2), b.farben(hd: weg) { 0x70...0x7f ~= $0 ? $0 - Int16(weg) : $0 }, welt: true, spiegel: n.count == 8 ? f + n.suffix(2) : nil) } }
            } else if waffen.contains(art) || ["STBAR", "WIFRGS"].contains(n) || ["STTNUM", "STYSNU", "STTPRC", "STTMIN"].contains(String(n.prefix(6))) || n.hasPrefix("STF") && n.count > 4 {
                let b = try doomHD(w, n); try bild("d", n, n == "STBAR" ? b.auf320 : b, welt: false)
            }
        }
        for (n, _, _) in w.teile where n.hasPrefix("STCFN") { if let c = Int(n.dropFirst(5)) { try bild("d", "f\(c)", doomHD(w, n), welt: false) } }
        try bild("d", "GRNROCK", doomWandHD(w, "~GRNROCK"), welt: false)
        for (n, schuss) in [("DSRLAUNC", true), ("DSSHOTGN", true), ("DSSAWFUL", true), ("DSSAWHIT", true), ("DSBFG", true), ("DSRXPLOD", false), ("DSDSHTGN", true), ("DSPISTOL", true), ("DSPLASMA", true), ("DSPUNCH", true), ("DSBAREXP", false), ("DSFIRXPL", false), ("DSDBOPN", false), ("DSDBLOAD", false), ("DSDBCLS", false), ("DSPLPAIN", false), ("DSPLDETH", false), ("DSPDIEHI", false), ("DSSLOP", false), ("DSITEMUP", false), ("DSWPNUP", false), ("DSGETPOW", false), ("DSTELEPT", false), ("DSOOF", false)] { try klang("d", n.lowercased(), doomKlang(w.lies(n)), schuss: schuss) }
        for n in ["DSDOROPN", "DSPSTART", "DSPSTOP", "DSSWTCHN", "DSITMBK", "DSSKESWG", "DSSAWIDL"] { try beiwerk("d", n.lowercased(), doomKlang(w.lies(n))) }
        // Flammen verschieden groß: unten mittig auf eine gemeinsame Fläche setzen, damit die Animation nicht springt.
        let fl = try "ABCDEFGH".map { doomBild(try w.lies("FIRE\($0)0")) }, W = fl.map(\.w).max()!, H = fl.map(\.h).max()!
        for (i, b) in fl.enumerated() {
            var z = Bild(W, H); for y in 0..<b.h { for x in 0..<b.w { z.px[(H - b.h + y) * W + (W - b.w) / 2 + x] = b.px[y * b.w + x] } }
            try schreib("gen/d/tex/fire\(i).tga", z.tga(pal["d"]!, mal: 2).0)
        }
        try rundblick(doomBild(w.lies("RSKY1")), "d", "dsky", breite: 1024, horizont: 100, brennweite: 160)
    }
    /// Der Himmel von Doom und Duke ist ein Panorama, `breite` Spalten für 360 Grad. Hier wird daraus ein Würfel.
    func rundblick(_ s: Bild, _ e: String, _ name: String, breite: Double, horizont: Double, brennweite: Double) throws {
        let n = 512, p = pal[e]!; let oben = (0..<s.w).map { Int(s.px[$0]) }
        let mittel: [Int] = (0..<3).map { k in var summe = 0; for i in oben { summe += Int(p[i * 3 + k]) }; return summe / s.w }
        // Die Palettenfarbe, die dem Mittel der obersten Zeile am nächsten kommt, füllt den Zenit.
        func abstand(_ f: Int) -> Int { var a = 0; for k in 0..<3 { a += abs(Int(p[f * 3 + k]) - mittel[k]) }; return a }
        let zenit = (0..<256).min { abstand($0) < abstand($1) }!
        func hell(_ f: Int16) -> Int { let i = Int(f) * 3; return Int(p[i]) + Int(p[i + 1]) + Int(p[i + 2]) }
        let unten = s.px[((s.h - 1) * s.w)...].sorted { hell($0) < hell($1) }, tiefe = unten[unten.count / 4]
        for (suf, grund) in [("rt", 0.0), ("bk", 90.0), ("lf", 180.0), ("ft", 270.0), ("up", -1.0), ("dn", -1.0)] {
            var z = Bild(n, n)
            for y in 0..<n { for x in 0..<n {
                if grund < 0 { z.px[y*n + x] = Int16(suf == "up" ? zenit : Int(tiefe)); continue }
                let a = 2 * (Double(x) + 0.5) / Double(n) - 1, t = 1 - 2 * (Double(y) + 0.5) / Double(n), gier = grund - atan(a) * 180 / .pi
                let b = Int(breite), u = ((Int((gier / 360 * breite).rounded(.down)) % b) + b) % b, v = Int(horizont - brennweite * t / (1 + a*a).squareRoot())
                if v < s.h { z.px[y*n + x] = v < 0 ? Int16(zenit) : s.px[v * s.w + u % s.w]; continue }
                // Unter dem Bild spiegelt es sich und verschwindet im Dunst. Die letzte Zeile nach unten zu ziehen gab lange Streifen
                let k = v - s.h, dunst = Float(k) / Float(s.h) * 1.6; z.px[y*n + x] = dunst > (Float((x * 7 + y * 13) % 16) + 0.5) / 16 ? tiefe : s.px[max(0, s.h - 1 - k) * s.w + u % s.w]
            } }
            try schreib("gen/env/\(name)_\(suf).tga", z.tga(p, mal: 1).0)
        }
    }

    // MARK: Quake 1

    private func quake1(_ p: Paks) throws {
        for n in "v_shot v_rock v_light g_rock g_light grenade bolt2 lavaball v_axe v_nail v_shot2 v_nail2 v_rock2 player g_nail g_shot g_nail2 g_rock2 armor quaddama missile s_spike gib1 gib2 gib3 h_player".split(separator: " ").map(String.init) {
            let (m, s) = try mdl(p.lies("progs/\(n).mdl"), shader: "gen/q1/\(n)")
            try modell("q1", n, m, s.enumerated().map { ("gen/q1/\(n)" + ($0.offset == 0 ? "" : "\($0.offset)"), $0.element) })
        }
        // Zweite und dritte Figur: derselbe Marine in Blau und Rot, Farbe 13 und 4 für Hemd und Hose (CL_NewTranslation)
        let (ranger, haut) = try mdl(p.lies("progs/player.mdl"), shader: "gen/q1/player2"), (roter, _) = try mdl(p.lies("progs/player.mdl"), shader: "gen/q1/player3")
        try modell("q1", "player2", ranger, [("gen/q1/player2", haut[0].farben { 16...31 ~= $0 ? 239 - $0 : 96...111 ~= $0 ? 319 - $0 : $0 })])
        try modell("q1", "player3", roter, [("gen/q1/player3", haut[0].farben { 16...31 ~= $0 ? 48 + $0 : 96...111 ~= $0 ? $0 - 32 : $0 })])
        if p.hat("progs/backpack.mdl") { let (m, s) = try mdl(p.lies("progs/backpack.mdl"), shader: "gen/q1/backpack"); try modell("q1", "backpack", m, [("gen/q1/backpack", s[0])]) }
        for n in ["b_bh10", "b_bh25", "b_bh100", "b_nail0", "b_nail1", "b_shell1", "b_rock1"] {
            func sh(_ t: String) -> String { "gen/q1/b/" + t.filter { $0.isLetter || $0.isNumber || $0 == "_" } }
            let (m, s) = try kiste(p.lies("maps/\(n).bsp"), name: sh); try modell("q1", n, m, s.map { (sh($0.0), $0.1) })
        }
        let b = try p.lies("progs/s_explod.spr"); var o = 36
        for i in 0..<b.i32(24) { let w = b.i32(o + 12), h = b.i32(o + 16); try bild("q1", "EXPLOD\(i)", Bild(w, h, b.teil(o + 20, w * h), durchsichtig: 255), welt: true); o += 20 + w * h }
        let gfx = try Wad(p.lies("gfx.wad"))
        for (n, _, _) in gfx.teile where ["NUM_", "ANUM", "SBAR", "IBAR", "FACE", "SB_A", "SB_R", "SB_S", "SB_N", "SB_C", "SB_Q", "INV_", "INV2", "INVA", "BACK"].contains(String(n.prefix(4))) {
            let d = try gfx.lies(n); try bild("q1", n, Bild(d.i32(0), d.i32(4), d.teil(8, d.i32(0) * d.i32(4)), durchsichtig: 255), welt: false)
        }
        let tafel = try Bild(128, 128, gfx.lies("CONCHARS").teil(0, 16384), durchsichtig: 0); try bild("q1", "CONCHARS", tafel, welt: false); try schrift("q1", tafel)
        let rang = try p.lies("gfx/ranking.lmp"); try bild("q1", "RANKING", Bild(rang.i32(0), rang.i32(4), rang.teil(8, rang.i32(0) * rang.i32(4)), durchsichtig: 255), welt: false)
        for (n, schuss) in [("weapons/sgun1", true), ("weapons/guncock", true), ("weapons/grenade", true), ("weapons/lhit", true), ("weapons/lstart", true), ("weapons/bounce", false), ("weapons/shotgn2", true), ("weapons/rocket1i", true), ("weapons/spike2", true), ("weapons/ax1", true), ("weapons/r_exp3", false), ("weapons/tink1", false), ("weapons/ric1", false), ("weapons/pkup", false), ("items/health1", false), ("items/r_item1", false), ("items/r_item2", false), ("items/armor1", false), ("items/damage", false), ("weapons/lock4", false), ("player/plyrjmp8", false), ("player/pain1", false), ("player/pain2", false), ("player/pain3", false), ("player/pain4", false), ("player/pain5", false), ("player/pain6", false), ("player/death1", false), ("player/death2", false), ("player/death3", false), ("player/death4", false), ("player/death5", false), ("player/udeath", false), ("player/land2", false), ("player/axhit1", false), ("player/axhit2", false), ("misc/r_tele1", false)] {
            try klang("q1", n.split(separator: "/").joined(separator: "_"), leseWav(p.lies("sound/\(n).wav")), schuss: schuss)
        }
        for n in ["doors/doormv1", "doors/drclos4", "plats/medplat1", "plats/medplat2", "buttons/airbut1", "ambience/windfly", "items/itembk2", "items/damage2", "items/damage3", "player/inh2o", "misc/outwater", "misc/water1", "player/land", "player/gasp2"] {
            try beiwerk("q1", n.split(separator: "/").joined(separator: "_"), leseWav(p.lies("sound/\(n).wav")))
        }
    }

    // MARK: Quake 2

    private func quake2(_ p: Paks) throws {
        func nimm(_ name: String, _ pfad: String, _ skins: [String]? = nil) throws {
            let (m, s) = try md2(p.lies(pfad), shader: "gen/q2/\(name)"); let liste = skins ?? s
            try modell("q2", name, m, liste.enumerated().map { ("gen/q2/\(name)" + ($0.offset == 0 ? "" : "\($0.offset)"), try pcx(p.lies($0.element))) })
        }
        for n in ["v_shotg", "v_chain", "v_handgr", "v_launch", "v_rail", "v_bfg", "g_shotg", "g_chain", "g_launch", "g_rail", "g_bfg", "v_blast", "v_machn", "v_shotg2", "v_hyperb", "v_rocket", "g_machn", "g_shotg2", "g_hyperb", "g_rocket"] { try nimm(n, "models/weapons/\(n)/tris.md2") }
        for (n, d) in [("grenades", "items/ammo/grenades/medium"), ("slugs", "items/ammo/slugs/medium"), ("grenade", "objects/grenade"), ("stimpack", "items/healing/stimpack"), ("medium", "items/healing/medium"), ("large", "items/healing/large"), ("mega", "items/mega_h"), ("shard", "items/armor/shard"), ("combat", "items/armor/combat"), ("body", "items/armor/body"), ("quaddama", "items/quaddama"), ("bullets", "items/ammo/bullets/medium"), ("shells", "items/ammo/shells/medium"), ("cells", "items/ammo/cells/medium"), ("rockets", "items/ammo/rockets/medium"), ("rocket", "objects/rocket"), ("laser", "objects/laser"), ("r_explode", "objects/r_explode"), ("explode", "objects/explode"), ("sm_meat", "objects/gibs/sm_meat"), ("chest", "objects/gibs/chest")] { try nimm(n, "models/\(d)/tris.md2") }
        try nimm("player", "players/male/tris.md2", ["players/male/grunt.pcx"])
        // Zweite und dritte Figur: Athena und der Cyborg. Sie liegen erst den Updates bei
        for (z, wer, anzug) in [(2, "female", "athena"), (3, "cyborg", "oni911")] where p.hat("players/\(wer)/tris.md2") {
            try nimm("player\(z)", "players/\(wer)/tris.md2", ["players/\(wer)/\(anzug).pcx"]); try bild("q2", "face\(z)", pcx(p.lies("players/\(wer)/\(anzug)_i.pcx")), welt: false)
            for n in ["shotgun", "chaingun", "glauncher", "railgun", "bfg", "blaster", "machinegun", "sshotgun", "hyperblaster", "rlauncher"] { try nimm("w\(z)_" + n, "players/\(wer)/w_\(n).md2") }
            for n in ["death1", "death2", "death3", "death4", "fall2", "jump1", "pain25_1", "pain50_1", "pain75_1", "pain100_1"] { try klang("q2", "player_\(wer)_" + n, leseWav((try? p.lies("players/\(wer)/\(n).wav")) ?? p.lies("sound/player/male/\(n).wav"))) }
        }
        if p.hat("models/objects/gibs/head2/tris.md2") { try nimm("head2", "models/objects/gibs/head2/tris.md2") }
        for (n, b) in [("s_bfg1", 2), ("s_bfg3", 4)] { for i in 0..<b { try bild("q2", "\(n)_\(i)", pcx(p.lies("sprites/\(n)_\(i).pcx"), durchsichtig: 255), welt: true) } }
        for n in ["w_shotgun", "w_chaingun", "w_glauncher", "w_railgun", "w_bfg", "w_blaster", "w_machinegun", "w_sshotgun", "w_hyperblaster", "w_rlauncher"] { try nimm(n, "players/male/\(n).md2") }
        for n in (0...9).flatMap({ ["num_\($0)", "anum_\($0)"] }) + ["num_minus", "i_health", "i_jacketarmor", "i_combatarmor", "i_bodyarmor", "a_blaster", "a_bullets", "a_shells", "a_cells", "a_rockets", "a_slugs", "a_grenades", "field_3", "p_quad", "w_blaster", "w_shotgun", "w_sshotgun", "w_machinegun", "w_chaingun", "w_glauncher", "w_rlauncher", "w_hyperblaster", "w_railgun", "w_bfg"] { try bild("q2", n, pcx(p.lies("pics/\(n).pcx"), durchsichtig: 255), welt: false) }
        try schrift("q2", pcx(p.lies("pics/conchars.pcx"), durchsichtig: 255)); for n in ["ch1", "tag1"] { try bild("q2", n, pcx(p.lies("pics/\(n).pcx"), durchsichtig: 255), welt: false) }
        try bild("q2", "face", pcx(p.lies("players/male/grunt_i.pcx")), welt: false)
        for (n, schuss) in [("weapons/rocklf1a", true), ("weapons/grenlf1a", true), ("weapons/railgf1a", true), ("weapons/bfg__f1y", true), ("weapons/shotgf1b", true), ("weapons/hgrent1a", true), ("weapons/grenlb1b", false), ("weapons/grenlx1a", false), ("weapons/bfg__x1b", false), ("weapons/sshotf1b", true), ("weapons/machgf1b", true), ("weapons/hyprbf1a", true), ("weapons/blastf1a", true), ("weapons/rocklx1a", false), ("weapons/lashit", false), ("world/ric1", false), ("items/pkup", false), ("misc/w_pkup", false), ("misc/ar1_pkup", false), ("misc/am_pkup", false), ("items/s_health", false), ("items/n_health", false), ("items/l_health", false), ("items/m_health", false), ("items/damage", false), ("misc/tele1", false), ("misc/udeath", false)] + ["death1", "death2", "death3", "death4", "fall1", "fall2", "jump1", "pain25_1", "pain50_1", "pain75_1", "pain100_1"].map({ ("player/male/\($0)", false) }) {
            let laden = ["weapons/rocklf1a": "weapons/rocklr1b", "weapons/grenlf1a": "weapons/grenlr1b", "weapons/shotgf1b": "weapons/shotgr1b"][n].flatMap { try? leseWav(p.lies("sound/\($0).wav")) }   // CL_ParseMuzzleFlash: 0,1 s nach dem Schuss
            try klang("q2", n.split(separator: "/").joined(separator: "_"), gemischt(leseWav(p.lies("sound/\(n).wav")), laden.map { [($0, ab: 0.1)] } ?? []), schuss: schuss)
        }
        for n in ["doors/dr1_strt", "doors/dr1_end", "plats/pt1_strt", "plats/pt1_end", "switches/butn2", "misc/windfly", "items/respawn1", "items/damage2", "items/damage3", "weapons/machgf2b", "weapons/machgf3b", "weapons/machgf4b", "weapons/machgf5b", "weapons/hyprbl1a", "weapons/hyprbd1a", "weapons/rockfly", "weapons/rg_hum", "weapons/chngnl1a", "weapons/chngnu1a", "weapons/chngnd1a", "weapons/bfg__l1a", "player/step1", "player/step2", "player/step3", "player/step4", "player/wade1", "player/watr_in", "player/watr_out", "player/watr_un", "player/land1", "player/gasp1"] {
            try beiwerk("q2", n.split(separator: "/").joined(separator: "_"), leseWav(p.lies("sound/\(n).wav")))
        }
        for h in ["space1", "unit1_"] { for s in ["rt", "bk", "lf", "ft", "up", "dn"] {
            // Jede Himmelsseite hat eine eigene Palette.
            let b = try p.lies("env/\(h)\(s).pcx"); try schreib("gen/env/\(h == "space1" ? "space1_" : h)\(s).tga", pcx(b).tga(b.teil(b.count - 768, 768), mal: 1).0)
        } }
    }

    // MARK: Unreal Tournament

    /// Die Spiele, deren Maps UTKarte liest
    func unrealVon(_ s: Spiel) -> Unreal? { switch s { case .ut: unreal; case .unreal: unreal1; case .deusex: dx1; default: nil } }

    /// Texturmaße in Einheiten von Quake 3, damit alle Welten gleich rechnen.
    private func utBild(_ n: String, bis: Int = 256, maske: Bool = false, _ e: String = "ut") throws -> Bild {
        guard let u = e == "dx" ? dx1 : e == "u1" ? unreal1 : unreal else { throw ImportFehler(text: "Unreal is not set up.") }
        var b = try u.bild(n, bis: bis, maske: maske); b.weltW *= UTKarte.mass(e); b.weltH *= UTKarte.mass(e); return b
    }
    /// Wände von UT99 wiederholen sich meist alle 100 Einheiten, dafür reichen 512 Bildpunkte. Nur größere Bilder brauchen mehr.
    private func utWand(_ n: String, maske: Bool = false, _ e: String = "ut") throws -> Bild { let b = try utBild(n, bis: 512, maske: maske, e); return max(b.weltW, b.weltH) > 128 ? try utBild(n, bis: 1024, maske: maske, e) : b }
    private func u4Bild(_ n: String, bis: Int = 512, maske: Bool = false, weich: Bool = false) throws -> Bild {
        guard let u = unreal4 else { throw ImportFehler(text: "Unreal Tournament 2004 is not set up.") }
        var b = try u.bild(n, bis: bis, maske: maske, weich: weich); b.weltW *= UT4Karte.mass; b.weltH *= UT4Karte.mass; return b
    }
    private func ut(_ u: Unreal) throws {
        func haut(_ n: String) -> String { "gen/ut/" + UTKarte.sauber(n).dropFirst("textures/ut/".count) }
        /// Ein Modell mit den Texturen aus der Datei. `ersatz` gilt für Flächen, denen erst das Spiel eine Textur gibt.
        func nimm(_ name: String, _ netz: String, _ folgen: [(String, Int)] = [("", 1)], mass: Float = UTKarte.mass, weg: V3 = V3(), ersatz: String? = nil, ruhe: String? = nil, ort: ((Int) -> (V3) -> V3)? = nil) throws {
            let m = try u.netz(netz.contains(".") ? netz : "Botpack." + netz), s = try u.stellungen(m, folgen)
            let punkte = ort == nil ? try (s.map(m.punkte) + (ruhe.map { try u.ruhe(m, $0) } ?? [])).map { $0.map { $0 * mass + weg } } : try { let p = m.punkte(try u.stellungen(m, [("", 1)])[0]); return (0..<Self.figur.reduce(0) { $0 + $1.1 }).map { let f = ort!($0); return p.map { f($0 * mass) } } }()
            var haeute: [(String, Bild)] = [], klar: [(String, Bild)] = []
            let fertig = u.modell(m, punkte) { t in
                let n = m.texturen.indices.contains(t) && !m.texturen[t].isEmpty ? m.texturen[t] : ersatz ?? ""
                guard let b = try? u.bild(n) else { return nil }
                if m.stoffe.indices.contains(where: { m.stoffe[$0] == t && m.flaggen.indices.contains($0) && m.flaggen[$0] & 4 != 0 }) {   // durchscheinend: Glas und Inhalt der Health Vials, Spur der Klinge
                    let sh = haut(n) + "_a"; if erledigt[sh] == nil { erledigt[sh] = sh; klar.append((sh, b)) }; return sh
                }
                haeute.append((haut(n), b)); return haut(n)
            }
            for (sh, b) in klar { try schreib(sh + ".tga", b.tga(Unreal.palette, mal: 1).0); shader += "\(sh)\n{\n cull disable\n {\n  map \(sh).tga\n  blendFunc add\n  rgbGen const ( 0.3 0.3 0.3 )\n }\n}\n" }
            guard !fertig.flaechen.isEmpty else { throw ImportFehler(text: "Unreal Tournament: model \(netz) has no texture.") }
            try modell("ut", name, fertig, haeute)
        }
        // Figuren: Blake aus der Truppe Commando, Xan und Ivana. Ihre dritte Fläche hat keine eigene Haut, dort gilt die des Modells
        let mass: Float = 0.72, hoch = V3(0, 0, 6.6)
        let figuren = try [("", "Commando", ["cmdo1", "cmdo2Blake", "cmdo3", "cmdo4"].map { "CommandoSkins." + $0 }), ("2", "Boss", ["boss1", "boss2", "boss3", "boss4Xan"].map { "BossSkins." + $0 }), ("3", "FCommando", ["cmdo1", "cmdo2", "", "cmdo4Ivana"].map { $0.isEmpty ? "" : "FCommandoSkins." + $0 })].map { z, netz, anzug in
            let f = try u.netz("Botpack." + netz), anzug = anzug.enumerated().map { $1.isEmpty && f.texturen.indices.contains($0) ? f.texturen[$0] : $1 }, lage = try u.stellungen(f, Self.figur).map(f.punkte)
            try modell("ut", "player" + z, u.modell(f, lage.map { $0.map { $0 * mass + hoch } }) { anzug.indices.contains($0) && !anzug[$0].isEmpty ? haut(anzug[$0]) : nil }, anzug.filter { !$0.isEmpty }.map { (haut($0), try u.bild($0)) })
            guard let h = f.hand else { throw ImportFehler(text: "Unreal Tournament: the player model is damaged.") }
            return (z, lage, h)
        }
        // Name, in der Hand (Netz, Größe, Lage, Folgen des Schusses und der Ruhe: Bildzahlen wie in cg_era.c), Hand der Figur, am Boden. Dahinter 5 Ziehen, 5 Wegstecken und, wo es eine gibt, die Ruhebewegung
        let waffen: [(String, String, Float, V3, [(String, Int)], String, Float, String?)] = [
            ("hammer", "ImpactHammer", 1, V3(3.8, -1.6, -1.8), [("fire", 4), ("still", 1)], "ImpactHandm", 1, nil),
            ("mini", "Minigun2m", 1, V3(2.1, -0.35, -1.7), [("shoot1", 8), ("idle", 1)], "MiniHand", 1, "MinigunPick"),
            ("flak", "flakm", 1.2, V3(1.5, -1, -1.65), [("fire", 4), ("loading", 6), ("sway", 1)], "FlakHand", 1, "Flak2Pick"),
            ("pulse", "PulseGunR", 1, V3(1.5, 0, -2), [("shootloop", 8), ("idle", 1)], "PulseGun3rd", 0.4, "PulsePickup"),
            ("eight", "Eightm", 2, V3(2.4, -1, -2.2), [("fire1", 4), ("load1", 4), ("idle", 1)], "EightHand", 1, "Eight2Pick"),
            ("bio", "BRifle2", 1, V3(1.7, -0.85, -0.95), [("fire", 7), ("still", 1)], "BRifle23", 1, "BRifle2Pick"),
            ("sniper", "Rifle2m", 2, V3(5, -1.6, -1.7), [("fire", 6), ("still", 1)], "RifleHand", 1, "RiflePick"),
            ("war", "WarHead", 1, V3(1.8, -1, -1.89), [("fire", 8), ("idle", 1)], "WHHand", 1, "WHPick"),
            ("ripper", "Razor2", 1.4, V3(3, -1.6, -2.4), [("fire", 4), ("idle", 1)], "Razor3rd2", 1, "RazPick2"),
            ("enforcer", "AutoMR", 1, V3(3.3, -2, -3), [("shoot", 4), ("sway", 1)], "AutoHand", 1, "MagPick"),
            ("shock", "ASMD2M", 2, V3(4.4, -1.7, -1.6), [("fire1", 7), ("still2", 1)], "ASMD2hand", 1, "ASMD2pick"),
            ("four", "chainsawM", 1, V3(2, -1.1, -0.9), [("jab2", 6), ("swipe", 10), ("idle", 1)], "CSHand", 1, "ChainSawPick"),   // Sägen, dahinter der Hieb des zweiten Feuers
            ("five", "AutoML", 1, V3(3.3, 2, -3), [("shoot", 4), ("sway", 1)], "AutoHand", 1, "MagPick")]   // der zweite Enforcer in der linken Hand
        // Bewegungen des zweiten Feuers, 20 Bilder je Sekunde. Wie sie ablaufen, steht in seconds in cg_era.c
        let quer = [("t1", 3), ("shot2", 4), ("t2", 3)], zweites: [String: [(String, Int)]] = ["enforcer": quer, "five": quer, "pulse": [("boltloop", 10)], "flak": [("altfire", 4), ("loading", 6)], "shock": [("fire2", 10)], "bio": [("charging", 20)],
            "eight": [("load1", 8)] + (2...6).flatMap { [("rotate\($0 - 1)", 4), ("load\($0)", 4)] }]
        for (n, netz, gross, weg, folgen, hand, klein, boden) in waffen {
            let spiel = folgen.last!.0; try nimm("v_" + n, netz, folgen + [("select", 5), ("down", 5)], mass: 8 * gross, weg: weg * 8, ruhe: spiel == "still" || ["pulse", "eight"].contains(n) ? nil : spiel)
            if let zwei = zweites[n] { try nimm("v_\(n)a", netz, zwei, mass: 8 * gross, weg: weg * 8) }
            for (z, lage, h) in figuren { try nimm("w\(z)_" + n, hand, mass: klein, ort: { i in let g = Unreal.hand(lage[i], h); return { g($0) * mass + hoch } }) }
            if let boden { try nimm("g_" + n, boden) }
        }
        for (n, netz, m, e) in [("medbox", "MedBox", 0.6, nil), ("medbox_l", "MedBox", 0.8, nil), ("vial", "Vial", 0.8, nil), ("keg", "hbox", 0.64, nil), ("shard", "ThighPads", 0.4, nil), ("thigh", "ThighPads", 0.8, nil), ("armor", "Armor2M", 0.8, nil), ("udamage", "UDamage", 0.8, "Botpack.GoldSkin2"),
                                ("a_mini", "MiniAmmom", 0.8, nil), ("a_flak", "FlakAmmoM", 0.8, nil), ("a_pulse", "PAmmo", 0.8, nil), ("a_rocket", "RocketPackMesh", 0.8, nil), ("a_bio", "BioAmmoM", 0.8, nil), ("a_sniper", "BulletBoxM", 0.8, "Botpack.BulletBoxT"), ("a_shock", "ShockCoreM", 0.8, nil), ("a_war", "WHPick", 0.8, nil),
                                ("rocket", "UTRocket", 0.02, nil), ("gel", "BioGelm", 1.6, nil), ("warhead", "missile", 0.5, nil), ("chunk", "chunkM", 0.2, "Botpack.ChunkGlow.Chunk_a00"), ("blade", "RazorBlade", 0.3, nil), ("gib1", "headmalem", 0.9, nil), ("gib2", "malearmm", 0.9, nil), ("gib3", "malefootm", 0.9, nil), ("gib4", "maletorsom", 0.7, nil), ("shell", "Shellc", 0.6, nil)] as [(String, String, Float, String?)] { try nimm(n, netz, mass: m, ersatz: e) }
        func pic(_ n: String, _ q: String, _ gross: Int? = nil) throws { var b = try u.bild(q); if let gross, b.w != gross { let a = b; b = Bild(gross, gross); for i in 0..<gross * gross { b.px[i] = a.px[(i / gross * a.h / gross) * a.w + i % gross * a.w / gross] } }; try bild("ut", n, b, welt: gross != nil) }
        for (n, q) in [("hud", "HudElements1"), ("man", "Man"), ("i_1", "UseHammer"), ("i_2", "UseMini"), ("i_3", "UseFlak"), ("i_4", "UseBio"), ("i_5", "Use8ball"), ("i_7", "UseRifle"), ("i_8", "UsePulse"), ("i_9", "UseWarH"), ("i_11", "UseRazor"), ("i_12", "UseAutoM"), ("i_13", "UseASMD"), ("i_14", "UseSaw"), ("i_15", "UseAutoM")] { try pic(n, "Botpack." + q) }
        try pic("cross", "Botpack.CHair1"); try pic("face", "CommandoSkins.cmdo5Blake"); try pic("face2", "BossSkins.boss5Xan"); try pic("face3", "FCommandoSkins.cmdo5Ivana"); for (n, q) in [("bullet", "pock0_t"), ("burn", "rocketblast"), ("shock", "shockmark"), ("blood", "BloodSplat1")] { try marke("ut", n, u.bild("Botpack." + q).abdruck) }
        for (c, b) in try u.schrift("LadderFonts.UTLadder24") { try bild("ut", "f\(c)", b, welt: false) }
        for (n, q, zahl, gross) in [("uboomA", "Exp1", 8, 128), ("uboomB", "Exp6", 8, 128), ("unukex", "ne", 8, 512), ("uplasm", "pblst", 5, 48), ("ushock", "asmdex", 12, 96)] { for i in 0..<zahl { try pic("\(n)\(i)", String(format: "Botpack.\(q)_a%02d", i), gross) } }
        for (n, q, zahl) in [("ustart", "sbolt%d", 5), ("ubolt", "pbolt%d", 5), ("uhit", "pEnd_a%02d", 4), ("ucap", "phit_a%02d", 4)] { for i in 0..<zahl { try bild("ut", "\(n)\(i)", u.bild(String(format: "Botpack." + q, i)), welt: true) } }   // Strahl der Pulse Gun
        try bild("ut", "scope", u.bild("Botpack.RReticle"), welt: false)   // Zielfernrohr
        for (n, q) in [("hammer", "Botpack.ImpactAltFireRelease"), ("mini", "Botpack.M2RegFire"), ("flak", "UnrealShare.shot1"), ("pulse", "Botpack.PulseFire"), ("eight", "UnrealShare.Ignite"), ("bio", "UnrealI.GelShot"), ("sniper", "Botpack.SniperFire"), ("war", "Botpack.WarheadShot"), ("ripper", "UnrealI.StartBlade"), ("enforcer", "Botpack.E_Shot"), ("shock", "UnrealShare.TazerFire"),
                       ("hammeralt", "Botpack.ImpactFire"), ("minialt", "Botpack.M2AltFire"), ("flakalt", "UnrealShare.flak.Explode1"), ("pulsealt", "Botpack.PulseBolt"), ("eightalt", "UnrealShare.EightAltFire"), ("ripperalt", "Botpack.RazorAlt"), ("shockalt", "UnrealShare.TazerAltFire"), ("four", "Botpack.SawHit")] { try klang("ut", n, u.klang(q), schuss: true) }
        for (n, q, hoehe) in [("rocketfly", "Botpack.RocketFly1", 100), ("bladefly", "UnrealI.RazorHum", 200), ("nukefly", "Botpack.WarFly", 64), ("sawidle", "Botpack.ChainIdle", 64), ("minidown", "Botpack.M2WindDown", 64), ("pulsedown", "Botpack.PulseDown", 64)] { try beiwerk("ut", n, { let w = try u.klang(q); return (w.0, w.1 * hoehe / 64) }()) }   // SoundPitch, 64 ist unverändert
        for (n, q) in [("boom", "UnrealShare.General.Expl04"), ("nuke", "Botpack.WarExplo"), ("plasmahit", "Botpack.PulseExp"), ("shockhit", "UnrealShare.General.Expla02"), ("gelhit", "Botpack.GelHit"), ("bladehit", "UnrealI.BladeHit"), ("w_pkup", "UnrealShare.WeaponPickup"), ("am_pkup", "Botpack.AmmoPick"), ("ar_pkup", "Botpack.ArmorUT"), ("health", "Botpack.UTHealth"), ("bighealth", "Botpack.UTSuperHeal"), ("amp", "Botpack.AmpPickup"), ("tele", "UnrealShare.Teleport1"), ("gib", "Botpack.NewGib"),
                       ("jump", "MaleSounds.jump1"), ("land", "MaleSounds.land01"), ("death1", "MaleSounds.deathc1"), ("death2", "MaleSounds.deathc3"), ("death3", "MaleSounds.deathc4"), ("death4", "MaleSounds.deathc51"), ("death1b", "Botpack.BDeath1"), ("death2b", "Botpack.BDeath3"), ("death3b", "Botpack.BDeath4"), ("death4b", "Botpack.BDeath1"), ("pain1b", "Botpack.BInjur1"), ("pain2b", "Botpack.BInjur2"), ("pain3b", "Botpack.BInjur3"), ("pain4b", "Botpack.BInjur4"), ("jumpb", "Botpack.BJump1"), ("landb", "Botpack.Bland01"), ("death1c", "FemaleSounds.death1d"), ("death2c", "FemaleSounds.death2a"), ("death3c", "FemaleSounds.death3c"), ("death4c", "FemaleSounds.death42"), ("pain1c", "FemaleSounds.linjur2"), ("pain2c", "FemaleSounds.linjur3"), ("pain3c", "FemaleSounds.linjur4"), ("pain4c", "FemaleSounds.hinjur4"), ("jumpc", "FemaleSounds.Fjump1"), ("landc", "FemaleSounds.lland1"), ("pain1", "MaleSounds.injurL2"), ("pain2", "MaleSounds.injurL04"), ("pain3", "MaleSounds.injurM04"), ("pain4", "MaleSounds.injurH5")] { try klang("ut", n, u.klang(q)) }
        for (n, q) in [("door", "DoorsMod.md4start"), ("doorend", "DoorsMod.md4end"), ("lift", "DoorsMod.mlift6start"), ("liftend", "DoorsMod.mlift6end"), ("button", "Activates.start11"), ("pad", "UnrealI.BootJmp"), ("respawn", "Botpack.RespawnSound2"), ("quad", "Botpack.AmpFire"),
                       ("step1", "UnrealShare.stwalk1"), ("step2", "UnrealShare.stwalk2"), ("step3", "UnrealShare.stwalk3"), ("step4", "UnrealShare.stwalk1"), ("metal1", "UnrealI.metwalk1"), ("metal2", "UnrealI.metwalk2"), ("metal3", "UnrealI.metwalk3"), ("metal4", "UnrealI.metwalk1"),
                       ("splash", "UnrealShare.LSplash"), ("waterin", "UnrealShare.DSplash"), ("waterout", "UnrealShare.LSplash"), ("gasp", "MaleSounds.hgasp1"),
                       ("three", "Announcer.cd3"), ("two", "Announcer.cd2"), ("one", "Announcer.cd1"), ("prepare", "Announcer.prepare"), ("lead", "Announcer.takenlead"), ("lost", "Announcer.lostlead"), ("min1", "Announcer.cd1min"), ("min5", "Announcer.cd5min"), ("first", "Announcer.firstblood"),
                       ("multi1", "Announcer.doublekill"), ("multi2", "Announcer.multikill"), ("multi3", "Announcer.ultrakill"), ("multi4", "Announcer.monsterkill"),
                       ("spree1", "Announcer.killingspree"), ("spree2", "Announcer.rampage"), ("spree3", "Announcer.dominating"), ("spree4", "Announcer.unstoppable"), ("spree5", "Announcer.godlike"), ("headshot", "Announcer.headshot"), ("shell", "UnrealShare.shell2"), ("ampout", "Botpack.AmpOut"), ("rload", "UnrealShare.Loading"), ("rturn", "UnrealShare.BarrelMove"), ("gload", "UnrealI.GelLoad")] { try beiwerk("ut", n, u.klang(q)) }
    }
    /// Bilder der Figur in dieser Reihenfolge, 10 je Sekunde. cg_era.c kennt die Grenzen. Nach dem Treffer: rückwärts, links, rechts, schwimmen, fallen, dann die Tode
    static let figur = [("breath1l", 7), ("runlg", 6), ("runlgfr", 6), ("stilllgfr", 3), ("jumplgfr", 1), ("guthit", 1), ("backrun", 6), ("strafel", 6), ("strafer", 6), ("swimlg", 6), ("landlgfr", 1), ("dead1", 13), ("dead2", 12), ("dead3", 13)]
    static let lebend = 49   // so viele Bilder vor den Toden, länger hält die Figur keine Waffe
    static let spiel = 20   // so viele Bilder haben die Bewegung einer Waffe in der Ruhe und das Nachladen, siehe look_t in cg_era.c
    static let kuerzel = ["d", "q1", "q2", "q3", "ut", "duke", "u4", "tk", "h2", "et", "ef", "bl", "hl", "u1", "b2", "av", "si", "dx"]

    // MARK: Duke Nukem 3D

    private func blutBild(_ n: String) throws -> Bild { let z = n.split(separator: "p").compactMap { Int($0) }; guard let g = blut, let i = z.first else { throw ImportFehler(text: "Blood: picture \(n) is missing.") }; return try g.bild(i, farben: z.count > 1 ? z[1] : 0) }   // „112p6“: Bild 112 mit Farbtabelle 6
    private func dukeBild(_ n: String) throws -> Bild { guard let g = duke, let i = Int(n) else { throw ImportFehler(text: "Duke Nukem 3D: picture \(n) is missing.") }; return try g.bild(i) }
    /// Bildnummern aus dem Original (NAMES.H), Buchstaben zählen wie bei Doom die Bilder einer Folge.
    private func duke3d(_ g: Duke) throws {
        func buchstabe(_ i: Int) -> String { String(UnicodeScalar(65 + i)!) }
        func steht(_ n: Int) throws -> Bild { var b = try g.bild(n); b.oben += b.h - b.h / 2; return b }   // Figuren und Waren stehen auf ihrer Unterkante
        /// Jede Figur dazu in Rot (r…) und Blau (b…) für Capture the Flag
        func figur(_ n: String, _ b: Bild, spiegel: String? = nil, mass: (Float, Float)) throws {
            try bild("duke", n, b, welt: true, spiegel: spiegel, mass: mass)
            for t in Self.teams { try bild("duke", t.kurz + n, gefaerbt("duke", b) { c in c * 0.4 + t.ton * (0.3 * c.x + 0.59 * c.y + 0.11 * c.z) * 1.3 }, welt: true, spiegel: spiegel.map { t.kurz + $0 }, mass: mass) }
        }
        // Im Original ist Duke 46 Einheiten groß. Hier so groß wie sein Treffkasten, wie alle anderen auch.
        for (i, n) in [1405, 1425, 1430, 1435, 1440, 1450, 1455, 1465].enumerated() { for k in 0..<5 { try figur("PLAY\(buchstabe(i))\(k + 1)", steht(n + k), spiegel: (1...3).contains(k) ? "PLAY\(buchstabe(i))\(9 - k)" : nil, mass: (0.8, 0.69)) } }
        for (i, n) in [1511, 1512, 1513, 1514, 1515, 1518].enumerated() { var b = try steht(n); b.oben = b.h; try figur("DEAD\(buchstabe(i))0", b, mass: (0.8, 0.69)) }   // ohne den Versatz der Datei: Der hebt die Leiche im Original über den eingesunkenen Körper, hier hinge sie in der Luft
        // Zweite und dritte Figur: ein Pig Cop und ein Assault Trooper, so groß wie Duke. Bilder wie oben: Stehen, vier Schritte, Tritt, Sprung, Fall
        for (name, folge, tod) in [("PIG", [2030, 2000, 2005, 2010, 2015, 2030, 2000, 2010], [2055, 2056, 2057, 2058, 2059, 2060]), ("LIZ", [1700, 1680, 1685, 1690, 1695, 1700, 1720, 1720], [1730, 1731, 1732, 1733, 1734, 1734])] {
            let hoch = 0.69 * Float(try g.bild(1405).h) / Float(try g.bild(folge[0]).h)
            for (i, n) in folge.enumerated() { for k in 0..<5 { try figur("\(name)S\(buchstabe(i))\(k + 1)", steht(n + k), spiegel: (1...3).contains(k) ? "\(name)S\(buchstabe(i))\(9 - k)" : nil, mass: (hoch * 1.16, hoch)) } }
            for (i, n) in tod.enumerated() { try figur("\(name)D\(buchstabe(i))0", steht(n), mass: (hoch * 1.16, hoch)) }
        }
        for (n, k) in [("bullet", 952), ("blood", 2296)] { try marke("duke", n, g.bild(k)) }
        for (n, k) in [("SHLA", 2533), ("SHLB", 2535)] { try bild("duke", n + "A0", g.bild(k), welt: true, mass: (0.25, 0.25)) }
        for (i, n) in [2605, 2606, 2608, 2610, 2611].enumerated() { try bild("duke", "MISL\(buchstabe(0))\(i + 1)", g.bild(n), welt: true, spiegel: (1...3).contains(i) ? "MISLA\(9 - i)" : nil, mass: (0.5, 0.5)) }
        for (name, von, zahl, m) in [("BOOM", 1890, 21, 0.9), ("HITS", 2595, 4, 0.5), ("BLUD", 1620, 4, 0.5), ("FREZ", 1641, 3, 0.25), ("STAR", 1630, 6, 0.8), ("SHRK", 1646, 4, 0.5), ("GROW", 2448, 1, 0.5), ("SHRX", 1656, 8, 0.7)] as [(String, Int, Int, Float)] { for i in 0..<zahl { try bild("duke", "\(name)\(buchstabe(i))0", g.bild(von + i), welt: true, mass: (m, m)) } }
        for (i, n) in [2245, 2250, 2255, 2260, 2265].enumerated() { try bild("duke", "JIBS\(buchstabe(i))0", g.bild(n), welt: true, mass: (0.6, 0.6)) }
        for n in [21, 22, 23, 24, 25, 26, 27, 28, 29, 32, 37, 40, 41, 42, 44, 45, 46, 47, 49, 51, 52, 53, 54, 55, 100] { try bild("duke", "s\(n)", steht(n), welt: true, mass: n == 100 || n < 33 ? (0.55, 0.55) : (0.5, 0.5)) }
        try bild("duke", "s54k", steht(54), welt: true, mass: (0.25, 0.25))   // Splitter kennt Duke nicht, das ist seine Weste in klein
        for n in [2510, 2511, 2521, 2522, 2524, 2525, 2526, 2528, 2529, 2530, 2531, 2532, 2536, 2537, 2538, 2539, 2540, 2541, 2542, 2543, 2544, 2545, 2546, 2548, 2550, 2551, 2552, 2553, 2554, 2555, 2556, 2557, 2558, 2559, 2560, 2561, 2563, 2564, 2565, 2566, 2570, 2572, 2573, 2574, 2613, 2614, 2615, 2616, 2617, 2618, 2619, 2523] { try bild("duke", "v\(n)", g.bild(n), welt: false) }
        for (n, k) in [("BAR", 2462), ("KILLS", 2453), ("FACE", 2452)] { var b = try g.bild(k); b.links = 0; b.oben = 0; try bild("duke", n, b, welt: false) }
        for (n, k) in [("FACE2", 2030), ("FACE3", 1700)] { let kopf = try g.bild(k); try bild("duke", n, Self.teil(kopf, (kopf.w - 26) / 2, 0, 26, 26, auf: 26), welt: false) }
        for (n, k, zahl) in [("DIGI", 2472, 10), ("SMAL", 3010, 12)] { for i in 0..<zahl { var b = try g.bild(k + i); b.links = 0; b.oben = 0; try bild("duke", "\(n)\(i)", b, welt: false) } }
        for c in 33..<127 { if let b = try? g.bild(2822 + c - 33) { try bild("duke", "f\(c)", b, welt: false) } }
        try rundblick(g.himmel(89), "duke", "dukesky", breite: 1024, horizont: 190, brennweite: 163)
        for (n, q, schuss) in [("kickhit", "KICKHIT", true), ("pistol", "PISTOL", true), ("chaingun", "CHAINGUN", true), ("shotgun", "SHOTGUN7", true), ("shotcock", "SHOTGNCK", false), ("clipout", "CLIPOUT", false), ("clipin", "CLIPIN", false), ("rpg", "RPGFIRE", true), ("freeze", "CATFIRE", true), ("boom", "BOMBEXPL", false), ("bounce", "PBOMBBNC", false), ("shrinker", "SHRINKER", true), ("expander", "EXSHOT3B", true), ("shrink", "SHRINK", false), ("shrinkhit", "THUD", false), ("growhit", "DEEPFRY1", false), ("trip", "LSRBMBPT", false), ("tripon", "LSRBMBWN", false),
                               ("ricochet", "RICOCHET", false), ("get", "GETITM19", false), ("drink", "DRINK18", false), ("weapon", "WPNSEL21", false), ("atomic", "AHH04", false), ("tele", "TELEPORT", false), ("gib", "SQUISH", false), ("land", "LAND02", false),
                               ("pain1", "PAIN54", false), ("pain2", "PAIN68", false), ("pain3", "PAIN75", false), ("pain4", "PAIN93", false), ("death", "DMDEATH", false), ("pigpain", "PIGPN", false), ("pigdeath", "PIGDY", false), ("lizpain", "PREDPN", false), ("lizdeath", "PREDDY", false)] {   // Tonhöhen aus USER.CON, 1200 sind eine Oktave. shortcut: wo das Original würfelt, die Mitte; je Schuss andere, sobald die Engine Tonhöhen kann
            let hoehe = ["pistol": -32, "chaingun": -204, "shotgun": 256, "shotcock": 144, "rpg": -16, "freeze": 640, "weapon": 128, "clipin": 512, "lizpain": 350, "shrinker": -512, "expander": -32, "lizdeath": 200][n] ?? 0, w = try g.klang(q)
            try klang("duke", n, (w.0, Int(Double(w.1) * pow(2, Double(hoehe) / 1200))), schuss: schuss)
        }
        for (n, q) in [("door", "SLIDOOR"), ("lift", "GBELEV01"), ("liftend", "GBELEV02"), ("button", "SWITCH"), ("pad", "JETPAKON"), ("splash", "WETFEET"), ("waterin", "SPLASH"), ("gasp", "GASP"), ("quip1", "COOL01"), ("quip2", "GETSOM1A"), ("quip3", "GROOVY02"), ("quip4", "WANSOM4A"), ("quip5", "HAIL01")] { try beiwerk("duke", n, g.klang(q)) }
    }

    // MARK: Welt

    /// Schreibt für jede Textur der Map die Fassungen der anderen Ären und die Liste für den Tausch im Spiel.
    func welt(_ k: Einstellungen.Karte, _ w: Wad, _ p1: Paks, _ p2: Paks) throws {
        let map = k.id, heim = Self.kuerzel[k.heimat.rawValue]
        guard let tab = Self.tabelle(map) else { throw ImportFehler(text: "The texture table \(map).txt is missing from the app.") }
        var zeilen = try String(contentsOf: tab, encoding: .utf8).split(separator: "\n").filter { !$0.hasPrefix("#") }.map { $0.split(separator: "\t").map(String.init) }
        if k.heimat == .ut4 || k.heimat == .turok {   // eine Zeile je Textur, daraus wird eine je Zeichenart. Was durchscheint, bleibt in jeder Welt, wie es ist, nur Wasser und Glut nicht.
            let tabelle = Dictionary(zeilen.map { ($0[0], $0) }) { a, _ in a }
            zeilen = [(tabelle["textures/\(heim)/himmel"] ?? tabelle["textures/\(heim)/himmel_\(map)"])].compactMap { $0 } + u4Stoffe.sorted { $0.key < $1.key }.map { n, s in
                var z = tabelle[s.grund] ?? [s.grund, "keep"]; if s.art != .dicht, s.grund.range(of: "anubis-water|magmastu", options: .regularExpression) == nil { z = [n, "keep"] }; z += Array(repeating: "-", count: max(0, 6 + Self.kuerzel.count - z.count)); z[0] = n; z[2] = s.ecken ? "vx" : "lm"; z[3] = "*"; z[4] = "*"; z[5] = "*"
                if s.ecken { z[3] = "\(s.mass.x)"; z[4] = "\(s.mass.y)" }; return z }
        }
        if k.heimat == .et || k.heimat == .ef {   // ebenso, die Einrichtung (Panzer, Kisten, Lampen) bleibt in jeder Welt, wie sie ist
            let tabelle = Dictionary(zeilen.map { ($0[0], $0) }) { a, _ in a }
            zeilen = etStoffe.sorted { $0.key < $1.key }.compactMap { n, s in guard var z = tabelle[s.grund], s.dicht || s.himmel || z[1] == "water" else { return nil }; z[0] = n; z[2] = s.ecken ? "vx" : "lm"; return z }
        }
        // Quake 1 hat keine Texturdatei, die Texturen stecken in den Maps.
        func suche(_ p: Paks, _ spiel: Spiel) -> [String: Bild] {
            let gesucht = Set(zeilen.flatMap { Self.mass($0[6 + spiel.rawValue].replacingOccurrences(of: "!", with: "")).name.split(separator: "+").map(String.init) }).subtracting(["-"]); var da: [String: Bild] = [:]
            for n in p.inhalt.keys.sorted() where n.hasPrefix("maps/") && n.hasSuffix(".bsp") && da.count < gesucht.count {
                guard let b = try? p.lies(n) else { continue }; let o = b.i32(20)
                for i in 0..<max(0, b.i32(o)) { let q = b.i32(o + 4 + 4*i); if q >= 0, gesucht.contains(b.name(o + q, 16).lowercased()), let (s, bi) = try? miptex(b, o + q), da[s] == nil { da[s] = spiel == .hexen ? hd["h2"]?.hexenWand(bi, s, String(n.dropFirst(5).dropLast(4))) ?? bi : bi } }
            }
            return da
        }
        let q1 = suche(p1, .q1), h2 = hexen2.map { suche($0, .hexen) } ?? [:]; var eigene: [String: Bild] = [:]
        if k.heimat == .q1 || k.heimat == .hexen { let b = try (k.heimat == .q1 ? p1 : hexen2 ?? Paks()).lies("maps/\(map).bsp"), o = b.i32(20); for i in 0..<max(0, b.i32(o)) { let q = b.i32(o + 4 + 4*i); if q >= 0 { let (n, bi) = try miptex(b, o + q); eigene[Q1Karte.sauber(n, heim)] = hd[heim]?.hexenWand(bi, n, map) ?? bi } } }
        var eigenUt: [String: String] = [:]   // Name im Shader -> „Paket.Name“
        if let p = try unrealVon(k.heimat)?.paket(k.datei) { for i in p.importe.indices where p.importe[i].klasse.hasSuffix("Texture") { let v = p.voll(-i - 1); eigenUt[UTKarte.sauber(v, heim)] = v } }
        func grund(_ n: String) throws -> Bild {   // die Textur in ihrer eigenen Welt
            switch k.heimat {
            case .doom: let t = n.dropFirst("textures/doom/".count).uppercased(); return try doomWandHD(w, t.hasPrefix("F_") ? "~" + t.dropFirst(2) : t)
            case .ut, .unreal, .deusex: return try utWand(eigenUt[n] ?? n, maske: true, heim)
            case .duke: return try dukeBild(String(n.dropFirst("textures/duke/t".count)))
            case .blood: return try blutBild(String(n.dropFirst("textures/bl/t".count)))
            case .sin: guard let g = sin1, let s = sinStoffe[n] else { throw ImportFehler(text: "SiN: texture \(n) is missing.") }; return try g.swl(s.voll, maske: s.maske)
            case .blood2: guard let g = blut2 else { throw ImportFehler(text: "Blood II is not set up.") }; return try b2Wand(g, n, u4Stoffe[n]?.art)
            case .hl: guard let h = halb, let b = h.wand(n) else { throw ImportFehler(text: "Half-Life: texture \(n) is missing.") }; return b
            case .turok: guard let s = u4Stoffe[n] else { throw ImportFehler(text: "Turok 2: texture \(n) is missing.") }; return try tkWand(s.voll)
            case .ut4: guard let s = u4Stoffe[n] else { throw ImportFehler(text: "Unreal Tournament 2004: texture \(n) is missing.") }; return try u4Bild(s.voll, bis: 1024, maske: s.art == .maske, weich: s.art == .glas)
            case .q1, .hexen: guard let b = eigene[n] else { throw ImportFehler(text: "\(k.heimat.titel): texture \(n) is missing.") }; return b
            default: return try miptexWal(p2.lies(n + ".wal"))
            }
        }
        /// Helligkeit auf 15 % an das Original angleichen, damit keine Ära dunklere Ecken hat.
        func angleich(_ ziel: Float, _ hell: Float) -> Float { ziel > 0 && hell > 0 ? min(2.5, max(ziel * 0.85, min(ziel * 1.15, hell)) / hell) : 1 }
        var karte = ""; let nummer = Einstellungen.maps.firstIndex { $0.id == map } ?? 0   // jede Map hat ihren eigenen Stil, auch wenn zwei dieselbe Textur tragen
        for z in zeilen {
            guard z.count >= 9 else { throw ImportFehler(text: "Texture table: line \(z.first ?? "") is incomplete.") }
            let art = String(z[1].split(separator: "^")[0]), farbton = Self.teamton[String(z[1].suffix(2))] ?? "", lm = z[2] == "lm", lampe = art == "light" || art == "lamp"; var namen: [String] = []
            // Map aus Doom oder Quake: Maße und Helligkeit liefert die Textur selbst, sie bekommt hier auch ihren eigenen Shader.
            let selbst = z[3] == "*" || k.heimat == .ut4 || k.heimat == .turok, eigen = selbst && art != "sky" ? try grund(z[0]) : nil
            let gitter = z[0].range(of: Self.gitter, options: .regularExpression) != nil, eigenText = { try eigen.map { try self.eigenShader(heim, z[0], art, $0, self.u4Stoffe[z[0]], self.u4Stoffe[z[0]]?.voll ?? eigenUt[z[0]]) } }
            if selbst, erledigt["shader " + z[0]] == nil { erledigt["shader " + z[0]] = "1"; let inhalt: String = try eigenText() ?? himmel(heim == "q2" ? (map == "q2ctf5" ? "q2" : "unit1_") : ["ut", "u4", "u1", "b2", "dx"].contains(heim) ? map : heim == "tk" ? "tksky" : heim == "hl" ? "hl" + z[0].dropFirst("textures/hl/himmel_".count) : heim, k.heimat == .q1 || k.heimat == .hexen ? grund(z[0]) : nil); shader += "\(z[0])\n{\n\(inhalt)}\n" }
            let breite: Float = Float(z[3]) ?? eigen?.weltW ?? 0, hoehe: Float = Float(z[4]) ?? eigen?.weltH ?? 0, ziel: Float = Float(z[5]) ?? eigen?.helligkeit(pal[heim]!) ?? 0
            let l = z.count > 6 + Self.kuerzel.count ? z[6 + Self.kuerzel.count].split(separator: ":").compactMap { Float($0) } : [], lage = l.count == 4 ? l : [1, 0, 1, 0]
            for ((e, da), quelle) in zip(zip(Self.kuerzel, Spiel.allCases.map(daten.spiele.contains)), z[6...]) {
                let motiv = quelle.hasSuffix("!"), (quelle, fest, kontrast) = Self.mass(motiv ? String(quelle.dropLast()) : quelle)
                if gitter, da, e != heim, let eigen, let text = try eigenText() {   // Form und Helligkeit bleiben, damit jeder gleich viel hindurch sieht. Nur das Metall ist das der Ära.
                    let alt = Self.eigenBild(heim, z[0]), neu = "gen/\(e)/tex/\(alt.split(separator: "/").last!)", sh = "gen/\(e)/w/\(nummer)/\(z[0].split(separator: "/").suffix(2).joined(separator: "_"))"
                    if erledigt[neu] == nil { erledigt[neu] = neu; try schreib(neu, eigen.getoent(pal[heim]!, Self.gitterTon[e]!).tga(Unreal.palette, mal: Self.fein(heim) ? 1 : 4).0) }
                    shader += "\(sh)\n{\n\(text.replacingOccurrences(of: alt, with: neu))}\n"; namen.append(sh); continue
                }
                if quelle == "-" || !da { namen.append("-"); continue }
                if e == "q3", art == "sky" { namen.append("textures/" + quelle); continue }
                let teile = quelle.hasPrefix("+") ? quelle.split(separator: "+").map(String.init) : [], stoff = teile.count == 3 ? teile[1] : quelle   // selbst gebaut, siehe Bauform
                let rein = teile.count == 3 ? teile.map { String($0.split(whereSeparator: { "./".contains($0) }).last!) }.joined(separator: "_").lowercased() : quelle.replacingOccurrences(of: "~", with: "").replacingOccurrences(of: "*", with: "").replacingOccurrences(of: "/", with: "_").replacingOccurrences(of: " ", with: "-").lowercased() + (kontrast < 1 ? "_k\(Int(kontrast * 100))" : "")
                let sh = "gen/\(e)/w/\(nummer)/\(z[0].split(separator: "/").suffix(2).joined(separator: "_"))"; namen.append(sh)
                shader += "\(sh)\n{\n"
                if art == "sky", e == "et" { shader += try stoffE(wolf!, quelle, .karte).text + "}\n"; continue }
                if art == "sky" { shader += try himmel(e == "ut" || e == "u1" ? "space1" + e : ["u4", "ef", "b2", "dx"].contains(e) ? quelle : e == "tk" ? "tksky" : e == "av" ? "avsky" : e, e == "h2" ? h2[quelle] : q1[quelle]) + "}\n"; continue }
                if art == "flame" { shader += " cull disable\n surfaceparm nolightmap\n {\n  animMap 9 " + (0..<8).map { "gen/d/tex/fire\($0).tga" }.joined(separator: " ") + "\n  alphaFunc GE128\n  depthWrite\n }\n}\n"; continue }
                if art == "portal" {
                    let ton = z[1].hasSuffix("^r") ? V3(1, 0.16, 0.1) : z[1].hasSuffix("^b") ? V3(0.2, 0.35, 1) : V3(0.1, 0.9, 0.7), grob = ["d", "q1", "q2", "duke", "h2", "bl"].contains(e), d = "gen/\(e)/tex/portal_\(Int(ton.x * 10)).tga"
                    if erledigt[d] == nil { erledigt[d] = d; try schreib(d, Self.wirbel(["q3", "et", "ef"].contains(e) ? nil : lade(quelle), pal[e], ton, grob ? 64 : 256).tga(Unreal.palette, mal: grob ? 4 : 1).0) }
                    shader += Self.portal(d, wirbel: true, flach: z[0].hasPrefix("textures/u1/")) + "}\n"; continue
                }
                if e == "q3" || e == "et" || e == "ef" {   // Name:Einheiten je Wiederholung:Helligkeit[:Farbe]
                    let t = (frei != nil && e == "q3" ? OpenArena.stoff(quelle) : quelle).split(separator: ":"), je = t.count > 1 ? Float(t[1]) ?? 0 : 0, hell = t.count > 2 ? Float(t[2]) ?? 0 : 0, pfad = "textures/\(t[0])"
                    var hoch = je, bild = pfad + ".tga"
                    if e != "q3" { guard let w = e == "et" ? wolf : trek, let d = w.bild(pfad), let b = try kopieE(w, pfad) else { throw ImportFehler(text: "\(e): texture \(pfad) is missing.") }; bild = b; let m = Wolf.groesse(try w.lies(d)); hoch = je * Float(m.1) / Float(max(1, m.0)) }
                    let skala = je > 0 ? Self.raster(breite, hoehe, je, hoch, lage, motiv).text : ""
                    if e != "q3", art == "water" || art == "lava" {   // Fels in Glut- oder Giftfarbe, Wasser doppelt so hell: In Wolfenstein ist es fast schwarz, in Elite Force ohne Farbe fast weiß
                        let c = t.count > 3 ? String(t[3]) : "1 1 1", stufe = " {\n  map \(bild)\n\(skala)"
                        shader += " surfaceparm \(art)\n surfaceparm nolightmap\n\(stufe)  tcMod turb 0 0.05 0 0.1\n  rgbGen const ( \(c) )\n }\n\(stufe)  tcMod scroll 0.02 0.03\n  blendFunc add\n  rgbGen const ( \(c) )\n }\n}\n"; continue
                    }
                    if art == "water" || art == "lava" { shader += " surfaceparm \(art)\n surfaceparm nolightmap\n {\n  map textures/\(t[0]).tga\n\(skala)  tcMod turb 0 0.05 0 0.1\n }\n}\n"; continue }
                    // Die Engine liest das Bild selbst, die Helligkeit gleicht darum eine zweite Stufe an: Ergebnis = 2 x Bild x Wert.
                    let stufe = Self.heller(angleich(ziel, hell)) + farbton
                    shader += " {\n  map \(bild)\n\(skala)  rgbGen \(lm || lampe ? "identity" : "exactVertex")\n }\n\(stufe)\(lm && !lampe ? Self.lichtkarte : "")}\n"; continue
                }
                func lade(_ q: String) throws -> Bild {
                    if q.hasPrefix("+") { return try gebaut[e + q] ?? { guard teile.count == 3, let f = Bauform(rawValue: teile[0]) else { throw ImportFehler(text: "Texture table: \(q) is unknown.") }
                        let b = try f.bild(Self.fein(e) ? 512 : 128, lade(teile[1]), lade(teile[2]), pal[e]!); gebaut[e + q] = b; return b }() }
                    if e == "d" { return try doomWandHD(w, q) }
                    if e == "q1" { guard let b = q1[q] else { throw ImportFehler(text: "Quake 1: texture \(q) is missing.") }; return b }
                    if e == "h2" { guard let b = h2[q] else { throw ImportFehler(text: "Hexen II: texture \(q) is missing.") }; return b }
                    if e == "ut" || e == "u1" || e == "dx" { return try utWand(q, e) }
                    if e == "duke" { return try dukeBild(q) }
                    if e == "bl" { return try blutBild(q) }
                    if e == "hl" { guard let b = halb?.wand(q) else { throw ImportFehler(text: "Half-Life: texture \(q) is missing.") }; return b }
                    if e == "b2" { guard let g = blut2 else { throw ImportFehler(text: "Blood II is not set up.") }; return try b2Wand(g, "textures/b2/" + q) }
                    if e == "av" { return try avWand(q) }
                    if e == "si" { guard let g = sin1 else { throw ImportFehler(text: "SiN is not set up.") }; return try g.swl(q) }
                    if e == "tk" { return try tkWand(q) }
                    if e == "u4" {   // die Maps von UT2004 zeigen große Texturen meist auf halber Größe
                        var b = try u4Bild(q, bis: 1024); while max(b.weltW, b.weltH) > 512 * UT4Karte.mass { b.weltW /= 2; b.weltH /= 2 }; return b
                    }
                    return try miptexWal(p2.lies("textures/\(q).wal"))
                }
                var b = try lade(quelle); if fest > 0 { b.weltH *= fest / b.weltW; b.weltW = fest }
                if kontrast < 1 { guard Self.fein(e) else { throw ImportFehler(text: "Texture table: \(quelle) cannot be softened in \(e).") }; b = b.gedaempft(kontrast) }
                if e == "tk", art == "water" { b = b.nahtlos }
                let hell = hd[e]?.helligkeit(b, pal[e]!) ?? b.helligkeit(pal[e]!)   // HD-Pakete sind oft heller als das Original
                let f = art == "water" ? min(2, max(1, 60 / max(1, hell))) : angleich(ziel, hell), gleich = (Self.fein(e) || b.hd != nil) && art != "water" && art != "lava", stufe = gleich ? 1 : (f * 10).rounded() / 10   // große Bilder nur einmal und Dateien des Spielers unverändert schreiben, die Helligkeit macht der Shader
                func datei(_ b: Bild, _ n: String) throws -> String {
                    let d = "gen/\(e)/tex/\(n)_\(Int(stufe * 10))"; if erledigt[d] == nil { erledigt[d] = d; try schreibBild(e, d, b, mal: Self.fein(e) ? 1 : 4, faktor: stufe) }; return d + ".tga"
                }
                let r = Self.raster(breite, hoehe, b.weltW, b.weltH, lage, motiv)
                let masse = art == "fit" && e == "d" && quelle.hasPrefix("CRATE") ? "  tcMod scale 1 0.5\n" : art == "fit" || art == "lamp" ? "" : r.text   // in Doom stehen zwei Kisten übereinander in einem Bild
                if art == "lava" {
                    let karteLava = e == "d" ? "animMap 4.4 " + (try (1...4).map { try datei(lade("~LAVA\($0)"), "lava\($0)") }.joined(separator: " ")) : "map " + (try datei(b, rein))
                    shader += " cull disable\n surfaceparm nolightmap\n surfaceparm lava\n {\n  \(karteLava)\n\(masse)\(e == "d" ? "" : "  tcMod turb 0 0.1 0 0.15\n")\(e == "dx" ? "  rgbGen const ( 1 0.4 0.1 )\n }\n {\n  \(karteLava)\n\(masse)  tcMod turb 0 0.1 0 0.15\n  blendFunc add\n  rgbGen const ( 1 0.3 0.05 )\n" : "") }\n}\n"; continue   // Deus Ex hat keine Lava, dort glüht Fels
                }
                if art == "water" {
                    if e == "av" {   // Name:Farbe. Aliens versus Predator zeigt auf Wasser nur eine Spiegelung, die auf großen Flächen Schlieren zieht. Darum eine seiner Strukturen, blau oder grün gefärbt
                        let c = quelle.split(separator: ":").last!, stufe = " {\n  map \(try datei(b, String(rein.prefix { $0 != ":" })))\n\(masse)"
                        shader += " surfaceparm water\n surfaceparm nolightmap\n\(stufe)  tcMod turb 0 0.1 0 0.15\n  rgbGen const ( \(c) )\n }\n\(stufe)  tcMod scroll 0.02 0.03\n  blendFunc add\n  rgbGen const ( \(c) )\n }\n}\n"; continue
                    }
                    let bild = try ["~FWATER1": 4, "~NUKAGE1": 3, "BFALL1": 4][quelle].map { n in "animMap 4.4 " + (try (1...n).map { try datei(lade(String(quelle.dropLast()) + "\($0)"), "\(rein.dropLast())\($0)") }.joined(separator: " ")) } ?? "map " + (try datei(b, rein))
                    shader += " surfaceparm water\n surfaceparm nolightmap\n {\n  \(bild)\n\(masse)\(e == "d" ? "" : "  tcMod turb 0 0.1 0 0.15\n") }\n}\n"; continue
                }
                if art == "cloth" { shader += " cull disable\n deformVertexes wave 100 sin 0 3 0 .7\n" }
                shader += " {\n  map \(try datei(b, rein))\n\(masse)  rgbGen \(lm || lampe ? "identity" : "exactVertex")\n }\n"
                if !masse.isEmpty { shader += try struktur(e, stoff, stoff == quelle ? b : lade(stoff), r.x * b.weltW, r.y * b.weltH) }
                if gleich { shader += Self.heller(f) }; shader += farbton
                if lm && !lampe { shader += Self.lichtkarte }
                shader += "}\n"
            }
            karte += "\(z[0]) \((namen + Array(repeating: "-", count: Self.kuerzel.count)).prefix(Self.kuerzel.count).joined(separator: " "))\n"
        }
        try schreib("gen/\(map).txt", Bytes(karte.utf8))
    }
    private func b2Wand(_ g: Blut2, _ n: String, _ art: Unreal.Mischung? = nil) throws -> Bild {
        let haut = "SKINS/WORLDOBJECTS/" + n.split(separator: "/").last!.uppercased() + ".DTX", d = Blood2Karte.datei(n)
        return try g.dtx(g.hat(d) ? d : haut, art == .maske ? .loch : art == .glas ? .deck : .farbe)
    }
    /// Pfad ohne graphics und Endung. Ein Bildpunkt misst im Original meist etwa eine Einheit
    private func avWand(_ n: String) throws -> Bild {
        guard let g = avp1 else { throw ImportFehler(text: "Aliens versus Predator is not set up.") }; return try g.rim(String(n.prefix { $0 != ":" }))
    }
    /// „Datei|Nummer“ oder der Name der Textur, dazu die Größe in Einheiten der Map
    private func tkWand(_ n: String) throws -> Bild {
        let w = (n.contains("|") ? n : turok2?.stoffe[n] ?? n).split(separator: "|"); guard let t = turok2, w.count > 1, let i = Int(w[1]) else { throw ImportFehler(text: "Turok 2: texture \(n) is missing.") }
        let s = try t.satz(String(w[0])); let f = w.count > 2 ? Int(w[2], radix: 16) ?? 0xffffff : 0xffffff; var b = try t.bild(s, i, farbe: V3(max(25, Float(f >> 16)), max(25, Float(f >> 8 & 255)), max(25, Float(f & 255))) / 255); b.weltW *= 2; b.weltH *= 2; return b   // im Original misst ein Bildpunkt etwa zwei Einheiten
    }
    private static func eigenBild(_ e: String, _ n: String) -> String { "gen/\(e)/tex/\(n.split(separator: "/").suffix(2).joined(separator: "_"))_nativ.tga" }
    /// Gitter, Zäune und Leitern der Maps und die Farbe des Metalls in jeder Ära
    private static let gitter = "doom/mid(bars|grate)|duke/t(595|913|1059)$|ut/decayeds_(dmesh|t-grate)|u1/(decayeds_dmesh|nalicast_nmesh)|b2/greys/(fence4|ladder4)|tk/ladder|u4/.*_(grt|grating)"
    private static let gitterTon: [String: V3] = ["d": V3(42, 36, 30), "q1": V3(42, 28, 17), "q2": V3(35, 39, 27), "q3": V3(44, 29, 22), "ut": V3(31, 36, 44), "duke": V3(40, 40, 40), "u4": V3(39, 38, 29), "tk": V3(29, 37, 22), "h2": V3(48, 36, 16), "et": V3(38, 31, 25), "ef": V3(43, 44, 48), "bl": V3(40, 34, 30), "hl": V3(40, 38, 33), "u1": V3(42, 34, 26), "b2": V3(38, 33, 29), "av": V3(34, 40, 38), "si": V3(36, 37, 40), "dx": V3(33, 35, 40)]
    /// Textur in ihrer eigenen Welt. Quake 2 zeichnet Texturen doppelt so hell wie Quake 3, das steckt schon im Licht der Map.
    private func eigenShader(_ e: String, _ n: String, _ art: String, _ b: Bild, _ s: UT4Karte.Stoff? = nil, _ voll: String? = nil) throws -> String {
        let d = Self.eigenBild(e, n); try schreibBild(e, String(d.dropLast(4)), b, mal: Self.fein(e) ? 1 : 4, faktor: e == "q2" && (art == "water" || art == "lamp") ? 1.6 : 1)
        if e == "si", let s = sinStoffe[n], s.deck < 1 || s.voll.contains("envmap") {   // Glas und Wasser lassen durchscheinen, Feuer leuchtet, die Fläche im Teleporter spiegelt
            let feuer = s.voll.contains("fire"), nass = art == "water"
            return " cull disable\n surfaceparm nolightmap\n surfaceparm trans\n\(nass ? " surfaceparm water\n" : "") {\n  map \(d)\n\(s.voll.contains("envmap") ? "  tcGen environment\n" : "")\(nass || feuer ? "  tcMod turb 0 0.1 0 0.15\n" : "")\(feuer ? "  tcMod scroll 0 0.8\n  blendFunc add\n" : "  blendFunc blend\n  alphaGen const \(s.deck)\n") }\n"
        }
        if art == "water" || art == "lava" { return " surfaceparm \(art)\n surfaceparm nolightmap\n {\n  map \(d)\n  tcMod turb 0 0.1 0 0.15\n }\n" }
        if art == "flame", let g = blut2 {   // eigene Flamme von Blood II, die Engine kann acht Bilder je Folge
            let q = try (0..<7).map { i in let n = "gen/b2/tex/flamme\(i).tga"; try schreib(n, g.dtx(String(format: "SPRITETEXTURES/FIRE20%02d.DTX", 2 * i + 1), .licht).tga(Unreal.palette, mal: 1).0); return n }
            return " cull disable\n surfaceparm nolightmap\n surfaceparm trans\n deformVertexes autosprite2\n {\n  animMap 7.5 \(q.joined(separator: " "))\n  blendFunc add\n }\n"
        }
        if art == "portal" { return Self.portal(d, wirbel: false, flach: e == "u1") }
        if let s, art != "lamp" {   // UT2004: Bauteile tragen ihr Licht in den Ecken
            let licht = s.ecken ? "exactVertex" : "identity", ende = s.ecken ? "" : " {\n  map $lightmap\n  rgbGen identity\n  blendFunc filter\n\(s.art == .maske ? "  depthFunc equal\n" : "") }\n"
            switch s.art {
            case .dicht: return " {\n  map \(d)\n  rgbGen \(licht)\n }\n" + (try struktur(e, voll, b, b.weltW, b.weltH)) + ende
            case .maske: return " cull disable\n {\n  map \(d)\n  alphaFunc GE128\n  depthWrite\n  rgbGen \(licht)\n }\n" + ende
            case .glas: return " cull disable\n surfaceparm nolightmap\n surfaceparm trans\n {\n  map \(d)\n  blendFunc blend\n  rgbGen \(s.ecken ? licht : "identityLighting")\n }\n"
            case .licht: return " cull disable\n surfaceparm nolightmap\n surfaceparm trans\n {\n  map \(d)\n  blendFunc add\n }\n"
            }
        }
        if e == "ut" || e == "u1" || e == "dx", art == "keep" { return " cull disable\n surfaceparm nolightmap\n surfaceparm trans\n {\n  map \(d)\n  blendFunc add\n }\n" }   // Lichtflecken
        if art == "mask" { return " cull disable\n {\n  map \(d)\n  alphaFunc GE128\n  depthWrite\n  rgbGen identity\n }\n {\n  map $lightmap\n  rgbGen identity\n  blendFunc filter\n  depthFunc equal\n }\n" }
        return " {\n  map \(d)\n  rgbGen identity\n }\n\(art == "lamp" ? "" : try struktur(e, voll, b, b.weltW, b.weltH) + Self.lichtkarte)"
    }
    /// Zweite Stufe mit der feinen Struktur der Unreal-Spiele. Auf mittleres Grau gebracht ändert sie die Helligkeit nicht, und in der Ferne mitteln die Mipmaps sie weg.
    private func struktur(_ e: String, _ n: String?, _ b: Bild, _ breite: Float, _ hoehe: Float) throws -> String {
        guard ["ut", "u4", "u1", "dx"].contains(e), let n, let s = try (e == "ut" ? unreal : e == "u1" ? unreal1 : e == "dx" ? dx1 : unreal4)?.detail(n) else { return "" }
        let d = e != "u4" ? try utBild(s.name, e) : try u4Bild(s.name), datei = "gen/\(e)/tex/detail_\(s.name.split(separator: ".").last!.lowercased()).tga"
        if erledigt[datei] == nil { erledigt[datei] = datei; try schreib(datei, d.tga(pal[e]!, mal: 1, faktor: 127.5 / max(1, d.helligkeit(pal[e]!))).0) }
        let x = s.mal > 0 ? breite / b.weltW * s.mal : breite / d.weltW, y = s.mal > 0 ? hoehe / b.weltH * s.mal : hoehe / d.weltH
        return " {\n  map \(datei)\n  detail\n  blendFunc GL_DST_COLOR GL_SRC_COLOR\n  rgbGen identity\n  tcMod scale \(x) \(y)\n }\n"
    }
    /// „Name=Breite%Kontrast“ aus der Tabelle: feste Breite einer Wiederholung in Einheiten statt der eigenen (0), Kontrast in Prozent
    static func mass(_ q: String) -> (name: String, breite: Float, kontrast: Float) {
        guard let i = q.lastIndex(of: "=") else { return (q, 0, 1) }; let t = q[q.index(after: i)...].split(separator: "%")
        return (String(q[..<i]), t.first.flatMap { Float($0) } ?? 0, t.count > 1 ? (Float(t[1]) ?? 100) / 100 : 1)
    }
    /// Passt die Wiederholung in das Raster der Map ein: Größen in Einheiten, `lage` = größtes Motiv und Anfang je Achse in Wiederholungen des Originals.
    /// Ein Motiv geht in die Flächen der Map auf und wird nirgends angeschnitten. Alles andere behält seine Größe und beginnt nur auf derselben Kante.
    static func raster(_ breite: Float, _ hoehe: Float, _ b: Float, _ h: Float, _ lage: [Float], _ motiv: Bool) -> (text: String, x: Float, y: Float) {
        func weite(_ natur: Float, _ platz: Float) -> Float {   // Länge einer Wiederholung, gemessen in der des Originals
            let reihe: [Float] = [0.0625, 0.125, 0.25, 0.5, 1], nah = { (r: [Float]) in r.min { abs(log2($0 / natur)) < abs(log2($1 / natur)) }! }
            if !motiv || platz < natur / 6 { return nah(reihe + [2, 4, 8, 16]) }   // auf so schmale Flächen passt kein ganzes Motiv
            return platz < 1 ? platz / max(1, (platz / natur).rounded()) : nah(reihe + (1...8).map(Float.init).filter { platz.truncatingRemainder(dividingBy: $0) == 0 })
        }
        let nx = b / max(1, breite), ny = h / max(1, hoehe); var x = weite(nx, lage[0]), y = weite(ny, lage[2])
        if x / nx < y / ny { y = weite(ny * x / nx, lage[2]) } else { x = weite(nx * y / ny, lage[0]) }   // die engere Achse gibt die Größe vor, sonst würde das Bild verzerrt
        func rest(_ v: Float) -> Float { v - v.rounded(.down) }
        return ("  tcMod transform \(1 / x) 0 0 \(1 / y) \(rest(-lage[1] / x)) \(rest(-lage[3] / y))\n", 1 / x, 1 / y)
    }
    /// Wurmloch eines Teleporters aus UT99, es dreht sich immer zum Betrachter. In den anderen Ären kreisen zwei Wirbel gegeneinander.
    /// `flach`: Rückwand eines Warp-Tors aus Unreal, dahinter liegt nichts mehr.
    private static func portal(_ bild: String, wirbel: Bool, flach: Bool) -> String {
        func stufe(_ mehr: String) -> String { " {\n  clampmap \(bild)\n  blendFunc add\n\(mehr) }\n" }
        return (flach ? " surfaceparm nolightmap\n {\n  map $whiteimage\n  rgbGen const ( 0 0 0 )\n }\n" : " cull disable\n surfaceparm nolightmap\n surfaceparm trans\n deformVertexes autosprite\n") + (wirbel ? stufe("  tcMod rotate 80\n") + stufe("  tcMod stretch sin 0.85 0.08 0 0.4\n  tcMod rotate -50\n  rgbGen wave sin 0.6 0.2 0 0.7\n") : stufe("  rgbGen wave sin 0.9 0.1 0 0.7\n") + stufe("  tcMod rotate 40\n"))
    }
    /// Spirale in der Farbe des Teams, gezeichnet aus der Helligkeit einer Textur der Ära. Ohne Textur bleiben die glatten Arme.
    private static func wirbel(_ b: Bild?, _ pal: Bytes?, _ ton: V3, _ n: Int) -> Bild {
        var z = Bild(n, n)
        for y in 0..<n { for x in 0..<n {
            let qx = (Float(x) + 0.5) / Float(n) * 2 - 1, qy = (Float(y) + 0.5) / Float(n) * 2 - 1, r = (qx * qx + qy * qy).squareRoot(), w = atan2(qy, qx) / (2 * Float.pi); var korn: Float = 0.8
            if let b, let pal {
                let u = w * 2 + r * 1.5, v = r * 1.5, i = Int((v - v.rounded(.down)) * Float(b.h - 1)) * b.w + Int((u - u.rounded(.down)) * Float(b.w - 1)), p = Int(max(0, b.px[i])) * 3
                korn = min(1, 0.35 + (Float(pal[p]) + Float(pal[p + 1]) + Float(pal[p + 2])) / 300)
            }
            let dreh: Float = 3 * w + 2.4 * r.squareRoot(), arm: Float = 0.5 + 0.5 * sin(2 * Float.pi * dreh), rand: Float = max(0, min(1, (1 - r) * 4)), innen: Float = max(0, 1 - r * 2.6)
            let licht: Float = (0.2 + 0.8 * arm) * korn * rand, f: V3 = ton * licht + V3(repeating: innen * innen)
            func kanal(_ c: Float) -> Int { Int(min(1, c) * 255) }
            z.px[y * n + x] = r < 1 ? Unreal.farbe(kanal(f.x), kanal(f.y), kanal(f.z)) : 0
        } }
        return z
    }
    /// Capture the Flag: Rote und blaue Wände der Map bleiben in jeder Welt rot und blau, in der Tabelle steht dafür ^r oder ^b hinter der Art
    private static let teamton = ["^r": "0.8 0.27 0.22", "^b": "0.24 0.38 0.85"].mapValues { " {\n  map $whiteimage\n  blendFunc GL_DST_COLOR GL_SRC_COLOR\n  rgbGen const ( \($0) )\n }\n" }
    private static func heller(_ faktor: Float) -> String {
        let f = min(2, faktor) / 2; return abs(f - 0.5) > 0.025 ? " {\n  map $whiteimage\n  blendFunc GL_DST_COLOR GL_SRC_COLOR\n  rgbGen const ( \(f) \(f) \(f) )\n }\n" : ""
    }
    private static let lichtkarte = " {\n  map $lightmap\n  rgbGen identity\n  blendFunc filter\n }\n"

    /// Rechnet eine Map in das Format von Quake 3 um. Dessen eigene Maps liest die Engine direkt.
    func karte(_ k: Einstellungen.Karte, _ w: Wad, _ p1: Paks, _ p2: Paks) throws {
        let b: Bytes
        switch k.heimat {
        case .doom: b = try DoomKarte(w, k.id.uppercased()) { let b = try doomWand(w, $0); return (b.w, b.h) }.alsQ3()
        case .q1: b = try Q1Karte(p1.lies("maps/\(k.id).bsp")).alsQ3()
        case .hexen: guard let p = hexen2 else { return }; b = try Q1Karte(p.lies("maps/\(k.id).bsp"), hexen: true).alsQ3()
        case .q2: var q = try Q2Karte(p2.lies("maps/\(k.id).bsp")) { let b = try self.miptexWal(p2.lies($0 + ".wal")); return (b.w, b.h) }; b = try q.alsQ3()
        case .q3, .avp: return
        case .ut4:
            guard let u = unreal4 else { return }; let (karte, seiten, stoffe) = try UT4Karte(u.paket(k.datei), u, k.id).alsQ3(); b = karte; u4Stoffe = stoffe
            for (s, h) in zip(["rt", "lf", "bk", "ft", "up", "dn"], seiten ?? []) { try schreib("gen/env/\(k.id)_\(s).tga", h.tga(Unreal.palette, mal: 1).0) }
        case .turok: guard let t = turok2 else { return }; var m = try TurokKarte(t, k.datei); m.himmel = Self.tabelle(k.id).flatMap { try? String(contentsOf: $0, encoding: .utf8).contains("textures/tk/himmel") } ?? false; (b, u4Stoffe) = try m.alsQ3()
        case .duke, .blood: guard let g = k.heimat == .duke ? duke : blut else { return }; b = try DukeKarte(g, k.id.uppercased()).alsQ3()
        case .hl: guard let h = halb else { return }; b = try h.karte(k.id).alsQ3()
        case .blood2:
            guard let g = blut2 else { return }; let (karte, seiten, stoffe) = try Blood2Karte(g.lies("WORLDS/MULTI/\(k.datei).DAT"), g, k.id, k.titel).alsQ3(); b = karte; u4Stoffe = stoffe
            for (s, h) in zip(["rt", "lf", "bk", "ft", "up", "dn"], seiten ?? []) { try schreib("gen/env/\(k.id)_\(s).tga", h.tga(Unreal.palette, mal: 1).0) }
        case .et:
            guard let p = wolf else { return }; var m = try EtKarte(p, k.id, k.titel); b = try m.alsQ3(); etStoffe = [:]
            for (n, (voll, ecken)) in m.stoffe.sorted(by: { $0.key < $1.key }) {
                let s = try stoffE(p, voll, ecken ? .ecken : .karte); etStoffe[n] = (EtKarte.name(voll, ecken: false), ecken, s.dicht, s.himmel); if erledigt["shader " + n] == nil { erledigt["shader " + n] = "1"; shader += "\(n)\n{\n\(s.text)}\n" }
            }
        case .ef:
            guard let p = trek else { return }; var m = try Ef2Karte(p, k.id, k.titel); b = try m.alsQ3(); etStoffe = [:]; let himmel = "textures/ef/himmel_\(k.id)"
            for (n, (voll, ecken)) in m.stoffe.sorted(by: { $0.key < $1.key }) {
                let s = try stoffE(p, voll, ecken ? .ecken : .karte); etStoffe[n] = (Ef2Karte.name(voll, ecken: false), ecken, s.dicht, false); if erledigt["shader " + n] == nil { erledigt["shader " + n] = "1"; shader += "\(n)\n{\n\(s.text)}\n" }
            }
            try rundbildEf(p, m, "gen/env/\(k.id)"); etStoffe[himmel] = (himmel, false, true, true); shader += "\(himmel)\n{\n surfaceparm sky\n surfaceparm noimpact\n surfaceparm nolightmap\n skyParms gen/env/\(k.id) - -\n}\n"
        case .sin:
            guard let g = sin1 else { return }; var m = try SinKarte(g, k.id); b = try m.alsQ3 { n, bau, d in try modell("si", n, bau, [(d.shader, g.tga(d.haut))]) }; sinStoffe = m.stoffe
        case .ut, .unreal, .deusex:
            guard let u = unrealVon(k.heimat) else { return }; let (karte, seiten) = try UTKarte(u.paket(k.datei), u, k.id, Self.kuerzel[k.heimat.rawValue]).alsQ3 { n, m, lage in if erledigt["deko " + n] == nil { erledigt["deko " + n] = n; try dxModell(n, m, [lage]) } }; b = karte
            for (s, h) in zip(["rt", "lf", "bk", "ft", "up", "dn"], seiten ?? []) { try schreib("gen/env/\(k.id)_\(s).tga", h.tga(Unreal.palette, mal: 1).0) }
        }
        try schreib("maps/\(k.id).bsp", b)
    }
    /// Wegpunkte für die Bots, alle Maps gleichzeitig. Jede rechnet in ihrem Ordner, weil bspc immer in dieselbe Protokolldatei schreibt.
    func botwege(_ maps: [Einstellungen.Karte]) throws {
        let fm = FileManager.default, ordner = ziel.appending(path: "maps")
        #if os(WASI)   // WebAssembly startet keine Programme: bspc läuft danach im Starter
        for k in maps {
            let hier = ziel.appending(path: "aas-\(k.id)"); try fm.createDirectory(at: hier, withIntermediateDirectories: true)
            try Data(contentsOf: ordner.appending(path: "\(k.id).bsp")).write(to: hier.appending(path: "\(k.id).bsp"))
        }
        #else
        let laeufe = try maps.map { k in
            let hier = ziel.appending(path: "aas-\(k.id)"), t = Process(); try fm.createDirectory(at: hier, withIntermediateDirectories: true)
            try fm.copyItem(at: ordner.appending(path: "\(k.id).bsp"), to: hier.appending(path: "\(k.id).bsp"))
            t.executableURL = Bundle.main.executableURL?.deletingLastPathComponent().appending(path: "bspc")
            t.currentDirectoryURL = hier; t.arguments = ["-forcesidesvisible", "-bsp2aas",   // sonst fehlen Wege, wo eine Brushseite keiner sichtbaren Fläche entspricht
                           "\(k.id).bsp", "-output", "."]
            t.standardOutput = FileHandle.nullDevice; t.standardError = FileHandle.nullDevice; t.standardInput = FileHandle.nullDevice
            do { try t.run() } catch { throw ImportFehler(text: "The bspc tool for bot paths is missing from the app.") }
            return (k, hier, t)
        }
        for (k, hier, t) in laeufe {
            t.waitUntilExit(); let aas = hier.appending(path: "\(k.id).aas")
            guard t.terminationStatus == 0, fm.fileExists(atPath: aas.path) else { throw ImportFehler(text: "The bot paths for \(k.titel) could not be computed.") }
            try fm.moveItem(at: aas, to: ordner.appending(path: "\(k.id).aas")); try fm.removeItem(at: hier)
        }
        #endif
    }
    private func miptexWal(_ b: Bytes) throws -> Bild { let w = b.i32(32), h = b.i32(36); guard w > 0, h > 0, w <= 1024, h <= 1024 else { throw ImportFehler(text: "Damaged Quake 2 texture.") }; return Bild(w, h, try b.teil(b.i32(40), w * h)) }
    private func himmel(_ e: String, _ q1: Bild?) throws -> String {
        let kopf = " surfaceparm sky\n surfaceparm noimpact\n surfaceparm nolightmap\n"
        if e.hasPrefix("space1u") { let e = String(e.suffix(2))   // Unreals Sterne stehen still, der Himmel seiner eigenen Maps kommt fertig aus der Umrechnung
            try schreib("gen/\(e)/tex/stars.tga", utBild("ShaneSky.STARS", bis: 512, e).tga(Unreal.palette, mal: 1).0); return kopf + " skyParms - 256 -\n {\n  map gen/\(e)/tex/stars.tga\n  tcMod scale 4 4\n }\n"
        }
        if e != "q1", e != "h2" { return kopf + " skyParms gen/env/\(["d": "dsky", "q2": "space1", "unit1_": "unit1", "duke": "dukesky", "bl": "blsky", "hl": "hldesert"][e] ?? e) - -\n" }
        guard let b = q1 else { throw ImportFehler(text: "\(e == "q1" ? "Quake 1: sky4" : "Hexen II: the sky") is missing.") }
        for (n, x0) in [("sky_h", b.w / 2), ("sky_v", 0)] {
            var z = Bild(b.w / 2, b.h); for y in 0..<b.h { for x in 0..<b.w / 2 { let p = b.px[y * b.w + x0 + x]; z.px[y * z.w + x] = n == "sky_v" && p == 0 ? -1 : p } }
            try schreib("gen/\(e)/tex/\(n).tga", z.tga(pal[e]!, mal: 4).0)
        }
        return kopf + " skyParms - 256 -\n {\n  map gen/\(e)/tex/sky_h.tga\n  tcMod scale 2 2\n  tcMod scroll 0.03 0.03\n }\n {\n  map gen/\(e)/tex/sky_v.tga\n  blendFunc blend\n  tcMod scale 2 2\n  tcMod scroll 0.06 0.06\n }\n"
    }
    /// In der fertigen App liegt die Tabelle in Resources, beim Entwickeln im Bündel von SwiftPM.
    #if os(WASI)
    static func tabelle(_ map: String) -> URL? { let u = URL(filePath: "/app/\(map).txt"); return FileManager.default.fileExists(atPath: u.path) ? u : nil }
    #else
    static func tabelle(_ map: String) -> URL? { Bundle.main.url(forResource: map, withExtension: "txt") ?? Bundle.module.url(forResource: map, withExtension: "txt") }
    #endif
}
extension Spiel { var titel: String { ["Doom II", "Quake 1", "Quake 2", "Quake III Arena", "Unreal Tournament", "Duke Nukem 3D", "Unreal Tournament 2004", "Turok 2", "Hexen II", "Enemy Territory", "Elite Force II", "Blood", "Half-Life", "Unreal", "Blood II", "Aliens vs. Predator", "SiN", "Deus Ex"][rawValue] } }
