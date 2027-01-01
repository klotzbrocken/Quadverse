import Foundation

/// Alles, was der Starter abfragt. Liegt als JSON neben den importierten Daten.
struct Einstellungen: Codable, Equatable {
    struct Bot: Codable, Equatable { var aera: Spiel?; var skill = 3 }  // aera nil = automatisch

    var daten = Spieldaten(), name = Self.vorname, aera = Spiel.q3, map = "q3dm1"
    #if os(WASI)
    static let vorname = "Player"
    #else
    static let vorname = NSFullUserName().split(separator: " ").first.map(String.init) ?? "Player"
    #endif
    enum Modus: String, Codable { case allein, gastgeber, gast }
    var modus = Modus.allein, internet = false, adresse = ""   // nur für Spiele im Netz
    var echtesTempo = false, echterRueckstoss = false, echteHeilung = false, verbuendet = true, arsenal = false, original = false, raketen = false, instagib = false, einzeln = false, waffenBleiben = false, strengesDoom = false, rueckspiel = false, zonen = 0, zeitlimit = 10, runden = 5, vollbild = true
    enum Spielart: Int, Codable { case uebernahme, bleiben, slipstream, chaos, multiverse, reborn, exil, flaggen }   // Reihenfolge wie g_eraMode, danach Capture the Flag
    var spielart = Spielart.uebernahme { didSet { if spielart == .chaos, oldValue != .chaos { waffen = .fair }; if spielart == .exil || spielart == .flaggen, raketen || instagib { waffen = .fair }; if (spielart == .flaggen) != (oldValue == .flaggen) { umstellen() } } }   // Chaos: ein Vorschlag, denn haben alle alles, tauscht man kaum etwas. Exile: In der Rocket Arena gibt es die Slipstream nicht, und in Instagib tötet sie
    var fraggrenze = 20, eroberungen = 5   // gelten nur ohne Übernahme
    /// Capture the Flag hat eigene Maps und eine übliche Spielzeit. Die Ären sind frei, auch die der Spiele, die es nicht kannten
    private mutating func umstellen() {
        let ctf = spielart == .flaggen, da = Self.maps.filter { $0.ctf == ctf && daten.spiele.contains($0.heimat) }
        if let k = Self.maps.first(where: { $0.id == map }), k.ctf != ctf { map = (da.first { $0.heimat == k.heimat } ?? da.first { $0.heimat == .q3 })?.id ?? "q3dm1" }
        if zeitlimit == (ctf ? 10 : 15) { zeitlimit = ctf ? 15 : 10 }
    }
    enum Waffen: Int, CaseIterable { case fair, arsenal, original, raketen, instagib; static let namen = ["Fair five", "Full arsenal", "Original", "Rocket Arena", "Instagib"] }   // die ersten drei in der Reihenfolge von g_arsenal, die letzten beiden ab 1 in der von g_rocketArena
    var waffen: Waffen { get { instagib ? .instagib : raketen ? .raketen : original ? .original : arsenal ? .arsenal : .fair } set { instagib = newValue == .instagib; raketen = newValue == .raketen; original = newValue == .original; arsenal = newValue == .arsenal } }
    /// Rocket Arena eins gegen eins, siehe g_eraDuel. Geht nur, wenn jeder in seiner Ära bleibt
    var duell: Bool { get { einzeln && raketen && spielart == .bleiben } set { einzeln = newValue; if newValue { spielart = .bleiben } } }
    /// Karten „Balanced“ und „Like the originals“: Tempo, Rückstoß und Gesundheit zusammen, die Waffen wählt man für sich. nil: eigene Mischung. In Rocket Arena und Instagib haben alle dieselbe Gesundheit
    var stil: Bool? { echtesTempo == echterRueckstoss && (raketen || instagib || echteHeilung == echtesTempo) ? echtesTempo : nil }
    mutating func setze(original o: Bool) { echtesTempo = o; echterRueckstoss = o; echteHeilung = o }
    /// Fehlt die gewählte Map den Dateien, etwa nach dem Wechsel von der CD zum Remaster, kommt eine andere dran
    mutating func meide(_ ohne: Set<String>) {
        guard ohne.contains(map), let k = Self.maps.first(where: { $0.id == map }) else { return }; let da = Self.maps.filter { $0.ctf == k.ctf && daten.spiele.contains($0.heimat) && !ohne.contains($0.id) }
        map = (da.first { $0.heimat == k.heimat } ?? da.first { $0.heimat == .q3 } ?? da.first)?.id ?? map   // OpenArena bringt keine Map mit
    }
    enum Hand: Int, Codable, CaseIterable { case rechts, mitte, links, aus }   // Reihenfolge wie HAND_ in cg_local.h
    var hand = Hand.rechts, wackeln = true, fadenkreuzDerAera = true, waffenwechsel = false, trefferton = false, musik = true, figur = 0   // 0 bis 2, siehe figuren
    var bots = [Bot(), Bot(), Bot()]

