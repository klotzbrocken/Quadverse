import Foundation

/// Die vier Orte, die der Nutzer auswählt.
struct Spieldaten: Codable, Equatable {
    var doom = "", q1 = "", q2 = "", q3 = ""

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
            case .q1: return try fehlt(Paks(u), ["progs/player.mdl", "gfx/palette.lmp", "maps/e4m1.bsp"], "Please choose the id1 folder of the full version.")
            case .q2: return try fehlt(Paks(u), ["models/weapons/v_shotg2/tris.md2", "pics/colormap.pcx", "players/male/tris.md2"], "Please choose the baseq2 folder including its players subfolder.")
            case .q3:
                for i in 0...8 where !FileManager.default.fileExists(atPath: u.appending(path: "pak\(i).pk3").path) { return "pak\(i).pk3 is missing. Please choose the baseq3 folder." }
                return nil
            }
        } catch { return error.localizedDescription }
    }
    private static func fehlt(_ p: Paks, _ namen: [String], _ hilfe: String) -> String? { namen.first { !p.hat($0) }.map { "\($0) is missing. \(hilfe)" } }
    subscript(_ s: Spiel) -> String {
        get { switch s { case .doom: doom; case .q1: q1; case .q2: q2; case .q3: q3 } }
        set { switch s { case .doom: doom = newValue; case .q1: q1 = newValue; case .q2: q2 = newValue; case .q3: q3 = newValue } }
    }
}
enum Spiel: Int, CaseIterable, Identifiable { case doom, q1, q2, q3; var id: Int { rawValue } }

final class Importer {
    static let version = 4
    let ziel: URL, daten: Spieldaten, melde: (Double, String) -> Void
    private var shader = "", bilder = "", erledigt: [String: String] = [:]
    private var pal: [String: Bytes] = [:]

    init(_ daten: Spieldaten, ziel: URL, melde: @escaping (Double, String) -> Void) { self.daten = daten; self.ziel = ziel; self.melde = melde }

    /// Schreibt in einen Nachbarordner und tauscht erst am Ende. Ein Abbruch hinterlässt nichts Halbes.
    static func starte(_ daten: Spieldaten, ziel: URL, melde: @escaping (Double, String) -> Void) throws {
        for s in Spiel.allCases { if let f = Spieldaten.pruefe(s, daten[s]) { throw ImportFehler(text: "\(s.titel): \(f)") } }
        let fm = FileManager.default, neu = ziel.deletingLastPathComponent().appending(path: ziel.lastPathComponent + ".neu")
        try? fm.removeItem(at: neu); try fm.createDirectory(at: neu, withIntermediateDirectories: true)
        do {
            try Importer(daten, ziel: neu, melde: melde).alles()
            if fm.fileExists(atPath: ziel.path) { _ = try fm.replaceItemAt(ziel, withItemAt: neu) } else { try fm.moveItem(at: neu, to: ziel) }
        } catch { try? fm.removeItem(at: neu); throw error }
    }

    private func schreib(_ pfad: String, _ b: Bytes) throws {
        let u = ziel.appending(path: pfad); try FileManager.default.createDirectory(at: u.deletingLastPathComponent(), withIntermediateDirectories: true); try Data(b).write(to: u)
    }
    /// Sprite oder HUD-Bild. `welt` braucht einen Shader mit Alphatest, 2D-Bilder nimmt die Engine direkt.
    private func bild(_ e: String, _ name: String, _ b: Bild, welt: Bool, spiegel: String? = nil) throws {
        let (t, s, r) = b.tga(pal[e]!, rand: true), datei = "gen/\(e)/pic/\(name)"; try schreib(datei + ".tga", t)
        let sh = welt ? "gen/\(e)/spr/\(name)" : datei
        if welt { shader += "\(sh)\n{\n cull disable\n nopicmip\n {\n  clampmap \(datei).tga\n  alphaFunc GE128\n  depthWrite\n  rgbGen vertex\n }\n}\n" }
        bilder += "\(e)/\(name) \(sh) \(b.w) \(b.h) \(b.links) \(b.oben) \(s) \(r) 0\n"
        if let spiegel { bilder += "\(e)/\(spiegel) \(sh) \(b.w) \(b.h) \(b.links) \(b.oben) \(s) \(r) 1\n" }
    }
    private func modell(_ e: String, _ name: String, _ m: Modell, _ skins: [(String, Bild)]) throws {
        try schreib("gen/\(e)/\(name).md3", m.md3())
        for (sh, b) in skins where erledigt[sh] == nil {
            erledigt[sh] = sh; try schreib(sh + ".tga", b.tga(pal[e]!, mal: 2).0)
            // Bolzen und Explosionen von Quake 2 leuchten selbst und blenden aus.
            let glut = ["gen/q2/laser", "gen/q2/explode"].contains(sh) || sh.hasPrefix("gen/q2/r_explode")
            shader += "\(sh)\n{\n\(glut ? "" : " cull disable\n") {\n  map \(sh).tga\n  \(glut ? "rgbGen entity\n  alphaGen entity\n  blendFunc blend\n  depthWrite" : "rgbGen lightingDiffuse")\n }\n}\n"
        }
    }
    private func klang(_ e: String, _ name: String, _ w: ([Float], Int), schuss: Bool = false) throws { try schreib("gen/\(e)/snd/\(name).wav", wav(w.0, rate: w.1, pegel: schuss ? 0.22 : nil)) }

