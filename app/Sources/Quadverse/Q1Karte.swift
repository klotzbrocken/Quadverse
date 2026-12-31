import Foundation
#if canImport(simd)
import simd
#endif

/// Rechnet eine Map aus Quake 1, Hexen II (BSP 29) oder Half-Life (BSP 30) um. Sie enthält keine Brushes: Jedes feste Blatt des Raumbaums ist ein konvexer Körper und wird einer.
struct Q1Karte {
    let d: Bytes
    private var t: [(Int, Int)] = []
    let hexen: Bool, halb: Bool; private let mehr: Int, groessen: [Int: Int]   // In Hexen II hat jedes Teil vier Raumbäume mehr, `mehr` Bytes

    init(_ d: Bytes, hexen: Bool = false, halb: Bool = false) throws {
        self.d = d; self.hexen = hexen; self.halb = halb; mehr = hexen ? 16 : 0; groessen = [1: 20, 3: 12, 5: 24, 6: 40, 7: 20, 10: 28, 11: 2, 12: 4, 13: 4, 14: 64 + (hexen ? 16 : 0)]
        guard d.count > 124, d.i32(0) == (halb ? 30 : 29) else { throw ImportFehler(text: "This is not a \(halb ? "Half-Life" : "Quake 1") map.") }
        t = (0..<15).map { (d.i32(4 + 8*$0), d.i32(8 + 8*$0)) }
        guard t.allSatisfy({ $0.0 >= 0 && $0.1 >= 0 && $0.0 + $0.1 <= d.count }) else { throw ImportFehler(text: "The Quake 1 map is damaged.") }
    }
    private func n(_ l: Int) -> Int { t[l].1 / groessen[l]! }
    private func o(_ l: Int, _ i: Int) throws -> Int { guard i >= 0, i < n(l) else { throw ImportFehler(text: "The Quake 1 map is damaged.") }; return t[l].0 + groessen[l]! * i }
    private func v(_ p: Int) -> V3 { V3(d.f32(p), d.f32(p + 4), d.f32(p + 8)) }
    private func ebene(_ i: Int) throws -> Ebene { let p = try o(1, i); return Ebene(n: D3(v(p)), d: Double(d.f32(p + 12))) }
    static func sauber(_ s: String, _ e: String = "q1") -> String { "textures/\(e)/" + String(s.lowercased().map { $0.isLetter || $0.isNumber || $0 == "_" ? $0 : "-" }) }
    /// Wie bei Quake 2: Schatten angehoben, Licht einfarbig. Ganz schwarz bleibt nichts, sonst verschwänden Gegner.
    private func hell(_ b: Int) -> V3 { let m = Float(b) / 255; return V3(repeating: max(10, powf(m, 0.7) * 190)) }

