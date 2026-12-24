import Foundation

/// Alles, was der Starter abfragt. Liegt als JSON neben den importierten Daten.
struct Einstellungen: Codable, Equatable {
    struct Bot: Codable, Equatable { var aera: Spiel?; var skill = 3 }  // aera nil = automatisch

    var daten = Spieldaten(), name = NSFullUserName().split(separator: " ").first.map(String.init) ?? "Player", aera = Spiel.doom, map = "q3dm1"
    var echtesTempo = false, verbuendet = true, zeitlimit = 10, runden = 5, vollbild = true
    var bots = [Bot(), Bot(), Bot()]

    struct Karte: Identifiable { let id: String, titel: String, info: String }
    static let maps = [Karte(id: "q3dm1", titel: "Arena Gate", info: "From Quake III, small, 2 to 5 players"), Karte(id: "q2dm1", titel: "The Edge", info: "From Quake 2, large, 5 to 8 players")], maxBots = 7
    static let staerken = ["Beginner", "Easy", "Medium", "Hard", "Nightmare"]
    static let botNamen = ["Sarge", "Visor", "Major", "Grunt", "Hunter", "Keel", "Daemia"]

    /// Grund, warum es noch nicht losgehen kann.
    var hindernis: String? {
        if Self.sauber(name).isEmpty { return "Please enter a name (letters and digits)." }
        if !bots.isEmpty, bots.allSatisfy({ $0.aera == aera }) { return "Everyone plays \(aera.titel). Give at least one bot another world." }
        return nil
    }

    /// Der Name landet in einer Konsolendatei der Engine: nur Zeichen, die dort nichts auslösen und die Quakes Schrift kennt.
    static func sauber(_ s: String) -> String {
        let um = ["ä": "ae", "ö": "oe", "ü": "ue", "Ä": "Ae", "Ö": "Oe", "Ü": "Ue", "ß": "ss"].reduce(s) { $0.replacingOccurrences(of: $1.key, with: $1.value) }
        let ok = um.folding(options: .diacriticInsensitive, locale: nil).filter { $0.isASCII && ($0.isLetter || $0.isNumber || " _-.".contains($0)) }
        return String(ok.trimmingCharacters(in: .whitespaces).prefix(20))
    }

    /// „Automatisch“ füllt immer die kleinste Ära auf. Du und die fest gewählten Bots zählen zuerst.
    var botAeren: [Spiel] {
        var n = Spiel.allCases.map { s in (s == aera ? 1 : 0) + bots.filter { $0.aera == s }.count }
        return bots.map { b in
            if let a = b.aera { return a }
            let i = n.firstIndex(of: n.min()!)!; n[i] += 1; return Spiel(rawValue: i)!
        }
    }

    /// Konsolenbefehle für den Start. `addbot` braucht eine geladene Map.
    var befehle: String {
        var z = ["seta name \"\(Self.sauber(name))\"", "setu era \(aera.rawValue)", "set g_gametype 0", "set fraglimit 0", "set timelimit \(zeitlimit)",
                 "set g_eraRounds \(runden)", "set g_eraPhysics \(echtesTempo ? 1 : 0)", "set g_eraFriendly \(verbuendet ? 1 : 0)",
                 "set sv_maxclients 8", "set bot_minplayers 0", "bind 4 \"weapon 8\"", "set nextmap \"map_restart 0\"", "map \(map)"]
        for (i, (b, a)) in zip(bots, botAeren).prefix(Self.maxBots).enumerated() { z.append("addbot \(Self.botNamen[i]) \(b.skill) free 0 \(Self.botNamen[i]) \(a.rawValue)") }
        return z.joined(separator: "\n") + "\n"
    }
}

extension Spiel: Codable {}

/// Ordner, Import und Start der Engine.
struct Spielstart {
    let ordner: URL
    static let standard = URL.applicationSupportDirectory.appending(path: "Quadverse")

    private var datei: URL { ordner.appending(path: "starter.json") }
    private var daten: URL { ordner.appending(path: "data") }              // fs_basepath: baseq3 und die importierte Mod
    private var mod: URL { daten.appending(path: "quadverse") }
    private var persoenlich: URL { ordner.appending(path: "settings") } // fs_homepath: überlebt jeden neuen Import

    func lade() -> Einstellungen { (try? JSONDecoder().decode(Einstellungen.self, from: Data(contentsOf: datei))) ?? Einstellungen() }
    func sichere(_ e: Einstellungen) throws {
        try FileManager.default.createDirectory(at: ordner, withIntermediateDirectories: true)
        try JSONEncoder().encode(e).write(to: datei, options: .atomic)
    }

