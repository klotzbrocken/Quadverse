import Foundation

/// OpenArena 0.8.8 anstelle von Quake III: frei, mit eigenen Bildern, Figuren und Klängen unter denselben Namen. Was fehlt, ergänzt der Import (openArena unten).
enum OpenArena {
    static let titel = "OpenArena", url = "https://sourceforge.net/projects/oarena/files/", figur = "Assassin"   // die Figur an der Stelle von Xaero
    static let paks = ["pak0", "pak1-maps", "pak2-players", "pak4-textures", "pak5-TA", "pak6-misc", "pak6-patch085", "pak6-patch088"].map { $0 + ".pk3" }   // ohne pak2-players-mature
    static let q3paks = (0...8).map { "pak\($0).pk3" }

    /// Entscheidet der Inhalt, nicht der Name des Ordners
    static func ist(_ ordner: String) -> Bool { !ordner.isEmpty && (try? Wolf(URL(filePath: ordner).appending(path: "pak0.pk3"))).map { $0.hat("textures/oafx/bfgfx.tga") && !$0.hat("maps/q3dm1.bsp") } ?? false }
    /// Name in data/baseq3. Eine fremde Datei namens pak0 bis pak8 lehnt die Engine ab (FS_CheckIdPaks)
    static func ziel(_ pak: String) -> String { "oa-" + pak }

    /// Texturen aus Quake III, die OpenArena nicht hat, und die ähnlichste dafür. Dahinter deren Helligkeit
    private static let stoffe = ["base_object/boxq3_3": ("base_support/x_support", 35), "base_object/boxq3_3b": ("base_support/x_support2", 36), "base_object/boxq3_4": ("base_wall/basewall04", 68), "base_object/boxq3_4b": ("base_wall/bluemetalsupport2c", 86),
                                 "base_support/metal1_1": ("base_wall/c_met5_2", 60), "base_support/metal3_3": ("base_wall/bluemetalsupport2c", 86), "base_support/support1rust": ("base_floor/proto_grill", 20), "base_support/support1shiny": ("base_trim/slots1_1", 64), "base_support/wplat1_1": ("base_support/plate2_5", 39),
                                 "base_wall/atech1_e": ("base_wall/atech2_c", 35), "base_wall/greenmet2b": ("base_trim/dirty_pewter", 46), "base_wall/q3tourney1": ("base_wall/comp3", 65), "skin/skin6": ("skin/skin6thrust", 80)]
    /// Eintrag einer Texturtabelle, Name:Einheiten:Helligkeit
    static func stoff(_ q: String) -> String { let t = q.split(separator: ":"); return stoffe[String(t[0])].map { "\($0.0):\(t.count > 1 ? t[1] : "0"):\($0.1)" } ?? q }
}

extension Importer {
    /// Füllt die Lücken, damit Spiellogik und Darstellung dieselben Namen finden wie bei Quake III
    func openArena(_ oa: Wolf) throws {
        for n in oa.inhalt.keys.sorted() {   // die Skins nennen ihre Bilder selbst, die bleiben im Paket
            for o in ["models/players/", "sound/player/"] where n.hasPrefix(o + "assassin/") && [".md3", ".skin", ".cfg", ".wav"].contains(where: n.hasSuffix) || n.hasPrefix(o + "assassin/icon_") { try schreib(o + "xaero/" + n.dropFirst(o.count + 9), oa.lies(n)) }
        }
        // Namen aus Einstellungen.botNamen, die OpenArena nicht kennt
        try schreib("scripts/quadverse.bot", Bytes([("Visor", "sergei"), ("Hunter", "liz"), ("Keel", "skelebot"), ("Daemia", "beret")].map { "{\nname \($0)\nmodel sarge\naifile bots/\($1)_c.c\n}\n" }.joined().utf8))
        for n in ["fireloud", "lava_short"] { try schreib("sound/world/\(n).wav", wav(Array(repeating: 0, count: 200), rate: 22050, pegel: nil)) }   // nur die Maps von Quake III spielen sie
        for (n, e) in [("tim_comp_hum3", "neonhum"), ("water1", "waterfall")] { try schreib("sound/world/\(n).wav", oa.lies("sound/world/\(e).wav")) }   // q3Ambients in cg_era.c
        shader += "powerups/blueflag\n{\n deformVertexes wave 100 sin 3 0 0 0\n {\n  map textures/oafx/quadmultshell.tga\n  blendFunc add\n  rgbGen const ( 1 0.2 0.1 )\n  tcMod scroll 1 0.5\n  tcGen environment\n }\n}\n"   // Quad Damage im roten Team
    }
}
