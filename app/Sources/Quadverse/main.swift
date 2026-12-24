import SwiftUI

let args = CommandLine.arguments
if args.count == 8, args[1] == "--import" {   // leerer Ordner für Unreal Tournament: ohne
    var d = Spieldaten(); d.doom = args[2]; d.q1 = args[3]; d.q2 = args[4]; d.q3 = args[5]; d.ut = args[6]
    do { try Importer.starte(d, ziel: URL(filePath: args[7])) { print(Int($0 * 100), "%", $1) } } catch { print("ERROR:", error.localizedDescription); exit(1) }
    exit(0)
}
if args.count == 2, args[1] == "--test" {
    func pruef(_ ok: Bool, _ was: String) { print(ok ? "ok    " : "FAILED", was); if !ok { exit(1) } }
    func aeren(_ ich: Spiel, _ b: [Spiel?]) -> [Int] { var e = Einstellungen(); e.aera = ich; e.bots = b.map { .init(aera: $0) }; return e.botAeren.map(\.rawValue) }
    pruef(aeren(.doom, [nil, nil, nil]) == [1, 2, 3], "three automatic bots take the other worlds")
    pruef(aeren(.q3, [nil, nil, nil]) == [0, 1, 2], "also when you play Quake III")
    pruef(aeren(.q1, [nil, .doom, nil]) == [2, 0, 3], "fixed bots count before automatic ones")
    pruef(Set(aeren(.doom, Array(repeating: nil, count: 7))).count == 4, "seven bots spread over all worlds")
    var u = Einstellungen(); u.daten.ut = "/x"; u.bots = Array(repeating: .init(), count: 4)
    pruef(u.hindernis == nil && u.botAeren.map(\.rawValue) == [1, 2, 3, 4] && u.welten == 31, "with Unreal Tournament the fourth bot takes the fifth world")
    u.daten.ut = ""; pruef(u.hindernis == nil && !u.botAeren.contains(.ut) && u.welten == 15, "without it nobody is sent there")
    u.map = "dm-deck16"; pruef(u.hindernis != nil, "its arenas need its folder")
    u.map = "q3dm1"; u.aera = .ut; pruef(u.hindernis != nil, "its world as well")
    pruef(Einstellungen.sauber(" Mäx\";quit\\\n$Ø ") == "Maexquit", "name without characters the console would execute")
    var e = Einstellungen(); e.aera = .q2; e.bots = [.init(aera: .q2)]; pruef(e.hindernis != nil, "everyone in one world does not start")
    e.bots = [.init(skill: 5)]; pruef(e.hindernis == nil && e.befehle.contains("addbot Sarge 5 free 0 Sarge 0\n"), "skill and world end up in the command")
    pruef(Einstellungen.maps.allSatisfy { Importer.tabelle($0.id) != nil }, "every arena has its texture table")
    func antwort(_ s: String) -> Partie? { Partie([255, 255, 255, 255] + Bytes("infoResponse\n\\challenge\\abc\(s)".utf8), von: "10.0.0.2:27960", frage: "abc") }
    let gut = "\\game\\quadverse\\qv\\\(Importer.version)\\worlds\\\(e.welten)\\clients\\4\\sv_maxclients\\8\\mapname\\dm3\\hostname\\Ann;quit"
    pruef(antwort(gut)?.hindernis(e) == nil && antwort(gut)?.karte == "The Abandoned Base" && antwort(gut)?.name == "Annquit's game", "a friend's game can be joined")
    pruef(Partie(Bytes("infoResponse\n".utf8), von: "", frage: "abc") == nil && Partie([255, 255, 255, 255] + Bytes("infoResponse\n\\challenge\\x".utf8), von: "", frage: "abc") == nil, "answers to other questions are ignored")
    pruef(["\\qv\\\(Importer.version)", "\\worlds\\\(e.welten)", "\\clients\\4"].allSatisfy { antwort(gut.replacingOccurrences(of: $0, with: $0.contains("clients") ? "\\clients\\8" : $0.contains("qv") ? "\\qv\\0" : "\\worlds\\1024"))?.hindernis(e) != nil }, "other version, missing world and full game are refused")
    pruef(Netz.zerlege("mac.local:28000")! == ("mac.local", 28000) && Netz.zerlege(" 10.0.0.2 ")! == ("10.0.0.2", 27960) && ["", "a b", "x;quit", "x:0", "-4", "1:2:3"].allSatisfy { Netz.zerlege($0) == nil }, "address without anything the console would execute")
    exit(0)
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