    func alsQ3() throws -> Bytes {
        var z = Q3Bau()
        // Texturen
        let tO = t[2].0, texturen: [(String, Int, Int)] = (0..<max(0, d.i32(tO))).map { i in let p = d.i32(tO + 4 + 4*i); return p < 0 ? ("", 64, 64) : (d.name(tO + p, 16).lowercased(), max(1, d.i32(tO + p + 16)), max(1, d.i32(tO + p + 20))) }

        // Flächen, Modell für Modell hintereinander
        let bauteile = halb ? Self.bauteile(self) : Self.schein(self), himmelsname = "textures/hl/himmel_" + (eintraege().first?["skyname"] ?? "desert").lowercased()
        var neu = [Int](repeating: -1, count: n(7)), bereich: [Range<Int>] = []
        for m in 0..<n(14) {
            let p = try o(14, m), weg = bauteile[m]?.weg ?? V3(), erste = d.i32(p + 56 + mehr), anz = d.i32(p + 60 + mehr), start = z.flaechen.count
            for i in erste..<(erste + max(0, anz)) {
                let f = try o(7, i), vz: Float = d.i16(f + 2) != 0 ? -1 : 1, ti = try o(6, d.i16(f + 10)), e = try ebene(d.u16(f))
                let nr = d.i32(ti + 32); guard texturen.indices.contains(nr) else { continue }
                let (name, tw, th) = texturen[nr]; if bauteile[m]?.art == .unsichtbar || bauteile[m]?.art == .leiter || (halb && ["aaatrigger", "origin", "null", "hint", "skip"].contains(name)) || name.isEmpty || name == "trigger" || name == "clip" || (hexen && name == "rtex114") { continue }  // rtex114: das Bild der Auslöser in Hexen II
                let punkte = try (0..<d.i16(f + 8)).map { k -> V3 in let s = d.i32(try o(13, d.i32(f + 4) + k)); return v(try o(3, d.u16(try o(12, abs(s)) + (s < 0 ? 2 : 0)))) }
                guard punkte.count >= 3 else { continue }
                let st = punkte.map { q in SIMD2<Float>(simd_dot(v(ti), q) + d.f32(ti + 12), simd_dot(v(ti + 16), q) + d.f32(ti + 28)) }
                let himmel = name.hasPrefix("sky"), nass = name.hasPrefix(halb ? "!" : "*") || bauteile[m]?.art == .wasser; var g = Q3Bau.Flaeche(shader: halb && himmel ? himmelsname : Self.sauber(name, halb ? "hl" : hexen ? "h2" : "q1"), flags: himmel ? Q3Bau.himmel : 0, normale: V3(e.n) * vz, punkte: weg == V3() ? punkte : punkte.map { $0 + weg }, st: st.map { $0 / SIMD2<Float>(Float(tw), Float(th)) })
                if !himmel, !nass { g.licht = licht(f, st) }
                neu[i] = z.flaechen.count; z.flaechen.append(g)
            }
            bereich.append(start..<z.flaechen.count)
        }

        // Raumbaum und Brushes
        let w = try o(14, 0), rand = V3(repeating: 64), a = D3(v(w) - rand), b = D3(v(w + 12) + rand)
        var kiste: [Ebene] = []; for k in 0..<3 { var e = D3(); e[k] = 1; kiste += [Ebene(n: -e, d: -a[k]), Ebene(n: e, d: b[k])] }
        func kurz(_ p: Int) -> V3 { V3(Float(d.i16(p)), Float(d.i16(p + 2)), Float(d.i16(p + 4))) }
        let sichtbar = d.i32(w + 52 + mehr)   // Blätter dahinter gehören zu Türen und Aufzügen
        for i in 0..<n(10) {
            let p = try o(10, i), da = i > 0 && i <= sichtbar; var bl = Q3Bau.Blatt(cluster: da ? i - 1 : -1, area: da ? 0 : -1, min: kurz(p + 8), max: kurz(p + 14))
            if i > 0 { for k in 0..<d.u16(p + 22) { let g = neu[d.u16(try o(11, d.u16(p + 20) + k))]; if bereich[0].contains(g) { bl.flaechen.append(g) } } }
            z.blaetter.append(bl)
        }
        var ebenen: [Int] = []; for i in 0..<n(1) { ebenen.append(z.ebene(try ebene(i))) }
        var teil = 0
        func gehe(_ k: Int, _ weg: [Ebene], welt: Bool, _ z: inout Q3Bau, _ tiefe: Int = 0) throws -> Int {
            guard tiefe < 400 else { throw ImportFehler(text: "The Quake 1 map is damaged.") }
            if k < 0 {
                let i = -1 - k, inhalt = d.i32(try o(10, i)), art = halb && (-15 ... -9).contains(inhalt) ? Q3Bau.wasser : [-2: Q3Bau.fest, -3: Q3Bau.wasser, -4: Q3Bau.schleim, -5: Q3Bau.lava, -6: Q3Bau.fest][inhalt]
                guard var art else { return -1 - i }
                if let b = bauteile[teil]?.art { switch b { case .unsichtbar, .durchlaessig: return -1; case .leiter: _ = z.brush(weg, Q3Bau.spielerClip, flags: 8); return -1; case .wasser: art = Q3Bau.wasser; case .fest: break } }
                let br = z.brush(weg, art, flags: inhalt == -6 ? Q3Bau.himmel : 0)
                if art != Q3Bau.fest { if welt, let br { z.blaetter[i].brushes.append(br) }; return -1 - i }
                if !welt { return -1 }
                // Alle festen Blätter teilen sich in Quake 1 die Nummer 0, hier bekommt jedes sein eigenes.
                z.blaetter.append(.init(min: V3(a), max: V3(b), brushes: br.map { [$0] } ?? [])); return -z.blaetter.count
            }
            let p = try o(5, k), e = try ebene(d.i32(p)); var nr = 0
            if welt { nr = z.knoten.count; z.knoten.append(.init(ebene: ebenen[d.i32(p)], kinder: (0, 0), min: kurz(p + 8), max: kurz(p + 14))) }
            let vorn = try gehe(d.i16(p + 4), weg + [e.gegen], welt: welt, &z, tiefe + 1), hinten = try gehe(d.i16(p + 6), weg + [e], welt: welt, &z, tiefe + 1)
            if welt { z.knoten[nr].kinder = (vorn, hinten) }
            return nr
        }
        for m in 0..<n(14) {
            let p = try o(14, m), start = z.brushes.count, weg = bauteile[m]?.weg ?? V3(); var k = kiste; teil = m; z.drehpunkt = -D3(weg)
            if m > 0 { k = []; for j in 0..<3 { var e = D3(); e[j] = 1; k += [Ebene(n: -e, d: -Double(d.f32(p + 4*j)) + 1), Ebene(n: e, d: Double(d.f32(p + 12 + 4*j)) + 1)] } }   // in der Datei fehlt den Teilen ringsum eine Einheit
            _ = try gehe(d.i32(p + 36), k, welt: m == 0, &z)
            z.teile.append(.init(min: v(p) + weg, max: v(p + 12) + weg, flaechen: bereich[m], brushes: start..<z.brushes.count))
        }
        z.drehpunkt = D3(); z.sicht = try sichtdaten(sichtbar)
        let fl = z.flaechen[bereich[0]].filter { $0.licht != nil && $0.normale.z > 0.5 }
        z.gitterLicht = { q in self.fest(q) ? nil : Self.bodenlicht(fl, q) }
        z.objekte = halb ? Self.halbeObjekte(self, bauteile) : objekte()
        return z.datei()
    }

