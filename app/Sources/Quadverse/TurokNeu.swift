import Foundation
#if canImport(simd)
import simd
#endif

/// Turok 2: Seeds of Evil, Remaster von Nightdive. Alles liegt in game.kpf, einem gewöhnlichen ZIP. Die Modelle tragen noch die Nummern der CD, Texturen und Klänge ihre Namen.
/// Nach außen dasselbe wie `Turok`, damit Figuren, Waffen und Waren nur einmal beschrieben sind.
final class TurokNeu: Turok {
    let kpf: Wolf, ordner: URL
    private let bilder: [String: [String]]   // Textur: ihre Bilder, bewegte haben mehrere
    private var leuchten: [String: Bool] = [:], stoffe2: [String: [String: Stoff]] = [:], ecken: [String: [Netz]] = [:], sammlung: Satz

    /// game.kpf im gewählten Ordner oder selbst gewählt. nil: Das ist die CD
    static func paket(_ u: URL) -> URL? {
        if u.pathExtension.lowercased() == "kpf" { return u }
        let k = u.appending(path: "game.kpf"); return FileManager.default.fileExists(atPath: k.path) ? k : nil
    }
    init(kpf u: URL) throws {
        ordner = u.deletingLastPathComponent(); kpf = try Wolf([(u, 0, Int(try FileManager.default.attributesOfItem(atPath: u.path)[.size] as? UInt64 ?? 0))], "tk", "Turok 2"); var z: [String: [String]] = [:]
        for p in kpf.inhalt.keys.filter({ $0.hasPrefix("textures/") && $0.hasSuffix(".png") }).sorted() {   // die Texturen im Ordner mp gibt es im Hauptordner gleich noch einmal oder gar nicht
            let t = p.split(separator: "/").map(String.init); guard t.count == 2 || t.count == 3 && t[1] == "mp" else { continue }
            if p.hasSuffix("_masked.png") { continue }; let (n, i) = Self.zerlegt(String(t.last!.dropLast(4))); if i == 0 || i == nil { if z[n] == nil || t.count == 2 { z[n] = [p] } } else if z[n]?.count == i, Wolf.ohneEndung(z[n]![0]).split(separator: "/").count == t.count { z[n]!.append(p) }
        }
        bilder = z; sammlung = Satz(modelle: [], bilder: z.keys.sorted().map { Bytes($0.utf8) }, karten: []); super.init()
    }
    /// „lava_03“: Textur „lava“, Bild 3
    private static func zerlegt(_ s: String) -> (String, Int?) { guard s.count > 3, s.dropLast(2).last == "_", let i = Int(s.suffix(2)) else { return (s, nil) }; return (String(s.dropLast(3)), i) }
    override func hat(_ n: String) -> Bool { kpf.hat(n) }
    override func lies(_ n: String) throws -> Bytes { try kpf.lies(n) }
    override func satz(_ n: String) throws -> Satz { sammlung }

    // MARK: Bilder

