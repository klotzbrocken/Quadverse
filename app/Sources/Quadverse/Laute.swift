import Foundation
#if canImport(simd)
import simd
#endif

/// Geräuschquelle einer Map: Rauschen, Tropfen, Maschinen. Am Ort klingt sie mit `laut`, in der Entfernung `weite` ist sie verstummt.
struct Laut { var name: String, ort: V3, laut: Float, weite: Float, hoehe: Float = 1   // hoehe: Tonhöhe, 2 ist eine Oktave höher
    static let arten = ["hum", "machine", "water", "wind", "fire", "drip"]
    /// Was es ist, sagt der Name. In den anderen Ären spielt dort deren eigenes Geräusch derselben Art.
    var art: String {
        let n = name.lowercased().split(whereSeparator: { "./".contains($0) }).last.map(String.init) ?? ""; func ist(_ s: String) -> Bool { s.split(separator: " ").contains { n.contains($0) } }
        return ist("drip leak") ? "drip" : ist("wind") ? "wind" : ist("fire flare") ? "fire" : ist("water rain stream slime bubble river wpipes") ? "water" : ist("mach gener fan metal proj heli hlidle hiss steam") ? "machine" : "hum"
    }
}

extension Q1Karte {
    /// Feste Quellen, dazu das Rauschen von Wasser und Himmel: Das steht in jedem Blatt des Raumbaums und wird hier auf ein grobes Raster verteilt.
    func laute() -> [Laut] {
        let namen = ["ambient_drip": "drip1", "ambient_comp_hum": "comp1", "ambient_drone": "drone6", "ambient_suck_wind": "suck1", "ambient_light_buzz": "fl_hum1", "ambient_swamp1": "swamp1", "ambient_swamp2": "swamp2", "light_fluoro": "fl_hum1", "light_fluorospark": "buzz1"]
        var aus = eintraege().compactMap { e -> Laut? in
            guard let k = e["classname"], let o = e["origin"]?.split(separator: " ").compactMap({ Float($0) }), o.count == 3, let n = namen[k] ?? (k.hasPrefix("light_torch") || k.hasPrefix("light_flame") ? "fire1" : nil) else { return nil }
            return Laut(name: "ambience/" + n, ort: V3(o[0], o[1], o[2]), laut: k == "ambient_comp_hum" || k.hasPrefix("ambient_drone") ? 1 : 0.5, weite: 333)
        }
        for (k, n) in [(24, "water1"), (25, "wind2")] {
            var raster: [SIMD3<Int>: (Int, V3)] = [:]
            for i in stride(from: blaetter.0 + 28, to: blaetter.0 + blaetter.1 - 27, by: 28) where d[i + k] > 0 {
                let m = V3(Float(d.i16(i + 8) + d.i16(i + 14)), Float(d.i16(i + 10) + d.i16(i + 16)), Float(d.i16(i + 12) + d.i16(i + 18))) / 2, f = SIMD3(Int((m.x / 256).rounded(.down)), Int((m.y / 256).rounded(.down)), Int((m.z / 256).rounded(.down)))
                if raster[f]?.0 ?? 0 < Int(d[i + k]) { raster[f] = (Int(d[i + k]), m) }
            }
            aus += raster.values.sorted { ($0.1.x, $0.1.y, $0.1.z) < ($1.1.x, $1.1.y, $1.1.z) }.map { Laut(name: "ambience/" + n, ort: $0.1, laut: Float($0.0) / 255 * 0.4, weite: 400) }
        }
        return aus
    }
}
extension Q2Karte {
    func laute() -> [Laut] { eintraege().compactMap { e in
        guard e["classname"] == "target_speaker", (Int(e["spawnflags"] ?? "") ?? 0) & 1 != 0, let n = e["noise"], let o = e["origin"]?.split(separator: " ").compactMap({ Float($0) }), o.count == 3 else { return nil }
        return Laut(name: n.replacingOccurrences(of: ".wav", with: ""), ort: V3(o[0], o[1], o[2]), laut: 0.8, weite: 333)
    } }
}
extension DukeKarte {
    /// Bild 5 ist die unsichtbare Klangquelle: Die Marke nennt den Klang aus USER.CON, die Nummer die Reichweite. Dauerhaft klingt, was dort das Merkmal 2 trägt.
    func laute(_ g: Duke) -> [Laut] {
        guard let u = try? g.lies("USER.CON"), let k = try? g.lies("DEFS.CON") else { return [] }
        var nummern: [String: Int] = [:], klang: [Int: String] = [:]
        for z in String(decoding: k, as: UTF8.self).split(whereSeparator: \.isNewline) { let w = z.split(whereSeparator: \.isWhitespace); if w.count > 2, w[0] == "define", let n = Int(w[2]) { nummern[String(w[1])] = n } }
        for z in String(decoding: u, as: UTF8.self).split(whereSeparator: \.isNewline) { let w = z.split(whereSeparator: \.isWhitespace); if w.count > 6, w[0] == "definesound", let n = nummern[String(w[1])] ?? Int(w[1]), let m = Int(w[6]), m & 2 != 0 { klang[n] = w[2].uppercased().replacingOccurrences(of: ".VOC", with: "") } }
        return dinge.compactMap { d in d.bild == 5 && d.nummer > 0 ? klang[d.marke].map { Laut(name: $0, ort: V3(Float(d.p.x), Float(d.p.y), Float(d.z) + 24), laut: 0.8, weite: Float(d.nummer) / 16) } : nil }
    }
}
extension Unreal {
    /// Jedes Ding einer Unreal-Map kann klingen, oft sind es die Lampen.
    func laute(_ p: UPaket, _ welt: simd_float3x3, _ mass: Float) -> [Laut] {
        let neu = p.version >= 90, nichts: Set = ["Class", "Model", "Polys", "Texture", "Palette", "Brush", "StaticMesh", "StaticMeshInstance", "ReachSpec", "PathNode", "InventorySpot", "StaticMeshActor"]
        return p.exporte.compactMap { e in
            if e.laenge <= 0 || nichts.contains(p.klasse(e)) { return nil }; let w = p.werte(e).0, quelle = p.klasse(e) == "AmbientSound"
            guard let k = w.objekt("AmbientSound"), k != 0, let ort = w.vektor("Location") else { return nil }
            let r = w.komma("SoundRadius") ?? Float(w.zahl("SoundRadius") ?? (quelle || neu ? 64 : 32)), v = Float(w.zahl("SoundVolume") ?? (quelle && !neu ? 190 : 128)) / 255
            // UT99: Reichweite in Schritten zu 25 Einheiten. UT2004: bis hier volle Lautstärke, danach fällt sie mit dem Abstand, hörbar bis etwa zum Zehnfachen
            return Laut(name: p.voll(k), ort: welt * ort, laut: v, weite: (neu ? min(4000, r * 10) : 25 * (r + 1)) * mass, hoehe: Float(w.zahl("SoundPitch") ?? 64) / 64)
        }
    }
    /// Musikstück der Map. In UT99 ein Verweis auf eine UMX-Datei, in UT2004 der Name einer OGG-Datei
    func lied(_ p: UPaket) -> String? {
        guard let e = p.exporte.first(where: { p.klasse($0) == "LevelInfo" }) else { return nil }; let w = p.werte(e).0
        return w.name("Song") ?? w.objekt("Song").flatMap { p.voll($0).split(separator: ".").first.map(String.init) }
    }
}

