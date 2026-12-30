import Foundation
#if canImport(simd)
import simd
#endif

/// Rechnet eine Map aus Blood II um (LithTech 1.0, Version 56). Ihr Raumbaum hat einen Knoten je Vieleck: Hinter dem letzten ist es fest, vor dem letzten leer. Jedes feste Blatt wird ein Brush.
/// Türen, Fenster, Gitter und der Himmel sind eigene Teile mit eigenem Baum, das Objekt dazu trägt denselben Namen.
struct Blood2Karte {
    struct Stoffflaeche { let o: V3, p: V3, q: V3, lp: V3, lq: V3, bild: Int, ebene: Int, flags: Int }
    struct Vieleck { let flaeche: Int, ecken: [Int]; var ursprung = V3(), licht: (w: Int, h: Int, ort: Int)? }
    struct Teil { var name = "", bilder: [String] = [], ebenen: [(n: V3, d: Float)] = [], flaechen: [Stoffflaeche] = [], vielecke: [Vieleck] = [], knoten: [(ebene: Int, hinten: Int, vorn: Int)] = [], punkte: [V3] = [] }
    enum Wert { case text(String), zahl(Float), vektor(V3) }
    typealias Ding = (art: String, w: [String: Wert])
    let d: Bytes, g: Blut2, name: String, titel: String; private(set) var dinge: [Ding] = [], welt = Teil(), teile: [Teil] = []

    init(_ b: Bytes, _ g: Blut2, _ name: String, _ titel: String) throws {
        d = b; self.g = g; self.name = name; self.titel = titel; var s = Strom(b); guard s.i32() == 56 else { throw kaputt }
        let objekte = s.i32(), modelle = s.i32(); s.o = objekte
        for _ in 0..<(try s.voll(s.i32(), 6)) {
            let l = s.u16(), ende = s.o + l, art = s.text(); var w: [String: Wert] = [:]
            for _ in 0..<(try s.voll(s.i32(), 9)) {
                let n = s.text(), typ = s.u8(); s.o += 4; let l = s.u16(), von = s.o
                switch typ { case 0: w[n] = .text(s.text()); case 1, 2: w[n] = .vektor(s.v3()); case 3, 6: w[n] = .zahl(s.f()); case 5: w[n] = .zahl(Float(s.u8())); case 7: w[n] = .vektor(s.v3()); default: break }
                s.o = von; try s.springe(l)
            }
            guard s.o <= ende, ende <= b.count else { throw kaputt }; s.o = ende; dinge.append((art, w))
        }
        s.o = modelle; welt = try teil(&s); for _ in 0..<(try s.voll(s.i32(), 100)) { teile.append(try teil(&s)) }
    }
    private var kaputt: ImportFehler { ImportFehler(text: "Blood II: the map \(name) is damaged.") }

