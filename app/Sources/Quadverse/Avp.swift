import Foundation
#if canImport(simd)
import simd
#endif

/// Die Dateien von Aliens versus Predator (Rebellion, 1999, auch die Gold und die Classic Edition): Archive FFL mit Bildern (RIM, das IFF des Amiga) und Klängen, daneben Modelle und Maps als RIF. Aus den Maps kommen nur die Waren.
final class Avp {
    private var ort: [String: (URL, Int, Int)] = [:], rifs: [String: URL] = [:], tafeln: [String: Bild] = [:]
    /// Millimeter je Einheit: 32, so ist ein Marine 56 Einheiten groß wie sein Treffkasten und passt durch die Türen
    static let mass: Float = 1 / 32
    static let kaputt = ImportFehler(text: "Aliens versus Predator: a file is damaged.")

    init(_ ordner: URL) throws {
        let fm = FileManager.default, da = try fm.contentsOfDirectory(at: ordner, includingPropertiesForKeys: nil)
        func inhalt(_ n: String) throws -> [URL] { guard let u = da.first(where: { $0.lastPathComponent.lowercased() == n }) else { throw ImportFehler(text: "\(n) is missing. Please choose the folder with avp_huds, avp_rifs and fastfile.") }; return try fm.contentsOfDirectory(at: u, includingPropertiesForKeys: nil).sorted { $0.path < $1.path } }
        for n in ["avp_huds", "avp_rifs"] { for u in try inhalt(n) where u.pathExtension.lowercased() == "rif" { rifs[u.deletingPathExtension().lastPathComponent.lowercased()] = u } }
        for u in try inhalt("fastfile") where u.pathExtension.lowercased() == "ffl" {
            guard let k = stueck(u, 0, 20) else { continue }
            if k.name(0, 4) == "RFFL" {
                let n = k.i32(12); guard n >= 0, n < 1 << 24, let v = stueck(u, 20, n) else { throw Self.kaputt }; var s = Strom(v)
                for _ in 0..<(try s.voll(k.i32(8), 12)) { let a = s.i32(), l = s.i32(), t = s.o; while s.o < v.count, v[s.o] != 0 { s.o += 1 }; ort[v.name(t, s.o - t).lowercased().replacing("\\", with: "/")] = (u, 20 + n + a, l); s.o = t + (s.o - t) / 4 * 4 + 4 }
            } else if u.lastPathComponent.lowercased() == "common.ffl", let b = try? Bytes(Data(contentsOf: u)) {   // die Klänge, die immer geladen sind: Nummer, Name, WAV
                var o = 0
                while o + 2 < b.count, b.u16(o) != 0xffff { guard let e = b[(o + 2)...].firstIndex(of: 0), b.name(e + 1, 4) == "RIFF" else { break }; let l = 8 + max(0, b.i32(e + 5)); ort["common/" + b.name(o + 2, e - o - 2).lowercased()] = (u, e + 1, l); o = e + 1 + l }
            }
        }
    }
    func hat(_ n: String) -> Bool { ort[n] != nil }
    func hatRif(_ n: String) -> Bool { rifs[n.lowercased()] != nil }
    func lies(_ n: String) throws -> Bytes { guard let (u, a, l) = ort[n], let b = stueck(u, a, l) else { throw ImportFehler(text: "Aliens versus Predator: \(n) is missing.") }; return b }
    func klang(_ n: String) throws -> ([Float], Int) { try leseWav(lies((n.contains("/") ? "sound/" : "common/") + n + ".wav")) }
    /// Ein Geräusch der Umgebung nach seinem Dateinamen, die Ordner heißen nach den Leveln
    func umgebung(_ n: String) -> String? { let n = "/" + n.lowercased(); return ort.keys.filter { $0.hasPrefix("sound/") && $0.hasSuffix(n) }.min() }
    func rif(_ n: String) throws -> Rif { guard let u = rifs[n.lowercased()] else { throw ImportFehler(text: "Aliens versus Predator: \(n).rif is missing.") }; return try Rif(Bytes(Data(contentsOf: u))) }

    /// Bild aus den Archiven. `loch`: Farbe 0 ist durchsichtig, so stanzt das Original Gitter und Schilder aus
    func rim(_ n: String, loch: Bool = false) throws -> Bild {
        let schluessel = n + (loch ? "|" : ""); if let b = tafeln[schluessel] { return b }
        let b = try lies("graphics/" + n + ".rim"); var teile: [String: (Int, Int)] = [:]
        func gross(_ o: Int) -> Int { b.indices.contains(o + 3) ? Int(b[o]) << 24 | Int(b[o + 1]) << 16 | Int(b[o + 2]) << 8 | Int(b[o + 3]) : 0 }
        func geh(_ von: Int, _ bis: Int, _ tiefe: Int) { var o = von; while o + 8 <= bis, tiefe < 8 { let t = b.name(o, 4), l = gross(o + 4), e = min(bis, o + 8 + l); if ["FORM", "LIST", "PROP", "CAT "].contains(t) { geh(o + 12, e, tiefe + 1) } else if teile[t] == nil { teile[t] = (o + 8, e) }; o += 8 + l + l % 2 } }
        geh(0, b.count, 0); guard let k = teile["BMHD"]?.0, let f = teile["CMAP"], let d = teile["BODY"], k + 14 <= b.count else { throw Self.kaputt }
        let w = gross(k) >> 16, h = gross(k) & 0xffff, ebenen = Int(b[k + 8]), alle = ebenen + (b[k + 9] == 1 ? 1 : 0); guard w > 0, h > 0, w <= 1024, h <= 1024, 1...8 ~= ebenen, b[k + 10] < 2 else { throw Self.kaputt }
        var reihe = (w + 15) / 16 * 2, daten = Bytes(); let voll = reihe * alle * h
        if b[k + 10] == 0 { daten = Bytes(b[d.0..<d.1]) } else { var o = d.0; while o < d.1, daten.count < voll { let c = Int(b[o]); o += 1; if c < 128 { let e = min(d.1, o + c + 1); daten += b[o..<e]; o = e } else if c > 128, o < d.1 { daten += Bytes(repeating: b[o], count: 257 - c); o += 1 } } }
        if daten.count < voll { reihe = (w + 7) / 8 }; guard daten.count >= reihe * alle * h else { throw Self.kaputt }   // manche Reihen sind nicht auf gerade Längen aufgefüllt
        var z = Bild(w, h)
        for y in 0..<h { for x in 0..<w { var i = 0; for e in 0..<ebenen { i |= Int(daten[(y * alle + e) * reihe + x >> 3] >> UInt8(7 - x & 7) & 1) << e }; if loch, i == 0 { continue }; let p = f.0 + 3 * i; z.px[y * w + x] = p + 2 < f.1 ? Unreal.farbe(Int(b[p]), Int(b[p + 1]), Int(b[p + 2])) : 0 } }
        tafeln[schluessel] = z; return z
    }
}