extension Importer {
    /// Die Geräusche der Map und, je Art, womit die anderen Ären sie ersetzen. Doom kannte keine, dort bleibt es still.
    func umgebung(_ k: Einstellungen.Karte, _ p1: Paks, _ p2: Paks) throws {
        let l: [Laut]
        switch k.heimat {
        case .doom, .q3: return   // die Maps aus Quake 3 bringen ihre Quellen mit, siehe worldSounds in cg_era.c
        case .q1: l = try Q1Karte(p1.lies("maps/\(k.id).bsp")).laute()
        case .q2: l = try Q2Karte(p2.lies("maps/\(k.id).bsp")) { _ in (64, 64) }.laute()
        case .duke: guard let g = duke else { return }; l = try DukeKarte(g, k.id.uppercased()).laute(g)
        case .ut: guard let u = unreal else { return }; l = u.laute(try u.paket(k.datei), UTKarte.welt, UTKarte.mass)
        case .ut4: guard let u = unreal4 else { return }; l = u.laute(try u.paket(k.datei), UT4Karte.welt, UT4Karte.mass)
        }
        let e = Self.kuerzel[k.heimat.rawValue]; var z = ""
        for x in l where x.weite > 40 && x.laut > 0 {
            let name = "a_" + (x.name.lowercased().split(whereSeparator: { "./".contains($0) }).last.map(String.init) ?? "") + (x.hoehe == 1 ? "" : "_\(Int(x.hoehe * 64))"), pfad = "gen/\(e)/snd/\(name)"
            if erledigt[pfad] == nil {
                guard var w = try? k.heimat == .q1 ? leseWav(p1.lies("sound/\(x.name).wav")) : k.heimat == .q2 ? leseWav(p2.lies("sound/\(x.name).wav")) : k.heimat == .duke ? duke!.klang(x.name) : (k.heimat == .ut ? unreal : unreal4)!.klang(x.name) else { continue }
                w.1 = Int(Float(w.1) * x.hoehe); try laut(pfad, w); erledigt[pfad] = pfad
            }
            z += "\(name) \(x.art) \(Int(x.ort.x)) \(Int(x.ort.y)) \(Int(x.ort.z)) \((x.laut * 100).rounded() / 100) \(Int(x.weite))\n"
        }
        if !z.isEmpty { try schreib("gen/\(k.id).amb", Bytes("\(e)\n\(z)".utf8)) }
    }
    private func laut(_ pfad: String, _ w: ([Float], Int)) throws { try schreib(pfad + ".wav", wav(w.0, rate: w.1, pegel: 0.12)) }
    /// Ein Geräusch je Art aus jedem Spiel. Fehlt eines, ist es dort still.
    func ersatzlaute(_ p1: Paks, _ p2: Paks) throws {
        let namen: [(String, [String], (String) throws -> ([Float], Int))] = [
            ("q1", ["comp1", "drone6", "water1", "wind2", "fire1", "drip1"], { try leseWav(p1.lies("sound/ambience/\($0).wav")) }),
            ("q2", ["comp_hum1", "mach1", "water1", "wind2", "lava1", "drip_amb"], { try leseWav(p2.lies("sound/world/\($0).wav")) }),
            ("ut", ["AmbModern.hum5", "AmbModern.mach10", "AmbOutside.Stream3", "AmbOutside.wind02", "Ambancient.afire1", "Ambancient.drip01"], { try self.unreal!.klang($0) }),
            ("duke", ["ENGHUM", "MACHAMB", "H2OGRGL2", "WIND54", "FIRE09", "H2OGRGL2"], { try self.duke!.klang($0) }),
            ("u4", ["IndoorAmbience.buzz3", "IndoorAmbience.machinery1", "OutdoorAmbience.river1", "OutdoorAmbience.wind1", "GeneralAmbience.firefx10", "IndoorAmbience.leak1"], { try self.unreal4!.klang($0) })]
        for (e, n, lies) in namen where pal[e] != nil { for (a, s) in zip(Laut.arten, n) { try laut("gen/\(e)/snd/amb_\(a)", (try? lies(s)) ?? ([Float](repeating: 0, count: 200), 22050)) } }
    }

