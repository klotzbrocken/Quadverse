import Foundation
#if canImport(simd)
import simd
#endif

/// Ausschnitt aus einer Map von Enemy Territory. Das Format ist bis auf die Nummer das von Quake 3, aber die Maps sind für ein Deathmatch viel zu groß und ihr Licht liegt in eigenen Bildern.
struct EtKarte {
    /// Kasten der Arena, bewegliche Teile, die als Wand stehen bleiben (Nummer des Modells), Sperren vor den Öffnungen (sichtbar), Schacht ohne Leiter mit Ausgang, Startpunkte mit Blick und Plätze der Waren.
    /// Punkte liegen auf dem Boden und stammen aus einer Flutung mit der Kiste des Spielers: Von jedem kommt man zu jedem anderen und zurück.
    struct Arena { let datei: String, a: V3, b: V3, wand: [Int], sperren: [(V3, V3)], schacht: (V3, V3, V3)?, start: String, waren: String }
    static let arenen: [String: Arena] = [
        "etbunker": Arena(datei: "battery", a: V3(1900, -5560, 600), b: V3(4740, -2500, 1660), wand: [2, 4, 5, 6, 3, 21, 22, 24, 25, 28, 29, 31, 32, 33, 34, 39, 40, 50, 51, 59, 60, 62, 64, 87], sperren: [(V3(1880, -4424, 890), V3(1912, -4088, 1170))], schacht: nil,
            start: "2576,-5456,992,60 3568,-2864,896,210 4624,-4528,1032,90 2320,-3856,1152,60 3344,-4368,704,90 3600,-3824,1152,30 2576,-3024,908,0 3536,-5296,992,210 2416,-4592,896,30 2960,-4336,1152,0",
            waren: "2992,-3664,896 3920,-4656,896 4016,-3216,1152 3216,-3216,1128 2960,-4944,992 1968,-4176,896 3632,-3472,896 2640,-3344,1152 4144,-4208,1024 3536,-4368,1152 2864,-4304,896 3408,-4752,892 3280,-3856,704 3056,-2832,896 4624,-4048,1024 3568,-4304,896 4144,-4944,1024 2960,-4144,708 3600,-3376,1152 2384,-4144,896 3120,-5328,992 2288,-3728,960 2928,-3216,896 3728,-5008,896 2576,-4272,1152 2576,-3408,896 3952,-3696,1152 3216,-4432,896 2864,-3952,992 2768,-4688,896 2960,-3472,1152 3440,-3184,896 3312,-3536,1152 2096,-4560,896 3440,-3728,896 2832,-5232,992 3824,-3024,908 2480,-3600,1152"),
        "etoldtown": Arena(datei: "oasis", a: V3(2000, 6128, -960), b: V3(5190, 8300, 500), wand: [22, 23, 25, 26, 30], sperren: [(V3(2040, 6136, -470), V3(2280, 6168, -342)), (V3(2360, 6136, -610), V3(2530, 6168, -446)), (V3(2552, 6136, -650), V3(2724, 6168, -506)), (V3(2776, 6136, -690), V3(2980, 6168, -514))], schacht: (V3(4737, 6145, -860), V3(4927, 6440, -764), V3(5039, 6511, -468)),
            start: "2095,6191,-448,60 5071,7311,-548,210 3119,7983,-192,330 3759,6287,-488,90 2863,6991,-522,240 3855,7439,-496,210 4847,6255,-468,150 2447,7599,-336,0 2863,6223,-656,150 4335,6831,-520,210",
            waren: "3855,8143,-192 3215,7503,-438 3407,6799,-380 4655,7503,-324 2351,6639,-567 3599,7631,-274 2383,7151,-472 4463,7311,-531 3855,6927,-488 4815,6735,-506 2799,7375,-429 3855,7279,-296 4143,6447,-470 3375,6415,-488 3503,7119,-488 3503,7983,-192 2767,6639,-558 2511,6319,-612 4751,7087,-547 4111,7183,-512 3663,6639,-488 2159,6543,-432 3311,7247,-336 3311,7695,-192 2543,6895,-544 5039,6511,-468 2671,7791,-320 4751,7375,-528 3055,7183,-480 3407,6511,-358 3983,6671,-492 4527,6639,-492 2383,7375,-400 4463,7055,-550 3535,6863,-488 3375,6671,-488 4239,7407,-512 4111,6927,-516"),
        "etbank": Arena(datei: "goldrush", a: V3(640, -3136, -640), b: V3(3264, -130, 700), wand: [32, 65], sperren: [(V3(1656, -164, -424), V3(1992, -132, -296)), (V3(648, -744, -360), V3(680, -376, -232))], schacht: nil,
            start: "2992,-2768,-464,180 880,-336,-56,330 816,-2448,-414,0 2896,-656,-460,240 1680,-1328,-384,90 1840,-208,-416,270 3120,-1712,-456,150 1936,-2736,-412,330 720,-1360,-320,330 1136,-656,-416,330",
            waren: "2416,-2096,-376 1520,-2096,-352 2192,-848,-414 2288,-1488,-416 976,-1872,-404 1392,-2832,-416 2928,-2224,-464 2960,-1200,-460 2384,-3024,-398 1680,-720,-416 1168,-1200,-416 2448,-432,-416 1968,-2256,-376 688,-752,-352 720,-1776,-224 2576,-2512,-376 2544,-1104,-416 2704,-1584,-448 2000,-1808,-410 1424,-1680,-352 1200,-2384,-406 2032,-1200,-416 1616,-2544,-416 2064,-496,-416 1008,-1520,-409 2544,-752,-460 1552,-1008,-369 2256,-2736,-406 2064,-3024,-408 1744,-1680,-352 1872,-944,-381 2256,-2352,-376 2800,-944,-460 1936,-1488,-416 912,-2160,-415 1360,-1424,-416 2288,-1840,-408 3120,-2000,-456"),
        "etgarrison": Arena(datei: "oasis", a: V3(8110, 3100, -640), b: V3(9760, 5760, 400), wand: [3, 15, 16, 48], sperren: [(V3(9724, 4056, -492), V3(9756, 4584, -300)), (V3(8470, 5724, -460), V3(8680, 5756, -332)), (V3(8984, 3104, -440), V3(9190, 3136, -312)), (V3(8114, 3128, -232), V3(8146, 3270, -104)), (V3(8114, 4600, -480), V3(8146, 4742, -352))], schacht: nil,
            start: "9551,5647,-224,180 8271,3215,-224,0 8335,4751,-480,330 9647,3727,-224,270 9327,4527,-488,240 8591,5711,-450,270 8847,3727,-488,90 8655,4271,-202,180 9071,3215,-176,180 9103,5231,-416,180",
            waren: "8175,4879,-176 8207,3855,-224 9359,3439,-434 8367,3407,-488 8495,4175,-480 8943,5615,-224 8783,4847,-357 9231,4047,-488 9551,3215,-224 8591,5231,-463 8879,4431,-488 8175,4431,-176 9711,4303,-488 9423,4943,-416 9071,3151,-440 9071,4815,-485 8783,3375,-482 8623,3215,-224 8879,4079,-488 8687,4015,-320 9391,3759,-470 8655,4687,-488 8335,4175,-224 8495,3567,-369 9263,5551,-224 8847,5071,-457 9071,3503,-462 8431,4463,-488 8847,5359,-416 8623,3887,-480 8559,4943,-480 9135,4303,-488 9103,3791,-480 8431,3663,-488 9455,4303,-488 9647,3471,-224 9071,4559,-488 8559,5455,-456"),
    ]
    static let warenfolge: [(String, Int)] = [("item_quad", 120), ("item_health_mega", 60), ("item_armor_body", 60), ("weapon_bfg", 60), ("weapon_rocketlauncher", 30), ("weapon_plasmagun", 30), ("weapon_shotgun", 30), ("weapon_railgun", 30), ("weapon_lightning", 30), ("weapon_grenadelauncher", 30), ("item_armor_combat", 30), ("weapon_rocketlauncher", 30), ("weapon_plasmagun", 30), ("weapon_shotgun", 30),
        ("ammo_rockets", 30), ("ammo_cells", 30), ("ammo_shells", 30), ("ammo_bullets", 30), ("ammo_slugs", 30), ("ammo_lightning", 30), ("ammo_grenades", 30), ("ammo_shells", 30), ("ammo_bullets", 30), ("item_health_large", 30), ("item_health_large", 30), ("item_health", 30), ("item_health", 30), ("item_health", 30), ("item_health", 30), ("item_health", 30), ("item_health_small", 30), ("item_health_small", 30), ("item_health_small", 30), ("item_health_small", 30), ("item_armor_shard", 30), ("item_armor_shard", 30), ("item_armor_shard", 30), ("item_armor_shard", 30)]