    private func alles() throws {
        melde(0.02, "Reading Doom II"); let wad = try Wad(Bytes(try Data(contentsOf: URL(filePath: daten.doom))))
        let q1 = try Paks(URL(filePath: daten.q1)), q2 = try Paks(URL(filePath: daten.q2))
        pal["d"] = try wad.lies("PLAYPAL").teil(0, 768); pal["q1"] = try q1.lies("gfx/palette.lmp").teil(0, 768)
        let farben = try q2.lies("pics/colormap.pcx"); pal["q2"] = try farben.teil(farben.count - 768, 768)
        for e in ["d", "q1"] { try schreib("gen/\(e).pal", pal[e]!) }
        try schreib("gen/null.wav", wav(Array(repeating: 0, count: 200), rate: 22050, pegel: nil))
        melde(0.1, "Doom II: player, weapons, sounds"); try doom(wad)
        melde(0.3, "Quake 1: models and sounds"); try quake1(q1)
        melde(0.5, "Quake 2: models and sounds"); try quake2(q2)
        melde(0.7, "Textures for Arena Gate"); try welt("q3dm1", wad, q1, q2)
        melde(0.85, "Converting The Edge"); try welt("q2dm1", wad, q1, q2); try edge(q2)
        // Weicher runder Punkt für die Teilchen in Quake 2
        var punkt = Bytes([0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 16, 0, 16, 0, 32, 8])
        for y in 0..<16 { for x in 0..<16 { let d = hypot(Float(x) - 7.5, Float(y) - 7.5); punkt += [255, 255, 255, UInt8(255 * min(1, max(0, (7.5 - d) / 3)))] } }
        try schreib("gen/dot.tga", punkt); shader += "gen/dot\n{\n cull disable\n nopicmip\n {\n  clampmap gen/dot.tga\n  blendFunc blend\n  rgbGen vertex\n  alphaGen vertex\n }\n}\n"
        try schreib("scripts/gen.shader", Bytes(shader.utf8)); try schreib("gen/pics.txt", Bytes(bilder.utf8))
        try JSONEncoder().encode(Stand(version: Self.version, daten: daten)).write(to: ziel.appending(path: "import.json"))
        melde(1, "Done")
    }
    struct Stand: Codable { let version: Int; let daten: Spieldaten }

    // MARK: Doom