    struct Karte: Identifiable { let id: String, titel: String, heimat: Spiel, info: String; var datei = "", ctf = false; var neu: Bool { datei.hasSuffix(".map") } }   // datei: Name bei Unreal, wenn er anders lautet. Bei Blood das Musikstück. neu: nur im Remaster von Turok 2
    static let maps = [Karte(id: "map01", titel: "Entryway", heimat: .doom, info: "MAP01, small, 2 to 4 players"), Karte(id: "map07", titel: "Dead Simple", heimat: .doom, info: "MAP07, medium, 3 to 8 players"), Karte(id: "map11", titel: "Circle of Death", heimat: .doom, info: "MAP11, large, 4 to 8 players"), Karte(id: "map16", titel: "Suburbs", heimat: .doom, info: "MAP16, large, 4 to 8 players"),
                       Karte(id: "dm3", titel: "The Abandoned Base", heimat: .q1, info: "DM3, large, 4 to 8 players"), Karte(id: "dm6", titel: "The Dark Zone", heimat: .q1, info: "DM6, medium, 2 to 6 players"), Karte(id: "dm4", titel: "The Bad Place", heimat: .q1, info: "DM4, medium, 2 to 6 players"), Karte(id: "dm2", titel: "Claustrophobopolis", heimat: .q1, info: "DM2, large, 4 to 8 players"),
                       Karte(id: "q2dm1", titel: "The Edge", heimat: .q2, info: "Q2DM1, large, 5 to 8 players"), Karte(id: "q2dm8", titel: "Warehouse", heimat: .q2, info: "Q2DM8, large, 4 to 8 players"), Karte(id: "q2dm3", titel: "The Frag Pipe", heimat: .q2, info: "Q2DM3, medium, 3 to 6 players"), Karte(id: "q2dm2", titel: "Tokay's Towers", heimat: .q2, info: "Q2DM2, medium, 3 to 6 players"),
                       Karte(id: "q3dm17", titel: "The Longest Yard", heimat: .q3, info: "Q3DM17, in space, 3 to 8 players"), Karte(id: "q3dm6", titel: "The Campgrounds", heimat: .q3, info: "Q3DM6, large, 4 to 8 players"), Karte(id: "q3dm1", titel: "Arena Gate", heimat: .q3, info: "Q3DM1, small, 2 to 5 players"), Karte(id: "q3dm13", titel: "Lost World", heimat: .q3, info: "Q3DM13, medium, 2 to 6 players"),
                       Karte(id: "dm-deck16", titel: "Deck 16", heimat: .ut, info: "DM-Deck16][, large, 4 to 8 players", datei: "DM-Deck16]["), Karte(id: "dm-morpheus", titel: "Morpheus", heimat: .ut, info: "DM-Morpheus, low gravity, 3 to 8 players", datei: "DM-Morpheus"), Karte(id: "dm-turbine", titel: "Turbine", heimat: .ut, info: "DM-Turbine, medium, 3 to 6 players", datei: "DM-Turbine"), Karte(id: "dm-curse", titel: "Curse", heimat: .ut, info: "DM-Curse][, large, 4 to 8 players", datei: "DM-Curse]["),
                       Karte(id: "e1l1", titel: "Hollywood Holocaust", heimat: .duke, info: "E1L1, large, 4 to 8 players"), Karte(id: "e3l9", titel: "Stadium", heimat: .duke, info: "E3L9, open field, 3 to 8 players"), Karte(id: "e3l4", titel: "L.A. Rumble", heimat: .duke, info: "E3L4, rooftops, 3 to 8 players"), Karte(id: "e1l7", titel: "Faces of Death", heimat: .duke, info: "E1L7, medium, 3 to 8 players"),
                       Karte(id: "dm-rankin", titel: "Rankin", heimat: .ut4, info: "DM-Rankin, medium, 3 to 8 players", datei: "DM-Rankin"), Karte(id: "dm-deck17", titel: "Deck 17", heimat: .ut4, info: "DM-Deck17, large, 4 to 8 players", datei: "DM-Deck17"), Karte(id: "dm-1on1-roughinery", titel: "Roughinery", heimat: .ut4, info: "DM-1on1-Roughinery, small, 2 to 4 players", datei: "DM-1on1-Roughinery"), Karte(id: "dm-compressed", titel: "Compressed", heimat: .ut4, info: "DM-Compressed, medium, 2 to 6 players", datei: "DM-Compressed"),
                       Karte(id: "tkhive", titel: "The Hive", heimat: .turok, info: "The Hive, large, 4 to 8 players", datei: "Arena Levels.lsm|8"), Karte(id: "tkmarsh", titel: "The Marsh", heimat: .turok, info: "The Marsh, large, 4 to 8 players", datei: "Arena Levels.lsm|6"), Karte(id: "tkcave", titel: "The Cave", heimat: .turok, info: "The Cave, medium, 3 to 8 players", datei: "Arena Levels.lsm|7"), Karte(id: "tktemple", titel: "Temple", heimat: .turok, info: "Temple, very large, 6 to 8 players", datei: "Rok Match Levels.lsm|14"),
                       Karte(id: "ravdm5", titel: "Tom Foolery", heimat: .hexen, info: "RAVDM5, small, 2 to 4 players"), Karte(id: "ravdm3", titel: "Reckless Abandon", heimat: .hexen, info: "RAVDM3, medium, 2 to 6 players"), Karte(id: "ravdm2", titel: "Total Carnage", heimat: .hexen, info: "RAVDM2, large, 4 to 8 players"), Karte(id: "ravdm1", titel: "Atrium of Immolation", heimat: .hexen, info: "RAVDM1, large, 4 to 8 players"),
                       Karte(id: "etbunker", titel: "Battery Bunker", heimat: .et, info: "Seawall Battery, medium, 3 to 8 players"), Karte(id: "etoldtown", titel: "Old City", heimat: .et, info: "Siwa Oasis, large, 4 to 8 players"), Karte(id: "etbank", titel: "The Bank", heimat: .et, info: "Gold Rush, large, 4 to 8 players"), Karte(id: "etgarrison", titel: "Garrison", heimat: .et, info: "Siwa Oasis, medium, 2 to 6 players"),
                       Karte(id: "dm_kirk", titel: "Shock Training", heimat: .ef, info: "DM_Kirk, in space, low gravity, 3 to 8 players", datei: "dm_kirk"), Karte(id: "dm_quarterdeck", titel: "Quarter Deck", heimat: .ef, info: "DM_QuarterDeck, starship bridge, 2 to 6 players", datei: "dm_quarterdeck"),
                       Karte(id: "bb3", titel: "Bodies", heimat: .blood, info: "BB3, medium, 3 to 6 players", datei: "CBLOOD7"), Karte(id: "bb5", titel: "Click!", heimat: .blood, info: "BB5, medium, 3 to 6 players", datei: "CBLOOD10"), Karte(id: "bb7", titel: "Midgard", heimat: .blood, info: "BB7, large, 4 to 8 players", datei: "CBLOOD6"), Karte(id: "bb8", titel: "Fun With Heads", heimat: .blood, info: "BB8, small, 2 to 5 players", datei: "CBLOOD8"),
                       Karte(id: "crossfire", titel: "Crossfire", heimat: .hl, info: "crossfire, large, 4 to 8 players"), Karte(id: "stalkyard", titel: "Stalkyard", heimat: .hl, info: "stalkyard, medium, 3 to 8 players"), Karte(id: "datacore", titel: "Datacore", heimat: .hl, info: "datacore, large, 4 to 8 players"), Karte(id: "undertow", titel: "Undertow", heimat: .hl, info: "undertow, flooded, 3 to 8 players"),
                       Karte(id: "dmariza", titel: "Ariza", heimat: .unreal, info: "DmAriza, medium, 3 to 8 players", datei: "DmAriza"), Karte(id: "dmradikus", titel: "Radikus", heimat: .unreal, info: "DmRadikus, warp gates, 3 to 8 players", datei: "DmRadikus"), Karte(id: "dmtundra", titel: "Tundra", heimat: .unreal, info: "DmTundra, castle in the ice, 3 to 8 players", datei: "DmTundra"), Karte(id: "dmelsinore", titel: "Elsinore", heimat: .unreal, info: "DmElsinore, small castle, 2 to 4 players", datei: "DmElsinore"),
                       Karte(id: "b2bodies", titel: "Bodies II", heimat: .blood2, info: "BB_Bodies, medium, 3 to 6 players", datei: "BB_BODIES"), Karte(id: "b2midgard", titel: "Midgard II", heimat: .blood2, info: "BB_Midgard, large, 4 to 8 players", datei: "BB_MIDGARD"), Karte(id: "b2area15", titel: "Area 15", heimat: .blood2, info: "BB_Area15, medium, 3 to 8 players", datei: "BB_AREA15"), Karte(id: "b2keep", titel: "Blood Keep", heimat: .blood2, info: "BB_BloodKeep, medium, 3 to 8 players", datei: "BB_BLOODKEEP"),
                       Karte(id: "ctf2", titel: "McKinley Station", heimat: .q1, info: "CTF2, large, open middle", ctf: true), Karte(id: "ctf4", titel: "Gloom Castles", heimat: .q1, info: "CTF4, medium, two castles", ctf: true),
                       Karte(id: "q2ctf2", titel: "Stronghold Opposition", heimat: .q2, info: "Q2CTF2, large, two strongholds", ctf: true), Karte(id: "q2ctf5", titel: "Capture Showdown", heimat: .q2, info: "Q2CTF5, in space, long run", ctf: true),
                       Karte(id: "q3ctf1", titel: "Dueling Keeps", heimat: .q3, info: "Q3CTF1, medium, gothic keeps", ctf: true), Karte(id: "q3ctf4", titel: "Space CTF", heimat: .q3, info: "Q3CTF4, in space, jump pads", ctf: true),
                       Karte(id: "ctf-coret", titel: "Coret Facility", heimat: .ut, info: "CTF-Coret, large, indoors", datei: "CTF-Coret", ctf: true), Karte(id: "ctf-face", titel: "Facing Worlds", heimat: .ut, info: "CTF-Face, two towers in space", datei: "CTF-Face", ctf: true),
                       Karte(id: "ctf-grendelkeep", titel: "Grendelkeep", heimat: .ut4, info: "CTF-Grendelkeep, large, castle halls", datei: "CTF-Grendelkeep", ctf: true), Karte(id: "ctf-geothermal", titel: "Geothermal", heimat: .ut4, info: "CTF-Geothermal, large, lava plant", datei: "CTF-Geothermal", ctf: true),
                       Karte(id: "tkgraveyard", titel: "The Graveyard", heimat: .turok, info: "The Graveyard, small, open field", datei: "CTF Levels.lsm|0", ctf: true), Karte(id: "tkhivectf", titel: "The Hive CTF", heimat: .turok, info: "The Hive, medium, winding caves", datei: "CTF Levels.lsm|2", ctf: true),
                       Karte(id: "dm_ctf_station", titel: "CTF Station", heimat: .ef, info: "DM_CTF_Station, small, quick", datei: "dm_ctf_station", ctf: true), Karte(id: "dm_t2_new", titel: "Romulan CTF", heimat: .ef, info: "DM_T2_New, medium, romulan base", datei: "dm_t2_new", ctf: true),
                       Karte(id: "tkcity5", titel: "City 5", heimat: .turok, info: "City 5, large, 4 to 8 players", datei: "levels/mp/city-5.map"), Karte(id: "tkcity4", titel: "City 4", heimat: .turok, info: "City 4, large, 4 to 8 players", datei: "levels/mp/city-4.map"), Karte(id: "tkmarshes5", titel: "Marshes 5", heimat: .turok, info: "Marshes 5, large, 4 to 8 players", datei: "levels/mp/marshes-5.map"),
                       Karte(id: "sincity", titel: "SinCity", heimat: .sin, info: "SinCity, streets and rooftops, 3 to 8 players"), Karte(id: "biodm", titel: "Midnight", heimat: .sin, info: "BioDM, biotech lab, 3 to 8 players"),
                       Karte(id: "dxmp_smuggler", titel: "Smuggler", heimat: .deusex, info: "DXMP_Smuggler, hideout under New York, 2 to 8 players", datei: "DXMP_Smuggler"), Karte(id: "dxmp_cmd", titel: "CMD", heimat: .deusex, info: "DXMP_CMD, Vandenberg command center, 4 to 16 players", datei: "DXMP_CMD")]   // ganz hinten: Die Nummer einer Map steckt in den Namen ihrer Wände
    static let maxBots = 7
    static let staerken = ["Beginner", "Easy", "Medium", "Hard", "Nightmare"]
    static let figuren = [["Green marine", "Red marine", "Indigo marine"], ["Ranger", "Blue ranger", "Red ranger"], ["Grunt", "Athena", "Cyborg"], ["Sarge", "Xaero", "Major"], ["Blake", "Xan", "Ivana"], ["Duke", "Pig Cop", "Assault Trooper"], ["Malcolm", "Skaarj", "Lauren"], ["Turok", "Adon", "Fireborn"], ["Paladin", "Assassin", "Necromancer"], ["Allied soldier", "Axis soldier", "Covert op"], ["Munro", "Telsia", "Klingon"], ["Caleb", "Cultist", "Zombie"], ["Gordon", "Barney", "Grunt"], ["Dante", "Gina", "Skaarj Trooper"], ["Caleb", "Ophelia", "Ishmael"], ["Predator", "Marine", "Steel hunter"], ["Blade", "JC", "Elexis"], ["JC Denton", "UNATCO trooper", "NSF terrorist"]]   // je Ära drei, Reihenfolge wie Spiel
    static func figuren(_ s: Spiel, openArena: Bool) -> [String] { figuren[s.rawValue].map { openArena && $0 == "Xaero" ? OpenArena.figur : $0 } }
    static let botNamen = ["Sarge", "Visor", "Major", "Grunt", "Hunter", "Keel", "Daemia"]

