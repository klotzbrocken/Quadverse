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
        return ist("drip leak") ? "drip" : ist("wind ctylp") ? "wind" : ist("fire flare fburn") ? "fire" : ist("water rain stream slime bubble river wpipes") ? "water" : ist("mach gener fan metal proj heli hlidle hiss steam") ? "machine" : "hum"
    }
}

extension Q1Karte {
    /// Feste Quellen, dazu das Rauschen von Wasser und Himmel: Das steht in jedem Blatt des Raumbaums und wird hier auf ein grobes Raster verteilt.
    func laute() -> [Laut] {
        let namen = ["ambient_drip": "drip1", "ambient_comp_hum": "comp1", "ambient_drone": "drone6", "ambient_suck_wind": "suck1", "ambient_light_buzz": "fl_hum1", "ambient_swamp1": "swamp1", "ambient_swamp2": "swamp2", "light_fluoro": "fl_hum1", "light_fluorospark": "buzz1"]
        var aus = eintraege().compactMap { e -> Laut? in
            guard let k = e["classname"], let o = e["origin"]?.split(separator: " ").compactMap({ Float($0) }), o.count == 3, let n = namen[k] ?? (k.hasPrefix("light_torch") || k.hasPrefix("light_flame") ? hexen ? "fburn_md" : "fire1" : nil) else { return nil }
            return Laut(name: (n == "fburn_md" ? "misc/" : "ambience/") + n, ort: V3(o[0], o[1], o[2]), laut: k == "ambient_comp_hum" || k.hasPrefix("ambient_drone") ? 1 : 0.5, weite: 333)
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
        if g.blut { return dinge.compactMap { d in d.bild == 5 && d.nummer > 0 ? (try? g.lies("#\(d.marke)")).map { Laut(name: String(decoding: $0, as: UTF8.self), ort: V3(Float(d.p.x), Float(d.p.y), Float(d.z) + 24), laut: 0.6, weite: Float(d.nummer)) } : nil } }
        guard let u = try? g.lies("USER.CON"), let k = try? g.lies("DEFS.CON") else { return [] }
        var nummern: [String: Int] = [:], klang: [Int: String] = [:]
        for z in String(decoding: k, as: UTF8.self).split(whereSeparator: \.isNewline) { let w = z.split(whereSeparator: \.isWhitespace); if w.count > 2, w[0] == "define", let n = Int(w[2]) { nummern[String(w[1])] = n } }
        for z in String(decoding: u, as: UTF8.self).split(whereSeparator: \.isNewline) { let w = z.split(whereSeparator: \.isWhitespace); if w.count > 6, w[0] == "definesound", let n = nummern[String(w[1])] ?? Int(w[1]), let m = Int(w[6]), m & 2 != 0 { klang[n] = w[2].uppercased().replacingOccurrences(of: ".VOC", with: "") } }
        return dinge.compactMap { d in d.bild == 5 && d.nummer > 0 ? klang[d.marke].map { Laut(name: $0, ort: V3(Float(d.p.x), Float(d.p.y), Float(d.z) + 24), laut: 0.8, weite: Float(Double(d.nummer) * mass) / 16) } : nil }
    }
}
extension Wolf {
    /// Dauergeräusche einer Karte (sound/maps/<karte>.sps), nur die im Ausschnitt der Arena
    func laute(_ k: Einstellungen.Karte) throws -> [Laut] {
        guard let ar = EtKarte.arenen[k.id] else { return [] }; var aus: [Laut] = [], d: [String: [String]] = [:]
        for z in String(decoding: try lies("sound/maps/\(ar.datei).sps"), as: UTF8.self).split(whereSeparator: \.isNewline) {
            let t = z.split(whereSeparator: { $0.isWhitespace || $0 == "\"" }).map(String.init); guard let a = t.first else { continue }
            if a != "}" { d[a.lowercased()] = Array(t.dropFirst()); continue }
            let o = (d["origin"] ?? []).compactMap { Float($0) }
            if let n = d["noise"]?.first, d["looped"]?.first == "on", o.count == 3 { let p = V3(o[0], o[1], o[2]); if simd_min(p, ar.a) == ar.a, simd_max(p, ar.b) == ar.b { aus.append(Laut(name: Self.ohneEndung(n), ort: p, laut: min(1, (Float(d["volume"]?.first ?? "") ?? 127) / 255) * 0.8, weite: min(1250, Float(d["range"]?.first ?? "") ?? 1250))) } }
            d = [:]
        }
        return aus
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
        case .doom, .q3, .turok, .ef, .avp: return   // Turoks Maps und die beiden aus Elite Force II nennen keine Quellen, die aus Quake 3 bringen ihre Quellen mit, siehe worldSounds in cg_era.c
        case .q1: l = try Q1Karte(p1.lies("maps/\(k.id).bsp")).laute()
        case .hexen: guard let p = hexen2 else { return }; l = try Q1Karte(p.lies("maps/\(k.id).bsp"), hexen: true).laute()
        case .q2: l = try Q2Karte(p2.lies("maps/\(k.id).bsp")) { _ in (64, 64) }.laute()
        case .duke: guard let g = duke else { return }; l = try DukeKarte(g, k.id.uppercased()).laute(g)
        case .et: guard let w = wolf else { return }; l = try w.laute(k)
        case .blood: guard let g = blut else { return }; l = try DukeKarte(g, k.id.uppercased()).laute(g)
        case .hl: guard let h = halb else { return }; l = try h.karte(k.id).halbeLaute()
        case .ut, .unreal, .deusex: guard let u = unrealVon(k.heimat) else { return }; let m = UTKarte.mass(Self.kuerzel[k.heimat.rawValue]); l = u.laute(try u.paket(k.datei), UTKarte.welt * (m / UTKarte.mass), m)
        case .blood2: guard let g = blut2 else { return }; l = try Blood2Karte(g.lies("WORLDS/MULTI/\(k.datei).DAT"), g, k.id, k.titel).laute()
        case .sin: guard let g = sin1 else { return }; l = try SinKarte(g, k.id).laute()
        case .ut4: guard let u = unreal4 else { return }; l = u.laute(try u.paket(k.datei), UT4Karte.welt, UT4Karte.mass)
        }
        let e = Self.kuerzel[k.heimat.rawValue]; var z = ""
        for x in l where x.weite > 40 && x.laut > 0 {
            let name = "a_" + (x.name.lowercased().split(whereSeparator: { "./".contains($0) }).last.map(String.init) ?? "") + (x.hoehe == 1 ? "" : "_\(Int(x.hoehe * 64))"), pfad = "gen/\(e)/snd/\(name)"
            if erledigt[pfad] == nil {
                guard var w = try? k.heimat == .q1 || k.heimat == .hexen ? leseWav((k.heimat == .q1 ? p1 : hexen2!).lies("sound/\(x.name).wav")) : k.heimat == .q2 ? leseWav(p2.lies("sound/\(x.name).wav")) : k.heimat == .et ? leseWav(wolf!.lies(x.name + ".wav")) : k.heimat == .duke ? duke!.klang(x.name) : k.heimat == .blood ? blut!.blutKlang(x.name) : k.heimat == .hl ? halb!.klang(x.name) : k.heimat == .blood2 ? blut2!.klang(x.name) : k.heimat == .sin ? sin1!.klang(x.name) : (unrealVon(k.heimat) ?? unreal4)!.klang(x.name) else { continue }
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
            ("u4", ["IndoorAmbience.buzz3", "IndoorAmbience.machinery1", "OutdoorAmbience.river1", "OutdoorAmbience.wind1", "GeneralAmbience.firefx10", "IndoorAmbience.leak1"], { try self.unreal4!.klang($0) }),
            ("tk", ["576", "573", "520", "522", "62", "792"], { try self.turok2!.klang(Int($0) ?? -1) }),
            ("h2", ["ambience/newhum1", "ambience/pounding", "ambience/water1", "ambience/wind2", "misc/fburn_md", "ambience/drip1"], { try leseWav(self.hexen2!.lies("sound/\($0).wav")) }),
            ("et", ["hum", "machine_01", "water_01", "wind_city", "fire_01", "dripping_01"], { try leseWav(self.wolf!.lies("sound/world/\($0).wav")) }),
            ("ef", ["environment/roomtones/rmtn_lite02", "environment/machine/generator1", "environment/water/amb1", "environment/roomtones/rmtn_industrial3", "environment/fire/fire_med01", "environment/water/amb_drip1"], { try leseWav(self.trek!.lies("sound/\($0).wav")) }),
            ("bl", ["HUM", "TURBGEN2", "SEWAGE", "1WIND", "TORCH", "DRIP1"], { try self.blut!.klang($0) }),
            ("hl", ["ambience/techamb2", "ambience/industrial1", "ambience/waterfall1", "ambience/wind1", "ambience/burning1", "ambience/drips"], { try self.halb!.klang($0) }),
            ("u1", ["AmbModern.hum5", "AmbModern.mach10", "AmbOutside.Stream3", "AmbOutside.wind02", "Ambancient.afire1", "Ambancient.drip01"], { try self.unreal1!.klang($0) }),
            ("b2", ["METERHUM1A", "TURBINEMOTORLOOP1", "LARGEWATERLOOP1", "WINDLOOP1", "TORCHFIRELOOP1", "SEWERDRIPS1"], { try self.blut2!.klang("AMBIENT/" + $0) }),
            ("av", ["lowrumb", "ambgenmotor", "-", "ambiemidwindf", "-", "cavedrips_02"], { n in guard let p = self.avp1!.umgebung(n + ".wav") else { throw Avp.kaputt }; return try leseWav(self.avp1!.lies(p)) }),
            ("si", ["amb_machine/power1", "amb_machine/himach", "water/flowing/wtrflow1", "citysfx/ctylp2", "levelsnds/subway/fire1", "levelsnds/subway/watdrop1"], { try self.sin1!.klang("environment/" + $0) }),
            ("dx", ["HumLow1", "Machinery", "WaterRushing", "StrongWind", "FireMedium1", "EchoWaterDrips"], { try self.dx1!.klang("Ambient.Ambient." + $0) })]
        for (e, n, lies) in namen where pal[e] != nil { for (a, s) in zip(Laut.arten, n) { try laut("gen/\(e)/snd/amb_\(a)", (try? lies(s)) ?? ([Float](repeating: 0, count: 200), 22050)) } }
    }

