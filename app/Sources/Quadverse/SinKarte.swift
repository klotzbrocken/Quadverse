import Foundation
#if canImport(simd)
import simd
#endif

/// Karte von SiN. Das Format ist das von Quake 2 mit längeren Texturangaben, darum wird daraus im Speicher eine Quake-2-Karte im Maßstab von Quake 3, den Rest erledigt Q2Karte.
struct SinKarte {
    private let d: Bytes, g: Sin, id: String; private let teile: [(Int, Int)]
    /// Je Textur: Pfad im Archiv, Löcher, Deckkraft
    private(set) var stoffe: [String: (voll: String, maske: Bool, deck: Float)] = [:]

    init(_ g: Sin, _ id: String) throws {
        self.g = g; self.id = id; let d = try g.lies("maps/\(id).bsp"); self.d = d
        guard d.count > 168, d.name(0, 4) == "RBSP", d.i32(4) == 1 else { throw ImportFehler(text: "SiN: \(id) is not a SiN map.") }
        teile = (0..<20).map { (d.i32(8 + 8*$0), d.i32(12 + 8*$0)) }; guard teile.allSatisfy({ $0.0 >= 0 && $0.1 >= 0 && $0.0 + $0.1 <= d.count }) else { throw Sin.kaputt }
    }
    /// Kurzer Name für Shader, Quake 2 hat Platz für 31 Zeichen
    static func kurz(_ n: String) -> String { "si/" + String((n.split(separator: "/").last ?? "").map { $0.isASCII && ($0.isLetter || $0.isNumber || $0 == "_") ? $0 : "-" }) }
    func eintraege() -> [[String: String]] { Q3Bau.objekte(d.name(teile[0].0, teile[0].1)) }
    private static func zahlen(_ s: String?) -> [Float] { (s ?? "").split(separator: " ").compactMap { Float($0) } }
    private static func ort(_ e: [String: String]) -> V3? { let o = zahlen(e["origin"]); return o.count == 3 ? V3(o[0], o[1], o[2]) * Sin.mass : nil }