    private func png(_ p: String) throws -> (Int, Int, Bytes) { guard let b = HDPaket.png(try kpf.lies(p)) else { throw ImportFehler(text: "Turok 2: \(p) is damaged.") }; return b }
    private func name(_ s: Satz, _ i: Int) throws -> String { guard s.bilder.indices.contains(i) else { throw ImportFehler(text: "Turok 2: texture \(i) is missing.") }; return String(decoding: s.bilder[i], as: UTF8.self) }
    /// Bilder nur aus Helligkeit sind grau und zum Rand hin durchsichtig. Das erste einer Folge kann noch leer sein, darum das mittlere
    override func textur(_ s: Satz, _ i: Int) throws -> Textur {
        let n = try name(s, i), b = bilder[n]!
        if leuchten[n] == nil {
            let p = try png(b[b.count / 2]).2; var bunt = 0, halb = 0, klar = 0; let zahl = p.count / 4
            for j in stride(from: 0, to: p.count, by: 4) { let a = p[j + 3]; if max(p[j], p[j + 1], p[j + 2]) - min(p[j], p[j + 1], p[j + 2]) > 3 { bunt += 1 }; if a > 8, a < 248 { halb += 1 }; if a < 9 { klar += 1 } }
            leuchten[n] = bunt * 100 <= zahl && (halb * 50 > zahl || klar == zahl)
        }
        return Textur(name: n, bilder: b.count, leuchtet: leuchten[n]!)
    }
    /// Die Tabellen der Maps nennen die Texturen wie auf der CD: „lava*“ ist bewegt, „vine w/mask“ hat Löcher
    override func namen() -> [String: String] {
        var z: [String: String] = [:]
        for i in sammlung.bilder.indices { if let t = try? textur(sammlung, i), !t.leuchtet { let o = "game.kpf|\(i)"; z[t.name] = o; z[t.name + (t.bilder > 1 ? "*" : " w/mask")] = o } }
        return z
    }
    /// So viel feiner als auf der CD sind die Texturen der Tabellen. Im Paket steht die alte Größe nicht mehr, ohne sie wiederholte sich das Muster an der Wand zu selten.
    private static let feiner: [String: (Float, Float)] = {
        var z: [String: (Float, Float)] = ["armdoor": (2, 1), "bed2": (2, 1)]
        for n in "2-bar 2-flr-1 2-mblk-1 2-meat 2-mslb-2 2-pnl-1 2-rock-2 2-slb-32 2-stbrk 2-stslb 7-consa 7-dr2-t 7-fcut 7-srwl 7-tbar 7-wlowa 7-wmida 7-wocloa armbase armroof armsupp armwall bark02 base1 basebwll bloody boatmetl bridflr ceil1 chch-t-c churchy frontwd g-crate grave-do house8 jg-armor jg-plate ltgrnwod map01 map02 p-drdoor02 p-roof2 p-track pigdirt rdedge ry-rock shipflr stn swmpgras telport8 triwall3 triwall9 undrwtr".split(separator: " ") { z[String(n)] = (2, 2) }
        for n in ["cvgrnd01", "cvgrnd02", "plrim", "rockbbbb", "woodcrt"] { z[n] = (4, 4) }
        return z
    }()
    override func bild(_ s: Satz, _ i: Int, _ k: Int = 0, farbe: V3 = V3(1, 1, 1)) throws -> Bild {
        let t = try textur(s, i), b = bilder[t.name]!; guard b.indices.contains(k) else { throw ImportFehler(text: "Turok 2: picture \(k) of texture \(t.name) is missing.") }
        let (w, h, p) = try png(b[k]); var z = Bild(w, h)
        for j in z.px.indices {
            let r = Float(p[4 * j]), g = Float(p[4 * j + 1]), u = Float(p[4 * j + 2]), a = p[4 * j + 3]
            if t.leuchtet { let v = simd_min(farbe * (r * Float(a) / 255), V3(repeating: 255)); z.px[j] = Unreal.farbe(Int(v.x), Int(v.y), Int(v.z)) } else if a > 127 { z.px[j] = Unreal.farbe(Int(r) - 3, Int(g) - 3, Int(u) - 3) }
        }
        if let f = Self.feiner[t.name] { z.weltW /= f.0; z.weltH /= f.1 }; return z
    }

    // MARK: Modelle

