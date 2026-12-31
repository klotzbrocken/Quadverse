import Foundation

/// „Make portable“: eine Kopie von Quadverse, die die umgewandelten Spiele schon enthält. Auf dem Mac ist es eine App, unter Windows
/// ein Ordner (den packt windows/quadverse.c). Die Originale der Spiele braucht sie nicht mehr.
extension Einstellungen {
    /// Ohne die Pfade dieses Rechners. Welche Spiele dabei sind, bleibt erkennbar.
    var fuerKoffer: Einstellungen {
        var k = self; k.modus = .allein; k.internet = false; k.adresse = ""; k.daten = Spieldaten()
        for s in daten.spiele { k.daten[s] = "portable" }
        return k
    }
}

#if !os(WASI)
extension Spielstart {
    /// In einer portablen App liegen die Daten im Programm und werden nur gelesen, sonst wäre die Signatur ungültig. Einstellungen speichert jeder Mac für sich,
    /// beim ersten Start kommen sie aus der App.
    static var standard: Spielstart {
        let fm = FileManager.default, k = Bundle.main.bundleURL.appending(path: "Contents/Resources/portable")
        guard fm.fileExists(atPath: k.appending(path: "starter.json").path) else { return Spielstart(ordner: .applicationSupportDirectory.appending(path: "Quadverse")) }
        let o = URL.applicationSupportDirectory.appending(path: Bundle.main.object(forInfoDictionaryKey: "CFBundleName") as? String ?? "Quadverse Portable")   // eine Testfassung unter eigenem Namen behält ihre eigenen Einstellungen
        if !fm.fileExists(atPath: o.appending(path: "starter.json").path) {
            try? fm.createDirectory(at: o, withIntermediateDirectories: true)
            for n in ["settings", "covers", "starter.json"] { try? fm.copyItem(at: k.appending(path: n), to: o.appending(path: n)) }
        }
        return Spielstart(ordner: o, koffer: k)
    }

    /// Bringt die fertige Kopie an ihren Platz, das Sichern-Fenster hat schon gefragt. Scheitert es, bleibt die alte App dort liegen.
    static func tausche(_ neu: URL, nach ziel: URL) throws {
        let fm = FileManager.default
        if fm.fileExists(atPath: ziel.path) { _ = try fm.replaceItemAt(ziel, withItemAt: neu) } else { try fm.moveItem(at: neu, to: ziel) }
    }

