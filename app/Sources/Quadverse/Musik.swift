import Foundation

/// Doom, Duke Nukem 3D und Unreal Tournament speichern Musik als Noten. Hier werden daraus Klangdateien, einmal beim Import.
/// Doom und Duke klingen wie auf einer AdLib-Karte: FM-Synthese mit den Instrumenten, die im jeweiligen Spiel liegen. Unreal bringt seine Klangproben selbst mit.
struct Lied { var werte: [Float], kanaele = 1, schleife = 0; static let rate = 22050   // schleife: Hier geht es nach dem Ende weiter, in Zeitschritten
    /// Vorspann und Schleife als WAV, beide so laut wie die Musik der anderen Spiele
    func dateien() -> [Bytes] {
        let laut = (werte.reduce(0) { $0 + $1 * $1 } / Float(max(1, werte.count))).squareRoot(), g = laut > 0 ? 0.18 / laut : 1, teil = schleife * kanaele
        let w = werte.map { let x = $0 * g; return abs(x) < 0.7 ? x : (x < 0 ? -1 : 1) * (0.7 + 0.3 * tanhf((abs(x) - 0.7) / 0.3)) }   // Spitzen weich begrenzen
        return (teil > 0 ? [Array(w[..<teil]), Array(w[teil...])] : [w]).map { wav($0, rate: Self.rate, pegel: nil, kanaele: kanaele) }
    }
}

// MARK: Noten

struct Ton { enum Art { case an, aus, programm, lautstaerke, biegung, still }; var zeit: Double, art: Art, kanal: Int, a = 0, b = 0.0 }   // a: Note oder Programm, b: Anschlag, Lautstärke 0 bis 127 oder Halbtöne