    /// Material einer Fläche: Textur und die beiden Flaggen, die auch die CD kennt
    struct Stoff { var bild = -1, art = 0, farbe = 0xffffff }
    /// „materials/mp/mat_model0984/surf_984_00“ steht in materials/mp/mat_model0984.kmat
    func stoff(_ pfad: String) throws -> Stoff {
        let p = Wolf.sauber(pfad), i = p.lastIndex(of: "/") ?? p.startIndex, datei = p[..<i] + ".kmat", n = String(p[i...].dropFirst())
        if stoffe2[p[..<i].description] == nil {
            var z: [String: Stoff] = [:], akt = ""
            for l in String(decoding: try kpf.lies(String(datei)), as: UTF8.self).split(whereSeparator: \.isNewline) {
                let w = l.split(omittingEmptySubsequences: true) { $0 == " " || $0 == "\t" || $0 == "\"" }.map(String.init); guard let a = w.first else { continue }
                switch a {
                case "material": akt = w.count > 1 ? w[1].lowercased() : ""; z[akt] = Stoff()
                case "fullbright": z[akt]?.art |= 2
                case "param": if w.count > 3, w[1] == "uReflective", w[3] == "1" { z[akt]?.art |= 16 }
                case "color_diffuse": if w.count > 3 { let f = w[1...3].map { Int(((Float($0) ?? 1) * 255).rounded()) & 255 }; z[akt]?.farbe = f[0] | f[1] << 8 | f[2] << 16 }
                case "sampler":
                    guard w.count > 3, w[1] == "diffuse" else { continue }; let t = Self.zerlegt(String(Wolf.ohneEndung(w[3]).split(separator: "/").last ?? "")).0
                    if t.hasPrefix("tex"), t.count == 11, let f = Int(t.dropFirst(5), radix: 16) { z[akt]?.farbe = f } else { z[akt]?.bild = platz[t] ?? -1 }   // glatte Farbe als Textur, benannt wie auf der CD
                default: break
                }
            }
            stoffe2[p[..<i].description] = z
        }
        return stoffe2[p[..<i].description]?[n] ?? Stoff()
    }
    private lazy var platz = Dictionary(uniqueKeysWithValues: sammlung.bilder.enumerated().map { (String(decoding: $1, as: UTF8.self), $0) })
    /// Vor dem Auge haben die Waffen ein Skelett und einen Namen, alles andere eine Nummer
    private static let waffen = [1212: "War_Blade", 790: "Magnum_Pistol", 986: "Shotgun", 545: "Firestorm_Cannon", 909: "Plasma_Rifle", 974: "Scorpion_Launcher", 612: "Grenade_Launcher", 336: "Cerebral_Bore", 863: "Nuke", 987: "Shrapnel_Cannon", 563: "Flame_Thrower"]
    private static func puppe(_ m: Int, _ v: Int = 0) -> String? { m == 551 ? "mp/turok_and_friends" + (v > 0 ? String(format: "_%02d", v) : "") : waffen[m].map { "weapon_" + $0.lowercased() } }

