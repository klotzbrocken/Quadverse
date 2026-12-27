import Foundation
#if canImport(simd)
import simd
#endif
#if canImport(AVFoundation)
import AVFoundation
#endif

/// Star Trek: Elite Force II. Das Spiel von Ritual beruht auf Quake 3, hat aber eigene Formate: Modelle mit Knochen (.skb), Bewegungen (.ska) und Beschreibungen (.tik).
extension Wolf {
    /// `u`: Abbild einer der beiden CDs, dann liegt das andere daneben, oder eine .pk3 im Ordner base des eingerichteten Spiels
    static func eliteForce(_ u: URL) throws -> Wolf {
        let ordner = u.deletingLastPathComponent(), da = ((try? FileManager.default.contentsOfDirectory(atPath: ordner.path)) ?? []).sorted(); var p: [String: (u: URL, ab: Int, lang: Int)] = [:]
        if u.pathExtension.lowercased() == "pk3" {
            for n in da where n.lowercased().hasSuffix(".pk3") { let q = ordner.appending(path: n); if let f = fopen(q.path, "rb") { fseek(f, 0, SEEK_END); p[n.uppercased()] = (q, 0, Int(ftell(f))); fclose(f) } }
        } else {
            // Unter Windows scheitert die Liste eines Ordners manchmal an einem einzigen fremden Eintrag. Darum auch der eigene Name mit der anderen Nummer.
            var paar = Array(u.lastPathComponent); if let i = paar.lastIndex(where: { "12".contains($0) }) { paar[i] = paar[i] == "1" ? "2" : "1" }
            for q in [u] + (da.filter { $0.lowercased().hasSuffix(".iso") } + [String(paar)]).map({ ordner.appending(path: $0) }) { for (n, o) in isoOrdner(q, ["SETUP", "DATA", "BASE"]) ?? [:] where n.hasSuffix(".PK3") && p[n] == nil { p[n] = (q, o.ab, o.lang) } }
        }
        guard !p.isEmpty else { throw ImportFehler(text: "This is not a CD image of Elite Force II (SETUP/DATA/BASE is missing).") }
        for (n, cd) in [("PAK0.PK3", 1), ("PAK10.PK3", 1), ("PAK15.PK3", 1), ("PAK16.PK3", 2), ("PAK20.PK3", 2), ("PAK30.PK3", 2), ("PAK31.PK3", 2)] where p[n] == nil { throw ImportFehler(text: "\(n) is missing. Put the image of CD \(cd) in the same folder.") }
        return try Wolf(p.sorted { $0.key < $1.key }.map(\.value), "ef", Spiel.ef.titel)
    }

    /// Bild im Format DXT3, das einzige in diesem Spiel: 4 x 4 Punkte je Block, erst die Deckung, dann zwei Farben und ihre Mischungen
    static func dds(_ b: Bytes) throws -> (w: Int, h: Int, px: Bytes) {
        let w = b.i32(16), h = b.i32(12), bw = (w + 3) / 4, bh = (h + 3) / 4; guard b.starts(with: Bytes("DDS ".utf8)), b.name(84, 4) == "DXT3", w > 0, h > 0, w <= 2048, h <= 2048, 128 + bw * bh * 16 <= b.count else { throw ImportFehler(text: "Elite Force II: a picture is damaged.") }
        var z = Bytes(repeating: 255, count: w * h * 4)
        for i in 0..<bw * bh {
            let o = 128 + 16 * i, f = [b.u16(o + 8), b.u16(o + 10)], x0 = i % bw * 4, y0 = i / bw * 4
            let c = f.map { [($0 >> 11) * 255 / 31, ($0 >> 5 & 63) * 255 / 63, ($0 & 31) * 255 / 31] }, farben = [c[0], c[1], (0..<3).map { (2 * c[0][$0] + c[1][$0]) / 3 }, (0..<3).map { (c[0][$0] + 2 * c[1][$0]) / 3 }]
            for y in 0..<min(4, h - y0) { for x in 0..<min(4, w - x0) { let q = ((y0 + y) * w + x0 + x) * 4, k = farben[Int(b[o + 12 + y] >> UInt8(2 * x) & 3)]; for j in 0..<3 { z[q + j] = UInt8(k[j]) }; z[q + 3] = (b[o + 2 * y + x / 2] >> UInt8(4 * (x & 1)) & 15) * 17 } }
        }
        return (w, h, z)
    }
    /// Unterste Zeile zuerst: Die Engine übergeht das Kennzeichen für „oberste zuerst“
    static func alsTga(_ b: (w: Int, h: Int, px: Bytes)) -> Bytes {
        let voll = !stride(from: 3, to: b.px.count, by: 4).contains { b.px[$0] < 255 }; var z = Bytes([0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, UInt8(b.w & 255), UInt8(b.w >> 8), UInt8(b.h & 255), UInt8(b.h >> 8), voll ? 24 : 32, voll ? 0 : 8]); z.reserveCapacity(18 + b.w * b.h * 4)
        for y in (0..<b.h).reversed() { for i in stride(from: y * b.w * 4, to: (y + 1) * b.w * 4, by: 4) { z.append(b.px[i + 2]); z.append(b.px[i + 1]); z.append(b.px[i]); if !voll { z.append(b.px[i + 3]) } } }
        return z
    }