    private func licht(_ f: Int, _ st: [SIMD2<Float>]) -> Q3Bau.Licht? {
        let ofs = d.i32(f + 16), breit = halb ? 3 : 1; let s = st.map { $0 / 16 }, k = s.reduce(s[0]) { simd_min($0, $1) }.rounded(.down), g = s.reduce(s[0]) { simd_max($0, $1) }.rounded(.up)
        let w = Int(g.x - k.x) + 1, h = Int(g.y - k.y) + 1; guard w > 0, h > 0, w <= 128, h <= 128 else { return nil }
        let luv = s.map { $0 - k }; guard ofs >= 0, ofs + w * h * breit <= t[8].1 else { return .init(w: w, h: h, rgb: Array(repeating: hell(0), count: w * h), luv: luv) }
        // Mehrere Lichtarten liegen hintereinander; Flackerlichter zählen hier voll mit.
        let arten = (0..<4).prefix { d[f + 12 + $0] != 255 && ofs + ($0 + 1) * w * h * breit <= t[8].1 }.count
        if halb {   // Farbe je Punkt. Lichter ab Art 32 schaltet die Map, hier zählen nur die übrigen.
            return .init(w: w, h: h, rgb: (0..<w*h).map { i in var c = V3(); for a in 0..<arten where a == 0 || d[f + 12 + a] < 32 { let q = t[8].0 + ofs + 3 * (a * w * h + i); c += V3(Float(d[q]), Float(d[q + 1]), Float(d[q + 2])) }
                return V3(hell(Int(min(255, c.x))).x, hell(Int(min(255, c.y))).x, hell(Int(min(255, c.z))).x) }, luv: luv)
        }
        return .init(w: w, h: h, rgb: (0..<w*h).map { i in hell(min(255, (0..<arten).reduce(0) { $0 + Int(d[t[8].0 + ofs + $1 * w * h + i]) })) }, luv: luv)
    }
    /// Quake 1 nimmt das Licht für Figuren vom Boden darunter.
    static func bodenlicht(_ fl: [Q3Bau.Flaeche], _ q: V3) -> V3 {
        var best: Float = -.infinity, c = V3(repeating: 24)
        for f in fl {
            let z = q.z + simd_dot(f.normale, f.punkte[0] - q) / f.normale.z; if z > q.z + 8 || z <= best { continue }
            var links = false, rechts = false
            for k in f.punkte.indices { let a = f.punkte[k], b = f.punkte[(k + 1) % f.punkte.count], s = (b.x - a.x) * (q.y - a.y) - (b.y - a.y) * (q.x - a.x); if s > 0.01 { links = true }; if s < -0.01 { rechts = true } }
            if links && rechts { continue }
            best = z; let l = f.licht!; c = l.rgb.reduce(V3(), +) / Float(l.rgb.count)
        }
        return simd_max(c, V3(repeating: 90)) * 0.6
    }
    func fest(_ q: V3) -> Bool {
        var k = d.i32(t[14].0 + 36), s = 0
        while k >= 0, k < n(5), s < 1000 { let p = t[5].0 + 24*k, e = t[1].0 + 20 * d.i32(p); k = d.i16(simd_dot(v(e), q) >= d.f32(e + 12) ? p + 4 : p + 6); s += 1 }
        return k < 0 && [-2, -6].contains(d.i32(t[10].0 + 28 * (-1 - k)))
    }
    private func sichtdaten(_ sichtbar: Int) throws -> Bytes {
        guard t[4].1 > 0, sichtbar > 0, sichtbar < n(10) else { return [] }
        let roh = (sichtbar + 7) / 8, breit = ((sichtbar + 63) & ~63) / 8, ende = t[4].0 + t[4].1; var z = Bytes(); z.le32(sichtbar); z.le32(breit)
        for i in 1...sichtbar {
            let ofs = d.i32(try o(10, i) + 4); var r = Bytes(), q = t[4].0 + ofs
            if ofs < 0 { r = Bytes(repeating: 255, count: roh) }
            while r.count < roh { guard q + 1 < ende || (q < ende && d[q] != 0) else { throw ImportFehler(text: "The visibility data of the Quake 1 map is damaged.") }
                if d[q] != 0 { r.append(d[q]); q += 1 } else { r += Bytes(repeating: 0, count: max(1, Int(d[q + 1]))); q += 2 } }
            z += r.prefix(roh) + Bytes(repeating: 0, count: breit - roh)
        }
        return z
    }

