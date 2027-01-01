import Foundation
#if canImport(simd)
import simd
#endif

/// Half-Life (1998): PAK-Datei und lose Dateien im Ordner „valve“, Texturen in WAD-Dateien, Modelle mit Skelett.
struct HalbesLeben {
    private(set) var paks: Paks; private var wads: [Wad] = [], waende: [String: (Int, String)] = [:]

    init(_ ordner: URL) throws {
        paks = try Paks(ordner); if let f = (try? Paks(ordner.deletingLastPathComponent().appending(path: "tfc")))?.inhalt["models/flag.mdl"] { paks.inhalt["models/flag.mdl"] = f }   // eine Flagge hatte erst Team Fortress Classic, das jeder Ausgabe beilag
        for n in ["halflife", "liquids", "xeno", "decals", "gfx", "fonts", "cached"] { if let b = try? paks.lies("\(n).wad") { wads.append(try Wad(b)) } }
        for (i, w) in wads.enumerated() { for t in w.teile { let n = t.0.lowercased(); for s in [n, n.hasPrefix("+") ? String(n.dropFirst()) : n, Q1Karte.sauber(n, "hl")] where waende[s] == nil { waende[s] = (i, t.0) } } }
    }
    /// Textur unter ihrem Namen (das + bewegter Texturen darf fehlen, in den Tabellen heißt es etwas anderes) oder unter dem ihres Shaders. In der Welt ist bei Namen mit { die letzte Farbe durchsichtig.
    func wand(_ n: String) -> Bild? {
        guard let (w, t) = waende[n.lowercased()], let b = try? wads[w].lies(t), b.count > 40 else { return nil }
        return try? Self.farbbild(b, 0, b.i32(16), b.i32(20), b.i32(24), palette: b.i32(24) + b.i32(16) * b.i32(20) * 85 / 64 + 2, leer: t.hasPrefix("{") ? 255 : -1)
    }
    func hat(_ n: String) -> Bool { waende[n] != nil }
    /// Bild oder Schrift aus einer der WAD-Dateien
    func roh(_ n: String) throws -> Bytes { guard let (w, t) = waende[n] else { throw ImportFehler(text: "Half-Life: \(n) is missing.") }; return try wads[w].lies(t) }

    static func farbbild(_ b: Bytes, _ o: Int, _ w: Int, _ h: Int, _ px: Int, palette p: Int, leer: Int = -1) throws -> Bild {
        guard w > 0, h > 0, w <= 1024, h <= 1024, px >= 0, o + px + w * h <= b.count, p >= 0, p + 768 <= b.count else { throw ImportFehler(text: "Half-Life: a picture is damaged.") }
        let farben = (0..<256).map { $0 == leer ? -1 : Unreal.farbe(Int(b[p + 3*$0]), Int(b[p + 3*$0 + 1]), Int(b[p + 3*$0 + 2])) }
        var z = Bild(w, h); for i in 0..<w * h { z.px[i] = farben[Int(b[o + px + i])] }; return z
    }
    /// Schirmfüllendes Bild: Maße, Punkte, Palette
    func schirm(_ n: String) throws -> Bild { let b = try roh(n), w = b.i32(0), h = b.i32(4); return try Self.farbbild(b, 0, w, h, 8, palette: 10 + w * h) }
    /// Abdruck an der Wand: Die Bildpunkte sind Deckkraft, die Farbe steht am Ende der Palette.
    func abdruck(_ n: String) throws -> Bild {
        let b = try roh(n), w = b.i32(16), h = b.i32(20), p = b.i32(24) + w * h * 85 / 64 + 2 + 765; guard w > 0, h > 0, p + 3 <= b.count else { throw ImportFehler(text: "Half-Life: \(n) is damaged.") }
        var z = Bild(w, h); z.px = z.px.map { _ in Unreal.farbe(Int(b[p]), Int(b[p + 1]), Int(b[p + 2])) }; z.deck = try b.teil(b.i32(24), w * h); return z
    }
    /// Alle Bilder eines Sprites. `leer`: Bei Art 3 ist die letzte Farbe durchsichtig, alle anderen liegen auf Schwarz und leuchten.
    func sprite(_ n: String) throws -> [Bild] {
        let b = try paks.lies("sprites/\(n).spr"); guard b.count > 810, b.name(0, 4) == "IDSP", b.i32(4) == 2 else { throw ImportFehler(text: "Half-Life: sprite \(n) is damaged.") }
        var o = 42 + 768, z: [Bild] = []
        for _ in 0..<b.i32(28) { guard o + 20 <= b.count, b.i32(o) == 0 else { break }; let w = b.i32(o + 12), h = b.i32(o + 16); var q = try Self.farbbild(b, o + 20, w, h, 0, palette: 42, leer: b.i32(12) == 3 ? 255 : -1); q.links = -b.i32(o + 4); q.oben = b.i32(o + 8); z.append(q); o += 20 + w * h }
        return z
    }
    func klang(_ n: String) throws -> ([Float], Int) { try leseWav(paks.lies("sound/\(n).wav")) }

    /// Eine Map mit ihrem Himmel
    func karte(_ id: String) throws -> Q1Karte { try Q1Karte(paks.lies("maps/\(id).bsp"), halb: true) }
}