    /// `dazu` bekommt jedes Ding der Einrichtung (Laterne, Tonne, Schild) unter dem Namen, den die Karte nennt
    mutating func alsQ3(dazu: (String, Modell, SinDing) throws -> Void) throws -> Bytes {
        let m = Sin.mass; var o = [Bytes](repeating: [], count: 19); for i in [3, 7, 9, 10, 11, 12, 17, 18] { o[i] = Bytes(d[teile[i].0..<(teile[i].0 + teile[i].1)]) }
        func jedes(_ l: Int, _ je: Int, _ f: (Int) throws -> Void) rethrows { for i in 0..<(teile[l].1 / je) { try f(teile[l].0 + je * i) } }
        func kurzzahl(_ p: Int, _ aussen: FloatingPointRoundingRule) -> Int { Int((Float(d.i16(p)) * m).rounded(aussen)) }
        jedes(1, 20) { p in o[1] += d[p..<(p + 12)]; o[1].f(d.f32(p + 12) * m); o[1] += d[(p + 16)..<(p + 20)] }
        jedes(2, 4) { o[2].f(d.f32($0) * m) }
        jedes(4, 28) { p in o[4] += d[p..<(p + 12)]; for k in 0..<6 { o[4].le16(kurzzahl(p + 12 + 2*k, k < 3 ? .down : .up)) }; o[4] += d[(p + 24)..<(p + 28)] }
        jedes(8, 28) { p in o[8] += d[p..<(p + 8)]; for k in 0..<6 { o[8].le16(kurzzahl(p + 8 + 2*k, k < 3 ? .down : .up)) }; o[8] += d[(p + 20)..<(p + 28)] }
        jedes(13, 48) { p in for k in 0..<9 { o[13].f(d.f32(p + 4*k) * m) }; o[13] += d[(p + 36)..<(p + 48)] }

        var flaggen: [Int] = [], farbe: [V3] = []
        try jedes(5, 180) { p in
            let voll = d.name(p + 36, 64).lowercased(), f = d.i32(p + 32), da = g.hat("textures/\(voll).swl"), kurz = da ? Self.kurz(voll) : "common/caulk"   // der erste Eintrag ist ein Platzhalter
            guard kurz.utf8.count < 32 else { throw Sin.kaputt }
            if da { let deck = 1 - d.f32(p + 124); if let s = stoffe["textures/" + kurz], s.voll != voll { throw ImportFehler(text: "SiN: \(id) has two textures named \(kurz).") }; stoffe["textures/" + kurz] = (voll, f & 2 != 0, min(1, max(0, deck))) }
            for k in 0..<8 { o[5].f(d.f32(p + 4*k) / (k % 4 < 3 ? m : 1)) }
            // Übrig bleiben Himmel, Wasser und unsichtbar: Bei SiN heißt 2 Löcher statt glatt
            o[5].le32(voll.hasSuffix("misc/trigger") ? 0x80 : f & 0x8C); o[5].le32(0); o[5].text(kurz, 32); o[5].le32(-1); flaggen.append(f); farbe.append(V3(d.f32(p + 136), d.f32(p + 140), d.f32(p + 144)) * d.f32(p + 120))
        }
        try jedes(6, 36) { p in
            let t = d.i16(p + 10), n = d.i16(p + 8), erste = d.i32(p + 4); guard flaggen.indices.contains(t), n >= 3, erste >= 0, 4 * (erste + n) <= teile[12].1 else { throw Sin.kaputt }
            o[6] += d[p..<(p + 16)]; var licht = d.i32(p + 28)
            if flaggen[t] & 0x10 != 0 {   // Flächen ohne Licht haben überall dieselbe Helligkeit
                let x = teile[5].0 + 180 * t; var klein = SIMD2<Float>(repeating: 1e9), gross = -klein
                for k in 0..<n {
                    let s = d.i32(teile[12].0 + 4 * (erste + k)), e = teile[11].0 + 4 * abs(s) + (s < 0 ? 2 : 0), v = teile[2].0 + 12 * d.u16(e), q = V3(d.f32(v), d.f32(v + 4), d.f32(v + 8))
                    let st = SIMD2(simd_dot(q, V3(d.f32(x), d.f32(x + 4), d.f32(x + 8))) + d.f32(x + 12), simd_dot(q, V3(d.f32(x + 16), d.f32(x + 20), d.f32(x + 24))) + d.f32(x + 28)) / 16; klein = simd_min(klein, st); gross = simd_max(gross, st)
                }
                let w = gross.rounded(.up) - klein.rounded(.down) + SIMD2(1, 1); guard w.x <= 200, w.y <= 200 else { throw Sin.kaputt }
                licht = o[7].count; let c = (0..<3).map { UInt8(max(0, min(255, farbe[t][$0] * 255))) }; for _ in 0..<(Int(w.x) + 1) * (Int(w.y) + 1) { o[7] += c }   // eine Reihe mehr, falls beim Skalieren gerundet wird
            }
            o[6].le32(licht)
        }
        jedes(14, 12) { p in o[14] += d[p..<(p + 12)] }
        jedes(15, 8) { p in o[15] += d[p..<(p + 4)] }

        // Einrichtung: das Modell zeichnet Quake 3 selbst, zum Anstoßen steht ein Kasten da, so breit wie der Fuß
        var kaesten: [(V3, V3)] = [], text = ""; let erster = teile[13].1 / 48
        for e in eintraege() {
            let c = (e["classname"] ?? "").lowercased(), ort = Self.ort(e), drehung = Self.zahlen(e["angles"]), winkel = Float(e["angle"] ?? "") ?? (drehung.count == 3 ? drehung[1] : 0)
            func setze(_ n: String, _ hoch: Float, _ mehr: [(String, String)] = []) { if let o = ort { text += Q3Bau.eintrag([("classname", n), ("origin", "\(o.x) \(o.y) \(o.z + hoch)")] + mehr) } }
            if c.hasPrefix("world_"), let o = ort, let n = e["model"], n.hasSuffix(".def"), let ding = try? g.ding(String(n.dropLast(4))) {
                let w = winkel * .pi / 180, mal = m * (Float(e["scale"] ?? "") ?? 1); guard let lage = try ding.bilder("").first else { continue }
                let bau = ding.modell(ding.shader, [lage.map { V3($0.x * cos(w) - $0.y * sin(w), $0.x * sin(w) + $0.y * cos(w), $0.z) * mal }]), p = bau.flaechen[0].bilder[0]; guard let h = p.map(\.z).max(), let a = p.first, h > 1 else { continue }
                let fuss = p.filter { $0.z < h * 0.2 }, lo = fuss.reduce(fuss.first ?? a) { simd_min($0, $1) }, hi = fuss.reduce(fuss.first ?? a) { simd_max($0, $1) }, name = "deko_\(id)_\(kaesten.count)"
                try dazu(name, bau, ding); text += Q3Bau.eintrag([("classname", "func_static"), ("model", "*\(erster + kaesten.count)"), ("model2", "gen/si/\(name).md3"), ("origin", "\(o.x) \(o.y) \(o.z)")]); kaesten.append((V3(lo.x - 1, lo.y - 1, 0), V3(hi.x + 1, hi.y + 1, h))); continue
            }
            switch c {
            case "worldspawn": text += Q3Bau.eintrag([("classname", c), ("message", e["message"] ?? id)])
            case "info_player_deathmatch": setze(c, 25, [("angle", "\(winkel)")])   // SiN misst vom Boden, Quake 3 von der Mitte der Figur
            case "info_player_intermission": setze(c, 0, [("angles", "0 \(winkel) 0")])
            case "misc_teleporter_dest": setze(c, 25, [("angle", "\(winkel)"), ("targetname", e["targetname"] ?? "")])
            case "misc_teleporter": text += Q3Bau.eintrag([("classname", "trigger_teleport"), ("model", e["model"] ?? ""), ("origin", ort.map { "\($0.x) \($0.y) \($0.z)" } ?? "0 0 0"), ("target", e["target"] ?? "")])
            case "func_door": setze(c, 0, [("model", e["model"] ?? ""), ("angle", "\(winkel)"), ("speed", "150"), ("lip", "6"), ("wait", "2"), ("team", "tor\(Int(((ort?.y ?? 0) / 100).rounded()))")])   // zwei Flügel öffnen zusammen
            case "func_remove", "func_scriptobject", "func_explodingwall": setze("func_static", 0, [("model", e["model"] ?? "")])
            default:   // Glas gilt als zerbrochen, die Klopftür zum Hinterzimmer steht offen
                if let (n, menge) = Self.ware[c] { setze(n, 16, [("wait", n.hasPrefix("item_q") || n.hasPrefix("item_i") ? "120" : "30"), ("angle", "\(winkel)")] + Fund.gun(16, c) + (menge.map { [("count", "\($0)")] } ?? [])) }
            }
        }
        o[0] = Bytes(text.utf8) + [0]
        var ibsp = Bytes("IBSP".utf8); ibsp.le32(38); var pos = 160
        for l in o { ibsp.le32(pos); ibsp.le32(l.count); pos += (l.count + 3) & ~3 }
        for l in o { ibsp += l + Bytes(repeating: 0, count: (4 - l.count % 4) % 4) }
        let namen = stoffe; var q = try Q2Karte(ibsp) { [g] n in guard let s = namen[n] else { return (64, 64) }; let b = try g.lies("textures/\(s.voll).swl"); return (max(1, b.i32(64)), max(1, b.i32(68))) }
        q.fertig = true; q.kaesten = kaesten; return try q.alsQ3()
    }
    private static let ware: [String: (String, Int?)] = ["weapon_magnum": ("weapon_machinegun", nil), "weapon_assaultrifle": ("weapon_machinegun", nil), "weapon_shotgun": ("weapon_shotgun", nil), "weapon_highvelocitygun": ("weapon_lightning", nil), "weapon_pulserifle": ("weapon_plasmagun", nil), "weapon_rocketlauncher": ("weapon_rocketlauncher", nil), "weapon_sniperrifle": ("weapon_railgun", nil), "weapon_quantumd": ("weapon_bfg", nil), "weapon_speargun": ("weapon_grenadelauncher", nil),
        "ammo_10mm": ("ammo_bullets", nil), "ammo_magnum": ("ammo_bullets", nil), "ammo_50mm": ("ammo_lightning", nil), "ammo_shotgun": ("ammo_shells", nil), "ammo_plasma": ("ammo_bfg", nil), "ammo_pulse": ("ammo_cells", nil), "ammo_sniperrifle": ("ammo_slugs", nil), "ammo_rockets": ("ammo_rockets", nil), "ammo_spidermine": ("ammo_grenades", nil), "ammo_spear": ("ammo_grenades", nil),
        "health_005": ("item_health_small", nil), "health_010": ("item_health_small", nil), "health_020": ("item_health", nil), "health_050": ("item_health_large", nil), "health_100": ("item_health_mega", nil), "armor_riothelmet": ("item_armor_shard", 25), "armor_flakpants": ("item_armor_combat", nil), "armor_flakjacket": ("item_armor_combat", nil),
        "powerup_cloaking": ("item_invis", nil), "powerup_u4vial": ("item_haste", nil), "powerup_adrenaline": ("item_quad", nil), "powerup_shield": ("item_armor_body", nil)]
    /// Dauergeräusche. Die Lautstärke geht im Original über 1 hinaus, das heißt dort nur: weiter zu hören
    func laute() -> [Laut] { eintraege().compactMap { e in
        guard e["classname"]?.lowercased() == "trigger_speaker", (Int(e["spawnflags"] ?? "") ?? 0) & 1 != 0, let n = e["noise"], let o = Self.ort(e) else { return nil }; let v = Float(e["volume"] ?? "") ?? 1
        return Laut(name: n.lowercased().replacingOccurrences(of: ".wav", with: ""), ort: o, laut: min(1, v) * 0.8, weite: 333 * max(1, v))
    } }
}
