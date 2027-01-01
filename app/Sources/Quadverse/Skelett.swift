import Foundation
#if canImport(simd)
import simd
#endif

/// Pose eines Knochens: erst drehen, dann verschieben.
struct Pose {
    var q = simd_quatf(angle: 0, axis: V3(0, 0, 1)), t = V3()
    static func * (a: Pose, b: Pose) -> Pose { Pose(q: a.q * b.q, t: a.q.act(b.t) + a.t) }
    var gegen: Pose { Pose(q: q.inverse, t: -q.inverse.act(t)) }
    func act(_ p: V3) -> V3 { q.act(p) + t }
    /// Drehung aus Unreal: Neigung, Gier, Rollen
    static func dreh(_ r: SIMD3<Int>) -> simd_quatf {
        func grad(_ r: Int) -> Float { Float(r) * .pi / 32768 }
        return simd_quatf(angle: grad(r.y), axis: V3(0, 0, 1)) * simd_quatf(angle: -grad(r.x), axis: V3(0, 1, 0)) * simd_quatf(angle: -grad(r.z), axis: V3(1, 0, 0))
    }
}

/// Modell aus Unreal Tournament 2004 (.ukx): Knochen, Gewichte und Bewegungen. Liefert dieselben Netze wie die Vertexmodelle aus UT99.
final class Skelett {
    struct Knochen { let name: String, eltern: Int, lage: Pose }
    struct Spur { let q: [simd_quatf], t: [V3], zeit: [Float] }
    private(set) var knochen: [Knochen] = [], stoffe: [Int] = [], ecken: [(Int, (Float, Float))] = [], dreiecke: [(Int, Int, Int, stoff: Int)] = []
    private var orte: [V3] = [], gewichte: [(punkt: Int, knochen: Int, teil: Float)] = [], anker: [String: (Int, simd_quatf, V3)] = [:]
    private var folgen: [(name: String, bilder: Int, dauer: Float, spuren: [Int: Spur])] = [], ruhe: [Pose] = []
    private var mass = V3(), mitte = V3(), dreh = Pose().q, oben: Set<Int> = []
    let p: UPaket

    init(_ p: UPaket, _ e: UPaket.Export, _ u: Unreal) throws {
        self.p = p; var o = p.werte(e).1 + 41 + 8
        func liste(_ g: Int, faul: Bool = false) throws -> (Int, Int) { if faul { o += 4 }; let n = try p.anzahl(&o), s = o; o += n * g; guard o <= e.ort + e.laenge else { throw p.kaputt }; return (s, n) }
        _ = try liste(4); let bilder = try (0..<(try p.anzahl(&o))).map { _ in p.ci(&o) }
        mass = p.vek(o); mitte = p.vek(o + 12); dreh = Pose.dreh(SIMD3(p.i32(o + 24), p.i32(o + 28), p.i32(o + 32))); o += 36
        _ = try liste(2); _ = try liste(8); _ = try liste(2); _ = try liste(4); let st = try liste(8); stoffe = (0..<st.1).map { let i = p.i32(st.0 + 8*$0 + 4); return bilder.indices.contains(i) ? bilder[i] : 0 }
        o += 24 + 61; _ = try liste(12)
        for i in 0..<(try p.anzahl(&o)) {
            let n = p.nam(p.ci(&o)); o += 4; let l = Self.lage(p, o, p.vek(o + 16), i == 0); o += 28 + 16 + 4; let v = p.i32(o); o += 4
            guard v >= 0, v <= i else { throw p.kaputt }; knochen.append(Knochen(name: n.lowercased(), eltern: v, lage: l))
        }
        let bewegung = p.ci(&o); o += 4; for _ in 0..<(try p.anzahl(&o)) { _ = try liste(2); o += 4 }; _ = try liste(4)
        let an = (0..<(try p.anzahl(&o))).map { _ in p.nam(p.ci(&o)).lowercased() }, dran = (0..<(try p.anzahl(&o))).map { _ in p.nam(p.ci(&o)).lowercased() }, achsen = try liste(48)
        for i in 0..<min(an.count, dran.count, achsen.1) { guard let k = knochen.firstIndex(where: { $0.name == dran[i] }) else { continue }
            let a = achsen.0 + 48 * i; anker[an[i]] = (k, simd_quatf(simd_float3x3(columns: (p.vek(a + 12), p.vek(a + 24), p.vek(a + 36)))), p.vek(a)) }
        for _ in 0..<(try p.anzahl(&o)) {   // Detailstufen: überspringen, das volle Netz steht dahinter
            _ = try liste(4); _ = try liste(16); o += 4; _ = try liste(18); _ = try liste(18); _ = try liste(2); o += 4; _ = try liste(2); o += 4 + 12; _ = try liste(32)
            _ = try liste(8, faul: true); _ = try liste(10, faul: true); _ = try liste(8, faul: true); _ = try liste(12, faul: true); o += 24
        }
        _ = p.ci(&o); let pu = try liste(12, faul: true), ec = try liste(10, faul: true), dr = try liste(12, faul: true), ge = try liste(8, faul: true)
        orte = (0..<pu.1).map { p.vek(pu.0 + 12*$0) }; ecken = (0..<ec.1).map { (p.u16(ec.0 + 10*$0), (p.f32(ec.0 + 10*$0 + 2), p.f32(ec.0 + 10*$0 + 6))) }
        dreiecke = (0..<dr.1).map { let a = dr.0 + 12*$0; return (p.u16(a), p.u16(a + 2), p.u16(a + 4), p.b(a + 6)) }
        gewichte = (0..<ge.1).map { let a = ge.0 + 8*$0; return (p.u16(a + 4), p.u16(a + 6), p.f32(a)) }.filter { $0.0 < pu.1 && $0.1 < knochen.count }
        ruhe = kette(knochen.map(\.lage)).map(\.gegen)
        if let s = knochen.firstIndex(where: { $0.name == "bip01 spine" }) { oben = [s]; for i in knochen.indices where i > 0 && oben.contains(knochen[i].eltern) { oben.insert(i) } }
        if let (q, a) = u.objekt(p, bewegung, "MeshAnimation") { try bewegungen(q, a) }
    }
    /// Unreal legt die Drehung aller Knochen außer der Wurzel umgekehrt ab.
    private static func lage(_ p: UPaket, _ o: Int, _ t: V3, _ wurzel: Bool) -> Pose { let k: Float = wurzel ? 1 : -1; return Pose(q: simd_quatf(ix: k * p.f32(o), iy: k * p.f32(o + 4), iz: k * p.f32(o + 8), r: p.f32(o + 12)).normalized, t: t) }

