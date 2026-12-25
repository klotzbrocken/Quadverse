import SwiftUI

let args = CommandLine.arguments
if (8...10).contains(args.count), args[1] == "--import" {   // leerer Name bei einem freiwilligen Spiel: ohne. Hinter dem Ziel folgen Duke und UT2004
    var d = Spieldaten(); d.doom = args[2]; d.q1 = args[3]; d.q2 = args[4]; d.q3 = args[5]; d.ut = args[6]; if args.count > 8 { d.duke = args[8] }; if args.count > 9 { d.ut4 = args[9] }
    do { try Importer.starte(d, ziel: URL(filePath: args[7])) { print(Int($0 * 100), "%", $1) } } catch { print("ERROR:", error.localizedDescription); exit(1) }
    exit(0)
}
if args.count == 2, args[1] == "--test" {
    func pruef(_ ok: Bool, _ was: String) { print(ok ? "ok    " : "FAILED", was); if !ok { exit(1) } }
    func aeren(_ ich: Spiel, _ b: [Spiel?]) -> [Int] { var e = Einstellungen(); e.aera = ich; e.bots = b.map { .init(aera: $0) }; return e.botAeren.map(\.rawValue) }
    pruef(aeren(.doom, [nil, nil, nil]) == [1, 2, 3], "three automatic bots take the other eras")
    pruef(aeren(.q3, [nil, nil, nil]) == [0, 1, 2], "also when you play Quake III")
    pruef(aeren(.q1, [nil, .doom, nil]) == [2, 0, 3], "fixed bots count before automatic ones")
    pruef(Set(aeren(.doom, Array(repeating: nil, count: 7))).count == 4, "seven bots spread over all eras")
    var u = Einstellungen(); u.daten.ut = "/x"; u.bots = Array(repeating: .init(), count: 4)
    pruef(u.hindernis == nil && u.botAeren.map(\.rawValue) == [1, 2, 3, 4] && u.welten == 31, "with Unreal Tournament the fourth bot takes the fifth era")
    u.daten.ut = ""; pruef(u.hindernis == nil && !u.botAeren.contains(.ut) && u.welten == 15, "without it nobody is sent there")
    var w = Einstellungen(); w.daten.duke = "/x"; w.daten.ut4 = "/y"; w.bots = Array(repeating: .init(), count: 6)
    pruef(w.hindernis == nil && w.welten == 111 && !w.botAeren.contains(.ut) && Set(w.botAeren.prefix(5)).count == 5, "Duke and UT2004 work without the first Unreal Tournament")
    w.map = "dm-rankin"; pruef(w.hindernis == nil, "UT2004 arenas open with its folder"); w.daten.ut4 = ""; pruef(w.hindernis != nil, "and close without it")
    u.map = "dm-deck16"; pruef(u.hindernis != nil, "its arenas need its folder")
    u.map = "q3dm1"; u.aera = .ut; pruef(u.hindernis != nil, "its era as well")
    pruef(Einstellungen.sauber(" Mäx\";quit\\\n$Ø ") == "Maexquit", "name without characters the console would execute")
    var e = Einstellungen(); e.aera = .q2; e.bots = [.init(aera: .q2)]; pruef(e.hindernis != nil, "everyone in one era does not start")
    e.bots = [.init(skill: 5)]; pruef(e.hindernis == nil && e.befehle.contains("addbot Sarge 5 free 0 Sarge 0\n"), "skill and era end up in the command")
    pruef(Einstellungen.maps.allSatisfy { Importer.tabelle($0.id) != nil }, "every arena has its texture table")
    let lang = ["AbaddonHardwareBrush.brushes.ASupLowPanel512", "AbaddonHardwareBrush.brushes.ASupLowPanel256"].map { UT4Karte.kurz($0).split(separator: "/").last! }
    pruef(lang[0] != lang[1] && lang.allSatisfy { "gen/duke/w/u4_\($0)_v".count < 64 && "gen/u4/tex/u4_\($0)_v_nativ.tga".count < 64 }, "long UT2004 texture names stay distinct and fit the engine")
    var schach = Bild(2, 1); schach.px = [Unreal.farbe(0, 0, 0), Unreal.farbe(248, 248, 248)]
    pruef(abs(UT4Karte.weich(schach, SIMD2(0.5, 0.5))!.x - 124) < 8 && UT4Karte.weich(Bild(1, 1), SIMD2(0, 0)) == nil, "the sky blends between two pixels and keeps holes")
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
if args.count == 3, args[1] == "--icon" { try MainActor.assumeIsolated { try symbol(URL(filePath: args[2])) }; exit(0) }
if args.count == 4, args[1] == "--bild" { _ = NSApplication.shared; try MainActor.assumeIsolated { try starterBild(URL(filePath: args[2]), URL(filePath: args[3])) }; exit(0) }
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
