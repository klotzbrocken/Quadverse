#if canImport(SwiftUI)
import SwiftUI
#else
import Foundation
#endif
#if canImport(simd)
import simd
#endif

let args = CommandLine.arguments
if (8...21).contains(args.count), args[1] == "--import" {   // leerer Name: ohne dieses Spiel, nur Quake III muss sein. Hinter dem Ziel folgen Duke, UT2004, Turok 2, Hexen II, Enemy Territory, Elite Force II, Blood, Half-Life, Unreal, Blood II, Aliens versus Predator, SiN und Deus Ex
    var d = Spieldaten(); d.doom = args[2]; d.q1 = args[3]; d.q2 = args[4]; d.q3 = args[5]; d.ut = args[6]; if args.count > 8 { d.duke = args[8] }; if args.count > 9 { d.ut4 = args[9] }; if args.count > 10 { d.turok = args[10] }; if args.count > 11 { d.hexen = args[11] }; if args.count > 12 { d.et = args[12] }; if args.count > 13 { d.ef = args[13] }; if args.count > 14 { d.blood = args[14] }; if args.count > 15 { d.hl = args[15] }; if args.count > 16 { d.unreal = args[16] }; if args.count > 17 { d.blood2 = args[17] }; if args.count > 18 { d.avp = args[18] }; if args.count > 19 { d.sin = args[19] }; if args.count > 20 { d.deusex = args[20] }
    if let m = ProcessInfo.processInfo.environment["MAPS"] { Importer.nur = Set(m.split(separator: " ").map(String.init)) }   // zum Testen reichen oft wenige
    for t in (ProcessInfo.processInfo.environment["HD"] ?? "").split(separator: "|") { let k = t.split(separator: "=", maxSplits: 1).map(String.init); if k.count == 2 { d.hd[k[0]] = k[1] } }   // HD="doom=/Pfad|duke=/Pfad"
    do { try Importer.starte(d, ziel: URL(filePath: args[7])) { print(Int($0 * 100), "%", $1) } } catch { print("ERROR:", error.localizedDescription); exit(1) }
    exit(0)
}
if args.count == 2, args[1] == "--test" {
    func pruef(_ ok: Bool, _ was: String) { print(ok ? "ok    " : "FAILED", was); if !ok { exit(1) } }
    pruef(Set(Spiel.allCases.map(\.titel)).count == Spiel.allCases.count, "every game has its own title")
    var vier = Einstellungen(); vier.daten.doom = "/a"; vier.daten.q1 = "/b"; vier.daten.q2 = "/c"; vier.daten.q3 = "/d"
    func aeren(_ ich: Spiel, _ b: [Spiel?]) -> [Int] { var e = vier; e.aera = ich; e.bots = b.map { .init(aera: $0) }; return e.botAeren.map(\.rawValue) }
    pruef(aeren(.doom, [nil, nil, nil]) == [1, 2, 3], "three automatic bots take the other eras")
    pruef(aeren(.q3, [nil, nil, nil]) == [0, 1, 2], "also when you play Quake III")
    pruef(aeren(.q1, [nil, .doom, nil]) == [2, 0, 3], "fixed bots count before automatic ones")
    pruef(Set(aeren(.doom, Array(repeating: nil, count: 7))).count == 4, "seven bots spread over all eras")
    let r = Importer.raster(128, 128, 369, 369, [1, 0, 1, 0], true), s = Importer.raster(128, 64, 369, 369, [4, 1, 0.25, 0.5], false), k = Importer.raster(128, 128, 128, 32, [4, 1, 0.25, 0.75], true)
    pruef(r.x == 1 && r.y == 1, "a panel shrinks to the wall instead of being cut")
    pruef(s.x == 0.25 && s.y == 0.125 && k.x == 1 && k.y == 4 && k.text.contains("1.0 0 0 4.0 0.0 0.0"), "plain surfaces keep their size, a trim starts at the edge")
    var naht = Bild(16, 16); naht.px = (0..<256).map { $0 % 16 < 8 ? Unreal.farbe(40, 80, 120) : Unreal.farbe(200, 160, 120) }; let glatt = naht.tga(Unreal.palette, mal: 1).0, fein = naht.geschaerft(Unreal.palette)
    func rot(_ b: Bytes, _ w: Int, _ x: Int, _ y: Int) -> Int { Int(b[18 + ((w - 1 - y) * w + x) * 3 + 2]) }
    pruef(fein.count == 18 + 64 * 64 * 3 && fein[12] == 64 && abs(rot(fein, 64, 12, 32) - rot(glatt, 16, 3, 8)) < 20 && abs(rot(fein, 64, 52, 32) - rot(glatt, 16, 13, 8)) < 40 && rot(fein, 64, 34, 32) - rot(fein, 64, 29, 32) > 110, "small skins grow fourfold, keep their colours and their edges")
    let fest = Importer.mass("envrnmts/breakout/panel03=256%65"), frei = Importer.mass("+platte+376+376"); var grau = Bild(2, 1); grau.px = [Unreal.farbe(0, 0, 0), Unreal.farbe(248, 248, 248)]; let matt = grau.gedaempft(0.5)
    pruef(fest == ("envrnmts/breakout/panel03", 256, 0.65) && frei == ("+platte+376+376", 0, 1), "the texture table can fix a width and soften a texture")
    pruef(abs(matt.helligkeit(Unreal.palette) - grau.helligkeit(Unreal.palette)) < 5 && matt.px[0] & 31 == 8 && matt.px[1] & 31 == 24, "softening keeps the brightness")
    var stufe = Bild(32, 32); stufe.px = (0..<1024).map { Int16($0 % 32) }; let glatt2 = stufe.nahtlos.px; pruef((0..<32).allSatisfy { y in (0..<32).allSatisfy { abs(Int(glatt2[y * 32 + $0]) - Int(glatt2[y * 32 + ($0 + 1) % 32])) < 10 } }, "water repeats without an edge")
    // Blood ab 1.21: „A“ (1 x 2) und „B“ (2 x 1) als Bilder 4129 und 4130, keine QFN
    do {
        var art = Bytes(); for v in [1, 0, 4129, 4130] { art.le32(v) }; for v in [1, 2, 2, 1] { art.le16(v) }; art += Bytes(repeating: 0, count: 8) + [5, 6, 7, 255]
        let neu = try Duke(["TILES016.ART": art], Bytes(repeating: 0, count: 768), "Blood", blut: true), z = try neu.schrift("PFONT2O", ab: 4096)
        pruef(z.count == 2 && z[65]?.px == [5, 6] && z[66]?.w == 2 && z[66]?.h == 2 && z[66]?.px == [7, -1, -1, -1], "the font of Blood 1.21 comes from its pictures"); pruef((try? neu.schrift("FONTBLOD", ab: 4192)) == nil, "a missing font is reported")
    } catch { pruef(false, "font of Blood 1.21: \(error)") }
    var hellgrau = Bild(8, 8); hellgrau.px = Array(repeating: Unreal.farbe(120, 120, 120), count: 64)
    pruef(Bauform.allCases.allSatisfy { f in let b = f.bild(128, hellgrau, hellgrau, Unreal.palette), h = b.helligkeit(Unreal.palette); return Set(b.px).count > 8 && h > 90 && h < 135 }, "built textures have a relief and keep the brightness of their material")
    var z = Einstellungen(); pruef(z.hindernis != nil, "nothing starts without games"); z.daten.q3 = "/d"; pruef(z.hindernis != nil, "Quake III alone is not enough")
    pruef(Spiel.allCases.filter { $0 != .q3 }.allSatisfy { s in var p = z; p.daten[s] = "/x"; return p.hindernis == nil && Set(p.botAeren) == [s, .q3] && p.welten == 8 | 1 << s.rawValue }, "Quake III and any second game are enough")
    z.daten = vier.daten; z.daten.q3 = ""; pruef(z.hindernis != nil, "but never without Quake III")
    z = vier; z.daten.doom = ""; z.map = "map01"; z.bots = [.init(aera: .doom)]; pruef(z.hindernis != nil, "a bot needs its game")
    z.modus = .gast; z.adresse = "10.0.0.2"; pruef(z.hindernis == nil, "a guest may join with arena and bots of a missing game")
    var u = vier; u.aera = .doom; u.daten.ut = "/x"; u.bots = Array(repeating: .init(), count: 4)
    pruef(u.hindernis == nil && u.botAeren.map(\.rawValue) == [1, 2, 3, 4] && u.welten == 31, "with Unreal Tournament the fourth bot takes the fifth era")
    u.daten.ut = ""; pruef(u.hindernis == nil && !u.botAeren.contains(.ut) && u.welten == 15, "without it nobody is sent there")
    var w = vier; w.daten.duke = "/x"; w.daten.ut4 = "/y"; w.bots = Array(repeating: .init(), count: 6)
    pruef(w.hindernis == nil && w.welten == 111 && !w.botAeren.contains(.ut) && Set(w.botAeren.prefix(5)).count == 5, "Duke and UT2004 work without the first Unreal Tournament")
    w.map = "dm-rankin"; pruef(w.hindernis == nil, "UT2004 arenas open with its folder"); w.daten.ut4 = ""; pruef(w.hindernis != nil, "and close without it")
    u.map = "dm-deck16"; pruef(u.hindernis != nil, "its arenas need its folder")
    u.map = "q3dm1"; u.aera = .ut; pruef(u.hindernis != nil, "its era as well")
    pruef(Einstellungen.sauber(" Mäx\";quit\\\n$Ø ") == "Maexquit", "name without characters the console would execute")
    var e = vier; e.aera = .q2; e.bots = [.init(aera: .q2)]; pruef(e.hindernis != nil, "everyone in one era does not start")
    e.spielart = .bleiben; e.waffen = .raketen; pruef(e.hindernis == nil && ["g_eraMode 1", "g_rocketArena 1", "g_arsenal 0", "fraglimit 20"].allSatisfy { e.befehle.contains("set \($0)\n") }, "in a plain deathmatch one era is enough")
    e.waffen = .arsenal; e.spielart = .chaos; pruef(e.waffen == .fair, "Absolute Chaos starts with the fair five")
    e.waffen = .arsenal; e.spielart = .chaos; pruef(e.waffen == .arsenal && (try? JSONDecoder().decode(Einstellungen.self, from: JSONEncoder().encode(e)))?.waffen == .arsenal, "but keeps another choice, also after a restart")
    e.waffen = .original; pruef(!e.arsenal && e.befehle.contains("set g_arsenal 2\n") && (try? JSONDecoder().decode(Einstellungen.self, from: JSONEncoder().encode(e)))?.waffen == .original, "original weapons reach the game")
    pruef(e.hindernis != nil && e.befehle.contains("set g_eraMode 3\n"), "Absolute Chaos needs two eras to swap")
    e.spielart = .multiverse; pruef(e.hindernis == nil && e.befehle.contains("set g_eraMode 4\n"), "Multiverse starts even if everyone picked the same era"); pruef(e.befehle.contains("set g_eraZones 0\n"), "the game picks the number of eras by default"); e.zonen = 3; pruef(e.befehle.contains("set g_eraZones 3\n"), "the chosen number of eras reaches the game"); e.zonen = 0
    e.spielart = .reborn; pruef(e.hindernis == nil && e.befehle.contains("set g_eraMode 5\n"), "so does Reborn")
    e.waffen = .raketen; e.spielart = .exil; pruef(e.hindernis == nil && e.waffen == .fair && e.befehle.contains("set g_eraMode 6\n"), "and Exile, which has no Rocket Arena")
    e.spielart = .bleiben; e.waffen = .instagib; pruef(["g_rocketArena 2", "g_arsenal 0", "g_eraDuel 0"].allSatisfy { e.befehle.contains("set \($0)\n") }, "Instagib reaches the game"); e.spielart = .flaggen; pruef(e.waffen == .fair, "but not Capture the Flag")
    e.spielart = .uebernahme; e.waffen = .raketen; e.duell = true; pruef(e.spielart == .bleiben && ["g_rocketArena 1", "g_eraDuel 1", "g_eraMode 1"].allSatisfy { e.befehle.contains("set \($0)\n") }, "one on one keeps everyone in their era")
    e.spielart = .uebernahme; pruef(e.befehle.contains("set g_eraDuel 0\n"), "and ends with another game mode"); e.duell = false
    for o in [true, false] { e.setze(original: o); pruef(e.stil == o && ["g_eraPhysics \(o ? 1 : 0)", "g_eraKnockback \(o ? 1 : 0)", "g_eraHealth \(o ? 1 : 0)"].allSatisfy { e.befehle.contains("set \($0)\n") }, "\(o ? "Like the originals" : "Balanced") sets speed, knockback and health") }
    for n in 0..<16 {   // jede Mischung: angezeigt wird, was startet
        var m = e; m.waffen = n & 1 > 0 ? .original : .fair; m.echtesTempo = n & 2 > 0; m.echterRueckstoss = n & 4 > 0; m.echteHeilung = n & 8 > 0
        pruef(m.stil == (n >> 1 == 0 ? false : n >> 1 == 7 ? true : nil) && ["g_arsenal \(n & 1 > 0 ? 2 : 0)", "g_eraPhysics \(n >> 1 & 1)", "g_eraKnockback \(n >> 2 & 1)", "g_eraHealth \(n >> 3)"].allSatisfy { m.befehle.contains("set \($0)\n") }, "mix \(n) shows what starts")
    }
    e.setze(original: true); for w in Einstellungen.Waffen.allCases { e.waffen = w; pruef(e.stil == true && e.waffen == w, "\(w) keeps the style") }; e.echteHeilung = false; pruef(e.stil == true, "health does not count where everyone has the same"); e.waffen = .fair; pruef(e.stil == nil, "but with other weapons it does"); e.echteHeilung = true
    e.echtesTempo = false; e.spielart = .exil; e.waffen = .original
    do {
        var v = Einstellungen(); v.daten = Spieldaten(); v.daten.q3 = "/Users/x/baseq3"; v.daten.ef = "/Users/x/ef.iso"; v.daten.hd = ["doom": "/Users/x/hd"]; v.adresse = "192.0.2.7"; v.modus = .gast; v.aera = .ef
        let t = String(decoding: try JSONEncoder().encode(v.fuerKoffer), as: UTF8.self), o = FileManager.default.temporaryDirectory.appending(path: "qv-koffer-\(UUID().uuidString)"); defer { try? FileManager.default.removeItem(at: o) }
        pruef(!t.contains("x\\/") && !t.contains("192.0.2.7") && v.fuerKoffer.daten.spiele == [.q3, .ef], "a portable copy knows its games but no paths and addresses of this computer")
        let k = Spielstart(ordner: o.appending(path: "mac"), koffer: o.appending(path: "koffer")); try FileManager.default.createDirectory(at: k.koffer!, withIntermediateDirectories: true); try Data(t.utf8).write(to: k.koffer!.appending(path: "starter.json"))
        var a = Einstellungen(); a.name = "Gast"; a.daten.doom = "/alt/DOOM2.WAD"; try FileManager.default.createDirectory(at: k.ordner, withIntermediateDirectories: true); try JSONEncoder().encode(a).write(to: k.ordner.appending(path: "starter.json"))
        pruef(k.lade().name == "Gast" && k.lade().daten == v.fuerKoffer.daten && !k.importNoetig(k.lade().daten), "a portable copy keeps the settings of this computer and plays the games inside it")
    }
    do {
        var v = vier; pruef(["g_eraKnockback 0", "g_eraHealth 0"].allSatisfy { v.befehle.contains("set \($0)\n") }, "knockback, health and armour are balanced by default")
        v.waffen = .original; pruef(v.befehle.contains("set g_eraHealth 0\n"), "original weapons leave health and armour alone")
        v.waffen = .fair; v.echterRueckstoss = true; v.echteHeilung = true; pruef(["g_arsenal 0", "g_eraKnockback 1", "g_eraHealth 1"].allSatisfy { v.befehle.contains("set \($0)\n") }, "both reach the game with any weapons")
        let o = FileManager.default.temporaryDirectory.appending(path: "qv-regeln-\(UUID().uuidString)"), d = o.appending(path: "starter.json"), s = Spielstart(ordner: o); defer { try? FileManager.default.removeItem(at: o) }
        try FileManager.default.createDirectory(at: o, withIntermediateDirectories: true)
        func alt(_ t: String) throws -> Bool { try Data(t.utf8).write(to: d); return s.lade().echteHeilung }
        pruef(try alt("{\"original\":true}") && !alt("{\"original\":false}") && !alt("{}") && !alt("{\"original\":true,\"echteHeilung\":false}") && !s.lade().echterRueckstoss, "older settings with original weapons keep the original health and armour")
    }
    pruef(e.befehle.contains("set g_weaponStay 0\n"), "weapons are taken off the map by default"); e.waffenBleiben = true; pruef(e.befehle.contains("set g_weaponStay 1\n"), "weapon stay reaches the game"); e.waffenBleiben = false; pruef(e.befehle.contains("set g_doomStrict 0\n"), "Doom can jump by default"); e.strengesDoom = true; pruef(e.befehle.contains("set g_doomStrict 1\n"), "strict Doom reaches the game"); e.strengesDoom = false; pruef(e.befehle.contains("set g_eraReturn 0\n"), "no return match by default"); e.rueckspiel = true; pruef(e.befehle.contains("set g_eraReturn 1\n"), "the return match reaches the game"); e.rueckspiel = false
    pruef(e.befehle.contains("seta cg_autoswitch 0\n"), "a weapon picked up is not drawn unless the player wants it"); e.waffenwechsel = true; pruef(e.befehle.contains("seta cg_autoswitch 1\n"), "and is if they do"); pruef(e.befehle.contains("seta cg_hitSound 0\n") && { var x = e; x.trefferton = true; return x.befehle.contains("seta cg_hitSound 1\n") }(), "hits make no extra sound unless the player wants it"); pruef(e.befehle.contains("seta cg_eraMusic 1\n") && { var x = e; x.musik = false; return x.befehle.contains("seta cg_eraMusic 0\n") && !x.befehle.contains("s_volume") && (try? JSONDecoder().decode(Einstellungen.self, from: JSONEncoder().encode(x)))?.musik == false }(), "music can be switched off, stays off and leaves the other sounds alone"); e.spielart = .uebernahme; e.waffen = .fair
    #if canImport(SwiftUI)
    for b in stride(from: 884.0, through: 1544, by: 20) { for h in stride(from: 644.0, through: 972, by: 20) { let n = StarterView.spalten(17, breit: b, hoch: h), w = (b + 7) / Double(n) - 7
        if n * 2 < 17 || w < 60 || 2 * w * 142 / 104 + 419 > h + 0.5 { pruef(false, "the covers do not fit a window of \(b) x \(h)") } } }
    pruef(StarterView.spalten(17, breit: 1104, hoch: 710) == 10 && StarterView.spalten(23, breit: 1104, hoch: 710) == 12, "the covers fit two rows in every window size")
    #endif
    pruef(Spiel.nachJahr.count == Spiel.allCases.count && Set(Spiel.nachJahr) == Set(Spiel.allCases), "the lists by year show every game once")
    pruef(Einstellungen.figuren.count == Spiel.allCases.count && e.befehle.contains("setu fig 0\n") && { var x = e; x.figur = 2; return Einstellungen.figuren.allSatisfy { $0.count == 3 } && x.befehle.contains("setu fig 2\n") }(), "every era has three characters, and the choice reaches the game")
    e.bots = [.init(skill: 5)]; pruef(e.hindernis == nil && e.befehle.contains("addbot Sarge 5 free 0 Sarge 0\n"), "skill and era end up in the command")
    #if canImport(SwiftUI)
    pruef(MainActor.assumeIsolated { Spiel.allCases.allSatisfy { Raum.bild($0, breite: 64, hoehe: 32).width > 0 } }, "every era has its picture in the launcher")
    #endif
    pruef(Einstellungen.maps.allSatisfy { Importer.tabelle($0.id) != nil }, "every arena has its texture table")
    pruef(Einstellungen.maps.allSatisfy { k in (try? String(contentsOf: Importer.tabelle(k.id)!, encoding: .utf8))?.split(separator: "\n").allSatisfy { $0.split(separator: "\t", omittingEmptySubsequences: false).count == 7 + Importer.kuerzel.count } == true }, "with one column for every era")
    let lang = ["AbaddonHardwareBrush.brushes.ASupLowPanel512", "AbaddonHardwareBrush.brushes.ASupLowPanel256"].map { UT4Karte.kurz($0).split(separator: "/").last! }
    pruef(lang[0] != lang[1] && lang.allSatisfy { "gen/duke/w/20/u4_\($0)_v".count < 64 && "gen/u4/tex/u4_\($0)_v_nativ.tga".count < 64 }, "long UT2004 texture names stay distinct and fit the engine")
    var schach = Bild(2, 1); schach.px = [Unreal.farbe(0, 0, 0), Unreal.farbe(248, 248, 248)]
    pruef(abs(UT4Karte.weich(schach, SIMD2(0.5, 0.5))!.x - 124) < 8 && UT4Karte.weich(Bild(1, 1), SIMD2(0, 0)) == nil, "the sky blends between two pixels and keeps holes")
    // Musik: Kammerton auf einem schlichten Instrument, die Länge nach der Uhr des Formats, eine Schleife im Muster
    var glocke = Bytes(repeating: 0, count: 256 * 13); glocke[0] = 0x21; glocke[1] = 0x21; glocke[2] = 63; glocke[4] = 0xF0; glocke[5] = 0xF0; glocke[6] = 0x0F; glocke[7] = 0x0F
    let sinus = Lied.rate; if let b = try? dukeBank(glocke) {
        let l = spieleFM(([Ton(zeit: 0, art: .lautstaerke, kanal: 0, b: 127), Ton(zeit: 0, art: .an, kanal: 0, a: 69, b: 127)], 2), b).werte, z = l[sinus...]; let wechsel = zip(z, z.dropFirst()).filter { $0 < 0 && $1 >= 0 }.count
        pruef(abs(l.count - 2 * sinus) < 40 && abs(wechsel - 440) < 3 && (l.map(abs).max() ?? 0) > 0.1, "music written as notes sounds at concert pitch")
    } else { pruef(false, "instruments of Duke Nukem 3D") }
    var mus: Bytes = [0x4D, 0x55, 0x53, 0x1A, 0, 0, 16, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x90, 0xBC, 100, 0x81, 0x0C, 0x80, 60, 70, 0x60]
    let gelesen = try? leseMus(mus), dauer = gelesen?.dauer ?? 0
    pruef(gelesen?.toene.map(\.a) == [60, 60] && gelesen?.toene.first?.b == 100 && abs(dauer - 1.5) < 0.01, "Doom's music is read note by note"); mus[0] = 0; pruef((try? leseMus(mus)) == nil, "damaged music is refused")
    pruef(Importer.dukeLied(Bytes("music 0 a.mid\nmusic 1 one.mid two.mid\n  three.mid\nmusic 2 x.mid\n".utf8), "e1l3") == "THREE.MID" && Importer.dukeLied([], "e1l3") == "", "each Duke level finds its song")
    pruef(["drip1", "wind54", "afire1", "Stream3", "mach10", "hum5", "wpipes7"].map { Laut(name: "x." + $0, ort: V3(), laut: 1, weite: 1).art } == ["drip", "wind", "fire", "water", "machine", "hum", "water"], "ambient sounds are sorted by kind")
    pruef([Bytes(), Bytes("RNC".utf8), Bytes("RNC\u{1}".utf8) + Bytes(repeating: 1, count: 60), Bytes("RNC\u{2}".utf8) + [0, 0, 1, 0, 0, 0, 0, 40] + Bytes(repeating: 0xA5, count: 60)].allSatisfy { (try? rnc($0)) == nil }, "damaged Turok 2 data is refused")
    do {   // 426 Punkte breit wie in Doom II Enhanced, jede Spalte trägt ihre Nummer
        var b = Bild(426, 2); b.px = (0..<852).map { Int16($0 % 426) }; b.links = 53; b.oben = 3; b.hd = "x"; let z = b.auf320; var s = Bild(320, 2); s.links = 5
        pruef(z.w == 320 && z.h == 2 && z.weltW == 320 && z.px == (0..<640).map { Int16($0 % 320 + 53) } && z.links == 0 && z.oben == 3 && z.hd == "x" && s.auf320.links == 5 && s.auf320.px == s.px, "widescreen pictures of Doom II keep their middle")
    }
    do {   // Remaster von Turok 2: Bilder gleich weit verteilt, Kinder hängen an ihrem Knochen. CD und Remaster haben eigene Maps
        func p(_ x: Float) -> Pose { Pose(q: simd_quatf(angle: 0, axis: V3(0, 0, 1)), t: V3(x, 0, 0)) }
        let f = Turok.Folge(lagen: [[p(0), p(1)], [p(2), p(1)], [p(6), p(1)]], eltern: [-1, 0]); pruef(zip([0, 0.25, 0.5, 0.75, 1, 2], [1, 2, 3, 5, 7, 7] as [Float]).allSatisfy { abs(f.lage(f.dauer * $0)[1].t.x - $1) < 0.001 }, "animations of the Turok 2 remaster run from the first to the last picture")
        var m = Einstellungen(); m.daten.q3 = "x"; m.daten.turok = "x"; m.map = "tkhive"; m.meide(["tkhive"]); let a = m.map; m.meide(Set(Einstellungen.maps.filter { $0.heimat == .turok }.map(\.id))); let b = m.map; m.map = "q3dm6"; m.meide(["tkhive"])
        pruef(a.hasPrefix("tk") && a != "tkhive" && b.hasPrefix("q3") && m.map == "q3dm6", "a map missing from the files gives way to another one")
    }
    do {   // OpenArena: am Inhalt erkannt, Namen für die Engine, keine Map aus Quake III, hin und zurück
        let o = FileManager.default.temporaryDirectory.appending(path: "quadverse-oa-\(UUID())"), fm = FileManager.default; defer { try? fm.removeItem(at: o) }
        func pk3(_ n: String) -> Bytes {   // ein Zip mit einer leeren Datei
            var l: Bytes = [0x50, 0x4B, 3, 4]; for v in [20, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, n.utf8.count, 0] { l.le16(v) }; l += Bytes(n.utf8)
            var z = l; z += [0x50, 0x4B, 1, 2]; for v in [20, 20, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, n.utf8.count, 0, 0, 0, 0, 0, 0, 0, 0] { z.le16(v) }; z += Bytes(n.utf8); let c = z.count - l.count
            z += [0x50, 0x4B, 5, 6]; for v in [0, 0, 1, 1, c, 0, l.count, 0, 0] { z.le16(v) }; return z
        }
        for (d, paks, inhalt) in [("frei/baseq3", OpenArena.paks, "textures/oafx/bfgfx.tga"), ("quake/baseoa", OpenArena.q3paks, "maps/q3dm1.bsp")] {   // die Ordner heißen absichtlich verkehrt
            try fm.createDirectory(at: o.appending(path: d), withIntermediateDirectories: true); for n in paks { try Data(pk3(inhalt)).write(to: o.appending(path: "\(d)/\(n)")) }
        }
        let frei = o.appending(path: "frei/baseq3").path, quake = o.appending(path: "quake/baseoa").path
        pruef(OpenArena.ist(frei) && !OpenArena.ist(quake) && !OpenArena.ist("") && Spieldaten.pruefe(.q3, frei) == nil && Spieldaten.pruefe(.q3, quake) == nil, "OpenArena is recognised by its files, not by the folder's name")
        try fm.moveItem(atPath: frei + "/pak6-patch088.pk3", toPath: frei + "/alt.pk3"); pruef(Spieldaten.pruefe(.q3, frei)?.contains("0.8.8") == true, "an older OpenArena is refused"); try fm.moveItem(atPath: frei + "/alt.pk3", toPath: frei + "/pak6-patch088.pk3")
        let s = Spielstart(ordner: o.appending(path: "daten")); var m = Einstellungen(); m.daten.q3 = frei; m.daten.doom = "/x"; let q3maps = Set(Einstellungen.maps.filter { $0.heimat == .q3 }.map(\.id))
        pruef(s.fehlende(m.daten).isSuperset(of: q3maps) && m.map == "q3dm1", "OpenArena has none of the Quake III maps"); m.meide(s.fehlende(m.daten)); pruef(m.map == "map01" && m.hindernis(ohne: q3maps) == nil, "so the match starts on a map of another game")
        m.bots = [.init()]; try s.schreibe({ var x = m; x.map = "q3dm17"; return x }()); pruef((try? String(contentsOf: s.ordner.appending(path: "settings/quadverse/start.cfg"), encoding: .utf8))?.contains("map map01\n") == true, "even if the settings still name one")
        m.spielart = .flaggen; m.meide(q3maps); pruef(m.hindernis(ohne: q3maps) != nil && (try? s.schreibe(m)) == nil, "Capture the Flag needs a game that has maps for it"); m.spielart = .bleiben; m.meide(q3maps); pruef(m.map == "map01" && m.hindernis(ohne: q3maps) == nil, "and a deathmatch works again")
        #if !os(WASI)
        func liegt() -> [String] { (try? fm.contentsOfDirectory(atPath: s.ordner.appending(path: "data/baseq3").path).sorted()) ?? [] }
        try s.verknuepfe(frei); let a = liegt(); try s.verknuepfe(quake); let b = liegt(); try s.verknuepfe(frei)
        pruef(a == OpenArena.paks.map { "oa-" + $0 }.sorted() && b == OpenArena.q3paks && liegt() == a, "switching between Quake III and OpenArena leaves no files of the other one behind")
        #endif
        pruef(Einstellungen.figuren(.q3, openArena: false) == ["Sarge", "Xaero", "Major"] && Einstellungen.figuren(.q3, openArena: true) == ["Sarge", "Assassin", "Major"], "the launcher names the character OpenArena really shows")
        pruef(OpenArena.stoff("base_object/boxq3_4:0:99") == "base_wall/basewall04:0:68" && OpenArena.stoff("base_wall/c_met5_2:128:69") == "base_wall/c_met5_2:128:69", "only textures missing in OpenArena are replaced")
    } catch { pruef(false, "OpenArena: \(error)") }
    // HD-Pakete: Anordnungen der Ports, dazu ein PNG mit 2 x 1 Bildpunkten (Dooms Grün, halb durchsichtiges Grau)
    do {
        let o = FileManager.default.temporaryDirectory.appending(path: "quadverse-hd-\(UUID())"); defer { try? FileManager.default.removeItem(at: o) }
        let bild = Bytes(Data(base64Encoded: "iVBORw0KGgoAAAANSUhEUgAAAAIAAAABCAYAAAD0In+KAAAAEUlEQVR4nGMUWSD3P+dBUiMAEFYEAlHDjqgAAAAASUVORK5CYII=")!)
        func lege(_ p: String, _ b: Bytes) throws { let u = o.appending(path: p); try FileManager.default.createDirectory(at: u.deletingLastPathComponent(), withIntermediateDirectories: true); try Data(b).write(to: u) }
        for p in ["doom/filter/doom/HIRES/Monsters/PLAYA1.png", "doom/filter/doom.doom1/hires/STBAR.png", "duke/highres/a.png", "duke/highres/0022.png", "hexen/data1/textures/ravdm5/#Lava1.png", "hexen/data1/models/paladin_0.png", "blood/up/tile0112.png"] { try lege(p, bild) }
        try lege("duke/duke3d.def", Bytes("// Kopf\ninclude \"teil.def\"\nmodel \"x.md3\" { skin { pal 0 file \"highres/a.png\" } texture 99 { pal 0 { file \"highres/a.png\" } } }\n".utf8))
        try lege("duke/teil.def", Bytes("define KISTE 7 /* { */\ntexture KISTE { pal 21 { file \"highres/0022.png\" } pal 0 { file \"highres\\A.PNG\" } glow { file \"highres/0022.png\" } }\ntilefromtexture 8 { file \"highres/a.png\" xoffset 1 }".utf8))
        try lege("blood/up.def", Bytes("texture 0112 {  pal 0 { file \"up/tile0112.png\" indexed }}\n".utf8))
        func paket(_ s: Spiel, _ p: String) throws -> HDPaket { try HDPaket(s, o.appending(path: p).path) }
        let d = try paket(.doom, "doom"), k = try paket(.duke, "duke"), h = try paket(.hexen, "hexen"); func da(_ p: HDPaket, _ n: String) -> Bool { p.hdFuer(Bild(1, 1), n).hd != nil }
        pruef(d.zahl == 1 && da(d, "PLAYA1") && k.zahl == 2 && da(k, "7") && da(k, "8") && !da(k, "99") && h.hexenWand(Bild(1, 1), "*LAVA1", "ravdm5").hd != nil && h.hexenWand(Bild(1, 1), "*lava1", "ravdm1").hd != nil && da(h, "models/paladin_0"), "HD packs of the usual ports are understood")
        var pal = Bytes(repeating: 0, count: 768); for i in 0..<16 { pal[(0x70 + i) * 3 + 1] = UInt8(255 - i * 16); pal[(0x20 + i) * 3] = UInt8(200 - i * 10) }
        let rot = HDPaket.rot(bild, pal); pruef(HDPaket.png(bild).map { $0.0 == 2 && $0.1 == 1 && $0.2 == [20, 160, 30, 255, 128, 128, 128, 128] } ?? false, "a PNG is read"); pruef(rot.map { Bytes($0[18...]) } == [0, 0, 140, 255, 128, 128, 128, 128], "the second marine turns red in HD as well")
        let bl = try paket(.blood, "blood"); var gruen = Bytes(repeating: 0, count: 768), tafel = Bytes(0...255), b112 = Bild(2, 1); gruen.replaceSubrange(3..<6, with: [20, 160, 30]); gruen.replaceSubrange(6..<9, with: [128, 128, 128]); gruen.replaceSubrange(9..<12, with: [200, 10, 5]); tafel[1] = 3; b112.px = [3, 2]; b112.tafel = tafel
        pruef(bl.zahl == 1 && bl.datei(bl.hdFuer(b112, "112"), gruen).map { $0.1 == "tga" && Bytes($0.0[18...]) == [5, 10, 200, 255, 128, 128, 128, 128] } == true, "Blood's colour tables work on HD pictures as well")
        let kopf: Bytes = [0, 0, 10, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 3, 0, 24, 0x20]; pruef(HDPaket.gekippt(kopf + [0x81, 1, 2, 3, 0, 7, 8, 9]).map { Bytes($0[17...]) } == [0, 7, 8, 9, 1, 2, 3, 1, 2, 3] && HDPaket.gekippt(kopf + [0x81, 1, 2]) == nil, "a TGA stored from the top is turned")
        
        #if canImport(ImageIO)
        let st = TurokKarte.stufen([V3(0, 0, 0), V3(30, 0, 40), V3(30, 60, 40)]); pruef(st.count == 5 && st.allSatisfy { p in Set(p.map(\.z)).count == 1 } && st.last?.first?.z == 40, "steep Turok floors turn into steps")
        var klein = Bild(1, 1); klein.px = [1]; let hh = h.helligkeit(h.hdFuer(klein, "models/paladin_0"), gruen) ?? 0; pruef(abs(hh - 115) < 8 && h.helligkeit(klein, gruen) == nil, "HD pictures are matched by their own brightness (\(hh))")
        #endif
        pruef(HDPaket.png(Bytes(bild.dropLast(40))) == nil && (try? paket(.doom, "hexen/data1/models")) == nil && (try? HDPaket(.duke, o.path + "/duke/duke3d.def")) == nil, "a pack without pictures and damaged files are refused")
    } catch { pruef(false, "HD packs: \(error)") }
    pruef(Aerenwert.alle.count == Spiel.allCases.count && Aerenwert.alle.first?.aera == .doom && Aerenwert.alle.allSatisfy { $0.tempo > 0 && $0.schaden > 0 }, "the info tab knows speed and weapons of every era")
    func antwort(_ s: String) -> Partie? { Partie([255, 255, 255, 255] + Bytes("infoResponse\n\\challenge\\abc\(s)".utf8), von: "10.0.0.2:27960", frage: "abc") }
    let gut = "\\game\\quadverse\\qv\\\(Importer.version)\\worlds\\\(e.welten)\\clients\\4\\sv_maxclients\\8\\mapname\\dm3\\hostname\\Ann;quit"
    pruef(antwort(gut)?.hindernis(e) == nil && antwort(gut)?.karte == "The Abandoned Base" && antwort(gut)?.name == "Annquit's game", "a friend's game can be joined")
    var c = vier; c.daten.ut = "/x"; c.aera = .doom; c.map = "dm3"; c.bots = [.init(aera: .doom), .init(), .init(), .init()]; c.waffen = .raketen; c.spielart = .flaggen
    pruef(c.hindernis == nil && c.aera == .doom && c.map == "ctf2" && c.waffen == .fair && c.zeitlimit == 15 && Set(c.botAeren).contains(.doom), "Capture the Flag brings its own maps, and every era takes part")
    pruef(["g_gametype 4", "g_eraMode 1", "capturelimit 5", "fraglimit 0", "g_eraWorlds \(c.welten)"].allSatisfy { c.befehle.contains("set \($0)\n") } && c.befehle.contains("addbot Sarge 3 \"\" 0 Sarge "), "the game balances the teams")
    pruef(antwort(gut + "\\gametype\\4").map { $0.hindernis(c) == nil } == true, "Doom II can join a friend's Capture the Flag")
    c.spielart = .bleiben; pruef(c.map == "dm3" && c.zeitlimit == 10 && c.befehle.contains("set g_gametype 0\n"), "back in a deathmatch its maps return")
    let marmor = V3(1.65, 1.45, 1.2), hell = UTKarte.gedeckelt(V3(150, 137, 98), marmor)
    pruef(UTKarte.gedeckelt(V3(150, 137, 98), V3(0.43, 0.38, 0.31)) == V3(150, 137, 98) && (hell / 127.5 * marmor).max() < 0.86 && hell.x > hell.y && hell.y > hell.z, "bright stone in Unreal maps is not washed out, dark stone keeps its light")
    pruef(Partie(Bytes("infoResponse\n".utf8), von: "", frage: "abc") == nil && Partie([255, 255, 255, 255] + Bytes("infoResponse\n\\challenge\\x".utf8), von: "", frage: "abc") == nil, "answers to other questions are ignored")
    pruef(["\\qv\\\(Importer.version)", "\\worlds\\\(e.welten)", "\\clients\\4"].allSatisfy { antwort(gut.replacingOccurrences(of: $0, with: $0.contains("clients") ? "\\clients\\8" : $0.contains("qv") ? "\\qv\\0" : "\\worlds\\1024"))?.hindernis(e) != nil }, "other version, missing era and full game are refused")
    pruef(["tkhive", "TKCITY5"].allSatisfy { m in let p = antwort(gut.replacingOccurrences(of: "dm3", with: m))!; return p.hindernis(e) == nil && p.hindernis(e, ohne: [m.lowercased()])?.contains("does not have that map") == true }, "a match on a map missing here is refused")
    pruef(antwort(gut.replacingOccurrences(of: "dm3", with: "q3dm17"))?.hindernis(e, ohne: ["q3dm17"])?.contains("OpenArena does not") == true && antwort(gut)?.hindernis(e, ohne: ["q3dm17"]) == nil, "Quake III and OpenArena can meet, except on maps of Quake III")
    pruef(Netz.zerlege("mac.local:28000")! == ("mac.local", 28000) && Netz.zerlege(" 10.0.0.2 ")! == ("10.0.0.2", 27960) && ["", "a b", "x;quit", "x:0", "-4", "1:2:3"].allSatisfy { Netz.zerlege($0) == nil }, "address without anything the console would execute")
    exit(0)
}
if (4...5).contains(args.count), args[1] == "--stoffe" {   // Texturen der Maps aus UT2004 und Turok 2 (dahinter), für tools/make_tables.py
    let u = Unreal(URL(filePath: args[2]), ut4: true)
    var z = try Einstellungen.maps.filter { $0.heimat == .ut4 }.flatMap { k in Set(try UT4Karte(u.paket(k.datei), u, k.id).alsQ3().stoffe.values.filter { $0.art == .dicht || $0.grund.range(of: "anubis-water|magmastu", options: .regularExpression) != nil }.map { "\(k.id)\t\($0.grund)\t\($0.voll)\n" }).sorted() }
    if args.count > 4 {
        let t = try Turok.offen(URL(filePath: args[4])), ort = Dictionary(t.stoffe.map { ($1, $0) }) { a, _ in a }
        func teile(_ v: String) -> (String, Int) { let w = v.split(separator: "|"); return (String(w[0]), Int(w[1])!) }
        for k in Einstellungen.maps where k.heimat == .turok && k.neu == (t is TurokNeu) {
            z += Set(try TurokKarte(t, k.datei).alsQ3().stoffe.values.filter { $0.art == .dicht }.map { s in let (d, i) = teile(s.voll); return "\(k.id)\t\(s.grund)\t\(try ort[s.voll] ?? t.textur(t.satz(d), i).name)\n" }).sorted()
        }
        for (n, v) in t.stoffe.sorted(by: { $0.key < $1.key }) {   // Messwerte: Breite, Höhe, Mittel, Streuung der Helligkeit
            let (d, i) = teile(v); guard let b = try? t.bild(t.satz(d), i) else { continue }; var m = V3(0, 0, 0), h: [Float] = []
            for p in b.px where p >= 0 { let c = V3(Float(Unreal.palette[Int(p) * 3]), Float(Unreal.palette[Int(p) * 3 + 1]), Float(Unreal.palette[Int(p) * 3 + 2])); m += c; h.append(0.3 * c.x + 0.59 * c.y + 0.11 * c.z) }
            guard h.count * 50 > b.px.count * 49 else { continue }; let l = h.reduce(0, +) / Float(h.count); m /= Float(h.count)
            z.append("=\t\(n)\t\(Int(b.weltW))\t\(Int(b.weltH))\t\(m.x)\t\(m.y)\t\(m.z)\t\((h.reduce(0) { $0 + ($1 - l) * ($1 - l) } / Float(h.count)).squareRoot())\n")
        }
    }
    try Data(z.joined().utf8).write(to: URL(filePath: args[3])); exit(0)
}
#if os(WASI)
// Unter Windows ruft der Starter (windows/quadverse.c) diese drei Schritte auf. Pfade kommen als /C/Ordner. Ausgabe: Name, Tabulator, Wert.
if args.count == 3 {
    let o = URL(filePath: args[2]), s = Spielstart(ordner: o, koffer: o.lastPathComponent == "portable" ? o : nil), e = s.lade()   // so heißt der Ordner nur in einer portablen Kopie
    do {
        switch args[1] {
        case "--pruefe": print("import\t\(s.importNoetig(e.daten) ? 1 : 0)\noa\t\(s.openArena(e.daten) ? 1 : 0)"); for x in Spiel.allCases { print("\(x.rawValue)\t\(s.koffer == nil && e.daten.spiele.contains(x) ? Spieldaten.pruefe(x, e.daten[x]) ?? "" : "")") }
            for x in Spiel.allCases { if let k = x.hd, let p = e.daten.hd[k] { do { print("hd\(x.rawValue)\t\(try HDPaket(x, p).zahl) pictures found\(s.hdTreffer(x, e.daten).map { ", \($0) in use" } ?? "")") } catch { print("hd\(x.rawValue)\t!\(error.localizedDescription)") } } }
            print("ohne\t\(s.fehlende(e.daten).sorted().joined(separator: " "))")
        case "--plan": try s.schreibe(e); print("import\t\(s.importNoetig(e.daten) ? 1 : 0)\nq3\t\(e.daten.q3)"); for n in s.openArena(e.daten) ? OpenArena.paks : OpenArena.q3paks { print("pak\t\(n)") }; s.argumente(e).forEach { print("arg\t\($0)") }
        case "--umwandeln": try Importer.starte(e.daten, ziel: s.ordner.appending(path: "data/import")) { print("\(Int($0 * 100))\t\($1)"); fflush(stdout) }
        case "--koffer": try JSONEncoder().encode(e.fuerKoffer).write(to: o.appending(path: "koffer.json"))
        default: exit(2)
        }
    } catch { print("fehler\t\(error.localizedDescription)"); exit(1) }
    exit(0)
}
#else
if args.count == 3, args[1] == "--raeume" {   // Bilder und Angaben für den Starter unter Windows
    let z = URL(filePath: args[2])
    try MainActor.assumeIsolated {
        for s in Spiel.allCases { try png(Raum.bild(s, breite: 1880, hoehe: 352)).write(to: z.appending(path: "raum\(s.rawValue).png")) }
        let ids = ["doom", "q1", "q2", "q3", "ut", "duke", "ut4", "turok", "hexen", "et", "ef", "blood", "hl", "unreal", "blood2", "avp", "sin", "deusex"]   // wie in Spieldaten
        let spiele = Spiel.allCases.map { s -> [String: Any] in
            let c = NSColor(s.farbe).usingColorSpace(.sRGB)!
            return ["id": ids[s.rawValue], "titel": s.titel, "kachel": s.kachel, "kurz": s.kurz, "gefuehl": s.gefuehl, "datei": s.datei, "istDatei": s.istDatei, "freiwillig": s.freiwillig,
                    "farbe": String(format: "#%02x%02x%02x", Int(c.redComponent * 255), Int(c.greenComponent * 255), Int(c.blueComponent * 255)), "hd": s.hd ?? "", "waffen": s.waffen, "gratis": s.gratis.map { ["url": $0.url, "ordner": $0.windows] } ?? [:]]
        }
        let regeln = [false, true].map { t in [false, true].map { k in [false, true].map { h in Einstellungen.Waffen.allCases.map { w in var r = Einstellungen(); r.echtesTempo = t; r.echterRueckstoss = k; r.echteHeilung = h; r.waffen = w; return Aerenwert.regeln(r) } } } }
        var e = Einstellungen(); e.name = "Player"; e.daten = Spieldaten(); for s in Spiel.allCases { e.daten[s] = "" }
        let alles: [String: Any] = ["version": Importer.version, "maxBots": Einstellungen.maxBots, "staerken": Einstellungen.staerken, "botNamen": Einstellungen.botNamen, "waffenArten": Spiel.waffenArten, "figuren": Einstellungen.figuren, "openArena": ["titel": OpenArena.titel, "url": OpenArena.url, "figuren": Einstellungen.figuren(.q3, openArena: true)], "spiele": spiele, "nachJahr": Spiel.nachJahr.map(\.rawValue), "werte": Aerenwert.alle.map { ["aera": $0.aera.rawValue, "tempo": $0.tempo, "schaden": $0.schaden] }, "regeln": regeln,
                                    "rivalen": Einstellungen.rivalen, "maps": Einstellungen.maps.map { ["id": $0.id, "titel": $0.titel, "heimat": $0.heimat.rawValue, "info": $0.info, "ctf": $0.ctf] }, "vorgabe": try JSONSerialization.jsonObject(with: JSONEncoder().encode(e))]
        try (Data("const ANGABEN = ".utf8) + JSONSerialization.data(withJSONObject: alles, options: [.sortedKeys, .prettyPrinted])).write(to: z.appending(path: "angaben.js"))
    }
    exit(0)
}
if args.count == 3, args[1] == "--icon" { try MainActor.assumeIsolated { try symbol(URL(filePath: args[2])) }; exit(0) }
if (4...6).contains(args.count), args[1] == "--bild" { _ = NSApplication.shared; try MainActor.assumeIsolated { try starterBild(args[2] == "-" ? .standard : Spielstart(ordner: URL(filePath: args[2])), URL(filePath: args[3]), teil: args.count > 4 ? .init(rawValue: args[4]) : nil, gross: args.count > 5 ? args[5] : nil) }; exit(0) }
if args.count == 2, args[1] == "--suche" { for p in Netz.frage(nil) { print(p.adresse, p.name, p.karte, p.spieler, separator: " | ") }; exit(0) }   // Spiele im Heimnetz
if args.count == 4, args[1] == "--koffer" {   // derselbe Weg wie „Make portable“, für Tests
    let s = Spielstart(ordner: URL(filePath: args[2])); var alt = -1
    do { try s.packe(s.lade(), nach: URL(filePath: args[3])) { let n = Int($0 * 10); if n != alt { alt = n; print(n * 10, "%", $1) } } } catch { print("ERROR:", error.localizedDescription); exit(1) }
    exit(0)
}
// Ohne Fenster: `--start <Ordner> [Engine-Argumente]` nimmt denselben Weg wie der Knopf „Play“ (für Tests).
if args.count >= 3, args[1] == "--start" {
    let s = args[2] == "-" ? Spielstart.standard : Spielstart(ordner: URL(filePath: args[2]))   // „-“: der eigene Ordner der App
    do {
        let p = try s.bereite(s.lade(), zusatz: Array(args.dropFirst(3))) { print(Int($0 * 100), "%", $1) }
        try p.run(); p.waitUntilExit(); print(s.fehlerzeile ?? "finished without errors"); exit(p.terminationStatus)
    } catch { print("ERROR:", error.localizedDescription); exit(1) }
}
StarterApp.main()
#endif