    /// Befehl eines Shaders in den Worten von Quake 3. nil: Er entfällt, dann gilt die Vorgabe der Engine
    static func wieQuake3(_ t: [String]) -> [String]? {
        guard t.count > 1 else { return t }; let rest = Array(t.dropFirst(2))
        switch (t[0], t[1].lowercased()) {
        case ("rgbgen", "default"), ("rgbgen", "global"), ("rgbgen", "add"), ("alphagen", "global"), ("alphagen", "forcedalpha"), ("tcmod", "parallax"), ("nextbundle", _), ("cull", "none") where t[0] != "cull": return nil
        case ("rgbgen", "const"), ("rgbgen", "constant"): return [t[0], "const", "("] + rest.filter { $0 != "(" && $0 != ")" } + [")"]
        case ("rgbgen", "colorwave"): return [t[0], "wave"] + rest.dropFirst(3)
        case ("alphagen", "constant"): return [t[0], "const"] + rest
        case (_, "fromclient"): return [t[0], "vertex"]
        case (_, "fromentity"): return [t[0], "entity"]
        case ("tcmod", "offset") where rest.count > 1: return [t[0], "transform", "1", "0", "0", "1", rest[0], rest[1]]
        case ("tcgen", "angle_based_environment"): return [t[0], "environment"]
        default: return t
        }
    }

    // MARK: Beschreibungen

    /// Was eine .tik über ein Modell sagt: Körper, Stoff jeder Fläche, getauschte Flächen und die Dateien der Bewegungen
    struct Tiki { var modell = "", mass: Float = 1, stoffe: [String: String] = [:], weg: Set<String> = [], tausch: [String: (String, String)] = [:], folgen: [String: String] = [:]; fileprivate var tief: [String: Int] = [:] }
    func tiki(_ n: String) throws -> Tiki { var t = Tiki(); try tiki(n, 0, &t); guard !t.modell.isEmpty else { throw ImportFehler(text: "\(titel): \(n) names no model.") }; return t }
    private func tiki(_ n: String, _ tiefe: Int, _ t: inout Tiki) throws {
        guard tiefe < 8 else { return }; var pfad = "", bilder: String?
        func datei(_ x: String) -> String { let x = Self.sauber(x); return x.contains("/") ? x : Self.sauber(pfad + "/" + x) }
        /// Steht dieselbe Angabe mehrmals in einer Datei, gilt die erste, die weiteren sind die Mannschaftsfarben. Die äußere Datei geht der eingefügten vor.
        func gilt(_ k: String) -> Bool { if let s = t.tief[k], s <= tiefe { return false }; t.tief[k] = tiefe; return true }
        for z in String(decoding: try lies(n), as: UTF8.self).split(whereSeparator: \.isNewline) {
            let k = (z.range(of: "//").map { z[..<$0.lowerBound] } ?? z[...]).split(whereSeparator: { $0.isWhitespace || $0 == "\"" }).map(String.init); guard k.count > 1 else { continue }
            switch k[0].lowercased() {
            case "$include": try? tiki(k[1], tiefe + 1, &t)
            case "path", "animations": pfad = Self.sauber(k[1])
            case "texturepath": bilder = Self.sauber(k[1])
            case "scale" where Float(k[1]) != nil: if gilt("scale") { t.mass = Float(k[1])! }
            case "skelmodel": if gilt("skelmodel") { t.modell = datei(k[1]) }
            case "idle" where k[1].lowercased().hasSuffix(".tan"): if gilt("skelmodel") { t.modell = datei(k[1]) }
            case "replacesurface" where k.count > 3: t.tausch[k[1].lowercased()] = (k[2].lowercased(), Self.sauber(k[3]))
            case "surface":
                let f = k[1].lowercased(); if k.contains(where: { $0.lowercased().hasSuffix("nodraw") }) { t.weg.insert(f) }
                guard k.count > 3, k[2].lowercased() == "shader", gilt("s " + f) else { continue }; let s = Self.sauber(k[3])
                t.stoffe[f] = skript(s) != nil || s.contains("/") && bild(s) != nil ? s : Self.sauber((bilder ?? pfad) + "/" + s)
            default: if k[1].lowercased().hasSuffix(".ska"), gilt("a " + k[0]) { t.folgen[k[0].lowercased()] = datei(k[1]) }
            }
        }
    }