    let d: Bytes, w: Wolf, ar: Arena, titel: String; private let teile: [(Int, Int)]
    /// Shader der Map: Name in der Map -> Name im Original, und ob das Licht in den Ecken steckt
    private(set) var stoffe: [String: (String, Bool)] = [:]

    init(_ w: Wolf, _ id: String, _ titel: String) throws {
        guard let a = Self.arenen[id] else { throw ImportFehler(text: "Enemy Territory: arena \(id) is unknown.") }
        self.w = w; ar = a; self.titel = titel; d = try w.lies("maps/\(a.datei).bsp"); let d = d; teile = (0..<17).map { (d.i32(8 + 8 * $0), d.i32(12 + 8 * $0)) }
        guard d.i32(0) == 0x50534249, d.i32(4) == 47, teile.allSatisfy({ $0.0 >= 0 && $0.1 >= 0 && $0.0 + $0.1 <= d.count }) else { throw ImportFehler(text: "Enemy Territory: \(a.datei) is damaged.") }
    }
    private func vek(_ o: Int) -> V3 { V3(d.f32(o), d.f32(o + 4), d.f32(o + 8)) }
    func eintraege() -> [[String: String]] { Q3Bau.objekte(d.name(teile[0].0, teile[0].1)) }
    /// Name eines Shaders in der Map. Mit `ausgangsname` kommt man zum Original zurück.
    static func name(_ n: String, ecken: Bool) -> String { "textures/et/" + (n.hasPrefix("textures/") ? String(n.dropFirst(9)) : n.hasPrefix("models/mapobjects/") ? "m/" + n.dropFirst(18) : n) + (ecken ? "_v" : "") }