/// MUS aus Doom: 140 Schritte je Sekunde, Kanal 15 ist das Schlagzeug.
func leseMus(_ d: Bytes) throws -> (toene: [Ton], dauer: Double) {
    guard d.name(0, 3) == "MUS" else { throw ImportFehler(text: "Doom: damaged music.") }
    var o = d.u16(6), t = 0.0, aus: [Ton] = [], anschlag = [Double](repeating: 127, count: 16)
    func n() -> Int { defer { o += 1 }; return o < d.count ? Int(d[o]) : 0x60 }
    while o < d.count {
        let e = n(), k = e & 15
        switch e >> 4 & 7 {
        case 0: aus.append(Ton(zeit: t, art: .aus, kanal: k, a: n() & 127))
        case 1: let x = n(); if x & 128 != 0 { anschlag[k] = Double(n() & 127) }; aus.append(Ton(zeit: t, art: .an, kanal: k, a: x & 127, b: anschlag[k]))
        case 2: aus.append(Ton(zeit: t, art: .biegung, kanal: k, b: Double(n() - 128) / 64))
        case 3: if [10, 11].contains(n()) { aus.append(Ton(zeit: t, art: .still, kanal: k)) }
        case 4: let c = n(), v = n(); if c == 0 { aus.append(Ton(zeit: t, art: .programm, kanal: k, a: v)) } else if c == 3 { aus.append(Ton(zeit: t, art: .lautstaerke, kanal: k, b: Double(min(127, v)))) }
        case 6: return (aus, t)
        default: break
        }
        if e & 128 != 0 { var p = 0, x = 128; while x & 128 != 0 { x = n(); p = p << 7 | x & 127; if o >= d.count { break } }; t += Double(p) / 140 }
    }
    return (aus, t)
}
/// MIDI aus Duke. Manche Spuren gelten nur für bestimmte Soundkarten (Regler 110 und 111), hier zählen die für AdLib.
func leseMidi(_ d: Bytes) throws -> (toene: [Ton], dauer: Double) {
    func gross(_ o: Int, _ n: Int) -> Int { (0..<n).reduce(0) { $0 << 8 | (o + $1 < d.count ? Int(d[o + $1]) : 0) } }
    guard d.name(0, 4) == "MThd" else { throw ImportFehler(text: "Duke Nukem 3D: damaged music.") }
    var o = 14, alle: [(schritt: Int, ton: Ton)] = [], tempo = [(schritt: 0, je: 0.5)], schluss = 0, ende = 0; let teilung = Double(max(1, gross(12, 2)))
    for _ in 0..<gross(10, 2) {
        let bis = min(d.count, o + 8 + gross(o + 4, 4)); o += 8
        var t = 0, st = 0, spur: [(schritt: Int, ton: Ton)] = [], nur: Set<Int> = [], nicht: Set<Int> = [], rpn = [127, 127], weite = 2.0
        func zahl() -> Int { var v = 0; while o < bis { let x = Int(d[o]); o += 1; v = v << 7 | x & 127; if x < 128 { break } }; return v }
        while o < bis {
            t += zahl(); if o < bis, d[o] > 127 { st = Int(d[o]); o += 1 }
            if st == 0xff { let art = gross(o, 1); o += 1; let l = zahl(); if art == 0x51 { tempo.append((t, Double(gross(o, 3)) / 1e6)) }; o += l; continue }
            if st >= 0xf0 { o += zahl(); continue }
            let a = gross(o, 1), b = gross(o + 1, 1), k = st & 15; o += [0xc, 0xd].contains(st >> 4) ? 1 : 2
            func neu(_ art: Ton.Art, _ a: Int = 0, _ b: Double = 0) { spur.append((t, Ton(zeit: 0, art: art, kanal: k, a: a, b: b))) }
            switch (st >> 4, a) {
            case (9, _) where b > 0: neu(.an, a, Double(b))
            case (8, _), (9, _): neu(.aus, a)
            case (0xc, _): neu(.programm, a)
            case (0xe, _): neu(.biegung, 0, Double(b << 7 + a - 8192) / 8192 * weite)
            case (0xb, 7): neu(.lautstaerke, 0, Double(b))
            case (0xb, 100): rpn[0] = b
            case (0xb, 101): rpn[1] = b
            case (0xb, 98), (0xb, 99): rpn = [127, 127]
            case (0xb, 6) where rpn == [0, 0]: weite = Double(b)
            case (0xb, 110): nur.insert(b)
            case (0xb, 111): nicht.insert(b)
            case (0xb, 117): schluss = max(schluss, t)   // Ende der Schleife, sie beginnt in diesen Stücken vorn
            case (0xb, 123): neu(.still)
            default: break
            }
        }
        o = bis; ende = max(ende, t)
        if (nur.isEmpty || !nur.isDisjoint(with: [7, 127])) && nicht.isDisjoint(with: [7, 127]) { alle += spur }
    }
    // Schritte in Sekunden. Gleichzeitiges bleibt in der Reihenfolge der Spuren
    tempo = tempo.enumerated().sorted { ($0.element.schritt, $0.offset) < ($1.element.schritt, $1.offset) }.map(\.element)
    func zeit(_ s: Int) -> Double { var t = 0.0; for (i, x) in tempo.enumerated() where x.schritt < s { t += Double((i + 1 < tempo.count ? min(s, tempo[i + 1].schritt) : s) - x.schritt) / teilung * x.je }; return t }
    let sortiert = alle.enumerated().sorted { ($0.element.schritt, $0.offset) < ($1.element.schritt, $1.offset) }
    return (sortiert.map { var t = $0.element.ton; t.zeit = zeit($0.element.schritt); return t }, zeit(schluss > 0 ? schluss : ende))
}

// MARK: AdLib

/// Ein Instrument: je Register erst Modulator, dann Träger. `hoehe` ist die Note, die erklingt.
struct FMKlang { var viel: (Int, Int), pegel: (Int, Int), ad: (Int, Int), sr: (Int, Int), welle: (Int, Int), rueck: Int, hoehe: Double }
/// Die Instrumente eines Spiels: was zu Kanal, Programm und Note gehört und wie laut Anschlag und Kanal es machen (Dämpfung 0 bis 63).
struct FMBank { let klang: (_ kanal: Int, _ programm: Int, _ note: Int) -> [FMKlang], daempfung: (_ k: FMKlang, _ anschlag: Double, _ lautstaerke: Double) -> (Int, Int) }