    private func doom(_ w: Wad) throws {
        let weltSprites = Set("PLAY MISL PLSS PLSE PUFF BLUD TFOG IFOG BON1 STIM MEDI SOUL BON2 ARM1 ARM2 PSTR AMMO CLIP SBOX CELP BROK MGUN SGN2 PLAS LAUN".split(separator: " ").map(String.init))
        let waffen = Set("PUNG CHGG CHGF SHT2 PLSG PLSF MISG MISF".split(separator: " ").map(String.init))
        for (n, _, _) in w.teile {
            let art = String(n.prefix(4))
            if weltSprites.contains(art), n.count == 6 || n.count == 8 {
                try bild("d", String(n.prefix(6)), doomBild(w.lies(n)), welt: true, spiegel: n.count == 8 ? art + n.suffix(2) : nil)
            } else if waffen.contains(art) || n == "STBAR" || ["STTNUM", "STYSNU", "STTPRC", "STTMIN"].contains(String(n.prefix(6))) || n.hasPrefix("STF") && n.count > 4 {
                try bild("d", n, doomBild(w.lies(n)), welt: false)
            }
        }
        try bild("d", "GRNROCK", doomWand(w, "~GRNROCK"), welt: false)
        for (n, schuss) in [("DSRLAUNC", true), ("DSDSHTGN", true), ("DSPISTOL", true), ("DSPLASMA", true), ("DSPUNCH", true), ("DSBAREXP", false), ("DSFIRXPL", false), ("DSDBOPN", false), ("DSDBLOAD", false), ("DSDBCLS", false), ("DSPLPAIN", false), ("DSPLDETH", false), ("DSPDIEHI", false), ("DSSLOP", false), ("DSITEMUP", false), ("DSWPNUP", false), ("DSGETPOW", false), ("DSTELEPT", false), ("DSOOF", false)] {
            let b = try w.lies(n), l = max(0, min(b.i32(4), b.count - 8)); try klang("d", n.lowercased(), (b[8..<(8 + l)].map { (Float($0) - 128) / 128 }, b.u16(2)), schuss: schuss)
        }
        // Flammen verschieden groß: unten mittig auf eine gemeinsame Fläche setzen, damit die Animation nicht springt.
        let fl = try "ABCDEFGH".map { doomBild(try w.lies("FIRE\($0)0")) }, W = fl.map(\.w).max()!, H = fl.map(\.h).max()!
        for (i, b) in fl.enumerated() {
            var z = Bild(W, H); for y in 0..<b.h { for x in 0..<b.w { z.px[(H - b.h + y) * W + (W - b.w) / 2 + x] = b.px[y * b.w + x] } }
            try schreib("gen/d/tex/fire\(i).tga", z.tga(pal["d"]!, mal: 2).0)
        }
        try doomHimmel(doomBild(w.lies("RSKY1")))
    }
    /// Dooms Himmel ist ein Panorama (256 Spalten je 90 Grad, gespiegelt gezeichnet). Hier wird daraus ein Würfel.
    private func doomHimmel(_ s: Bild) throws {
        let n = 512, p = pal["d"]!; let oben = (0..<s.w).map { Int(s.px[$0]) }
        let mittel: [Int] = (0..<3).map { k in var summe = 0; for i in oben { summe += Int(p[i * 3 + k]) }; return summe / s.w }
        // Die Palettenfarbe, die dem Mittel der obersten Zeile am nächsten kommt, füllt den Zenit.
        func abstand(_ f: Int) -> Int { var a = 0; for k in 0..<3 { a += abs(Int(p[f * 3 + k]) - mittel[k]) }; return a }
        let zenit = (0..<256).min { abstand($0) < abstand($1) }!
        for (suf, grund) in [("rt", 0.0), ("bk", 90.0), ("lf", 180.0), ("ft", 270.0), ("up", -1.0), ("dn", -1.0)] {
            var z = Bild(n, n)
            for y in 0..<n { for x in 0..<n {
                if grund < 0 { z.px[y*n + x] = Int16(suf == "up" ? zenit : Int(s.px[(s.h - 1) * s.w])); continue }
                let a = 2 * (Double(x) + 0.5) / Double(n) - 1, t = 1 - 2 * (Double(y) + 0.5) / Double(n), gier = grund - atan(a) * 180 / .pi
                let u = ((Int((gier / 90 * 256).rounded(.down)) % 256) + 256) % 256, v = Int(100 - 160 * t / (1 + a*a).squareRoot())
                z.px[y*n + x] = v < 0 ? Int16(zenit) : s.px[min(s.h - 1, v) * s.w + u % s.w]
            } }
            try schreib("gen/env/dsky_\(suf).tga", z.tga(pal["d"]!, mal: 1).0)
        }
    }

    // MARK: Quake 1