    mutating func alsQ3() throws -> Bytes {
        let d = d, l = teile, lo = ar.a, hi = ar.b; func zahl(_ t: Int, _ g: Int) -> Int { l[t].1 / g }
        func beruehrt(_ a: V3, _ b: V3, _ rand: Float = 0) -> Bool { a.x < hi.x + rand && b.x > lo.x - rand && a.y < hi.y + rand && b.y > lo.y - rand && a.z < hi.z + rand && b.z > lo.z - rand }
        // Shader neu nummeriert. Manche Bits bedeuten in Quake 3 etwas anderes
        var schatten = Bytes(), nummern: [String: Int] = [:]
        func shader(_ n: String, _ flaeche: Int, _ inhalt: Int) -> Int { let k = "\(n)|\(flaeche)|\(inhalt)"; if let i = nummern[k] { return i }; schatten.text(n, 64); schatten.le32(flaeche); schatten.le32(inhalt); nummern[k] = nummern.count; return nummern.count - 1 }
        let alt = (0..<zahl(1, 72)).map { i -> (name: String, f: Int, c: Int) in let o = l[1].0 + 72 * i; return (Wolf.sauber(d.name(o, 64)), d.i32(o + 64) & 0x03fdffbf, d.i32(o + 68) & ~0x4040C1C4) }

        // Blätter, die man aus dem Kasten sehen kann
        struct Blatt { var cluster: Int, min: V3, max: V3, fl: [Int], br: [Int] }
        var blatt = (0..<zahl(4, 48)).map { i -> Blatt in let o = l[4].0 + 48 * i; func p(_ q: Int) -> V3 { V3(Float(d.i32(q)), Float(d.i32(q + 4)), Float(d.i32(q + 8))) }
            return Blatt(cluster: d.i32(o), min: p(o + 8), max: p(o + 20), fl: (0..<d.i32(o + 36)).map { d.i32(l[5].0 + 4 * (d.i32(o + 32) + $0)) }, br: (0..<d.i32(o + 44)).map { d.i32(l[6].0 + 4 * (d.i32(o + 40) + $0)) }) }
        let vz = d.i32(l[16].0), vb = d.i32(l[16].0 + 4); var sicht = [Bool](repeating: false, count: max(1, vz)); let hier = Set(blatt.filter { $0.cluster >= 0 && beruehrt($0.min, $0.max) }.map(\.cluster))
        for c in hier { let o = l[16].0 + 8 + vb * c; for x in 0..<vz where d[o + x >> 3] >> UInt8(x & 7) & 1 != 0 { sicht[x] = true } }
        let gesehen = Set(blatt.filter { $0.cluster >= 0 && sicht[$0.cluster] }.flatMap(\.fl))

        // Flächen
        var ecken = Bytes(), zeiger = Bytes(), flaechen = Bytes(), zf = 0, ze = 0, zi = 0, neuF: [Int: Int] = [:]; var licht = EtLicht(w, ar.datei)
        func farbe(_ o: Int) -> SIMD4<UInt8> { SIMD4(d[o], d[o + 1], d[o + 2], d[o + 3]) }
        func schreibe(_ n: String, _ f: Int, _ c: Int, _ art: Int, _ p: [(V3, (Float, Float), (Float, Float), V3, SIMD4<UInt8>)], _ t: [Int], _ lm: Int, _ normale: V3 = V3(), _ pw: Int = 0, _ ph: Int = 0, _ s: V3 = V3(), _ u: V3 = V3()) -> Int {
            for x in [shader(n, f, c), -1, art, ze, p.count, zi, t.count, lm, 0, 0, 0, 0] { flaechen.le32(x) }; for v in [V3(), s, u, normale] { for i in 0..<3 { flaechen.f(v[i]) } }; flaechen.le32(pw); flaechen.le32(ph)
            for e in p { for i in 0..<3 { ecken.f(e.0[i]) }; ecken.f(e.1.0); ecken.f(e.1.1); ecken.f(e.2.0); ecken.f(e.2.1); for i in 0..<3 { ecken.f(e.3[i]) }; for i in 0..<4 { ecken.append(e.4[i]) } }
            t.forEach { zeiger.le32($0) }; ze += p.count; zi += t.count; zf += 1; return zf - 1
        }
        /// Schreibt eine Fläche der Vorlage. Die Leuchtkarte liegt dort in großen Bildern, Quake 3 will Kacheln zu 128 Punkten in der Map
        func uebernimm(_ i: Int, _ weg: V3 = V3()) throws -> Int? {
            let o = l[13].0 + 104 * i, art = d.i32(o + 8), nv = d.i32(o + 16), sh = alt[d.i32(o)], q = l[10].0 + 44 * d.i32(o + 12); guard art >= 1, art <= 3, nv > 0, sh.f & 0x80 == 0 else { return nil }
            var p = (0..<nv).map { k -> (V3, (Float, Float), (Float, Float), V3, SIMD4<UInt8>) in let e = q + 44 * k; return (vek(e) + weg, (d.f32(e + 12), d.f32(e + 16)), (d.f32(e + 20), d.f32(e + 24)), vek(e + 28), farbe(e + 40)) }
            let lm = d.i32(o + 28), himmel = sh.f & 4 != 0; var karte = -3
            if lm >= 0, !himmel { let (k, f) = try licht.kachel(lm, p.map(\.2)); karte = k; for j in p.indices { p[j].2 = f(p[j].2) } }
            let n = Self.name(sh.name, ecken: karte < 0 && !himmel); stoffe[n] = (sh.name, karte < 0 && !himmel)
            return schreibe(n, sh.f, sh.c, art, p, (0..<d.i32(o + 24)).map { d.i32(l[11].0 + 4 * (d.i32(o + 20) + $0)) }, karte, vek(o + 84), d.i32(o + 96), d.i32(o + 100), vek(o + 60), vek(o + 72))
        }
        for i in gesehen.sorted() { if let n = try uebernimm(i) { neuF[i] = n } }
        for i in blatt.indices { blatt[i].fl = blatt[i].cluster >= 0 && sicht[blatt[i].cluster] ? blatt[i].fl.compactMap { neuF[$0] } : [] }

        // Körper: was den Kasten berührt
        var ebenen = Bytes(d[l[2].0..<(l[2].0 + l[2].1)]), brushes = Bytes(), seiten = Bytes(), zb = 0, zs = 0, zp = zahl(2, 16), neuB: [Int: Int] = [:]
        func ebene(_ i: Int) -> (V3, Float) { (vek(l[2].0 + 16 * i), d.f32(l[2].0 + 16 * i + 12)) }
        func kasten(_ b: Int) -> (V3, V3) { let s = l[9].0 + 8 * d.i32(l[8].0 + 12 * b); func e(_ i: Int) -> Float { ebene(d.i32(s + 8 * i)).1 }; return (V3(-e(0), -e(2), -e(4)), V3(e(1), e(3), e(5))) }   // die ersten sechs Seiten sind immer die Achsen
        func koerper(_ s: [(V3, Float, Int)], _ sh: Int) -> Int { for (n, a, k) in s { for i in 0..<3 { ebenen.f(n[i]) }; ebenen.f(a); seiten.le32(zp); seiten.le32(k); zp += 1 }; brushes.le32(zs); brushes.le32(s.count); brushes.le32(sh); zs += s.count; zb += 1; return zb - 1 }
        func quader(_ a: V3, _ b: V3, _ inhalt: Int) -> Int { let sh = shader("textures/common/clip", inhalt & 1 != 0 ? 0 : 0x80, inhalt); return koerper((0..<3).flatMap { k -> [(V3, Float, Int)] in var n = V3(); n[k] = 1; return [(-n, -a[k], sh), (n, b[k], sh)] }, sh) }
        for b in Set(blatt.flatMap(\.br)).sorted() {
            let o = l[8].0 + 12 * b, sh = alt[d.i32(o + 8)], (a, e) = kasten(b); guard sh.c & 0x10039 != 0, beruehrt(a, e, 64) else { continue }
            brushes.le32(zs); brushes.le32(d.i32(o + 4)); brushes.le32(shader("b", sh.f, sh.c)); for s in 0..<d.i32(o + 4) { let q = l[9].0 + 8 * (d.i32(o) + s), k = alt[d.i32(q + 4)]; seiten.le32(d.i32(q)); seiten.le32(shader("b", k.f, sh.c)) }
            zs += d.i32(o + 4); neuB[b] = zb; zb += 1
        }
        for i in blatt.indices { blatt[i].br = blatt[i].br.compactMap { neuB[$0] } }
        /// Alle Blätter, in die ein Kasten ragt
        func blaetter(_ a: V3, _ b: V3) -> [Int] {
            var offen = [0], z: [Int] = []
            while let k = offen.popLast() {
                if k < 0 { z.append(-1 - k); continue }; let o = l[3].0 + 36 * k, (n, a0) = ebene(d.i32(o)), m = (a + b) / 2, h = (b - a) / 2, s = simd_dot(n, m) - a0, r = simd_dot(simd_abs(n), h) + 1
                if s > -r { offen.append(d.i32(o + 4)) }; if s < r { offen.append(d.i32(o + 8)) }
            }
            return z
        }
        func lege(_ a: V3, _ b: V3, fl: [Int] = [], br: [Int] = []) { for i in blaetter(a, b) { blatt[i].fl += fl; blatt[i].br += br } }

        // Tore und Trümmer, die sich im Original bewegen, stehen hier fest
        for e in eintraege() {
            guard let m = Int((e["model"] ?? "").dropFirst()), e["model"]!.hasPrefix("*"), ar.wand.contains(m), l[7].1 >= 40 * (m + 1) else { continue }
            let o = l[7].0 + 40 * m, w = (e["origin"] ?? "0 0 0").split(separator: " ").compactMap { Float($0) }, weg = w.count == 3 ? V3(w[0], w[1], w[2]) : V3(), a = vek(o) + weg, b = vek(o + 12) + weg; guard beruehrt(a, b) else { continue }
            var br: [Int] = []; let fl = try (0..<d.i32(o + 28)).compactMap { try uebernimm(d.i32(o + 24) + $0, weg) }
            for x in 0..<d.i32(o + 36) {
                let q = l[8].0 + 12 * (d.i32(o + 32) + x), sh = alt[d.i32(q + 8)]; if sh.c & 0x10001 == 0 { continue }
                br.append(koerper((0..<d.i32(q + 4)).map { let s = l[9].0 + 8 * (d.i32(q) + $0), (n, k) = ebene(d.i32(s)); return (n, k + simd_dot(n, weg), shader("b", alt[d.i32(s + 4)].f, sh.c)) }, shader("b", sh.f, sh.c)))
            }
            lege(a, b, fl: fl, br: br)
        }

        // Lichtgitter der Vorlage: Helligkeit an einem Ort, für alles, was neu dazukommt
        let welt = eintraege().first ?? [:], g0 = (welt["gridsize"] ?? "64 64 128").split(separator: " ").compactMap { Float($0) }, g = g0.count == 3 ? V3(g0[0], g0[1], g0[2]) : V3(64, 64, 128), m0 = l[7].0
        let von = (vek(m0) / g).rounded(.up) * g, viele = ((vek(m0 + 12) / g).rounded(.down) * g - von) / g + 1
        func hell(_ p: V3) -> SIMD4<UInt8> {
            let c = simd_clamp(((p - von) / g).rounded(.toNearestOrEven), V3(), viele - 1), o = l[15].0 + 8 * Int(c.x + viele.x * (c.y + viele.y * c.z)); guard o + 6 <= l[15].0 + l[15].1 else { return SIMD4(96, 96, 96, 255) }
            let r = (0..<3).map { min(255, Int(d[o + $0]) + Int(d[o + 3 + $0]) * 2 / 3) }; return SIMD4(UInt8(max(24, r[0])), UInt8(max(24, r[1])), UInt8(max(24, r[2])), 255)
        }
        // Einrichtung, die das Original erst im Spiel zeichnet: Panzer, Lastwagen, Lampen, Sandsäcke. Fest ist sie durch unsichtbare Körper, die schon in der Map stehen
        for e in eintraege() where e["classname"] == "misc_gamemodel" {
            let w = (e["origin"] ?? "").split(separator: " ").compactMap { Float($0) }, n = Wolf.sauber(e["model"] ?? ""); guard w.count == 3, beruehrt(V3(w[0], w[1], w[2]), V3(w[0], w[1], w[2])), !["cmarker", "goldbox", "damaged", "opened"].contains(where: n.contains), let netz = try? self.w.netz(n) else { continue }
            let ort = V3(w[0], w[1], w[2]), k = Float(e["modelscale"] ?? "") ?? 1, wi = (e["angles"] ?? "0 \(e["angle"] ?? "0") 0").split(separator: " ").compactMap { Float($0) }, dreh = Pose(q: simd_quatf(Wolf.achsen(wi.count == 3 ? V3(wi[0], wi[1], wi[2]) : V3()).transpose), t: ort)
            let skin = e["skin"].flatMap { try? self.w.haut($0) } ?? [:]
            for f in netz.flaechen where !f.tri.isEmpty && f.st.count < 1000 {
                let sh = Wolf.ohneEndung(skin[f.name] ?? f.shader); if self.w.bild(sh) == nil && self.w.skript(sh) == nil { continue }
                let p = f.bilder[0].map { dreh.act($0 * k) }; var nor = [V3](repeating: V3(), count: p.count); for t in stride(from: 0, to: f.tri.count, by: 3) { let (a, b, c) = (f.tri[t], f.tri[t + 1], f.tri[t + 2]), x = simd_cross(p[c] - p[a], p[b] - p[a]); nor[a] += x; nor[b] += x; nor[c] += x }
                let a = p.reduce(p[0]) { simd_min($0, $1) }, b = p.reduce(p[0]) { simd_max($0, $1) }, h = hell((a + b) / 2 + V3(0, 0, 24)), s = Self.name(sh, ecken: true); stoffe[s] = (sh, true)
                lege(a, b, fl: [schreibe(s, 0, 1, 3, p.indices.map { i in let n = simd_length(nor[i]) > 0 ? simd_normalize(nor[i]) : V3(0, 0, 1), m = 0.75 + 0.35 * n.z; return (p[i], f.st[i], (0, 0), n, SIMD4(UInt8(min(255, Float(h.x) * m)), UInt8(min(255, Float(h.y) * m)), UInt8(min(255, Float(h.z) * m)), 255)) }, f.tri, -3)])
            }
        }
        // Sperren: Kisten in den Gassen, die aus der Arena führen
        let kiste = "textures/props/box_t_m04", kn = Self.name(kiste, ecken: true)
        for (a, b) in ar.sperren {
            var fl: [Int] = []; stoffe[kn] = (kiste, true)
            for k in 0..<3 { for vorn in [false, true] {
                if k == 2 && !vorn { continue }; let u = k == 0 ? 1 : 0, v = k == 2 ? 1 : 2; var n = V3(); n[k] = vorn ? 1 : -1
                let p = [(a[u], a[v]), (b[u], a[v]), (b[u], b[v]), (a[u], b[v])].map { x, y -> V3 in var q = V3(); q[k] = vorn ? b[k] : a[k]; q[u] = x; q[v] = y; return q }, h = hell((p[0] + p[2]) / 2 + n * 40 + V3(0, 0, 20)), innen = simd_dot(simd_cross(p[1] - p[0], p[2] - p[0]), n) < 0
                fl.append(schreibe(kn, 0, 1, 3, p.map { ($0, (($0[u] - a[u]) / 64, (b[v] - $0[v]) / 64), (0, 0), n, h) }, innen ? [0, 1, 2, 0, 2, 3] : [0, 2, 1, 0, 3, 2], -3))
            } }
            lege(a, b, fl: fl, br: [quader(a, b, 1)])
        }
        // Unsichtbare Wände rundum, sonst liefe man in die leere Map hinaus
        for k in 0..<3 { for oben in [false, true] { var a = lo - 32, b = hi + 32; if oben { a[k] = hi[k] } else { b[k] = lo[k] }; lege(a, b, br: [quader(a, b, Q3Bau.spielerClip)]) } }

        // Gegenstände
        func punkt(_ q: V3) -> String { "\(Int(q.x)) \(Int(q.y)) \(Int(q.z))" }; func liste(_ s: String) -> [[Float]] { s.split(separator: " ").map { $0.split(separator: ",").compactMap { Float($0) } } }
        var aus = Q3Bau.eintrag([("classname", "worldspawn"), ("message", titel), ("gridsize", "\(Int(g.x)) \(Int(g.y)) \(Int(g.z))")]), modelle = Bytes(d[m0..<(m0 + 24)]); for x in [0, zf, 0, zb] { modelle.le32(x) }   // das erste Modell ist die Welt, sein Maß bestimmt auch das Lichtgitter
        let start = liste(ar.start), mitte = (lo + hi) / 2
        for s in start { aus += Q3Bau.eintrag([("classname", "info_player_deathmatch"), ("origin", punkt(V3(s[0], s[1], s[2] + 26))), ("angle", "\(Int(s[3]))")]) }
        aus += Q3Bau.eintrag([("classname", "info_player_intermission"), ("origin", punkt(V3(start[0][0], start[0][1], start[0][2] + 90))), ("angles", "15 \(Int(atan2(mitte.y - start[0][1], mitte.x - start[0][0]) * 180 / .pi)) 0")])
        for ((n, pause), p) in zip(Self.warenfolge, liste(ar.waren)) { aus += Q3Bau.eintrag([("classname", n), ("origin", punkt(V3(p[0], p[1], p[2] + 18))), ("wait", "\(pause)")]) }
        if let (a, b, ziel) = ar.schacht {
            let k = quader(a, b, Q3Bau.fest); for v in [a, b] { for i in 0..<3 { modelle.f(v[i]) } }; for x in [0, 0, k, 1] { modelle.le32(x) }
            aus += Q3Bau.eintrag([("classname", "trigger_teleport"), ("model", "*1"), ("target", "hinaus")]) + Q3Bau.eintrag([("classname", "misc_teleporter_dest"), ("targetname", "hinaus"), ("origin", punkt(ziel + V3(0, 0, 26))), ("angle", "90")])
        }

        var bl = Bytes(), bf = Bytes(), bb = Bytes(), nf = 0, nb = 0
        for b in blatt {   // alle Blätter in einem Bereich: Die Türen, die im Original Bereiche trennen, gibt es nicht mehr
            bl.le32(b.cluster); bl.le32(b.cluster < 0 ? -1 : 0); for v in [b.min, b.max] { for i in 0..<3 { bl.le32(Int(v[i])) } }; for x in [nf, b.fl.count, nb, b.br.count] { bl.le32(x) }
            b.fl.forEach { bf.le32($0) }; b.br.forEach { bb.le32($0) }; nf += b.fl.count; nb += b.br.count
        }
        func roh(_ t: Int) -> Bytes { Bytes(d[l[t].0..<(l[t].0 + l[t].1)]) }
        let lumps = [Bytes(aus.utf8) + [0], schatten, ebenen, roh(3), bl, bf, bb, modelle, brushes, seiten, ecken, zeiger, Bytes(), flaechen, licht.kacheln, roh(15), roh(16)]
        var z = Bytes("IBSP".utf8); z.le32(46); var o = 144; for x in lumps { z.le32(o); z.le32(x.count); o += (x.count + 3) & ~3 }
        for x in lumps { z += x; while z.count % 4 != 0 { z.append(0) } }
        return z
    }
}