    /// Grund, warum es noch nicht losgehen kann.
    var hindernis: String? {
        if daten.q3.isEmpty || daten.spiele.count < 2 { return "Please choose Quake III Arena or OpenArena, and at least one more game." }
        let da = daten.spiele, heimat = Self.maps.first { $0.id == map }?.heimat
        if let s = Spiel.allCases.first(where: { s in !da.contains(s) && (aera == s || modus != .gast && (heimat == s || bots.contains { $0.aera == s })) }) { return "Please choose your \(s.titel) \(s.istDatei ? "file" : "folder") first." }
        if Self.sauber(name).isEmpty { return "Please enter a name (letters and digits)." }
        if modus == .gast { return adresse.isEmpty ? "Pick a game from the list or enter an address." : Netz.zerlege(adresse) == nil ? "Please enter the address like 192.168.1.20 or 192.168.1.20:27960." : nil }
        if modus == .gastgeber, bots.count >= Self.maxBots { return "No seat is left for your friends. Remove a bot." }
        if modus == .gastgeber { return nil }
        if spielart == .uebernahme || spielart == .chaos, !bots.isEmpty, bots.allSatisfy({ $0.aera == aera }) { return "Everyone plays \(aera.titel). Give at least one bot another era." }
        return nil
    }

    /// Dasselbe, wenn bekannt ist, welche Maps fehlen. Mit OpenArena kann es sein, dass keines der Spiele eine Flaggen-Map hat
    func hindernis(ohne: Set<String>) -> String? { hindernis ?? (modus != .gast && ohne.contains(map) ? "None of your games has a map for this mode. Pick another mode or add a game." : nil) }