/// GENMIDI aus der WAD: 128 Instrumente und 47 Trommeln, manche aus zwei Stimmen
func doomBank(_ g: Bytes) throws -> FMBank {
    guard g.name(0, 7) == "#OPL_II", g.count >= 8 + 175 * 36 else { throw ImportFehler(text: "Doom: damaged instruments.") }
    // Der Treiber hebt leise Töne an. Stufen seiner Tabelle: um 0, 1 oder 2 je Schritt
    var kurve = [0]; for z in "1221221212121212112121121222222122122112121112111111211111011111111011110111011011011011011010110101010110101010101010010101010" { kurve.append(kurve.last! + z.wholeNumberValue!) }
    return FMBank(klang: { kanal, programm, note in
        if kanal == 15, !(35...81).contains(note) { return [] }
        let o = 8 + 36 * (kanal == 15 ? 128 + note - 35 : min(127, programm)), art = g.u16(o), fein = Double(g[o + 2])
        return (0..<(art & 4 != 0 ? 2 : 1)).map { i in
            let s = o + 4 + 16 * i; func r(_ k: Int) -> (Int, Int) { (Int(g[s + k]), Int(g[s + 7 + k])) }
            var n = art & 1 != 0 ? Double(g[o + 3]) : Double((kanal == 15 ? 60 : note) + g.i16(s + 14)); while n < 0 { n += 12 }; while n > 95 { n -= 12 }
            let skala = r(4), pegel = r(5)
            return FMKlang(viel: r(0), pegel: (skala.0 & 0xc0 | pegel.0 & 63, skala.1 & 0xc0 | pegel.1 & 63), ad: r(1), sr: r(2), welle: r(3), rueck: Int(g[s + 6]), hoehe: n + 12 + (i == 1 ? (fein / 2 - 64) / 32 : 0))
        }
    }, daempfung: { k, anschlag, laut in let t = 63 - min(63, kurve[min(127, Int(anschlag))] * 2 * (kurve[min(127, Int(laut))] + 1) >> 9); return (k.rueck & 1 != 0 ? max(k.pegel.0 & 63, t) : k.pegel.0 & 63, t) })
}
/// D3DTIMBR.TMB aus Duke: 256 Instrumente zu 13 Bytes, ab 128 die Trommeln
func dukeBank(_ t: Bytes) throws -> FMBank {
    guard t.count >= 256 * 13 else { throw ImportFehler(text: "Duke Nukem 3D: damaged instruments.") }
    return FMBank(klang: { kanal, programm, note in
        let o = 13 * (kanal == 9 ? 128 + note : programm); func r(_ k: Int) -> (Int, Int) { (Int(t[o + k]), Int(t[o + k + 1])) }
        return [FMKlang(viel: r(0), pegel: r(2), ad: r(4), sr: r(6), welle: r(8), rueck: Int(t[o + 10]), hoehe: Double(Int(Int8(bitPattern: t[o + 11])) + (kanal == 9 ? 0 : note)))]
    }, daempfung: { k, anschlag, laut in
        func d(_ p: Int) -> Int { 63 - ((63 - p & 63) * Int(anschlag + 128) * Int(laut)) >> 15 }
        return (k.rueck & 1 != 0 ? d(k.pegel.0) : k.pegel.0 & 63, d(k.pegel.1))
    })
}

