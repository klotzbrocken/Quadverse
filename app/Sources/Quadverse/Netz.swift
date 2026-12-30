import Foundation
#if canImport(dnssd)
import dnssd
#endif

/// Antwort eines Spiels auf „getinfo“.
struct Partie: Identifiable, Equatable {
    let adresse: String, werte: [String: String]
    var id: String { adresse }
    var name: String { let n = Einstellungen.sauber(werte["hostname"] ?? ""); return n.isEmpty ? "Unnamed game" : "\(n)'s game" }
    var karte: String { let m = werte["mapname"] ?? ""; return Einstellungen.maps.first { $0.id == m.lowercased() }?.titel ?? Einstellungen.sauber(m) }
    var spieler: String { "\(Int(werte["clients"] ?? "") ?? 0) of \(Int(werte["sv_maxclients"] ?? "") ?? 0) players" }
    /// Grund, warum der Beitritt scheitern würde. `ohne`: Maps, die den eigenen Spieldaten fehlen
    func hindernis(_ e: Einstellungen, ohne: Set<String> = []) -> String? {
        if werte["game"] != "quadverse" { return "\(adresse) is not a Quadverse game." }
        if werte["qv"] != "\(Importer.version)" { return "The host runs a different version of Quadverse. You both need the same one." }
        if (Int(werte["worlds"] ?? "") ?? 0) & ~e.welten != 0 { return "This match uses a game that is not set up on your Mac." }
        if let m = werte["mapname"]?.lowercased(), ohne.contains(m), let k = Einstellungen.maps.first(where: { $0.id == m }) { return k.heimat == .q3 ? "This match is on \(k.titel). Only Quake III Arena has that map, OpenArena does not." : "This match is on \(k.titel). Your copy of \(k.heimat.titel) does not have that map.\(k.heimat == .turok ? " The 1998 CD and the remaster come with different ones." : "")" }
        if let a = Int(werte["clients"] ?? ""), let b = Int(werte["sv_maxclients"] ?? ""), a >= b { return "This game is full." }
        return nil
    }
    /// Kopf aus vier Bytes 255, dann „infoResponse“ und Paare \Name\Wert.
    init?(_ b: Bytes, von adresse: String, frage: String) {
        let kopf = Bytes([255, 255, 255, 255]) + Bytes("infoResponse\n".utf8); guard b.starts(with: kopf) else { return nil }
        let t = String(decoding: b.dropFirst(kopf.count), as: UTF8.self).split(separator: "\\", omittingEmptySubsequences: false).map(String.init); var w: [String: String] = [:]
        for i in stride(from: 1, to: t.count - 1, by: 2) { w[t[i]] = t[i + 1] }
        guard w["challenge"] == frage else { return nil }   // nur Antworten auf die eigene Frage
        self.adresse = adresse; werte = w
    }
}

enum Netz {
    static let port: UInt16 = 27960
    /// „Rechner“ oder „Rechner:Port“, nur IPv4 wie die Engine.
    static func zerlege(_ s: String) -> (String, UInt16)? {
        let t = s.trimmingCharacters(in: .whitespaces).split(separator: ":", omittingEmptySubsequences: false).map(String.init)
        guard let h = t.first, !h.isEmpty, h.count < 254, t.count <= 2, !h.hasPrefix("-"), h.allSatisfy({ $0.isASCII && ($0.isLetter || $0.isNumber || $0 == "." || $0 == "-") }) else { return nil }
        if t.count == 1 { return (h, port) }
        guard let p = UInt16(t[1]), p > 0 else { return nil }; return (h, p)
    }
}