    override func netze(_ s: Satz, _ m: Int, _ v: Int = 0) throws -> [Netz] { try netze(Self.puppe(m, v).map { "char/\($0).skinnedmesh" } ?? String(format: "models/mp/model%04d.staticmesh", m)) }
    func netze(_ datei: String) throws -> [Netz] {
        if let e = ecken[datei] { return e }
        let b = try kpf.lies(datei), kaputt = ImportFehler(text: "Turok 2: \(datei) is damaged."), puppe = datei.hasSuffix(".skinnedmesh"); var o = 28, aus: [Netz] = []
        func u32() throws -> Int { let v = b.i32(o); guard v >= 0, v < 1 << 20 else { throw kaputt }; o += 4; return v }
        func text() throws -> String { guard let e = b[min(o, b.count)...].firstIndex(of: 0) else { throw kaputt }; let s = b.name(o, e - o); o = e + 1; return s }
        func punkte() throws -> [(p: V3, st: (Float, Float), n: V3, knochen: Int)] {
            let n = try u32(), l = puppe ? 34 : 32; guard o + n * l <= b.count else { throw kaputt }; defer { o += n * l }
            return (0..<n).map { i in let q = o + i * l; return (b.vek(q), (b.f32(q + 12), 1 - b.f32(q + 16)), b.vek(q + 20), puppe ? b.u16(q + 32) : 0) }
        }
        if puppe { o = 31; let n = try u32(); for _ in 0..<n { o += 2 * (try u32()) }; o += 35 * n + 4; if try u32() == 1 { o += 22 }; o += 4 }
        let gemeinsam = puppe || b.i32(20) != 0
        let zahl = try u32(); if zahl == 0 { ecken[datei] = []; return [] }   // Platzhalter ohne Fläche
        for _ in 0..<zahl {
            let st = try stoff(try text()); var z = Netz(bild: st.bild, art: st.art, farbe: st.farbe, ecken: [], tri: [])
            if puppe { while o + 1 < b.count, b.u16(o) != 0xffff { z.tri.append(b.u16(o)); o += 2 }; o += 2 } else { let n = 3 * (try u32()); guard o + 2 * n <= b.count else { throw kaputt }; z.tri = (0..<n).map { b.u16(o + 2 * $0) }; o += 2 * n; if !gemeinsam { z.ecken = try punkte() } }
            aus.append(z)
        }
        if gemeinsam { let alle = try punkte(); for i in aus.indices {   // jede Fläche bekommt nur ihre eigenen Ecken
            var neu: [Int: Int] = [:]; for j in aus[i].tri.indices { let e = aus[i].tri[j]; guard alle.indices.contains(e) else { throw kaputt }; if neu[e] == nil { neu[e] = aus[i].ecken.count; aus[i].ecken.append(alle[e]) }; aus[i].tri[j] = neu[e]! }
        } }
        guard aus.allSatisfy({ n in n.tri.count % 3 == 0 && n.tri.allSatisfy { $0 < n.ecken.count } }) else { throw kaputt }
        aus.removeAll { $0.tri.isEmpty }; ecken[datei] = aus; return aus
    }

    // MARK: Bewegungen

    private var bewegt: [Int: (Bytes, [Int: Int], [Int])] = [:]
    /// Datei der Bewegungen, Ort jeder Nummer darin, Nummern der Reihe nach
    private func ablauf(_ m: Int) throws -> (Bytes, [Int: Int], [Int]) {
        if let a = bewegt[m] { return a }
        guard let n = Self.puppe(m) else { return ([], [:], []) }; let b = try kpf.lies("anims/\(n).anim"); var o = 8, z: [Int: Int] = [:], reihe: [Int] = []
        for _ in 0..<b.i32(4) {
            let w = (0..<7).map { b.i32(o + 4 * $0) }; guard o + 44 <= b.count, w[1...].allSatisfy({ 0..<1 << 16 ~= $0 }) else { throw ImportFehler(text: "Turok 2: the animations of model \(m) are damaged.") }
            if z[w[0]] == nil { z[w[0]] = o }; reihe.append(w[0]); o += 44 + 4 * w[2] + 28 * w[3] + w[1] * (4 + 12 * w[4] + 16 * w[5]) + 50 * w[6]
        }
        guard o <= b.count else { throw ImportFehler(text: "Turok 2: the animations of model \(m) are damaged.") }
        bewegt[m] = (b, z, reihe); return bewegt[m]!
    }
    override func folgen(_ s: Satz, _ m: Int) -> [Int] { (try? ablauf(m).2) ?? [] }
    override func folge(_ s: Satz, _ m: Int, _ nummer: Int) throws -> Folge {
        let kaputt = ImportFehler(text: "Turok 2: animation \(nummer) of model \(m) is missing."), (b, orte, _) = try ablauf(m); guard let k = orte[nummer], let puppe = Self.puppe(m) else { throw kaputt }
        let w = (0..<7).map { b.i32(k + 4 * $0) }, bilder = w[1], n = w[2], spuren = k + 44, ruhe = spuren + 4 * n, ort = ruhe + 28 * w[3] + 4 * bilder, dreh = ort + 12 * bilder * w[4]; guard bilder > 0, n > 0, w[3] >= n else { throw kaputt }
        func q(_ o: Int) -> simd_quatf { simd_quatf(ix: b.f32(o), iy: b.f32(o + 4), iz: b.f32(o + 8), r: b.f32(o + 12)).normalized }
        let lagen = (0..<bilder).map { f in (0..<n).map { i in
            let t = b.u16(spuren + 4 * i), r = b.u16(spuren + 4 * i + 2)   // 65535: Der Knochen ruht
            return Pose(q: r < w[5] ? q(dreh + 16 * (r * bilder + f)) : q(ruhe + 28 * i + 12), t: b.vek(t < w[4] ? ort + 12 * (t * bilder + f) : ruhe + 28 * i))
        } }
        let g = try kpf.lies("char/\(puppe).skinnedmesh"); var eltern = Array(repeating: -1, count: n), o = 35
        for i in 0..<min(n, g.i32(31)) { let c = g.i32(o); o += 4; guard c >= 0, o + 2 * c <= g.count else { throw kaputt }; for j in 0..<c { let e = g.u16(o + 2 * j); if eltern.indices.contains(e), e != i { eltern[e] = i } }; o += 2 * c }
        return Folge(lagen: lagen, eltern: eltern)
    }

