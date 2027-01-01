import Foundation
#if canImport(simd)
import simd
#endif

/// Shader und Bilder aus Enemy Territory und Elite Force II. Beide beruhen auf Quake 3 und lesen fast dieselben Shader, nur mit ein paar Wörtern mehr.
extension Importer {
    /// Woher eine Fläche ihr Licht nimmt: Leuchtkarte, Farbe der Ecken, Lampen im Raum (Figuren und Waren)
    enum LichtE { case karte, ecken, raum }

    /// Kopiert ein Bild unverändert in den Import. Die Engine findet zu .tga auch die .jpg. nil: Es fehlt
    func kopieE(_ w: Wolf, _ n: String) throws -> String? {
        let s = Wolf.ohneEndung(n), e = w.kurz; if let z = erledigt[e + " " + s] { return z.isEmpty ? nil : z }
        guard let d = w.bild(s) else { erledigt[e + " " + s] = ""; return nil }
        var z = "gen/\(e)/t/" + (s.hasPrefix("textures/") ? String(s.dropFirst(9)) : s.hasPrefix("models/") ? "m/" + s.dropFirst(7) : s)
        if z.utf8.count > 57 { z = "gen/\(e)/t/\(s.utf8.reduce(5381) { ($0 &* 33 &+ Int($1)) & 0xffffff })_\(s.split(separator: "/").last!.suffix(36))" }   // die Engine nimmt höchstens 63 Zeichen
        if d.hasSuffix(".dds") { try schreib(z + ".tga", Wolf.alsTga(Wolf.dds(w.lies(d)))) } else { try schreib(z + d.suffix(4), w.lies(d)) }; erledigt[e + " " + s] = z + ".tga"; return z + ".tga"
    }
    /// Übersetzt den Rumpf eines Shaders. `dicht`: Man sieht nirgends hindurch
    func stoffE(_ w: Wolf, _ n: String, _ licht: LichtE) throws -> (text: String, dicht: Bool, himmel: Bool) {
        let raum = [LichtE.karte: "identity", .ecken: "exactVertex", .raum: "lightingDiffuse"][licht]!
        func schlicht(_ q: String, _ art: String) throws -> String {   // Bild mal Licht, die Kurzform des Originals
            guard let b = try kopieE(w, q) else { throw ImportFehler(text: "\(w.titel): texture \(q) is missing.") }
            let mitte = art == "implicitmask" ? "  alphaFunc GE128\n  depthWrite\n" : art == "implicitblend" ? "  blendFunc blend\n" : ""
            return (mitte.isEmpty ? "" : " cull disable\n") + " {\n  map \(b)\n\(mitte)  rgbGen \(raum)\n }\n" + (licht != .karte ? "" : " {\n  map $lightmap\n  rgbGen identity\n  blendFunc filter\n\(art == "implicitmask" ? "  depthFunc equal\n" : "") }\n")
        }
        guard let skript = w.skript(n) else { return (try schlicht(n, ""), true, false) }
        let flaeche: Set = ["water", "lava", "slime", "sky", "noimpact", "nolightmap", "nomarks", "nonsolid", "trans", "nodraw", "metalsteps", "nosteps", "nodlight", "detail", "structural", "slick", "playerclip", "pointlight", "nodamage", "ladder"]
        var kopf = "", stufen: [[[String]]] = [], drin = false, kurz: [String]?, himmel = false
        for z in skript.split(separator: "\n") {
            if z == "{" { drin = true; stufen.append([]); continue }; if z == "}" { drin = false; continue }
            var t = z.split(whereSeparator: \.isWhitespace).map(String.init); t[0] = t[0].lowercased(); if w.kurz == "ef" { guard let q = Wolf.wieQuake3(t) else { continue }; t = q }
            if drin { stufen[stufen.count - 1].append(t); continue }
            switch t[0] {
            case _ where t[0].hasPrefix("implicit"): kurz = t
            case "surfaceparm": let p = t.count > 1 ? t[1].lowercased() : ""; if p == "sky" { himmel = true }; if flaeche.contains(p) { kopf += " surfaceparm \(p)\n" }
            case "skyparms":
                let aussen = t.count > 1 ? Wolf.sauber(t[1]) : "-"; var ziel = "-"
                if aussen != "-" { ziel = "gen/et/t/sky_" + aussen.split(separator: "/").last!; for s in ["rt", "lf", "bk", "ft", "up", "dn"] { if let d = w.bild("\(aussen)_\(s)") { try schreib("\(ziel)_\(s)\(d.suffix(4))", w.lies(d)) } else { ziel = "-" } } }
                kopf += " skyParms \(ziel) \(t.count > 2 && t[2] != "-" ? t[2] : "512") -\n"
            case "cull", "deformvertexes", "sort", "polygonoffset", "nomipmaps", "nopicmip", "entitymergable", "tesssize": kopf += " \(t.joined(separator: " "))\n"
            default: break   // Angaben für den Karteneditor und den Nebel
            }
        }
        if stufen.isEmpty, !himmel { let k = kurz ?? ["implicitmap"]; return (kopf + (try schlicht(k.count > 1 && k[1] != "-" ? k[1] : n, k[0])), k[0] == "implicitmap", false) }
        var text = kopf, dicht = true, erste = true
        for s in stufen {
            var zeilen: [String] = [], farbe = false, leuchtkarte = false, da = false, mischt = false
            for t in s {
                let a = t.dropFirst().joined(separator: " "), w1 = t.count > 1 ? t[1].lowercased() : ""
                switch t[0] {
                case "map", "clampmap", "lightmap":
                    if w1 == "$lightmap" { leuchtkarte = true; da = licht != .raum; zeilen.append("map \(licht == .karte ? "$lightmap" : "$whiteimage")") }
                    else if w1.hasPrefix("$") || w1.hasPrefix("*") { da = true; zeilen.append("map \(w1 == "*white" ? "$whiteimage" : w1)") }
                    else if let b = try kopieE(w, w1) { da = true; zeilen.append("\(t[0]) \(b)") }
                case "animmap": let b = try t.dropFirst(2).compactMap { try kopieE(w, $0) }.prefix(8); if !b.isEmpty { da = true; zeilen.append("animMap \(w1) \(b.joined(separator: " "))") }
                case "rgbgen":
                    if leuchtkarte, licht == .ecken { continue }; farbe = true
                    let v = ["lightingdiffuse", "vertex", "exactvertex"].contains(w1) && licht != .karte ? raum : w1 == "lightingdiffuse" ? "identity" : a
                    if ["wave", "const", "identity", "identitylighting", "entity", "oneminusentity", "vertex", "exactvertex", "lightingdiffuse", "oneminusvertex"].contains(v.lowercased().split(separator: " ").first.map(String.init) ?? "") { zeilen.append("rgbGen \(v)") }
                case "alphagen": if ["wave", "const", "vertex", "entity", "oneminusvertex", "oneminusentity", "identity", "lightingspecular"].contains(w1) { zeilen.append("alphaGen \(a)") }
                case "blendfunc": let k = a.lowercased(); if k != "gl_one gl_zero" { mischt = true }; zeilen.append("blendFunc \(a)")
                case "alphafunc": if erste { dicht = false }; zeilen.append("alphaFunc \(a)")
                case "tcmod": if ["turb", "scale", "scroll", "stretch", "transform", "rotate", "entitytranslate"].contains(w1) { zeilen.append("tcMod \(a)") }
                case "depthwrite", "depthfunc", "tcgen", "detail": zeilen.append(([t[0]] + t.dropFirst()).joined(separator: " "))
                default: break
                }
            }
            guard da else { continue }; if erste, mischt { dicht = false }; erste = false
            if leuchtkarte, licht == .ecken { zeilen.append("rgbGen exactVertex"); farbe = true }; if !farbe, licht == .raum, !(mischt && w.kurz == "ef") { zeilen.append("rgbGen lightingDiffuse") }
            text += " {\n" + zeilen.map { "  \($0)\n" }.joined() + " }\n"
        }
        return (text, dicht, himmel)
    }
}
/// Figuren, Waffen, Waren, Anzeige und Klänge. Die Dateien heißen wie bei UT2004, cg_era.c behandelt diese Ären weitgehend gleich. Bilder bleiben, wie sie sind, die Engine liest beide Arten.
extension Importer {
    func enemyTerritory(_ w: Wolf) throws {
        func haut(_ n: String?) throws -> [String: String] { try n.map(w.haut) ?? [:] }
        /// Shader einer Modellfläche unter eigenem Namen. nil: Das Bild fehlt schon im Original
        func stoff(_ n: String) throws -> String? {
            let s = Wolf.ohneEndung(n); if let z = erledigt["etm " + s] { return z }
            var z = "gen/et/m/" + s.split(separator: "/").suffix(2).joined(separator: "_").prefix(46); if erledigt[z] != nil { z += "_\(erledigt.count)" }
            guard let r = try? stoffE(w, w.skript(s) != nil ? s : Wolf.sauber(n), .raum).text else { return nil }; shader += "\(z)\n{\n\(r)}\n"; erledigt[z] = z; erledigt["etm " + s] = z; return z
        }
        /// Fügt Teile an: je Bild eine Lage. Teile mit weniger Bildern bleiben beim letzten.
        func teil(_ m: inout Modell, _ n: Wolf.Netz, _ skin: [String: String], _ lagen: [Pose], _ eigene: [Int]? = nil) throws {
            for f in n.flaechen where !f.tri.isEmpty {
                let q = skin[f.name] ?? f.shader; if q.isEmpty || q.hasSuffix("nodraw") { continue }; guard let sh = try stoff(q) else { continue }
                m.flaechen.append(.init(shader: sh, tri: f.tri, st: f.st, bilder: lagen.enumerated().map { i, l in f.bilder[min(eigene?[i] ?? 0, f.bilder.count - 1)].map(l.act) }))
            }
        }
        func dazu(_ name: String, _ m: Modell) throws { guard !m.flaechen.isEmpty else { throw ImportFehler(text: "Enemy Territory: model \(name) is empty.") }; try schreib("gen/et/\(name).md3", m.md3()) }
        /// Ein Ding, das einfach daliegt oder fliegt. Lange Waffen liegen auf der Seite
        func ding(_ name: String, _ datei: String, _ skin: String? = nil, gross: Float = 1, seite: Bool = false) throws {
            var m = Modell(flaechen: []); try teil(&m, w.netz("models/" + datei), haut(skin.map { "models/" + $0 }), [seite ? Pose(q: simd_quatf(angle: .pi / 2, axis: V3(1, 0, 0))) : Pose()])
            if gross != 1 { for i in m.flaechen.indices { m.flaechen[i].bilder = m.flaechen[i].bilder.map { $0.map { $0 * gross } } } }; try dazu(name, m)
        }

        // Figuren: Körper am Skelett, Kopf an tag_head, Helm am Kopf, Rucksack an tag_back. Bilder wie bei UT2004, der dritte Tod fiele weit nach vorn und rückt deshalb nach
        let bewegung = try w.lies("animations/human/base/body.mdx")
        func reihe(_ ab: Int, _ schritt: Int, _ n: Int) -> [Int] { (0..<n).map { ab + $0 * schritt } }
        func lauf(_ a: Int, _ b: Int, _ n: Int) -> [Int] { (0..<n).map { a + (b - a) * $0 / (n - 1) } }
        let tode = lauf(0, 31, 13) + lauf(130, 170, 12) + lauf(33, 84, 13), folge = reihe(2253, 5, 7) + reihe(1880, 2, 6) + reihe(2117, 2, 6) + [2288, 2290, 2292, 3116, 604] + lauf(2014, 2022, 6) + lauf(2210, 2217, 6) + lauf(2198, 2207, 6) + reihe(3169, 5, 6) + [3121] + tode
        var lagen = try folge.map { try w.knochen(bewegung, $0) }; for i in 0..<13 { let k = lagen.count - 13 + i; lagen[k] = lagen[k].map { Pose(q: $0.q, t: $0.t - V3(40 * Float(i) / 12, 0, 0)) } }
        var hand: [[Pose]] = []
        for (nr, (seite, art, hut, hutHaut)) in [("allied", "soldier", "helmet", "helmet_soldier"), ("axis", "soldier", "helmet", "helmet_soldier"), ("allied", "cvops", "cap", "cap_cvops")].enumerated() {
            let d = "models/players/temperate/\(seite)/", n = nr == 0 ? "" : "\(nr + 1)", gesicht = "models/players/hud/\(seite)_\(art).skin", sk = try haut(d + "\(art)/body_\(art).skin"), k = try w.koerper(d + "\(art)/body.mdm", lagen)
            func punkt(_ t: String) throws -> [Pose] { try k.punkte.map { guard let p = $0[t] else { throw ImportFehler(text: "Enemy Territory: a figure lacks \(t).") }; return p } }
            var m = Modell(flaechen: []); for f in k.flaechen { guard let sh = try stoff(sk[f.name] ?? f.shader) else { throw ImportFehler(text: "Enemy Territory: the figures lack a texture.") }; m.flaechen.append(.init(shader: sh, tri: f.tri, st: f.st, bilder: f.bilder)) }
            let kopf = try w.netz("models/players/hud/head.md3"), oben = try punkt("tag_head"), mund = kopf.punkte[0]["tag_mouth"] ?? Pose()
            try teil(&m, kopf, haut(gesicht), oben)
            if let h = sk["md3_hat"] { try teil(&m, w.netz(h), haut(d + "\(hutHaut).skin"), oben.map { $0 * mund }) }
            if let r = sk["md3_back"] { try teil(&m, w.netz(r), [:], punkt("tag_back")) }
            try dazu("player" + n, m); var allein = Modell(flaechen: []); try teil(&allein, kopf, haut(gesicht), [Pose()]); if let h = sk["md3_hat"] { try teil(&allein, w.netz(h), haut(d + "\(hutHaut).skin"), [mund]) }; try dazu("head" + n, allein); hand.append(Array(try punkt("tag_weapon").prefix(Self.lebend)))
        }

        /// Beschreibung einer Waffe (.weap)
        func beschreibung(_ n: String) throws -> (hand: String, blick: String, skins: [String?], teile: [(marke: String, datei: String, skins: [String?])], dritte: String, blitz: String) {
            var h = "", b = "", d = "", f = "", s: [String?] = [nil, nil], t: [(marke: String, datei: String, skins: [String?])] = [], wo = 0
            for z in String(decoding: try w.lies("weapons/\(n).weap"), as: UTF8.self).split(whereSeparator: \.isNewline) {
                let k = (z.range(of: "//").map { z[..<$0.lowerBound] } ?? z[...]).split(whereSeparator: { $0.isWhitespace || $0 == "\"" || $0 == "{" }).map { String($0) }; guard let a = k.first?.lowercased() else { continue }; let v = k.count > 1 ? Wolf.sauber(k[1]) : ""
                switch a {
                case "firstperson": wo = 1
                case "thirdperson": wo = 3
                case "part": wo = 2; t.append(("", "", [nil, nil]))
                case "handsmodel": h = v
                case "tag" where wo == 2: t[t.count - 1].marke = v
                case "model": if wo == 1 { b = v } else if wo == 2 { t[t.count - 1].datei = v } else if wo == 3 { d = v }
                case "flashmodel": if wo == 1 || wo == 2 { f = v }
                case "alliedskin", "axisskin": let i = a == "axisskin" ? 1 : 0; if wo == 2 { t[t.count - 1].skins[i] = v } else { s[i] = v }
                default: break
                }
            }
            return (h, b, s, t, d, f)
        }
        /// Waffe in Ich-Ansicht. Die Hand besteht nur aus bewegten Haltepunkten. Schuss, ein Bild Ruhe, 5 Ziehen, 5 Wegstecken, alles 20 Bilder je Sekunde, dahinter das Nachladen. `mindestens`: Beide Figuren brauchen gleich viele Bilder
        func ich(_ ziel: String, _ n: String, _ partei: Int, ruhe: Int = 0, _ schuss: (Int, Int, Int), _ weg: (Int, Int), _ zieh: (Int, Int), an: [(String, String)] = [], mindestens: Int, blitzt: Bool, laden: (Int, Int)? = nil) throws {
            let b = try beschreibung(n), h = try w.netz(b.hand), bilder = max(1, min(40, schuss.1 * 20 / schuss.2))
            func fuenf(_ a: (Int, Int)) -> [Int] { (0..<5).map { a.0 + (a.1 - 1) * $0 / 4 } }
            let folge = (0..<bilder).map { schuss.0 + min(schuss.1 - 1, $0 * schuss.2 / 20) } + Array(repeating: ruhe, count: max(1, mindestens - bilder + 1)) + fuenf(zieh) + fuenf(weg) + (laden.map { lauf($0.0, $0.0 + $0.1 - 1, Self.spiel) } ?? [])
            guard folge.max()! < h.punkte.count else { throw ImportFehler(text: "Enemy Territory: \(n) has too few frames.") }
            var m = Modell(flaechen: []); let griff = folge.map { h.punkte[$0]["tag_weapon"] ?? Pose() }, waffe = try w.netz(b.blick)
            try teil(&m, waffe, haut(b.skins[partei]), griff, folge)
            for t in b.teile where h.punkte[0][t.marke] != nil && (w.hat(Wolf.ohneEndung(t.datei) + ".md3") || w.hat(Wolf.ohneEndung(t.datei) + ".mdc")) { try teil(&m, w.netz(t.datei), haut(t.skins[partei]), folge.map { h.punkte[$0][t.marke]! }, folge) }
            for (marke, datei) in an {   // Zielfernrohr, Dämpfer oder Granate: an der Hand oder an der Waffe
                let lagen = zip(folge, griff).map { i, g in h.punkte[i][marke] ?? waffe.punkte[0][marke].map { g * $0 } ?? g }; try teil(&m, w.netz("models/multiplayer/" + datei), [:], lagen)
            }
            if blitzt, !b.blitz.isEmpty {   // Mündungsfeuer im ersten Bild (beim Dauerfeuer in jedem zweiten), sonst auf einen Punkt geschrumpft
                let ab = m.flaechen.count, lagen = zip(folge, griff).map { i, g in h.punkte[i]["tag_flash"] ?? waffe.punkte[0]["tag_flash"].map { g * $0 } ?? g }; try teil(&m, w.netz(b.blitz), [:], lagen)
                for i in ab..<m.flaechen.count { for k in lagen.indices where k >= bilder || (n == "mg42" ? k & 1 : k) != 0 { m.flaechen[i].bilder[k] = m.flaechen[i].bilder[k].map { _ in lagen[k].t } } }
            }
            try dazu(ziel, m)
        }
        /// In der Hand einer Figur, mit Anbauteilen
        func dritte(_ ziel: String, _ partei: Int, _ datei: String, an: [(String, String)] = []) throws {
            var m = Modell(flaechen: []); let n = try w.netz(datei); try teil(&m, n, [:], hand[partei]); for (marke, d) in an { let p = n.punkte.first?[marke] ?? Pose(); try teil(&m, w.netz("models/multiplayer/" + d), [:], hand[partei].map { $0 * p }) }; try dazu(ziel, m)
        }
        typealias W = (n: String, w: [String], ruhe: Int, schuss: [(Int, Int, Int)], weg: (Int, Int), zieh: (Int, Int), an: [[(String, String)]], liegt: String)
        let g = "m1_garand/", k = "kar98/", waffen: [W] = [
            ("hammer", ["knife"], 0, [(1, 5, 20)], (7, 5), (12, 4), [[]], ""),
            ("mini", ["thompson", "mp40"], 0, [(1, 3, 20)], (7, 5), (12, 4), [[]], "weapons2/thompson/thompson"),
            ("flak", ["m1_garand", "kar98"], 0, [(1, 5, 25), (1, 10, 20)], (29, 5), (34, 7), [[]], "multiplayer/m1_garand/m1_garand_gren_pickup"),
            ("pulse", ["fg42"], 0, [(1, 5, 20)], (6, 7), (12, 5), [[]], "weapons2/fg42/fg42"),
            ("eight", ["panzerfaust"], 61, [(73, 27, 15)], (20, 15), (40, 21), [[]], "weapons2/panzerfaust/pf"),   // die 0,75 s Vorlauf gibt es nur mit Originalwaffen, darum beginnt das Bild mit dem Schuss
            ("bio", ["pineapple", "grenade"], 0, [(1, 2, 10)], (7, 5), (12, 4), [[]], "weapons2/grenade/pineapple"),
            ("sun", ["flamethrower"], 0, [(0, 1, 20)], (7, 5), (12, 4), [[]], "weapons2/flamethrower/pu_flamethrower"),
            ("sniper", ["m1_garand_s", "k43"], 0, [(1, 5, 25), (1, 10, 20)], (29, 5), (34, 7), [[("tag_scope2", g + "v_m1_garand_scope2"), ("tag_flash", g + "v_m1_garand_silencer")], [("tag_scope", k + "v_kar98_scope2"), ("tag_flash", k + "v_kar98_silencer")]], "multiplayer/kar98/kar98_scope_pickup"),
            ("war", ["mortar"], 13, [(51, 14, 16)], (81, 8), (0, 13), [[]], "multiplayer/mortar/mortar_pickup"),
            ("ripper", ["m7", "gpg40"], 135, [(76, 9, 20), (72, 5, 10)], (164, 5), (173, 5), [[("tag_scope", g + "v_m1_garand_scope")], [("tag_scope", k + "v_kar98_scope")]], "multiplayer/kar98/kar98_gren_pickup"),
            ("enforcer", ["colt", "luger"], 0, [(1, 6, 20)], (7, 5), (12, 4), [[]], "weapons2/colt/ss_colt"),
            ("shock", ["mg42"], 0, [(1, 8, 20)], (19, 11), (30, 25), [[]], "multiplayer/mg42/mg42_pickup")]
        let halter: [String: [[(String, String)]]] = ["sniper": [[("tag_scope", g + "m1_garand_scp")], [("tag_scope", k + "kar98_scp")]], "ripper": [[("tag_flash", g + "m1_garand_att")], [("tag_flash", k + "kar98_att")]]]
        let laden = ["thompson": (16, 49), "mp40": (17, 48), "m1_garand": (44, 20), "kar98": (41, 23), "fg42": (17, 48), "colt": (17, 38), "luger": (17, 38), "m1_garand_s": (44, 20), "k43": (41, 23), "mg42": (53, 36)]   // reload1 aus weapon.cfg
        for a in waffen {
            for p in 0..<2 {
                let n = a.w[min(p, a.w.count - 1)], zwei = p == 0 ? "" : "2", gpg = n == "gpg40"
                try ich("v\(zwei)_\(a.n)", n, p, ruhe: gpg ? 125 : a.ruhe, a.schuss[min(p, a.schuss.count - 1)], gpg ? (128, 4) : a.weg, gpg ? (131, 5) : a.zieh, an: a.an[min(p, a.an.count - 1)], mindestens: a.schuss.map { min(40, $0.1 * 20 / $0.2) }.max()!, blitzt: a.n != "sniper", laden: laden[n])
                try dritte("w\(zwei)_\(a.n)", p, beschreibung(n).dritte, an: halter[a.n]?[p] ?? [])
            }
            if !a.liegt.isEmpty { try ding("g_" + a.n, a.liegt, gross: 1.25, seite: !["sun", "war"].contains(a.n)) }
        }

        // Rüstung gab es nicht: Helm, Rucksack und die Goldkiste aus dem Tresor stehen dafür. Der Tornister mit den Geheimpapieren ist der Verstärker
        for (n, d) in [("vial", "multiplayer/syringe/syringe"), ("medbox", "multiplayer/medpack/medpack_pickup"), ("medbox_l", "powerups/health/health_t1"), ("thigh", "players/temperate/allied/soldier/acc/backpack"), ("armor", "mapobjects/goldbox_sd/goldbox"), ("udamage", "multiplayer/secretdocs/secretdocs"),
                       ("a_mini", "multiplayer/ammopack/ammopack_pickup_s"), ("a_flak", "multiplayer/ammopack/ammopack_pickup"), ("a_pulse", "multiplayer/ammopack/ammopack_pickup_s"), ("a_rocket", "multiplayer/supplies/ammobox_wm"), ("a_bio", "multiplayer/supplies/ammobox_wm"), ("a_sniper", "multiplayer/ammopack/ammopack_pickup"), ("a_shock", "multiplayer/ammopack/ammopack_pickup"), ("a_war", "multiplayer/supplies/ammobox_wm"),
                       ("rocket", "ammo/rocket/rocket"), ("gel", "weapons2/grenade/pineapple"), ("gel2", "ammo/grenade1"), ("warhead", "multiplayer/mortar/mortar_shell"), ("chunk", "multiplayer/m1_garand/m1_garand_prj"), ("pack2", "players/temperate/axis/soldier/acc/backpack")] { try ding(n, d) }
        try ding("shell", "weapons2/shells/m_shell", gross: 0.45)
        try ding("keg", "multiplayer/adrenaline/adrenaline", gross: 1.8)
        try ding("shard", "players/temperate/allied/helmet", "players/temperate/allied/helmet_soldier.skin"); try ding("helm2", "players/temperate/axis/helmet", "players/temperate/axis/helmet_soldier.skin")

        // Bilder. Quadrate im Raum mischen sich nach Deckkraft oder leuchten
        func bildE(_ name: String, _ quelle: String, raum: String? = nil, gross: Float = 1) throws {
            guard let d = w.bild(quelle) else { throw ImportFehler(text: "Enemy Territory: picture \(quelle) is missing.") }; let b = try w.lies(d), m = Wolf.groesse(b), p = "gen/et/pic/\(name)", sh = raum == nil ? p : "gen/et/spr/\(name)"
            try schreib(p + d.suffix(4), b); if let raum { shader += "\(sh)\n{\n cull disable\n nopicmip\n {\n  clampmap \(p).tga\n  blendFunc \(raum)\n  rgbGen vertex\n  alphaGen vertex\n }\n}\n" }
            bilder += "et/\(name) \(sh) \(Int(Float(m.0) * gross)) \(Int(Float(m.1) * gross)) \(Int(Float(m.0) * gross / 2)) \(Int(Float(m.1) * gross / 2)) 1 1 0\n"
        }
        func drei(_ i: Int) -> String { String(("00" + String(i)).suffix(3)) }
        for i in 0..<12 { for (n, g) in [("boom", Float(2.4)), ("gross", 4.5), ("feuer", 0.7)] { try bildE("\(n)\(i)", "sprites/twiltb2/spr" + drei(i * 4), raum: "add", gross: g) }; try bildE("qualm\(i)", "sprites/explode1/spr" + drei(i * 2), raum: "blend", gross: 1.6) }
        for i in 1...5 { try bildE("blut\(i)", "models/weaphits/blood20\(i)") }
        for (n, q) in [("hammer", "knife"), ("mini", "thompson"), ("flak", "m1_garand"), ("pulse", "fg42"), ("eight", "panzerfaust"), ("bio", "pineapple"), ("sun", "flamethrower"), ("sniper", "mauser"), ("war", "mortar"), ("ripper", "m1_garand_gren"), ("enforcer", "colt"), ("shock", "mg42")] { try bildE("i_" + n, "icons/iconw_\(q)_1_select") }
        for (n, q) in [("mini", "mp40"), ("flak", "kar98"), ("bio", "grenade"), ("ripper", "kar98_gren"), ("enforcer", "luger")] { try bildE("i2_" + n, "icons/iconw_\(q)_1_select") }
        for (n, q) in [("cross", "gfx/2d/crosshaira"), ("health", "gfx/hud/ic_health"), ("stamina", "gfx/hud/ic_stamina"), ("power", "gfx/hud/ic_power"), ("tot", "gfx/hud/pm_death"), ("load", "gfx/loading/camp_map"), ("shot", "levelshots/unknownmap")] { try bildE(n, q) }
        for k in Einstellungen.maps where k.heimat == .et { try bildE("shot_" + k.id, "levelshots/" + (EtKarte.arenen[k.id]?.datei ?? "")) }
        /// Zeichen aus einer Tafel (Beschreibung .dat wie in Quake 3), jedes als eigenes Bild in gleicher Höhe und mit seiner Laufweite
        func schriftE(_ datei: String, _ gross: Int, _ kurz: String, _ zeichen: [Int]) throws {
            let d = try w.lies("fonts/\(datei)_\(gross).dat"); var tafeln: [String: (w: Int, h: Int, px: Bytes)] = [:]; guard d.count >= 256 * 80 else { throw ImportFehler(text: "Enemy Territory: a font is damaged.") }
            for c in zeichen {
                let o = 80 * c, oben = d.i32(o + 4), weit = d.i32(o + 16), bh = d.i32(o + 24), n = Wolf.sauber(d.name(o + 48, 32)); guard weit > 0, weit < 200, bh > 0, let q = w.bild(n) else { continue }
                if tafeln[q] == nil { tafeln[q] = try Wolf.tga(w.lies(q)) }; let t = tafeln[q]!, x0 = Int((d.f32(o + 28) * Float(t.w)).rounded()), y0 = Int((d.f32(o + 32) * Float(t.h)).rounded()), x1 = Int((d.f32(o + 36) * Float(t.w)).rounded()), hoch = gross * 5 / 4
                var z = Bytes([0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, UInt8(weit), 0, UInt8(hoch), 0, 32, 8])
                for y in (0..<hoch).reversed() { for x in 0..<weit { let r = y - (gross - oben), s = r < bh && r >= 0 && x < x1 - x0 && y0 + r < t.h && x0 + x < t.w ? t.px[((y0 + r) * t.w + x0 + x) * 4 + 3] : 0; z += [255, 255, 255, s] } }
                try schreib("gen/et/pic/\(kurz)\(c).tga", z); bilder += "et/\(kurz)\(c) gen/et/pic/\(kurz)\(c) \(weit) \(hoch) 0 0 1 1 0\n"
            }
        }
        try schriftE("courbd", 30, "f", Array(33..<127)); try schriftE("ariblk", 27, "t", Array(47..<58) + [65, 72, 80, 88])   // Ziffern, Schrägstrich, H, P und X für die Anzeige

        // Spuren an der Wand
        for (n, q, zeile) in [("bullet", "gfx/damage/bullet_mrk", "blend"), ("burn", "gfx/damage/burn_med_mrk", "GL_ZERO GL_ONE_MINUS_SRC_COLOR"), ("blood", "sprites/blood_dot1", "blend")] {
            guard let d = w.bild(q) else { throw ImportFehler(text: "Enemy Territory: picture \(q) is missing.") }; let p = "gen/et/mark/\(n)"; try schreib(p + d.suffix(4), w.lies(d))
            shader += "\(p)\n{\n polygonOffset\n {\n  clampmap \(p).tga\n  blendFunc \(zeile)\n  rgbGen vertex\n  alphaGen vertex\n }\n}\n"
        }

        // Klänge. Soldaten sind stumm wie im Original, man hört den Einschlag
        func ton(_ n: String) throws -> ([Float], Int) { try leseWav(w.lies("sound/\(n).wav")) }
        for (n, q) in [("hammer", "knife/knife_slash1"), ("hammer2", "knife/knife_slash2"), ("hammer3", "knife/knife_slash3"), ("mini", "thompson/thompson_fire"), ("mini2", "mp40/mp40_fire"), ("flak", "garand/m1_fire"), ("flak2", "k43/k43_fire"), ("pulse", "fg42/fg42_fire"), ("eight", "rocket/rocket_fire"), ("bio", "grenade/gren_throw"), ("sun", "flamethrower/flame_up"), ("sniper", "garand/m1_fire_silence"), ("sniper2", "k43/k43_fire_silence"), ("war", "mortar/mortar_fire"),
                       ("ripper", "garand/m1_fire_grenade"), ("ripper2", "k43/k43_fire_grenade"), ("enforcer", "colt/colt_fire"), ("enforcer2", "luger/luger_fire"), ("shock", "mg42/mg42_fire")] { try klang("et", n, ton("weapons/" + q), schuss: true) }
        for (n, q) in [("boom", "weapons/rocket/rocket_expl"), ("gelhit", "weapons/grenade/gren_expl"), ("nuke", "weapons/mortar/mortar_expl1"), ("rocketfly", "weapons/rocket/rocket_fly"), ("spin", "weapons/rocket/rocket_charge"), ("shellfly", "weapons/mortar/mortar_fly"), ("flame", "weapons/flamethrower/flame_fire"), ("bounce", "weapons/grenade/bounce_hard1"), ("fist", "weapons/knife/knife_hit1"), ("fistwall", "weapons/knife/knife_hitwall1"),
                       ("tele", "misc/rank_up"), ("w_pkup", "misc/w_pkup"), ("am_pkup", "misc/am_pkup"), ("ar_pkup", "misc/w_pkup"), ("health", "misc/health_pickup"), ("bighealth", "misc/health_pickup"), ("amp", "misc/skill_up"), ("gib", "player/gib"), ("gasp", "player/gasp"), ("land", "player/land_hurt")]
            + (1...4).flatMap({ [("pain\($0)", "weapons/impact/flesh\($0)"), ("death\($0)", "weapons/impact/flesh\(6 - $0)"), ("stein\($0)", "weapons/impact/stone\($0)")] }) { try klang("et", n, ton(q)) }
        for (n, q) in [("door", "movers/doors/door2_open"), ("doorend", "movers/doors/door2_close"), ("lift", "world/machine_02"), ("liftend", "movers/doors/door2_close"), ("button", "movers/switches/butn2"), ("pad", "world/steam_01"), ("quad", "weapons/flamethrower/flame_burn"), ("respawn", "misc/skill_up"), ("splash", "player/water_in"), ("waterin", "player/water_in"), ("waterout", "player/water_out"), ("ampout", "misc/skill_up"), ("change", "weapons/misc/change"), ("shell", "weapons/misc/shell_stone1")]
            + (1...4).flatMap({ [("step\($0)", "player/footsteps/stone\($0)"), ("metal\($0)", "player/footsteps/metal\($0)")] }) { try beiwerk("et", n, ton(q)) }
    }
}