extension Q1Karte {
    enum Bauteil { case fest, durchlaessig, unsichtbar, leiter, wasser }
    private static func zahlen(_ s: String?) -> V3? { let p = (s ?? "").split(separator: " ").compactMap { Float($0) }; return p.count == 3 ? V3(p[0], p[1], p[2]) : nil }
    private static func nummer(_ e: [String: String]) -> Int? { guard let m = e["model"], m.hasPrefix("*") else { return nil }; return Int(m.dropFirst()) }
    /// Was Knöpfe und Auslöser direkt schalten. Was nur eine Ablaufsteuerung schaltet (der Luftschlag in Crossfire, die Flutung in Undertow), bleibt stehen.
    private static func geschaltet(_ alle: [[String: String]]) -> Set<String> { Set(alle.filter { ["func_button", "trigger_multiple", "trigger_once"].contains($0["classname"]) }.compactMap { $0["target"] }) }
    /// Eine waagerechte Platte, die auf Knopfdruck nach oben fährt, ist ein Aufzug: Er wird einer aus Quake 3, den kennen auch die Bots.
    private static func hub(_ k: Q1Karte, _ e: [String: String], _ an: Set<String>) -> Float? {
        guard e["classname"] == "func_door", e["angle"] == "-1", let n = e["targetname"], an.contains(n), let (a, b) = nummer(e).flatMap(k.grenzen), min(b.x - a.x, b.y - a.y) >= 64 else { return nil }
        let h = b.z - a.z - (Float(e["lip"] ?? "") ?? 0); return h > 32 ? h : nil
    }
    /// Rolle und Verschiebung jedes Bauteils
    static func bauteile(_ k: Q1Karte) -> [Int: (art: Bauteil, weg: V3)] {
        let alle = k.eintraege(), an = geschaltet(alle); var z: [Int: (art: Bauteil, weg: V3)] = [:]
        for e in alle {
            guard let m = nummer(e), let c = e["classname"] else { continue }; let s = Int(e["spawnflags"] ?? "") ?? 0
            let art: Bauteil = c == "func_ladder" ? .leiter : c == "func_water" ? .wasser : c == "func_illusionary" || c == "func_conveyor" && s & 2 != 0 ? .durchlaessig : c.hasPrefix("trigger_") || c == "func_tankcontrols" ? .unsichtbar : .fest
            var weg = V3(); if let h = hub(k, e, an) { weg.z = h }   // Quake 3 nennt die obere Lage
            if c == "func_train", let ziel = alle.first(where: { $0["classname"] == "path_corner" && $0["targetname"] == e["target"] }), let p = zahlen(ziel["origin"]), let (a, b) = k.grenzen(m) { weg = p - (a + b) / 2 }   // wartet am ersten Punkt
            // Bit 1: beginnt offen, die Datei zeigt die geschlossene Lage. Was im Spiel nichts mehr schaltet, bleibt so stehen, sonst wäre etwa der Bunker in Crossfire für immer zu.
            if c == "func_door", s & 1 != 0, let n = e["targetname"], !an.contains(n), let (a, b) = k.grenzen(m) {
                let w = Float(e["angle"] ?? "") ?? 0, r = w == -1 ? V3(0, 0, 1) : w == -2 ? V3(0, 0, -1) : V3(cos(w * .pi / 180), sin(w * .pi / 180), 0); weg = r * (simd_dot(simd_abs(r), b - a) - (Float(e["lip"] ?? "") ?? 0))
            }
            z[m] = (art, weg)
        }
        return z
    }
    /// Quake und Hexen II: Durch ein func_illusionary geht man hindurch, in RAVDM1 verdeckt eines den Teleporter.
    static func schein(_ k: Q1Karte) -> [Int: (art: Bauteil, weg: V3)] {
        Dictionary(k.eintraege().filter { $0["classname"] == "func_illusionary" }.compactMap { e in nummer(e).map { ($0, (art: Bauteil.durchlaessig, weg: V3())) } }) { a, _ in a }
    }
    static func halbeObjekte(_ k: Q1Karte, _ teile: [Int: (art: Bauteil, weg: V3)]) -> String {
        let ware: [String: (String, Int?)] = ["weapon_9mmar": ("weapon_machinegun", nil), "weapon_mp5": ("weapon_machinegun", nil), "weapon_357": ("weapon_machinegun", nil), "weapon_python": ("weapon_machinegun", nil), "weapon_shotgun": ("weapon_shotgun", nil), "weapon_crossbow": ("weapon_railgun", nil), "weapon_rpg": ("weapon_rocketlauncher", nil),
            "weapon_gauss": ("weapon_bfg", nil), "weapon_egon": ("weapon_lightning", nil), "weapon_hornetgun": ("weapon_plasmagun", nil), "weapon_handgrenade": ("weapon_grenadelauncher", nil), "weapon_satchel": ("weapon_grenadelauncher", nil), "weapon_tripmine": ("ammo_grenades", nil), "weapon_snark": ("ammo_grenades", nil),
            "ammo_9mmclip": ("ammo_bullets", nil), "ammo_glockclip": ("ammo_bullets", nil), "ammo_9mmar": ("ammo_bullets", nil), "ammo_mp5clip": ("ammo_bullets", nil), "ammo_9mmbox": ("ammo_bullets", 100), "ammo_357": ("ammo_bullets", nil), "ammo_buckshot": ("ammo_shells", nil), "ammo_crossbow": ("ammo_slugs", nil), "ammo_rpgclip": ("ammo_rockets", nil),
            "ammo_gaussclip": ("ammo_bfg", nil), "ammo_egonclip": ("ammo_lightning", nil), "ammo_argrenades": ("ammo_grenades", nil), "ammo_mp5grenades": ("ammo_grenades", nil), "item_healthkit": ("item_health", nil), "item_battery": ("item_armor_shard", 15), "item_longjump": ("item_armor_combat", nil)]
        let alle = k.eintraege(), an = geschaltet(alle), tueren = Set(alle.filter { ["func_door", "func_plat"].contains($0["classname"]) }.compactMap { $0["targetname"] }).intersection(an), aufzuege = Set(alle.filter { hub(k, $0, an) != nil }.compactMap { $0["targetname"] }); var aus = ""
        func text(_ p: V3) -> String { "\(p.x) \(p.y) \(p.z)" }
        for e in alle {
            let c = (e["classname"] ?? "").lowercased(); var z: [(String, String)] = []
            func mit(_ n: String, _ felder: [String]) { z = [("classname", n)] + felder.compactMap { f in e[f].map { (f, $0) } } }
            switch c {
            case "worldspawn": mit(c, []); z.append(("message", e["message"] ?? ""))
            case "info_player_deathmatch": mit(c, ["origin"]); z.append(("angle", e["angle"] ?? "\(Int(zahlen(e["angles"])?.y ?? 0))"))
            case "info_intermission": mit("info_player_intermission", ["origin"]); z.append(("angles", e["angles"] ?? "0 \(e["angle"] ?? "0") 0"))
            case "info_teleport_destination": mit("misc_teleporter_dest", ["origin", "targetname", "angle"])
            case "trigger_teleport": mit(c, ["model", "target"])
            case "trigger_multiple", "trigger_once": guard let t = e["target"], tueren.contains(t), !aufzuege.contains(t) else { continue }; mit("trigger_multiple", ["model", "target"]); z.append(("wait", "2"))
            case "func_button":
                if let t = e["target"], tueren.contains(t), !aufzuege.contains(t) { mit(c, ["model", "angle", "target", "wait"]); z.append(("lip", "1000")) } else { mit("func_static", ["model"]) }   // der Knopf selbst bleibt stehen
            case "func_plat": mit(c, ["model", "height", "speed"])
            case "func_door":
                if let h = hub(k, e, an) { mit("func_plat", ["model", "speed"]); z.append(("height", "\(h)")); break }
                let n = e["targetname"]; if let n, !an.contains(n) { mit("func_static", ["model"]); break }
                mit(c, ["model", "angle", "lip", "targetname"]); z += [("speed", "\(max(100, Float(e["speed"] ?? "") ?? 100))"), ("wait", "\(max(2, Float(e["wait"] ?? "") ?? 3))"), ("dmg", "2")]; if (Int(e["spawnflags"] ?? "") ?? 0) & 1 != 0 { z.append(("spawnflags", "1")) }
            case "func_rotating": mit(c, ["model", "origin", "speed"]); z.append(("dmg", "0"))
            case "func_healthcharger", "func_recharge":   // Wandspender: Davor liegt, was sie gaben
                mit("func_static", ["model"]); guard let m = nummer(e), let (a, b) = k.grenzen(m) else { break }; let g = b - a, i = g.x < g.y ? 0 : 1; var ort: V3?
                for s: Float in [1, -1] { var p = (a + b) / 2; p[i] += s * (g[i] / 2 + 32); p.z = a.z; if ort == nil, !k.fest(p), !k.fest(p + V3(0, 0, 15)) { ort = p } }
                if let ort { aus += Q3Bau.eintrag([("classname", c == "func_recharge" ? "item_armor_body" : "item_health_large"), ("origin", text(ort)), ("wait", "60")]) }
            default:
                if let (n, menge) = ware[c], let p = zahlen(e["origin"]) { z = [("classname", n), ("origin", text(p + V3(0, 0, 16))), ("angle", e["angle"] ?? "\(Int(zahlen(e["angles"])?.y ?? 0))")] + Fund.gun(12, c); if let menge { z.append(("count", "\(menge)")) } }
                else if c.hasPrefix("func_") || c == "momentary_rot_button", let m = nummer(e), teile[m]?.art != .unsichtbar { mit("func_static", ["model", "origin"]) } else { continue }
            }
            aus += Q3Bau.eintrag(z)
        }
        return aus
    }
    /// ambient_generic: Lautstärke 0 bis 10, Reichweite nach Merkmal. Was erst geschaltet wird oder nur einmal klingt, bleibt weg.
    func halbeLaute() -> [Laut] {
        eintraege().compactMap { e in
            let s = Int(e["spawnflags"] ?? "") ?? 0; guard e["classname"] == "ambient_generic", s & 48 == 0, let n = e["message"], !n.hasPrefix("!"), let p = Self.zahlen(e["origin"]) else { return nil }
            return Laut(name: n.replacingOccurrences(of: ".wav", with: ""), ort: p, laut: (Float(e["health"] ?? "") ?? 10) / 10 * 0.8, weite: s & 1 != 0 ? 4000 : s & 2 != 0 ? 400 : s & 4 != 0 ? 650 : 1000)
        }
    }
}