    // MARK: Maps

    /// Eine Map des Remasters. Bauteile und Laufnetz wie auf der CD, dazu stehen hier Startplätze, Waren, Sprungfelder und Teleporter. Die Höhe zählt in z.
    struct Karte {
        var felder: [TurokKarte.Feld] = [], grund = V3(repeating: 0.2), dinge: [TurokKarte.Ding] = [], lampen: [TurokKarte.Lampe] = [], starts: [V3] = [], waren: [(String, V3)] = [], wege: [(von: V3, nach: V3, sprung: Bool)] = [], wasser: [(p: [V3], pegel: Float)] = [], eng: (von: V3, bis: V3)?, titel = ""
    }
    /// Nummern aus defs/common.txt. Waffen und Munition liegen dort, wo die Ära sie auf Maps aus Quake 3 findet
    private static let ware = [1701: "item_health_small", 1702: "item_health", 1703: "item_health_large", 1704: "item_health_mega", 2001: "ammo_bullets", 2002: "weapon_railgun", 2003: "ammo_bullets", 2004: "ammo_bullets", 2005: "ammo_bullets", 2007: "weapon_lightning", 2008: "weapon_shotgun", 2009: "weapon_shotgun",
        2010: "weapon_lightning", 2011: "weapon_plasmagun", 2014: "weapon_railgun", 2016: "weapon_grenadelauncher", 2017: "weapon_rocketlauncher", 2110: "weapon_lightning", 2112: "weapon_bfg", 2203: "ammo_slugs", 2401: "ammo_lightning", 2500: "ammo_bullets", 2501: "ammo_shells", 2502: "ammo_shells", 2503: "ammo_shells",
        2601: "ammo_cells", 2701: "ammo_slugs", 2704: "ammo_grenades", 2705: "ammo_rockets", 3010: "ammo_lightning"]
    func karte(_ datei: String) throws -> Karte {
        let b = try kpf.lies(datei), kaputt = ImportFehler(text: "Turok 2: map \(datei) is damaged."); var k = Karte(); k.titel = String(Wolf.ohneEndung(datei).split(separator: "/").last ?? "")
        if datei.lowercased().hasSuffix("marshes-5.map") { k.eng = (V3(362, 1740, -479), V3(422, 1856, -479)) }   // ein Mauerloch, schmaler als unser Spieler: dort hält nichts zwischen Knie und Kopf auf
        guard b.count > 44, b.i32(0) == 9 else { throw kaputt }
        func abschnitt(_ i: Int) throws -> [Bytes] { let a = b.i32(4 * i), e = b.i32(4 * i + 4); guard a >= 0, a <= e, e <= b.count else { throw kaputt }; return Self.kinder(Bytes(b[a..<e])) }
        func text(_ b: Bytes) -> String { b.count > 8 ? b.name(8, b.count - 8) : "" }
        func ding(_ m: String, _ x: Bytes, _ o: Int) {   // Ort, Maß, Drehung (erst um die Hochachse). Die CD zählt die Höhe in y: Achsen getauscht, Drehsinn umgekehrt
            func y(_ v: V3) -> V3 { V3(v.x, v.z, v.y) }; let w = x.vek(o + 24)
            let q = simd_quatf(angle: -w.x, axis: V3(0, 0, 1)) * simd_quatf(angle: -w.z, axis: V3(0, 1, 0)) * simd_quatf(angle: -w.y, axis: V3(1, 0, 0))
            k.dinge.append(.init(netze: { [unowned self] in try netze(Wolf.sauber(m)) }, ort: y(x.vek(o)), mass: y(x.vek(o + 12)), dreh: simd_quatf(ix: -q.vector.x, iy: -q.vector.z, iz: -q.vector.y, r: q.vector.w)))
        }
        // Laufnetz: Punkte, Bereiche, Dreiecke
        let n = try abschnitt(3); guard n.count > 2 else { throw kaputt }
        let punkte = Self.tabelle(n[0], verschraenkt: false).map { $0.vek(0) * TurokKarte.mass }, bereiche = Self.tabelle(n[1], verschraenkt: false), dreiecke = Self.tabelle(n[2], verschraenkt: false)
        guard bereiche.allSatisfy({ $0.count == 96 }), dreiecke.allSatisfy({ f in f.count == 18 && f.u16(0) < bereiche.count && (0..<3).allSatisfy { f.u16(4 + 2 * $0) < punkte.count } }) else { throw kaputt }
        k.felder = dreiecke.map { f in .init(p: (0..<3).map { punkte[f.u16(4 + 2 * $0)] }, steil: f[2] & 8 != 0, klettern: f[2] & 24 == 24, nachbar: [1, 2, 0].map { f.u16(10 + 2 * $0) }) }
        for (i, s) in bereiche.enumerated() {   // erstes Bit: Wasser bis zum Pegel. 0x1000: Sprungfeld mit Zielpunkt. 0x400000: Teleporter, sein Ziel ist ein Dreieck
            if s[0] & 1 != 0 { let h = s.f32(32) * TurokKarte.mass; k.wasser += dreiecke.indices.filter { dreiecke[$0].u16(0) == i }.map { (k.felder[$0].p, h) }.filter { p, h in h - p.map(\.z).min()! > 30 } }   // flachere Bäche sind nur gemalt
            let art = s.i32(4), f = dreiecke.indices.filter { dreiecke[$0].u16(0) == i }; guard art & 0x401000 != 0, !f.isEmpty else { continue }
            let von = f.map { k.felder[$0].mitte }.reduce(V3(), +) / Float(f.count), d = s.i32(76)
            if art & 0x1000 != 0 { k.wege.append((von, s.vek(40) * TurokKarte.mass, true)) } else if k.felder.indices.contains(d) { k.wege.append((von, k.felder[d].mitte, false)) }
        }
        for z in try abschnitt(5) { let q = Self.kinder(z); guard q.count > 1 else { continue }; for (x, m) in zip(Self.tabelle(q[0], verschraenkt: false), Self.kinder(q[1])) where x.count == 88 { ding(text(m), x, 0) } }
        for z in try abschnitt(6) {   // je Zelle ein Ding mit seinen Eigenschaften als Text
            let q = Self.kinder(z); guard q.count > 1, let x = Self.tabelle(q[0], verschraenkt: false).first, x.count == 48 else { continue }; var e: [String: [String: String]] = [:]
            for c in Self.kinder(q[1]) { let d = Self.kinder(c); guard let n = d.first else { continue }; let v = d.count > 1 ? Self.kinder(d[1]).map(text) : []; e[text(n)] = Dictionary(stride(from: 0, to: v.count - 1, by: 2).map { (v[$0], v[$0 + 1]) }) { a, _ in a } }
            func vek(_ s: String?) -> V3? { let w = (s ?? "").split(separator: " ").compactMap { Float($0) }; return w.count == 3 ? V3(w[0], w[1], w[2]) : nil }
            let ort = x.vek(4) * TurokKarte.mass; if x.i32(0) == 1120 { k.starts.append(ort) }
            if let g = vek(e["kexSunLightComponent"]?["ambience"]) { k.grund = g }
            if let l = e["kexLightComponent"], let a = vek(l["bounds_min"]), let b = vek(l["bounds_max"]), let f = vek(l["color"]), simd_reduce_min(b - a) > 0 { k.lampen.append(.init(ort: (a + b) / 2 * TurokKarte.mass, weite: (b - a) / 2 * TurokKarte.mass, farbe: f * (Float(l["brightness"] ?? "") ?? 1) * 0.06)) }
            if let m = e["kexStaticMeshComponent"]?["mesh"] { ding(m, x, 4) }
            if let w = Int(e["kexGeneratorComponent"]?["singleObjectType"] ?? "").flatMap({ Self.ware[$0] }) { k.waren.append((w, ort)) }
        }
        guard !k.felder.isEmpty, !k.dinge.isEmpty else { throw kaputt }; return k
    }

