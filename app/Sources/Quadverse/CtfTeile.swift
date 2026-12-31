import Foundation
#if canImport(simd)
import simd
#endif

/// Capture the Flag: Flaggen, rote und blaue Figuren, Zeichen und Klänge. Quake 3 bringt alles selbst mit. Doom, Duke, Hexen II, Enemy Territory und Half-Life kannten es nicht, ihre Flaggen entstehen aus dem, was ihre Dateien hergeben.
/// Was in einer Ausgabe fehlt, ersetzt cg_era.c durch das aus Quake 3.
extension Importer {
    /// Maps, die in den gewählten Ordnern fehlen: Quake und Quake II brauchen für CTF das Paket dazu, bei Turok 2 haben CD und Remaster verschiedene. Dieselbe Regel wie `da` beim Import
    static func fehlende(_ d: Spieldaten) -> Set<String> {
        func paks(_ p: String, _ m: String) -> Bool { (try? Paks(URL(filePath: p)))?.hat("maps/\(m).bsp") == true || Paks.neben(p, "maps/\(m).bsp") != nil }
        let ut = d.ut.isEmpty ? nil : Unreal(URL(filePath: d.ut)), u4 = d.ut4.isEmpty ? nil : Unreal(URL(filePath: d.ut4), ut4: true), neu = TurokNeu.paket(URL(filePath: d.turok)) != nil, oa = OpenArena.ist(d.q3)
        return Set(Einstellungen.maps.filter { k in
            guard k.ctf || k.heimat == .turok || k.heimat == .q3, d.spiele.contains(k.heimat) else { return false }
            switch k.heimat { case .q1: return !paks(d.q1, k.id); case .q2: return !paks(d.q2, k.id); case .ut: return ut?.hat(k.datei) != true; case .ut4: return u4?.hat(k.datei) != true; case .turok: return k.neu != neu; case .q3: return oa; default: return false }
        }.map(\.id))
    }
    static let teams: [(kurz: String, ton: V3)] = [("r", V3(0.8, 0.27, 0.22)), ("b", V3(0.24, 0.38, 0.85))]
    /// Bilder je Flagge, wie FLAG_FRAMES in cg_era.c
    static let flaggenBilder = 48