    /// Der Name landet in einer Konsolendatei der Engine: nur Zeichen, die dort nichts auslösen und die Quakes Schrift kennt.
    static func sauber(_ s: String) -> String {
        let um = ["ä": "ae", "ö": "oe", "ü": "ue", "Ä": "Ae", "Ö": "Oe", "Ü": "Ue", "ß": "ss"].reduce(s) { $0.replacingOccurrences(of: $1.key, with: $1.value) }
        let ok = um.folding(options: .diacriticInsensitive, locale: nil).filter { $0.isASCII && ($0.isLetter || $0.isNumber || " _-.".contains($0)) }
        return String(ok.trimmingCharacters(in: .whitespaces).prefix(20))
    }

    /// „Automatisch“ füllt immer die kleinste Ära auf. Du und die fest gewählten Bots zählen zuerst.
    var botAeren: [Spiel] {
        var n = Spiel.allCases.map { s in daten.spiele.contains(s) ? (s == aera ? 1 : 0) + bots.filter { $0.aera == s }.count : .max }
        return bots.map { b in
            if let a = b.aera { return a }
            let i = n.firstIndex(of: n.min()!)!; n[i] += 1; return Spiel(rawValue: i)!
        }
    }

    /// Gemessene Duelle mit allen vier Original-Regeln, siehe tests/paare.py: je Map eine Zeile, Name und für jedes Paar der Ären die Quote der ersten in Prozent, -1 ungemessen
    static let rivalen: [String: [Int]] = Dictionary(uniqueKeysWithValues: ((try? String(contentsOf: Importer.tabelle("rivals")!, encoding: .utf8)) ?? "").split(separator: "\n").map { z in let t = z.split(separator: " "); return (String(t[0]), t.dropFirst().compactMap { Int($0) }) })
    private static func quote(_ werte: [Int], _ a: Int, _ b: Int) -> Int? {
        let n = Spiel.allCases.count, k = min(a, b), g = max(a, b), i = k * (2 * n - k - 1) / 2 + g - k - 1
        guard a != b, i < werte.count, werte[i] >= 0 else { return nil }; return a < b ? werte[i] : 100 - werte[i]
    }
    /// Der ausgeglichenste Gegner auf dieser Map und deine Quote gegen ihn. Nur im Duell und mit den Regeln, mit denen gemessen wurde. Gleichstand: wer über alle Maps näher an 50 liegt
    var rivale: (aera: Spiel, quote: Int)? {
        guard modus == .allein, bots.count == 1, spielart == .bleiben, waffen == .original, stil == true, !waffenBleiben, let w = Self.rivalen[map] else { return nil }
        func fern(_ s: Spiel) -> Int { let q = Self.rivalen.values.compactMap { Self.quote($0, aera.rawValue, s.rawValue) }; return q.isEmpty ? 100 : abs(q.reduce(0, +) * 10 / q.count - 500) }
        return daten.spiele.compactMap { s in Self.quote(w, aera.rawValue, s.rawValue).map { (s, $0) } }.min { (abs($0.1 - 50), fern($0.0), $0.0.rawValue) < (abs($1.1 - 50), fern($1.0), $1.0.rawValue) }.map { (aera: $0.0, quote: $0.1) }
    }