    /// Schreibt die portable App. Erst daneben, dann tauschen: Eine halbe Kopie trägt nie den fertigen Namen.
    func packe(_ e: Einstellungen, nach ziel: URL, melde: @escaping (Double, String) -> Void) throws {
        let fm = FileManager.default, app = Bundle.main.bundleURL
        guard app.pathExtension == "app", koffer == nil else { throw ImportFehler(text: "Only the installed app can make a portable copy.") }
        guard !(ziel.resolvingSymlinksInPath().path + "/").hasPrefix(app.resolvingSymlinksInPath().path + "/") else { throw ImportFehler(text: "Please choose another name or place. This is the app that is running.") }
        _ = try bereite(e, melde: melde)   // wandelt um, falls sich etwas geändert hat

        var teile: [(von: URL, nach: String, groesse: Int)] = []
        func nimm(_ ordner: URL, _ nach: String, _ ja: (String) -> Bool = { _ in true }) {
            guard let alle = fm.enumerator(atPath: ordner.path) else { return }
            while let n = alle.nextObject() as? String {
                let u = ordner.appending(path: n).resolvingSymlinksInPath()   // die Quake-III-Paks sind Verknüpfungen
                guard ja(n), let a = try? fm.attributesOfItem(atPath: u.path), a[.type] as? FileAttributeType == .typeRegular else { continue }
                teile.append((u, nach + "/" + n, a[.size] as? Int ?? 0))
            }
        }
        let bauch = "Contents/Resources/portable"
        nimm(app.appending(path: "Contents"), "Contents") { !$0.hasPrefix("_CodeSignature") && !$0.hasPrefix("Frameworks") }   // ohne Sparkle: Eine neue Version brächte die Spieldaten nicht mit
        nimm(ordner.appending(path: "data/baseq3"), bauch + "/data/baseq3")
        nimm(ordner.appending(path: "data/quadverse"), bauch + "/data/quadverse") { !$0.hasSuffix(".dylib") && $0 != "import.json" }   // darin stehen die Pfade der Originale
        nimm(ordner.appending(path: "covers"), bauch + "/covers")
        nimm(ordner.appending(path: "settings/quadverse"), bauch + "/settings/quadverse") { $0 == "q3config.cfg" }

        // Auf einem Stick belegt jede Datei ganze Blöcke, bei fast zehntausend Dateien macht das viel aus
        var platz = statfs(); let hier = ziel.deletingLastPathComponent()
        guard statfs(hier.path, &platz) == 0 else { throw ImportFehler(text: "\(hier.path) cannot be written.") }
        let block = max(Int(platz.f_bsize), 1), voll = teile.reduce(0) { $0 + $1.groesse }, braucht = teile.reduce(0) { $0 + ($1.groesse + block - 1) / block * block } + 20_000_000, frei = Int(platz.f_bavail) * block
        func gb(_ n: Int) -> String { String(format: "%.1f GB", locale: Locale(identifier: "en_US"), Double(n) / 1e9) }
        guard frei > braucht else { throw ImportFehler(text: "The portable app needs \(gb(braucht)), but only \(gb(frei)) are free there.") }

        let neu = hier.appending(path: ziel.deletingPathExtension().lastPathComponent + " (copying \(UUID().uuidString.prefix(8))).app")   // eigener Name: Was dort sonst liegt, gehört jemand anderem
        do {
            var fertig = 0, ordnerDa: Set<String> = []
            for t in teile {
                let z = neu.appending(path: t.nach), o = z.deletingLastPathComponent()
                if ordnerDa.insert(o.path).inserted { try fm.createDirectory(at: o, withIntermediateDirectories: true) }
                guard copyfile(t.von.path, z.path, nil, copyfile_flags_t(COPYFILE_DATA)) == 0 else { throw ImportFehler(text: "Copying stopped: \(String(cString: strerror(errno))).") }
                removexattr(z.path, "com.apple.quarantine", 0)   // wandert sonst mit: Eine geladene App hat macOS hier schon geprüft, die Kopie entsteht auf diesem Mac
                if t.nach.hasPrefix("Contents/MacOS/") { chmod(z.path, 0o755) }
                fertig += t.groesse; melde(0.95 * Double(fertig) / Double(voll), "Copying \(gb(fertig)) of \(gb(voll))")
            }
            try JSONEncoder().encode(e.fuerKoffer).write(to: neu.appending(path: bauch + "/starter.json"))
            let info = neu.appending(path: "Contents/Info.plist")   // eigene Kennung, sonst holt macOS die installierte App nach vorn
            guard var p = try PropertyListSerialization.propertyList(from: Data(contentsOf: info), format: nil) as? [String: Any], let id = p["CFBundleIdentifier"] as? String else { throw ImportFehler(text: "The app is damaged.") }
            p["CFBundleIdentifier"] = id + ".portable"; p["CFBundleName"] = "Quadverse Portable"
            try PropertyListSerialization.data(fromPropertyList: p, format: .xml, options: 0).write(to: info)
            melde(0.96, "Sealing the app")
            let c = Process(); c.executableURL = URL(filePath: "/usr/bin/codesign"); c.arguments = ["--force", "--sign", "-", neu.path]; c.standardError = FileHandle.nullDevice
            try c.run(); c.waitUntilExit()
            guard c.terminationStatus == 0 else { throw ImportFehler(text: "The portable app could not be signed.") }
            try Self.tausche(neu, nach: ziel)
        } catch { try? fm.removeItem(at: neu); throw error }
    }
}
#endif