    private func bewegungen(_ p: UPaket, _ e: UPaket.Export) throws {
        var o = p.werte(e).1 + 4
        func liste(_ g: Int) throws -> (Int, Int) { let n = try p.anzahl(&o), s = o; o += n * g; guard o <= e.ort + e.laenge else { throw p.kaputt }; return (s, n) }
        let ziel = try (0..<(try p.anzahl(&o))).map { _ -> Int? in let n = p.nam(p.ci(&o)).lowercased(); o += 8; return knochen.firstIndex { $0.name == n } }
        var teile: [(Float, [Int: Spur])] = []
        for _ in 0..<(try p.anzahl(&o)) {
            let dauer = p.f32(o + 12); o += 24; _ = try liste(4); var sp: [Int: Spur] = [:]; let n = try p.anzahl(&o)
            for i in 0...n {   // die letzte Spur bewegt die ganze Figur, das übernimmt hier das Spiel
                o += 4; let q = try liste(16), t = try liste(12), z = try liste(4); guard i < n, i < ziel.count, let k = ziel[i], q.1 > 0, t.1 > 0 else { continue }
                sp[k] = Spur(q: (0..<q.1).map { Self.lage(p, q.0 + 16*$0, V3(), k == 0).q }, t: (0..<t.1).map { p.vek(t.0 + 12*$0) }, zeit: (0..<z.1).map { p.f32(z.0 + 4*$0) })
            }
            teile.append((dauer, sp))
        }
        for i in 0..<(try p.anzahl(&o)) {
            o += 4; let n = p.nam(p.ci(&o)).lowercased(); for _ in 0..<(try p.anzahl(&o)) { _ = p.ci(&o) }
            let zahl = p.i32(o + 4); o += 8; for _ in 0..<(try p.anzahl(&o)) { o += 4; _ = p.ci(&o); _ = p.ci(&o) }; o += 4
            if i < teile.count, zahl > 0 { folgen.append((n, zahl, teile[i].0, teile[i].1)) }
        }
    }