    /// Ein Bit je Welt, die auf diesem Mac eingerichtet ist.
    var welten: Int { daten.spiele.reduce(0) { $0 | 1 << $1.rawValue } }

    /// Konsolenbefehle für den Start. `addbot` braucht eine geladene Map.
    var befehle: String {
        let ich = ["seta name \"\(Self.sauber(name))\"", "setu era \(aera.rawValue)", "setu qv \(Importer.version)", "setu worlds \(welten)", "seta cg_eraBob \(wackeln ? 1 : 0)", "seta cg_eraHand \(hand == .aus ? 0 : hand.rawValue)", "seta cg_drawGun \(hand == .aus ? 0 : 1)", "seta cg_eraCross \(fadenkreuzDerAera ? 1 : 0)", "seta cg_autoswitch \(waffenwechsel ? 1 : 0)", "seta cg_hitSound \(trefferton ? 1 : 0)", "seta cg_eraMusic \(musik ? 1 : 0)", "setu fig \(figur)", "bind 4 \"weapon 4\"", "bind 0 \"weapon 10\"", "bind q \"slip\"", "bind e \"slip -1\""]   // welche Waffe auf welcher Taste liegt, entscheidet im Spiel die Welt
        if modus == .gast { return (ich + ["connect -4 \(adresse.trimmingCharacters(in: .whitespaces))"]).joined(separator: "\n") + "\n" }
        let ctf = spielart == .flaggen
        var z = ich + ["set sv_hostname \"\(Self.sauber(name))\"", "set sv_qv \(Importer.version)", "set g_eraWorlds \(welten)", "set sv_maxclientsPerIP 8", "set sv_allowDownload 0", "set g_gametype \(ctf ? 4 : 0)", "set capturelimit \(eroberungen)", "set g_teamAutoJoin 1", "set g_friendlyFire 0", "set fraglimit \(spielart == .uebernahme || ctf ? 0 : fraggrenze)", "set timelimit \(zeitlimit)",
                 "set g_eraRounds \(runden)", "set g_eraPhysics \(echtesTempo ? 1 : 0)", "set g_eraKnockback \(echterRueckstoss ? 1 : 0)", "set g_eraHealth \(echteHeilung ? 1 : 0)", "set g_eraFriendly \(verbuendet ? 1 : 0)", "set g_arsenal \(raketen || instagib ? 0 : waffen.rawValue)", "set g_rocketArena \(max(0, waffen.rawValue - Waffen.original.rawValue))", "set g_eraDuel \(duell ? 1 : 0)", "set g_weaponStay \(waffenBleiben ? 1 : 0)", "set g_doomStrict \(strengesDoom ? 1 : 0)", "set g_eraReturn \(rueckspiel ? 1 : 0)", "set g_eraZones \(zonen)", "set g_eraMode \((ctf ? .bleiben : spielart).rawValue)",
                 "set sv_maxclients 8", "set bot_minplayers 0", "set nextmap \"map_restart 0\"", "map \(map)"]
        for (i, (b, a)) in zip(bots, botAeren).prefix(Self.maxBots).enumerated() { z.append("addbot \(Self.botNamen[i]) \(b.skill) \(ctf ? "\"\"" : "free") 0 \(Self.botNamen[i]) \(a.rawValue)") }
        return z.joined(separator: "\n") + "\n"
    }
}

/// Tempo und Waffen der Ären für den Info-Tab. Die Zahlen rechnet tests/werte.c aus den Tabellen des Spiels, `make test` vergleicht sie.
struct Aerenwert {
    let aera: Spiel, ausgewogen: Int, tempo: Int, schaden: Int
    /// Stärkste zuerst: Tempo mal Schaden. Die erste gegen die letzte ist das unfairste Paar.
    static let alle: [Aerenwert] = ((try? String(contentsOf: Importer.tabelle("aeren")!, encoding: .utf8)) ?? "").split(separator: "\n").compactMap { z in
        let t = z.split(separator: "\t").compactMap { Int($0) }; return t.count == 4 ? Spiel(rawValue: t[0]).map { Aerenwert(aera: $0, ausgewogen: t[1], tempo: t[2], schaden: t[3]) } : nil
    }.sorted { $0.tempo * $0.schaden > $1.tempo * $1.schaden }
    /// Was die gewählten Regeln davon übrig lassen
    static func regeln(_ e: Einstellungen) -> String {
        let w = [.fair: "Fair five: every era has equally good guns.", .arsenal: "Full arsenal: damage is evened out, but some eras own more guns.", .original: "Original weapons: the guns differ as shown here.", .raketen: "Rocket Arena: everyone has the same gun.", .instagib: "Instagib: everyone has the same gun."][e.waffen]!
        return w + (e.echtesTempo ? " Original speed: the eras run as shown here." : " Balanced speed: everyone runs \(alle.first { $0.aera == .q3 }?.ausgewogen ?? 320), Doom II \(alle.first { $0.aera == .doom }?.ausgewogen ?? 380).")
            + (e.echterRueckstoss ? " Original knockback: hits push as in the game of the shooter." : " Balanced knockback: every hit pushes as in Quake III.")
            + (e.raketen || e.instagib ? "" : e.echteHeilung ? " Original health and armour: every era follows its own rules." : " Balanced health and armour: Quake III rules for everyone.")
    }
}

extension Spiel: Codable {}

/// Ordner, Import und Start der Engine.
struct Spielstart {
    let ordner: URL
    /// Portable Kopie: Hier liegen die umgewandelten Daten, die Originale fehlen. nil: der normale Weg. Siehe Koffer.swift
    var koffer: URL? = nil