    func ctfTeile(_ wad: Wad, _ q1: Paks, _ q2: Paks) throws {
        for (nr, team) in Self.teams.enumerated() {
            let t = team.kurz, hell = simd_min(team.ton * 1.5, V3(repeating: 1)) * 255
            if !daten.doom.isEmpty { try gemalt("d", t, nr == 0 ? V3(255, 20, 20) : V3(30, 30, 255), (try? wad.lies("M_SKULL1")).map(doomBild)) }
            if let g = duke { try gemalt("duke", t, nr == 0 ? V3(200, 44, 20) : V3(10, 10, 190), try? g.bild(2813)) }   // das Atomzeichen aus dem Menü
            if let g = blut { try gemalt("bl", t, nr == 0 ? V3(150, 16, 12) : V3(24, 32, 150), (try? g.bild(3558)).map { b in let k = min(1, 20 / Float(max(b.w, b.h))), w = Int(Float(b.w) * k), h = Int(Float(b.h) * k); var z = Bild(w, h); for i in 0..<w * h { z.px[i] = b.px[Int(Float(i / w) / k) * b.w + Int(Float(i % w) / k)] }; return z }) }   // der Schädel der Flaggen aus Blood
            if let h = halb {
                if let p = try? Puppe(h, "flag"), p.folgen > 3 {   // der weiße Stoff wird rot oder blau
                    let sh = try stoffe(p), stoff = (0..<p.bilder).first { (try? p.bild($0).name.hasPrefix("main")) == true } ?? 0
                    let m = try p.modell((0..<Self.flaggenBilder).map { p.raum(p.gelenke(3, Float($0 % 24) / 24 * Float(p.laenge(3) - 1))) }, shader: { $0 == stoff ? "gen/hl/flag" + t : sh[$0] })
                    let b = gefaerbt("hl", try p.bild(stoff).bild) { c in hell * min(1.2, (0.3 * c.x + 0.59 * c.y + 0.11 * c.z) / 150) }; try flagge("hl", t, m, b); try tafel("hl", t, b)
                } else {
                    var b = Bild(64, 48); for i in b.px.indices { b.px[i] = Unreal.farbe(Int(hell.x * 0.8), Int(hell.y * 0.8), Int(hell.z * 0.8)) }
                    if let l = try? h.abdruck("{lambda01") { for i in b.px.indices { let x = i % 64 - 16, y = i / 64 - 8; if x >= 0, x < 32, y >= 0, y < 32, l.deck[y * l.h / 32 * l.w + x * l.w / 32] > 100 { b.px[i] = Unreal.farbe(240, 240, 240) } } }
                    try flagge("hl", t, tuch("gen/hl/flag" + t, "hl"), b); try tafel("hl", t, b)
                }
            }
            if let p = hexen2, let b = try? p.lies("models/flag.mdl") {   // stand im Original auf den Zinnen, dort nur in Rot
                let (m, h) = try mdl(b, shader: "gen/h2/flag" + t); if let rot = h.first {
                    let b = nr == 0 ? rot : gefaerbt("h2", rot) { c in c.x > 2 * c.y && c.x > 2 * c.z ? V3(c.z, c.y, c.x * 1.4) : c }
                    try flagge("h2", t, m, b, mal: 2); try tafel("h2", t, Self.ausschnitt(b, 0, 0, 72, 27))
                }
            }
            if let w = wolf, let n = try? w.netz("models/mapobjects/cmarker/cmarker_flag"), let k = try? Wolf.tga(w.lies("models/mapobjects/cmarker/cflagneutral.tga")) {   // der Wimpel am Baukasten, nur der Stoff: ohne Kreis und Zeichen
                var b = Bild(k.w, k.h); let s = k.w / 256 == 0 ? 1 : k.w / 256
                for i in b.px.indices {
                    let y = i / k.w, x = i % k.w, o = i * 4, q = (y * k.w + x % (22 * s)) * 4, l = Float(k.px[(x < 126 * s && abs(y - k.h / 2) < 52 * s ? q : o) + 1]); if k.px[o + 3] < 128 { continue }
                    let c = hell * min(1.3, l / 70); b.px[i] = Unreal.farbe(Int(min(255, c.x)), Int(min(255, c.y)), Int(min(255, c.z)))
                }
                let bilder = n.flaechen.map { f in Modell.Flaeche(shader: "gen/et/flag" + t, tri: f.tri, st: f.st, bilder: (0..<Self.flaggenBilder).map { f.bilder[$0 * f.bilder.count / Self.flaggenBilder] }) }
                try flagge("et", t, Modell(flaechen: bilder), b); try tafel("et", t, Self.teil(b, 0, 0, b.w, b.h, auf: 64))
            }
            if !daten.q1.isEmpty {
                if let b = try? q1.lies("progs/flag.mdl") { let (m, h) = try mdl(b, shader: "gen/q1/flag" + t); if h.count > 1 { try flagge("q1", t, m, h[nr], mal: 2) } }
                for (n, i) in [("home", 1), ("away", 2), ("down", 3)] { if let b = try? q1.lies("gfx/\(["redf", "bluef"][nr])\(i).png"), let p = HDPaket.png(b) { try zeichen("q1", "ctf\(t)_\(n)", p, mal: 4) } }
                for z in ["", "2", "3"] { teamhaut["gen/q1/player\(z).tga", default: ["", ""]][nr] = "gen/q1/player\(3 - nr).tga" }   // Farbe 4 und 13 haben die dritte und zweite Figur schon an
            }
            if !daten.q2.isEmpty {
                if let b = try? q2.lies("players/male/flag\(nr + 1).md2"), let h = try? pcx(q2.lies("players/male/flag\(nr + 1).pcx")) {
                    var m = try md2(b, shader: "gen/q2/flag" + t).0; if m.anzahl >= 189 { for f in m.flaechen.indices { m.flaechen[f].bilder = Array(m.flaechen[f].bilder[173..<189]) } }   // CTFFlagThink
                    try flagge("q2", t, m, h, mal: 2, faktor: 1.7)
                }
                for (n, a) in [("home", ""), ("away", "t"), ("down", "d")] { if let b = try? pcx(q2.lies("pics/i_ctf\(nr + 1)\(a).pcx"), durchsichtig: 255) { try bild("q2", "ctf\(t)_\(n)", b, welt: false) } }
                for (z, wer) in [("", "male"), ("2", "female")] { if let b = try? pcx(q2.lies("players/\(wer)/ctf_\(t).pcx")) { let n = "gen/q2/player\(z)_\(t).tga"; try schreib(n, b.ohneFuellfarbe(pal["q2"]!, ecke: true).tga(pal["q2"]!, mal: 2, faktor: 1.7).0); teamhaut["gen/q2/player\(z).tga", default: ["", ""]][nr] = n } }
            }
            if let u = unreal {
                let m = try u.netz("Botpack.newflag"), sh = "gen/ut/flag" + t
                try flagge("ut", t, u.modell(m, u.stellungen(m, [("newflag", Self.flaggenBilder)]).map(m.punkte)) { _ in sh }, u.bild("Botpack.Jpflag" + ["R", "B"][nr], maske: true), faktor: 1.5)
                for (n, q) in [("home", "I_Home"), ("away", "I_Capt"), ("down", "I_Down")] { try bild("ut", "ctf\(t)_\(n)", u.bild("Botpack." + q).getoent(Unreal.palette, hell), welt: false) }
                for (n, q) in ["cmdo3": "CommandoSkins.cmdo3t", "cmdo4": "CommandoSkins.cmdo4t"].map({ ("commandoskins_" + $0, $1) }) + (1...4).map({ ("bossskins_boss\($0)" + ($0 == 4 ? "xan" : ""), "BossSkins.boss\($0)T") }) + (1...2).map({ ("fcommandoskins_cmdo\($0)", "FCommandoSkins.cmdo\($0)T") }) {
                    if let b = try? u.bild("\(q)_\(nr)") { let z = "gen/ut/\(n)_\(t).tga"; try schreib(z, b.tga(Unreal.palette, mal: 1, faktor: 1.5).0); teamhaut["gen/ut/\(n).tga", default: ["", ""]][nr] = z }
                }
            }
            if let u = unreal1 {   // die Fahne der Skaarj aus dem Einzelspiel
                let m = try u.netz("UnrealI.Flag1M"), sh = "gen/u1/flag" + t, b = gefaerbt("u1", try u.bild("UnrealI.Skins.JFlag11")) { c in hell * min(1.2, (0.3 * c.x + 0.59 * c.y + 0.11 * c.z) / 90) }
                try flagge("u1", t, u.modell(m, u.stellungen(m, [("wave", Self.flaggenBilder)]).map(m.punkte)) { _ in sh }, b); try tafel("u1", t, b)
                for (n, q) in [("dante", "Male3Skins"), ("gina", "Female1Skins")] { if let b = try? u.bild("\(q).t_\(nr == 0 ? "red" : "blue")") { let k = "gen/u1/unrealshare_\(n)", z = "\(k)_\(t).tga"; try schreib(z, b.tga(Unreal.palette, mal: 1, faktor: 1.5).0); teamhaut[k + ".tga", default: ["", ""]][nr] = z } }
            }
            if let g = blut2 {
                let m = try g.netz("WORLDOBJECTS/FLAG" + ["RED", "BLUE"][nr]), b = try g.dtx("SKINS/WORLDOBJECTS/FLAG\(["RED", "BLUE"][nr]).DTX"), d = try m.dauer("flapping")
                try flagge("b2", t, m.modell("gen/b2/flag" + t, (0..<Self.flaggenBilder).map { try m.lage("flapping", d * Float($0) / Float(Self.flaggenBilder)).punkte.map(Abc.quake) }), b); try tafel("b2", t, b)
                for (n, q) in [("caleb1", "CAL"), ("ophelia", "OPH"), ("ishmael", "ISH")] { let z = "gen/b2/\(n)_\(t).tga"; try schreib(z, g.dtx("SKINS/CHARACTERS/\(q)TEAM_\(["R", "B"][nr]).DTX").tga(Unreal.palette, mal: 1).0); teamhaut["gen/b2/\(n).tga", default: ["", ""]][nr] = z }
            }
            if let g = avp1 {   // Im Original gibt es keine Fahnen: Das Tuch trägt die Schriftzeichen aus dem Tempel der Predatoren
                let b = gefaerbt("av", try g.rim("envrnmts/statue/heiroglf")) { c in hell * min(1.2, (0.3 * c.x + 0.59 * c.y + 0.11 * c.z) / 110) }; try flagge("av", t, tuch("gen/av/flag" + t, "av"), b); try tafel("av", t, b)
            }
            if let g = sin1 {   // Auch SiN kennt keine Fahnen im Spiel gegeneinander: Das Tuch trägt das Titelbild
                let b = gefaerbt("si", try g.tga("pics/sin.tga")) { c in hell * min(1.2, 0.25 + (0.3 * c.x + 0.59 * c.y + 0.11 * c.z) / 130) }; try flagge("si", t, tuch("gen/si/flag" + t, "si"), b); try tafel("si", t, b)
            }
            if let u = dx1 {   // Hier stehen zwei Lager gegeneinander: Blau trägt das Zeichen der UNATCO, Rot das der NSF
                let b = try Self.ausschnitt(u.bild("DeusExUI.ComputerLogonLogo\(["NSF", "UNATCO"][nr])"), 0, 0, 61, 61); try flagge("dx", t, tuch("gen/dx/flag" + t, "dx"), b); try tafel("dx", t, b)
            }
            if let u = unreal4 {
                let sh = "gen/u4/flag" + t; if let m = try? flaggenNetz(u, sh) { try flagge("u4", t, m, u.bild("XGameShaders.\(["Red", "Blue"][nr])Flag", bis: 512, maske: true)) }
                let tafel = try u.bild("HudContent.Generic.HUD", bis: 512, weich: true)
                func stueck(_ x: Int, _ y: Int, _ w: Int, _ h: Int) -> Bild { var z = Bild(w, h); z.deck = Bytes(repeating: 255, count: w * h); for i in 0..<w * h { let q = (y + i / w) * tafel.w + x + i % w; guard q < tafel.px.count else { continue }; z.px[i] = tafel.px[q]; if !tafel.deck.isEmpty { z.deck[i] = tafel.deck[q] } }; return z }
                let fahne = stueck(340, 130, 58, 76)
                try bild("u4", "ctf\(t)_home", fahne.getoent(Unreal.palette, hell), welt: false); try bild("u4", "ctf\(t)_away", fahne.getoent(Unreal.palette, hell * 0.35), welt: false); try bild("u4", "ctf\(t)_down", stueck(79, 272, 38, 40), welt: false)
                for n in ["PlayerSkins.MercMaleDBodyA", "UT2004PlayerSkins.skaarj_body_default", "PlayerSkins.MercFemaleCBodyA"] {
                    let k = "gen/u4/" + n.lowercased().replacing(".", with: "_"); if let b = try? u.bild("\(n)_\(nr)", bis: 1024) { let z = "\(k)_\(t).tga"; try schreib(z, b.tga(Unreal.palette, mal: 1).0); teamhaut[k + ".tga", default: ["", ""]][nr] = z }
                }
            }
            if let k = turok2 as? TurokNeu {   // dem Remaster fehlen die Banner. Hier trägt das Tuch das Auge aus dem Spiel in der Farbe des Teams
                let s = try k.figuren; guard let i = k.stoffe["symbol3"].flatMap({ Int($0.split(separator: "|")[1]) }) else { throw ImportFehler(text: "Turok 2: texture symbol3 is missing.") }
                let b = gefaerbt("tk", try k.bild(s, i)) { c in hell * min(1.2, (0.3 * c.x + 0.59 * c.y + 0.11 * c.z) / 150) }; try flagge("tk", t, tuch("gen/tk/flag" + t, "tk"), b); try tafel("tk", t, b)
            } else if let k = turok2, let s = try Einstellungen.maps.first(where: { $0.id == "tkgraveyard" }).map({ try k.satz($0.datei.split(separator: "|").map(String.init)[0]) }), let i = s.bilder.indices.first(where: { (try? k.textur(s, $0))?.name == ["rbannr", "bbannr"][nr] }) {   // eine Flagge hatte Turok 2 nicht, aber Banner in den Farben der Teams
                let b = try k.bild(s, i)
                try flagge("tk", t, tuch("gen/tk/flag" + t, "tk"), b)
                try tafel("tk", t, b)
            }
            if let w = trek {
                for (n, q) in [("home", "inbase"), ("away", "taken"), ("down", "missing")] { if let d = w.bild("sysimg/icons/mp/ctf_flag_" + q) {
                    var b = try Wolf.dds(w.lies(d)); for i in stride(from: 0, to: b.px.count, by: 4) { let l = Float(max(b.px[i], b.px[i + 1], b.px[i + 2])); b.px[i + 3] = UInt8(l); for j in 0..<3 { b.px[i + j] = UInt8(0.35 * 255 + 0.65 * hell[j]) } }
                    try zeichen("ef", "ctf\(t)_\(n)", (b.w, b.h, b.px))
                } }
                for (q, r, b) in [("hazardteam/base-male/base-male-body-red", "", "hazardteam/base-male/base-male-body-blue"), ("hazardteam/base-male/base-male-gear-red", "", "hazardteam/base-male/base-male-gear-blue"), ("hazardteam/base-male/b-male-display-red", "", "hazardteam/base-male/b-male-display-blue"),
                                  ("hazardteam/base-male/leg_strap", "hazardteam/base-male/leg_strap-red", "hazardteam/base-male/leg_strap-blue"), ("hazardteam/base-female/base-female-body-red", "", "hazardteam/base-female/female-body-blue"), ("hazardteam/base-female/base-female-gear-red", "", "hazardteam/base-female/female-gear-blue"),
                                  ("hazardteam/base-female/b-female-display-red", "", "hazardteam/base-female/female-display-blue"), ("klingon/merc-boss/m-boss-body", "klingon/merc-boss/m-boss-body_red", "klingon/merc-boss/m-boss-body_blue")] {
                    if let von = try kopieE(w, "models/char/" + q), let zu = try kopieE(w, "models/char/" + (nr == 1 ? b : r.isEmpty ? q : r)) { teamhaut[von, default: ["", ""]][nr] = zu }
                }
            }
        }
        // Haken und Translocator der Originale. Alle anderen Ären bekommen eigene Modelle, siehe tools/slipstream.py
        for (n, d) in [("hook", "star"), ("chain", "beam")] { if let b = try? q1.lies("progs/\(d).mdl") { let (m, s) = try mdl(b, shader: "gen/q1/" + n); try modell("q1", n, m, [("gen/q1/" + n, s[0])]) } }
        for (n, d) in [("hook", "weapons/grapple/hook"), ("chain", "ctf/segment")] { if let b = try? q2.lies("models/\(d)/tris.md2") { try modell("q2", n, md2(b, shader: "gen/q2/" + n).0, [("gen/q2/" + n, pcx(q2.lies("models/\(d)/skin.pcx")))]) } }
        if let u = unreal, let m = try? u.netz("Botpack.Module") {
            var haeute: [(String, Bild)] = []; let f = u.modell(m, [m.punkte(0).map { $0 * UTKarte.mass }]) { t in guard m.texturen.indices.contains(t), let b = try? u.bild(m.texturen[t]) else { return nil }; haeute.append(("gen/ut/disc\(t)", b)); return "gen/ut/disc\(t)" }
            if !f.flaechen.isEmpty { try modell("ut", "disc", f, haeute) }
        }
        for (n, d, ersatz) in [("tool0", "chain1", "ax1"), ("tool1", "tink1", "tink1")] { if let k = (try? leseWav(q1.lies("sound/weapons/\(d).wav"))) ?? (try? leseWav(q1.lies("sound/weapons/\(ersatz).wav"))) { try klang("q1", n, k) } }
        for (n, d) in [("tool0", "grfire"), ("tool1", "grhit"), ("tool2", "grreset"), ("toolzug", "grhang")] { if let k = (try? leseWav(q2.lies("sound/weapons/grapple/\(d).wav"))) ?? (n == "toolzug" ? nil : try? leseWav(q2.lies("sound/weapons/noammo.wav"))) { try klang("q2", n, k) } }
        if let p = hexen2 { for (n, d) in [("tool0", "assassin/chain"), ("tool1", "weapons/met2met"), ("toolzug", "plats/chainplt1")] { if let k = try? leseWav(p.lies("sound/\(d).wav")) { try klang("h2", n, k) } } }
        for (n, a, b) in [("tool3", "Botpack.Translocator.ThrowTarget", "WeaponSounds.BTranslocatorFire"), ("tool4", "Botpack.Translocator.ReturnTarget", "WeaponSounds.BTranslocatorModuleRegeneration"), ("tool5", "", "WeaponSounds.TranslocatorError")] {
            if !a.isEmpty, let k = try? unreal?.klang(a) { try klang("ut", n, k) }; if let k = try? unreal4?.klang(b) { try klang("u4", n, k) }
        }
        // Klänge. Turok 2 nimmt vorhandene, siehe worldSounds
        for (n, a, b, c) in [("flagtk", "misc/flagtk", "ctf/flagtk", "Botpack.CTF.flagtaken"), ("flagcap", "misc/flagcap", "ctf/flagcap", "Botpack.CTF.CaptureSound2"), ("flagret", "misc/flagret", "ctf/flagret", "Botpack.CTF.ReturnSound")] {
            if let k = try? leseWav(q1.lies("sound/\(a).wav")) { try klang("q1", n, k) }; if let k = try? leseWav(q2.lies("sound/\(b).wav")) { try klang("q2", n, k) }; if let k = try? unreal?.klang(c) { try klang("ut", n, k) }
        }
        if let u = unreal4 {
            try beiwerk("u4", "flagcap", u.klang("GameSounds.Fanfares.UT2K3Fanfare03"))
            for (n, q) in [("redtk", "Red_Flag_Taken"), ("bluetk", "Blue_Flag_Taken"), ("redret", "Red_Flag_Returned"), ("blueret", "Blue_Flag_Returned"), ("redscores", "Red_Team_Scores"), ("bluescores", "Blue_Team_Scores"), ("redleads", "Red_Team_takes_the_lead"), ("blueleads", "Blue_Team_takes_the_lead")] { try beiwerk("u4", n, u.klang("announcermale2k4.Generic." + q)) }
        }
        if let w = trek {   // rft: red flag taken, bfc: blue flag captured. Punkte macht also das andere Team
            for (n, q) in [("redtk", "rft"), ("bluetk", "bft"), ("redret", "rfr"), ("blueret", "bfr"), ("redscores", "bfc"), ("bluescores", "frc"), ("tied", "teamstied")] { if let d = try? w.lies("loc/eng/sound/dialog/dm/comp_\(q).mp3") { try schreibMP3("gen/ef/snd/" + n, d) } }
        }
    }