    func importNoetig(_ d: Spieldaten) -> Bool {
        guard let s = try? JSONDecoder().decode(Importer.Stand.self, from: Data(contentsOf: mod.appending(path: "import.json"))) else { return true }
        return s.version != Importer.version || s.daten != d
    }

    /// Bereitet alles vor und liefert den fertigen, noch nicht gestarteten Prozess.
    func bereite(_ e: Einstellungen, zusatz: [String] = [], melde: @escaping (Double, String) -> Void) throws -> Process {
        if let h = e.hindernis { throw ImportFehler(text: h) }
        if let f = Spieldaten.pruefe(.q3, e.daten.q3) { throw ImportFehler(text: "\(Spiel.q3.titel): \(f)") }
        let fm = FileManager.default
        try fm.createDirectory(at: daten, withIntermediateDirectories: true)
        if importNoetig(e.daten) { try Importer.starte(e.daten, ziel: mod, melde: melde) }

        // Nur die neun Original-Paks: fremde Paks im selben Ordner könnten Texturen und Spiellogik verändern.
        let q3 = daten.appending(path: "baseq3")
        try fm.createDirectory(at: q3, withIntermediateDirectories: true)
        for i in 0...8 {
            let link = q3.appending(path: "pak\(i).pk3")
            try? fm.removeItem(at: link)
            try fm.createSymbolicLink(at: link, withDestinationURL: URL(filePath: e.daten.q3).appending(path: "pak\(i).pk3"))
        }
        guard let programme = Bundle.main.executableURL?.deletingLastPathComponent() else { throw ImportFehler(text: "The app folder was not found.") }
        for n in ["qagameaarch64.dylib", "cgameaarch64.dylib"] {
            try? fm.removeItem(at: mod.appending(path: n))
            try Data(contentsOf: programme.appending(path: n)).write(to: mod.appending(path: n))   // nur der Inhalt: ein Quarantäne-Vermerk der geladenen App würde das Laden sperren
        }
        let eigen = persoenlich.appending(path: "quadverse")
        try fm.createDirectory(at: eigen, withIntermediateDirectories: true)
        try e.befehle.write(to: eigen.appending(path: "start.cfg"), atomically: true, encoding: .ascii)

        let p = Process()
        p.executableURL = programme.appending(path: "quake3e.aarch64")
        p.currentDirectoryURL = programme
        p.environment = ProcessInfo.processInfo.environment.merging(["SDL_VULKAN_LIBRARY": programme.appending(path: "libMoltenVK.dylib").path]) { $1 }
        // 60 statt 20 Serverschritte je Sekunde: Schuss bis sichtbares Geschoss 32 statt 86 ms. com_maxfps bleibt auf 125, darüber kommen die Bilder ungleichmäßig.
        let feste = ["fs_basepath": daten.path, "fs_homepath": persoenlich.path, "fs_game": "quadverse", "sv_pure": "0", "vm_game": "0", "vm_cgame": "0", "vm_ui": "1",
                     "cl_renderer": "vulkan", "cl_launcher": "1", "r_fbo": "1", "r_bloom": "0", "r_ext_multisample": "0", "r_vbo": "0", "r_maxpolys": "4096", "r_maxpolyverts": "16384",
                     "com_introplayed": "1", "sv_fps": "60", "snaps": "60", "net_enabled": "0", "r_fullscreen": e.vollbild ? "1" : "0", "r_mode": e.vollbild ? "-2" : "-1", "r_customwidth": "1280", "r_customheight": "720"]
        p.arguments = feste.sorted { $0.key < $1.key }.flatMap { ["+set", $0.key, $0.value] } + zusatz + ["+exec", "start.cfg"]
        fm.createFile(atPath: protokoll.path, contents: nil)
        let h = try FileHandle(forWritingTo: protokoll)
        p.standardOutput = h; p.standardError = h; p.standardInput = FileHandle.nullDevice
        return p
    }
    var protokoll: URL { ordner.appending(path: "last-game.log") }

    /// Letzte Fehlerzeile der Engine, falls sie sich selbst beendet hat.
    var fehlerzeile: String? {
        (try? String(decoding: Data(contentsOf: protokoll), as: UTF8.self))?.split(separator: "\n").last { $0.contains("ERROR:") }.map(String.init)
    }
}