    private var datei: URL { ordner.appending(path: "starter.json") }
    private var daten: URL { (koffer ?? ordner).appending(path: "data") }              // fs_basepath: baseq3 und die importierte Mod
    /// Titelbild aus den Dateien des Spielers, der Import legt es ab
    func titelbild(_ s: Spiel) -> URL { mod.appending(path: "titel/\(s.rawValue)") }
    /// Eigenes Titelbild des Spielers. Liegt außerhalb der importierten Daten und überlebt so jeden neuen Import.
    func cover(_ s: Spiel) -> URL { ordner.appending(path: "covers/\(s.rawValue)") }
    /// Bilder, die der letzte Import aus einem HD-Paket übernommen hat. nil: Das jetzige Paket kommt erst beim nächsten Start dran
    func hdTreffer(_ s: Spiel, _ d: Spieldaten) -> Int? {
        guard let k = s.hd, let p = d.hd[k], let t = try? JSONDecoder().decode(Importer.Stand.self, from: Data(contentsOf: mod.appending(path: "import.json"))), t.version == Importer.version, t.daten.hd[k] == p else { return nil }; return t.hd?[k]
    }
    private var mod: URL { daten.appending(path: "quadverse") }
    private var persoenlich: URL { ordner.appending(path: "settings") } // fs_homepath: überlebt jeden neuen Import