/// Zwei Schwingungen je Stimme, die erste verbiegt die zweite. Formeln des Yamaha YM3812.
/// shortcut: beliebig viele Stimmen statt neun, die Karte ließ überzählige Töne weg; begrenzen, falls das jemand vermisst
private struct Stimme {
    struct Schwinger { var phase: Float = 0, weite: Float = 0, huelle: Float = 511, stufe = 0, an: Float = 0, ab: Float = 0, halt: Float = 0, los: Float = 0, bleibt = false, welle = 0, fest: Float = 0, gewinn: Float = 0, zittern = false }
    let kanal: Int, note: Int, anschlag: Double, klang: FMKlang; var m = Schwinger(), c = Schwinger(), rueck: Float = 0, addiert = false, a1: Float = 0, a2: Float = 0
    static let block = 16, takt: Float = 44100
    static let wellen: [Float] = (0..<4096).map { i in let s = sinf((Float(i & 1023) + 0.5) / 512 * .pi); return switch i >> 10 { case 0: s; case 1: max(0, s); case 2: abs(s); default: i & 256 == 0 ? abs(s) : 0 } }

    init(kanal: Int, note: Int, anschlag: Double, klang: FMKlang) {
        self.kanal = kanal; self.note = note; self.anschlag = anschlag; self.klang = klang
        let r = klang.rueck >> 1 & 7; rueck = r == 0 ? 0 : 4 / Float(1 << (9 - r)); addiert = klang.rueck & 1 != 0
    }
    mutating func stimme(_ biegung: Double, _ d: (Int, Int)) {
        let f = Float(440 * pow(2, (klang.hoehe + biegung - 69) / 12)), roh = f * 1_048_576 / 49716; var block = 0; while block < 7, roh / Float(1 << block) >= 1024 { block += 1 }
        let taste = block * 2 + (roh / Float(1 << block) >= 512 ? 1 : 0), oktave = max(0, 21 + 3 * log2f(f / 5826))   // hohe Töne werden je nach Instrument leiser
        func setze(_ s: inout Schwinger, _ viel: Int, _ pegel: Int, _ ad: Int, _ sr: Int, _ welle: Int, _ d: Int) {
            func rate(_ r: Int) -> Float { if r == 0 { return 0 }; let x = min(63, 4 * r + (viel & 16 != 0 ? taste : taste >> 2)); return Float(4 + x & 3) * Float(1 << (x >> 2)) / 32768 * 49716 / Self.takt * Float(Self.block) }
            s.weite = f * (viel & 15 == 0 ? 0.5 : Float([0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 10, 12, 12, 15, 15][viel & 15])) / Self.takt
            s.an = rate(ad >> 4); s.ab = rate(ad & 15); s.los = rate(sr & 15); s.halt = Float(sr >> 4 == 15 ? 31 : sr >> 4) * 16; s.bleibt = viel & 32 != 0; s.zittern = viel & 64 != 0
            s.welle = (welle & 3) << 10; s.fest = Float(d) * 0.75 + oktave * [0, 1, 0.5, 2][pegel >> 6 & 3]
        }
        setze(&m, klang.viel.0, klang.pegel.0, klang.ad.0, klang.sr.0, klang.welle.0, d.0); setze(&c, klang.viel.1, klang.pegel.1, klang.ad.1, klang.sr.1, klang.welle.1, d.1)
    }
    mutating func los() { m.stufe = 3; c.stufe = 3 }
    /// Ein Block von 16 Werten. Falsch heißt: verklungen
    mutating func spiele(_ aus: UnsafeMutablePointer<Float>, _ w: UnsafePointer<Float>, _ zittern: Float) -> Bool {
        func huelle(_ s: inout Schwinger) -> Float {
            switch s.stufe {
            case 0: s.huelle *= s.an >= 32 ? 0 : expf(-s.an / 8); if s.huelle < 1 { s.huelle = 0; s.stufe = 1 }
            case 1: s.huelle += s.ab; if s.huelle >= s.halt { s.huelle = s.halt; s.stufe = 2 }
            case 2: if !s.bleibt { s.huelle += s.los }
            default: s.huelle += s.los
            }
            s.huelle = min(511, s.huelle); let neu = s.huelle >= 511 ? 0 : powf(10, -(s.fest + s.huelle * 0.1875) / 20), schritt = (neu - s.gewinn) / Float(Self.block); s.phase -= s.phase.rounded(.down); return schritt
        }
        let dm = huelle(&m), dc = huelle(&c), wm = m.weite * (m.zittern ? zittern : 1), wc = c.weite * (c.zittern ? zittern : 1)
        for i in 0..<Self.block {
            m.gewinn += dm; c.gewinn += dc
            let x = w[Int((m.phase + (a1 + a2) * rueck + 8) * 1024) & 1023 | m.welle] * m.gewinn; a2 = a1; a1 = x; m.phase += wm
            let y = w[Int((c.phase + (addiert ? 0 : 4 * x) + 8) * 1024) & 1023 | c.welle] * c.gewinn; c.phase += wc
            aus[i] += addiert ? x + y : y
        }
        return c.huelle < 511 || c.stufe == 0 || addiert && m.huelle < 511
    }
}
func spieleFM(_ noten: (toene: [Ton], dauer: Double), _ bank: FMBank) -> Lied {
    let b = Stimme.block, bloecke = max(1, Int(noten.dauer * Double(Stimme.takt)) / b); var stimmen: [Stimme] = [], n = 0, werte: [Float] = [], puffer = [Float](repeating: 0, count: b), tief: Float = 0; werte.reserveCapacity(bloecke * b / 2)
    var programm = [Int](repeating: 0, count: 16), laut = [Double](repeating: 100, count: 16), biegung = [Double](repeating: 0, count: 16)
    Stimme.wellen.withUnsafeBufferPointer { w in for i in 0..<bloecke {
        while n < noten.toene.count, noten.toene[n].zeit * Double(Stimme.takt) <= Double(i * b) {
            let t = noten.toene[n], k = t.kanal; n += 1
            func stelle() { for s in stimmen.indices where stimmen[s].kanal == k { stimmen[s].stimme(biegung[k], bank.daempfung(stimmen[s].klang, stimmen[s].anschlag, laut[k])) } }
            switch t.art {
            case .an: for s in stimmen.indices where stimmen[s].kanal == k && stimmen[s].note == t.a { stimmen[s].los() }
                for x in bank.klang(k, programm[k], t.a) { var s = Stimme(kanal: k, note: t.a, anschlag: t.b, klang: x); s.stimme(biegung[k], bank.daempfung(x, t.b, laut[k])); stimmen.append(s) }
            case .aus: for s in stimmen.indices where stimmen[s].kanal == k && stimmen[s].note == t.a { stimmen[s].los() }
            case .still: for s in stimmen.indices where stimmen[s].kanal == k { stimmen[s].los() }
            case .programm: programm[k] = t.a
            case .lautstaerke: laut[k] = t.b; stelle()
            case .biegung: biegung[k] = t.b; stelle()
            }
        }
        let zittern = 1 + 0.004 * sinf(Float(i * b % Int(Stimme.takt * 10)) / Stimme.takt * 6.1 * 2 * .pi)
        puffer.withUnsafeMutableBufferPointer { p in
            for x in 0..<b { p[x] = 0 }
            var s = 0; while s < stimmen.count { if stimmen[s].spiele(p.baseAddress!, w.baseAddress!, zittern) { s += 1 } else { stimmen.swapAt(s, stimmen.count - 1); stimmen.removeLast() } }
            for x in stride(from: 0, to: b, by: 2) { let v = (p[x] + p[x + 1]) / 2; tief += (v - tief) * 0.006; werte.append(v - tief) }   // halbe Rate, ohne Gleichanteil
        }
    } }
    return Lied(werte: werte)
}

