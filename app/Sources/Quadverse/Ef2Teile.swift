import Foundation
#if canImport(simd)
import simd
#endif

/// Figuren, Waffen, Waren, Anzeige und Klänge von Elite Force II. Dateinamen und Bildfolgen wie bei Enemy Territory, siehe EtTeile.swift.
extension Importer {
    func eliteForce(_ w: Wolf) throws {
        let mass = Ef2Karte.mass, titel = "Elite Force II"
        /// Shader einer Modellfläche unter eigenem Namen. nil: Dort ist nichts zu sehen
        func stoff(_ n: String) throws -> String? {
            if n.hasSuffix("/empty") || n.hasSuffix("nodraw") { return nil }; if let z = erledigt["efm " + n] { return z.isEmpty ? nil : z }
            var z = "gen/ef/m/" + Wolf.ohneEndung(n).split(separator: "/").suffix(2).joined(separator: "_").prefix(46); if erledigt[z] != nil { z += "_\(erledigt.count)" }
            guard let r = try? stoffE(w, w.skript(n) != nil ? n : Wolf.ohneEndung(n), .raum).text, r.contains("{") else { erledigt["efm " + n] = ""; return nil }; shader += "\(z)\n{\n\(r)}\n"; erledigt[z] = z; erledigt["efm " + n] = z; return z
        }
        func teil(_ m: inout Modell, _ r: Wolf.Rumpf, _ t: Wolf.Tiki, _ lagen: [[Pose]], gross: Float, tiefer: Float = 0) throws {
            for f in r.flaechen where !f.tri.isEmpty && !t.weg.contains(f.name) {
                guard let q = t.stoffe[f.name], let sh = try stoff(q) else { continue }
                m.flaechen.append(.init(shader: sh, tri: f.tri, st: f.st, bilder: lagen.map { r.punkte(f, $0).map { $0 * gross - V3(0, 0, tiefer) } }))
            }
        }
        func dazu(_ name: String, _ m: Modell) throws { guard !m.flaechen.isEmpty else { throw ImportFehler(text: "\(titel): model \(name) is empty.") }; try schreib("gen/ef/\(name).md3", m.md3()) }
        func ding(_ name: String, _ tik: String, gross: Float? = nil) throws {
            let t = try w.tiki("models/" + tik), r = try w.rumpf(t); var m = Modell(flaechen: []); try teil(&m, r, t, [r.lage()], gross: (gross ?? t.mass) * mass)
            let alle = m.flaechen.flatMap { $0.bilder[0] }; guard let p = alle.first else { return try dazu(name, m) }; let mitte = (alle.reduce(p) { simd_min($0, $1) } + alle.reduce(p) { simd_max($0, $1) }) / 2   // manche schweben im Original weit über ihrem Ort
            for i in m.flaechen.indices { m.flaechen[i].bilder[0] = m.flaechen[i].bilder[0].map { $0 - mitte } }; try dazu(name, m)
        }
        func reihe(_ b: Wolf.Bewegung, _ n: Int, schleife: Bool = false) -> [Int] { (0..<n).map { schleife ? $0 * b.bilder.count / n : $0 * (b.bilder.count - 1) / max(1, n - 1) } }

        // Figuren: Die Beine laufen, die Arme halten ein Gewehr. Alle Waffen passen in die rechte Hand dieser Haltung.
        var hand: [[Pose]] = []
        for (nr, (tik, art)) in [("dm_munro", "male"), ("dm_telsia", "female"), ("dm_klingon_merc-boss", "male")].enumerated() {
            let t = try w.tiki("models/char/\(tik).tik"), r = try w.rumpf(t), zahl = nr == 0 ? "" : "\(nr + 1)"
            func b(_ n: String) throws -> Wolf.Bewegung { try w.bewegung("models/char/base-\(art)2/\(n).ska") }
            let ruhe = try b("idle1"), lauf = try b("run"), zielt = try b("comp-rifle-idle"), feuert = try b("comp-rifle-fire"), springt = try b("jump-run-middle"), leidet = try b("pain-chest")
            var l = reihe(ruhe, 7, schleife: true).map { r.lage(ruhe, $0, oben: zielt, $0 * zielt.bilder.count / ruhe.bilder.count) } + reihe(lauf, 6, schleife: true).map { r.lage(lauf, $0, oben: zielt, 0) }
            l += reihe(lauf, 6, schleife: true).enumerated().map { r.lage(lauf, $1, oben: feuert, $0 % feuert.bilder.count) } + [0, 2, 4].map { r.lage(ruhe, 0, oben: feuert, $0) } + [r.lage(springt, 0, oben: zielt, 0), r.lage(leidet, leidet.bilder.count / 2)]
            for n in ["run-back", "strafe-L", "strafe-R", "jump-crouch-air"] { let a = try b(n); l += reihe(a, 6, schleife: true).map { r.lage(a, $0, oben: zielt, 0) } }   // Schwimmen gab es nicht, dort zieht man die Beine an
            let landet = try b("jump-run-end"); l.append(r.lage(landet, 0, oben: zielt, 0))
            for (n, k) in [("death2", 13), ("death-knockback", 12), ("death-knockforward", 13)] { let a = try b(n); l += reihe(a, k).map { r.lage(a, $0) } }
            var m = Modell(flaechen: []); try teil(&m, r, t, l, gross: mass, tiefer: 24); try dazu("player" + zahl, m)   // der Ursprung liegt hier 24 über den Füßen
            guard let rechts = r.knochen.firstIndex(where: { $0.name == "tag_rhand" }), let kopf = r.knochen.firstIndex(where: { $0.name == "bip01 head" }) else { throw ImportFehler(text: "\(titel): a figure lacks its hand or head.") }
            hand.append(l.prefix(Self.lebend).map { Pose(q: $0[rechts].q, t: $0[rechts].t * mass - V3(0, 0, 24)) })
            // Der Kopf allein, er fliegt bei Volltreffern davon
            func amKopf(_ k: Int) -> Bool { var k = k; while k >= 0 { if k == kopf { return true }; k = r.knochen[k].eltern }; return false }
            var k = r; for (i, f) in r.flaechen.enumerated() {
                let oben: [Bool] = f.ecken.map { amKopf($0.max { $0.teil < $1.teil }?.knochen ?? 0) }
                let tri: [Int] = stride(from: 0, to: f.tri.count, by: 3).flatMap { d -> [Int] in let e = Array(f.tri[d..<d + 3]); return e.allSatisfy { oben[$0] } ? e : [] }
                k.flaechen[i] = .init(name: f.name, tri: tri, st: f.st, ecken: f.ecken)
            }
            let steht = r.lage(ruhe, 0), mitte = steht[kopf].t; var allein = Modell(flaechen: []); try teil(&allein, k, t, [steht.map { Pose(q: $0.q, t: $0.t - mitte) }], gross: mass); try dazu("head" + zahl, allein)
        }

        for (kurz, wer) in [("r", "red"), ("b", "blue")] { let t = try w.tiki("models/item/ctf_\(wer)flag.tik"), r = try w.rumpf(t); var m = Modell(flaechen: []); try teil(&m, r, t, [r.lage()], gross: mass); try flagge("ef", kurz, m, nil) }

        // Waffen. Ich-Ansicht aus dem Auge gesehen, 20 Bilder je Sekunde: Schuss, ein Bild Ruhe, 5 Ziehen, 5 Wegstecken, die Ruhebewegung und bei Waffen mit Magazin das Nachladen
        let waffen: [(n: String, datei: String, schuss: [String], ruhe: String, zieh: String, weg: String)] = [
            ("hammer", "batleth", ["fire-l-jab"], "idle01", "raise", "down"), ("mini", "burstrifle", ["fire-g5-1", "fire-g5-2", "fire-g5-3"], "idle1", "raise", "down"), ("flak", "fieldassaultrifle", ["fire1"], "idle1", "raise", "down"),
            ("pulse", "compressionrifle", ["fire1"], "idle1", "raise", "down"), ("eight", "photon", ["fire-1"], "idle", "raise", "down"), ("bio", "grenadelauncher", ["fire-a"], "idle-a", "raise", "down-a"), ("sun", "phaser", ["fire"], "idle1", "raise", "down"),
            ("sniper", "sniperrifle", ["fire1"], "idle1", "raise", "down"), ("war", "rom-radgun", ["fire1"], "idle", "raise", "down"), ("ripper", "attrex-rifle", ["fire1"], "idle", "raise", "down"), ("enforcer", "tetryon", ["fire"], "idle", "raise", "down"), ("shock", "imod", ["fire1"], "idle", "raise", "down"),
            ("four", "rom-disruptor", ["fire1"], "idle", "raise", "down"), ("five", "drull-staff", ["fire-swipe"], "idle", "raise", "down")]
        for a in waffen {
            let t = try w.tiki("models/weapons/viewmodel-\(a.datei).tik"), r = try w.rumpf(t), ort = t.modell.split(separator: "/").dropLast().joined(separator: "/")
            func b(_ n: String) throws -> Wolf.Bewegung { try w.bewegung("\(ort)/\(n).ska") }
            let schuss = try a.schuss.map(b).flatMap { b in b.bilder.indices.map { r.lage(b, $0) } }.prefix(40), ruhe = try r.lage(b(a.ruhe)), zieh = try b(a.zieh), weg = try b(a.weg)
            var m = Modell(flaechen: []); var folge = Array(schuss); folge.append(ruhe); folge += reihe(zieh, 5).map { r.lage(zieh, $0) }; folge += reihe(weg, 5).map { r.lage(weg, $0) }; let spiel = try b(a.ruhe); folge += reihe(spiel, Self.spiel, schleife: true).map { r.lage(spiel, $0) }; if !["hammer", "sun", "sniper", "war", "four"].contains(a.n) { let laden = try b("reload"); folge += reihe(laden, Self.spiel).map { r.lage(laden, $0) } }; try teil(&m, r, t, folge, gross: 1); try dazu("v_" + a.n, m)
            let d = try w.tiki("models/weapons/worldmodel-\(a.datei).tik"), q = try w.rumpf(d), l = q.lage()
            for (i, h) in hand.enumerated() { var m = Modell(flaechen: []); try teil(&m, q, d, h.map { h in l.map { Pose(q: h.q * $0.q, t: h.q.act($0.t) + h.t / mass) } }, gross: mass); try dazu("w\(i == 0 ? "" : "\(i + 1)")_\(a.n)", m) }
            if a.n != "hammer" { var m = Modell(flaechen: []); try teil(&m, q, d, [l], gross: 1.3 * mass / 0.65); try dazu("g_" + a.n, m) }
        }
        for (n, t) in [("vial", "health_small-hypospray"), ("medbox", "health_large-hypospray"), ("medbox_l", "holdable_medkit"), ("keg", "powerup_protection"), ("shard", "armor_small_shield"), ("thigh", "armor_medium_shield"), ("armor", "armor_large_shield"), ("udamage", "powerup_strength"),
                       ("a_mini", "ammo_small"), ("a_flak", "ammo_large"), ("a_pulse", "ammo_large"), ("a_rocket", "ammo_fed_large"), ("a_bio", "ammo_fed_small"), ("a_sniper", "ammo_fed_large"), ("a_shock", "ammo_idryll_small"), ("a_war", "ammo_idryll_large")] { try ding(n, "item/\(t).tik") }
        try ding("gel", "weapons/projectile_grenade.tik"); try ding("chunk", "weapons/projectile_burstrifle.tik")

        // Bilder. Im Raum leuchten sie alle, bis auf Rauch und Blut
        func bildF(_ name: String, _ quelle: String, raum: String? = nil, gross: Float = 1) throws {
            guard let d = w.bild(quelle) else { throw ImportFehler(text: "\(titel): picture \(quelle) is missing.") }; let b = try Wolf.dds(w.lies(d)), p = "gen/ef/pic/\(name)", sh = raum == nil ? p : "gen/ef/spr/\(name)"
            try schreib(p + ".tga", Wolf.alsTga(b)); if let raum { shader += "\(sh)\n{\n cull disable\n nopicmip\n {\n  clampmap \(p).tga\n  blendFunc \(raum)\n  rgbGen vertex\n  alphaGen vertex\n }\n}\n" }
            bilder += "ef/\(name) \(sh) \(Int(Float(b.w) * gross)) \(Int(Float(b.h) * gross)) \(Int(Float(b.w) * gross / 2)) \(Int(Float(b.h) * gross / 2)) 1 1 0\n"
        }
        for i in 0..<12 { try bildF("boom\(i)", "textures/sprites/expl/expl00" + String(format: "%02d", 1 + 2 * i), raum: "add"); try bildF("feuer\(i)", "textures/sprites/fireexpl/fireexpl-" + String(format: "%02d", 1 + i), raum: "add") }
        for (n, q) in [("ring", "sprites/plasmaring-small-blue"), ("ring2", "sprites/plasmaring-blue"), ("stern", "sprites/spaceflare"), ("funke", "sprites/redsparkle")] { try bildF(n, "textures/" + q, raum: "add") }
        for (n, q) in [("spike", "comp_rifle/viewmodel/compressionspike"), ("kugel", "rom_radgun/viewmodel/saturation_sphere"), ("glut", "rom_radgun/viewmodel/saturation_flare"), ("gas", "attrexian_rifle/viewmodel/attrex-gas"), ("tetryon", "g-gun/viewmodel/tetryontrail"), ("aufprall", "phaser/viewmodel/phaser_impact01"), ("drull", "drull_staff/viewmodel/drullspike"), ("welle", "drull_staff/viewmodel/shockwave1")] { try bildF(n, "models/weapons/" + q, raum: "add") }
        try bildF("qualm", "textures/sprites/smoke", raum: "blend"); for i in 1...2 { try bildF("blut\(i)", "models/fx/blood/bloodmap\(i)", raum: "blend"); try bildF("blutg\(i)", "models/fx/blood/greenblood\(i)", raum: "blend") }
        for (n, q) in [("hammer", "staff"), ("mini", "burst"), ("flak", "assult"), ("pulse", "comp"), ("eight", "photon"), ("bio", "launcher"), ("sniper", "sniper"), ("war", "radgun"), ("ripper", "attrex"), ("enforcer", "ggun"), ("shock", "imod"), ("four", "disruptor"), ("five", "staff")] { try bildF("i_" + n, "sysimg/icons/items/wep_" + q) }
        for (n, q) in [("cross", "textures/sprites/crosshair/crosstrek"), ("load", "sysimg/menu/load/new-load-fed-symbol"), ("logo", "sysimg/menu/main/logo-words"), ("hudh", "sysimg/hud/hud_health_bkg"), ("huda", "sysimg/hud/hud_ammo_bkg"), ("hudb", "sysimg/hud/hud_battery_bkg"), ("top1", "sysimg/hud/ammo_hud_top-01-bkg"), ("top2", "sysimg/hud/ammo_hud_top-02-bkg"), ("top3", "sysimg/hud/ammo_hud_top-03-bkg"),
                       ("barh", "sysimg/hud/health_bar"), ("barr", "sysimg/hud/armor_bar"), ("bara", "sysimg/hud/ammo_bar-gutter"), ("barb", "sysimg/hud/battery_bar-gutter"), ("radar", "sysimg/hud/radar/radar_frame"), ("netz", "sysimg/hud/radar/ground-plane"), ("punkt", "sysimg/hud/radar/blip"), ("strength", "sysimg/icons/items/powerup_strength")] { try bildF(n, q) }
        for k in Einstellungen.maps where k.heimat == .ef { try bildF("shot_" + k.id, "sysimg/mapshots/" + k.datei) }

        /// Schrift des Spiels (.ritualfont): Für jedes Zeichen steht dort, auf welcher Tafel und wo es liegt
        func schriftF(_ datei: String, _ kurz: String, _ zeichen: [Int]) throws {
            var zahlen: [String: [Float]] = [:], wo = ""
            for z in String(decoding: try w.lies("fonts/\(datei).ritualfont"), as: UTF8.self).split(whereSeparator: { $0.isWhitespace || $0 == "{" || $0 == "}" }) { if let f = Float(z) { zahlen[wo, default: []].append(f) } else { wo = z.lowercased() } }
            guard let hoch = zahlen["height"]?.first.map({ Int($0) }), let platz = zahlen["indirections"], platz.count == 256, let ort = zahlen["locations"] else { throw ImportFehler(text: "\(titel): font \(datei) is damaged.") }; var tafeln: [Int: (w: Int, h: Int, px: Bytes)] = [:]
            for c in zeichen {
                let i = Int(platz[c]), n = Int(zahlen["shaderindices"]?[c] ?? 0); guard i >= 0, 4 * i + 3 < ort.count else { continue }
                if tafeln[n] == nil { tafeln[n] = try Wolf.dds(w.lies("sysimg/fonts/\(datei)\(n == 0 ? "" : "-\(n)").dds")) }; let t = tafeln[n]!, x0 = Int(ort[4 * i]), y0 = Int(ort[4 * i + 1]), breit = Int(ort[4 * i + 2]); guard breit > 0, x0 + breit <= t.w, y0 + hoch <= t.h else { continue }
                var z = (w: breit + 1, h: hoch, px: Bytes(repeating: 0, count: (breit + 1) * hoch * 4)); for y in 0..<hoch { for x in 0...breit { let o = (y * (breit + 1) + x) * 4; for j in 0..<3 { z.px[o + j] = 255 }; if x < breit { z.px[o + 3] = t.px[((y0 + y) * t.w + x0 + x) * 4 + 3] } } }
                try schreib("gen/ef/pic/\(kurz)\(c).tga", Wolf.alsTga(z)); bilder += "ef/\(kurz)\(c) gen/ef/pic/\(kurz)\(c) \(breit + 1) \(hoch) 0 0 1 1 0\n"
            }
        }
        try schriftF("facfont-20", "f", Array(33..<127)); try schriftF("serpentinemedium-24", "t", Array(33..<127))

        // Strahlen und Spuren an der Wand
        for (n, q) in [("phaser", "phaser/viewmodel/phaserbeam_01"), ("phaser2", "phaser/viewmodel/phaserbeam_03"), ("imod", "i-mod/viewmodel/imodbeam_01"), ("arc", "attrexian_rifle/viewmodel/attrex-beam"), ("tetryon", "g-gun/viewmodel/tetryonbeam-01"), ("burst", "comp_rifle/viewmodel/compressionbeam_01"), ("assault", "assault_rifle/viewmodel/assaultbeam")] {
            guard let d = w.bild("models/weapons/" + q) else { throw ImportFehler(text: "\(titel): picture \(q) is missing.") }; let p = "gen/ef/beam/\(n)"; try schreib(p + ".tga", Wolf.alsTga(Wolf.dds(w.lies(d))))
            shader += "\(p)\n{\n cull disable\n nomipmaps\n {\n  map \(p).tga\n  blendFunc add\n  rgbGen vertex\n }\n}\n"
        }
        for (n, q, zeile) in [("bullet", "models/weapons/burst_rifle/viewmodel/burstblastmark", "blend"), ("burn", "textures/sprites/blastmark-01", "GL_ZERO GL_ONE_MINUS_SRC_ALPHA"), ("blood", "models/fx/blood/bloodmap2", "blend"), ("bloodg", "models/fx/blood/greenblood2", "blend")] {
            guard let d = w.bild(q) else { throw ImportFehler(text: "\(titel): picture \(q) is missing.") }; let p = "gen/ef/mark/\(n)"; try schreib(p + ".tga", Wolf.alsTga(Wolf.dds(w.lies(d))))
            shader += "\(p)\n{\n polygonOffset\n {\n  clampmap \(p).tga\n  blendFunc \(zeile)\n  rgbGen vertex\n  alphaGen vertex\n }\n}\n"
        }

        // Klänge
        func ton(_ n: String) throws -> ([Float], Int) { try leseWav(w.lies("sound/\(n).wav")) }
        for (n, q) in [("hammer", "bat-leth/batleth-mainattack2"), ("mini", "burstrifle/burst_fire"), ("minialt", "burstrifle/burst_gren"), ("flak", "fieldassaultrifle/field_shotmix5"), ("flakalt", "fieldassaultrifle/field_low1"), ("pulse", "comprifle/compfire1"), ("pulsealt", "comprifle/compaltfire1"), ("eight", "photon/photon_fire01"), ("bio", "grenade/grenfire1"),
                       ("sun", "phaser/phaser_kill"), ("sunalt", "phaser/phaser_alt"), ("sundown", "phaser/phaser_kill_stop"), ("sniper", "sniper/sniper_fire3"), ("war", "radgun/rad_fire"), ("waralt", "radgun/rad_altfire"), ("ripper", "attrexrifle/attrifle_fire02"), ("ripperalt", "attrexrifle/attrifle_altfire02"), ("enforcer", "tetryon/tetryon_fire"), ("enforceralt", "tetryon/tetryon_altfire"), ("shock", "imod/imodfire"), ("shockalt", "imod/imod_altfire"), ("four", "disruptor/disruptor4"), ("fouralt", "disruptor/disruptor4alt"), ("five", "staff/staff_fire"), ("fivealt", "staff/staff_forecefield")] { try klang("ef", n, ton("weapons/" + q), schuss: true) }
        for (n, q) in [("boom", "impact/explosion/expl_energy1"), ("gelhit", "impact/explosion/cluster2a"), ("photonhit", "impact/explosion/explo_borg01"), ("nuke", "weapons/radgun/rad_explo2"), ("rocketfly", "weapons/photon/photon_travel03"), ("shellfly", "weapons/radgun/rad_loop1"), ("disfly", "weapons/disruptor/disruptor_loop"), ("stafffly", "weapons/staff/staff_projloop"), ("gelfly", "weapons/grenade/gren_loop"), ("bounce", "weapons/grenade/gren_bounce"), ("ballbounce", "weapons/tetryon/tetryon_bounce"), ("goo", "weapons/attrexrifle/attrifle_goo"), ("fist", "weapons/bat-leth/bat_impactflesh"), ("fistwall", "weapons/bat-leth/bat_impactworld"),
                       ("tele", "environment/transporter/transport_fast"), ("w_pkup", "weapons/powerup/weapon_pickup"), ("am_pkup", "misc/mp_pickup2"), ("ar_pkup", "misc/mp_pickup3"), ("health", "weapons/powerup/hypospray_pickup"), ("shardpick", "misc/mp_armorshard"), ("vialpick", "misc/mp_healthshard"), ("bighealth", "weapons/powerup/hypospray_pickup"), ("amp", "weapons/powerup/rune2"), ("gib", "weapons/bat-leth/bat_impactflesh"), ("gasp", "player/player_rebreath"), ("land", "chars/human/human_land"), ("zoom", "weapons/sniper/sniper_zoom1a")] { try klang("ef", n, ton(q)) }
        // Stimmen der drei Figuren, sie liegen als MP3 bei den Dialogen
        for (kurz, wer) in [("", "munro"), ("b", "telsia"), ("c", "lurok")] { for (n, q) in [("pain1", "damage"), ("pain2", "hurt"), ("pain3", "shortp"), ("pain4", "collpain"), ("death1", "longp"), ("death2", "collpain"), ("death3", "longp"), ("death4", "shortp"), ("jump", wer == "munro" ? "jump1" : "grunt")] { try schreibMP3("gen/ef/snd/\(n)\(kurz)", w.lies("loc/eng/sound/dialog/combat/\(wer)_\(q).mp3")) } }
        for (n, q) in [("door", "doors/enterprise_door1"), ("doorend", "doors/lrg_01_stop"), ("lift", "environment/machine/lift3_looponly"), ("liftend", "environment/machine/lift3stop"), ("button", "environment/computer/lcars_yes"), ("pad", "environment/energy/electricfield1"), ("quad", "weapons/powerup/rune1"), ("respawn", "weapons/powerup/item_respawn"), ("splash", "footsteps/splash/water_lite1"), ("waterin", "footsteps/wade/water_wade1"), ("waterout", "footsteps/wade/water_wade2"), ("ampout", "player/shielddown"), ("change", "weapons/weapon_tin"), ("noammo", "weapons/noammo")]
            + (1...4).flatMap({ [("step\($0)", "footsteps/concrete/concrete\($0)"), ("metal\($0)", "footsteps/metal/step_metal\($0)")] }) { try beiwerk("ef", n, ton(q)) }
    }
}