    private func teil(_ s: inout Strom) throws -> Teil {
        var t = Teil(); let weiter = s.i32(); s.o += 36; t.name = s.text(); let ende = s.i32(), c = (0..<11).map { _ in s.i32() }; s.o += 36
        let texte = try s.voll(s.i32(), 1), bilder = s.i32(), rest = s.o + texte; for _ in 0..<(try s.voll(bilder, 1)) { let a = s.o; while s.o < rest, d[s.o] != 0 { s.o += 1 }; t.bilder.append(d.name(a, s.o - a)); s.o += 1 }; s.o = rest
        let zahlen = (0..<(try s.voll(c[4], 2))).map { _ in (s.u8(), s.u8()) }
        for _ in 0..<(try s.voll(c[5], 8)) { let l = s.u16(); if l == 0xffff { s.o += 2 } else { for _ in 0..<l { s.o += 2; try s.springe(s.u16()) } }; try s.springe(4 * s.u16() + 4) }
        for _ in 0..<(try s.voll(c[1], 16)) { t.ebenen.append((s.v3(), s.f())) }
        for _ in 0..<(try s.voll(c[2], 85)) {
            let v = (0..<6).map { _ in s.v3() }, bild = s.u16(), ebene = s.i32(), flags = s.i32(); s.o += 4; if s.u8() != 0 { _ = s.text(); _ = s.text() }; s.o += 2
            guard t.ebenen.indices.contains(ebene) else { throw kaputt }; t.flaechen.append(.init(o: v[0], p: v[1], q: v[2], lp: v[3], lq: v[4], bild: bild, ebene: ebene, flags: flags))
        }
        for (n, mehr) in zahlen { s.o += 12; let f = s.i32(), e = (0..<n + mehr).map { _ in let v = s.u16(); s.o += 3; return v }; guard t.flaechen.indices.contains(f) else { throw kaputt }; t.vielecke.append(.init(flaeche: f, ecken: Array(e.prefix(n)))) }
        for _ in 0..<(try s.voll(c[9], 34)) { let e = s.i32(); s.o += 6; t.knoten.append((e, s.i32(), s.i32())); s.o += 16 }
        guard t.knoten.allSatisfy({ t.ebenen.indices.contains($0.ebene) && $0.hinten < t.knoten.count && $0.vorn < t.knoten.count }) else { throw kaputt }
        for _ in 0..<(try s.voll(c[0], 12)) { t.punkte.append(s.v3()) }
        guard t.vielecke.allSatisfy({ $0.ecken.allSatisfy { $0 < t.punkte.count } }) else { throw kaputt }
        // Licht: je belichtetem Vieleck Breite, Höhe und die Punkte zu 16 Bit, alle 20 Einheiten einer
        s.o = ende; s.o += 4; for i in t.vielecke.indices { t.vielecke[i].ursprung = s.v3() }; s.o += 4
        for i in t.vielecke.indices where t.flaechen[t.vielecke[i].flaeche].flags & 0x80 != 0 { let w = s.u8(), h = s.u8(); if w > 0, h > 0 { t.vielecke[i].licht = (w, h, s.o); try s.springe(2 * w * h) } }
        guard s.o == weiter else { throw kaputt }; return t
    }

    /// Die Datei zählt linkshändig mit y nach oben. Tauscht man y und z, stimmt beides.
    static func ort(_ p: V3) -> V3 { V3(p.x, p.z, p.y) * Blut2.mass }
    static func richtung(_ p: V3) -> V3 { V3(p.x, p.z, p.y) }
    static func stoff(_ n: String) -> String { "textures/b2/" + n.lowercased().replacingOccurrences(of: "\\", with: "/").replacingOccurrences(of: "textures/", with: "").replacingOccurrences(of: ".dtx", with: "") }
    /// Textur zu einem Namen aus `stoff`
    static func datei(_ n: String) -> String { n == "textures/b2/wasser" ? "SPRITETEXTURES/WATERBLUE.DTX" : n == flamme ? "SPRITETEXTURES/FIRE2001.DTX" : "TEXTURES/" + n.dropFirst("textures/b2/".count).uppercased() + ".DTX" }
    static let flamme = "textures/b2/flamme"