    private func kette(_ l: [Pose]) -> [Pose] { var z: [Pose] = []; for (i, k) in knochen.enumerated() { z.append(i == 0 ? l[0] : z[k.eltern] * l[i]) }; return z }
    private func stellung(_ f: (name: String, bilder: Int, dauer: Float, spuren: [Int: Spur]), _ bild: Int) -> [Pose] {
        let zeit = Float(bild) * f.dauer / Float(f.bilder)
        return knochen.indices.map { k in
            guard let s = f.spuren[k] else { return knochen[k].lage }
            let j = max(0, (s.zeit.firstIndex { $0 > zeit } ?? s.zeit.count) - 1), n = min(j + 1, s.zeit.count - 1), a = n > j ? (zeit - s.zeit[j]) / (s.zeit[n] - s.zeit[j]) : 0
            func q(_ i: Int) -> simd_quatf { s.q[min(max(0, i), s.q.count - 1)] }; func t(_ i: Int) -> V3 { s.t[min(max(0, i), s.t.count - 1)] }
            return Pose(q: simd_slerp(q(j), q(n), a), t: t(j) + (t(n) - t(j)) * a)
        }
    }
    /// Bild 0 ist die Grundstellung, dann folgen alle Bewegungen hintereinander. „a+b“ nimmt die Beine aus a und den Oberkörper aus b.
    /// „a@k“ dreht den Knochen k während der Folge a einmal um die Längsachse der Waffe, das macht im Original der Programmcode.
    /// „a%k“ dreht den Knochen k vor der Folge a in vier Bildern um ein Drittel weiter.
    private func lagen(_ f: Int, _ plan: [(a: Int, b: Int?, start: Int, zahl: Int, lauf: Int?)]) -> [Pose] {
        guard let s = plan.last(where: { f >= $0.start }) else { return kette(knochen.map(\.lage)) }
        let vor = s.b == -1 ? 4 : 0, drittel = vor == 0 ? nil : Float(min(f - s.start + 1, vor)) / Float(vor) / 3
        var l = stellung(folgen[s.a], max(0, f - s.start - vor)); if let b = s.b, b >= 0 { let h = stellung(folgen[b], (f - s.start) % folgen[b].bilder); for k in oben { l[k] = h[k] } }
        if let k = s.lauf { let achse = (dreh * kette(l)[k].q).inverse.act(V3(1, 0, 0)); l[k].q = l[k].q * simd_quatf(angle: (drittel ?? Float(f - s.start) / Float(s.zahl)) * 2 * .pi, axis: simd_normalize(achse)) }
        return kette(l)
    }
    /// In Unreal-Einheiten, Blick nach +x, y nach links wie in Quake.
    func netz(_ mischung: [String] = []) -> (netz: Unreal.Netz, hand: (Int) -> (V3) -> V3, ort: (String, Int) -> V3?) {
        var plan: [(a: Int, b: Int?, start: Int, zahl: Int, lauf: Int?)] = [], namen: [String: (start: Int, zahl: Int)] = [:], n = 1
        for (i, f) in folgen.enumerated() { plan.append((i, nil, n, f.bilder, nil)); namen[f.name] = (n, f.bilder); n += f.bilder }
        for m in mischung where m.contains("@") { let t = m.split(separator: "@").map(String.init); guard let a = folgen.firstIndex(where: { $0.name == t[0] }), let k = knochen.firstIndex(where: { $0.name == t[1] }) else { continue }
            plan.append((a, nil, n, folgen[a].bilder, k)); namen[m] = (n, folgen[a].bilder); n += folgen[a].bilder }
        for m in mischung where m.contains("%") { let t = m.split(separator: "%").map(String.init); guard let a = folgen.firstIndex(where: { $0.name == t[0] }), let k = knochen.firstIndex(where: { $0.name == t[1] }) else { continue }
            plan.append((a, -1, n, folgen[a].bilder + 4, k)); namen[m] = (n, folgen[a].bilder + 4); n += folgen[a].bilder + 4 }
        for m in mischung { let t = m.split(separator: "+").map(String.init); guard t.count == 2, let a = folgen.firstIndex(where: { $0.name == t[0] }), let b = folgen.firstIndex(where: { $0.name == t[1] }) else { continue }
            plan.append((a, b, n, folgen[a].bilder, nil)); namen[m] = (n, folgen[a].bilder); n += folgen[a].bilder }
        func welt(_ v: V3) -> V3 { let a = dreh.act((v - mitte) * mass); return V3(a.x, -a.y, a.z) }
        func punkte(_ f: Int) -> [V3] {
            let k = zip(lagen(f, plan), ruhe).map { $0 * $1 }; var z = [V3](repeating: V3(), count: orte.count), voll = [Float](repeating: 0, count: orte.count)
            for g in gewichte { z[g.punkt] += k[g.knochen].act(orte[g.punkt]) * g.teil; voll[g.punkt] += g.teil }
            return z.indices.map { welt(voll[$0] > 0 ? z[$0] / voll[$0] : orte[$0]) }
        }
        let halter = anker["righthand"]
        func hand(_ f: Int) -> (V3) -> V3 {
            guard let h = halter else { return { $0 } }; let l = lagen(f, plan)[h.0] * Pose(q: h.1, t: h.2), ort = welt(l.t), q = dreh * l.q
            return { let a = q.act(V3($0.x, -$0.y, $0.z)); return ort + V3(a.x, -a.y, a.z) }
        }
        return (Unreal.Netz(folgen: namen, texturen: [], stoffe: stoffe, ecken: ecken, dreiecke: dreiecke, punkte: punkte, bilder: n, hand: nil), hand, { name, f in self.knochen.firstIndex { $0.name == name }.map { welt(self.lagen(f, plan)[$0].t) } })
    }
}