    private func quake1(_ p: Paks) throws {
        for n in "v_axe v_nail v_shot2 v_nail2 v_rock2 player g_nail g_shot g_nail2 g_rock2 armor quaddama missile s_spike gib1 gib2 gib3 h_player".split(separator: " ").map(String.init) {
            let (m, s) = try mdl(p.lies("progs/\(n).mdl"), shader: "gen/q1/\(n)")
            try modell("q1", n, m, s.enumerated().map { ("gen/q1/\(n)" + ($0.offset == 0 ? "" : "\($0.offset)"), $0.element) })
        }
        for n in ["b_bh10", "b_bh25", "b_bh100", "b_nail0", "b_nail1", "b_shell1", "b_rock1"] {
            func sh(_ t: String) -> String { "gen/q1/b/" + t.filter { $0.isLetter || $0.isNumber || $0 == "_" } }
            let (m, s) = try kiste(p.lies("maps/\(n).bsp"), name: sh); try modell("q1", n, m, s.map { (sh($0.0), $0.1) })
        }
        let b = try p.lies("progs/s_explod.spr"); var o = 36
        for i in 0..<b.i32(24) { let w = b.i32(o + 12), h = b.i32(o + 16); try bild("q1", "EXPLOD\(i)", Bild(w, h, b.teil(o + 20, w * h), durchsichtig: 255), welt: true); o += 20 + w * h }
        let gfx = try Wad(p.lies("gfx.wad"))
        for (n, _, _) in gfx.teile where ["NUM_", "ANUM", "SBAR", "IBAR", "FACE", "SB_A", "SB_R", "SB_S", "SB_N", "SB_C", "INV_", "INV2", "BACK"].contains(String(n.prefix(4))) {
            let d = try gfx.lies(n); try bild("q1", n, Bild(d.i32(0), d.i32(4), d.teil(8, d.i32(0) * d.i32(4)), durchsichtig: 255), welt: false)
        }
        try bild("q1", "CONCHARS", Bild(128, 128, gfx.lies("CONCHARS").teil(0, 16384), durchsichtig: 0), welt: false)
        for (n, schuss) in [("weapons/sgun1", true), ("weapons/shotgn2", true), ("weapons/rocket1i", true), ("weapons/spike2", true), ("weapons/ax1", true), ("weapons/r_exp3", false), ("weapons/tink1", false), ("weapons/ric1", false), ("weapons/pkup", false), ("items/health1", false), ("items/r_item1", false), ("items/r_item2", false), ("items/armor1", false), ("items/damage", false), ("weapons/lock4", false), ("player/plyrjmp8", false), ("player/pain1", false), ("player/pain2", false), ("player/pain3", false), ("player/pain4", false), ("player/pain5", false), ("player/pain6", false), ("player/death1", false), ("player/death2", false), ("player/death3", false), ("player/death4", false), ("player/death5", false), ("player/udeath", false), ("player/land2", false), ("player/axhit1", false), ("misc/r_tele1", false)] {
            try klang("q1", n.split(separator: "/").joined(separator: "_"), leseWav(p.lies("sound/\(n).wav")), schuss: schuss)
        }
    }

    // MARK: Quake 2