    /// Vier Stücke je Ära: die ihrer eigenen Maps. Auf fremden Maps spielt das mit derselben Nummer, so hört jeder überall die Musik seiner Welt.
    /// Doom, Duke und UT99 haben nur Noten, die werden hier gespielt. Quake 1 und 2 hatten Musik auf der CD, sie zählt, wenn sie als OGG neben den Daten liegt.
    func musik(_ w: Wad, _ p1: Paks, _ p2: Paks) throws {
        var lied = [[String]](repeating: [], count: Spiel.allCases.count), rechnen: [(String, () throws -> Lied)] = []
        let fm = FileManager.default
        func datei(_ s: Spiel, _ i: Int, _ u: URL?) throws { guard let u, let b = try? Data(contentsOf: u) else { lied[s.rawValue].append("- -"); return }; let n = "gen/\(Self.kuerzel[s.rawValue])/music/\(i).ogg"; try schreib(n, Bytes(b)); lied[s.rawValue].append("\(n) \(n)") }
        func spur(_ ordner: String, _ n: Int) -> URL? {   // auch die Neuauflage von Steam, sie liegt neben den alten Daten
            let o = URL(filePath: ordner), z = String(format: "%02d", n)
            return [o, o.deletingLastPathComponent().appending(path: "rerelease/\(o.lastPathComponent)"), o.deletingLastPathComponent()].flatMap { p in ["track\(z).ogg", "\(z).ogg"].map { p.appending(path: "music/\($0)") } }.first { fm.fileExists(atPath: $0.path) }
        }
        for s in Spiel.allCases where daten.spiele.contains(s) { for (i, k) in Einstellungen.maps.filter({ $0.heimat == s }).enumerated() {
            let e = Self.kuerzel[s.rawValue], n = "gen/\(e)/music/\(i)"; var noten: (() throws -> Lied)?
            switch s {
            case .q3: lied[s.rawValue].append(["q3dm6": "music/fla22k_02.wav music/fla22k_02.wav", "q3dm13": "music/fla22k_04_intro.wav music/fla22k_04_loop.wav"][k.id] ?? "music/sonic5.wav music/sonic5.wav")
            case .q1: let b = try p1.lies("maps/\(k.id).bsp"); try datei(s, i, spur(daten.q1, Q1Karte(b).eintraege().first.flatMap { Int($0["sounds"] ?? "") } ?? 4))   // DM2 nennt kein Stück
            case .q2: let b = try p2.lies("maps/\(k.id).bsp"); try datei(s, i, spur(daten.q2, Q2Karte(b) { _ in (64, 64) }.eintraege().first.flatMap { Int($0["sounds"] ?? "") } ?? 2))
            case .ut4: try datei(s, i, unreal4?.musik(unreal4?.lied(unreal4!.paket(k.datei)) ?? ""))
            case .doom: let nr = Int(k.id.dropFirst(3)) ?? 1, alle = w.teile.map(\.0).filter { $0.hasPrefix("D_") }; if alle.count >= nr, let g = try? w.lies("GENMIDI"), let m = try? w.lies(alle[nr - 1]) { noten = { try spieleFM(leseMus(m), doomBank(g)) } }
            case .duke: if let g = duke, let t = try? g.lies("D3DTIMBR.TMB"), let m = try? g.lies(Self.dukeLied(g.lies("USER.CON"), k.id)) { noten = { try spieleFM(leseMidi(m), dukeBank(t)) } }
            case .ut: if let u = unreal, let o = try u.musik(u.lied(u.paket(k.datei)) ?? ""), let d = try? Bytes(Data(contentsOf: o)), let a = d.firstRange(of: Bytes("IMPM".utf8))?.lowerBound { noten = { try spieleIT(Array(d[a...])) } }
            }
            if let noten { rechnen.append((n, noten)); lied[s.rawValue].append(n) } else if [.doom, .duke, .ut].contains(s) { lied[s.rawValue].append("- -") }
        } }
        // Ein beschädigtes Stück kostet nur die Musik, nicht den Import
        var fertig = [[Bytes]](repeating: [], count: rechnen.count)
        #if os(WASI)
        for i in rechnen.indices { fertig[i] = (try? rechnen[i].1().dateien()) ?? [] }
        #else
        fertig.withUnsafeMutableBufferPointer { z in nonisolated(unsafe) let z = z, r = rechnen; DispatchQueue.concurrentPerform(iterations: r.count) { i in z[i] = (try? r[i].1().dateien()) ?? [] } }
        #endif
        var namen: [String: String] = [:]
        for (i, f) in fertig.enumerated() { let n = rechnen[i].0; for (j, b) in f.enumerated() { try schreib("\(n)\(j == 0 ? "" : "l").wav", b) }; namen[n] = f.isEmpty ? "- -" : "\(n).wav \(n)\(f.count > 1 ? "l" : "").wav" }
        for s in Spiel.allCases { for (i, k) in Einstellungen.maps.filter({ $0.heimat == s }).enumerated() {
            try schreib("gen/\(k.id).mus", Bytes(lied.map { l in (l.indices.contains(i) ? namen[l[i]] ?? l[i] : "- -") + "\n" }.joined().utf8) + Bytes("\"\(k.titel)\"\n".utf8))
        } }
    }
    /// USER.CON nennt je Episode die Stücke der Reihe nach, über mehrere Zeilen: „music 1 stalker.mid dethtoll.mid …“
    static func dukeLied(_ con: Bytes, _ map: String) -> String {
        let z = map.compactMap(\.wholeNumberValue); guard z.count == 2 else { return "" }
        let w = String(decoding: con, as: UTF8.self).split(whereSeparator: \.isWhitespace); guard let a = w.indices.first(where: { w[$0] == "music" && $0 + 1 < w.count && w[$0 + 1] == "\(z[0])" }) else { return "" }
        let l = w[(a + 2)...].prefix { $0.lowercased().hasSuffix(".mid") }; return l.count >= z[1] ? l[l.startIndex + z[1] - 1].uppercased() : ""
    }

