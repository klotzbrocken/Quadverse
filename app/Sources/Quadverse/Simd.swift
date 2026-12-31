#if !canImport(simd)
import Foundation

// Was der Importer aus Apples simd nutzt, für den Bau als WebAssembly (Windows).
func simd_min<S: SIMD>(_ a: S, _ b: S) -> S where S.Scalar: Comparable { a.replacing(with: b, where: b .< a) }
func simd_max<S: SIMD>(_ a: S, _ b: S) -> S where S.Scalar: Comparable { a.replacing(with: b, where: b .> a) }
func simd_clamp<S: SIMD>(_ a: S, _ lo: S, _ hi: S) -> S where S.Scalar: Comparable { simd_min(simd_max(a, lo), hi) }
func simd_clamp(_ a: Float, _ lo: Float, _ hi: Float) -> Float { min(max(a, lo), hi) }
func simd_abs<S: SIMD>(_ a: S) -> S where S.Scalar: FloatingPoint { a.replacing(with: -a, where: a .< .zero) }
func simd_reduce_min<S: SIMD>(_ a: S) -> S.Scalar where S.Scalar: Comparable { a.min() }
func simd_reduce_max<S: SIMD>(_ a: S) -> S.Scalar where S.Scalar: Comparable { a.max() }
func simd_reduce_add<S: SIMD>(_ a: S) -> S.Scalar where S.Scalar: FloatingPoint { a.sum() }
func simd_dot<S: SIMD>(_ a: S, _ b: S) -> S.Scalar where S.Scalar: FloatingPoint { (a * b).sum() }
func simd_length<S: SIMD>(_ a: S) -> S.Scalar where S.Scalar: FloatingPoint { simd_dot(a, a).squareRoot() }
func simd_distance<S: SIMD>(_ a: S, _ b: S) -> S.Scalar where S.Scalar: FloatingPoint { simd_length(a - b) }
func simd_distance_squared<S: SIMD>(_ a: S, _ b: S) -> S.Scalar where S.Scalar: FloatingPoint { simd_dot(a - b, a - b) }
func simd_normalize<S: SIMD>(_ a: S) -> S where S.Scalar: FloatingPoint { a / simd_length(a) }
func simd_cross<T: SIMDScalar & FloatingPoint>(_ a: SIMD3<T>, _ b: SIMD3<T>) -> SIMD3<T> { SIMD3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x) }

struct simd_float3x3 {
    var columns: (SIMD3<Float>, SIMD3<Float>, SIMD3<Float>)
    init(columns c: (SIMD3<Float>, SIMD3<Float>, SIMD3<Float>)) { columns = c }
    init(diagonal d: SIMD3<Float>) { columns = (SIMD3(d.x, 0, 0), SIMD3(0, d.y, 0), SIMD3(0, 0, d.z)) }
    init(rows r: [SIMD3<Float>]) { columns = (SIMD3(r[0].x, r[1].x, r[2].x), SIMD3(r[0].y, r[1].y, r[2].y), SIMD3(r[0].z, r[1].z, r[2].z)) }
    init(_ q: simd_quatf) { columns = (q.act(SIMD3(1, 0, 0)), q.act(SIMD3(0, 1, 0)), q.act(SIMD3(0, 0, 1))) }
    var determinant: Float { simd_dot(columns.0, simd_cross(columns.1, columns.2)) }
    var inverse: simd_float3x3 { let d = 1 / determinant; return simd_float3x3(rows: [simd_cross(columns.1, columns.2) * d, simd_cross(columns.2, columns.0) * d, simd_cross(columns.0, columns.1) * d]) }
    var transpose: simd_float3x3 { simd_float3x3(rows: [columns.0, columns.1, columns.2]) }
    static func * (m: simd_float3x3, v: SIMD3<Float>) -> SIMD3<Float> { m.columns.0 * v.x + m.columns.1 * v.y + m.columns.2 * v.z }
    static func * (m: simd_float3x3, f: Float) -> simd_float3x3 { simd_float3x3(columns: (m.columns.0 * f, m.columns.1 * f, m.columns.2 * f)) }
    static func * (a: simd_float3x3, b: simd_float3x3) -> simd_float3x3 { simd_float3x3(columns: (a * b.columns.0, a * b.columns.1, a * b.columns.2)) }
}

struct simd_quatf {
    var vector: SIMD4<Float>
    init(vector v: SIMD4<Float>) { vector = v }
    init(ix: Float, iy: Float, iz: Float, r: Float) { vector = SIMD4(ix, iy, iz, r) }
    init(angle w: Float, axis a: SIMD3<Float>) { vector = SIMD4(a * sin(w / 2), cos(w / 2)) }
    init(_ m: simd_float3x3) {
        let (a, b, c) = m.columns, spur = a.x + b.y + c.z
        if spur >= 0 { let r = 2 * (1 + spur).squareRoot(), s = 1 / r; vector = SIMD4((b.z - c.y) * s, (c.x - a.z) * s, (a.y - b.x) * s, r / 4) }
        else if a.x >= b.y, a.x >= c.z { let r = 2 * (1 - b.y - c.z + a.x).squareRoot(), s = 1 / r; vector = SIMD4(r / 4, (a.y + b.x) * s, (c.x + a.z) * s, (b.z - c.y) * s) }
        else if b.y >= c.z { let r = 2 * (1 - a.x - c.z + b.y).squareRoot(), s = 1 / r; vector = SIMD4((a.y + b.x) * s, r / 4, (b.z + c.y) * s, (c.x - a.z) * s) }
        else { let r = 2 * (1 - a.x - b.y + c.z).squareRoot(), s = 1 / r; vector = SIMD4((c.x + a.z) * s, (b.z + c.y) * s, r / 4, (a.y - b.x) * s) }
    }
    private var imag: SIMD3<Float> { SIMD3(vector.x, vector.y, vector.z) }
    var normalized: simd_quatf { let l = simd_length(vector); return l > 0 ? simd_quatf(vector: vector / l) : simd_quatf(ix: 0, iy: 0, iz: 0, r: 1) }
    var inverse: simd_quatf { simd_quatf(vector: SIMD4(-imag, vector.w) / simd_dot(vector, vector)) }
    func act(_ v: SIMD3<Float>) -> SIMD3<Float> { let t = 2 * simd_cross(imag, v); return v + vector.w * t + simd_cross(imag, t) }
    static func * (a: simd_quatf, b: simd_quatf) -> simd_quatf { simd_quatf(vector: SIMD4(a.vector.w * b.imag + b.vector.w * a.imag + simd_cross(a.imag, b.imag), a.vector.w * b.vector.w - simd_dot(a.imag, b.imag))) }
}
/// Dreht auf dem kürzeren Weg, wie simd_slerp.
func simd_slerp(_ a: simd_quatf, _ b: simd_quatf, _ t: Float) -> simd_quatf {
    var c = simd_dot(a.vector, b.vector), z = b.vector; if c < 0 { c = -c; z = -z }
    if c > 0.9995 { return simd_quatf(vector: a.vector + (z - a.vector) * t).normalized }
    let w = acos(c); return simd_quatf(vector: (a.vector * sin((1 - t) * w) + z * sin(t * w)) / sin(w)).normalized
}
#endif