// MARK: Unreal Tournament

/// Stück im Format von Impulse Tracker, wie es in den UMX-Dateien steckt.
/// shortcut: nur die Effekte, die in den Stücken der vier Arenen vorkommen (A B C D E F G O Q S8 SC SD T und die Lautstärkespalte), erweitern für weitere Maps
func spieleIT(_ d: Bytes) throws -> Lied {
    struct Probe { var werte: [Float] = [], schleife = 0, ende = 0, hin = false, tempo: Double = 8363, laut: Float = 1, voll = 64, mitte: Int?, vibrato = (0, 0, 0) }
    struct Zelle { var note = -1, probe = 0, spalte = -1, effekt = 0, wert = 0 }
    struct Kanal { var probe = -1, ort = 0.0, vor = 1.0, hoehe = 0.0, ziel = 0.0, laut = 64, mitte = 32, still = true, zelle = Zelle(), merk = [Int](repeating: 0, count: 27), zaehler = 0, zitter = (0, 0), links: Float = 0, rechts: Float = 0 }
    let kaputt = ImportFehler(text: "Unreal Tournament: damaged music."); guard d.name(0, 4) == "IMPM", d.count > 0xC0 else { throw kaputt }
    let folge = try d.teil(0xC0, d.u16(0x20)).map(Int.init), o0 = 0xC0 + d.u16(0x20) + 4 * d.u16(0x22), np = d.u16(0x24)
    let proben = try (0..<np).map { i -> Probe in
        let o = d.i32(o0 + 4 * i), f = Int(try d.teil(o, 0x50)[0x12]), n = d.i32(o + 0x30); guard f & 1 != 0, n > 0 else { return Probe() }
        guard f & 12 == 0, d[o + 0x2E] & 1 != 0 else { throw kaputt }   // Stereo und gepackte Proben kommen nicht vor
        let r = try d.teil(d.i32(o + 0x48), f & 2 != 0 ? 2 * n : n), w = f & 2 != 0 ? (0..<n).map { Float(r.i16(2 * $0)) / 32768 } : r.map { Float(Int8(bitPattern: $0)) / 128 }
        let a = max(0, d.i32(o + 0x34)), e = min(n, d.i32(o + 0x38)), kreis = f & 16 != 0 && e > a
        return Probe(werte: w, schleife: kreis ? a : 0, ende: kreis ? e : 0, hin: f & 64 != 0, tempo: Double(d.i32(o + 0x3C)), laut: Float(d[o + 0x11]) / 64, voll: Int(d[o + 0x13]), mitte: d[o + 0x2F] & 128 != 0 ? Int(d[o + 0x2F] & 127) : nil, vibrato: (Int(d[o + 0x4C]), Int(d[o + 0x4D]), Int(d[o + 0x4E])))
    }
    let muster = try (0..<d.u16(0x26)).map { i -> [[(Int, Zelle)]] in
        let p = d.i32(o0 + 4 * np + 4 * i); if p == 0 { return Array(repeating: [], count: 64) }
        let b = try d.teil(p + 8, d.u16(p)); var o = 0, reihen: [[(Int, Zelle)]] = [[]], maske = [Int](repeating: 0, count: 64), alt = [Zelle](repeating: Zelle(), count: 64)
        func n() -> Int { defer { o += 1 }; return o < b.count ? Int(b[o]) : 0 }
        while reihen.count <= d.u16(p + 2), o < b.count {
            let c = n(); if c == 0 { reihen.append([]); continue }
            let k = (c - 1) & 63; if c & 128 != 0 { maske[k] = n() }; let m = maske[k]; var z = Zelle()
            if m & 1 != 0 { alt[k].note = n() }; if m & 2 != 0 { alt[k].probe = n() }; if m & 4 != 0 { alt[k].spalte = n() }; if m & 8 != 0 { alt[k].effekt = n(); alt[k].wert = n() }
            if m & 0x11 != 0 { z.note = alt[k].note }; if m & 0x22 != 0 { z.probe = alt[k].probe }; if m & 0x44 != 0 { z.spalte = alt[k].spalte }; if m & 0x88 != 0 { z.effekt = alt[k].effekt; z.wert = alt[k].wert }
            reihen[reihen.count - 1].append((k, z))
        }
        while reihen.count < d.u16(p + 2) { reihen.append([]) }; return Array(reihen.prefix(d.u16(p + 2)))
    }
    var ks = (0..<64).map { i in var k = Kanal(); k.mitte = min(64, Int(d[0x40 + i] & 127)); return k }; let stumm = (0..<64).map { d[0x40 + $0] & 128 != 0 }, kanalLaut = (0..<64).map { Float(d[0x80 + $0]) / 64 }
    var ordnung = 0, reihe = 0, tempo = max(1, Int(d[0x32])), schlag = max(32, Int(d[0x33])), rest = 0.0, besucht: [Int: Int] = [:], werte: [Float] = []; let rate = Double(Lied.rate)
    func laufe(_ laut: inout Int, _ w: Int, _ takt: Int) {   // Lautstärke ziehen: Dx0 herauf, D0x herunter, mit F nur im ersten Schritt
        let a = w >> 4, b = w & 15; if b == 15, a > 0 { if takt == 0 { laut += a } } else if a == 15, b > 0 { if takt == 0 { laut -= b } } else if takt > 0 { laut += b == 0 ? a : a == 0 ? -b : 0 }; laut = max(0, min(64, laut))
    }
    func schlage(_ k: inout Kanal, _ z: Zelle) {   // Ton neu anschlagen
        guard k.probe >= 0 else { return }; k.hoehe = Double(z.note - 60); k.ort = 0; k.vor = 1; k.still = false; k.zitter = (0, 0)
        if z.effekt == 15 { let o = k.merk[15] * 256; k.ort = o < proben[k.probe].werte.count ? Double(o) : 0 }
    }
    while werte.count < Lied.rate * 2 * 600 {
        while ordnung < folge.count, folge[ordnung] == 254 { ordnung += 1 }
        if ordnung >= folge.count || folge[ordnung] >= muster.count { if ordnung == 0 { throw kaputt }; ordnung = 0; reihe = 0; if besucht.isEmpty { throw kaputt } }
        while folge[ordnung] == 254 { ordnung += 1 }
        let marke = ordnung << 12 | reihe; if let s = besucht[marke] { return Lied(werte: werte, kanaele: 2, schleife: s) }; besucht[marke] = werte.count / 2
        let inhalt = muster[folge[ordnung]]; for i in 0..<64 { ks[i].zelle = Zelle() }; if reihe < inhalt.count { for (k, z) in inhalt[reihe] { ks[k].zelle = z } }
        var sprung: Int?, bruch: Int?
        for k in ks.indices {
            let z = ks[k].zelle, w = z.wert, e = z.effekt; if e > 0, e < 27, w > 0 { ks[k].merk[e] = w; if [5, 6, 7].contains(e) { ks[k].merk[5] = w; ks[k].merk[6] = w; ks[k].merk[7] = w } }
            switch e { case 1 where w > 0: tempo = w; case 2: sprung = w; case 3: bruch = w; case 20 where w >= 32: schlag = w; default: break }
        }
        for takt in 0..<tempo {
            for i in ks.indices {
                let z = ks[i].zelle, e = z.effekt, w = e < 27 ? ks[i].merk[e] : 0, spaet = e == 19 && w >> 4 == 13 ? w & 15 : 0
                if takt == spaet {
                    let gleitet = e == 7 && !ks[i].still
                    if z.probe > 0, z.probe <= np { if !gleitet, (0..<120).contains(z.note) { ks[i].probe = z.probe - 1 }; ks[i].laut = proben[z.probe - 1].voll; if let m = proben[z.probe - 1].mitte { ks[i].mitte = m } }
                    if z.note >= 0, z.note < 120 { if gleitet { ks[i].ziel = Double(z.note - 60) } else { schlage(&ks[i], z); ks[i].ziel = ks[i].hoehe } } else if z.note == 254 { ks[i].still = true }
                    if (0...64).contains(z.spalte) { ks[i].laut = z.spalte } else if (128...192).contains(z.spalte) { ks[i].mitte = z.spalte - 128 }
                }
                switch e {
                case 4: laufe(&ks[i].laut, w, takt)
                case 5, 6: let v = e == 5 ? -1.0 : 1; if w >= 0xF0 { if takt == 0 { ks[i].hoehe += v * Double(w & 15) / 16 } } else if w >= 0xE0 { if takt == 0 { ks[i].hoehe += v * Double(w & 15) / 64 } } else if takt > 0 { ks[i].hoehe += v * Double(w) / 16 }
                case 7 where takt > 0: let s = Double(w) / 16, a = ks[i].ziel - ks[i].hoehe; ks[i].hoehe += abs(a) <= s ? a : a < 0 ? -s : s
                case 17:   // alle y Schritte neu anschlagen
                    if z.note >= 0, takt == 0 { ks[i].zaehler = 0 } else { ks[i].zaehler += 1 }
                    if ks[i].zaehler >= max(1, w & 15) { ks[i].zaehler = 0; ks[i].ort = 0; ks[i].vor = 1; let l = ks[i].laut, x = w >> 4; ks[i].laut = max(0, min(64, x == 6 ? l * 2 / 3 : x == 7 ? l / 2 : x == 14 ? l * 3 / 2 : x == 15 ? l * 2 : x < 6 ? l - (x == 0 ? 0 : 1 << (x - 1)) : x > 8 ? l + 1 << (x - 9) : l)) }
                case 19 where w >> 4 == 8 && takt == spaet: ks[i].mitte = (w & 15) * 64 / 15
                case 19 where w >> 4 == 12 && takt == max(1, w & 15): ks[i].still = true
                default: break
                }
            }
            rest += rate * 2.5 / Double(schlag); let n = Int(rest); rest -= Double(n)
            let anfang = werte.count; werte.append(contentsOf: repeatElement(0, count: 2 * n))
            for i in ks.indices where !stumm[i] && !ks[i].still && ks[i].probe >= 0 { let p = proben[ks[i].probe]; if p.werte.isEmpty { continue }
                var h = ks[i].hoehe; let v = p.vibrato
                if v.1 > 0 { ks[i].zitter.1 = min(v.1 << 8, ks[i].zitter.1 + v.2); ks[i].zitter.0 += v.0; h += Double(ks[i].zitter.1) / 256 * sin(Double(ks[i].zitter.0) / 128 * .pi) / 64 }
                let schritt = p.tempo * pow(2, h / 12) / rate, laut = Float(ks[i].laut) / 64 * p.laut * kanalLaut[i], r = laut * Float(ks[i].mitte) / 64, l = laut - r, ende = Double(p.ende > 0 ? p.ende : p.werte.count)
                var ort = ks[i].ort, vor = ks[i].vor, kl = ks[i].links, kr = ks[i].rechts
                p.werte.withUnsafeBufferPointer { w in werte.withUnsafeMutableBufferPointer { aus in for x in 0..<n {
                    kl += (l - kl) * 0.02; kr += (r - kr) * 0.02   // kein Knacken bei Sprüngen der Lautstärke
                    let a = Int(ort), b = a + 1 < Int(ende) ? a + 1 : p.ende > 0 ? (p.hin ? a : p.schleife) : a, y = w[a] + (w[b] - w[a]) * Float(ort - Double(a))
                    aus[anfang + 2 * x] += y * kl; aus[anfang + 2 * x + 1] += y * kr; ort += schritt * vor
                    if ort >= ende { if p.ende == 0 { ks[i].still = true; break }; if p.hin { vor = -1; ort = max(Double(p.schleife), 2 * ende - ort - 0.001) } else { ort = Double(p.schleife) + (ort - ende).truncatingRemainder(dividingBy: ende - Double(p.schleife)) } }
                    if vor < 0, ort < Double(p.schleife) { vor = 1; ort = min(ende - 1, 2 * Double(p.schleife) - ort) }
                } } }
                ks[i].ort = ort; ks[i].vor = vor; ks[i].links = kl; ks[i].rechts = kr
            }
        }
        if let s = sprung { ordnung = s; reihe = bruch ?? 0 } else if let b = bruch { ordnung += 1; reihe = b } else { reihe += 1; if reihe >= inhalt.count { reihe = 0; ordnung += 1 } }
    }
    return Lied(werte: werte, kanaele: 2)
}