/// Modell mit Knochen (MDL 10). Jede Ecke hängt an genau einem Knochen.
struct Puppe {
    let b: Bytes, t: Bytes, name: String   // t: Bilder, manchmal in einer zweiten Datei
    private(set) var knochen: [(name: String, eltern: Int)] = []
    init(_ h: HalbesLeben, _ n: String) throws {
        name = n; b = try h.paks.lies("models/\(n).mdl"); guard b.count > 244, b.name(0, 4) == "IDST", b.i32(4) == 10 else { throw ImportFehler(text: "Half-Life: model \(n) is damaged.") }
        t = b.i32(180) == 0 ? try h.paks.lies("models/\(n)t.mdl") : b
        for i in 0..<max(0, min(128, b.i32(140))) { let o = b.i32(144) + 112 * i; knochen.append((b.name(o, 32), b.i32(o + 32))) }
        guard knochen.indices.allSatisfy({ knochen[$0].eltern < $0 }) else { throw ImportFehler(text: "Half-Life: model \(n) is damaged.") }
    }
    var folgen: Int { b.i32(164) }
    func laenge(_ s: Int) -> Int { max(1, b.i32(b.i32(168) + 176 * s + 56)) }
    func tempo(_ s: Int) -> Float { b.f32(b.i32(168) + 176 * s + 32) }

    /// Lage aller Knochen gegen ihre Eltern. Folgen mit mehreren Mischungen (Zielen nach oben und unten) stehen in der Mitte.
    func gelenke(_ s: Int, _ bild: Float) -> [Pose] {
        let o = b.i32(168) + 176 * s, mischungen = max(1, b.i32(o + 120)), anim = b.i32(o + 124), f = min(max(0, bild), Float(laenge(s) - 1)), i = Int(f), rest = f - Float(i)
        func wert(_ p: Int, _ bild: Int) -> Float {   // Läufe aus gültigen Werten, der letzte gilt weiter
            var q = p, k = bild; while true { let da = Int(b[q]), alle = Int(b[q + 1]); if alle == 0 { return 0 }; if k < alle { return Float(b.i16(q + 2 * (min(k, da - 1) + 1))) }; k -= alle; q += 2 * (da + 1); if q + 2 > b.count { return 0 } }
        }
        func lage(_ m: Int, _ k: Int, _ bild: Int) -> Pose {
            let kn = b.i32(144) + 112 * k, a = anim + 12 * (m * knochen.count + k); var v = [Float](repeating: 0, count: 6)
            for j in 0..<6 { let ofs = b.u16(a + 2*j); v[j] = b.f32(kn + 64 + 4*j) + (ofs == 0 ? 0 : wert(a + ofs, bild) * b.f32(kn + 88 + 4*j)) }
            let q = simd_quatf(angle: v[5], axis: V3(0, 0, 1)) * simd_quatf(angle: v[4], axis: V3(0, 1, 0)) * simd_quatf(angle: v[3], axis: V3(1, 0, 0)); return Pose(q: q, t: V3(v[0], v[1], v[2]))
        }
        func zwischen(_ x: Pose, _ y: Pose, _ a: Float) -> Pose { a == 0 ? x : Pose(q: simd_slerp(x.q, y.q, a), t: x.t + (y.t - x.t) * a) }
        return knochen.indices.map { k in
            func stand(_ m: Int) -> Pose { zwischen(lage(m, k, i), rest > 0 ? lage(m, k, min(i + 1, laenge(s) - 1)) : lage(m, k, i), rest) }
            return mischungen > 1 ? zwischen(stand(0), stand(mischungen - 1), 0.5) : stand(0)
        }
    }
    /// Im Raum des Modells. `fremd`: Lage gleichnamiger Knochen einer Figur, daran hängt eine Waffe.
    func raum(_ g: [Pose], fremd: [String: Pose] = [:]) -> [Pose] { var z: [Pose] = []; for (i, k) in knochen.enumerated() { z.append(fremd[k.name] ?? (k.eltern < 0 ? g[i] : z[k.eltern] * g[i])) }; return z }
    func benannt(_ p: [Pose]) -> [String: Pose] { Dictionary(zip(knochen.map(\.name), p), uniquingKeysWith: { a, _ in a }) }

