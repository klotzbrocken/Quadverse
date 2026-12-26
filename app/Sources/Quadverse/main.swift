#if canImport(SwiftUI)
import SwiftUI
#else
import Foundation
#endif

let args = CommandLine.arguments
if (8...10).contains(args.count), args[1] == "--import" {   // leerer Name: ohne dieses Spiel, nur Quake III muss sein. Hinter dem Ziel folgen Duke und UT2004
    var d = Spieldaten(); d.doom = args[2]; d.q1 = args[3]; d.q2 = args[4]; d.q3 = args[5]; d.ut = args[6]; if args.count > 8 { d.duke = args[8] }; if args.count > 9 { d.ut4 = args[9] }
    if let m = ProcessInfo.processInfo.environment["MAPS"] { Importer.nur = Set(m.split(separator: " ").map(String.init)) }   // zum Testen reichen oft wenige
    do { try Importer.starte(d, ziel: URL(filePath: args[7])) { print(Int($0 * 100), "%", $1) } } catch { print("ERROR:", error.localizedDescription); exit(1) }
    exit(0)
}
if args.count == 2, args[1] == "--test" {
    func pruef(_ ok: Bool, _ was: String) { print(ok ? "ok    " : "FAILED", was); if !ok { exit(1) } }
    var vier = Einstellungen(); vier.daten.doom = "/a"; vier.daten.q1 = "/b"; vier.daten.q2 = "/c"; vier.daten.q3 = "/d"
    func aeren(_ ich: Spiel, _ b: [Spiel?]) -> [Int] { var e = vier; e.aera = ich; e.bots = b.map { .init(aera: $0) }; return e.botAeren.map(\.rawValue) }
    pruef(aeren(.doom, [nil, nil, nil]) == [1, 2, 3], "three automatic bots take the other eras")
    pruef(aeren(.q3, [nil, nil, nil]) == [0, 1, 2], "also when you play Quake III")
    pruef(aeren(.q1, [nil, .doom, nil]) == [2, 0, 3], "fixed bots count before automatic ones")
    pruef(Set(aeren(.doom, Array(repeating: nil, count: 7))).count == 4, "seven bots spread over all eras")
    let r = Importer.raster(128, 128, 369, 369, [1, 0, 1, 0], true), s = Importer.raster(128, 64, 369, 369, [4, 1, 0.25, 0.5], false), k = Importer.raster(128, 128, 128, 32, [4, 1, 0.25, 0.75], true)
    pruef(r.x == 1 && r.y == 1, "a panel shrinks to the wall instead of being cut")
    pruef(s.x == 0.25 && s.y == 0.125 && k.x == 1 && k.y == 4 && k.text.contains("1.0 0 0 4.0 0.0 0.0"), "plain surfaces keep their size, a trim starts at the edge")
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
    pruef(e.hindernis != nil && e.befehle.contains("set g_eraMode 3\n"), "Absolute Chaos needs two eras to swap")
    e.spielart = .multiverse; pruef(e.hindernis == nil && e.befehle.contains("set g_eraMode 4\n"), "Multiverse starts even if everyone picked the same era")
    pruef(e.befehle.contains("seta cg_autoswitch 0\n"), "a weapon picked up is not drawn unless the player wants it"); e.waffenwechsel = true; pruef(e.befehle.contains("seta cg_autoswitch 1\n"), "and is if they do"); e.spielart = .uebernahme; e.waffen = .fair
    pruef(Einstellungen.figuren.count == Spiel.allCases.count && e.befehle.contains("setu fig 0\n") && { var x = e; x.figur = 1; return x.befehle.contains("setu fig 1\n") }(), "every era has two characters, and the choice reaches the game")
    e.bots = [.init(skill: 5)]; pruef(e.hindernis == nil && e.befehle.contains("addbot Sarge 5 free 0 Sarge 0\n"), "skill and era end up in the command")
    pruef(Einstellungen.maps.allSatisfy { Importer.tabelle($0.id) != nil }, "every arena has its texture table")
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
    func antwort(_ s: String) -> Partie? { Partie([255, 255, 255, 255] + Bytes("infoResponse\n\\challenge\\abc\(s)".utf8), von: "10.0.0.2:27960", frage: "abc") }
    let gut = "\\game\\quadverse\\qv\\\(Importer.version)\\worlds\\\(e.welten)\\clients\\4\\sv_maxclients\\8\\mapname\\dm3\\hostname\\Ann;quit"
    pruef(antwort(gut)?.hindernis(e) == nil && antwort(gut)?.karte == "The Abandoned Base" && antwort(gut)?.name == "Annquit's game", "a friend's game can be joined")
    pruef(Partie(Bytes("infoResponse\n".utf8), von: "", frage: "abc") == nil && Partie([255, 255, 255, 255] + Bytes("infoResponse\n\\challenge\\x".utf8), von: "", frage: "abc") == nil, "answers to other questions are ignored")
    pruef(["\\qv\\\(Importer.version)", "\\worlds\\\(e.welten)", "\\clients\\4"].allSatisfy { antwort(gut.replacingOccurrences(of: $0, with: $0.contains("clients") ? "\\clients\\8" : $0.contains("qv") ? "\\qv\\0" : "\\worlds\\1024"))?.hindernis(e) != nil }, "other version, missing era and full game are refused")
    pruef(Netz.zerlege("mac.local:28000")! == ("mac.local", 28000) && Netz.zerlege(" 10.0.0.2 ")! == ("10.0.0.2", 27960) && ["", "a b", "x;quit", "x:0", "-4", "1:2:3"].allSatisfy { Netz.zerlege($0) == nil }, "address without anything the console would execute")
    exit(0)
}
if args.count == 4, args[1] == "--stoffe" {   // Texturen der Maps aus UT2004, für tools/make_tables.py
    let u = Unreal(URL(filePath: args[2]), ut4: true)
    let z = try Einstellungen.maps.filter { $0.heimat == .ut4 }.flatMap { k in Set(try UT4Karte(u.paket(k.datei), u).alsQ3().stoffe.values.filter { $0.art == .dicht }.map { "\(k.id)\t\($0.grund)\t\($0.voll)\n" }).sorted() }
    try Data(z.joined().utf8).write(to: URL(filePath: args[3])); exit(0)
}
#if os(WASI)
// Unter Windows ruft der Starter (windows/quadverse.c) diese drei Schritte auf. Pfade kommen als /C/Ordner. Ausgabe: Name, Tabulator, Wert.
if args.count == 3 {
    let s = Spielstart(ordner: URL(filePath: args[2])), e = s.lade()
    do {
        switch args[1] {
        case "--pruefe": print("import\t\(s.importNoetig(e.daten) ? 1 : 0)"); for x in Spiel.allCases { print("\(x.rawValue)\t\(e.daten.spiele.contains(x) ? Spieldaten.pruefe(x, e.daten[x]) ?? "" : "")") }
        case "--plan": try s.schreibe(e); print("import\t\(s.importNoetig(e.daten) ? 1 : 0)\nq3\t\(e.daten.q3)"); s.argumente(e).forEach { print("arg\t\($0)") }
        case "--umwandeln": try Importer.starte(e.daten, ziel: s.ordner.appending(path: "data/import")) { print("\(Int($0 * 100))\t\($1)"); fflush(stdout) }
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
        let ids = ["doom", "q1", "q2", "q3", "ut", "duke", "ut4"]   // wie in Spieldaten
        let spiele = Spiel.allCases.map { s -> [String: Any] in
            let c = NSColor(s.farbe).usingColorSpace(.sRGB)!
            return ["id": ids[s.rawValue], "titel": s.titel, "kachel": s == .ut4 ? "UT 2004" : s == .ut ? "UT 99" : s.titel, "kurz": s.kurz, "gefuehl": s.gefuehl, "datei": s.datei, "istDatei": s == .doom || s == .duke, "freiwillig": s.freiwillig,
                    "farbe": String(format: "#%02x%02x%02x", Int(c.redComponent * 255), Int(c.greenComponent * 255), Int(c.blueComponent * 255))]
        }
        var e = Einstellungen(); e.name = "Player"; e.daten = Spieldaten(); for s in Spiel.allCases { e.daten[s] = "" }
        let alles: [String: Any] = ["version": Importer.version, "maxBots": Einstellungen.maxBots, "staerken": Einstellungen.staerken, "botNamen": Einstellungen.botNamen, "figuren": Einstellungen.figuren, "spiele": spiele,
                                    "maps": Einstellungen.maps.map { ["id": $0.id, "titel": $0.titel, "heimat": $0.heimat.rawValue, "info": $0.info] }, "vorgabe": try JSONSerialization.jsonObject(with: JSONEncoder().encode(e))]
        try (Data("const ANGABEN = ".utf8) + JSONSerialization.data(withJSONObject: alles, options: [.sortedKeys, .prettyPrinted])).write(to: z.appending(path: "angaben.js"))
    }
    exit(0)
}
if args.count == 3, args[1] == "--icon" { try MainActor.assumeIsolated { try symbol(URL(filePath: args[2])) }; exit(0) }
if (4...5).contains(args.count), args[1] == "--bild" { _ = NSApplication.shared; try MainActor.assumeIsolated { try starterBild(URL(filePath: args[2]), URL(filePath: args[3]), teil: args.count > 4 ? .init(rawValue: args[4]) : nil) }; exit(0) }
if args.count == 2, args[1] == "--suche" { for p in Netz.frage(nil) { print(p.adresse, p.name, p.karte, p.spieler, separator: " | ") }; exit(0) }   // Spiele im Heimnetz
// Ohne Fenster: `--start <Ordner> [Engine-Argumente]` nimmt denselben Weg wie der Knopf „Play“ (für Tests).
if args.count >= 3, args[1] == "--start" {
    let s = Spielstart(ordner: URL(filePath: args[2]))
    do {
        let p = try s.bereite(s.lade(), zusatz: Array(args.dropFirst(3))) { print(Int($0 * 100), "%", $1) }
        try p.run(); p.waitUntilExit(); print(s.fehlerzeile ?? "finished without errors"); exit(p.terminationStatus)
    } catch { print("ERROR:", error.localizedDescription); exit(1) }
}
StarterApp.main()
#endif
