#if canImport(SwiftUI)
import SwiftUI

/// Ein und derselbe erfundene Gang, je Spiel einmal gezeichnet: grobe Pixel und wenige Farben, Rauschen in Braun, farbiges Licht auf Platten, weiche Rundungen, violettes Licht auf Stahl.
/// Alles entsteht hier aus Formeln, es stecken keine Bilder aus den Spielen darin.
@MainActor enum Raum {
    private static var fertig: [String: CGImage] = [:]

    static func bild(_ s: Spiel, breite: Int, hoehe: Int) -> CGImage {
        let k = "\(s.rawValue) \(breite) \(hoehe)"; if let b = fertig[k] { return b }
        let zeilen = [54, 96, 170, hoehe, 240, 72, hoehe, 200, 110, 220, hoehe, 80, 190, 210, 160, 200, 230, 220][s.rawValue], h = min(hoehe, zeilen), w = max(1, breite * h / hoehe)
        var px = Bytes(); px.reserveCapacity(w * h * 4)
        for y in 0..<h { for x in 0..<w {
            let u = (Float(x) + 0.5 - Float(w) / 2) / Float(h) * 2, v = 1 - (Float(y) + 0.5) / Float(h) * 2
            let c = stufen(farbe(s, u, v), s, x, y)
            for i in 0..<3 { px.append(UInt8(max(0, min(255, c[i] * 255)))) }; px.append(255)
        } }
        let b = CGImage(width: w, height: h, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: w * 4, space: CGColorSpace(name: CGColorSpace.sRGB)!,
                        bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.noneSkipLast.rawValue), provider: CGDataProvider(data: Data(px) as CFData)!, decode: nil, shouldInterpolate: false, intent: .defaultIntent)!
        fertig[k] = b; return b
    }

    private static func farbe(_ s: Spiel, _ u: Float, _ v: Float) -> SIMD3<Float> {
        let d = SIMD3<Float>(u * 1.15, v * 1.15 + 0.04, 1), rund = s == .q3
        // Abstand bis zur Wand: eckiger Gang oder Tonnengewölbe
        let zx: Float = 2.1 / max(abs(d.x), 1e-4), zy: Float = (d.y < 0 ? 1.1 : 1.5) / max(abs(d.y), 1e-4)
        var z = min(zx, zy); var boden = zy < zx
        if rund, d.y > 0 { z = 2.1 / max((d.x * d.x + d.y * d.y * 1.6).squareRoot(), 1e-4); boden = false }
        let ende: Float = 15; if z > ende { return tor(s, d * ende) }
        let p = d * z, laengs = p.z, quer = boden ? p.x : p.y
        let feld: Float = [2, 1.5, 1.25, 2.5, 1.8, 1.6, 2.2, 1.7, 1.4, 1.9, 2.4, 1.5, 2, 1.6, 1.8, 2, 1.7, 1.6][s.rawValue], fu = laengs / feld - (laengs / feld).rounded(.down), q = quer / (feld * 0.8) + 0.5, fv = q - q.rounded(.down)
        let fuge = min(min(fu, 1 - fu) * feld, min(fv, 1 - fv) * feld * 0.8), kante: Float = fuge < 0.05 ? 0.45 : fuge < 0.11 ? 1.25 : 1
        let platte = rauschen(Int((laengs / feld).rounded(.down)), Int(q.rounded(.down)) + (boden ? 40 : p.x > 0 ? 80 : 0)) * 0.3 + 0.8
        let korn = rauschen(Int(laengs * 9), Int(quer * 9)) * (s == .q3 ? 0.06 : 0.26) + 0.87
        // Lampen alle vier Einheiten, dazu der Schein vom Tor
        var licht: Float = 0.06
        for i in 0..<4 { let l = SIMD3<Float>(0, 1.2, Float(i) * 4 + 2.4), a = p - l; licht += 0.62 / (1 + (a * a).sum() * 0.9) }
        let t = p - SIMD3<Float>(0, 0, ende), schein = 1.6 / (1 + (t * t).sum() * 0.09)
        if !rund, !boden || d.y > 0, d.y > 0, zy < zx, abs(p.x) < 0.5, abs(laengs - 2.4 - ((laengs - 2.4) / 4).rounded() * 4) < 0.5 { return lampe(s) }
        let wand = boden ? grund(s) * 0.75 : grund(s)
        return wand * (kante * platte * korn) * (lampe(s) * licht * 1.9 + torlicht(s) * schein)
    }
    private static func tor(_ s: Spiel, _ p: SIMD3<Float>) -> SIMD3<Float> {
        let r = (p.x * p.x + (p.y - 0.1) * (p.y - 0.1)).squareRoot()
        return r < 0.85 ? torlicht(s) * 1.25 + SIMD3<Float>(repeating: 0.25 * (0.85 - r)) : r < 1.02 ? SIMD3<Float>(repeating: 0.03) : grund(s) * torlicht(s) * (1.5 / (0.6 + r))
    }
    private static func grund(_ s: Spiel) -> SIMD3<Float> { [SIMD3(0.62, 0.55, 0.50), SIMD3(0.52, 0.42, 0.28), SIMD3(0.48, 0.52, 0.47), SIMD3(0.55, 0.50, 0.56), SIMD3(0.42, 0.42, 0.52), SIMD3(0.56, 0.40, 0.32), SIMD3(0.44, 0.50, 0.54), SIMD3(0.48, 0.50, 0.38), SIMD3(0.50, 0.47, 0.44), SIMD3(0.50, 0.49, 0.42), SIMD3(0.50, 0.50, 0.54), SIMD3(0.42, 0.36, 0.34), SIMD3(0.56, 0.54, 0.48), SIMD3(0.50, 0.42, 0.33), SIMD3(0.46, 0.40, 0.38), SIMD3(0.40, 0.46, 0.44), SIMD3(0.46, 0.45, 0.48), SIMD3(0.36, 0.38, 0.44)][s.rawValue] }
    private static func lampe(_ s: Spiel) -> SIMD3<Float> { [SIMD3(1, 0.96, 0.88), SIMD3(1, 0.85, 0.58), SIMD3(1, 0.72, 0.38), SIMD3(0.78, 0.88, 1), SIMD3(1, 0.80, 0.62), SIMD3(1, 0.90, 0.60), SIMD3(0.90, 0.96, 1), SIMD3(1, 0.84, 0.58), SIMD3(1, 0.70, 0.40), SIMD3(1, 0.88, 0.66), SIMD3(0.92, 0.95, 1), SIMD3(1, 0.66, 0.36), SIMD3(0.96, 1, 0.92), SIMD3(1, 0.82, 0.56), SIMD3(1, 0.74, 0.50), SIMD3(0.80, 1, 0.90), SIMD3(0.86, 0.92, 1), SIMD3(0.76, 0.86, 1)][s.rawValue] }
    private static func torlicht(_ s: Spiel) -> SIMD3<Float> { [SIMD3(0.95, 0.22, 0.14), SIMD3(0.86, 0.58, 0.22), SIMD3(0.40, 0.90, 0.34), SIMD3(0.30, 0.62, 1), SIMD3(0.66, 0.38, 1), SIMD3(1, 0.76, 0.12), SIMD3(0.16, 0.86, 0.84), SIMD3(1, 0.40, 0.66), SIMD3(0.52, 0.66, 1), SIMD3(0.86, 0.86, 0.46), SIMD3(1, 0.56, 0.18), SIMD3(0.78, 0.04, 0.06), SIMD3(1, 0.62, 0.10), SIMD3(0.36, 0.90, 0.52), SIMD3(0.92, 0.10, 0.16), SIMD3(0.44, 1, 0.20), SIMD3(0.90, 0.30, 0.85), SIMD3(0.24, 0.42, 1)][s.rawValue] }

    /// Farbtiefe der Ära: harte Stufen, Stufen mit Raster, feine Stufen, voller Verlauf
    private static func stufen(_ c: SIMD3<Float>, _ s: Spiel, _ x: Int, _ y: Int) -> SIMD3<Float> {
        let n: Float = [9, 13, 40, 0, 64, 11, 0, 32, 16, 48, 0, 12, 28, 32, 32, 32, 32, 32][s.rawValue]; guard n > 0 else { return c / (c * 0.25 + 0.85) }
        let raster = s == .q1 ? Float([0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5][(y % 4) * 4 + x % 4]) / 16 : 0.5
        let hell = max(c.max(), 1e-4), neu = (hell * n + raster).rounded(.down) / n
        return c * (neu / hell)
    }
    private static func rauschen(_ a: Int, _ b: Int) -> Float { var h = UInt32(truncatingIfNeeded: a &* 374_761_393 &+ b &* 668_265_263); h = (h ^ (h >> 13)) &* 1_274_126_177; return Float((h ^ (h >> 16)) & 1023) / 1023 }
}