    // MARK: Schrift und Titelbild

    /// Schuppenhaut und Schriftzug des Hauptmenüs, zusammengesetzt wie der Startbildschirm der CD
    override func ressource(_ name: String) -> Bild? {
        guard name == "T2SOE_TRY2", let grund = try? png("gfx/titleback.png"), let zug = try? png("gfx/turok2logo.png") else { return nil }; var z = Bild(640, 480)
        func flaeche(_ b: (Int, Int, Bytes), _ x: Float, _ y: Float, _ d: Float) -> SIMD4<Float> {   // Mittel über d mal d Bildpunkte
            let x0 = Int(x), y0 = Int(y), n = max(1, Int(d.rounded(.up))); var s = SIMD4<Float>(), k: Float = 0
            for j in stride(from: y0, to: min(b.1, y0 + n), by: 1) { for i in stride(from: x0, to: min(b.0, x0 + n), by: 1) { let o = 4 * (j * b.0 + i), a = Float(b.2[o + 3]) / 255; s += SIMD4(Float(b.2[o]) * a, Float(b.2[o + 1]) * a, Float(b.2[o + 2]) * a, a); k += 1 } }
            return k > 0 ? s / k : SIMD4()
        }
        let d = Float(grund.0) / 640, e = Float(zug.0) / 250   // der Schriftzug passt in die Kachel des Starters
        for i in z.px.indices { let x = Float(i % 640), y = Float(i / 640), g = flaeche(grund, x * d, y * d, d), l = x < 250 ? flaeche(zug, x * e, (y + 24) * e, e) : SIMD4(), c = g * (1 - l.w) + l; z.px[i] = Unreal.farbe(Int(c.x), Int(c.y), Int(c.z)) }
        return z
    }
    /// bigfont.kfont: je Zeile Zeichen und Ausschnitt. Auch hier gibt es nur Großbuchstaben
    override func schrift() -> [(Int, Bild)] {
        guard let f = try? kpf.lies("fonts/bigfont.kfont"), let (bw, bh, p) = try? png("fonts/bigfont.png") else { return [] }
        return String(decoding: f, as: UTF8.self).split(whereSeparator: \.isNewline).compactMap { l in
            let w = l.split(whereSeparator: \.isWhitespace).prefix(5).compactMap { Int($0) }; guard w.count == 5, 33..<127 ~= w[0], w[0] != 62, w[1] >= 0, w[2] >= 0, w[3] > 0, w[4] > 0, w[1] + w[3] <= bw, w[2] + w[4] <= bh else { return nil }
            let sp = (0..<w[3]).filter { s in (0..<w[4]).contains { p[4 * ((w[2] + $0) * bw + w[1] + s) + 3] > 40 } }; guard let a = sp.first, let e = sp.last else { return nil }
            var z = Bild(e - a + 3, w[4]); for y in 0..<w[4] { for x in a...e { let o = 4 * ((w[2] + y) * bw + w[1] + x), h = Int(p[o + 3]); z.px[y * z.w + x - a] = Unreal.farbe(Int(p[o]) * h / 255, Int(p[o + 1]) * h / 255, Int(p[o + 2]) * h / 255) } }
            return (w[0] == 60 ? 34 : w[0], z)   // unter < und > liegen Anführungszeichen
        }
    }