    private func quake2(_ p: Paks) throws {
        func nimm(_ name: String, _ pfad: String, _ skins: [String]? = nil) throws {
            let (m, s) = try md2(p.lies(pfad), shader: "gen/q2/\(name)"); let liste = skins ?? s
            try modell("q2", name, m, liste.enumerated().map { ("gen/q2/\(name)" + ($0.offset == 0 ? "" : "\($0.offset)"), try pcx(p.lies($0.element))) })
        }
        for n in ["v_blast", "v_machn", "v_shotg2", "v_hyperb", "v_rocket", "g_machn", "g_shotg2", "g_hyperb", "g_rocket"] { try nimm(n, "models/weapons/\(n)/tris.md2") }
        for (n, d) in [("stimpack", "items/healing/stimpack"), ("medium", "items/healing/medium"), ("large", "items/healing/large"), ("mega", "items/mega_h"), ("shard", "items/armor/shard"), ("combat", "items/armor/combat"), ("body", "items/armor/body"), ("quaddama", "items/quaddama"), ("bullets", "items/ammo/bullets/medium"), ("shells", "items/ammo/shells/medium"), ("cells", "items/ammo/cells/medium"), ("rockets", "items/ammo/rockets/medium"), ("rocket", "objects/rocket"), ("laser", "objects/laser"), ("r_explode", "objects/r_explode"), ("explode", "objects/explode"), ("sm_meat", "objects/gibs/sm_meat"), ("chest", "objects/gibs/chest")] { try nimm(n, "models/\(d)/tris.md2") }
        try nimm("player", "players/male/tris.md2", ["players/male/grunt.pcx"])
        for n in ["w_blaster", "w_machinegun", "w_sshotgun", "w_hyperblaster", "w_rlauncher"] { try nimm(n, "players/male/\(n).md2") }
        for n in (0...9).flatMap({ ["num_\($0)", "anum_\($0)"] }) + ["num_minus", "i_health", "i_jacketarmor", "i_combatarmor", "i_bodyarmor", "a_blaster", "a_bullets", "a_shells", "a_cells", "a_rockets"] { try bild("q2", n, pcx(p.lies("pics/\(n).pcx"), durchsichtig: 255), welt: false) }
        for (n, schuss) in [("weapons/rocklf1a", true), ("weapons/sshotf1b", true), ("weapons/machgf1b", true), ("weapons/hyprbf1a", true), ("weapons/blastf1a", true), ("weapons/rocklx1a", false), ("weapons/lashit", false), ("world/ric1", false), ("items/pkup", false), ("misc/w_pkup", false), ("misc/ar1_pkup", false), ("misc/am_pkup", false), ("items/s_health", false), ("items/n_health", false), ("items/l_health", false), ("items/m_health", false), ("items/damage", false), ("misc/tele1", false), ("misc/udeath", false)] + ["death1", "death2", "death3", "death4", "fall1", "fall2", "jump1", "pain25_1", "pain50_1", "pain75_1", "pain100_1"].map({ ("player/male/\($0)", false) }) {
            try klang("q2", n.split(separator: "/").joined(separator: "_"), leseWav(p.lies("sound/\(n).wav")), schuss: schuss)
        }
        for h in ["space1", "unit1_"] { for s in ["rt", "bk", "lf", "ft", "up", "dn"] {
            // Jede Himmelsseite hat eine eigene Palette.
            let b = try p.lies("env/\(h)\(s).pcx"); try schreib("gen/env/\(h == "space1" ? "space1_" : h)\(s).tga", pcx(b).tga(b.teil(b.count - 768, 768), mal: 1).0)
        } }
    }

    // MARK: Welt