/// Formen aus Vielecken, Dinge, die sie aufstellen, und Gelenke mit Bewegungen. Maße in Millimetern, x nach rechts, y nach unten, z nach vorn.
struct Rif {
    struct Flaeche { let bild: String?, flags: Int, v: [Int], st: [SIMD2<Float>] }
    struct Form { var ecken: [V3] = [], flaechen: [Flaeche] = [] }
    struct Ding { let name: String, lage: Pose, form: Int }
    struct Folge { let dauer: Float, bilder: [(zeit: Float, lage: Pose)] }
    struct Knoten { var name = "", kinder: [Knoten] = [], folgen: [Int: Folge] = [:] }
    private(set) var formen: [Int: Form] = [:], dinge: [Ding] = [], figuren: [String: Knoten] = [:]

    /// Das Paket ist nach Huffman verkürzt: elf Zahlen sagen, wie viele Zeichen je Länge es gibt
    private static func auspacken(_ b: Bytes) throws -> Bytes {
        guard b.name(0, 8) == "REBCRIF1" else { return b }
        let voll = b.i32(12); guard b.count > 316, voll > 0, voll < 1 << 27 else { throw Avp.kaputt }
        let zeichen = [256] + b[60..<316].map(Int.init); var laengen: [Int] = []; for l in (1...11).reversed() { let n = b.i32(12 + 4 * l); guard n >= 0, laengen.count + n <= 257 else { throw Avp.kaputt }; laengen += Array(repeating: l, count: n) }
        var tafel = [(Int, Int)](repeating: (0, 0), count: 2048), code = 0, vorher = 0
        for i in laengen.indices.sorted(by: { (laengen[$0], -$0) < (laengen[$1], -$1) }) {
            let l = laengen[i]; code <<= l - vorher; vorher = l; var r = 0; for k in 0..<l where code >> k & 1 == 1 { r |= 1 << (l - 1 - k) }; code += 1
            for k in stride(from: r, to: 2048, by: 1 << l) { tafel[k] = (l, zeichen[i]) }
        }
        var z = Bytes(); z.reserveCapacity(voll); var speicher = 0, n = 0, o = 316
        while z.count < voll { while n < 11 { speicher |= (o < b.count ? Int(b[o]) : 0) << n; o += 1; n += 8 }; let (l, s) = tafel[speicher & 2047]; guard l > 0, o < b.count + 8 else { throw Avp.kaputt }; if s == 256 { break }; speicher >>= l; n -= l; z.append(UInt8(s)) }
        return z
    }

    init(_ datei: Bytes) throws {
        let b = try Self.auspacken(datei); typealias Stueck = (art: String, von: Int, bis: Int)
        func teile(_ von: Int, _ bis: Int) throws -> [Stueck] { var o = von, z: [Stueck] = []; while o + 12 <= bis { let l = b.i32(o + 8); guard l >= 12, o + l <= bis else { throw Avp.kaputt }; z.append((b.name(o, 8), o + 12, o + l)); o += l }; return z }
        func text(_ von: Int, _ bis: Int) -> String { String(decoding: b[min(von, bis)..<bis].prefix { $0 != 0 }, as: UTF8.self) }
        func punkt(_ s: inout Strom) -> V3 { V3(Float(s.i32()), Float(s.i32()), Float(s.i32())) }
        func dreh(_ s: inout Strom) -> simd_quatf { let q = SIMD4(s.f(), s.f(), s.f(), s.f()); return simd_dot(q, q) > 0 ? simd_quatf(vector: q).normalized : Pose().q }
        func namen(_ t: Stueck) throws -> [Int: String] {
            var s = Strom(b, t.von), z: [Int: String] = [:]
            for _ in 0..<(try s.voll(s.i32(), 24)) { let nr = b.i32(s.o + 4), a = s.o + 20; var e = a; while e < t.bis, b[e] != 0 { e += 1 }; z[nr] = text(a, e).lowercased().replacing("\\", with: "/").replacing(".rim", with: ""); s.o = a + (e - a) / 4 * 4 + 4 }
            return z
        }
        guard let kopf = try teile(0, b.count).first(where: { $0.art == "REBINFF2" }) else { throw Avp.kaputt }
        let oben = try teile(kopf.von, kopf.bis); var stoffe: [Int: String] = [:]
        for t in oben where t.art == "REBENVDT" { for u in try teile(t.von, t.bis) {
            if u.art == "BMPNAMES" { stoffe = try namen(u) }
        } }
        for t in oben where t.art == "REBSHAPE" {
            let c = Dictionary(try teile(t.von, t.bis).map { ($0.art, $0) }) { a, _ in a }; guard let k = c["SHPHEAD1"], let v = c["SHPRAWVT"], let p = c["SHPPOLYS"] else { continue }
            var f = Form(), s = Strom(b, v.von), st: [[SIMD2<Float>]] = [], bilder = stoffe
            for _ in 0..<(v.bis - v.von) / 12 { f.ecken.append(punkt(&s)) }
            if let u = c["SHPUVCRD"] { s.o = u.von; for _ in 0..<(try s.voll(s.i32(), 4)) { st.append((0..<(try s.voll(s.i32(), 8))).map { _ in SIMD2(s.f(), s.f()) }) } }
            if let e = c["SHPEXTFL"], let l = try teile(e.von, e.bis).first(where: { $0.art == "BMPLSTST" }) { bilder = try namen(l) }   // Dinge aus anderen Dateien zählen ihre Bilder selbst
            for o in stride(from: p.von, to: p.bis - 35, by: 36) {
                let art = b.i32(o), farbe = b.i32(o + 12), i = farbe >> 16 & 0xffff, ecken = (0..<5).map { b.i32(o + 16 + 4 * $0) }.filter { $0 >= 0 }
                guard ecken.count >= 3, ecken.allSatisfy({ $0 < f.ecken.count }), [5, 6, 7, 24].contains(art), i < st.count, st[i].count >= ecken.count else { continue }
                f.flaechen.append(Flaeche(bild: bilder[farbe & 0x7fff], flags: b.i32(o + 8) & 0xffff, v: ecken, st: st[i]))
            }
            formen[b.i32(k.von + 20)] = f
        }
        for t in oben where t.art == "RBOBJECT" {
            let c = try teile(t.von, t.bis); guard let k = c.first(where: { $0.art == "OBJHEAD1" }), k.bis - k.von > 60 else { continue }; var s = Strom(b, k.von + 20); let p = punkt(&s), q = dreh(&s), form = b.i32(k.von + 56)
            dinge.append(Ding(name: text(k.von + 60, k.bis), lage: Pose(q: q, t: p), form: form))
        }
        func knoten(_ t: Stueck, _ tiefe: Int) throws -> Knoten {
            var z = Knoten(); guard tiefe < 40 else { throw Avp.kaputt }
            for u in try teile(t.von, t.bis) {
                if u.art == "OBJHIERD" { z.name = text(u.von + 4, u.bis) } else if u.art == "OBJCHIER" { z.kinder.append(try knoten(u, tiefe + 1)) }
                if u.art == "OBANALLS" { var s = Strom(b, u.von); for _ in 0..<(try s.voll(s.i32(), 16)) {
                    let n = s.i32(), a = s.i32(), c = s.i32(), dauer = Float(s.i32()), bilder = (0..<(try s.voll(n, 36))).map { _ -> (zeit: Float, lage: Pose) in let q = dreh(&s), t = punkt(&s), zeit = Float(s.i32()) / 65536; s.o += 4; return (zeit, Pose(q: q, t: t)) }
                    z.folgen[a << 8 | c & 255] = Folge(dauer: dauer, bilder: bilder)
                } }
            }
            return z
        }
        for t in oben where t.art == "OBJCHIER" { let c = try teile(t.von, t.bis); if let n = c.first(where: { $0.art == "OBHIERNM" }), let w = c.first(where: { $0.art == "OBJCHIER" }) { figuren[text(n.von, n.bis)] = try knoten(w, 0) } }
    }