    /// Flächen in allen Lagen, eine je Textur. `teil`: welche Fassung je Körperteil, sonst die erste. `nur`: nur dieses Körperteil
    func modell(_ lagen: [[Pose]], shader: (Int) -> String, teil: [Int: Int] = [:], nur: Int? = nil) throws -> Modell {
        func kaputt() -> ImportFehler { .init(text: "Half-Life: model \(name) is damaged.") }
        var fl: [Int: Modell.Flaeche] = [:], ecken: [Int: [SIMD3<Int>: Int]] = [:], quelle: [Int: [(Int, V3)]] = [:]
        for k in 0..<b.i32(204) where nur == nil || nur == k {
            let o = b.i32(208) + 76 * k, m = b.i32(o + 72) + 112 * max(0, min(b.i32(o + 64) - 1, teil[k] ?? 0)), punkte = b.i32(m + 88), wer = b.i32(m + 84)
            for j in 0..<b.i32(m + 72) {
                let q = b.i32(m + 76) + 20 * j, haut = b.i16(t.i32(200) + 2 * b.i32(q + 8), t), to = t.i32(184) + 80 * haut; guard haut >= 0, haut < t.i32(180) else { throw kaputt() }
                let tw = Float(max(1, t.i32(to + 68))), th = Float(max(1, t.i32(to + 72))); if fl[haut] == nil { fl[haut] = .init(shader: shader(haut)); ecken[haut] = [:]; quelle[haut] = [] }
                func ecke(_ p: Int) -> Int {
                    let v = b.u16(p), key = SIMD3(v, b.i16(p + 4), b.i16(p + 6)); if let e = ecken[haut]![key] { return e }
                    let n = quelle[haut]!.count; ecken[haut]![key] = n; quelle[haut]!.append((Int(b[wer + v]), V3(b.f32(punkte + 12*v), b.f32(punkte + 12*v + 4), b.f32(punkte + 12*v + 8)))); fl[haut]!.st.append((Float(key.y) / tw, Float(key.z) / th)); return n
                }
                var p = b.i32(q + 4); while p + 2 <= b.count {   // Streifen und Fächer hintereinander
                    let n = b.i16(p); p += 2; if n == 0 { break }; guard p + 8 * abs(n) <= b.count else { throw kaputt() }; let e = (0..<abs(n)).map { ecke(p + 8 * $0) }; p += 8 * abs(n)
                    for i in 0..<max(0, abs(n) - 2) { fl[haut]!.tri += n < 0 ? [e[0], e[i + 1], e[i + 2]] : i & 1 == 0 ? [e[i], e[i + 1], e[i + 2]] : [e[i + 1], e[i], e[i + 2]] }
                }
            }
        }
        return Modell(flaechen: fl.keys.sorted().map { h in var f = fl[h]!; f.bilder = lagen.map { l in quelle[h]!.map { l.indices.contains($0.0) ? l[$0.0].act($0.1) : $0.1 } }; return f })
    }
    var bilder: Int { t.i32(180) }
    /// Name, Merkmale (2: spiegelt, 32: leuchtet, 64: hat Löcher) und Bild einer Textur
    func bild(_ i: Int) throws -> (name: String, art: Int, bild: Bild) {
        var t = t; let farbe = t.i32(184) + 80 * i, pal = t.i32(farbe + 76) + t.i32(farbe + 68) * t.i32(farbe + 72)
        // Spieler färben ihre Figur in den Optionen um: Farbe 160 bis 191 oben, 192 bis 223 unten. Hier: orange Schutzanzug, blaue Wache, olivgrüner Soldat
        if t.name(farbe, 64).lowercased() == "dm_base.bmp", pal >= 0, pal + 768 <= t.count, let ton = [("gordon", 28, 28), ("barney", 205, 225), ("hgrunt", 72, 72)].first(where: { name.hasSuffix($0.0) }) {
            for k in 160..<224 { let c = (0..<3).map { Double(t[pal + 3*k + $0]) }, hoch = c.max()!, tief = c.min()!, h = Double(k < 192 ? ton.1 : ton.2) / 60
                for j in 0..<3 { let x = min(max(abs((h - Double(2 * j) + 9).truncatingRemainder(dividingBy: 6) - 3) , 0), 3); t[pal + 3*k + j] = UInt8(tief + (hoch - tief) * min(1, max(0, 2 - x))) } }
        }
        let o = t.i32(184) + 80 * i, w = t.i32(o + 68), h = t.i32(o + 72), art = t.i32(o + 64); return (t.name(o, 64).lowercased(), art, try HalbesLeben.farbbild(t, t.i32(o + 76), w, h, 0, palette: t.i32(o + 76) + w * h, leer: art & 64 != 0 ? 255 : -1))
    }
}
private extension Bytes { func i16(_ o: Int, _ t: Bytes) -> Int { t.i16(o) } }

