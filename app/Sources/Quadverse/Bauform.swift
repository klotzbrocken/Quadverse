import Foundation

/// Eigene Texturen für das, was einem Spiel fehlt: Die Form ist von hier, Metall, Stein und Holz kommen aus dem Spiel, das umgewandelt wird.
/// Jede Form misst 128 x 128 Einheiten und schließt an allen Kanten an. In den Tabellen steht `+Form+Füllung+Rahmen`.
enum Bauform: String, CaseIterable {
    case kiste, deckel, platte, wand, leiste

    /// Höhe über dem Grund in Einheiten und ob dort das Material des Rahmens liegt
    func punkt(_ x: Float, _ y: Float) -> (Float, Bool) {
        let rand = min(x, 128 - x, y, 128 - y)
        func stufe(_ d: Float, _ h: Float, _ weich: Float = 1.5) -> Float { h * max(0, min(1, d / weich)) }   // d Einheiten innerhalb der Kante
        func fuge(_ v: Float, _ breit: Float = 1.2) -> Float { -1.6 * max(0, 1 - abs(v) / breit) }
        func niet(_ px: Float, _ py: Float, _ r: Float = 2.4) -> Float { let q = ((x - px) * (x - px) + (y - py) * (y - py)) / (r * r); return q < 1 ? 2 * (1 - q).squareRoot() : 0 }
        let sx = min(x, 128 - x), sy = min(y, 128 - y)   // gespiegelt, damit jede Ecke gleich aussieht
        func eckniet(_ a: Float, _ b: Float) -> Float { let q = ((sx - a) * (sx - a) + (sy - b) * (sy - b)) / 5.8; return q < 1 ? 2 * (1 - q).squareRoot() : 0 }
        switch self {
        case .kiste:
            if rand < 15 { return (stufe(15 - rand, 4) - stufe(1.5 - rand, 3) + eckniet(7.5, 7.5) + eckniet(7.5, 50) + eckniet(50, 7.5), true) }
            let schraeg = 8 - min(abs(x - y), abs(x + y - 128)) * 0.7071
            if schraeg > 0 { return (stufe(schraeg, 3) + niet(64, 64, 4), true) }
            return (fuge((x - 15).truncatingRemainder(dividingBy: 19.6) - 9.8), false)
        case .deckel:
            if rand < 15 { return (stufe(15 - rand, 4) - stufe(1.5 - rand, 3) + eckniet(7.5, 7.5) + eckniet(7.5, 50) + eckniet(50, 7.5), true) }
            let steg = 7 - abs(y - 64)
            if steg > 0 { return (stufe(steg, 3) + niet(24, 64) + niet(104, 64), true) }
            return (fuge((x - 15).truncatingRemainder(dividingBy: 19.6) - 9.8), false)
        case .platte:
            let g = min(rand, abs(y - 64)), innen = min(g, 64)
            return (stufe(innen - 0.8, 2, 2) + { let ry = min(y.truncatingRemainder(dividingBy: 64), 64 - y.truncatingRemainder(dividingBy: 64)); let q = ((sx - 7) * (sx - 7) + (ry - 7) * (ry - 7)) / 4; return q < 1 ? 1.6 * (1 - q).squareRoot() : 0 }(), false)
        case .wand:
            if y > 102 { let s = y - 102; return (stufe(s, 5, 3) + fuge(y - 112) + stufe(1 - (128 - y), -3) + { let q = ((x.truncatingRemainder(dividingBy: 32) - 16) * (x.truncatingRemainder(dividingBy: 32) - 16) + (y - 119) * (y - 119)) / 5; return q < 1 ? 1.8 * (1 - q).squareRoot() : 0 }(), true) }
            if y < 14 { return (stufe(14 - y, 4, 2) + fuge(y - 7) - stufe(1.2 - y, 3), true) }
            if sx < 7 { return (stufe(7 - sx, 3, 2) + fuge(sx), true) }
            let feld = min(sx - 13, y - 21, 95 - y)
            return (feld > 0 ? 1.8 * max(0, 1 - feld / 2) - 0 + fuge(y - 58) : 1.8, false)
        case .leiste:
            let r = y.truncatingRemainder(dividingBy: 32), k = min(r, 32 - r), q = ((x.truncatingRemainder(dividingBy: 32) - 16) * (x.truncatingRemainder(dividingBy: 32) - 16) + (r - 16) * (r - 16)) / 5
            return (min(stufe(k - 0.6, 3, 3), stufe(sx - 0.6, 3, 2)) + (q < 1 ? 1.8 * (1 - q).squareRoot() : 0), false)
        }
    }
    /// Helligkeit eines Punkts: Licht von links oben, dunkler am Fuß von Kanten
    func licht(_ x: Float, _ y: Float) -> Float {
        func h(_ a: Float, _ b: Float) -> Float { punkt((x + a + 128).truncatingRemainder(dividingBy: 128), (y + b + 128).truncatingRemainder(dividingBy: 128)).0 }
        let mitte = h(0, 0), kante = h(0.5, 0.5) - h(-0.5, -0.5)
        let um = (h(3, 0) + h(-3, 0) + h(0, 3) + h(0, -3) + h(1.5, 1.5) + h(-1.5, -1.5) + h(1.5, -1.5) + h(-1.5, 1.5)) / 8 - mitte
        return max(0.35, min(1.7, 1 + 0.3 * kante - 0.13 * max(0, um)))
    }
    /// Setzt das Bild zusammen. Die Stoffe behalten ihre Größe, nur die Form richtet sich nach der Wand.
    func bild(_ px: Int, _ fuellung: Bild, _ rahmen: Bild, _ pal: Bytes) -> Bild {
        var b = Bild(px, px), nah: [Int: Int16] = [:]; b.weltW = 128; b.weltH = 128; let s = 128 / Float(px)
        func farbe(_ q: Bild, _ x: Float, _ y: Float) -> SIMD3<Float> {
            let i = Int(q.px[Int(y * Float(q.h) / q.weltH) % q.h * q.w + Int(x * Float(q.w) / q.weltW) % q.w]) * 3
            return i < 0 ? .zero : SIMD3(Float(pal[i]), Float(pal[i + 1]), Float(pal[i + 2]))
        }
        for y in 0..<px { for x in 0..<px {
            let u = (Float(x) + 0.5) * s, v = (Float(y) + 0.5) * s, c = farbe(punkt(u, v).1 ? rahmen : fuellung, u, v) * licht(u, v), r = min(255, Int(c.x)), g = min(255, Int(c.y)), l = min(255, Int(c.z))
            if pal.count > 768 { b.px[y * px + x] = Unreal.farbe(r, g, l); continue }
            let k = (r >> 2) << 12 | (g >> 2) << 6 | l >> 2   // kleine Palette: die nächste Farbe suchen
            if nah[k] == nil { nah[k] = Int16((0..<pal.count / 3).min { a, d in func weit(_ i: Int) -> Int { let x = Int(pal[i*3]) - r, y = Int(pal[i*3+1]) - g, z = Int(pal[i*3+2]) - l; return 3*x*x + 6*y*y + z*z }; return weit(a) < weit(d) }!) }
            b.px[y * px + x] = nah[k]!
        } }
        return b
    }
}