#if canImport(dnssd)   // unter Windows fragt der Starter selbst ins Netz
extension Netz {
    /// Fragt Spiele ab: mit Adresse genau eins, ohne Adresse alle im Heimnetz. Dauert höchstens `frist` Sekunden.
    static func frage(_ ziel: String?, frist: Double = 1.2) -> [Partie] {
        let s = socket(AF_INET, SOCK_DGRAM, 0); guard s >= 0 else { return [] }; defer { close(s) }
        var an: Int32 = 1, kurz = timeval(tv_sec: 0, tv_usec: 100_000)
        setsockopt(s, SOL_SOCKET, SO_BROADCAST, &an, socklen_t(MemoryLayout<Int32>.size)); setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &kurz, socklen_t(MemoryLayout<timeval>.size))
        var ziele: [sockaddr_in] = []
        if let ziel { guard let a = aufloesen(ziel) else { return [] }; ziele = [a] }
        else { for r in rundruf() { for p in port...(port + 3) { var a = sockaddr_in(); a.sin_family = sa_family_t(AF_INET); a.sin_len = 16; a.sin_addr = r; a.sin_port = p.bigEndian; ziele.append(a) } } }
        let wort = String(UInt64.random(in: 0...UInt64.max), radix: 36), paket = Bytes([255, 255, 255, 255]) + Bytes("getinfo \(wort)".utf8)
        var gefunden: [Partie] = []; let ende = Date.now.addingTimeInterval(frist); var naechste = Date.distantPast
        while Date.now < ende {
            if Date.now >= naechste {   // UDP geht verloren, deshalb mehrmals fragen
                naechste = .now.addingTimeInterval(0.4)
                for var z in ziele { _ = withUnsafePointer(to: &z) { $0.withMemoryRebound(to: sockaddr.self, capacity: 1) { sendto(s, paket, paket.count, 0, $0, 16) } } }
            }
            var puffer = Bytes(repeating: 0, count: 4096), wer = sockaddr_in(), l = socklen_t(16)
            let n = withUnsafeMutablePointer(to: &wer) { $0.withMemoryRebound(to: sockaddr.self, capacity: 1) { recvfrom(s, &puffer, puffer.count, 0, $0, &l) } }
            guard n > 0, let p = Partie(Bytes(puffer.prefix(n)), von: "\(String(cString: inet_ntoa(wer.sin_addr))):\(UInt16(bigEndian: wer.sin_port))", frage: wort), !gefunden.contains(where: { $0.adresse == p.adresse }) else { continue }
            gefunden.append(p); if ziel != nil { break }
        }
        let doppelt = eigene.map { "\($0):" }   // das eigene Spiel antwortet auf zwei Wegen
        return ziel == nil ? gefunden.filter { p in p.werte["game"] == "quadverse" && !(p.adresse.hasPrefix("127.") && gefunden.contains { doppelt.map($0.adresse.hasPrefix) ?? false && $0.werte["hostname"] == p.werte["hostname"] }) }.sorted { $0.adresse < $1.adresse } : gefunden
    }
    private static func aufloesen(_ s: String) -> sockaddr_in? {
        guard let (h, p) = zerlege(s) else { return nil }
        var wunsch = addrinfo(), liste: UnsafeMutablePointer<addrinfo>?; wunsch.ai_family = AF_INET; wunsch.ai_socktype = SOCK_DGRAM
        guard getaddrinfo(h, nil, &wunsch, &liste) == 0, let a = liste else { return nil }; defer { freeaddrinfo(liste) }
        var z = a.pointee.ai_addr.withMemoryRebound(to: sockaddr_in.self, capacity: 1) { $0.pointee }; z.sin_port = p.bigEndian; return z
    }
    private static func schnittstellen() -> [(name: String, adresse: in_addr, rundruf: in_addr)] {
        var l: UnsafeMutablePointer<ifaddrs>?; guard getifaddrs(&l) == 0 else { return [] }; defer { freeifaddrs(l) }
        return sequence(first: l, next: { $0?.pointee.ifa_next }).compactMap { $0?.pointee }.compactMap { i in
            guard let a = i.ifa_addr, a.pointee.sa_family == AF_INET, let b = i.ifa_dstaddr, i.ifa_flags & UInt32(IFF_UP | IFF_BROADCAST) == UInt32(IFF_UP | IFF_BROADCAST) else { return nil }
            func ip(_ p: UnsafeMutablePointer<sockaddr>) -> in_addr { p.withMemoryRebound(to: sockaddr_in.self, capacity: 1) { $0.pointee.sin_addr } }
            return (String(cString: i.ifa_name), ip(a), ip(b))
        }
    }
    private static func rundruf() -> [in_addr] { schnittstellen().map(\.rundruf) + [in_addr(s_addr: inet_addr("127.0.0.1"))] }   // auch ein Spiel auf demselben Mac
    /// Adresse dieses Macs im Heimnetz
    static var eigene: String? { schnittstellen().sorted { $0.name < $1.name }.first { $0.name.hasPrefix("en") }.map { String(cString: inet_ntoa($0.adresse)) } }
}

/// Bittet den Router, UDP 27960 an diesen Mac weiterzugeben (NAT-PMP, PCP oder UPnP, das regelt macOS). Endet mit dem Objekt.
final class Freigabe {
    enum Lage: Equatable { case wartet, offen(String), nein }
    private var dienst: DNSServiceRef?
    private let melde: (Lage) -> Void
    init(_ melde: @escaping (Lage) -> Void) {
        self.melde = melde
        let f = DNSServiceNATPortMappingCreate(&dienst, 0, 0, DNSServiceProtocol(kDNSServiceProtocol_UDP), Netz.port.bigEndian, Netz.port.bigEndian, 0, { _, _, _, fehler, ip, _, _, aussen, _, ich in
            let a = in_addr(s_addr: ip), offen = fehler == kDNSServiceErr_NoError && ip != 0 && aussen != 0
            Unmanaged<Freigabe>.fromOpaque(ich!).takeUnretainedValue().melde(offen ? .offen("\(String(cString: inet_ntoa(a))):\(UInt16(bigEndian: aussen))") : .nein)
        }, Unmanaged.passUnretained(self).toOpaque())
        if f == kDNSServiceErr_NoError, let dienst { DNSServiceSetDispatchQueue(dienst, .main) } else { melde(.nein) }
    }
    deinit { if let dienst { DNSServiceRefDeallocate(dienst) } }
}
#endif