    /// Lage aller Gelenke einer Figur. `t` von 0 bis 1 über die ganze Bewegung, `kreis`: danach geht sie von vorn los
    func lagen(_ figur: String, _ art: Int, _ folge: Int, _ t: Float, kreis: Bool = false) throws -> [String: Pose] {
        guard let w = figuren[figur] else { throw ImportFehler(text: "Aliens versus Predator: the figure \(figur) is missing.") }; var z: [String: Pose] = [:]
        func geh(_ k: Knoten, _ eltern: Pose) {
            var p = Pose()
            if let b = k.folgen[art << 8 | folge]?.bilder, !b.isEmpty {
                let i = max(0, (b.firstIndex { $0.zeit > t } ?? b.count) - 1), letztes = i + 1 >= b.count, n = letztes ? kreis ? 0 : i : i + 1, weit = (letztes ? 1 : b[n].zeit) - b[i].zeit, a = weit > 0 ? min(1, max(0, (t - b[i].zeit) / weit)) : 0
                p = Pose(q: simd_slerp(b[i].lage.q, b[n].lage.q, a), t: b[i].lage.t + (b[n].lage.t - b[i].lage.t) * a)
            }
            let hier = eltern * p; z[k.name] = hier; for c in k.kinder { geh(c, hier) }
        }
        geh(w, Pose()); return z
    }
    /// Name jedes Gelenks und seines Elternteils
    func eltern(_ figur: String) -> [(String, String)] { var z: [(String, String)] = []; func geh(_ k: Knoten, _ e: String) { z.append((k.name, e)); for c in k.kinder { geh(c, k.name) } }; if let w = figuren[figur] { geh(w, "") }; return z }

    /// Achsen von Quake: vorn, links, oben
    static func quake(_ p: V3) -> V3 { V3(p.z, -p.x, -p.y) }
    /// Fertiges Modell aus den Formen, die an den Gelenken hängen: je Bild der Texturen eine Fläche, `ort` rechnet in die Maße von Quake um
    func modell(_ teile: [String], _ bilder: [[String: Pose]], haut: (String) -> String, _ ort: (V3) -> V3) -> Modell {
        let form = Dictionary(dinge.map { ($0.name, $0.form) }) { a, _ in a }; var z: [String: (flaeche: Modell.Flaeche, platz: [String: Int])] = [:], folge: [String] = []
        for n in teile { guard let f = form[n].flatMap({ formen[$0] }) else { continue }
            let lage = bilder.map { b in b[n].map { p in f.ecken.map { ort(p.act($0)) } } }
            for x in f.flaechen { guard let b = x.bild else { continue }; if z[b] == nil { z[b] = (.init(shader: haut(b), bilder: bilder.map { _ in [] }), [:]); folge.append(b) }
                let nr = x.v.enumerated().map { i, v -> Int in
                    let k = "\(n) \(v) \(x.st[i])"; if let p = z[b]!.platz[k] { return p }; let p = z[b]!.flaeche.st.count; z[b]!.platz[k] = p; z[b]!.flaeche.st.append((x.st[i].x / 128, x.st[i].y / 128))
                    for j in bilder.indices { z[b]!.flaeche.bilder[j].append(lage[j]?[v] ?? V3(-200, 0, 0)) }; return p }   // fehlt ein Teil in einem Bild, liegt es hinter dem Auge
                for i in 1..<(nr.count - 1) { z[b]!.flaeche.tri += [nr[0], nr[i], nr[i + 1]] }
            }
        }
        return Modell(flaechen: folge.map { z[$0]!.flaeche })
    }
}