    /// Stellt die Flagge auf ihren Mast: 64 Einheiten hoch, der Fuß im Ursprung, das Tuch weht nach hinten.
    func flagge(_ e: String, _ t: String, _ m: Modell, _ b: Bild?, mal: Int = 1, faktor: Float = 1) throws {
        var m = m; let alle = m.flaechen.flatMap { $0.bilder[0] }; guard let unten = alle.map(\.z).min(), let oben = alle.map(\.z).max(), oben > unten else { return }
        func mitte(_ p: [V3]) -> V3 { p.reduce(V3(), +) / Float(max(1, p.count)) }
        let fuss = mitte(alle.filter { $0.z < unten + 0.1 * (oben - unten) }), weht = mitte(alle) - fuss, gier = Float.pi - atan2(weht.y, weht.x), c = cos(gier), s = sin(gier), k = 64 / (oben - unten)
        for f in m.flaechen.indices {
            let alt = m.flaechen[f].bilder; m.flaechen[f].bilder = (0..<Self.flaggenBilder).map { alt[$0 % alt.count].map { v in let p = (v - V3(fuss.x, fuss.y, unten)) * k; return V3(p.x * c - p.y * s, p.x * s + p.y * c, p.z) } }
        }
        try schreib("gen/\(e)/flag\(t).md3", m.md3()); guard let b else { return }
        let sh = "gen/\(e)/flag" + t; try schreib(sh + ".tga", b.tga(pal[e]!, mal: mal, faktor: faktor).0)
        shader += "\(sh)\n{\n cull disable\n {\n  map \(sh).tga\n\(b.px.contains { $0 < 0 } ? "  alphaFunc GE128\n  depthWrite\n" : "")  rgbGen lightingDiffuse\n }\n}\n"
    }
    /// Farbe (0 bis 255) in der Palette der Ära
    private func farbe(_ e: String, _ c: V3) -> Int16 {
        let c = simd_clamp(c, V3(), V3(repeating: 255)), p = pal[e]!; if p.count > 768 { return Unreal.farbe(Int(c.x), Int(c.y), Int(c.z)) }
        var best = 0, weit = Float.infinity
        for i in 0..<255 { let q = V3(Float(p[i * 3]), Float(p[i * 3 + 1]), Float(p[i * 3 + 2])), d = simd_distance_squared(c, q); if d < weit { weit = d; best = i } }
        return Int16(best)
    }
    func gefaerbt(_ e: String, _ b: Bild, _ f: (V3) -> V3) -> Bild {
        let p = pal[e]!; var z = b, neu: [Int16: Int16] = [:]; z.hd = nil
        for i in z.px.indices where z.px[i] >= 0 { let a = z.px[i], o = Int(a) * 3; if neu[a] == nil { neu[a] = farbe(e, f(V3(Float(p[o]), Float(p[o + 1]), Float(p[o + 2])))) }; z.px[i] = neu[a]! }
        return z
    }
    static func ausschnitt(_ b: Bild, _ x: Int, _ y: Int, _ w: Int, _ h: Int) -> Bild { var z = Bild(w, h); for i in 0..<w * h where x + i % w < b.w && y + i / w < b.h { z.px[i] = b.px[(y + i / w) * b.w + x + i % w] }; return z }
    /// Die drei Zeichen der Anzeige aus einem Bild der Flagge: zu Hause, unterwegs (dunkel), verloren (dunkel mit Pfeil nach unten)
    private func tafel(_ e: String, _ t: String, _ b: Bild) throws {
        var weg = gefaerbt(e, b) { $0 * 0.35 }; try bild(e, "ctf\(t)_home", b, welt: false); try bild(e, "ctf\(t)_away", weg, welt: false); let gelb = farbe(e, V3(255, 200, 40)), k = Float(b.h) / Float(b.w)
        for i in weg.px.indices { let x = abs(Float(i % b.w) / Float(b.w) - 0.5) / min(1, k), y = Float(i / b.w) / Float(b.h); if y > 0.15 && y < 0.5 && x < 0.13 || y >= 0.5 && y < 0.88 && x < 0.88 - y { weg.px[i] = gelb } }
        try bild(e, "ctf\(t)_down", weg, welt: false)
    }
    /// Doom und Duke: Sprites. Acht Bilder einer Welle, 64 Einheiten hoch, mit einem Zeichen aus dem Spiel auf dem Tuch
    private func gemalt(_ e: String, _ t: String, _ ton: V3, _ zeichen: Bild?) throws {
        let p = pal[e]!
        for n in 0..<8 {
            var b = Bild(44, 64); b.links = 2; b.oben = 64
            for y in 0..<64 { for x in 1...2 { b.px[y * b.w + x] = farbe(e, V3(repeating: y < 2 ? 230 : x == 1 ? 150 : 85)) } }
            for x in 3..<b.w { let u = Float(x - 3) / Float(b.w - 4), w = 2 * .pi * (Float(n) / 8 - 1.3 * u), ab = 5 + Int((3 * u * sin(w) + 2 * u * u).rounded()), licht = 0.72 + 0.28 * min(1, 3 * u) * cos(w)
                for y in 0..<30 {
                    var c = ton * licht * (y == 0 || y == 29 || x == b.w - 1 ? 0.55 : 1)
                    if let z = zeichen { let zx = x - 13 - (20 - min(20, z.w)) / 2, zy = y - 15 + min(22, z.h) / 2; if zx >= 0, zy >= 0, zx < z.w, zy < z.h, z.px[zy * z.w + zx] >= 0 { let o = Int(z.px[zy * z.w + zx]) * 3; c = V3(Float(p[o]), Float(p[o + 1]), Float(p[o + 2])) * licht } }
                    b.px[(ab + y) * b.w + x] = farbe(e, c)
                }
            }
            try bild(e, "FLG\(t)\(n)", b, welt: true); if n == 0 { try tafel(e, t, Self.ausschnitt(b, 0, 2, 44, 36)) }
        }
    }
    /// Mast und wehendes Tuch für Ären ohne eigenes Modell
    private func tuch(_ sh: String, _ e: String) -> Modell {
        let mast = "gen/\(e)/mast"; if erledigt[mast] == nil { erledigt[mast] = mast; shader += "\(mast)\n{\n {\n\(e == "tk" ? "  map gen/tk/m_env.tga\n  tcGen environment" : "  map $whiteimage")\n  rgbGen lightingDiffuse\n }\n}\n" }
        var stab = Modell.Flaeche(shader: mast), tuch = Modell.Flaeche(shader: sh); let nx = 12, ny = 6
        for i in 0..<6 { let a = Float(i) * .pi / 3; stab.st += [(Float(i) / 6, 0), (Float(i) / 6, 1)]; let j = 2 * i, k = 2 * ((i + 1) % 6); stab.tri += [j, j + 1, k, k, j + 1, k + 1]; stab.bilder = [(stab.bilder.first ?? []) + [V3(cos(a), sin(a), 66), V3(cos(a), sin(a), 0)]] }
        stab.bilder = Array(repeating: stab.bilder[0], count: Self.flaggenBilder)
        for y in 0...ny { for x in 0...nx { tuch.st.append((Float(x) / Float(nx), Float(y) / Float(ny))); if x < nx, y < ny { let a = y * (nx + 1) + x, b = a + nx + 1; tuch.tri += [a, b, a + 1, a + 1, b, b + 1] } } }
        tuch.bilder = (0..<Self.flaggenBilder).map { t in tuch.st.map { u, v in let w = 2 * .pi * (Float(3 * t) / Float(Self.flaggenBilder) - 1.3 * u); return V3(1 + 33 * u, 4 * u * sin(w), 64 - 32 * v - 2 * u * u) } }
        return Modell(flaechen: [stab, tuch])
    }
    /// Die Flagge aus UT2004, ein Netz mit fertigen Lagen (VertMesh): Ecken aller Bilder, dann Größe, Dreiecke und ihre Bildpunkte
    private func flaggenNetz(_ u: Unreal, _ sh: String) throws -> Modell {
        let p = try u.paket("XGame_rc"); guard let e = p.export("FlagMesh", "VertMesh") else { throw p.kaputt }
        var o = p.werte(e).1 + 25 + 16; let je = p.i32(o + 4); o += 8
        func liste(_ g: Int) throws -> (Int, Int) { let n = try p.anzahl(&o), s = o; o += n * g; return (s, n) }
        let v = try liste(4); for _ in 0..<(try p.anzahl(&o)) { _ = p.ci(&o) }; let mass = p.vek(o), mitte = p.vek(o + 12); o += 36
        _ = try liste(2); let fl = try liste(8); _ = try liste(2); let ec = try liste(10); guard je > 0, v.1 >= je, fl.1 > 0, ec.1 > 0 else { throw p.kaputt }
        var f = Modell.Flaeche(shader: sh); let zahl = v.1 / je, platz = (0..<ec.1).map { min(je - 1, p.u16(ec.0 + 10 * $0)) }
        f.st = (0..<ec.1).map { (p.f32(ec.0 + 10 * $0 + 2), p.f32(ec.0 + 10 * $0 + 6)) }; f.tri = (0..<fl.1).flatMap { d in [0, 4, 2].map { min(ec.1 - 1, p.u16(fl.0 + 8 * d + $0)) } }
        f.bilder = (0..<Self.flaggenBilder).map { b in platz.map { i in
            let w = Int64(p.i32(v.0 + 4 * (b * zahl / Self.flaggenBilder * je + i))), r = V3(Float((w << 53) >> 53), Float((w << 42) >> 53), Float((w << 32) >> 54)), a = (r - mitte) * mass; return V3(a.x, -a.y, a.z)
        } }
        return Modell(flaechen: [f])
    }
    private func zeichen(_ e: String, _ n: String, _ p: (w: Int, h: Int, px: Bytes), mal: Int = 1) throws {
        let w = p.w * mal, h = p.h * mal; var g = Bytes(); g.reserveCapacity(w * h * 4); for y in 0..<h { for x in 0..<w { let o = ((y / mal) * p.w + x / mal) * 4; g += p.px[o..<(o + 4)] } }
        try schreib("gen/\(e)/pic/\(n).tga", Wolf.alsTga((w: w, h: h, px: g))); bilder += "\(e)/\(n) gen/\(e)/pic/\(n) \(p.w) \(p.h) 0 0 1 1 0\n"
    }