extension Importer {
    /// Figuren, Waffen, Waren, Anzeige und Klänge. Die Dateien heißen wie bei UT2004, cg_era.c behandelt diese Ären weitgehend gleich.
    func halfLife(_ h: HalbesLeben) throws {
        func dazu(_ name: String, _ m: Modell) throws {
            guard !m.flaechen.isEmpty, m.anzahl > 0 else { throw ImportFehler(text: "Half-Life: model \(name) is empty.") }; try modell("hl", name, m, [])
        }
        func gross(_ m: inout Modell, _ f: Float, _ weg: V3 = V3()) { for i in m.flaechen.indices { m.flaechen[i].bilder = m.flaechen[i].bilder.map { $0.map { $0 * f + weg } } } }

        // Figuren: Der Oberkörper zielt, die Beine laufen dazu, wie im Original. Alle drei haben dieselben 77 Bewegungen in derselben Reihenfolge.
        let ruhe = 1, rennt = 3, sprung = 8, schwimmt = 10, zielt = 49, schiesst = 50
        var hand: [[[String: Pose]]] = [], masse: [(Float, V3)] = []
        for (nr, n) in ["gordon", "barney", "hgrunt"].enumerated() {
            let p = try Puppe(h, "player/\(n)/\(n)"), sh = try stoffe(p); guard p.folgen > 50 else { throw ImportFehler(text: "Half-Life: figure \(n) lacks movements.") }
            var beine = Set<Int>(); for (i, k) in p.knochen.enumerated() { if k.name == "Bip01" || k.name == "Bip01 Pelvis" || (k.eltern >= 0 && beine.contains(k.eltern) && k.name != "Bip01 Spine") { beine.insert(i) } }
            func lage(_ unten: Int, _ u: Float, _ oben: Int, _ o: Float, dreh: Float = 0) -> [Pose] { let a = p.gelenke(unten, u * Float(p.laenge(unten) - 1)), b = p.gelenke(oben, o * Float(p.laenge(oben) - 1)); let g = a.indices.map { beine.contains($0) ? a[$0] : b[$0] }, z = p.raum(g); if dreh == 0 { return z }
                let q = simd_quatf(angle: dreh, axis: V3(0, 0, 1)), m = V3(z[0].t.x, z[0].t.y, 0); return z.indices.map { beine.contains($0) ? Pose(q: q * z[$0].q, t: q.act(z[$0].t - m) + m) : z[$0] }
            }
            func reihe(_ s: Int, _ n: Int) -> [[Pose]] { (0..<n).map { p.raum(p.gelenke(s, Float($0) / Float(n - 1) * Float(p.laenge(s) - 1))) } }
            var lagen: [[Pose]] = []
            for i in 0..<7 { lagen.append(lage(ruhe, Float(i) / 7, zielt, Float(i) / 7)) }
            for i in 0..<6 { lagen.append(lage(rennt, Float(i) / 6, zielt, 0)) }
            for i in 0..<6 { lagen.append(lage(rennt, Float(i) / 6, schiesst, Float(i % 3) / 3)) }
            for i in 0..<3 { lagen.append(lage(ruhe, 0, schiesst, Float(i) / 3)) }
            lagen.append(lage(sprung, 0.35, zielt, 0)); lagen.append(lage(24 /* Bauchschuss */, 0.1, 24, 0.1))
            for i in 0..<6 { lagen.append(lage(rennt, 1 - Float(i + 1) / 6, zielt, 0)) }   // rückwärts laufen dieselben Schritte rückwärts
            for w in [Float.pi / 3, -.pi / 3] { for i in 0..<6 { lagen.append(lage(rennt, Float(i) / 6, zielt, 0, dreh: w)) } }   // seitwärts drehen sich nur die Beine
            for i in 0..<6 { lagen.append(p.raum(p.gelenke(schwimmt, Float(i) / 6 * Float(p.laenge(schwimmt) - 1)))) }
            lagen.append(lage(sprung, 0.7, zielt, 0))
            hand.append(lagen.prefix(Self.lebend).map(p.benannt)); lagen += reihe(18, 13) + reihe(20, 12) + reihe(22, 13)
            var m = try p.modell(lagen, shader: { sh[$0] }); let z = m.flaechen.flatMap { $0.bilder[0].map(\.z) }, f = 56.5 / (z.max()! - z.min()!), weg = V3(0, 0, -24 - z.min()! * f)
            gross(&m, f, weg); masse.append((f, weg)); try dazu("player" + (nr == 0 ? "" : "\(nr + 1)"), m)
            // Der Kopf allein fliegt beim Zerplatzen und steht in der Anzeige: alles, was am Kopfknochen hängt
            guard let ko = p.knochen.firstIndex(where: { $0.name == "Bip01 Head" }) else { throw ImportFehler(text: "Half-Life: figure \(n) lacks a head.") }
            let kopf = try p.modell([p.knochen.indices.map { Pose(t: $0 == ko || p.gehoertZu($0, ko) ? V3() : V3(9999, 0, 0)) }], shader: { sh[$0] })
            var allein = Modell(flaechen: kopf.flaechen.compactMap { f in var g = f; g.tri = []
                for t in stride(from: 0, to: f.tri.count, by: 3) where (0..<3).allSatisfy({ f.bilder[0][f.tri[t + $0]].x < 5000 }) { g.tri += f.tri[t..<t + 3] }
                if g.tri.isEmpty { return nil }; let da = Array(Set(g.tri)).sorted(), neu = Dictionary(uniqueKeysWithValues: da.enumerated().map { ($1, $0) }); g.tri = g.tri.map { neu[$0]! }; g.st = da.map { f.st[$0] }; let l = p.raum(p.gelenke(ruhe, 0))[ko]; g.bilder = [da.map { l.q.act(f.bilder[0][$0]) }]; return g })
            allein.zentriere(); gross(&allein, f, V3(0, 0, -5)); try dazu("head" + (nr == 0 ? "" : "\(nr + 1)"), allein)
        }

        /// Waffe in Ich-Ansicht: Schuss, ein Bild Ruhe, 5 Ziehen, 5 Wegstecken, alles 20 Bilder je Sekunde, dahinter die Ruhebewegung und das Nachladen (Folge, Bilder). Dieselben Zahlen stehen in cg_era.c (looks)
        func ich(_ ziel: String, _ n: String, _ schuss: Int, _ bilder: Int, ruhe: Int, zieh: Int, weg: Int, laden: [(Int, Int)]) throws {
            let p = try Puppe(h, n), sh = try stoffe(p); guard [schuss, ruhe, zieh, abs(weg)].allSatisfy({ $0 < p.folgen }) else { throw ImportFehler(text: "Half-Life: \(n) lacks movements.") }
            func reihe(_ s: Int, _ n: Int = 5) -> [[Pose]] { let folge = s < 0 ? Array((0..<n).reversed()) : Array(0..<n), s = abs(s); return folge.map { p.raum(p.gelenke(s, Float($0) / Float(n - 1) * Float(p.laenge(s) - 1))) } }
            let lagen = (0..<bilder).map { p.raum(p.gelenke(schuss, Float($0) / 20 * p.tempo(schuss))) } + [p.raum(p.gelenke(ruhe, 0))] + reihe(zieh) + reihe(weg) + reihe(ruhe, Self.spiel + 1).dropLast() + laden.flatMap { reihe($0.0, $0.1) }
            try dazu(ziel, p.modell(lagen, shader: { sh[$0] }))
        }
        let laden = ["enforcer": [(5, 20)], "mini": [(3, 20)], "flak": [(5, 3), (3, 4), (3, 4), (3, 4), (4, 5)], "sniper": [(7, 20)], "eight": [(2, 20)], "shock": [(3, 20)]]   // die Schrotflinte schiebt ihre Patronen einzeln nach
        for (z, n, s, f, zieh, weg) in [("hammer", "crowbar", 3, 8, 1, 2), ("enforcer", "9mmhandgun", 3, 10, 7, 8), ("mini", "9mmar", 5, 8, 4, 4), ("flak", "shotgun", 1, 18, 6, 7), ("sniper", "crossbow", 4, 18, 8, 10), ("eight", "rpg", 3, 16, 5, 4), ("sun", "egon", 7, 10, 9, 10), ("pulse", "hgun", 5, 8, 4, 3), ("war", "gauss", 5, 18, 8, 7), ("bio", "grenade", 4, 16, 7, 6), ("shock", "357", 2, 16, 5, 4),
                                         ("four", "satchel", 3, 10, 2, -2), ("five", "tripmine", 3, 7, 6, 5), ("ripper", "squeak", 5, 11, 4, 3)] {
            try ich("v_" + z, "v_" + n, s, f, ruhe: z == "mini" ? 1 : 0, zieh: zieh, weg: weg, laden: laden[z] ?? [])
            let p = try Puppe(h, "p_" + n), sh = try stoffe(p), g = p.gelenke(0, 0)
            for i in 0..<3 { var m = try p.modell(hand[i].map { p.raum(g, fremd: $0) }, shader: { sh[$0] }); gross(&m, masse[i].0, masse[i].1); try dazu("w\(i == 0 ? "" : "\(i + 1)")_" + z, m) }
        }

        try ich("v_radio", "v_satchel_radio", 3, 10, ruhe: 0, zieh: 2, weg: 4, laden: [])   // der Zünder, solange ein Satchel draußen liegt
        /// Ein Ding, das einfach daliegt oder fliegt
        func ding(_ name: String, _ datei: String, _ g: Float = 1, liegt: Bool = true, teil: [Int: Int] = [:], folge: Int = 0) throws {
            let p = try Puppe(h, datei), sh = try stoffe(p); var m = try p.modell([p.raum(p.gelenke(folge, 0))], shader: { sh[$0] }, teil: teil); if liegt { m.zentriere() }; gross(&m, g); try dazu(name, m)
        }
        for (z, n) in [("enforcer", "9mmhandgun"), ("mini", "9mmar"), ("flak", "shotgun"), ("sniper", "crossbow"), ("eight", "rpg"), ("sun", "egon"), ("pulse", "hgun"), ("war", "gauss"), ("bio", "grenade"), ("shock", "357"), ("four", "satchel"), ("ripper", "sqknest")] { try ding("g_" + z, "w_" + n) }
        try ding("g_five", "v_tripmine", teil: [0: 1, 1: 1], folge: 8); try ding("mine", "v_tripmine", teil: [0: 1, 1: 1], folge: 7); try ding("satchel", "w_satchel"); try ding("snark", "w_squeak", liegt: false)
        for (z, n, g) in [("vial", "w_antidote", 1), ("medbox", "w_medkit", 1), ("medbox_l", "w_medkit", 1.2), ("keg", "w_adrenaline", 1.6), ("shard", "w_battery", 1), ("thigh", "w_battery", 1.1), ("armor", "w_suit", 0.7), ("udamage", "w_longjump", 0.9), ("a_mini", "w_9mmarclip", 1), ("a_flak", "w_shotbox", 1), ("a_pulse", "w_chainammo", 1), ("a_rocket", "w_rpgammo", 1), ("a_bio", "w_argrenade", 1), ("a_sniper", "w_crossbow_clip", 1), ("a_shock", "w_357ammobox", 1), ("a_war", "w_gaussammo", 1)] as [(String, String, Float)] { try ding(z, n, g) }
        for (z, n, g) in [("rocket", "rpgrocket", 1), ("gel", "w_grenade", 1), ("gel2", "grenade", 0.7), ("chunk", "crossbow_bolt", 1), ("star", "hornet", 1.4), ("shell", "shell", 0.7), ("shell2", "shotgunshell", 0.8)] as [(String, String, Float)] { try ding(z, n, g, liegt: false) }
        for (i, t) in [0, 2, 4, 5].enumerated() { try ding("gib\(i + 1)", "hgibs", 0.8, teil: [0: t]) }

        // Bilder: Alle leuchten, Schwarz ist durchsichtig
        func reihe(_ n: String, _ q: String, _ anzahl: Int, _ g: Float) throws { let s = try h.sprite(q); guard !s.isEmpty else { throw ImportFehler(text: "Half-Life: sprite \(q) is empty.") }; for i in 0..<anzahl { var b = s[min(s.count - 1, i * s.count / anzahl)]; b.links = b.w / 2; b.oben = b.h / 2; try bild("hl", "\(n)\(i)", b, welt: true, mass: (g, g)) } }
        try reihe("boom", "zerogxplode", 12, 1.6); try reihe("gross", "fexplo", 12, 2.6); try reihe("blitz", "muzzleflash1", 3, 0.5); try reihe("funke", "xspark1", 1, 0.5); try reihe("glut", "hotglow", 1, 0.5); try reihe("punkt", "laserdot", 1, 0.5); try reihe("wolke", "steam1", 12, 0.6); try reihe("tele", "exit1", 12, 0.8)
        if let q = try h.sprite("xbeam1").first { var b = Bild(q.h, q.w); for y in 0..<q.h { for x in 0..<q.w { b.px[x * b.w + y] = q.px[y * q.w + x] } }; try bild("hl", "strahl0", b, welt: true) }   // liegt im Original hochkant, unsere Strahlen laufen längs
        // Blut ist im Original eine Maske, die Farbe gibt das Spiel dazu
        for (n, q, k) in [("blut", "blood", 5), ("spritz", "bloodspray", 5)] { let s = try h.sprite(q); for i in 0..<k { var b = s[min(s.count - 1, i * s.count / k)]; b.deck = b.px.map { $0 < 0 ? 0 : UInt8(min(255, (Int($0) >> 5 & 31) * 9)) }; b.px = b.px.map { _ in Unreal.farbe(110, 8, 4) }; b.links = b.w / 2; b.oben = b.h / 2; try bild("hl", "\(n)\(i + 1)", b, welt: true, mass: (0.5, 0.5)) } }
        func aus(_ n: String, _ blatt: String, _ x: Int, _ y: Int, _ w: Int, _ hoch: Int) throws { guard let b = try h.sprite(blatt).first else { return }; try bild("hl", n, Self.ausschnitt(b, x, y, w, hoch), welt: false) }
        for i in 0..<10 { try aus("t\(48 + i)", "640hud7", 24 * i, 0, 20, 24) }
        for (n, b, x, y, w, k) in [("health", "640hud7", 80, 24, 32, 32), ("suit", "640hud7", 0, 24, 40, 40), ("suitleer", "640hud7", 40, 24, 40, 40), ("strich", "640hud7", 240, 0, 2, 40), ("battery", "640hud2", 176, 0, 44, 44), ("kit", "640hud2", 176, 48, 44, 44),
                                   ("m_mini", "640hud7", 0, 72, 24, 24), ("m_flak", "640hud7", 72, 72, 24, 24), ("m_sniper", "640hud7", 96, 72, 24, 24), ("m_eight", "640hud7", 120, 72, 24, 24), ("m_war", "640hud7", 0, 96, 24, 24), ("m_pulse", "640hud7", 24, 96, 24, 24), ("m_bio", "640hud7", 48, 96, 24, 24), ("m_shock", "640hud7", 24, 72, 24, 24), ("m_four", "640hud7", 72, 96, 24, 24), ("m_ripper", "640hud7", 96, 96, 24, 24), ("m_five", "640hud7", 120, 96, 24, 24),
                                   ("i_hammer", "640hud1", 0, 0, 170, 45), ("i_enforcer", "640hud1", 0, 45, 170, 45), ("i_shock", "640hud1", 0, 90, 170, 45), ("i_mini", "640hud1", 0, 135, 170, 45), ("i_flak", "640hud1", 0, 180, 170, 45), ("i_sniper", "640hud2", 0, 0, 170, 45), ("i_eight", "640hud2", 0, 45, 170, 45), ("i_war", "640hud2", 0, 90, 170, 45), ("i_sun", "640hud2", 0, 135, 170, 45), ("i_pulse", "640hud2", 0, 180, 170, 45), ("i_bio", "640hud3", 0, 0, 170, 45), ("i_four", "640hud3", 0, 45, 170, 45), ("i_five", "640hud3", 0, 90, 170, 45), ("i_ripper", "640hud3", 0, 135, 170, 45),
                                   ("c_enforcer", "crosshairs", 24, 0, 24, 24), ("c_shock", "crosshairs", 48, 0, 24, 24), ("c_sniper", "crosshairs", 72, 0, 24, 24), ("c_flak", "crosshairs", 48, 24, 24, 24), ("c_pulse", "crosshairs", 72, 24, 24, 24), ("c_mini", "crosshairs", 0, 48, 24, 24), ("c_eight", "crosshairs", 24, 48, 24, 24), ("c_war", "crosshairs", 48, 48, 24, 24), ("c_sun", "crosshairs", 72, 48, 24, 24)] as [(String, String, Int, Int, Int, Int)] { try aus(n, b, x, y, w, k) }
        for (i, n) in ["hammer", "enforcer", "shock", "mini", "flak", "sniper", "eight", "war", "sun", "pulse", "bio"].enumerated() { try aus("d_" + n, "640hud1", 192, 16 * i, ["enforcer", "shock", "war", "sun", "bio"].contains(n) ? 32 : 48, 16) }   // dieselbe Reihenfolge wie im Original
        for (i, n) in ["gordon", "barney", "hgrunt"].enumerated() {   // Brustbild aus dem Menü
            let b = try h.paks.lies("models/player/\(n)/\(n).bmp"); guard let q = Self.bmp(b) else { continue }; try bild("hl", "face" + (i == 0 ? "" : "\(i + 1)"), Self.ausschnitt(q, 52, 6, 56, 56), welt: false)
        }
        // Schrift: weiße Zeichen in einer Tafel, davor je Zeichen Ort und Breite
        for (n, kurz) in [("font1", "f"), ("creditsfont", "g")] {
            let b = try h.roh(n), hoch = b.i32(4), z = b.i32(12), pal = 16 + 1024 + 256 * hoch + 2; guard b.count >= pal + 768, z > 0 else { throw ImportFehler(text: "Half-Life: a font is damaged.") }
            for c in 33..<127 {
                let o = b.u16(16 + 4*c), w = b.i16(18 + 4*c); guard w > 0, w < 64 else { continue }; var q = Bild(w, z); q.deck = Bytes(repeating: 0, count: w * z)
                for y in 0..<z { for x in 0..<w { let p = 1040 + o + 256 * y + x, i = p < pal - 2 ? Int(b[p]) : 255, hell = Int(b[pal + 3 * i]); q.px[y * w + x] = Unreal.farbe(hell, hell, hell); q.deck[y * w + x] = n == "font1" ? i == 255 ? 0 : 255 : UInt8(hell) } }; try bild("hl", "\(kurz)\(c)", q, welt: false)
            }
        }
        for (n, q) in [("bullet", "{shot1"), ("burn", "{scorch1"), ("blood", "{blood1"), ("gauss", "{gaussshot1")] { try marke("hl", n, h.abdruck(q)) }

        for s in ["desert", "night"] { for k in ["rt", "lf", "bk", "ft", "up", "dn"] { let t = try Wolf.tga(h.paks.lies("gfx/env/\(s)\(k).tga")); var b = Bild(t.w, t.h); for i in b.px.indices { b.px[i] = Unreal.farbe(Int(t.px[4*i]), Int(t.px[4*i + 1]), Int(t.px[4*i + 2])) }; try schreib("gen/env/hl\(s)_\(k).tga", b.tga(Unreal.palette, mal: 1).0) } }

        for (n, q) in [("hammer", "weapons/cbar_miss1"), ("enforcer", "weapons/pl_gun3"), ("mini", "weapons/hks1"), ("mini2", "weapons/hks2"), ("minialt", "weapons/glauncher"), ("flak", "weapons/sbarrel1"), ("flakalt", "weapons/dbarrel1"), ("sniper", "weapons/xbow_fire1"), ("eight", "weapons/rocketfire1"), ("sun", "weapons/egon_windup2"), ("pulse", "agrunt/ag_fire1"), ("war", "weapons/gauss2"), ("spin", "ambience/pulsemachine"), ("bio", "weapons/grenade_hit1"), ("shock", "weapons/357_shot1"), ("four", "weapons/g_bounce1"), ("five", "weapons/mine_deploy"), ("ripper", "squeek/sqk_hunt1")] { try klang("hl", n, h.klang(q), schuss: true) }
        var laute: [(String, String)] = [("boom", "weapons/explode3"), ("boom2", "weapons/explode4"), ("boom3", "weapons/explode5"), ("gelhit", "weapons/explode4"), ("nuke", "weapons/mortarhit"), ("rocketfly", "weapons/rocket1"), ("sunrun", "weapons/egon_run3"), ("sundown", "weapons/egon_off1"), ("bounce", "weapons/grenade_hit2"), ("fist", "weapons/cbar_hitbod1"), ("fistwall", "weapons/cbar_hit1"), ("fistwall2", "weapons/cbar_hit2"), ("bolthit", "weapons/xbow_hit1"), ("boltbody", "weapons/xbow_hitbod1"), ("fly", "hornet/ag_buzz1"), ("sting", "hornet/ag_hornethit1"), ("cock", "weapons/scock1"), ("charge", "weapons/mine_charge"), ("trip", "weapons/mine_activate"), ("snark", "squeek/sqk_hunt2"), ("snarkbite", "squeek/sqk_deploy1"), ("snarkdie", "squeek/sqk_blast1"),
                       ("tele", "debris/beamstart7"), ("w_pkup", "items/gunpickup2"), ("am_pkup", "items/9mmclip1"), ("ar_pkup", "items/battery"), ("health", "items/smallmedkit1"), ("bighealth", "items/medshot4"), ("amp", "items/suitchargeok1"), ("gib", "common/bodysplat"), ("gasp", "player/breathe1"), ("land", "player/pl_fallpain3")]
        laute += [("door", "doors/doormove2"), ("doorend", "doors/doorstop1"), ("lift", "plats/elevmove1"), ("liftend", "plats/platstop1"), ("button", "buttons/button3"), ("pad", "ambience/steamburst1"), ("quad", "items/suitcharge1"), ("respawn", "items/suitchargeok1"), ("splash", "player/pl_wade1"), ("waterin", "player/pl_wade2"), ("waterout", "player/pl_wade3"), ("ampout", "items/suitchargeno1"), ("change", "common/wpn_select"), ("shell", "player/pl_shell1"), ("shell2", "weapons/sshell1"), ("jump", "player/pl_jump1")]
        for (i, s) in [(2, 5), (4, 6), (5, 7), (6, 7)].enumerated() { laute += [("pain\(i + 1)", "player/pl_pain\(s.0)"), ("death\(i + 1)", "player/pl_pain\(s.1)"), ("ric\(i + 1)", "weapons/ric\(i + 1)"), ("step\(i + 1)", "player/pl_step\(i + 1)"), ("metal\(i + 1)", "player/pl_metal\(i + 1)")] }
        for (n, q) in laute { try beiwerk("hl", n, h.klang(q)) }
    }
    /// Shader aller Bilder eines Modells. Spiegelnde Teile zeigen ihr Bild als Umgebung.
    func stoffe(_ p: Puppe) throws -> [String] {
        try (0..<p.bilder).map { i in
            let (n, art, b) = try p.bild(i), sh = "gen/hl/m/" + String("\(p.name.split(separator: "/").last!)_\(i)_\(n.split(separator: ".").first ?? "")".map { $0.isLetter || $0.isNumber || $0 == "_" ? $0 : "-" }).prefix(40)
            if erledigt[sh] == nil {
                erledigt[sh] = sh; try schreib(sh + ".tga", b.tga(Unreal.palette, mal: 1).0)
                shader += "\(sh)\n{\n cull disable\n {\n  map \(sh).tga\n\(art & 2 != 0 ? "  tcGen environment\n" : "")\(art & 64 != 0 ? "  alphaFunc GE128\n  depthWrite\n" : "")  \(art & 32 != 0 ? "blendFunc add\n  rgbGen identity" : "rgbGen lightingDiffuse")\n }\n}\n"
            }
            return sh
        }
    }
    /// Unkomprimierte BMP-Datei mit 8 oder 24 Bit
    static func bmp(_ b: Bytes) -> Bild? {
        guard b.count > 54, b.name(0, 2) == "BM", b.i32(30) == 0, [8, 24].contains(b.u16(28)) else { return nil }; let w = b.i32(18), h = b.i32(22), o = b.i32(10), je = b.u16(28) / 8, zeile = (w * je + 3) & ~3, pal = 14 + b.i32(14)
        guard w > 0, h > 0, w <= 1024, h <= 1024, o >= 0, o + zeile * h <= b.count, je == 3 || pal + 1024 <= b.count else { return nil }
        var z = Bild(w, h); for y in 0..<h { for x in 0..<w { let q = o + (h - 1 - y) * zeile + x * je, p = je == 3 ? q : pal + 4 * Int(b[q]); z.px[y * w + x] = Unreal.farbe(Int(b[p + 2]), Int(b[p + 1]), Int(b[p])) } }; return z
    }
}
extension Puppe { func gehoertZu(_ i: Int, _ k: Int) -> Bool { var j = i; while j >= 0 { if j == k { return true }; j = knochen[j].eltern }; return false } }