extension Importer {
    /// Predator und Marine, ihre Waffen, Waren, Anzeige und Klänge aus Aliens versus Predator. Die Dateien heißen wie bei UT2004.
    func avp(_ g: Avp) throws {
        // Der Sternenhimmel aus dem Menü, ohne die Nebel: So sieht man an den Kanten des Himmels keine Naht
        let nacht = try g.rim("menus/starfield"); var himmel = Bild(360, 360)
        for y in 0..<360 { for x in 0..<360 { let c = max(0, Int(nacht.px[(y + 60) * nacht.w + x + 140])) * 3, f = (0..<3).map { max(0, Int(Unreal.palette[c + $0]) - 110) * 7 / 4 }; himmel.px[y * 360 + x] = Unreal.farbe(f[0], f[1], f[2]) } }
        for s in ["rt", "lf", "bk", "ft", "up", "dn"] { try schreib("gen/env/avsky_\(s).tga", himmel.tga(Unreal.palette, mal: 1).0) }
        let e = "av", kurz = { (b: String) in String(b.split(separator: "/").last ?? "").replacing(" ", with: "_") }
        func haut(_ b: String) -> String { "gen/av/" + kurz(b) }
        func dazu(_ name: String, _ m: Modell, _ r: Rif, art: String = "", ton: V3? = nil) throws {
            guard let f = m.flaechen.first, !f.tri.isEmpty, m.anzahl > 0 else { throw ImportFehler(text: "Aliens versus Predator: model \(name) is empty.") }
            let bilder = Set(r.formen.values.flatMap { $0.flaechen.compactMap(\.bild) }).sorted()
            try modell(e, name, m, m.flaechen.compactMap { f in try bilder.first { haut($0) + art == f.shader }.map { b in var h = try g.rim(b); if let t = ton { h.px = h.px.map { c in let c = Int(c); return Unreal.farbe(min(255, Int(Float((c >> 10) << 3) * t.x)), min(255, Int(Float((c >> 5 & 31) << 3) * t.y)), min(255, Int(Float((c & 31) << 3) * t.z))) } }; return (f.shader, h) } })
        }

        // Figur: Die erste und die dritte sind Predatoren, sie unterscheiden sich in der Farbe. Die zweite ist der Marine, siehe avpMarine. Reihenfolge und Anzahl der Bilder stehen in Importer.figur
        let r = try g.rif("hnpcpredator"), basis = "pred + pistol", waffenteil = { (n: String) in n.lowercased().hasPrefix("pistol") || n == "dum flash" }, koerper = r.eltern(basis).map(\.0).filter { !waffenteil($0) }
        var lagen: [[String: Pose]] = []; let stand = try r.lagen(basis, 13, 0, 0)
        func rund(_ a: Int, _ f: Int, _ n: Int, zurueck: Bool = false) throws { for i in 0..<n { lagen.append(try r.lagen(basis, a, f, Float(zurueck ? n - i : i) / Float(n), kreis: true)) } }
        func einmal(_ figur: String, _ a: Int, _ f: Int, _ n: Int) throws { for i in 0..<n { lagen.append(stand.merging(try r.lagen(figur, a, f, Float(i) / Float(n - 1))) { _, neu in neu }) } }
        try rund(13, 0, 7); try rund(11, 0, 6); try rund(11, 3, 6); try rund(13, 3, 3); lagen.append(try r.lagen(basis, 13, 2, 0.4)); lagen.append(try r.lagen(basis, 13, 10, 0.4)); try rund(11, 0, 6, zurueck: true); try rund(11, 0, 6); try rund(11, 0, 6); try rund(12, 0, 6); lagen.append(try r.lagen(basis, 14, 0, 0))
        try einmal(basis, 13, 1, 13); try einmal("Template", 13, 14, 12); try einmal("Template", 13, 15, 13)
        let hoehen = r.modell(koerper, [stand], haut: haut, Rif.quake).flaechen.flatMap { $0.bilder[0].map(\.z) }; guard let hoch = hoehen.max(), let tief = hoehen.min(), hoch > tief else { throw ImportFehler(text: "Aliens versus Predator: the Predator is missing.") }
        let k = 56.5 / (hoch - tief), weg = V3(0, 0, -24 - tief * k), mensch = { (p: V3) in Rif.quake(p) * k + weg }, kopf = koerper.filter { $0 == "head" || $0.hasPrefix("hair") }
        for (z, ton) in [("", nil), ("3", V3(0.75, 0.95, 1.3))] as [(String, V3?)] {
            let h = { haut($0) + z }; try dazu("player" + z, r.modell(koerper, lagen, haut: h, mensch), r, art: z, ton: ton)
            var m = r.modell(kopf, [stand], haut: h) { Rif.quake($0) * k }; m.zentriere(); for i in m.flaechen.indices { m.flaechen[i].bilder[0] = m.flaechen[i].bilder[0].map { $0 - V3(0, 0, 5) } }; try dazu("head" + z, m, r, art: z, ton: ton)
        }

        // In der Hand der Figur: Jede Waffe hat ihr eigenes Gerippe, übernommen wird ihre Lage am Gelenk, das beide haben
        let gehalten: [(String, String, String, String)] = [("hammer", "pred with wristblade", "wrist blade", "wrist blade a"), ("mini", "pred + pistol", "pistol", "pistol"), ("flak", "Speargun", "staff", "staff gun root"), ("pulse", "pred with Plasma Caster", "p caster", "P caster a joint"), ("eight", "pred with disk", "disk", "disk"), ("five", "pred with staff", "staff", "staff center")]
        for (n, figur, wort, wurzel) in gehalten {
            let da = try r.lagen(figur, 13, 0, 0), alle = r.eltern(figur); guard let griff = alle.first(where: { $0.0 == wurzel })?.1, let g0 = da[griff], let w0 = da[wurzel] else { throw ImportFehler(text: "Aliens versus Predator: weapon \(wurzel) is missing.") }
            let teile = alle.map(\.0).filter { let k = $0.lowercased(); return k.hasPrefix(wort) && !["disk low", "staff center retracted", "p caster box", "p caster door"].contains(k) } + (n == "pulse" ? ["Plasma caster"] : []), fest = da.mapValues { g0.gegen * $0 }
            try dazu("w_" + n, r.modell(teile, lagen.prefix(Self.lebend).map { l in let hand = l[griff] ?? Pose(); return fest.mapValues { hand * $0 } }, haut: haut, mensch), r)
            if n != "hammer" { var m = r.modell(teile, [da.mapValues { w0.gegen * $0 }], haut: haut) { Rif.quake($0) * Avp.mass * (n == "eight" || n == "mini" ? 1.4 : 1) }; m.legeHin(); m.zentriere(); try dazu("g_" + n, m, r) }
            if n == "eight" { var m = r.modell(teile, [da.mapValues { w0.gegen * $0 }], haut: haut) { Rif.quake($0) * Avp.mass * 1.4 }; m.legeHin(); m.zentriere(); try dazu("blade", m, r); for i in m.flaechen.indices { m.flaechen[i].bilder[0] = m.flaechen[i].bilder[0].map { $0 * 0.7 } }; try dazu("a_rocket", m, r) }
        }

        // Vor dem Auge: Das Original legt die Kamera als eigenes Gelenk in jedes Gerippe. Schuss, 1 Ruhe, 5 Ziehen, 5 Wegstecken, dann die Ruhebewegung, 20 Bilder je Sekunde: So zählt sie cg_era.c ab
        let v = try g.rif("pred_hud"), auge = { (p: V3) in Rif.quake(p) / 20 }
        for (n, figur, folge, schuss) in [("hammer", "wrist blade", 4, 10), ("mini", "pistol", 4, 5), ("flak", "Speargun", 4, 10), ("pulse", "wrist display", 0, 4), ("eight", "disk", 4, 16), ("five", "wrist blade", 12, 10)] {
            var bilder: [[String: Pose]] = []; let ohne = n == "five" ? ["wrist blade"] : ["right stabme", "left stabme"]; var teile = v.eltern(figur).map(\.0).filter { !ohne.contains($0) }
            func dazuBild(_ f: Int, _ t: Float, kreis: Bool = false, weg: Bool = false) throws {
                var l = try v.lagen(figur, 9, f, t, kreis: kreis); guard let kamera = l["Camera Root"] else { throw ImportFehler(text: "Aliens versus Predator: the first person view of the \(figur) is missing.") }
                if n == "five" { let faust = l["right palm"] ?? Pose(), ruhe = try v.lagen("Template", 9, 0, 0)["right palm"] ?? Pose(); for d in v.dinge where d.name.hasPrefix("Staff ") { l[d.name] = faust * (ruhe.gegen * d.lage) } }
                if weg { l["disk"] = nil }; bilder.append(l.mapValues { Pose(q: $0.q, t: $0.t - kamera.t) })
            }
            if n == "five" { teile += v.dinge.map(\.name).filter { $0.hasPrefix("Staff ") } }
            for i in 0..<schuss { try dazuBild(folge, Float(i) / Float(schuss), weg: n == "eight" && i > 4) }; try dazuBild(0, 0)
            for i in 0..<5 { try dazuBild(2, Float(i) / 4) }; for i in 0..<5 { try dazuBild(3, Float(i) / 4) }; for i in 0..<Self.spiel { try dazuBild(0, Float(i) / Float(Self.spiel), kreis: true) }
            try dazu("v_" + n, v.modell(teile, bilder, haut: haut, auge), v)
        }

        try avpMarine(g, haut: haut) { try dazu($0, $1, $2, art: $3, ton: $4) }

        // Waren liegen als Dinge in den Maps, der Rest stammt von der Ausrüstung des Predators
        let lager = try g.rif("als-dm")
        func ding(_ name: String, _ d: String, _ q: Rif, _ mal: Float) throws { var m = q.modell([d], [[d: Pose()]], haut: haut) { Rif.quake($0) * Avp.mass * mal }; m.zentriere(); try dazu(name, m, q) }
        for (n, q, m) in [("medbox", "medbox010", 0.7), ("medbox_l", "medbox010", 0.9), ("keg", "medbox010", 1.2), ("shard", "armour010", 0.35), ("thigh", "armour010", 0.6), ("armor", "armour010", 0.8), ("belt", "armour010", 1), ("udamage", "Pboost0", 1), ("a_mini", "Pboost0", 0.45), ("a_pulse", "Pboost0", 0.6), ("a_sniper", "Pboost0", 0.6), ("a_shock", "Pboost0", 0.6), ("a_war", "Pboost0", 0.8)] as [(String, String, Float)] { try ding(n, q, lager, m) }
        try ding("vial", "right stabme", v, 1.6); try ding("a_bio", "staff barrel", r, 0.8)
        var koecher = v.modell(["sp5r"], [["sp5r": Pose()]], haut: haut) { Rif.quake($0) * Avp.mass * 1.2 }; koecher.legeHin(); koecher.zentriere(); try dazu("a_flak", koecher, v); try dazu("spear", koecher, v)
        try ding("gib1", "L forearm", r, 1); try ding("gib2", "R thi", r, 0.8); try ding("gib3", "neck", r, 1); try ding("gib4", "L hand palm", r, 1.4)

        // Alle Funken, Flammen und Flecken liegen auf einer Tafel: grau, was das Spiel erst einfärbt
        let tafel = try g.rim("common/partclfx")
        func hell(_ c: Int16) -> Int { let c = Int(c); return max(c >> 10, c >> 5 & 31, c & 31) * 255 / 31 }
        func aus(_ x: Int, _ y: Int, _ w: Int, deck: V3? = nil) -> Bild { var z = Bild(w, w); z.links = w / 2; z.oben = w / 2; if deck != nil { z.deck = Bytes(repeating: 0, count: w * w) }
            for i in 0..<w * w { let c = tafel.px[(y + i / w) * 256 + x + i % w]; z.px[i] = c; if let d = deck { z.deck[i] = UInt8(hell(c)); z.px[i] = Unreal.farbe(Int(d.x), Int(d.y), Int(d.z)) } }; return z }
        guard tafel.w == 256, tafel.h == 256 else { throw Avp.kaputt }
        for (n, x, y, w) in [("glanz", 0, 0, 64), ("flamme0", 128, 0, 64), ("flamme1", 0, 64, 64), ("flamme2", 128, 64, 64), ("stern", 192, 0, 63), ("blitz", 64, 64, 64), ("plasma", 64, 128, 64), ("kugel", 224, 160, 32), ("feuer", 224, 192, 32), ("strahl", 193, 226, 30)] { try bild(e, n, aus(x, y, w), welt: true) }
        try bild(e, "rauch", aus(128, 64, 64, deck: V3(200, 200, 200)), welt: true)
        try marke(e, "burn", aus(128, 0, 64, deck: V3(8, 8, 8))); try marke(e, "bullet", aus(0, 224, 32, deck: V3(16, 16, 16))); try marke(e, "blood", aus(32, 224, 32, deck: V3(120, 0, 0))); try marke(e, "bloodg", aus(32, 224, 32, deck: V3(110, 230, 20)))   // der Predator blutet grün, die anderen rot

        // Anzeige: die Ziffern des Predators, die Schrift des Spiels und sein Zieldreieck, das im Original aus Linien gezeichnet wird
        let ziffern = try g.rim("huds/predator/prednumbers"); guard ziffern.w == 256, ziffern.h == 256 else { throw Avp.kaputt }
        for i in 0..<10 { var z = Bild(51, 64); z.deck = Bytes(repeating: 0, count: 51 * 64); for j in 0..<51 * 64 { z.deck[j] = UInt8(hell(ziffern.px[(i / 5 * 64 + j / 51) * 256 + i % 5 * 51 + j % 51])); z.px[j] = Unreal.farbe(255, 255, 255) }; try bild(e, "z\(i)", z, welt: false) }
        let schrift = try g.rim("common/aa_font"); guard schrift.w == 256, schrift.h == 256 else { throw Avp.kaputt }
        for c in 33..<127 {
            let x0 = (c - 32) % 16 * 16 + 2, y0 = (c - 32) / 16 * 16 + 1; func deck(_ x: Int, _ y: Int) -> Int { let c = Int(schrift.px[(y0 + y) * 256 + x0 + x]), r = c >> 10, g = c >> 5 & 31, b = c & 31; return abs(r - g) < 2 && abs(g - b) < 2 && r > 1 ? r * 255 / 31 : 0 }   // das Raster zwischen den Zeichen ist rot
            let w = ((0..<13).last { x in (0..<14).contains { deck(x, $0) > 0 } } ?? 3) + 1; var z = Bild(w, 14); z.deck = Bytes(repeating: 0, count: w * 14); for i in 0..<w * 14 { z.px[i] = Unreal.farbe(255, 255, 255); z.deck[i] = UInt8(deck(i % w, i / w)) }; try bild(e, "f\(c)", z, welt: false)
        }
        var ziel = Bild(64, 64); ziel.deck = Bytes(repeating: 0, count: 4096)
        let spitzen = [SIMD2<Float>(32, 10), SIMD2(10, 48), SIMD2(54, 48)]
        for i in 0..<4096 { let p = SIMD2(Float(i % 64) + 0.5, Float(i / 64) + 0.5), nah = (0..<3).map { k -> Float in let a = spitzen[k], b = spitzen[(k + 1) % 3], r = b - a, t = min(1, max(0, ((p - a) * r).sum() / (r * r).sum())), d = p - a - r * t; return (t < 0.34 || t > 0.66 ? 0 : 9) + (d * d).sum().squareRoot() }.min()!; ziel.px[i] = Unreal.farbe(255, 40, 30); ziel.deck[i] = UInt8(max(0, min(1, 2 - nah)) * 255) }
        try bild(e, "cross", ziel, welt: false)
        var kreuz = Bild(64, 64); kreuz.deck = Bytes(repeating: 0, count: 4096)   // der Marine zielt mit einem einfachen Kreuz
        for i in 0..<4096 { let x = abs(i % 64 - 32), y = abs(i / 64 - 32); kreuz.px[i] = Unreal.farbe(90, 255, 110); if min(x, y) < 2, 7..<22 ~= max(x, y) { kreuz.deck[i] = 230 } }
        try bild(e, "cross2", kreuz, welt: false)

        for (n, q) in [("hammer", "npc/predator/wil_pred_staff_whip_01"), ("hammeralt", "npc/predalien/wil_alien_tailcrack"), ("mini", "Pred_pistol_fire"), ("flak", "wil_pred_speargun_fire"), ("pulse", "Ed_Skeeter_PlasmaFire"), ("pulsealt", "Ed_Skeeter_Charge"), ("eight", "wil_pred_disk_throw"), ("five", "npc/predator/wil_pred_staff_whip_02"),
                       ("mhammer", "pulse_swipe01"), ("mmini", "pulsesrt"), ("mminirun", "pulsemid"), ("mminidown", "pulseend"), ("mminialt", "Ed_PulseGrenade_Launch"), ("mflak", "shotgun2"), ("mpulse", "Ed_Smart_Fire_1"), ("meight", "launcher"), ("mbio", "Ed_Grenade_Launch"), ("msun", "incinsrt"), ("msunrun", "incinmid"), ("msundown", "incinend"), ("mwar", "Ed_SkeeterLaunch"), ("mshock", "Ed_Minigun_Fire"), ("mshockdown", "Ed_Minigun_End")] { try klang(e, n, g.klang(q.contains("/") ? q : q.lowercased()), schuss: true) }
        var laute = [("boom", "Ed_sadar_explosion01"), ("plasmahit", "Ed_Skeeter_Disk_HitWall"), ("plasmaboom", "explo1"), ("pistolhit", "Pred_pistol_explosion"), ("spearhit", "wil_pred_speargun_hit_wall"), ("dischit", "wil_pred_disk_hit_wall"), ("discflesh", "wil_pred_disk_hit_target"), ("discfly", "wil_pred_disk_inflight_lp"), ("bounce", "Ed_Grenade_Bounce"), ("fist", "npc/predalien/alien_swipe2"), ("fistwall", "Grapple_Hit_Wall"),
                     ("tele", "Image"), ("w_pkup", "Ed_MarinePickUp_Weapon"), ("am_pkup", "wil_pickup_predator_fieldcharge"), ("ar_pkup", "Ed_MarinePickUp_Armour"), ("health", "Ed_MarinePickUp_Health"), ("bighealth", "hud/predator/pred_injection"), ("amp", "PowerUp"), ("ampout", "PowerDn"), ("quad", "Pred_CloakingOn"), ("respawn", "visionon"), ("flagtk", "wil_console_activates"), ("flagcap", "npc/predator/predlaugh02"), ("flagret", "wil_console_deactivates"),
                     ("gib", "edfrag"), ("gasp", "npc/predatorvoice/pred_clicks_01"), ("land", "Pred_SmallLanding"), ("change", "hud/predator/predpistolinf"), ("empty", "wil_pred_plasma_empty"), ("lock", "Ed_Pred_Plasma_RedTriangles"), ("taunt", "npc/predatorvoice/pred_taunt_01"),
                     ("door", "doorstat"), ("doorend", "doorend"), ("lift", "doormid"), ("liftend", "doorend"), ("button", "wil_console_activates"), ("pad", "Ed_JetPack_Start"), ("splash", "splash1"), ("waterin", "splash2"), ("waterout", "splash3"), ("jump", "npc/predatorvoice/pred_jump_01"), ("jumpb", "npc/marinevoice/voice00_jump01"), ("jumpc", "npc/predatorvoice/pred_jump_03")]
        for i in 1...4 {
            laute += [("ric\(i)", "wil_bullet_ricochet_0\(i)"), ("step\(i)", i % 2 == 1 ? "npc/predator/marstep2-11u" : "npc/predator/marstep4-11u"), ("metal\(i)", i % 2 == 1 ? "npc/predalien/alienstep1" : "npc/predalien/alienstep2")]
            laute += [("death\(i)b", "npc/marinevoice/voice00_deathscream0\([1, 2, 5, 1][i - 1])"), ("pain\(i)b", "npc/marinevoice/voice00_mediumpain0\(i)")]
            for (j, b) in ["", "c"].enumerated() { laute += [("death\(i)" + b, "npc/predatorvoice/pred_pc_onfire_0\((i + j - 1) % 5 + 1)"), ("pain\(i)" + b, "npc/predatorvoice/pred_pain_0\((i + j - 1) % 3 + 1)")] }
        }
        for (n, q) in laute { try beiwerk(e, n, g.klang(q.contains("/") ? q : q.lowercased())) }
    }
}
extension Importer {
    /// Der Marine: seine Gestalt, zehn Waffen in der Hand, vor dem Auge und am Boden, Magazine. Seine Dateien tragen ein m vor dem Namen.
    private func avpMarine(_ g: Avp, haut: @escaping (String) -> String, dazu: (String, Modell, Rif, String, V3?) throws -> Void) throws {
        let r = try g.rif("hnpcmarine"), basis = "marine with pulse rifle"
        func ast(_ q: Rif, _ figur: String, _ wurzel: String) -> [String] { q.eltern(figur).reduce(into: []) { if $1.0 == wurzel || $0.contains($1.1) { $0.append($1.0) } } }
        let gewehr = ast(r, basis, "pulse rifle"), koerper = r.eltern(basis).map(\.0).filter { !gewehr.contains($0) }, stand = try r.lagen(basis, 7, 0, 0); var lagen: [[String: Pose]] = []
        func rund(_ a: Int, _ f: Int, _ n: Int, zurueck: Bool = false) throws { for i in 0..<n { lagen.append(try r.lagen(basis, a, f, Float(zurueck ? n - i : i) / Float(n), kreis: true)) } }
        func einmal(_ figur: String, _ f: Int, _ n: Int) throws { for i in 0..<n { lagen.append(stand.merging(try r.lagen(figur, 7, f, Float(i) / Float(n - 1))) { _, neu in neu }) } }
        try rund(7, 0, 7); try rund(5, 0, 6); try rund(5, 3, 6); try rund(7, 3, 3); lagen.append(try r.lagen(basis, 7, 2, 0.4)); lagen.append(try r.lagen(basis, 7, 16, 0.4)); try rund(5, 0, 6, zurueck: true); try rund(5, 0, 6); try rund(5, 0, 6); try rund(6, 0, 6); lagen.append(try r.lagen(basis, 8, 0, 0))
        try einmal(basis, 1, 13); try einmal("Template", 9, 12); try einmal("Template", 10, 13)
        let hoehen = r.modell(koerper, [stand], haut: haut, Rif.quake).flaechen.flatMap { $0.bilder[0].map(\.z) }; guard let hoch = hoehen.max(), let tief = hoehen.min(), hoch > tief else { throw ImportFehler(text: "Aliens versus Predator: the marine is missing.") }
        let k = 56.5 / (hoch - tief), weg = V3(0, 0, -24 - tief * k), mensch = { (p: V3) in Rif.quake(p) * k + weg }
        try dazu("player2", r.modell(koerper, lagen, haut: haut, mensch), r, "", nil)
        var m = r.modell(["head", "helm", "neck guard"], [stand], haut: haut) { Rif.quake($0) * k }; m.zentriere(); for i in m.flaechen.indices { m.flaechen[i].bilder[0] = m.flaechen[i].bilder[0].map { $0 - V3(0, 0, 5) } }; try dazu("head2", m, r, "", nil)

        // In der Hand: Die Waffe zeigt in der Ruhe dahin, wohin sie an ihrem eigenen Gerippe zeigt, und folgt dann der Hand
        for (n, figur, wurzel) in [("hammer", "Cudgel", "pulse rifle"), ("mini", basis, "pulse rifle"), ("flak", "PISTOL", "pistol"), ("pulse", "marine with smart gun", "smart gun"), ("eight", "marine with SADAR", "SADAR"), ("bio", "marine + grenade launcher", "gren stock"), ("sun", "marine with flame thrower", "flamer"), ("war", "skeeter", "Skeeter"), ("enforcer", "Two Pistol", "pistol"), ("shock", "Marine with Mini Gun", "mini gun")] {
            let da = try r.lagen(figur, 7, n == "pulse" || n == "shock" ? 3 : 0, 0), links = n == "enforcer" ? ast(r, figur, "pistol L") : [], teile = ast(r, figur, wurzel) + links; guard let w0 = da[wurzel] else { throw ImportFehler(text: "Aliens versus Predator: weapon \(wurzel) is missing.") }
            func fest(_ hand: String) -> [String: Pose] { guard let eigen = da[hand], let h = stand[hand] else { return [:] }; return da.mapValues { h.gegen * Pose(q: $0.q, t: $0.t - eigen.t + h.t) } }
            let rechts = fest("Rpalm"), linke = fest("Lpalm")
            try dazu("w_m" + n, r.modell(teile, lagen.prefix(Self.lebend).map { l in Dictionary(uniqueKeysWithValues: teile.compactMap { t in let s = links.contains(t); return (s ? linke : rechts)[t].flatMap { p in l[s ? "Lpalm" : "Rpalm"].map { (t, $0 * p) } } }) }, haut: haut, mensch), r, "", nil)
            if n != "hammer" { var m = r.modell(ast(r, figur, wurzel), [da.mapValues { w0.gegen * $0 }], haut: haut) { Rif.quake($0) * Avp.mass * (wurzel == "pistol" ? 1.6 : 1) }; m.legeHin(); m.zentriere(); try dazu("g_m" + n, m, r, "", nil) }
        }

        // Vor dem Auge wie beim Predator. Die Folgen heißen hier 0 Ruhe, 2 Schuss, 3 Ziehen, 4 Wegstecken. Die Minigun hat keine zum Ziehen, sie fährt von unten hoch
        let v = try g.rif("marwep")
        for (n, figur, wurzel, folgen, schuss) in [("hammer", "Cudgel", "Root", [2], 12), ("mini", "Pulse Rifle", "Root", [2], 4), ("flak", "Pistol", "Root", [2], 15), ("pulse", "Smart Gun", "Root", [2], 4), ("eight", "Rocket Launcher", "Root", [2], 16), ("bio", "Grenade Launcher", "Root", [2], 20), ("sun", "Flamethrower", "Root", [2], 4), ("war", "SD", "Root", [2, 6], 20), ("enforcer", "Two pistol", "R Pistol", [2], 12), ("enforcer2", "Two pistol", "L Pistol", [6], 12), ("shock", "Minigun", "Root", [2], 6)] {
            var bilder: [[String: Pose]] = []
            func dazuBild(_ f: Int, _ t: Float, kreis: Bool = false, tief: Float = 0, stoss: Float = 0) throws { let l = try v.lagen(figur, 10, f, t, kreis: kreis); guard let kamera = l["Camera Root"] else { throw ImportFehler(text: "Aliens versus Predator: the first person view of the \(figur) is missing.") }; bilder.append(l.mapValues { Pose(q: $0.q, t: $0.t - kamera.t + V3(0, tief, -stoss)) }) }
            let dauer = n == "mini" || n == "pulse" || n == "shock", je = schuss / folgen.count, starr = n == "shock"   // Dauerfeuer rüttelt, die Smartgun hat im Original dafür nur ein Bild
            for i in 0..<schuss { try dazuBild(folgen[i / je], Float(i % je) / Float(je), kreis: starr, stoss: dauer ? [22, 14, 7, 2][i % (starr ? 2 : 4)] : 0) }; try dazuBild(0, 0)
            for i in 0..<5 { try dazuBild(starr ? 0 : 3, Float(i) / 4, tief: starr ? 130 * Float(4 - i) : 0) }; for i in 0..<5 { try dazuBild(starr ? 0 : 4, Float(i) / 4, tief: starr ? 130 * Float(i) : 0) }; for i in 0..<Self.spiel { try dazuBild(0, Float(i) / Float(Self.spiel), kreis: true) }
            try dazu("v_m" + n, v.modell(ast(v, figur, wurzel), bilder, haut: haut) { Rif.quake($0) / 20 }, v, "", nil)
        }

        // Geschosse: die Patrone aus der Trommel des Werfers, für die Rakete größer, und die Scheibe des Skeeters
        let scheibe = try g.rif("mdisk")
        for (n, q, d, mal) in [("mgrenade", v, "bulletA", 1.6), ("mrocket", v, "bulletA", 3), ("mdisk", scheibe, "Mdisk", 1.4)] as [(String, Rif, String, Float)] {
            var m = q.modell([d], [[d: Pose()]], haut: haut) { Rif.quake($0) * Avp.mass * mal }; m.legeHin(); m.zentriere(); try dazu(n, m, q, "", nil)
        }

        // Magazine zum Aufsammeln, dazu die Teile, in die er zerfällt
        for (n, d, mal) in [("a_mmini", "pulse mag", 3.2), ("a_mflak", "pistol bolt", 2.5), ("a_mpulse", "smart mag", 2.4), ("a_mrocket", "SADAR Tube", 0.8), ("a_msniper", "mini mag", 3.2), ("a_mshock", "flamer mag", 1.5), ("a_mwar", "Skeeter Tube", 1), ("a_mbio", "gren mag", 2.4), ("mgib1", "Lforearm", 1), ("mgib2", "Rthigh", 0.8), ("mgib4", "Lpalm", 1.4)] as [(String, String, Float)] {
            var m = r.modell([d], [[d: Pose()]], haut: haut) { Rif.quake($0) * Avp.mass * mal }; m.legeHin(); m.zentriere(); try dazu(n, m, r, "", nil)
        }
    }
}
extension Modell {
    /// Kippt ein einzelnes Bild so, dass die flachste Seite unten liegt und die längste nach vorn zeigt
    mutating func legeHin() {
        let p = flaechen.flatMap { $0.bilder[0] }; guard let a = p.first else { return }; let g = p.reduce(a) { simd_max($0, $1) } - p.reduce(a) { simd_min($0, $1) }, o = [0, 1, 2].sorted { g[$0] > g[$1] }
        let gerade = [[0, 1, 2], [1, 2, 0], [2, 0, 1]].contains(o)   // sonst stünde das Modell gespiegelt da
        for f in flaechen.indices { flaechen[f].bilder[0] = flaechen[f].bilder[0].map { V3($0[o[0]], $0[o[1]] * (gerade ? 1 : -1), $0[o[2]]) } }
    }
}