    // MARK: Knochen

    /// Bewegung (.ska): je Bild die Lage jedes Knochens gegen seinen Vorgänger. Drehungen stehen dort umgekehrt.
    struct Bewegung { let namen: [String: Int], bilder: [[Pose]], dauer: Float }
    private static func pose(_ b: Bytes, _ o: Int) -> Pose { let q = (0..<4).map { Float(b.i16(o + 2 * $0)) }; return Pose(q: simd_quatf(ix: -q[0], iy: -q[1], iz: -q[2], r: max(q[3], q[3] == 0 && q[0] == 0 && q[1] == 0 && q[2] == 0 ? 1 : q[3])).normalized, t: V3(Float(b.i16(o + 8)), Float(b.i16(o + 10)), Float(b.i16(o + 12))) / 64) }
    func bewegung(_ n: String) throws -> Bewegung {
        let b = try lies(n), nf = b.i32(76), nk = b.i32(80), on = b.i32(104), of = b.i32(108), je = 40 + 16 * nk; guard b.starts(with: Bytes("SKAN".utf8)), nf > 0, nf < 2000, nk > 0, nk < 256, of + je * nf <= b.count, on + 36 * nk <= b.count else { throw ImportFehler(text: "\(titel): \(n) is damaged.") }
        return Bewegung(namen: Dictionary((0..<nk).map { (b.name(on + 36 * $0 + 4, 32).lowercased(), $0) }) { a, _ in a }, bilder: (0..<nf).map { f in (0..<nk).map { Self.pose(b, of + je * f + 40 + 16 * $0) } }, dauer: b.f32(88) * Float(nf))
    }
    /// Modell am Skelett (.skb). `beine` trägt die Knochen, die im Spiel der Lauf bewegt, während die Arme schießen.
    struct Rumpf {
        struct Flaeche { let name: String, tri: [Int], st: [(Float, Float)], ecken: [[(knochen: Int, teil: Float, ort: V3)]] }
        var knochen: [(name: String, eltern: Int, beine: Bool)] = [], grund: [Pose] = [], flaechen: [Flaeche] = []
        func lage(_ a: Bewegung? = nil, _ f: Int = 0, oben: Bewegung? = nil, _ g: Int = 0) -> [Pose] {
            var z: [Pose] = []
            for (i, k) in knochen.enumerated() {
                let w = k.beine || oben == nil ? a : oben, l = w.flatMap { w in w.namen[k.name].map { w.bilder[min(w.bilder.count - 1, k.beine || oben == nil ? f : g)][$0] } } ?? grund[i]; z.append(k.eltern < 0 ? l : z[k.eltern] * l)
            }
            return z
        }
        func punkt(_ n: String, _ l: [Pose]) -> Pose? { knochen.firstIndex { $0.name == n }.map { l[$0] } }
        func punkte(_ f: Flaeche, _ l: [Pose]) -> [V3] { f.ecken.map { $0.reduce(V3()) { $0 + l[$1.knochen].act($1.ort) * $1.teil } } }
    }
    /// Starres Modell (.tan), hier an einem einzigen Knochen: Punkte als Anteile eines Kastens
    private func starr(_ b: Bytes, _ n: String) throws -> Rumpf {
        var r = Rumpf(), o = b.i32(104); let f = b.i32(100); func v(_ q: Int) -> V3 { V3(b.f32(q), b.f32(q + 4), b.f32(q + 8)) }; r.knochen = [("origin", -1, false)]; r.grund = [Pose()]
        for _ in 0..<b.i32(80) {
            let k = (0..<9).map { b.i32(o + 68 + 4 * $0) }, (ne, nt) = (k[1], k[3]); guard ne >= 0, ne < 20000, nt >= 0, nt < 20000, k[8] > 0, o + k[7] + 8 * ne <= b.count, o + k[4] + 12 * nt <= b.count else { throw ImportFehler(text: "\(titel): \(n) is damaged.") }
            r.flaechen.append(.init(name: b.name(o + 4, 64).lowercased(), tri: (0..<nt * 3).map { max(0, min(ne - 1, b.i32(o + k[4] + 4 * $0))) }, st: (0..<ne).map { (b.f32(o + k[6] + 8 * $0), b.f32(o + k[6] + 8 * $0 + 4)) },
                                    ecken: (0..<ne).map { let q = o + k[7] + 8 * $0; return [(0, 1, V3(Float(b.u16(q)), Float(b.u16(q + 2)), Float(b.u16(q + 4))) * v(f + 24) + v(f + 36))] })); o += k[8]
        }
        return r
    }
    func rumpf(_ n: String) throws -> Rumpf {
        let b = try lies(n); if b.starts(with: Bytes("TAN ".utf8)) { return try starr(b, n) }; let kaputt = ImportFehler(text: "\(titel): \(n) is damaged."), nk = b.i32(76), ok = b.i32(80), og = b.i32(88); var r = Rumpf(), o = b.i32(84)
        guard b.starts(with: Bytes("SKL ".utf8)), nk > 0, nk < 256, b.i32(72) < 65, ok + 72 * nk <= b.count, og + 16 * nk <= b.count else { throw kaputt }
        for i in 0..<nk { let q = ok + 72 * i, v = b.i32(q); guard v < i else { throw kaputt }; r.knochen.append((b.name(q + 8, 64).lowercased(), v, b.i32(q + 4) & 1 != 0)); r.grund.append(Self.pose(b, og + 16 * i)) }
        for _ in 0..<b.i32(72) {
            let nt = b.i32(o + 68), ne = b.i32(o + 72), ot = b.i32(o + 80), ende = b.i32(o + 92); var q = o + b.i32(o + 84), st: [(Float, Float)] = [], ecken: [[(Int, Float, V3)]] = []; guard nt >= 0, nt < 20000, ne >= 0, ne < 20000, ende > 0, o + ot + 12 * nt <= b.count else { throw kaputt }
            for _ in 0..<ne {
                let g = b.i32(q + 20); guard g >= 0, g < 32, q + 24 + 20 * g <= b.count else { throw kaputt }; st.append((b.f32(q + 12), b.f32(q + 16)))
                ecken.append((0..<g).map { let p = q + 24 + 20 * $0; return (max(0, min(nk - 1, b.i32(p))), b.f32(p + 4), V3(b.f32(p + 8), b.f32(p + 12), b.f32(p + 16))) }); q += 24 + 20 * g
            }
            r.flaechen.append(.init(name: b.name(o + 4, 64).lowercased(), tri: (0..<nt * 3).map { max(0, min(ne - 1, b.i32(o + ot + 4 * $0))) }, st: st, ecken: ecken)); o += ende
        }
        return r
    }
    /// Das Modell zu einer Beschreibung, mit den Flächen, die sie aus anderen Dateien einsetzt
    func rumpf(_ t: Tiki) throws -> Rumpf {
        var r = try rumpf(t.modell)
        for (alt, (neu, datei)) in t.tausch.sorted(by: { $0.key < $1.key }) {
            let q = try rumpf(datei), an = q.knochen.map { k in r.knochen.firstIndex { $0.name == k.name } ?? 0 }; guard let f = q.flaechen.first(where: { $0.name == neu }) else { continue }
            let g = Rumpf.Flaeche(name: alt, tri: f.tri, st: f.st, ecken: f.ecken.map { $0.map { (an[$0.knochen], $0.teil, $0.ort) } }); if let i = r.flaechen.firstIndex(where: { $0.name == alt }) { r.flaechen[i] = g } else { r.flaechen.append(g) }
        }
        return r
    }
}