    /// Was jedes Spiel beim Laden zeigte. „load“ füllt den Schirm im Format 4:3, der Rest liegt darauf.
    func ladebilder(_ w: Wad, _ p1: Paks, _ p2: Paks) throws {
        func lmp(_ n: String) throws -> Bild { let l = try p1.lies("gfx/\(n).lmp"); return try Bild(l.i32(0), l.i32(4), l.teil(8, l.i32(0) * l.i32(4)), durchsichtig: 255) }
        func setze(_ e: String, _ n: String, _ b: () throws -> Bild) throws { if pal[e] != nil, var b = try? b() { b.links = 0; b.oben = 0; try bild(e, n, b, welt: false) } }   // fehlt ein Bild, bleibt der Schirm dort schwarz
        try setze("d", "load") { try doomBild(w.lies("INTERPIC")) }; try setze("d", "ENTER") { try doomBild(w.lies("WIENTER")) }
        for k in Einstellungen.maps where k.heimat == .doom { try setze("d", "n_\(k.id)") { try doomBild(w.lies(String(format: "CWILV%02d", (Int(k.id.dropFirst(3)) ?? 1) - 1))) } }
        try setze("q1", "load") { try lmp("conback") }; try setze("q1", "loading") { try lmp("loading") }
        try setze("q2", "load") { try pcx(p2.lies("pics/conback.pcx")) }; try setze("q2", "loading") { try pcx(p2.lies("pics/loading.pcx"), durchsichtig: 255) }
        try setze("duke", "load") { try duke!.bild(3281) }
        for c in Array(48...57) + Array(65...90) { try setze("duke", "F\(c)") { try duke!.bild(c < 65 ? 2930 + c - 48 : 2940 + c - 65) } }   // die große rote Schrift
        try setze("ut", "load") {   // der Hintergrund des Menüs, zwölf Kacheln
            var z = Bild(1024, 768); for y in 0..<3 { for x in 0..<4 { let b = try unreal!.bild("UMenu.Bg\(x + 1)\(y + 1)"); for i in 0..<min(256, b.h) { for j in 0..<min(256, b.w) { z.px[(y * 256 + i) * 1024 + x * 256 + j] = b.px[i * b.w + j] } } } }; return z
        }
        for i in 0..<4 { try setze("u4", "load\(i)") { let b = try unreal4!.bild("2K4Menus.loadingscreen\(i + 1)", bis: 1024); var z = Bild(b.w, b.h * 3 / 4); z.px = Array(b.px[..<(z.w * z.h)]); return z } }
    }
}