    /// Schreibt für jede Textur der Map die Fassungen der anderen Ären und die Liste für den Tausch im Spiel.
    private func welt(_ map: String, _ w: Wad, _ p1: Paks, _ p2: Paks) throws {
        guard let tab = Self.tabelle(map) else { throw ImportFehler(text: "The texture table \(map).txt is missing from the app.") }
        let zeilen = try String(contentsOf: tab, encoding: .utf8).split(separator: "\n").filter { !$0.hasPrefix("#") }.map { $0.split(separator: "\t").map(String.init) }
        // Quake 1 hat keine Texturdatei, die Texturen stecken in den Maps.
        let gesucht = Set(zeilen.map { $0[7] }).subtracting(["-"]); var q1: [String: Bild] = [:]
        for n in p1.inhalt.keys.sorted() where n.hasPrefix("maps/") && n.hasSuffix(".bsp") && q1.count < gesucht.count {
            let b = try p1.lies(n), o = b.i32(20)
            for i in 0..<max(0, b.i32(o)) { let q = b.i32(o + 4 + 4*i); if q >= 0, gesucht.contains(b.name(o + q, 16).lowercased()), let (s, bi) = try? miptex(b, o + q), q1[s] == nil { q1[s] = bi } }
        }
        var karte = ""
        for z in zeilen {
            guard z.count >= 9 else { throw ImportFehler(text: "Texture table: line \(z.first ?? "") is incomplete.") }
            let art = z[1], lm = z[2] == "lm", lampe = art == "light" || art == "lamp"; var namen: [String] = []
            // Map aus Quake 2: Maße und Helligkeit liefert die Textur selbst, sie bekommt hier auch ihren eigenen Shader.
            let eigen = z[3] == "*" && art != "sky" ? try miptexWal(p2.lies(z[0] + ".wal")) : nil
            if z[3] == "*" { let inhalt: String = try eigen.map { try q2Shader(z[0], art, $0) } ?? himmel("unit1_", nil); shader += "\(z[0])\n{\n\(inhalt)}\n" }
            let breite: Float = Float(z[3]) ?? Float(eigen?.w ?? 0), hoehe: Float = Float(z[4]) ?? Float(eigen?.h ?? 0), ziel: Float = Float(z[5]) ?? eigen?.helligkeit(pal["q2"]!) ?? 0
            for (e, quelle) in zip(["d", "q1", "q2", "q3"], z[6...]) {
                if quelle == "-" { namen.append("-"); continue }
                if e == "q3", art == "sky" { namen.append("textures/" + quelle); continue }
                let rein = quelle.replacingOccurrences(of: "~", with: "").replacingOccurrences(of: "*", with: "").replacingOccurrences(of: "/", with: "_").lowercased()
                let sh = "gen/\(e)/w/\(z[0].split(separator: "/").suffix(2).joined(separator: "_"))"; namen.append(sh); shader += "\(sh)\n{\n"
                if art == "sky" { shader += try himmel(e, q1[quelle]) + "}\n"; continue }
                if art == "flame" { shader += " cull disable\n surfaceparm nolightmap\n {\n  animMap 9 " + (0..<8).map { "gen/d/tex/fire\($0).tga" }.joined(separator: " ") + "\n  alphaFunc GE128\n  depthWrite\n }\n}\n"; continue }
                if e == "q3" {
                    let t = quelle.split(separator: ":"), je = Float(t.last ?? "") ?? 0, skala = je > 0 ? "  tcMod scale \(breite / je) \(hoehe / je)\n" : ""
                    if art == "water" { shader += " surfaceparm water\n surfaceparm nolightmap\n {\n  map textures/\(t[0]).tga\n\(skala)  tcMod turb 0 0.05 0 0.1\n }\n}\n"; continue }
                    shader += " {\n  map textures/\(t[0]).tga\n\(skala)  rgbGen identity\n }\n\(lampe ? "" : Self.lichtkarte)}\n"; continue
                }
                func lade(_ q: String) throws -> Bild {
                    if e == "d" { return try doomWand(w, q) }
                    if e == "q1" { guard let b = q1[q] else { throw ImportFehler(text: "Quake 1: texture \(q) is missing.") }; return b }
                    return try miptexWal(p2.lies("textures/\(q).wal"))
                }
                let b = try lade(quelle), hell = b.helligkeit(pal[e]!)
                // Helligkeit auf 15 % an das Original angleichen, damit keine Ära dunklere Ecken hat.
                let f = ziel > 0 && hell > 0 ? min(2.5, max(ziel * 0.85, min(ziel * 1.15, hell)) / hell) : 1, stufe = (f * 10).rounded() / 10
                func datei(_ b: Bild, _ n: String) throws -> String {
                    let d = "gen/\(e)/tex/\(n)_\(Int(stufe * 10)).tga"; if erledigt[d] == nil { erledigt[d] = d; try schreib(d, b.tga(pal[e]!, faktor: stufe).0) }; return d
                }
                let masse = art == "fit" || art == "lamp" ? "" : "  tcMod scale \(breite / Float(b.w)) \(hoehe / Float(b.h))\n"
                if art == "lava" {
                    let karteLava = e == "d" ? "animMap 4.4 " + (try (1...4).map { try datei(lade("~LAVA\($0)"), "lava\($0)") }.joined(separator: " ")) : "map " + (try datei(b, rein))
                    shader += " cull disable\n surfaceparm nolightmap\n surfaceparm lava\n {\n  \(karteLava)\n\(masse)\(e == "d" ? "" : "  tcMod turb 0 0.1 0 0.15\n") }\n}\n"; continue
                }
                if art == "water" {
                    let bild = e == "d" ? "animMap 4.4 " + (try (1...4).map { try datei(lade("~FWATER\($0)"), "fwater\($0)") }.joined(separator: " ")) : "map " + (try datei(b, rein))
                    shader += " surfaceparm water\n surfaceparm nolightmap\n {\n  \(bild)\n\(masse)\(e == "d" ? "" : "  tcMod turb 0 0.1 0 0.15\n") }\n}\n"; continue
                }
                if art == "cloth" { shader += " cull disable\n deformVertexes wave 100 sin 0 3 0 .7\n" }
                shader += " {\n  map \(try datei(b, rein))\n\(masse)  rgbGen \(lm || lampe ? "identity" : "exactVertex")\n }\n"
                if lm && !lampe { shader += Self.lichtkarte }
                shader += "}\n"
            }
            karte += "\(z[0]) \((namen + ["-"]).prefix(4).joined(separator: " "))\n"
        }
        try schreib("gen/\(map).txt", Bytes(karte.utf8))
    }
    /// Quake-2-Textur im Original. Quake 2 zeichnet Texturen doppelt so hell wie Quake 3, das steckt schon im Licht der Map.
    private func q2Shader(_ n: String, _ art: String, _ b: Bild) throws -> String {
        let d = "gen/q2/tex/\(n.split(separator: "/").suffix(2).joined(separator: "_"))_nativ.tga"; try schreib(d, b.tga(pal["q2"]!, faktor: art == "water" || art == "lamp" ? 1.6 : 1).0)
        if art == "water" { return " surfaceparm water\n surfaceparm nolightmap\n {\n  map \(d)\n  tcMod turb 0 0.1 0 0.15\n }\n" }
        return " {\n  map \(d)\n  rgbGen identity\n }\n\(art == "lamp" ? "" : Self.lichtkarte)"
    }
    private static let lichtkarte = " {\n  map $lightmap\n  rgbGen identity\n  blendFunc filter\n }\n"