extension Importer {
    /// MP3 wird WAV, die Engine spielt es sonst nicht. WebAssembly hat keinen Dekoder: Dort bleibt die Datei liegen, der Windows-Starter wandelt sie danach um. `name` ohne Endung
    func schreibMP3(_ name: String, _ b: Bytes) throws {
        #if canImport(AVFoundation)
        let roh = ziel.appending(path: name + ".mp3"), wav = ziel.appending(path: name + ".wav"); try schreib(name + ".mp3", b); defer { try? FileManager.default.removeItem(at: roh) }
        let ein = try AVAudioFile(forReading: roh, commonFormat: .pcmFormatInt16, interleaved: true), f = ein.processingFormat
        let aus = try AVAudioFile(forWriting: wav, settings: [AVFormatIDKey: kAudioFormatLinearPCM, AVSampleRateKey: f.sampleRate, AVNumberOfChannelsKey: f.channelCount, AVLinearPCMBitDepthKey: 16, AVLinearPCMIsFloatKey: false], commonFormat: .pcmFormatInt16, interleaved: true)
        guard let puffer = AVAudioPCMBuffer(pcmFormat: f, frameCapacity: 1 << 16) else { throw ImportFehler(text: "\(name) could not be converted.") }
        while ein.framePosition < ein.length { try ein.read(into: puffer); if puffer.frameLength == 0 { break }; try aus.write(from: puffer) }
        #else
        try schreib(name + ".mp3", b)
        #endif
    }
}