    // MARK: Klang

    /// Klänge der CD, die Quadverse braucht, unter ihrem Namen im Remaster. Zugeordnet über die Namen in t2snd.spc, 47 auch am Verlauf der Welle bestätigt. 551 (Firestorm Cannon) ist doppelt so lang wie auf der CD, läuft im Spiel aber als Schleife
    private static let klaenge: [Int: String] = [4: "pump1", 8: "swoosh2", 9: "swshqck3", 10: "swoosh4", 18: "riflmix1", 19: "shtgnmx1", 23: "gatmxof", 26: "pfmlnch10", 27: "flamegas", 28: "grnlnch2", 30: "xplomed1", 31: "xplomed2", 38: "pump2", 62: "flmthrw2", 95: "bultmtl1", 103: "cerbfir1", 104: "cerebalbore2", 120: "cdpwrup1",
        159: "under1a", 160: "under2b", 161: "watersplash", 162: "scplnch1", 168: "prtsqsh1", 174: "health1", 184: "death1", 185: "death2", 186: "deathexplode", 192: "deathimpaled", 208: "flinch01", 209: "flinch02", 210: "flinch04", 211: "flinch06", 213: "impact1", 218: "jump", 479: "blastoff", 480: "pickupspawn02f", 491: "pickupmix01", 520: "waterfall1", 522: "windloopa2",
        523: "groundstep10", 524: "groundstep12", 527: "stonestep04", 528: "stonestep10", 546: "newwarpmix01", 550: "boreseeklp1", 551: "firestormemultimix01b", 552: "razorwindmix03", 556: "magmultimix01", 573: "generatorloop01", 576: "forcefield01", 606: "naladeathshort06", 607: "naladeathshort07", 608: "nalaflinch03", 609: "nalaflinch04", 702: "razorimpactmetal", 703: "razorimpactstone",
        716: "nuclearexplosionmix01", 717: "nukefiremix02b", 731: "adclm002", 733: "adflc002", 734: "adflc003", 770: "shredderimpactmix01", 789: "liftstartloop01", 790: "liftstop", 792: "cavedrip01", 811: "metaldoorslam", 865: "door1", 888: "buttonopen", 889: "enemycloak", 895: "electricalzap02", 899: "energyimpactmix01", 908: "metalfoot01b", 909: "metalfoot02", 910: "metalfoot04"]
    override func klang(_ i: Int) throws -> ([Float], Int) { guard let n = Self.klaenge[i] else { throw ImportFehler(text: "Turok 2: sound \(i) is missing.") }; return try leseWav(kpf.lies("sounds/waves/\(n).wav")) }
    override var zahlDerKlaenge: Int { Self.klaenge.count }
    /// Stücke für die Maps von Turok 2, in der Reihenfolge von Einstellungen.maps
    func lied(_ i: Int) -> String { let n = ["hive of the mantids", "death marshes", "lair of the blind ones", "lightship", "port of adia", "river of souls", "river of souls", "port of adia", "death marshes"]; return n[i % n.count] }
    func musik(_ n: String) -> URL { ordner.appending(path: "music/n64/\(n).ogg") }
}
private extension Bytes { func vek(_ o: Int) -> V3 { V3(f32(o), f32(o + 4), f32(o + 8)) } }