extension Unreal {
    /// Sucht ein Objekt dieser Art, auch in anderen Paketen.
    func objekt(_ p: UPaket, _ i: Int, _ art: String) -> (UPaket, UPaket.Export)? {
        if i > 0, i <= p.exporte.count { return p.klasse(p.exporte[i - 1]) == art ? (p, p.exporte[i - 1]) : nil }
        let t = p.voll(i).split(separator: ".").map(String.init); guard i < 0, t.count > 1, let q = try? paket(t[0]) else { return nil }
        return q.export(t.last!, art).map { (q, $0) }
    }
    /// UT2004 legt um Texturen Shader, Mischer und Bewegungen. Gesucht ist das Bild darunter; `durch` heißt, seine Deckkraft zählt.
    func textur(_ p: UPaket, _ i: Int, _ tiefe: Int = 0) -> (p: UPaket, e: UPaket.Export, durch: Bool)? {
        guard i != 0, tiefe < 8 else { return nil }; var q = p, e: UPaket.Export
        if i > 0 { guard i <= p.exporte.count else { return nil }; e = p.exporte[i - 1] }
        else {
            let voll = p.voll(i), t = voll.split(separator: ".").map(String.init); guard t.count > 1, let x = try? paket(t[0]) else { return nil }; q = x
            let art = p.importe[-i - 1].klasse, passt = x.exporte.indices.filter { x.exporte[$0].name.caseInsensitiveCompare(t.last!) == .orderedSame && x.klasse(x.exporte[$0]) == art }
            guard let k = passt.first(where: { x.voll($0 + 1).caseInsensitiveCompare(t.dropFirst().joined(separator: ".")) == .orderedSame }) ?? passt.first else { return nil }; e = x.exporte[k]
        }
        let w = q.werte(e).0; if q.klasse(e) == "Texture" { return (q, e, w.ja("bMasked") || w.ja("bAlphaTexture")) }
        for n in ["Diffuse", "Material", "Material1", "Material2", "SelfIllumination", "FallbackMaterial"] { if let k = w.objekt(n), let r = textur(q, k, tiefe + 1) { return (r.p, r.e, q.klasse(e) == "Shader" ? w.objekt("Opacity") ?? 0 != 0 || w.zahl("OutputBlending") == 1 : r.durch || w.ja("AlphaTest")) } }
        return nil
    }
    enum Mischung { case dicht, maske, glas, licht }   // licht: wird auf den Hintergrund addiert
    /// Wie ein Material auf den Hintergrund kommt. nil = unsichtbar.
    func mischung(_ p: UPaket, _ i: Int, _ tiefe: Int = 0) -> Mischung? {
        guard i != 0, tiefe < 8 else { return .dicht }; var q = p, k = i
        if i < 0 {
            let t = p.voll(i).split(separator: ".").map(String.init); guard t.count > 1, let x = try? paket(t[0]) else { return .dicht }; q = x
            guard let j = x.exporte.indices.first(where: { x.exporte[$0].name.caseInsensitiveCompare(t.last!) == .orderedSame && x.klasse(x.exporte[$0]) == p.importe[-i - 1].klasse }) else { return .dicht }; k = j + 1
        }
        guard k <= q.exporte.count else { return .dicht }; let w = q.werte(q.exporte[k - 1]).0
        switch q.klasse(q.exporte[k - 1]) {
        case "Texture": return w.ja("bMasked") ? .maske : w.ja("bAlphaTexture") ? .glas : .dicht
        case "Shader":
            switch w.zahl("OutputBlending") ?? 0 { case 1: return .maske; case 2, 6: return .glas; case 3, 5: return .licht; case 4: return nil
            default: guard let o = w.objekt("Opacity"), o != 0 else { return .dicht }; return textur(q, o)?.e.name == textur(q, w.objekt("Diffuse") ?? 0)?.e.name && textur(q, o)?.durch == true && mischung(q, o) == .maske ? .maske : .glas }
        case "FinalBlend":
            switch w.zahl("FrameBufferBlending") ?? 0 { case 2, 1, 3, 5: return .glas; case 4, 6: return .licht; case 7: return nil; default: return w.ja("AlphaTest") ? .maske : mischung(q, w.objekt("Material") ?? 0, tiefe + 1) }
        default: for n in ["Material", "Material1", "FallbackMaterial"] { if let m = w.objekt(n), m != 0 { return mischung(q, m, tiefe + 1) } }; return .dicht
        }
    }
    /// „Paket.Name“, gleich ob Textur, Shader oder Mischer
    func textur(_ n: String) throws -> (p: UPaket, e: UPaket.Export, durch: Bool) {
        let t = n.split(separator: ".").map(String.init), p = try paket(t.first ?? "")
        let i = p.exporte.indices.filter { p.exporte[$0].name.caseInsensitiveCompare(t.last!) == .orderedSame && !["Package", "StaticMesh", "SkeletalMesh"].contains(p.klasse(p.exporte[$0])) }
        guard let k = i.first(where: { t.count > 2 && p.voll($0 + 1).caseInsensitiveCompare(t.dropFirst().joined(separator: ".")) == .orderedSame }) ?? i.first, let r = textur(p, k + 1) else { throw ImportFehler(text: "Unreal Tournament 2004: texture \(n) is missing.") }
        return r
    }