    func alsQ3() throws -> (karte: Bytes, himmel: [Bild]?, stoffe: [String: UT4Karte.Stoff]) {
        var z = Q3Bau(), masse: [String: SIMD2<Float>] = [:], stoffe: [String: UT4Karte.Stoff] = [:]
        func groesse(_ n: String, _ flags: Int) throws -> SIMD2<Float> {
            if let m = masse[n] { return m }; let b = try g.dtx(Self.datei(n), .deck), m = SIMD2(Float(b.w), Float(b.h)); masse[n] = m
            // Bild 8 heißt durchsichtig. Glas hat halbe Deckkraft, Gitter und Spinnweben nur Löcher.
            if flags & 8 != 0 || n.contains("stainglass"), b.deck.contains(where: { $0 < 255 }) { let halb = b.deck.reduce(0) { $0 + (64..<192 ~= $1 ? 1 : 0) } * 3 > b.deck.count; stoffe[n] = .init(voll: n, grund: n, art: halb ? .glas : .maske, ecken: false) }
            return m
        }
        /// Alle sichtbaren Flächen eines Teils. Liefert je Vieleck die Nummer oder -1.
        func flaechen(_ t: Teil, _ hub: V3 = V3(), nur: String = "") throws -> [Int] {
            try t.vielecke.map { v in
                let s = t.flaechen[v.flaeche], bild = t.bilder.indices.contains(s.bild) ? Self.stoff(t.bilder[s.bild]) : "", himmel = s.flags & 0x10 != 0
                if s.flags & 4 != 0 || bild.isEmpty || bild.hasSuffix("/invisible") || !nur.isEmpty && !bild.contains(nur) || v.ecken.count < 3 { return -1 }
                var roh = v.ecken.map { t.punkte[$0] }; let n = Self.richtung(t.ebenen[s.ebene].n), pt = roh.map(Self.ort); var kreuz = V3(); for i in 1..<(pt.count - 1) { kreuz += simd_cross(pt[i] - pt[0], pt[i + 1] - pt[0]) }
                if simd_length(kreuz) < 0.01 { return -1 }; if simd_dot(kreuz, n) > 0 { roh.reverse() }   // Vorderseite läuft im Uhrzeigersinn
                let m = himmel ? SIMD2<Float>(256, 256) : try groesse(bild, s.flags)
                var f = Q3Bau.Flaeche(shader: himmel ? "textures/b2/himmel_" + name : bild, flags: himmel ? Q3Bau.himmel : 0, normale: n, punkte: roh.map { Self.ort($0) + hub }, st: roh.map { SIMD2(simd_dot($0 - s.o, s.p), simd_dot($0 - s.o, s.q)) / m })
                if !himmel, let l = v.licht, l.w <= 128, l.h <= 128 {
                    f.licht = .init(w: l.w, h: l.h, rgb: (0..<l.w * l.h).map { let c = d.u16(l.ort + 2 * $0); return Self.hell(V3(Float(c >> 11) / 31, Float(c >> 5 & 63) / 63, Float(c & 31) / 31)) }, luv: roh.map { simd_clamp(SIMD2(simd_dot($0 - v.ursprung, s.lp), simd_dot($0 - v.ursprung, s.lq)) / 20, .zero, SIMD2(Float(l.w - 1), Float(l.h - 1))) })
                }
                z.flaechen.append(f); return z.flaechen.count - 1
            }
        }
        func kiste(_ a: V3, _ b: V3) -> [Ebene] { (0..<3).flatMap { k -> [Ebene] in var e = D3(); e[k] = 1; return [Ebene(n: -e, d: -Double(a[k])), Ebene(n: e, d: Double(b[k]))] } }
        func grenzen(_ t: Teil, _ hub: V3 = V3()) throws -> (V3, V3) { let p = t.punkte.map { Self.ort($0) + hub }; guard let e = p.first else { throw kaputt }; return (p.reduce(e) { simd_min($0, $1) }, p.reduce(e) { simd_max($0, $1) }) }
        func ebene(_ t: Teil, _ k: Int, _ hub: V3 = V3()) -> Ebene { let e = t.ebenen[t.knoten[k].ebene], n = D3(Self.richtung(e.n)); return Ebene(n: n, d: Double(e.d * Blut2.mass) + simd_dot(n, D3(hub))) }

        // Welt: Raumbaum mit einem Blatt je Raumstück
        guard !welt.knoten.isEmpty else { throw kaputt }; _ = try flaechen(welt); let rand = try grenzen(welt); var frei: [Int: Int] = [:], besucht = 0   // Knoten*2 + Seite -> Blatt
        func gehe(_ k: Int, _ von: Int, _ weg: [Ebene]) throws -> Int {
            if k < 0 {
                let fest = k == -2, himmel = fest && von >= 0 && welt.vielecke.contains { welt.flaechen[$0.flaeche].flags & 0x10 != 0 && welt.flaechen[$0.flaeche].ebene == welt.knoten[von / 2].ebene }
                z.blaetter.append(.init(cluster: fest ? -1 : 0, area: fest ? -1 : 0, min: rand.0, max: rand.1, brushes: fest ? z.brush(weg, Q3Bau.fest, flags: himmel ? Q3Bau.himmel : 0).map { [$0] } ?? [] : [])); if !fest { frei[von] = z.blaetter.count - 1 }
                return -z.blaetter.count
            }
            besucht += 1; guard besucht <= welt.knoten.count else { throw kaputt }
            let n = welt.knoten[k], e = ebene(welt, k), hier = z.knoten.count; z.knoten.append(.init(ebene: z.ebene(e), kinder: (0, 0), min: rand.0, max: rand.1))
            z.knoten[hier].kinder = (try gehe(n.vorn, 2*k, weg + [e.gegen]), try gehe(n.hinten, 2*k + 1, weg + [e])); return hier
        }
        _ = try gehe(0, -1, kiste(rand.0 - 64, rand.1 + 64))
        /// Brushes eines Teils, `hub` verschiebt es
        func koerper(_ t: Teil, _ hub: V3 = V3(), _ inhalt: Int = Q3Bau.fest, _ stoff: String = "textures/common/caulk", flags: Int = 0) throws {
            let (a, b) = try grenzen(t, hub); var schritte = 0
            func ast(_ k: Int, _ weg: [Ebene]) throws { if k < 0 { if k == -2 { _ = z.brush(weg, inhalt, stoff, flags: flags) }; return }; schritte += 1; guard schritte <= t.knoten.count else { throw kaputt }; let e = ebene(t, k, hub); try ast(t.knoten[k].vorn, weg + [e.gegen]); try ast(t.knoten[k].hinten, weg + [e]) }
            if !t.knoten.isEmpty { try ast(0, kiste(a - 1, b + 1)) }
        }
        /// Alle freien Blätter, die eine Kiste berührt
        func blaetter(_ a: V3, _ b: V3, _ k: Int = 0, _ von: Int = -1) -> [Int] {
            guard k >= 0 else { return frei[von].map { [$0] } ?? [] }
            let e = ebene(welt, k), m = D3(a + b) / 2, r = simd_dot(simd_abs(e.n), D3(b - a)) / 2 + 1, w = simd_dot(e.n, m) - e.d
            return (w > -r ? blaetter(a, b, welt.knoten[k].vorn, 2*k) : []) + (w < r ? blaetter(a, b, welt.knoten[k].hinten, 2*k + 1) : [])
        }

        // Jedes Objekt gehört zum nächsten Teil mit seinem Namen
        var offen = Dictionary(grouping: teile, by: \.name), paare: [(Ding, Teil)] = []
        for x in dinge where ["Door", "RotatingBrush", "Water", "Ladder", "DemoSkyWorldModel"].contains(x.art) { if let n = x.w.text("Name"), var l = offen[n], !l.isEmpty { paare.append((x, l.removeFirst())); offen[n] = l } }
        let zeiger = Dictionary(dinge.filter { $0.art == "SkyPointer" }.map { ($0.w.text("SkyObjectName") ?? "", $0.w.zahl("Index") ?? 0) }) { a, _ in a }
        // Was sich nie bewegt, wird Teil der Welt: Fenster, Gitter, Leitern, Spinnweben und Wasser
        for (x, t) in paare where x.art != "RotatingBrush" && x.art != "DemoSkyWorldModel" && zeiger[t.name] == nil && (x.w.zahl("MoveDist") ?? 0) == 0 {
            let (a, b) = try grenzen(t), erster = z.brushes.count
            switch x.art {
            case "Water":
                try koerper(t, V3(), Q3Bau.wasser, "textures/b2/wasser"); let m = try groesse("textures/b2/wasser", 0), pt = [V3(a.x, b.y, b.z), V3(b.x, b.y, b.z), V3(b.x, a.y, b.z), V3(a.x, a.y, b.z)]
                z.flaechen.append(.init(shader: "textures/b2/wasser", normale: V3(0, 0, 1), punkte: pt, st: pt.map { SIMD2($0.x, $0.y) / m }))
            case "Ladder": try koerper(t, flags: 8)
            default: _ = try flaechen(t); if t.flaechen.contains(where: { $0.flags & 1 != 0 }) { try koerper(t) }
            }
            for i in blaetter(a, b) { z.blaetter[i].brushes += erster..<z.brushes.count }
        }
        func fest(_ q: V3) -> Bool { var k = 0; while k >= 0 { let e = welt.ebenen[welt.knoten[k].ebene]; k = simd_dot(Self.richtung(e.n), q) >= e.d * Blut2.mass ? welt.knoten[k].vorn : welt.knoten[k].hinten }; return k == -2 }
        func boden(_ q: V3) -> V3 { var p = q; while p.z > q.z - 200, !fest(p) { p.z -= 1 }; return p }
        // Flammen drehen sich zum Betrachter, Pflanzen sind freie Dreiecke
        for x in dinge {
            let q = Self.ort(x.w.vektor("Pos") ?? V3()), datei = (x.w.text("Filename") ?? "").lowercased()
            if x.art == "DetailSprite", datei.contains("firesmall") {
                let b = try groesse(Self.flamme, 0), r = b.x * (x.w.zahl("ScaleX") ?? 1) * Blut2.mass / 2, h = b.y * (x.w.zahl("ScaleY") ?? 1) * Blut2.mass / 2
                z.flaechen.append(.init(shader: Self.flamme, normale: V3(-1, 0, 0), punkte: [V3(0, r, h), V3(0, -r, h), V3(0, -r, -h), V3(0, r, -h)].map { q + $0 }, st: [SIMD2(0, 0), SIMD2(1, 0), SIMD2(1, 1), SIMD2(0, 1)]))
            } else if x.art == "Model", datei.hasPrefix("models\\"), let haut = x.w.text("Skin") {
                let m = try Abc(g.lies(datei.replacingOccurrences(of: "\\", with: "/")), datei), p = try m.lage(m.folgen.keys.sorted().first ?? "", 0).punkte.map { Abc.quake($0) * Blut2.mass }, tief = p.map(\.z).min() ?? 0, fuss = boden(q), n = "textures/b2/" + haut.lowercased().split(separator: "\\").last!.replacingOccurrences(of: ".dtx", with: "")
                z.flaechen.append(.init(shader: n, normale: V3(0, 0, 1), punkte: m.quelle.map { p[$0] - V3(0, 0, tief) + V3(q.x, q.y, fuss.z) }, st: m.st.map { SIMD2($0.0, $0.1) }, dreiecke: m.tri, farben: Array(repeating: V3(repeating: 130), count: m.quelle.count)))
                stoffe[n] = .init(voll: n, grund: n, art: .maske, ecken: true)
            }
        }
        // Jede Fläche steht in allen Blättern, an die sie grenzt
        func verteile(_ f: Int, _ pt: [V3], _ n: V3, _ k: Int = 0, _ von: Int = -1) {
            guard k >= 0 else { if let b = frei[von], z.blaetter[b].flaechen.last != f { z.blaetter[b].flaechen.append(f) }; return }
            let e = ebene(welt, k), l = pt.map { Float(simd_dot(e.n, D3($0)) - e.d) }, a = l.min()!, b = l.max()!, auf = a > -0.1 && b < 0.1, gleich = simd_dot(n, V3(e.n)) > 0
            if auf ? gleich : b > 0.1 { verteile(f, pt, n, welt.knoten[k].vorn, 2*k) }
            if auf ? !gleich : a < -0.1 { verteile(f, pt, n, welt.knoten[k].hinten, 2*k + 1) }
        }
        for f in z.flaechen.indices { let q = z.flaechen[f]; if q.dreiecke != nil { let a = q.punkte.reduce(q.punkte[0]) { simd_min($0, $1) }, b = q.punkte.reduce(q.punkte[0]) { simd_max($0, $1) }; for i in blaetter(a, b) { z.blaetter[i].flaechen.append(f) } } else { verteile(f, q.punkte, q.normale) } }
        z.teile.append(.init(min: rand.0, max: rand.1, flaechen: 0..<z.flaechen.count, brushes: 0..<z.brushes.count))
        let hell = z.flaechen.filter { $0.licht != nil && $0.normale.z > 0.5 }; z.gitterLicht = { fest($0) ? nil : Q1Karte.bodenlicht(hell, $0) }

        // Dinge
        let kraft = -(dinge.first { $0.art == "WorldProperties" }?.w.vektor("Gravity")?.y ?? -2000); var aus = Q3Bau.eintrag([("classname", "worldspawn"), ("message", titel), ("era_step", "20"), ("gravity", "\(Int(kraft / 2000 * 800))")])
        func schreib(_ e: [(String, String)]) { aus += Q3Bau.eintrag(e) }
        func punkt(_ q: V3) -> String { "\(Int(q.x.rounded())) \(Int(q.y.rounded())) \(Int(q.z.rounded()))" }
        func bauteil(_ t: Teil, _ hub: V3, _ e: [(String, String)]) throws {
            let f = z.flaechen.count, b = z.brushes.count, (lo, hi) = try grenzen(t, hub); _ = try flaechen(t, hub); try koerper(t, hub); z.teile.append(.init(min: lo, max: hi, flaechen: f..<z.flaechen.count, brushes: b..<z.brushes.count)); schreib([("model", "*\(z.teile.count - 1)")] + e)
        }
        let geschaltet = Set(dinge.filter { $0.art == "BigTrigger" }.flatMap { x in (1...4).compactMap { x.w.text("TargetName\($0)") } })
        for (x, t) in paare where x.art == "Door" && zeiger[t.name] == nil {
            guard let weit = x.w.zahl("MoveDist"), weit > 0, let r = x.w.vektor("MoveDir"), simd_length(r) > 0 else { continue }
            let n = simd_normalize(Self.richtung(r)), hub = weit * Blut2.mass, tempo = "\(Int((x.w.zahl("Speed") ?? 200) * Blut2.mass))", pause = "\(x.w.zahl("WaitTime") ?? 3)", (lo, hi) = try grenzen(t)
            if abs(n.z) > 0.9, !geschaltet.contains(t.name) {   // Aufzug: Quake 3 will ihn oben sehen
                try bauteil(t, n.z > 0 ? V3(0, 0, hub) : V3(), [("classname", "func_plat"), ("height", "\(Int(hub.rounded()))"), ("speed", tempo)]); continue
            }
            let winkel = n.z > 0.9 ? "0 -1 0" : n.z < -0.9 ? "0 -2 0" : "0 \(Int((atan2(n.y, n.x) * 180 / .pi).rounded())) 0"
            try bauteil(t, V3(), [("classname", "func_door"), ("angles", winkel), ("lip", "\(simd_dot(simd_abs(n), hi - lo) - hub)"), ("speed", tempo), ("wait", pause)] + (geschaltet.contains(t.name) ? [("targetname", t.name.lowercased())] : []))
        }
        // Über jedem Startplatz dreht sich eine blutige Hand
        for (x, t) in paare where x.art == "RotatingBrush" {
            let (lo, hi) = try grenzen(t), m = (lo + hi) / 2, f = z.flaechen.count; _ = try flaechen(t); for i in f..<z.flaechen.count { z.flaechen[i].punkte = z.flaechen[i].punkte.map { $0 - m } }
            z.teile.append(.init(min: lo - m, max: hi - m, flaechen: f..<z.flaechen.count, brushes: z.brushes.count..<z.brushes.count)); schreib([("classname", "func_rotating"), ("model", "*\(z.teile.count - 1)"), ("origin", "\(m.x) \(m.y) \(m.z)"), ("speed", "\(Int(360 / max(1, x.w.zahl("YAxisRevTime") ?? 3)))")])
        }
        var gab = Set<String>()
        for x in dinge {
            let q = Self.ort(x.w.vektor("Pos") ?? V3())
            switch x.art {
            case "GameStartPoint" where x.w.zahl("Multiplayer") == 1: schreib([("classname", "info_player_deathmatch"), ("origin", punkt(q)), ("angle", "\(Int((90 - (x.w.vektor("Rotation")?.y ?? 0) * 180 / .pi).rounded()))")])
            case "BigTrigger":
                for i in 1...4 { guard let ziel = x.w.text("TargetName\(i)"), paare.contains(where: { $0.1.name == ziel }) else { continue }
                    let r = simd_abs(Self.ort(x.w.vektor("Dims") ?? V3(repeating: 16))) + 4, s = z.brushes.count; guard z.brush(kiste(q - r, q + r), Q3Bau.fest) != nil else { continue }
                    z.teile.append(.init(min: q - r, max: q + r, flaechen: 0..<0, brushes: s..<z.brushes.count)); schreib([("classname", "trigger_multiple"), ("model", "*\(z.teile.count - 1)"), ("target", ziel.lowercased()), ("wait", "\(x.w.zahl("ResetTime") ?? 5)")]) }
            default:
                guard let (waffe, munition) = Self.ware[x.art] else { continue }
                // Die Karten legen nur Munition aus. Das erste Päckchen jeder Sorte wird zu seiner Waffe, das zweite für Batterien zur großen.
                let n = !waffe.isEmpty && gab.insert(waffe).inserted ? waffe : x.art == "BatteryAmmoPU" && gab.insert("weapon_bfg").inserted ? "weapon_bfg" : munition
                schreib([("classname", n), ("origin", punkt(q + V3(0, 0, 8))), ("wait", "\(n == "weapon_bfg" ? 60 : n.hasPrefix("item_h") || n.hasPrefix("item_a") || n.hasPrefix("weapon") || n.hasPrefix("ammo") ? 30 : 120)")])
            }
        }
        z.objekte = aus; let himmel = try paare.first { $0.0.art == "DemoSkyWorldModel" }.map { x, t in try himmel([(Float(0), t)] + paare.compactMap { p in zeiger[p.1.name].map { ($0, p.1) } }, Self.ort(x.w.vektor("Pos") ?? V3())) }
        return (z.datei(), himmel, stoffe)
    }
    /// Geräusche der Map, das Original zählt die Lautstärke bis 100
    func laute() -> [Laut] {
        dinge.filter { $0.art == "Sound" }.compactMap { x in
            guard let n = x.w.text("Filename")?.uppercased().replacingOccurrences(of: "\\", with: "/"), n.hasPrefix("SOUNDS/"), n.hasSuffix(".WAV") else { return nil }
            return Laut(name: String(n.dropFirst(7).dropLast(4)), ort: Self.ort(x.w.vektor("Pos") ?? V3()), laut: (x.w.zahl("Volume") ?? 100) / 100, weite: (x.w.zahl("OuterRadius") ?? 500) * Blut2.mass)
        }
    }
    /// Das Licht der Datei liegt zwischen 0 und 1
    static func hell(_ c: V3) -> V3 { simd_min(c * 255 + 12, V3(repeating: 255)) }
    /// Waffe, die das erste Päckchen wird, und der Name in Quake 3
    private static let ware: [String: (String, String)] = ["BulletAmmoPU": ("weapon_machinegun", "ammo_bullets"), "ShellAmmoPU": ("weapon_shotgun", "ammo_shells"), "BatteryAmmoPU": ("weapon_plasmagun", "ammo_cells"), "FuelAmmoPU": ("weapon_rocketlauncher", "ammo_rockets"), "HowitzerAmmoPU": ("weapon_grenadelauncher", "ammo_grenades"), "BMGAmmoPU": ("weapon_railgun", "ammo_slugs"), "DieBugDieAmmoPU": ("weapon_lightning", "ammo_lightning"), "FlareAmmoPU": ("", "ammo_shells"), "ProximitiesPU": ("", "ammo_grenades"), "RemotesPU": ("", "ammo_grenades"),
        "HealthPU": ("", "item_health"), "MedKitPU": ("", "item_health_large"), "MegaHealthPU": ("", "item_health_mega"), "WardPU": ("", "item_armor_combat"), "NecroWardPU": ("", "item_armor_body"), "AngerPU": ("", "item_quad"), "StealthPU": ("", "item_invis"), "InvulnerabilityPU": ("", "item_enviro")]