    /// „The Edge“ aus Quake 2: Map, Umgebungsklänge und die Wegpunkte für die Bots.
    private func edge(_ p: Paks) throws {
        var k = try Q2Karte(p.lies("maps/q2dm1.bsp")) { let b = try self.miptexWal(p.lies($0 + ".wal")); return (b.w, b.h) }
        try schreib("maps/q2dm1.bsp", k.alsQ3())
        for n in ["world/drip_amb.wav", "world/wind2.wav"] { try schreib("gen/q2/snd/" + Q2Karte.klangname(n), p.lies("sound/" + n)) }
        melde(0.92, "Computing bot paths")
        let t = Process(), ordner = ziel.appending(path: "maps")
        t.executableURL = Bundle.main.executableURL?.deletingLastPathComponent().appending(path: "bspc")
        t.currentDirectoryURL = ordner; t.arguments = ["-bsp2aas", "q2dm1.bsp", "-output", "."]
        t.standardOutput = FileHandle.nullDevice; t.standardError = FileHandle.nullDevice; t.standardInput = FileHandle.nullDevice
        do { try t.run() } catch { throw ImportFehler(text: "The bspc tool for bot paths is missing from the app.") }
        t.waitUntilExit(); try? FileManager.default.removeItem(at: ordner.appending(path: "bspc.log"))
        guard t.terminationStatus == 0, FileManager.default.fileExists(atPath: ordner.appending(path: "q2dm1.aas").path) else { throw ImportFehler(text: "The bot paths for The Edge could not be computed.") }
    }
    private func miptexWal(_ b: Bytes) throws -> Bild { let w = b.i32(32), h = b.i32(36); guard w > 0, h > 0, w <= 1024, h <= 1024 else { throw ImportFehler(text: "Damaged Quake 2 texture.") }; return Bild(w, h, try b.teil(b.i32(40), w * h)) }
    private func himmel(_ e: String, _ q1: Bild?) throws -> String {
        let kopf = " surfaceparm sky\n surfaceparm noimpact\n surfaceparm nolightmap\n"
        if e != "q1" { return kopf + " skyParms gen/env/\(e == "d" ? "dsky" : e == "q2" ? "space1" : "unit1") - -\n" }
        guard let b = q1 else { throw ImportFehler(text: "Quake 1: sky4 is missing.") }
        for (n, x0) in [("sky_h", b.w / 2), ("sky_v", 0)] {
            var z = Bild(b.w / 2, b.h); for y in 0..<b.h { for x in 0..<b.w / 2 { let p = b.px[y * b.w + x0 + x]; z.px[y * z.w + x] = n == "sky_v" && p == 0 ? -1 : p } }
            try schreib("gen/q1/tex/\(n).tga", z.tga(pal["q1"]!, mal: 4).0)
        }
        return kopf + " skyParms - 256 -\n {\n  map gen/q1/tex/sky_h.tga\n  tcMod scale 2 2\n  tcMod scroll 0.03 0.03\n }\n {\n  map gen/q1/tex/sky_v.tga\n  blendFunc blend\n  tcMod scale 2 2\n  tcMod scroll 0.06 0.06\n }\n"
    }
    /// In der fertigen App liegt die Tabelle in Resources, beim Entwickeln im Bündel von SwiftPM.
    static func tabelle(_ map: String) -> URL? { Bundle.main.url(forResource: map, withExtension: "txt") ?? Bundle.module.url(forResource: map, withExtension: "txt") }
}
extension Spiel { var titel: String { ["Doom II", "Quake 1", "Quake 2", "Quake III Arena"][rawValue] } }