/// Leuchtkarten: Ausschnitte aus den großen Bildern, dicht auf Kacheln zu 128 x 128 gepackt
struct EtLicht {
    let w: Wolf, map: String; private(set) var kacheln = Bytes()
    private var bilder: [Int: (w: Int, h: Int, px: Bytes)] = [:], schon: [SIMD8<Int32>: (Int, Float, Float)] = [:], x = 0, y = 128, zeile = 0
    init(_ w: Wolf, _ map: String) { self.w = w; self.map = map }
    /// Nummer der Kachel und die Umrechnung der Koordinaten
    mutating func kachel(_ nr: Int, _ st: [(Float, Float)]) throws -> (Int, ((Float, Float)) -> (Float, Float)) {
        if bilder[nr] == nil { bilder[nr] = try Wolf.tga(w.lies("maps/\(map)/lm_\(String(format: "%04d", nr)).tga")) }
        let b = bilder[nr]!, bw = Float(b.w), bh = Float(b.h), s = st.map { $0.0 * bw }, t = st.map { $0.1 * bh }
        let x0 = max(0, Int(s.min()!.rounded(.down)) - 1), y0 = max(0, Int(t.min()!.rounded(.down)) - 1), x1 = max(x0 + 1, min(b.w, Int(s.max()!.rounded(.up)) + 1)), y1 = max(y0 + 1, min(b.h, Int(t.max()!.rounded(.up)) + 1))
        let k = Float(max(1, Float(max(x1 - x0, y1 - y0)) / 128)), gw = min(128, Int((Float(x1 - x0) / k).rounded(.up))), gh = min(128, Int((Float(y1 - y0) / k).rounded(.up))), kenn = SIMD8<Int32>(Int32(nr), Int32(x0), Int32(y0), Int32(x1), Int32(y1), 0, 0, 0)
        if schon[kenn] == nil {
            if x + gw > 128 { x = 0; y += zeile; zeile = 0 }; if y + gh > 128 { kacheln += Bytes(repeating: 0, count: 49152); x = 0; y = 0; zeile = 0 }
            let ab = kacheln.count - 49152
            for j in 0..<gh { for i in 0..<gw { let q = (min(y1 - 1, y0 + Int((Float(j) + 0.5) * k)) * b.w + min(x1 - 1, x0 + Int((Float(i) + 0.5) * k))) * 4; for c in 0..<3 { kacheln[ab + ((y + j) * 128 + x + i) * 3 + c] = b.px[q + c] } } }
            schon[kenn] = (kacheln.count / 49152 - 1, Float(x), Float(y)); x += gw; zeile = max(zeile, gh)
        }
        let (n, px, py) = schon[kenn]!; return (n, { ((($0.0 * bw - Float(x0)) / k + px) / 128, (($0.1 * bh - Float(y0)) / k + py) / 128) })
    }
}
