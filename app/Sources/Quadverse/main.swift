import SwiftUI

let args = CommandLine.arguments
if args.count == 7, args[1] == "--import" {
    var d = Spieldaten(); d.doom = args[2]; d.q1 = args[3]; d.q2 = args[4]; d.q3 = args[5]
    do { try Importer.starte(d, ziel: URL(filePath: args[6])) { print(Int($0 * 100), "%", $1) } } catch { print("ERROR:", error.localizedDescription); exit(1) }
    exit(0)
}
if args.count == 2, args[1] == "--test" {
    func pruef(_ ok: Bool, _ was: String) { print(ok ? "ok    " : "FAILED", was); if !ok { exit(1) } }
    func aeren(_ ich: Spiel, _ b: [Spiel?]) -> [Int] { var e = Einstellungen(); e.aera = ich; e.bots = b.map { .init(aera: $0) }; return e.botAeren.map(\.rawValue) }
    pruef(aeren(.doom, [nil, nil, nil]) == [1, 2, 3], "three automatic bots take the other worlds")
    pruef(aeren(.q3, [nil, nil, nil]) == [0, 1, 2], "also when you play Quake III")
    pruef(aeren(.q1, [nil, .doom, nil]) == [2, 0, 3], "fixed bots count before automatic ones")
    pruef(Set(aeren(.doom, Array(repeating: nil, count: 7))).count == 4, "seven bots spread over all worlds")
    pruef(Einstellungen.sauber(" Mäx\";quit\\\n$Ø ") == "Maexquit", "name without characters the console would execute")
    var e = Einstellungen(); e.aera = .q2; e.bots = [.init(aera: .q2)]; pruef(e.hindernis != nil, "everyone in one world does not start")
    e.bots = [.init(skill: 5)]; pruef(e.hindernis == nil && e.befehle.contains("addbot Sarge 5 free 0 Sarge 0\n"), "skill and world end up in the command")
    exit(0)
}
if args.count == 3, args[1] == "--icon" { try MainActor.assumeIsolated { try symbol(URL(filePath: args[2])) }; exit(0) }
if args.count == 4, args[1] == "--bild" { _ = NSApplication.shared; try MainActor.assumeIsolated { try starterBild(URL(filePath: args[2]), URL(filePath: args[3])) }; exit(0) }
// Ohne Fenster: `--start <Ordner> [Engine-Argumente]` nimmt denselben Weg wie der Knopf „Play“ (für Tests).
if args.count >= 3, args[1] == "--start" {
    let s = Spielstart(ordner: URL(filePath: args[2]))
    do {
        let p = try s.bereite(s.lade(), zusatz: Array(args.dropFirst(3))) { print(Int($0 * 100), "%", $1) }
        try p.run(); p.waitUntilExit(); print(s.fehlerzeile ?? "finished without errors"); exit(p.terminationStatus)
    } catch { print("ERROR:", error.localizedDescription); exit(1) }
}
StarterApp.main()