    /// Der Himmel besteht aus Teilen, die hintereinander gezeichnet werden: Sterne, Wolken, Mond, Horizont. Quake 3 bekommt sechs Bilder davon.
    private func himmel(_ schichten: [(Float, Teil)], _ auge: V3) throws -> [Bild] {
        struct Wand { let n: V3, d: Float, p: [V3], s: Stoffflaeche, bild: Bild }
        let lagen = try schichten.sorted { $0.0 < $1.0 }.map { _, t in try t.vielecke.compactMap { v -> Wand? in
            let s = t.flaechen[v.flaeche], n = Self.richtung(t.ebenen[s.ebene].n), d = t.ebenen[s.ebene].d * Blut2.mass; guard simd_dot(n, auge) > d, t.bilder.indices.contains(s.bild), !["invisible", "\\black."].contains(where: t.bilder[s.bild].lowercased().contains) else { return nil }   // schwarz sind nur die Kanten von Mond und Horizont
            return Wand(n: n, d: d, p: v.ecken.map { Self.ort(t.punkte[$0]) }, s: s, bild: try g.dtx(Self.datei(Self.stoff(t.bilder[s.bild])), .deck)) } }
        // rt lf bk ft up dn, wie in UTKarte.himmel
        let seiten: [(V3, V3, V3)] = [(V3(1, 0, 0), V3(0, -1, 0), V3(0, 0, -1)), (V3(-1, 0, 0), V3(0, 1, 0), V3(0, 0, -1)), (V3(0, 1, 0), V3(1, 0, 0), V3(0, 0, -1)), (V3(0, -1, 0), V3(-1, 0, 0), V3(0, 0, -1)), (V3(0, 0, 1), V3(0, -1, 0), V3(1, 0, 0)), (V3(0, 0, -1), V3(0, -1, 0), V3(-1, 0, 0))], g = 512
        return seiten.map { s in
            var b = Bild(g, g)
            for y in 0..<g { for x in 0..<g {
                let r = s.0 + s.1 * ((Float(x) + 0.5) / Float(g) * 2 - 1) + s.2 * ((Float(y) + 0.5) / Float(g) * 2 - 1); var c = V3()
                for lage in lagen { for q in lage {
                    let nenner = simd_dot(q.n, r); if nenner > -1e-6 { continue }; let h = auge + r * ((q.d - simd_dot(q.n, auge)) / nenner); var links = false, rechts = false
                    for i in q.p.indices { let k = simd_dot(simd_cross(q.p[(i + 1) % q.p.count] - q.p[i], h - q.p[i]), q.n); if k > 0 { links = true } else if k < 0 { rechts = true } }; if links && rechts { continue }
                    let o = Self.richtung(h) / Blut2.mass - q.s.o, u = simd_dot(o, q.s.p) - 0.5, v = simd_dot(o, q.s.q) - 0.5, bu = u - u.rounded(.down), bv = v - v.rounded(.down)
                    var a = Float(0), farbe = V3()   // weich gemischt wie auf der Grafikkarte, der Himmel ist stark vergrößert
                    for (du, dv, k) in [(0, 0, (1 - bu) * (1 - bv)), (1, 0, bu * (1 - bv)), (0, 1, (1 - bu) * bv), (1, 1, bu * bv)] {
                        let i = ((Int(v.rounded(.down)) + dv) % q.bild.h + q.bild.h) % q.bild.h * q.bild.w + ((Int(u.rounded(.down)) + du) % q.bild.w + q.bild.w) % q.bild.w, f = Int(q.bild.px[i]) * 3, d = k * Float(q.bild.deck[i]) / 255
                        a += d; farbe += V3(Float(Unreal.palette[f]), Float(Unreal.palette[f + 1]), Float(Unreal.palette[f + 2])) * d
                    }
                    c = c * (1 - a) + farbe; break
                } }
                b.px[y * g + x] = Unreal.farbe(Int(c.x), Int(c.y), Int(c.z))
            } }
            return b
        }
    }
}
extension [String: Blood2Karte.Wert] {
    func text(_ n: String) -> String? { if case .text(let t)? = self[n], !t.isEmpty { t } else { nil } }
    func zahl(_ n: String) -> Float? { if case .zahl(let z)? = self[n] { z } else { nil } }
    func vektor(_ n: String) -> V3? { if case .vektor(let v)? = self[n] { v } else { nil } }
}