    /// Rote und blaue Häute für alle Figuren, als letztes: Hier stehen alle Shader fest. Wo das Original keinen Anzug in Teamfarbe hat, wird die Haut getönt, Köpfe nie.
    func mannschaften() throws {
        var platz: [String: String] = [:], name = "", rumpf = ""
        for z in shader.split(separator: "\n", omittingEmptySubsequences: false) { if z == "{" { rumpf = "" } else if z == "}" { if platz[name] == nil { platz[name] = rumpf } } else if z.first == " " { rumpf += z + "\n" } else { name = String(z) } }
        for e in ["q1", "q2", "ut", "u4", "tk", "h2", "et", "ef", "hl", "u1", "b2", "av", "si", "dx"] { for figur in ["", "2", "3"] {
            guard let roh = try? Data(contentsOf: ziel.appending(path: "gen/\(e)/player\(figur).md3")) else { continue }
            let d = Bytes(roh); var o = d.i32(100), sh: [String] = []; for _ in 0..<d.i32(84) { sh.append(d.name(o + d.i32(o + 92), 64)); o += d.i32(o + 104) }
            let eigen = sh.contains { s in teamhaut.keys.contains { platz[s]?.contains($0) == true } }
            for (nr, team) in Self.teams.enumerated() {
                func haut(_ s: String) -> String {
                    guard let r = platz[s], !(r.components(separatedBy: " }").first ?? "").contains("blendFunc") else { return s }; let neu = s + "_" + team.kurz; if erledigt[neu] != nil { return neu }
                    var z = r; for (von, zu) in teamhaut where r.contains(von) && !zu[nr].isEmpty { z = z.replacingOccurrences(of: von, with: zu[nr]) }
                    if z == r, !eigen, !["head", "face", "hair", "teeth"].contains(where: s.contains) {
                        z += " {\n  map $whiteimage\n  blendFunc GL_DST_COLOR GL_SRC_COLOR\n  depthFunc equal\n  rgbGen const ( \(team.ton.x) \(team.ton.y) \(team.ton.z) )\n }\n"
                    } else if z == r { return s }
                    if e == "ef" || s.contains("skaarj") { z += " {\n  map $whiteimage\n  blendFunc add\n  depthFunc equal\n  rgbGen const ( \(team.ton.x * 0.25) \(team.ton.y * 0.12) \(team.ton.z * 0.25) )\n }\n" }   // die Uniformen unterscheiden sich sonst nur in schmalen Streifen
                    erledigt[neu] = neu; shader += "\(neu)\n{\n\(z)}\n"; return neu
                }
                try schreib("gen/\(e)/player\(figur)_\(team.kurz).skin", Bytes(sh.enumerated().map { "f\($0.offset),\(haut($0.element))\n" }.joined().utf8))
            }
        } }
    }
}