struct RaumBild: View {
    let spiel: Spiel, breite: Int, hoehe: Int
    var body: some View {
        Image(decorative: Raum.bild(spiel, breite: breite * 2, hoehe: hoehe * 2), scale: 1).resizable().interpolation(spiel == .q3 ? .high : .none)
            .frame(width: CGFloat(breite), height: CGFloat(hoehe)).accessibilityHidden(true)
    }
}

/// App-Symbol, 1024 Pixel: der Gang in den ersten vier Welten.
@MainActor func symbol(_ ziel: URL) throws {
    let c = CGContext(data: nil, width: 1024, height: 1024, bitsPerComponent: 8, bytesPerRow: 0, space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
    let r = CGRect(x: 100, y: 100, width: 824, height: 824)
    c.addPath(CGPath(roundedRect: r, cornerWidth: 185, cornerHeight: 185, transform: nil)); c.clip(); c.setFillColor(.black); c.fill(r); c.interpolationQuality = .none
    for s in Spiel.allCases.prefix(4) { c.draw(Raum.bild(s, breite: 408, hoehe: 408), in: CGRect(x: s.rawValue % 2 == 0 ? 100 : 516, y: s.rawValue < 2 ? 516 : 100, width: 408, height: 408)) }
    try png(c.makeImage()!).write(to: ziel)
}
func png(_ b: CGImage) -> Data { NSBitmapImageRep(cgImage: b).representation(using: .png, properties: [:])! }
#endif