    struct Festes { let stoffe: [(ref: Int, fest: Bool)], punkte: [V3], st: [(Float, Float)], dreiecke: [(Int, Int, Int, stoff: Int)], huelle: Int, schlicht: Bool }   // huelle: vereinfachter Körper für Treffer
    /// Unbewegtes Modell (.usx), y zeigt noch nach rechts wie in Unreal.
    func festes(_ p: UPaket, _ e: UPaket.Export) throws -> Festes {
        let (w, start) = p.werte(e); var o = start + 41
        func liste(_ g: Int) throws -> (Int, Int) { let n = try p.anzahl(&o), s = o; o += n * g; guard o <= e.ort + e.laenge else { throw p.kaputt }; return (s, n) }
        let teile = try liste(14); o += 25; let v = try liste(24); o += 4; _ = try liste(4); o += 4; _ = try liste(4); o += 4; var uv = (0, 0)
        for i in 0..<(try p.anzahl(&o)) { let l = try liste(8); o += 8; if i == 0 { uv = l } }
        let ix = try liste(2); o += 4; _ = try liste(2); o += 4; let huelle = p.ci(&o)
        var stoffe: [(Int, Bool)] = []
        if case .bytes(let a, _)? = w["Materials"]?[0] { var q = a; for _ in 0..<(try p.anzahl(&q)) { let (m, ende) = p.werte(ab: q); q = ende; stoffe.append((m.objekt("Material") ?? 0, m["EnableCollision"] == nil || m.ja("EnableCollision"))) } }
        var dr: [(Int, Int, Int, stoff: Int)] = []
        for t in 0..<teile.1 { let a = teile.0 + 14 * t, von = p.u16(a + 4), zahl = p.u16(a + 12)
            for k in 0..<zahl { let d = (0..<3).map { p.u16(ix.0 + 2 * (von + 3*k + $0)) }; if von + 3*k + 2 < ix.1, d.max()! < v.1, Set(d).count == 3 { dr.append((d[0], d[1], d[2], t)) } } }
        func schalter(_ n: String) -> Bool { w[n] == nil || w.ja(n) }
        return Festes(stoffe: stoffe, punkte: (0..<v.1).map { p.vek(v.0 + 24*$0) }, st: (0..<v.1).map { $0 < uv.1 ? (p.f32(uv.0 + 8*$0), p.f32(uv.0 + 8*$0 + 4)) : (0, 0) }, dreiecke: dr, huelle: huelle, schlicht: schalter("UseSimpleBoxCollision"))
    }
    func festesNetz(_ p: UPaket, _ e: UPaket.Export) throws -> Netz {
        let f = try festes(p, e), pt = f.punkte.map { V3($0.x, -$0.y, $0.z) }
        return Netz(folgen: [:], texturen: [], stoffe: f.stoffe.map(\.ref), ecken: f.st.enumerated().map { ($0.offset, $0.element) }, dreiecke: f.dreiecke, punkte: { _ in pt }, bilder: 1, hand: nil)
    }
}