    /// Grenzen eines Bauteils ohne den Rand, der in Dateien aus Quake 1 fehlt
    func grenzen(_ m: Int) -> (V3, V3)? { guard m > 0, m < n(14) else { return nil }; let p = t[14].0 + groessen[14]! * m; return (v(p), v(p + 12)) }
    func eintraege() -> [[String: String]] { Q3Bau.objekte(d.name(t[0].0, t[0].1)) }
    var blaetter: (Int, Int) { t[10] }   // Anfang und Länge
    private func objekte() -> String {
        // Name in Quake 3, Menge, Sekunden bis zur Wiederkehr (wie in Quake 1)
        let ware: [String: (String, Int?, Int)] = ["weapon_supershotgun": ("weapon_shotgun", nil, 30), "weapon_nailgun": ("weapon_machinegun", nil, 30), "weapon_supernailgun": ("weapon_plasmagun", nil, 30), "weapon_grenadelauncher": ("weapon_grenadelauncher", nil, 30), "weapon_rocketlauncher": ("weapon_rocketlauncher", nil, 30), "weapon_lightning": ("weapon_lightning", nil, 30),
            "item_spikes": ("ammo_bullets", 25, 30), "item_shells": ("ammo_shells", 20, 30), "item_rockets": ("ammo_rockets", 5, 30), "item_cells": ("ammo_lightning", nil, 30), "item_weapon": ("ammo_shells", 20, 30),
            "wp_weapon2": ("weapon_shotgun", nil, 30), "wp_weapon3": ("weapon_rocketlauncher", nil, 30), "wp_weapon4_head": ("weapon_plasmagun", nil, 30), "wp_weapon4_staff": ("weapon_lightning", nil, 30),
            "item_mana_blue": ("ammo_bullets", nil, 30), "item_mana_green": ("ammo_shells", nil, 30), "item_mana_both": ("ammo_rockets", nil, 30), "art_glyph": ("ammo_grenades", nil, 30), "art_blastradius": ("item_armor_shard", 20, 30), "art_manaboost": ("ammo_slugs", nil, 60),
            "item_armor_amulet": ("item_armor_shard", 20, 30), "item_armor_bracer": ("item_armor_shard", 20, 30), "item_armor_helmet": ("item_armor_combat", nil, 30), "item_armor_breastplate": ("item_armor_combat", nil, 30), "art_invincibility": ("item_armor_body", nil, 120),
            "art_healthboost": ("item_health", 25, 60), "art_superhboost": ("item_health_mega", nil, 60), "art_tomeofpower": ("item_quad", nil, 60),
            "item_armor1": ("item_armor_combat", nil, 20), "item_armor2": ("item_armor_combat", 75, 20), "item_armorinv": ("item_armor_body", nil, 20), "item_artifact_super_damage": ("item_quad", nil, 60)]
        // Hexen II hat je Klasse vier Waffen, also vier Fundstücke. Jedes weitere derselben Art wird hier etwas anderes, damit alle Waffen Munition finden.
        let auch: [String: [String]] = ["wp_weapon2": ["weapon_shotgun", "weapon_grenadelauncher"], "wp_weapon3": ["weapon_rocketlauncher", "weapon_railgun"], "wp_weapon4_head": ["weapon_plasmagun", "weapon_bfg"], "wp_weapon4_staff": ["weapon_lightning", "weapon_machinegun"],
            "item_mana_blue": ["ammo_bullets", "ammo_cells"], "item_mana_green": ["ammo_shells", "ammo_rockets"], "item_mana_both": ["ammo_cells", "ammo_rockets", "ammo_lightning", "ammo_shells"], "art_glyph": ["ammo_grenades", "ammo_bullets"], "art_blastradius": ["item_armor_shard", "ammo_shells", "item_armor_shard", "ammo_cells"]]
        var aus = "", zahl: [String: Int] = [:]; let alle = eintraege()
        func maße(_ e: [String: String]) -> (V3, V3)? { guard let m = Int(e["model"]?.dropFirst() ?? ""), m > 0, m < n(14) else { return nil }; let p = t[14].0 + groessen[14]! * m; return (v(p) - 1, v(p + 12) + 1) }   // in der Datei fehlt ringsum eine Einheit
        // Türen, die sich berühren, gehen in Quake 1 gemeinsam auf (außer mit Bit 4). Name und Schussauslöser gelten für alle.
        let tueren = alle.indices.filter { alle[$0]["classname"] == "func_door" }; var gruppe = Dictionary(uniqueKeysWithValues: tueren.map { ($0, $0) })
        for i in tueren { for j in tueren where j > i && gruppe[i] != gruppe[j] {
            guard [i, j].allSatisfy({ (Int(alle[$0]["spawnflags"] ?? "") ?? 0) & 4 == 0 }), let a = maße(alle[i]), let b = maße(alle[j]), simd_reduce_max(simd_max(a.0, b.0) - simd_min(a.1, b.1)) <= 0 else { continue }
            let alt = gruppe[j]; for k in tueren where gruppe[k] == alt { gruppe[k] = gruppe[i] }
        } }
        for (nr, e) in alle.enumerated() {
            let k = e["classname"]!.lowercased(); var z: [(String, String)] = []
            func mit(_ n: String, _ felder: [String]) { z = [("classname", n)] + felder.compactMap { f in e[f].map { (f, $0) } } }
            // Kisten liegen in Quake 1 mit einer Ecke am Ursprung, in Quake 3 mit der Mitte.
            func ort(_ dx: Float, _ dz: Float) { let p = (e["origin"] ?? "0 0 0").split(separator: " ").compactMap { Float($0) }; if p.count == 3 { z.append(("origin", "\(p[0] + dx) \(p[1] + dx) \(p[2] + dz)")) } }
            switch k {
            case "worldspawn": mit("worldspawn", ["message"])
            case "info_player_deathmatch": mit(k, ["origin", "angle"])
            case "info_player_team1", "info_player_team2": mit("team_CTF_\(k.hasSuffix("1") ? "red" : "blue")player", ["origin", "angle"])
            case "item_flag_team1", "item_flag_team2": mit("team_CTF_\(k.hasSuffix("1") ? "red" : "blue")flag", []); ort(0, 16)
            case "info_intermission": mit("info_player_intermission", ["origin"]); if let m = e["mangle"] { z.append(("angles", m)) }
            case "info_teleport_destination": mit("misc_teleporter_dest", ["targetname", "angle"]); ort(0, hexen ? 24 : 27)   // in Hexen II stehen Figuren auf ihrem Ursprung
            case "trigger_teleport": mit(k, ["model", "target"])
            case "func_plat": mit(k, ["model", "height", "speed"]); if e["speed"] == nil { z.append(("speed", "150")) }
            case "func_door_secret": mit("func_door", ["model", "angle", "speed", "lip", "wait"]); z.append(("health", "1"))
            case "func_crusher": mit("func_door", ["model", "angle", "speed", "targetname"]); z += [("dmg", "100"), ("wait", "3"), ("spawnflags", e["spawnflags"] ?? "0")]   // eine Tür, die zerquetscht
            case "trigger_relay": mit("target_delay", ["target", "targetname", "origin"]); z.append(("wait", e["delay"] ?? "0"))
            case "func_door":
                mit(k, ["model", "angle", "lip", "dmg"]); z += [("speed", e["speed"] ?? "100"), ("wait", e["wait"] ?? "3")]; if (Int(e["spawnflags"] ?? "") ?? 0) & 1 != 0 { z.append(("spawnflags", "1")) }   // 1: steht anfangs offen
                let g = tueren.filter { gruppe[$0] == gruppe[nr] }; if g.count > 1 { z.append(("team", "tuer\(gruppe[nr]!)")) }
                // RAVDM1: Unter der Falltür mit 10000 Leben liegt der einzige Ausgang der Grube, sie öffnet darum vor jedem, der hineingefallen ist
                let falltuer = hexen && (Int(e["health"] ?? "") ?? 0) >= 1000 && e["targetname"] == nil
                for f in ["targetname", "health"] where !falltuer { if let w = g.lazy.compactMap({ alle[$0][f] }).first { z.append((f, w)) } }
                // Böden, die zur Seite aufgehen: Für die Bot-Wege stehen sie fest, sonst sähen Bots dort nur die Lava darunter. Das Spiel verwirft den Eintrag wegen des unbekannten Spieltyps.
                if !falltuer, let m = maße(e), m.1.z - m.0.z <= 16, !["-1", "-2"].contains(e["angle"]), (Int(e["spawnflags"] ?? "") ?? 0) & 1 == 0 { aus += Q3Bau.eintrag([("classname", "func_static"), ("model", e["model"]!), ("gametype", "keiner")]) }
            case "func_button": mit(k, ["model", "angle", "speed", "lip", "wait", "health", "target"])
            case "trigger_multiple": mit(k, ["model", "target"]); z.append(("wait", e["wait"] ?? "0.2"))
            case "func_train":   // Quake 1 setzt die Ecke des Zugs auf den Wegpunkt, Quake 3 seinen Ursprung. Darum bekommt jeder Zug eigene, verschobene Punkte.
                guard let ecke = maße(e)?.0 else { continue }
                mit(k, ["model", "speed", "dmg"]); z.append(("target", "zug\(nr)-\(e["target"] ?? "")"))
                var name = e["target"], da: Set<String> = []
                while let n = name, da.insert(n).inserted, let w = alle.first(where: { $0["classname"] == "path_corner" && $0["targetname"] == n }) {
                    let q = (w["origin"] ?? "").split(separator: " ").compactMap { Float($0) }; guard q.count == 3 else { break }
                    aus += Q3Bau.eintrag([("classname", "path_corner"), ("targetname", "zug\(nr)-\(n)"), ("target", "zug\(nr)-\(w["target"] ?? "")"), ("origin", "\(q[0] - ecke.x) \(q[1] - ecke.y) \(q[2] - ecke.z)")] + (w["wait"].map { [("wait", $0)] } ?? []))
                    name = w["target"]
                }
            case "func_wall", "func_illusionary": mit("func_static", ["model"])
            case "item_health" where hexen: mit(k, []); z += [("count", "10"), ("wait", "30")]; ort(0, 0)
            case "item_health":
                let s = Int(e["spawnflags"] ?? "0") ?? 0; mit(s & 2 != 0 ? "item_health_mega" : "item_health", []); if s & 2 == 0 { z.append(("count", s & 1 != 0 ? "15" : "25")); z.append(("wait", "20")) }; ort(16, 16)
            default:
                guard var (n, menge, pause) = ware[k] else { continue }
                if hexen {
                    let i = zahl[k, default: 0]; zahl[k] = i + 1; if k == "art_tomeofpower", i > 0 { continue }   // einmal vierfacher Schaden je Map reicht
                    if let a = auch[k] { let m = a[i % a.count]; if m != n { n = m; menge = nil } }
                }
                mit(n, []); if let teil = ["item_armor1": 2, "item_armor_amulet": 2, "item_armor_breastplate": 4][k] { z.append(("tier", "\(teil)")) }   // armorTier_t
                if let menge { z.append(("count", "\(menge)")) }; z.append(("wait", "\(pause)")); if !hexen { z += Fund.gun(1, k) }
                let kiste = k == "item_spikes" || k == "item_shells" || k == "item_rockets" || k == "item_cells" || k == "item_weapon"; ort(kiste ? 16 : 0, hexen ? 0 : 16); if hexen, (Int(e["spawnflags"] ?? "") ?? 0) & 1 != 0 { z.append(("spawnflags", "1")) }   // 1: schwebt
            }
            aus += Q3Bau.eintrag(z)
        }
        return aus
    }
}