    /// Legt die gespeicherten Werte über die Vorgaben. So bleibt nach einem Update alles erhalten, auch wenn neue Felder dazukommen. Früher gehörten Heilung und Rüstung zu den Original-Waffen.
    func lade() -> Einstellungen {
        var e = lies(datei) ?? Einstellungen()
        if let koffer, let k = lies(koffer.appending(path: "starter.json")) { e.daten = k.daten }   // spielbar ist, was in der Kopie steckt
        return e
    }
    private func lies(_ datei: URL) -> Einstellungen? {
        func ueber(_ a: Any, _ b: Any) -> Any { guard let a = a as? [String: Any], let b = b as? [String: Any] else { return b }; return a.merging(b) { ueber($0, $1) } }
        guard let grund = try? JSONSerialization.jsonObject(with: JSONEncoder().encode(Einstellungen())), let alt = try? JSONSerialization.jsonObject(with: Data(contentsOf: datei)),
              let e = try? JSONDecoder().decode(Einstellungen.self, from: JSONSerialization.data(withJSONObject: ueber(ueber(grund, ["echteHeilung": (alt as? [String: Any])?["original"] ?? false]), alt))) else { return nil }
        return e
    }
    #if !os(WASI)   // dort speichert der Starter
    func sichere(_ e: Einstellungen) throws {
        try FileManager.default.createDirectory(at: ordner, withIntermediateDirectories: true)
        try JSONEncoder().encode(e).write(to: datei, options: .atomic)
    }
    #endif

    func importNoetig(_ d: Spieldaten) -> Bool {
        guard koffer == nil else { return false }
        guard let s = try? JSONDecoder().decode(Importer.Stand.self, from: Data(contentsOf: mod.appending(path: "import.json"))) else { return true }
        return s.version != Importer.version || s.daten != d
    }

    func openArena(_ d: Spieldaten) -> Bool { koffer == nil ? OpenArena.ist(d.q3) : FileManager.default.fileExists(atPath: daten.appending(path: "baseq3/" + OpenArena.ziel("pak0.pk3")).path) }
    /// Maps, die nicht zur Wahl stehen. In einer portablen Kopie zählt, was drinsteckt
    func fehlende(_ d: Spieldaten) -> Set<String> {
        guard koffer != nil else { return Importer.fehlende(d) }; let oa = openArena(d)
        return Set(Einstellungen.maps.filter { d.spiele.contains($0.heimat) && ($0.heimat == .q3 ? oa : !FileManager.default.fileExists(atPath: mod.appending(path: "maps/\($0.id).bsp").path)) }.map(\.id))
    }