    /// Ein Stück je eigener Map. Auf fremden Maps spielt das mit derselben Nummer, von vorn gezählt, wenn die Ära weniger Maps hat, so hört jeder überall die Musik seiner Welt.
    /// Doom, Duke, Blood, Unreal und UT99 haben nur Noten, die werden hier gespielt. Quake 1 und 2 hatten Musik auf der CD, sie zählt, wenn sie als OGG neben den Daten liegt.
    func musik(_ w: Wad, _ p1: Paks, _ p2: Paks) throws {
        var lied = [[String]](repeating: [], count: Spiel.allCases.count), rechnen: [(String, () throws -> Lied)] = []
        let fm = FileManager.default
        func datei(_ s: Spiel, _ i: Int, _ u: URL?) throws { guard let u, let b = try? Data(contentsOf: u) else { lied[s.rawValue].append("- -"); return }; let n = "gen/\(Self.kuerzel[s.rawValue])/music/\(i).ogg"; try schreib(n, Bytes(b)); lied[s.rawValue].append("\(n) \(n)") }
        func spur(_ ordner: String, _ n: Int) -> URL? {   // auch die Neuauflage von Steam, sie liegt neben den alten Daten
            let o = URL(filePath: ordner), z = String(format: "%02d", n)
            return [o, o.deletingLastPathComponent().appending(path: "rerelease/\(o.lastPathComponent)"), o.deletingLastPathComponent()].flatMap { p in ["track\(z).ogg", "\(z).ogg"].map { p.appending(path: "music/\($0)") } }.first { fm.fileExists(atPath: $0.path) }
        }
        for s in Spiel.allCases where daten.spiele.contains(s) { for (i, k) in Einstellungen.maps.filter({ $0.heimat == s }).enumerated() {
            if s == .turok, let t = turok2 as? TurokNeu {   // hier nach Welt gewählt, fremde Maps hören dieselben Stücke
                let n = t.lied(i), z = "gen/tk/music/\(n.replacingOccurrences(of: " ", with: "_")).ogg"; guard let b = try? Data(contentsOf: t.musik(n)) else { lied[s.rawValue].append("- -"); continue }
                if erledigt[z] == nil { erledigt[z] = z; try schreib(z, Bytes(b)) }; lied[s.rawValue].append("\(z) \(z)"); continue
            }
            if s == .q3, frei != nil { let n = "music/oa\(["01", "02", "06", "07", "08", "13"][i % 6]).ogg"; lied[s.rawValue].append("\(n) \(n)"); continue }   // für die Maps der anderen Spiele
            if ohne.contains(k.id) { lied[s.rawValue].append("- -"); continue }
            let e = Self.kuerzel[s.rawValue], n = "gen/\(e)/music/\(i)"; var noten: (() throws -> Lied)?
            switch s {
            case .q3: lied[s.rawValue].append(["q3dm6": "music/fla22k_02.wav music/fla22k_02.wav", "q3dm13": "music/fla22k_04_intro.wav music/fla22k_04_loop.wav", "q3ctf1": "music/fla22k_02.wav music/fla22k_02.wav", "q3ctf4": "music/fla22k_05.wav music/fla22k_05.wav"][k.id] ?? "music/sonic5.wav music/sonic5.wav")
            case .q1: let b = try p1.lies("maps/\(k.id).bsp"); try datei(s, i, spur(daten.q1, Q1Karte(b).eintraege().first.flatMap { Int($0["sounds"] ?? "") } ?? 4))   // DM2 nennt kein Stück
            case .q2: let b = try p2.lies("maps/\(k.id).bsp"); try datei(s, i, spur(daten.q2, Q2Karte(b) { _ in (64, 64) }.eintraege().first.flatMap { Int($0["sounds"] ?? "") } ?? 2))
            case .turok: try datei(s, i, spur(URL(filePath: daten.turok).deletingLastPathComponent().path, 2 + i))   // auch hier lag die Musik als Tonspur auf der CD
            case .hexen: try datei(s, i, hexen2.flatMap { p in (try? Q1Karte(p.lies("maps/\(k.id).bsp"), hexen: true))?.eintraege().first?["MIDI"] }.map { URL(filePath: daten.hexen).appending(path: "music/\($0).ogg") })   // die Map nennt ihr Stück
            case .et: guard let b = try? wolf?.lies("sound/music/menu_server.wav") else { lied[s.rawValue].append("- -"); continue }; let d = "gen/et/music/0.wav"; if i == 0 { try schreib(d, b) }; lied[s.rawValue].append("\(d) \(d)")   // das einzige Stück im Spiel
            case .ef: guard let b = try trek?.lies("sound/music/deathmatch/\(i == 0 ? "intro_" : "finalboss1").mp3") else { lied[s.rawValue].append("- -"); continue }; try schreibMP3(n, b); lied[s.rawValue].append("\(n).wav \(n).wav")   // beide Maps nennen dieselben zwei Stücke
            case .ut4: try datei(s, i, unreal4?.musik(unreal4?.lied(unreal4!.paket(k.datei)) ?? ""))
            case .doom: let nr = Int(k.id.dropFirst(3)) ?? 1, alle = w.teile.map(\.0).filter { $0.hasPrefix("D_") }; if alle.count >= nr, let g = try? w.lies("GENMIDI"), let m = try? w.lies(alle[nr - 1]) { noten = { try spieleFM(leseMus(m), doomBank(g)) } }
            case .duke: if let g = duke, let t = try? g.lies("D3DTIMBR.TMB"), let m = try? g.lies(Self.dukeLied(g.lies("USER.CON"), k.id)) { noten = { try spieleFM(leseMidi(m), dukeBank(t)) } }
            case .blood: if let g = blut, let t = try? g.lies("GMTIMBRE.TMB"), let m = try? g.lies(k.datei + ".MID") { noten = { try spieleFM(leseMidi(m), dukeBank(t)) } }
            case .hl:   // die CD hatte Musik, aber keine Deathmatch-Map nennt ein Stück. Bei Steam liegt sie als MP3 daneben
                let u = URL(filePath: daten.hl).appending(path: "media"), alle = ((try? fm.contentsOfDirectory(atPath: u.path)) ?? []).filter { $0.lowercased().hasSuffix(".mp3") }.sorted()
                guard alle.count > i, let b = try? Data(contentsOf: u.appending(path: alle[i])) else { lied[s.rawValue].append("- -"); continue }; try schreibMP3(n, Bytes(b)); lied[s.rawValue].append("\(n).wav \(n).wav")
            case .sin: let d = "gen/si/music/0"; if i == 0 { guard let w = try? sin1?.klang("music/dm/chemmix/chmcldm") else { lied[s.rawValue].append("- -"); continue }; try klang("si", "../music/0", w) }; lied[s.rawValue].append("\(d).wav \(d).wav")   // beide Maps nennen dasselbe Stück
            case .avp: break   // Die Musik lief als Spur von der CD
            case .blood2: break   // shortcut: Die Musik liegt als Noten für DirectMusic vor, einem Baukasten von Microsoft. Nötig ist ein eigenes Abspielprogramm dafür
            case .ut, .unreal:   // shortcut: Die Deathmatch-Maps von Unreal nennen kein Stück, darum vier feste aus dem Spiel. Ändern, sobald eine Map eines nennt
                if let u = s == .ut ? unreal : unreal1, let o = try u.musik(s == .ut ? u.lied(u.paket(k.datei)) ?? "" : ["Kran32", "Starseek", "Journey", "Nali"][i % 4]), let d = try? Bytes(Data(contentsOf: o)), let a = d.firstRange(of: Bytes("IMPM".utf8))?.lowerBound { noten = { try spieleIT(Array(d[a...])) } }
            case .deusex: if let u = dx1, let o = try u.musik(u.lied(u.paket(k.datei)) ?? ""), let d = try? Bytes(Data(contentsOf: o)), let a = d.firstRange(of: Bytes("IMPM".utf8))?.lowerBound { noten = { try spieleIT(Array(d[a...])) } }
            }
            if let noten { rechnen.append((n, noten)); lied[s.rawValue].append(n) } else if [.doom, .duke, .blood, .ut, .unreal, .blood2, .avp, .deusex].contains(s) { lied[s.rawValue].append("- -") }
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
        // shortcut: Ein Stück, das fehlt oder ein anderes Format hat (CTF-Coret: XM), ersetzt ein anderes derselben Ära. Eigener Spieler dafür, wenn mehr Maps es brauchen
        let stuecke = lied.map { $0.map { namen[$0] ?? $0 } }, klingt = stuecke.map { $0.filter { $0 != "- -" } }
        for s in Spiel.allCases { for (i, k) in Einstellungen.maps.filter({ $0.heimat == s }).enumerated() {
            try schreib("gen/\(k.id).mus", Bytes(stuecke.indices.map { e in let l = stuecke[e], v = klingt[e]; return (v.isEmpty ? "- -" : l[i % l.count] != "- -" ? l[i % l.count] : v[i % v.count]) + "\n" }.joined().utf8) + Bytes("\"\(k.titel)\"\n".utf8))
        } }
    }
    /// USER.CON nennt je Episode die Stücke der Reihe nach, über mehrere Zeilen: „music 1 stalker.mid dethtoll.mid …“
    static func dukeLied(_ con: Bytes, _ map: String) -> String {
        let z = map.compactMap(\.wholeNumberValue); guard z.count == 2 else { return "" }
        let w = String(decoding: con, as: UTF8.self).split(whereSeparator: \.isWhitespace); guard let a = w.indices.first(where: { w[$0] == "music" && $0 + 1 < w.count && w[$0 + 1] == "\(z[0])" }) else { return "" }
        let l = w[(a + 2)...].prefix { $0.lowercased().hasSuffix(".mid") }; return l.count >= z[1] ? l[l.startIndex + z[1] - 1].uppercased() : ""
    }

    /// Titelbilder für den Starter, aus den Dateien des Spielers: `titel/<Spiel>`, ein Ausschnitt im Format der Kachel. Fehlt eins, zeigt der Starter den gezeichneten Gang.
    func titelbilder(_ w: Wad, _ p1: Paks, _ p2: Paks) {
        /// `aus`: Ausschnitt x, y, Breite in Bildpunkten der Quelle, die Höhe folgt aus der Kachel. Was darüber hinausragt, wird schwarz.
        func setze(_ s: Spiel, _ aus: (Int, Int, Int), hell: Int = 1, _ farben: Bytes? = nil, _ b: () throws -> Bild) {
            guard let p = pal[Self.kuerzel[s.rawValue]], let b = try? b() else { return }; let farbe = farben ?? p   // ohne Palette fehlt das Spiel, dann nicht erst lesen
            let W = 328, H = 304; var z = Bytes("BM".utf8); z.le32(54 + W * H * 3); z.le32(0); z.le32(54); z.le32(40); z.le32(W); z.le32(H); z.le16(1); z.le16(24); for _ in 0..<6 { z.le32(0) }
            for y in (0..<H).reversed() { for x in 0..<W {   // Mittel über alle Bildpunkte darunter, beim Vergrößern bleibt es einer
                let x0 = aus.0 + x * aus.2 / W, x1 = max(x0 + 1, aus.0 + (x + 1) * aus.2 / W), y0 = aus.1 + y * aus.2 / W, y1 = max(y0 + 1, aus.1 + (y + 1) * aus.2 / W); var f = [0, 0, 0]
                for v in (y0..<y1).clamped(to: 0..<b.h) { for u in (x0..<x1).clamped(to: 0..<b.w) { let c = Int(b.px[v * b.w + u]); if c >= 0 { for i in 0..<3 { f[i] += Int(farbe[c * 3 + 2 - i]) } } } }
                for i in 0..<3 { z.append(UInt8(min(255, f[i] * hell / ((x1 - x0) * (y1 - y0))))) }
            } }
            try? schreib("titel/\(s.rawValue)", z)
        }
        func lmp(_ p: Paks, _ n: String) throws -> Bild { let l = try p.lies("gfx/\(n).lmp"); return try Bild(l.i32(0), l.i32(4), l.teil(8, l.i32(0) * l.i32(4))) }
        setze(.doom, (52, 0, 216)) {
            if let t = try? w.lies("TITLEPIC") { return doomBild(t).auf320 }
            var b = try doomBild(w.lies("BOSSBACK")).auf320; let l = try doomBild(w.lies("M_DOOM"))   // neuere Fassungen haben kein Titelbild in der WAD
            for y in 0..<l.h { for x in 0..<l.w where l.px[y * l.w + x] >= 0 { b.px[(y + 125) * b.w + x + (b.w - l.w) / 2] = l.px[y * l.w + x] } }; return b
        }
        setze(.q1, (54, 2, 212), hell: 2) { try lmp(p1, "conback") }
        setze(.q2, (46, 14, 228), hell: 3) { try pcx(p2.lies("pics/conback.pcx")) }
        if let b = try? (frei ?? Wolf(Wolf.pak(URL(filePath: daten.q3)))).lies("textures/sfx/logo512.jpg") { try? schreib("titel/\(Spiel.q3.rawValue)", b) }   // JPEG, das liest der Starter selbst
        setze(.ut, (297, 25, 420)) { try utMenue(unreal!) }; setze(.unreal, (297, 25, 420)) { try utMenue(unreal1!) }
        setze(.duke, (62, 0, 216), try? duke?.titelfarben()) { try duke!.bild(2493) }
        setze(.blood, (52, 0, 216)) { try blut!.bild(2046) }
        setze(.blood2, (150, 0, 340)) { try blut2!.pcx("SCREENS/TITLE.PCX", leer: nil) }
        setze(.avp, (90, -10, 360)) { try avp1!.rim("menus/aliensvpredator") }
        setze(.sin, (0, 0, 256)) { try sin1!.tga("pics/sin.tga") }
        setze(.deusex, (8, -22, 496)) { try dxTitel() }
        setze(.hl, (104, 0, 216)) { try halb!.schirm("loading") }
        setze(.ut4, (0, 0, 600)) { try unreal4!.bild("2K4Menus.loadingscreen1", bis: 1024) }
        setze(.turok, (0, 0, 260)) { turok2!.ressource("T2SOE_TRY2")! }
        setze(.hexen, (30, -12, 250)) { try lmp(hexen2!, "menu/conback") }
        if let wolf, let t = try? Wolf.tga(wolf.lies("ui/assets/et_logo.tga")) {
            var b = Bild(t.w, t.w * 304 / 328), o = max(0, (b.h - t.h) / 2 * t.w); b.px = b.px.map { _ in Unreal.farbe(92, 100, 84) }   // das Schild hat schwarze Schrift
            for i in 0..<t.w * t.h where t.px[i * 4 + 3] > 127 && o + i < b.px.count { b.px[o + i] = Unreal.farbe(Int(t.px[i * 4]), Int(t.px[i * 4 + 1]), Int(t.px[i * 4 + 2])) }
            setze(.et, (0, 0, t.w)) { b }
        }
        if let trek, let t = try? Wolf.dds(trek.lies("sysimg/menu/main/logo-words.dds")), let s = try? Wolf.dds(trek.lies("sysimg/menu/main/logo-star.dds")) {   // Schrift und Stern lagen auch im Menü übereinander
            var b = Bild(328, 304); for i in b.px.indices {
                let x = i % 328 + 92, y = i / 328 - 24; var c = V3(4, 6, 14)
                if y >= 0, y < 256 { for q in [s, t] { let o = (y * 512 + x) * 4, a = Float(q.px[o + 3]) / 255, f = V3(Float(q.px[o]), Float(q.px[o + 1]), Float(q.px[o + 2])); c = q.px[o + 3] > 0 && q.w == 512 ? c * (1 - a) + f * a : c } }
                b.px[i] = Unreal.farbe(Int(c.x), Int(c.y), Int(c.z))
            }
            setze(.ef, (0, 0, 328)) { b }
        }
    }
    /// Der Hintergrund des Menüs von Unreal und Unreal Tournament, zwölf Kacheln
    private func utMenue(_ u: Unreal) throws -> Bild {
        var z = Bild(1024, 768); for y in 0..<3 { for x in 0..<4 { let b = try u.bild("UMenu.Bg\(x + 1)\(y + 1)"); for i in 0..<min(256, b.h) { for j in 0..<min(256, b.w) { z.px[(y * 256 + i) * 1024 + x * 256 + j] = b.px[i * b.w + j] } } } }; return z
    }

    /// Was jedes Spiel beim Laden zeigte. „load“ füllt den Schirm im Format 4:3, der Rest liegt darauf.
    func ladebilder(_ w: Wad, _ p1: Paks, _ p2: Paks) throws {
        func lmp(_ n: String, _ p: Paks? = nil) throws -> Bild { let l = try (p ?? p1).lies("gfx/\(n).lmp"); return try Bild(l.i32(0), l.i32(4), l.teil(8, l.i32(0) * l.i32(4)), durchsichtig: 255) }
        func setze(_ e: String, _ n: String, _ b: () throws -> Bild) throws { if pal[e] != nil, var b = try? b() { b.links = 0; b.oben = 0; try bild(e, n, b, welt: false) } }   // fehlt ein Bild, bleibt der Schirm dort schwarz
        try setze("d", "load") { try doomBild(w.lies("INTERPIC")).auf320 }; try setze("d", "ENTER") { try doomBild(w.lies("WIENTER")) }
        for k in Einstellungen.maps where k.heimat == .doom { try setze("d", "n_\(k.id)") { try doomBild(w.lies(String(format: "CWILV%02d", (Int(k.id.dropFirst(3)) ?? 1) - 1))) } }
        try setze("q1", "load") { try lmp("conback") }; try setze("q1", "loading") { try lmp("loading") }
        try setze("q2", "load") { try pcx(p2.lies("pics/conback.pcx")) }; try setze("q2", "loading") { try pcx(p2.lies("pics/loading.pcx"), durchsichtig: 255) }
        try setze("duke", "load") { try duke!.bild(3281) }
        for c in Array(48...57) + Array(65...90) { try setze("duke", "titel\(c)") { try duke!.bild(c < 65 ? 2930 + c - 48 : 2940 + c - 65) } }   // die große rote Schrift
        try setze("ut", "load") { try utMenue(unreal!) }; try setze("u1", "load") { try utMenue(unreal1!) }
        try setze("bl", "load") { try blut!.bild(2049) }; try setze("hl", "load") { try halb!.schirm("loading") }; try setze("b2", "load") { try blut2!.pcx("INTERFACE/LOADSCREENS/LOADSCREEN.PCX", leer: nil) }; try setze("av", "load") { try avp1!.rim("menus/aliensvpredator") }; try setze("si", "load") { try sin1!.tga("pics/sin.tga") }; try setze("dx", "load") { try dxTitel() }
        try setze("h2", "load") { try lmp("castle", hexen2) }; try setze("h2", "loading") { try lmp("menu/loading", hexen2) }
        try setze("tk", "load") { turok2!.ressource("T2SOE_TRY2")! }
        for i in 0..<4 { try setze("u4", "load\(i)") { let b = try unreal4!.bild("2K4Menus.loadingscreen\(i + 1)", bis: 1024); var z = Bild(b.w, b.h * 3 / 4); z.px = Array(b.px[..<(z.w * z.h)]); return z } }
    }
}