    /// Prüft die Einstellungen und schreibt die Befehle für die Engine.
    func schreibe(_ e: Einstellungen) throws {
        if let h = e.hindernis { throw ImportFehler(text: h) }
        if koffer == nil, let f = Spieldaten.pruefe(.q3, e.daten.q3) { throw ImportFehler(text: "\(Spiel.q3.titel): \(f)") }
        var e = e; if openArena(e.daten) { let ohne = fehlende(e.daten); e.meide(ohne); if let h = e.hindernis(ohne: ohne) { throw ImportFehler(text: h) } }
        let eigen = persoenlich.appending(path: "quadverse")
        try FileManager.default.createDirectory(at: eigen, withIntermediateDirectories: true)
        try Data(e.befehle.utf8).write(to: eigen.appending(path: "start.cfg"))
    }
    /// Aufruf der Engine. 512 MB, weil die Maps von Elite Force II mit Bots die üblichen 128 sprengen. 60 statt 20 Serverschritte je Sekunde: Schuss bis sichtbares Geschoss 32 statt 86 ms. com_maxfps bleibt auf 125, darüber kommen die Bilder ungleichmäßig.
    func argumente(_ e: Einstellungen) -> [String] {
        let feste = ["fs_basepath": daten.path, "fs_homepath": persoenlich.path, "fs_game": "quadverse", "sv_pure": "0", "vm_game": "0", "vm_cgame": "0", "vm_ui": "1",
                     "cl_renderer": "vulkan", "cl_launcher": "1", "r_fbo": "1", "r_bloom": "0", "r_textureMode": "GL_LINEAR_MIPMAP_LINEAR", "r_ext_max_anisotropy": "16", "r_ext_multisample": "0", "r_vbo": "0", "r_maxpolys": "4096", "r_maxpolyverts": "16384",
                     "com_introplayed": "1", "com_hunkMegs": "512", "com_soundMegs": "32", "sv_fps": "60", "snaps": "60", "rate": "100000", "net_enabled": e.modus == .allein ? "0" : "1", "net_port": "\(Netz.port)", "cl_timeout": "30", "cl_motd": "0", "cg_lagometer": "0", "cl_allowDownload": "0", "sv_master1": "", "sv_master2": "", "sv_master3": "", "r_fullscreen": e.vollbild ? "1" : "0", "r_mode": e.vollbild ? "-2" : "-1", "r_customwidth": "1280", "r_customheight": "720"]
        return feste.sorted { $0.key < $1.key }.flatMap { ["+set", $0.key, $0.value] }
    }

    #if !os(WASI)
    /// Nur die Original-Paks: fremde Paks im selben Ordner könnten Texturen und Spiellogik verändern.
    func verknuepfe(_ ordner: String) throws {
        let fm = FileManager.default, q3 = daten.appending(path: "baseq3"), oa = OpenArena.ist(ordner); try fm.createDirectory(at: q3, withIntermediateDirectories: true)
        for n in OpenArena.q3paks + OpenArena.paks.map(OpenArena.ziel) { try? fm.removeItem(at: q3.appending(path: n)) }   // auch die des anderen Spiels
        for n in oa ? OpenArena.paks : OpenArena.q3paks { try fm.createSymbolicLink(at: q3.appending(path: oa ? OpenArena.ziel(n) : n), withDestinationURL: URL(filePath: ordner).appending(path: n)) }
    }
    /// Bereitet alles vor und liefert den fertigen, noch nicht gestarteten Prozess.
    func bereite(_ e: Einstellungen, zusatz: [String] = [], melde: @escaping (Double, String) -> Void) throws -> Process {
        try schreibe(e)
        let fm = FileManager.default
        if koffer == nil { try fm.createDirectory(at: daten, withIntermediateDirectories: true) }
        if importNoetig(e.daten) { try Importer.starte(e.daten, ziel: mod, melde: melde) }

        if koffer == nil { try verknuepfe(e.daten.q3) }
        guard let programme = Bundle.main.executableURL?.deletingLastPathComponent() else { throw ImportFehler(text: "The app folder was not found.") }
        let logik = koffer == nil ? mod : persoenlich.appending(path: "quadverse")   // die Engine sucht an beiden Orten
        for n in ["qagameaarch64.dylib", "cgameaarch64.dylib"] {
            try? fm.removeItem(at: logik.appending(path: n))
            try Data(contentsOf: programme.appending(path: n)).write(to: logik.appending(path: n))   // nur der Inhalt: ein Quarantäne-Vermerk der geladenen App würde das Laden sperren
        }
        let waffe = "slipstream.pk3"   // die Modelle für Exile, siehe tools/slipstream.py
        try? fm.removeItem(at: logik.appending(path: waffe))
        try Data(contentsOf: programme.deletingLastPathComponent().appending(path: "Resources/" + waffe)).write(to: logik.appending(path: waffe))
        let p = Process()
        p.executableURL = programme.appending(path: "quake3e.aarch64")
        p.currentDirectoryURL = programme
        p.environment = ProcessInfo.processInfo.environment.merging(["SDL_VULKAN_LIBRARY": programme.appending(path: "libMoltenVK.dylib").path]) { $1 }
        p.arguments = argumente(e) + zusatz + ["+exec", "start.cfg"]
        fm.createFile(atPath: protokoll.path, contents: nil)
        let h = try FileHandle(forWritingTo: protokoll)
        p.standardOutput = h; p.standardError = h; p.standardInput = FileHandle.nullDevice
        return p
    }
    #endif
    var protokoll: URL { ordner.appending(path: "last-game.log") }

    /// Letzte Fehlerzeile der Engine, falls sie sich selbst beendet hat.
    var fehlerzeile: String? {
        (try? String(decoding: Data(contentsOf: protokoll), as: UTF8.self))?.split(separator: "\n").last { $0.contains("ERROR:") }.map { $0.contains("Server disconnected") ? "The host ended the game." : $0.contains("timed out") ? "The host stopped answering." : String($0) }
    }
}
