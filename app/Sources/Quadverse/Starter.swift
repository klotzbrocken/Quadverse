#if canImport(SwiftUI)
import SwiftUI

extension Spiel {
    var farbe: Color { [Color(red: 0.96, green: 0.42, blue: 0.34), Color(red: 0.86, green: 0.67, blue: 0.36), Color(red: 0.52, green: 0.80, blue: 0.42), Color(red: 0.46, green: 0.72, blue: 1), Color(red: 0.74, green: 0.58, blue: 1), Color(red: 1, green: 0.84, blue: 0.24), Color(red: 0.32, green: 0.84, blue: 0.82), Color(red: 0.98, green: 0.52, blue: 0.74), Color(red: 0.68, green: 0.76, blue: 0.88), Color(red: 0.80, green: 0.80, blue: 0.52), Color(red: 1, green: 0.62, blue: 0.30), Color(red: 0.90, green: 0.24, blue: 0.34), Color(red: 0.98, green: 0.72, blue: 0.14), Color(red: 0.44, green: 0.88, blue: 0.62), Color(red: 0.80, green: 0.46, blue: 0.40), Color(red: 0.62, green: 0.92, blue: 0.30), Color(red: 0.90, green: 0.46, blue: 0.86), Color(red: 0.42, green: 0.54, blue: 1)][rawValue] }
    var kurz: String { ["Doom", "Quake 1", "Quake 2", "Quake III", "UT99", "Duke 3D", "UT2004", "Turok 2", "Hexen II", "ET", "Elite Force", "Blood", "Half-Life", "Unreal", "Blood II", "AvP", "SiN", "Deus Ex"][rawValue] }
    var gefuehl: String { ["Fast, with a long slide", "Steers in mid-air", "Direct and a bit heavier", "Precise and balanced", "Nimble, wild weapons", "High jumps, big boots", "Double jumps and dodges", "Long leaps, heavy guns", "Quick feet, spells and staffs", "Sprints, real guns, hard hits", "Floaty jumps, phasers and beams", "Fast and grim, fire and dynamite", "Long jumps, lab guns and hornets", "Smooth runs, alien shards and flak", "Quick kills, tesla, napalm and bombs", "Huge leaps, blades, spears and plasma", "Solid steps, magnums, pulses and mines", "Measured steps, reloads, one big LAW"][rawValue] }
    var datei: String { ["DOOM2.WAD", "id1 folder", "baseq2 folder", "baseq3 folder, or baseoa of OpenArena", "game folder with Maps and System", "DUKE3D.GRP", "game folder with Animations and Maps", "CD image (.iso), DATA1.CAB or game.kpf", "data1 folder", "etmain folder", "CD image (.iso) or pak0.pk3", "folder with BLOOD.RFF", "valve folder", "game folder with Maps and Sounds", "folder with BLOOD2.REZ", "folder with avp_rifs", "folder with pak0.sin, or the CD", "game folder with Maps and System"][rawValue] }
    /// Für die Seite „Eras and weapons“, Namen wie in README.md: eine je Art aus waffenArten, zuletzt was das volle Arsenal dazugibt
    static let waffenArten = ["Start", "Bullets", "Shotgun", "Energy", "Rockets", "Sixth"]
    var waffen: [String] { Self.waffenNamen[rawValue] }
    private static let waffenNamen = [
        ["Fist", "Chaingun", "Super shotgun", "Plasma rifle", "Rocket launcher", "", "Chainsaw, BFG 9000"],
        ["Axe", "Nailgun", "Double-barrelled shotgun", "Super nailgun", "Rocket launcher", "", "Grenade launcher, Thunderbolt"],
        ["Blaster", "Machine gun", "Super shotgun", "HyperBlaster", "Rocket launcher", "Railgun", "BFG10K"],
        ["Gauntlet", "Machine gun", "Shotgun", "Plasma gun", "Rocket launcher", "Railgun", "Lightning gun"],
        ["Impact Hammer", "Minigun", "Flak Cannon", "Pulse Gun", "Rocket Launcher", "Sniper Rifle", "Shock Rifle, Ripper, Redeemer, Chainsaw, double Enforcers"],
        ["Mighty Foot", "Chaingun Cannon", "Shotgun", "Freezethrower", "RPG", "", "Pipe bombs, Devastator, Shrinker, Expander, Laser Tripbomb"],
        ["Shield Gun", "Minigun", "Flak Cannon", "Link Gun", "Rocket Launcher", "Lightning Gun", "Shock Rifle, Bio-Rifle, Redeemer, dual Assault Rifles, classic Sniper Rifle"],
        ["War Blade", "Mag 60", "Shotgun", "Firestorm Cannon", "Scorpion Launcher", "Cerebral Bore", "Plasma Rifle, Razor Wind, Grenade Launcher, Nuke, Shredder, PFM Layer, Flamethrower"],
        ["Gauntlets", "Purifier", "Bone Shards", "Magic Missile", "Meteor Staff", "Set Staff", "The weapons of all four classes, from the Crossbow to the Raven Staff"],
        ["Knife", "Thompson or MP40", "Garand or K43", "FG42", "Panzerfaust", "Scoped rifle", "Flamethrower, mortar, rifle grenade, mobile MG42"],
        ["Bat'leth", "Enhanced Compression Rifle", "Assault Rifle", "Compression Rifle", "Quantum Burst", "Scoped rifle", "Phaser, Arc Launcher, Tetryon Gatling Gun, I-Mod, Radiation Disruptor, Drull Staff, Romulan Disruptor"],
        ["Pitchfork", "Tommy Gun", "Sawed-off Shotgun", "Tesla Cannon", "Napalm Launcher", "Voodoo Doll", "Flare Gun, TNT, Spray Can, Life Leech, Proximity TNT, Remote TNT"],
        ["Crowbar", "MP5", "SPAS-12", "Hivehand", "RPG", "Crossbow", "Glock, .357 Magnum, hand grenades, Gluon Gun, Tau Cannon, Satchel Charge, Tripmine, Snarks"],
        ["Dispersion Pistol", "Minigun", "Flak Cannon", "Stinger", "Eightball Gun", "Rifle", "AutoMag, ASMD, Razorjack, GES BioRifle"],
        ["Knife", "M16", "Sawed-off Shotgun", "Tesla Cannon", "Napalm Cannon", "BMG Sniper Rifle", "Beretta, Flare Gun, Howitzer, Bug Spray, Death-Ray, Singularity Cannon, Proximity Bomb, Remote Bomb"],
        ["Wrist Blades", "Plasma Pistol", "Speargun", "Plasma Caster", "Smart Disc", "", "Combistick. The Marine has a Cudgel, Pulse Rifle, Pistol, Smartgun, SADAR, Two Pistols, Flamethrower, Grenade Launcher, Minigun and Skeeter"],
        ["Fists", "Assault Rifle", "Shotgun", "Pulse Rifle", "Rocket Launcher", "Sniper Rifle", "Magnum, HV Gun, HV grenades, Speargun, Spider Mines, Quantum Destabilizer"],
        ["Dragon's Tooth", "Assault Rifle", "Sawed-off Shotgun", "Plasma Rifle", "GEP Gun", "Sniper Rifle", "Pistol, Assault Shotgun, 20mm rounds, Mini-Crossbow, Flamethrower, LAM, LAW"],
    ]
}

@MainActor @Observable final class Lage {
    let start: Spielstart
    var e: Einstellungen { didSet { if e != oldValue { try? start.sichere(e); if ohne.contains(e.map) { e.meide(ohne) }; if e.daten != oldValue.daten { pruefe() }; if e.modus != oldValue.modus || e.internet != oldValue.internet { netz() } } } }
    var fehler: [Spiel: String] = [:]
    var geprueft = false
    var ohne: Set<String> = []   // Maps, deren Dateien fehlen
    var openArena = false        // steht für Quake III
    var titel: [Spiel: NSImage] = [:]
    var eigenes: Set<Spiel> = []   // Kacheln mit eigenem Bild
    var weich: [Spiel: NSImage] = [:]   // dasselbe Bild über 5 x 5 Punkte: ein weicher Verlauf in seinen Farben
    private static func verlauf(_ b: NSImage) -> NSImage? {
        [5, 60].reduce(b.cgImage(forProposedRect: nil, context: nil, hints: nil)) { q, n in   // zurück auf 60 Punkte, sonst sieht man Stufen
            guard let q, let c = CGContext(data: nil, width: n, height: n, bitsPerComponent: 8, bytesPerRow: 0, space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.noneSkipLast.rawValue) else { return nil }
            c.interpolationQuality = .high; c.draw(q, in: CGRect(x: 0, y: 0, width: n, height: n)); return c.makeImage()
        }.map { NSImage(cgImage: $0, size: .init(width: 60, height: 60)) }
    }
    private func ladeTitel() { eigenes = []; titel = Spiel.allCases.reduce(into: [:]) { if let b = NSImage(contentsOf: start.cover($1)) { $0[$1] = b; eigenes.insert($1) } else { $0[$1] = NSImage(contentsOf: start.titelbild($1)) } }; weich = titel.compactMapValues(Self.verlauf) }
    /// Eigenes Bild für eine Kachel, nil nimmt es zurück. Gespeichert wird eine kleine Kopie, die Datei des Spielers darf danach verschwinden.
    func cover(_ s: Spiel, _ u: URL?) {
        let ziel = start.cover(s)
        do {
            if let u {
                guard let q = CGImageSourceCreateWithURL(u as CFURL, nil), let b = CGImageSourceCreateThumbnailAtIndex(q, 0, [kCGImageSourceCreateThumbnailFromImageAlways: true, kCGImageSourceThumbnailMaxPixelSize: 800, kCGImageSourceCreateThumbnailWithTransform: true] as CFDictionary),
                      let d = NSBitmapImageRep(cgImage: b).representation(using: .png, properties: [:]) else { throw ImportFehler(text: "\(u.lastPathComponent) is not a picture that can be read.") }
                try FileManager.default.createDirectory(at: ziel.deletingLastPathComponent(), withIntermediateDirectories: true); try d.write(to: ziel, options: .atomic)
            } else { try FileManager.default.removeItem(at: ziel) }
            meldung = nil
        } catch { meldung = error.localizedDescription }
        ladeTitel()
    }
    var hdStand: [Spiel: String] = [:]   // Auskunft zu jedem HD-Paket, Fehler mit "!" davor
    var fortschritt: (Double, String)?
    var laeuft = false { didSet { Updates.da.spielLaeuft = laeuft } }
    var meldung: String?
    var partien: [Partie]?                       // nil = noch nicht gesucht
    var aussen: Freigabe.Lage = .wartet
    @ObservationIgnored private var freigabe: Freigabe?
    @ObservationIgnored private var suche: Task<Void, Never>?

    /// Passt Suche und Portfreigabe an die Spielart an.
    func netz() {
        suche?.cancel(); suche = nil; meldung = nil
        if e.modus == .gast { suche = Task { while !Task.isCancelled { let p = await Task.detached { Netz.frage(nil) }.value; if !Task.isCancelled { partien = p }; try? await Task.sleep(for: .seconds(3)) } } }
        if e.modus == .gastgeber, e.internet { if freigabe == nil { aussen = .wartet; freigabe = Freigabe { l in MainActor.assumeIsolated { self.aussen = l } } } } else { freigabe = nil }
    }

    init(start: Spielstart = .standard) { self.start = start; e = start.lade(); if Einstellungen.sauber(e.name).isEmpty { e.name = Einstellungen().name }; ladeTitel(); pruefe(); netz() }

    func pruefe() {
        if start.koffer != nil { geprueft = true; openArena = start.openArena(e.daten); ohne = start.fehlende(e.daten); e.meide(ohne); return }   // die Originale sind nicht dabei
        let d = e.daten, start = start; geprueft = false
        Task {
            let f = await Task.detached { d.spiele.reduce(into: [Spiel: String]()) { $0[$1] = Spieldaten.pruefe($1, d[$1]) } }.value
            let oa = await Task.detached { start.openArena(d) }.value; if d == e.daten { openArena = oa; fehler = f; geprueft = true }
            let o = await Task.detached { start.fehlende(d) }.value; if d == e.daten { ohne = o; e.meide(o) }
            let h = await Task.detached { Spiel.allCases.reduce(into: [Spiel: String]()) { z, s in guard let k = s.hd, let p = d.hd[k] else { return }; do { z[s] = "\(try HDPaket(s, p).zahl) pictures found" } catch { z[s] = "!" + error.localizedDescription } } }.value
            if d == e.daten { hdStand = h }
        }
    }
    var bereit: Bool { geprueft && fehler.isEmpty && e.hindernis(ohne: ohne) == nil && fortschritt == nil && !laeuft }

    /// Alles in eine App, danach zeigt der Finder sie
    func packe(nach ziel: URL) {
        let e = e, start = start; meldung = nil; fortschritt = (0, "Preparing")
        Task {
            do {
                try await Task.detached { try start.packe(e, nach: ziel) { a, t in Task { @MainActor in if self.fortschritt != nil { self.fortschritt = (a, t) } } } }.value
                NSWorkspace.shared.activateFileViewerSelecting([ziel])
            } catch { meldung = error.localizedDescription }
            fortschritt = nil
        }
    }

    func spiele() {
        let e = e, start = start; meldung = nil; fortschritt = (0, "Preparing")
        Task {
            do {
                if e.modus == .gast {   // erst fragen, dann laden: So kommt die Absage hier an und nicht als Text im Spiel
                    guard let p = await Task.detached(operation: { Netz.frage(e.adresse, frist: 3).first }).value else { throw ImportFehler(text: "No game answers at \(e.adresse). Is it running, and is the address right?") }
                    if let h = p.hindernis(e, ohne: await Task.detached { start.fehlende(e.daten) }.value) { throw ImportFehler(text: h) }
                }
                let p = try await Task.detached { try start.bereite(e) { a, t in Task { @MainActor in if self.fortschritt != nil { self.fortschritt = (a, t) } } } }.value
                p.terminationHandler = { p in
                    let schlecht = p.terminationStatus != 0 || p.terminationReason == .uncaughtSignal || start.fehlerzeile != nil
                    Task { @MainActor in
                        self.laeuft = false; NSApp.unhide(nil); NSApp.activate()
                        if schlecht { self.meldung = start.fehlerzeile ?? "The game quit unexpectedly. Details: \(start.protokoll.path)" }
                    }
                }
                try p.run(); ladeTitel(); fortschritt = nil; laeuft = true; NSApp.hide(nil)
            } catch { fortschritt = nil; meldung = error.localizedDescription }
        }
    }
}

/// Die Startansicht zeigt, was vor fast jedem Spiel neu entschieden wird. Alles andere öffnet sich als Seite im selben Fenster und darf rollen,
/// deshalb schrumpft nichts, wenn Spiele oder Regeln dazukommen. Zurück geht es mit Back oder Esc, Play steht auf jeder Seite.
struct StarterView: View {
    enum Teil: String { case arena, bots, regeln, freunde, aeren, allgemein, spiele, hd, ueber
        static let einstellungen = [allgemein, spiele, hd, ueber]
        var titel: String { switch self { case .arena: "Arena"; case .bots: "Bots"; case .regeln: "Rules"; case .freunde: "Invite friends"; case .aeren: "Eras and weapons"; default: "Settings" } }
    }
    static let breite: CGFloat = 1160, hoehe: CGFloat = 710   // beim ersten Öffnen, dazu kommen 28 Punkte Titelleiste. Danach merkt sich macOS die Größe.
    static let kleinste = CGSize(width: 940, height: 644), groesste = CGSize(width: 1600, height: 972)
    @State private var l: Lage
    @State private var offen: Teil?; @State private var weg: [Teil?] = []; @State private var zeigtAuf: Spiel?   // weg: wohin Back führt
    @State private var gross: CGSize   // so groß ist das Fenster gerade
    @State private var filterSpiel: Spiel?; @State private var passend = false; @State private var mischt = false; @State private var blick: Spiel
    @MainActor init(lage: Lage? = nil, offen: Teil? = nil, gross: CGSize = .init(width: breite, height: hoehe)) { let l = lage ?? Lage(); _l = State(initialValue: l); _offen = State(initialValue: offen); _gross = State(initialValue: gross); _blick = State(initialValue: l.e.aera); if offen != nil { _weg = State(initialValue: [nil]) } }
    private var rand: CGFloat { gross.width < 860 ? 20 : 28 }

    /// So viele Hüllen in einer Reihe, dass zwei Reihen in die Höhe passen und die Breite füllen. 419: alles auf der Startseite außer den Hüllen.
    nonisolated static func spalten(_ spiele: Int, breit: CGFloat, hoch: CGFloat) -> Int { max(10, (spiele + 1) / 2, Int(((breit + 7) / ((hoch - 419) / 2 * 104 / 142 + 7)).rounded(.up))) }

    private func geh(_ t: Teil) {
        if t == .aeren { blick = l.e.aera }
        if let o = offen, Teil.einstellungen.contains(o), Teil.einstellungen.contains(t) { offen = t; return }   // nur ein anderer Bereich derselben Seite
        if t != offen { if let k = weg.firstIndex(of: t) { weg = Array(weg.prefix(k)) } else { weg.append(offen) } }
        offen = t
    }
    private func zurueck() { offen = weg.popLast() ?? nil }

    var body: some View {
        VStack(spacing: 0) {
            kopf
            if let offen { inhalt(offen).frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading) } else { rollend { startansicht } }
            fuss.padding(.horizontal, rand).padding(.vertical, 14).background(.black.opacity(0.35))
        }
        .frame(minWidth: Self.kleinste.width, maxWidth: Self.groesste.width, minHeight: Self.kleinste.height, maxHeight: Self.groesste.height)   // auf jeder Seite gleich groß
        .onGeometryChange(for: CGSize.self) { $0.size } action: { gross = $0 }
        .background(Color(red: 0.085, green: 0.082, blue: 0.09))
        .tint(l.e.aera.farbe).preferredColorScheme(.dark)
        .disabled(l.fortschritt != nil || l.laeuft)
        .task {   // macOS markiert beim Öffnen das erste Textfeld, der erste Tastendruck würde es löschen. Auch dann, wenn das Fenster im Hintergrund aufgeht.
            for _ in 0..<40 {
                if let w = NSApp.windows.first(where: { $0.firstResponder is NSText }) { w.makeFirstResponder(nil); break }
                try? await Task.sleep(for: .milliseconds(25))
            }
        }
        .onChange(of: l.geprueft) { if l.geprueft, !l.fehler.isEmpty { geh(.spiele) } }   // ohne Spieldaten geht nichts, also gleich dorthin
        .onChange(of: l.e.spielart == .flaggen) { filterSpiel = nil }
        .onReceive(NotificationCenter.default.publisher(for: NSApplication.didBecomeActiveNotification)) { _ in if !l.fehler.isEmpty { l.pruefe() } }  // Laufwerk inzwischen angesteckt?
    }

    private func rollend(@ViewBuilder _ c: () -> some View) -> some View {
        ScrollView { VStack(alignment: .leading, spacing: 18, content: c).padding(.horizontal, rand).padding(.vertical, 18).frame(maxWidth: .infinity, alignment: .leading) }.scrollBounceBehavior(.basedOnSize)
    }
    @ViewBuilder private func inhalt(_ t: Teil) -> some View {
        switch t {
        case .arena: arenen
        case .bots: rollend { mitspieler }
        case .regeln: rollend { regeln }
        case .freunde: rollend { einladung }
        case .aeren: rollend { aeren }
        case .allgemein, .spiele, .hd, .ueber: einstellungen
        }
    }
    @ViewBuilder private var startansicht: some View {
        block("Your era", l.e.aera.gefuehl) {
            let spiele = Spiel.nachJahr.filter { l.start.koffer == nil || !fehlt($0) }   // höchstens zwei Reihen
            LazyVGrid(columns: Array(repeating: GridItem(.flexible(), spacing: 7), count: Self.spalten(spiele.count, breit: gross.width - 2 * rand, hoch: gross.height)), spacing: 7) { ForEach(spiele) { karte($0) } }
        } neben: {
            Button("Weapons and speed") { geh(.aeren) }.buttonStyle(.link).foregroundStyle(.primary).underline()
            Picker("Your character", selection: $l.e.figur) { ForEach(0..<3, id: \.self) { Text(Einstellungen.figuren(l.e.aera, openArena: l.openArena)[$0]).tag($0) } }.pickerStyle(.segmented).labelsHidden().fixedSize().help("Your character")
        }
        if l.e.modus == .gast { beitritt } else {
            block("Game mode", Self.modi[l.e.spielart.rawValue].1) {
                LazyVGrid(columns: Array(repeating: GridItem(.flexible(), spacing: 7), count: gross.width < 860 ? 4 : 8), spacing: 7) {
                    ForEach(Self.modi.indices, id: \.self) { i in let an = l.e.spielart.rawValue == i
                        Button { l.e.spielart = .init(rawValue: i)! } label: { Text(Self.modi[i].0).font(.system(size: 13, weight: an ? .semibold : .regular)).multilineTextAlignment(.center).lineLimit(2).padding(.horizontal, 3).frame(maxWidth: .infinity).frame(height: 40).contentShape(.rect) }
                            .buttonStyle(Kachel(an: an, farbe: l.e.aera.farbe, voll: true)).accessibilityAddTraits(an ? .isSelected : [])
                    }
                }
            }
            kacheln
        }
    }
    private static let modi = [("Takeover", "The last era standing wins the round."), ("Stay in Era", "Everyone keeps their era. The most frags win."), ("Slipstream", "Press Q and E to change your era while you play. The most frags win."), ("Absolute Chaos", "Players suddenly swap era and gear. The most frags win."), ("Multiverse", "Invisible borders drift across the map. Cross one and your era changes. The most frags win."), ("Reborn", "Every time you die you come back in another era. The most frags win."), ("Exile", "One hit with the Slipstream sends a player into exile. The most frags win."), ("CTF", "Red against blue. Carry their flag to yours. F: grappling hook or translocator, depending on your era.")]

    private func block(_ titel: String, _ hinweis: String = "", @ViewBuilder _ inhalt: () -> some View, @ViewBuilder neben: () -> some View = { EmptyView() }) -> some View {
        VStack(alignment: .leading, spacing: 10) {
            HStack(spacing: 10) { Text(titel).font(.system(size: 15, weight: .bold)).fixedSize().accessibilityAddTraits(.isHeader); Text(hinweis).font(.system(size: 13)).foregroundStyle(.secondary).lineLimit(2); Spacer(minLength: 0); neben() }.frame(minHeight: 22)
            inhalt()
        }.frame(maxWidth: .infinity, alignment: .leading)
    }

    private var kopf: some View {
        let h: CGFloat = offen != nil ? 60 : 84
        return HStack(alignment: offen == nil ? .bottom : .center, spacing: 16) {
            if let offen {
                Button { zurueck() } label: { Label("Back", systemImage: "chevron.left").font(.system(size: 14, weight: .semibold)).padding(.horizontal, 12).frame(height: 36).background(.black.opacity(0.6), in: .rect(cornerRadius: 8)).overlay { RoundedRectangle(cornerRadius: 8).strokeBorder(.white.opacity(0.2)) }.contentShape(.rect) }
                    .buttonStyle(.plain).keyboardShortcut(.cancelAction).help("Back (Esc)")
                Text(offen.titel).font(.system(size: 24, weight: .bold)).accessibilityAddTraits(.isHeader)
                Spacer()
                if let (a, b) = jetzt(offen) { VStack(alignment: .trailing, spacing: 1) { Text(a).font(.system(size: 14, weight: .semibold)); Text(b).font(.system(size: 13)).foregroundStyle(.white.opacity(0.8)) }.lineLimit(1) }
            } else {
                VStack(alignment: .leading, spacing: 2) {
                    Text(spielname).font(.system(size: 46, weight: .black)).fontWidth(.compressed).accessibilityAddTraits(.isHeader)
                    Text("One arena, a different era for everyone.").font(.title3).foregroundStyle(.white.opacity(0.85))
                }
                Spacer()
                Picker("Match", selection: $l.e.modus) { Text("Play alone").tag(Einstellungen.Modus.allein); Text("Host").tag(Einstellungen.Modus.gastgeber); Text("Join").tag(Einstellungen.Modus.gast) }
                    .pickerStyle(.segmented).labelsHidden().controlSize(.large).fixedSize()
            }
        }
        .shadow(color: .black, radius: 6)
        .padding(.horizontal, rand).padding(.bottom, offen == nil ? 14 : 8).frame(height: h, alignment: offen == nil ? .bottom : .center)
        .background {   // reicht unter die Titelleiste
            Color.black.overlay { Image(decorative: Raum.bild(l.e.aera, breite: Int(Self.breite) * 2, hoehe: 352), scale: 1).resizable().interpolation(l.e.aera == .q3 ? .high : .none).scaledToFill().id(l.e.aera).transition(.opacity) }
                .overlay { LinearGradient(colors: [.black.opacity(0.75), .black.opacity(0.1), .black.opacity(0.6)], startPoint: .leading, endPoint: .trailing) }.clipped().ignoresSafeArea(edges: .top)
        }.animation(.easeOut(duration: 0.25), value: l.e.aera)
    }
    private func jetzt(_ t: Teil) -> (String, String)? {
        switch t {
        case .arena: Einstellungen.maps.first { $0.id == l.e.map }.map { ($0.titel, $0.heimat.titel) }
        case .regeln: (Einstellungen.Waffen.namen[l.e.waffen.rawValue], Self.modi[l.e.spielart.rawValue].0)
        case .aeren: (l.e.aera.titel, "Your era")
        default: nil
        }
    }

    /// Ein Spiel, das noch nicht eingerichtet ist, führt gleich zu seinen Dateien statt zu einer Fehlermeldung.
    private func karte(_ s: Spiel) -> some View {
        let an = l.e.aera == s, da = !fehlt(s)
        return Button { if da { l.e.aera = s } else { geh(.spiele) } } label: {
            huelle(s, da).frame(maxWidth: .infinity).aspectRatio(104 / 142, contentMode: .fit).clipped()
                .overlay(alignment: .bottomLeading) {
                    if !da || !l.eigenes.contains(s) {   // auf einer eigenen Hülle steht der Name schon
                        Text(s == .q3 && l.openArena ? OpenArena.titel : s.kachel).font(.system(size: 14, weight: .bold)).lineLimit(1).minimumScaleFactor(0.8).foregroundStyle(da ? .primary : .secondary).padding(.horizontal, 8).padding(.bottom, 8).padding(.top, 30)
                            .frame(maxWidth: .infinity, alignment: .leading).background { LinearGradient(colors: [.clear, .black.opacity(0.8)], startPoint: .top, endPoint: .bottom) }
                    }
                }
                .overlay(alignment: .topTrailing) { if an { Image(systemName: "checkmark.circle.fill").font(.title3).foregroundStyle(.black, s.farbe).padding(5) } }
                .overlay { if !da { Label("Add", systemImage: "plus").font(.callout) } }
                .contentShape(.rect)
        }.buttonStyle(Kachel(an: an, farbe: s.farbe)).help("\(s.titel). \(s.gefuehl)").accessibilityLabel(da ? "\(s.titel). \(s.gefuehl)" : "Add \(s.titel)").accessibilityAddTraits(an ? .isSelected : [])
            .overlay(alignment: .topLeading) {   // eigenes Titelbild: Stift beim Zeigen, dasselbe im Kontextmenü, oder ein Bild auf die Kachel ziehen
                if da { Menu { coverWahl(s) } label: { Image(systemName: "pencil").font(.system(size: 11, weight: .bold)).foregroundStyle(.white).frame(width: 22, height: 22).background(.black.opacity(0.7), in: .circle) }.menuStyle(.button).buttonStyle(.plain).menuIndicator(.hidden).fixedSize().padding(4).opacity(zeigtAuf == s ? 1 : 0).help("Change the cover").accessibilityLabel("Change the cover of \(s.titel)") }
            }
            .onHover { if $0 { zeigtAuf = s } else if zeigtAuf == s { zeigtAuf = nil } }
            .contextMenu { if da { coverWahl(s) } }
            .dropDestination(for: URL.self) { u, _ in guard da, let u = u.first else { return false }; l.cover(s, u); return true }
    }

    /// Hochformat wie eine Spielehülle. In den Spieldaten stecken nur fast quadratische Titelbilder: Sie stehen ungeschnitten oben und laufen unten in ihre eigenen Farben aus. Ein eigenes Bild füllt die ganze Hülle.
    private func huelle(_ s: Spiel, _ da: Bool) -> some View {
        Color.clear.overlay {
            if da, let t = l.titel[s] {
                Image(nsImage: l.eigenes.contains(s) ? t : l.weich[s] ?? t).resizable().interpolation(.high).scaledToFill()
            } else { RaumBild(spiel: s, breite: 160, hoehe: 219).opacity(da ? 1 : 0.3) }
        }.overlay(alignment: .top) {
            if da, !l.eigenes.contains(s), let t = l.titel[s] {
                Image(nsImage: t).resizable().interpolation(.high).scaledToFit().scaleEffect(s == .hl ? 1.5 : 1, anchor: .topTrailing).clipped()   // Half-Life: ohne das angeschnittene „LOADING“
                    .mask { LinearGradient(stops: [.init(color: .black, location: 0.72), .init(color: .clear, location: 1)], startPoint: .top, endPoint: .bottom) }
            }
        }.accessibilityHidden(true)
    }

    @ViewBuilder private func coverWahl(_ s: Spiel) -> some View {
        Button("Choose a cover …") { let p = NSOpenPanel(); p.allowedContentTypes = [.image]; p.message = "\(s.titel): choose a picture for its tile"; p.prompt = "Choose"; if p.runModal() == .OK, let u = p.url { l.cover(s, u) } }
        if l.eigenes.contains(s) { Button("Use the original cover") { l.cover(s, nil) } }
    }

    // MARK: Kacheln

    private var kacheln: some View {
        let m = Einstellungen.maps.first { $0.id == l.e.map }, n = l.e.bots.count, staerken = Set(l.e.bots.map(\.skill)), frei = Einstellungen.maxBots - n
        let zeit = l.e.zeitlimit == 0 ? "no time limit" : "\(l.e.zeitlimit) min\(l.e.spielart == .uebernahme ? " each" : "utes")", ende = l.e.spielart == .uebernahme ? "\(duell ? 15 : l.e.runden) rounds" : l.e.spielart == .flaggen ? l.e.eroberungen == 0 ? "no capture limit" : "\(l.e.eroberungen) captures" : l.e.fraggrenze == 0 ? "no frag limit" : "\(l.e.fraggrenze) frags"
        return HStack(spacing: 10) {
            feld(.arena, "Arena", m?.titel ?? "", m.map { fehlt($0.heimat) ? "Needs \($0.heimat.titel)" : "\($0.heimat.kurz), \(art($0))" } ?? "")
            feld(.bots, "Bots", n == 0 ? "None" : n == 1 ? "1 bot" : "\(n) bots", l.e.modus == .gastgeber ? (frei == 1 ? "1 seat for friends" : "\(frei) seats for friends") : n == 0 ? "You are on your own" : staerken.count == 1 ? Einstellungen.staerken[staerken.first! - 1] : "Mixed skill")
            feld(.regeln, "Rules", Einstellungen.Waffen.namen[l.e.waffen.rawValue] + (l.e.duell ? " 1 vs 1" : ""), "\(ende), \(zeit)")
            if l.e.modus == .gastgeber { feld(.freunde, "Invite friends", heim ?? "No network", l.e.internet ? "Open to the Internet" : "On this network") }
        }
    }
    private func fehlt(_ s: Spiel) -> Bool { !l.e.daten.spiele.contains(s) || l.e.daten[s].isEmpty }
    private func feld(_ t: Teil, _ titel: String, _ wert: String, _ detail: String) -> some View {
        Button { geh(t) } label: {
            HStack(spacing: 8) {
                VStack(alignment: .leading, spacing: 3) {
                    Text(titel).font(.callout).foregroundStyle(.secondary)
                    Text(wert).font(.system(size: 16, weight: .semibold)).lineLimit(1).minimumScaleFactor(0.7).frame(height: 20)
                    HStack(spacing: 4) {
                        if t == .bots { ForEach(Array(l.e.botAeren.enumerated()), id: \.offset) { Circle().fill($1.farbe).frame(width: 7, height: 7) } }
                        Text(detail).font(.callout).foregroundStyle(.secondary).lineLimit(1).minimumScaleFactor(0.8).padding(.leading, t == .bots && !l.e.bots.isEmpty ? 3 : 0)
                    }.frame(height: 16)
                }
                Spacer(minLength: 0); Image(systemName: "chevron.right").font(.callout.weight(.semibold)).foregroundStyle(.secondary)
            }.padding(.horizontal, 14).frame(maxWidth: .infinity).frame(height: 84).contentShape(.rect)
        }.buttonStyle(Kachel(an: false, farbe: l.e.aera.farbe)).accessibilityLabel("\(titel): \(wert), \(detail)").accessibilityHint("Opens the choices")
    }

    private func art(_ m: Einstellungen.Karte) -> String { m.info.split(separator: ", ", maxSplits: 1).last.map(String.init) ?? "" }
    /// Nach Spielen gruppiert, links springt man zu einem Spiel. Ein Klick wählt, Play steht daneben.
    private var arenen: some View {
        let ctf = l.e.spielart == .flaggen, spieler = l.e.bots.count + 1, alle = Einstellungen.maps.filter { $0.ctf == ctf && !fehlt($0.heimat) && !l.ohne.contains($0.id) }
        let sicht = alle.filter { m in guard passend, let z = m.info.firstMatch(of: #/(\d+) to (\d+) players/#) else { return true }; return Int(z.1)! <= spieler && Int(z.2)! >= spieler }
        let spiele = Spiel.nachJahr.filter { s in alle.contains { $0.heimat == s } }, nur = filterSpiel.flatMap { spiele.contains($0) ? $0 : nil }, gezeigt = spiele.filter { s in (nur == nil || nur == s) && sicht.contains { $0.heimat == s } }
        return HStack(alignment: .top, spacing: 0) {
            leiste {
                nav("All games", nil, "\(sicht.count)", nur == nil) { filterSpiel = nil }
                ForEach(spiele) { s in nav(s.kurz, s.farbe, "\(sicht.filter { $0.heimat == s }.count)", nur == s) { filterSpiel = s } }
            }
            ScrollViewReader { roller in
                ScrollView {
                    VStack(alignment: .leading, spacing: 20) {
                        if !ctf { HStack(spacing: 10) { Toggle("Only arenas that fit \(spieler == 1 ? "1 player" : "\(spieler) players")", isOn: $passend).toggleStyle(.switch); Text("You and your bots").foregroundStyle(.secondary) }.font(.system(size: 14)) }
                        ForEach(gezeigt) { s in
                            VStack(alignment: .leading, spacing: 8) {
                                HStack(spacing: 12) { RaumBild(spiel: s, breite: 64, hoehe: 36).clipShape(.rect(cornerRadius: 6)); Text(s.titel).font(.system(size: 16, weight: .bold)).foregroundStyle(s.farbe).accessibilityAddTraits(.isHeader) }
                                LazyVGrid(columns: [GridItem(.adaptive(minimum: 220), spacing: 8)], spacing: 8) { ForEach(sicht.filter { $0.heimat == s }) { m in wahlkarte(m.titel, art(m), l.e.map == m.id) { l.e.map = m.id }.help(m.info) } }
                            }.id(s)
                        }
                        if gezeigt.isEmpty { Text("No arena fits. Switch the filter off to see all.").foregroundStyle(.secondary) }
                    }.padding(.leading, 4).padding(.trailing, rand).padding(.vertical, 16).frame(maxWidth: .infinity, alignment: .leading)
                }.id(nur)   // ein anderes Spiel beginnt oben
                    .onAppear { if nur == nil, let s = Einstellungen.maps.first(where: { $0.id == l.e.map })?.heimat, s != gezeigt.first { roller.scrollTo(s, anchor: .init(x: 0, y: 0.04)) } }   // die gewählte Arena ist gleich zu sehen
            }
        }
    }
    /// Liste links neben Arenen und Einstellungen
    private func leiste(@ViewBuilder _ c: () -> some View) -> some View { ScrollView { VStack(spacing: 1, content: c).padding(.vertical, 14) }.scrollBounceBehavior(.basedOnSize).frame(width: 178).padding(.leading, rand - 8).padding(.trailing, 16) }
    private func nav(_ t: String, _ farbe: Color?, _ zahl: String, _ an: Bool, _ tu: @escaping () -> Void) -> some View {
        Button(action: tu) {
            HStack(spacing: 8) { if let farbe { Circle().fill(farbe).frame(width: 10, height: 10) }; Text(t).fontWeight(an ? .semibold : .regular); Spacer(minLength: 0); Text(zahl).foregroundStyle(.secondary).monospacedDigit() }
                .font(.system(size: 14)).padding(.horizontal, 10).frame(height: 29).background(.white.opacity(an ? 0.16 : 0), in: .rect(cornerRadius: 8)).contentShape(.rect)
        }.buttonStyle(.plain).accessibilityAddTraits(an ? .isSelected : [])
    }
    /// Karte mit Titel und Erklärung, mit Haken, wenn sie gewählt ist
    private func wahlkarte(_ t: String, _ hilfe: String, _ an: Bool, _ tu: @escaping () -> Void) -> some View {
        Button(action: tu) {
            HStack(alignment: .top, spacing: 6) {
                VStack(alignment: .leading, spacing: 2) { Text(t).font(.system(size: 15, weight: .semibold)); Text(hilfe).font(.system(size: 13)).foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true) }.multilineTextAlignment(.leading)
                Spacer(minLength: 0); Image(systemName: "checkmark.circle.fill").font(.title3).foregroundStyle(.black, l.e.aera.farbe).opacity(an ? 1 : 0).accessibilityHidden(true)
            }.padding(.horizontal, 13).padding(.vertical, 10).frame(maxWidth: .infinity, minHeight: 58, maxHeight: .infinity, alignment: .topLeading).contentShape(.rect)
        }.buttonStyle(Kachel(an: an, farbe: l.e.aera.farbe)).accessibilityAddTraits(an ? .isSelected : [])
    }

    // MARK: Beitreten

    private var beitritt: some View {
        HStack(alignment: .top, spacing: 28) {
            block("Games on this network") {
                VStack(alignment: .leading, spacing: 8) {
                    if let p = l.partien, !p.isEmpty { ScrollView { VStack(spacing: 6) { ForEach(p) { partie($0) } } }.frame(maxHeight: max(250, gross.height - 420)) }
                    else {
                        HStack(spacing: 8) { ProgressView().controlSize(.small); Text("Looking for games …") }
                        if l.partien != nil { Text("Your friend has to press Play first. If nothing shows up, allow Quadverse in System Settings, Privacy & Security, Local Network, or enter the address.").font(.callout).foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true) }
                    }
                }.frame(maxWidth: .infinity, alignment: .leading)
            }
            VStack(spacing: 20) { block("Address") {
                TextField("Address", text: $l.e.adresse, prompt: Text("192.168.1.20")).labelsHidden().textFieldStyle(.roundedBorder).controlSize(.large)
                Text("The host sees the address in their launcher. Arena, rules and bots come from the host.").font(.callout).foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
            }; block("Your name") { name } }.frame(width: 300)
        }
    }
    private func partie(_ p: Partie) -> some View {
        let an = l.e.adresse == p.adresse, h = p.hindernis(l.e, ohne: l.ohne)
        return Button { l.e.adresse = p.adresse } label: {
            HStack {
                VStack(alignment: .leading, spacing: 3) { Text(p.name).font(.system(size: 15, weight: .semibold)); Text(h ?? "\(p.karte), \(p.spieler)").font(.callout).foregroundStyle(.secondary) }
                Spacer(); if an { Image(systemName: "checkmark.circle.fill").foregroundStyle(l.e.aera.farbe) }
            }.padding(.horizontal, 14).frame(minHeight: 54).contentShape(.rect)
        }.buttonStyle(Kachel(an: an, farbe: l.e.aera.farbe)).disabled(h != nil).accessibilityAddTraits(an ? .isSelected : [])
    }
    private var name: some View { TextField("Your name", text: $l.e.name).labelsHidden().textFieldStyle(.roundedBorder).controlSize(.large) }
    private var heim: String? { Netz.eigene.map { "\($0):\(Netz.port)" } }
    /// Was der Gastgeber seinen Freunden sagt.
    private var einladung: some View {
        VStack(alignment: .leading, spacing: 12) {
            Text("Press Play, then send your friends this address.").fixedSize(horizontal: false, vertical: true)
            if let heim { adresse("On this network:", heim) } else { Text("This Mac is not connected to a network.").foregroundStyle(.secondary) }
            Divider()
            Toggle("Open to the Internet", isOn: $l.e.internet)
            if !l.e.internet { Text("Asks your router to pass the game port to this Mac. Anyone who knows the address can join.").font(.callout).foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true) } else {
                switch l.aussen {
                case .wartet: Text("Asking the router to open the port …").foregroundStyle(.secondary)
                case .offen(let a): adresse("Over the Internet:", a)
                case .nein: Text("The router did not open the port. Forward UDP \(String(Netz.port)) to this Mac by hand, or play on one network.").fixedSize(horizontal: false, vertical: true)
                }
            }
        }.font(.system(size: 14)).frame(maxWidth: 560, alignment: .leading)
    }
    private func adresse(_ wo: String, _ a: String) -> some View {
        HStack(spacing: 6) {
            Text(wo); Text(a).font(.system(size: 20, weight: .semibold)).monospacedDigit().foregroundStyle(.primary).textSelection(.enabled)
            Button { NSPasteboard.general.clearContents(); NSPasteboard.general.setString(a, forType: .string) } label: { Image(systemName: "doc.on.doc") }.buttonStyle(.borderless).help("Copy the address").accessibilityLabel("Copy address \(a)")
        }
    }

    private var mitspieler: some View {
        let n = l.e.bots.count
        return VStack(alignment: .leading, spacing: 12) {
            HStack(spacing: 12) {
                Button { l.e.bots.removeLast() } label: { Image(systemName: "minus").frame(width: 24, height: 20) }.disabled(n == 0).accessibilityLabel("Remove a bot")
                Text(n == 1 ? "1 bot" : "\(n) bots").font(.system(size: 18, weight: .bold)).monospacedDigit().frame(width: 70)
                Button { l.e.bots.append(.init(skill: l.e.bots.last?.skill ?? 3)) } label: { Image(systemName: "plus").frame(width: 24, height: 20) }.disabled(n >= Einstellungen.maxBots).accessibilityLabel("Add a bot")
                Spacer(minLength: 0)
                if n > 1 {
                    Text("Skill for all").font(.system(size: 14))
                    staerke("Skill for all", Binding { Set(l.e.bots.map(\.skill)).count == 1 ? l.e.bots[0].skill : 0 } set: { w in for i in l.e.bots.indices { l.e.bots[i].skill = w } })
                }
            }.controlSize(.large)
            if n == 0 { Text("You are on your own.").foregroundStyle(.secondary) }
            ForEach(Array(zip(l.e.bots.indices, l.e.botAeren)), id: \.0) { i, a in Divider(); bot(i, a) }
            if let r = l.e.rivale {
                Divider()
                HStack(spacing: 10) {
                    Text("**\((40...60).contains(r.quote) ? "Rival" : "Challenge"): \(r.aera.titel).** In measured duels \(l.e.aera.titel) won \(r.quote) % on this map.").font(.system(size: 14)).fixedSize(horizontal: false, vertical: true)
                    Spacer(minLength: 0)
                    Button("Play against \(r.aera.kurz)") { l.e.bots[0].aera = r.aera }.disabled(l.e.bots[0].aera == r.aera)
                }
            }
        }
    }
    private func staerke(_ t: String, _ w: Binding<Int>) -> some View { Picker(t, selection: w) { ForEach(1...5, id: \.self) { Text(Einstellungen.staerken[$0 - 1]).tag($0) } }.pickerStyle(.segmented).labelsHidden().controlSize(gross.width < 860 ? .regular : .large).fixedSize() }
    private func bot(_ i: Int, _ a: Spiel) -> some View {
        HStack(spacing: 10) {
            Circle().fill(a.farbe).frame(width: 10, height: 10).accessibilityHidden(true)
            Text(Einstellungen.botNamen[i]).font(.system(size: 15, weight: .semibold)).frame(width: 72, alignment: .leading)
            Picker("Era of \(Einstellungen.botNamen[i])", selection: Binding { i < l.e.bots.count ? l.e.bots[i].aera : nil } set: { if i < l.e.bots.count { l.e.bots[i].aera = $0 } }) {
                Text(i < l.e.bots.count && l.e.bots[i].aera == nil ? "Automatic (\(a.kurz))" : "Automatic").tag(Spiel?.none)
                ForEach(Spiel.nachJahr.filter { l.e.daten.spiele.contains($0) || $0 == a }) { Text($0.titel).tag(Spiel?.some($0)) }
            }.labelsHidden().controlSize(.large).frame(minWidth: 150, maxWidth: 320)
            Spacer(minLength: 0)
            staerke("Skill of \(Einstellungen.botNamen[i])", Binding { i < l.e.bots.count ? l.e.bots[i].skill : 3 } set: { if i < l.e.bots.count { l.e.bots[i].skill = $0 } })
        }
    }

    private var duell: Bool { l.e.bots.count == 1 && l.e.modus == .allein }
    private var breit: [GridItem] { [GridItem(.adaptive(minimum: 300), spacing: 32, alignment: .top)] }
    @ViewBuilder private var regeln: some View {
        let karten = [GridItem(.adaptive(minimum: 205), spacing: 8)]
        block("Weapons") {
            LazyVGrid(columns: karten, spacing: 8) {
                ForEach(Einstellungen.Waffen.allCases.filter { l.e.spielart != .exil && l.e.spielart != .flaggen || $0 != .raketen && $0 != .instagib }, id: \.self) { w in
                    wahlkarte(Einstellungen.Waffen.namen[w.rawValue], ["Five matching weapons, equally strong in every era. Where the map has a railgun, the eras that know one get a sixth.", "Every weapon of your era from the start, damage evened out. Right mouse button: secondary fire in all three Unreals, Elite Force II, both Bloods, Half-Life and Aliens versus Predator. Not balanced.", "Damage, fire rate, ammo and explosion radius of the original, with head shots. You find most weapons on the map. Right mouse button: secondary fire. Not balanced.", "Rockets only, no pickups.", "One rifle for everyone, one hit kills. No pickups."][w.rawValue], l.e.waffen == w) { l.e.waffen = w }
                }
            }
        } neben: { Button("Compare the eras") { geh(.aeren) }.buttonStyle(.link).foregroundStyle(.primary).underline() }
        block("Match") { LazyVGrid(columns: breit, alignment: .leading, spacing: 14) { partieregeln } }
        block("Speed, knockback and health") {
            let s = mischt ? nil : l.e.stil
            HStack(spacing: 8) {
                wahlkarte("Balanced", "All eras are about equally fast. Knockback, health and armour as in Quake III.", s == false) { mischt = false; l.e.setze(original: false) }
                wahlkarte("Like the originals", "Every era runs, pushes and heals as its game did, with the dodge of Unreal Tournament. Not balanced.", s == true) { mischt = false; l.e.setze(original: true) }
                wahlkarte("Your own mix", "You choose speed, knockback and health yourself.", s == nil) { mischt = true }
            }.fixedSize(horizontal: false, vertical: true)
            if s == nil { LazyVGrid(columns: breit, alignment: .leading, spacing: 14) { ausgleich } }
        }
    }
    @ViewBuilder private var ausgleich: some View {
            regel("Speed", l.e.echtesTempo ? "Every era moves as in the original." : "All eras are about equally fast.") {
                Picker("Speed", selection: $l.e.echtesTempo) { Text("Balanced").tag(false); Text("Original").tag(true) }.pickerStyle(.segmented)
            }
            regel("Knockback", l.e.echterRueckstoss ? "Every hit pushes as in the game of the shooter. Doom II and Duke Nukem 3D have no rocket jump." : "Every hit pushes as in Quake III.") {
                Picker("Knockback", selection: $l.e.echterRueckstoss) { Text("Balanced").tag(false); Text("Original").tag(true) }.pickerStyle(.segmented)
            }
            if l.e.waffen != .raketen, l.e.waffen != .instagib {   // dort haben alle dasselbe
                regel("Health and armour", l.e.echteHeilung ? "Healing, limits and armour of each original. Only Quake III starts with 125 health, all others with 100." : "Quake III rules for everyone. You start with 125 health.") {
                    Picker("Health and armour", selection: $l.e.echteHeilung) { Text("Balanced").tag(false); Text("Original").tag(true) }.pickerStyle(.segmented)
                }
            }
    }
    @ViewBuilder private var partieregeln: some View {
            if l.e.waffen == .raketen {
                regel("One on one", l.e.duell || l.e.spielart == .bleiben ? "Two play, the others watch and wait. The winner stays." : "Two play, the others watch and wait. The winner stays. Changes the game mode to Stay in Era.") { Toggle("One on one", isOn: $l.e.duell).toggleStyle(.switch) }
            }
            if l.e.waffen == .fair || l.e.waffen == .original {   // sonst gibt es nichts zu finden
                regel("Weapon stay", l.e.waffenBleiben ? "Weapons stay on the map. You can take each one once per life, ammo lies elsewhere." : "A weapon you take is gone for a few seconds.") { Toggle("Weapon stay", isOn: $l.e.waffenBleiben).toggleStyle(.switch) }
            }
            if l.e.spielart == .bleiben, !l.e.duell, l.e.bots.count < 2 {
                regel("Return match", "With exactly two players a second half follows with swapped eras. Both scores count, each half has the full limits.") { Toggle("Return match", isOn: $l.e.rueckspiel).toggleStyle(.switch) }
            }
            if l.e.waffen == .original {
                regel("Strict Doom", "No jumping, no looking up or down, every weapon aims up and down by itself. Only on the maps of Doom II, when everyone plays Doom II in Stay in Era.") { Toggle("Strict Doom", isOn: $l.e.strengesDoom).toggleStyle(.switch) }
            }
            if l.e.spielart == .multiverse {
                regel("Eras at a time", l.e.zonen == 0 ? "Two eras at a time, three in the largest arenas." : "Every place moves on to another era after about three minutes.") {
                    Picker("Eras at a time", selection: $l.e.zonen) { Text("Automatic").tag(0); ForEach(2...4, id: \.self) { Text("\($0)").tag($0) } }
                }
            }
            if l.e.spielart == .uebernahme {
                regel("Rounds", duell ? "Always 15 in a duel." : "The highest score at the end wins.") {
                    if duell { Text("15") } else { HStack { Text("\(l.e.runden)").monospacedDigit(); Stepper("Rounds", value: $l.e.runden, in: 1...15) } }
                }
            } else if l.e.spielart == .flaggen {
                regel("Capture limit", "The first team to get there wins.") {
                    Picker("Capture limit", selection: $l.e.eroberungen) { ForEach([3, 5, 8, 10], id: \.self) { Text("\($0) captures").tag($0) }; Text("No limit").tag(0) }
                }
            } else {
                regel("Frag limit", "Whoever gets there first wins.") {
                    Picker("Frag limit", selection: $l.e.fraggrenze) { ForEach([10, 20, 30, 50], id: \.self) { Text("\($0) frags").tag($0) }; Text("No limit").tag(0) }
                }
            }
            regel(l.e.spielart == .uebernahme ? "Time per round" : "Time limit", l.e.spielart == .uebernahme ? "Then the largest era wins." : l.e.spielart == .flaggen ? "Then the most captures win." : "Then the most frags win.") {
                Picker("Time", selection: $l.e.zeitlimit) { ForEach([5, 10, 15, 20], id: \.self) { Text("\($0) minutes").tag($0) }; Text("No limit").tag(0) }
            }
            if l.e.spielart == .uebernahme { regel("Allies", "Players in the same era cannot hurt each other.") { Toggle("Allies", isOn: $l.e.verbuendet).toggleStyle(.switch) } }
    }
    private func regel(_ titel: String, _ hilfe: String, @ViewBuilder _ feld: () -> some View) -> some View {
        VStack(spacing: 12) {
            Divider()
            HStack {
                VStack(alignment: .leading, spacing: 2) { Text(titel).font(.system(size: 14, weight: .semibold)); Text(hilfe).font(.system(size: 13)).foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true) }
                Spacer(minLength: 12); feld().labelsHidden().controlSize(.large).fixedSize()
            }
        }
    }

    private var fuss: some View {
        HStack(spacing: 14) {
            Button { geh(.allgemein) } label: { Label("Settings", systemImage: "gearshape") }.controlSize(.large).disabled(offen.map(Teil.einstellungen.contains) ?? false).help("Your name, display and game files")
            // Nur melden, was den Start verhindert oder verzögert
            if let (a, t) = l.fortschritt { ProgressView(value: a) { Text(t).font(.callout) }.frame(maxWidth: 340) }
            else if let m = l.meldung { warnung(m) }
            else if l.laeuft { Text("The game is running.").foregroundStyle(.secondary) }
            else if !l.geprueft { Text("Checking your games …").font(.callout).foregroundStyle(.secondary) }
            else if let s = Spiel.allCases.first(where: { l.fehler[$0] != nil }), !l.e.daten[s].isEmpty { warnung("The files of \(s.titel) were not found."); if offen != .spiele { Button("Show games") { geh(.spiele) } } }
            else if let m = l.e.hindernis(ohne: l.ohne) {
                let karte = Einstellungen.maps.first { $0.id == l.e.map }, spieleFehlen = fehlt(.q3) || l.e.daten.spiele.count < 2 || fehlt(l.e.aera)
                if !spieleFehlen, l.e.modus != .gast, let k = karte, fehlt(k.heimat) { hinweis("\(k.titel) needs \(k.heimat.titel)."); if offen != .arena { Button("Change arena") { geh(.arena) } } }
                else { hinweis(m); if spieleFehlen { if offen != .spiele { Button("Choose games") { geh(.spiele) } } } else if l.e.modus != .gast, l.e.bots.contains(where: { $0.aera.map(fehlt) ?? false }) { if offen != .bots { Button("Change bots") { geh(.bots) } } } }
            }
            else if l.start.importNoetig(l.e.daten) { Text("The next start converts the data once. This takes a few minutes.").font(.callout).foregroundStyle(.secondary) }
            Spacer()
            Button { l.spiele() } label: { Text(l.e.modus == .gast ? "Join" : "Play").font(.system(size: 17, weight: .bold)).foregroundStyle(l.bereit ? .black : .white.opacity(0.6)).frame(width: 150, height: 40).background(l.bereit ? AnyShapeStyle(l.e.aera.farbe) : AnyShapeStyle(.white.opacity(0.12)), in: .rect(cornerRadius: 9)) }
                .buttonStyle(.plain).keyboardShortcut(offen == nil ? .defaultAction : nil).disabled(!l.bereit)
        }.frame(minHeight: 40)
    }
    private func hinweis(_ t: String) -> some View { Label(t, systemImage: "info.circle").font(.callout).lineLimit(3) }
    private func warnung(_ t: String) -> some View { Label(t, systemImage: "exclamationmark.triangle.fill").font(.callout).lineLimit(3).textSelection(.enabled) }

    private var einstellungen: some View {
        HStack(alignment: .top, spacing: 0) {
            leiste { ForEach(Teil.einstellungen.filter { $0 != .hd || l.start.koffer == nil }, id: \.self) { t in nav([.allgemein: "General", .spiele: "Games", .hd: "HD packs"][t] ?? "About", nil, "", offen == t) { geh(t) } } }
            ScrollView {
                Group { switch offen { case .spiele: daten; case .hd: pakete; case .ueber: UeberView(); default: sicht } }.padding(.leading, 4).padding(.trailing, rand).padding(.vertical, 18).frame(maxWidth: .infinity, alignment: .leading)
            }.scrollBounceBehavior(.basedOnSize).id(offen)
        }
    }

    /// Gilt nur für das eigene Bild, deshalb auch beim Beitreten wählbar.
    private var sicht: some View {
        LazyVGrid(columns: [GridItem(.adaptive(minimum: 280), spacing: 32, alignment: .top)], alignment: .leading, spacing: 20) {
            VStack(alignment: .leading, spacing: 6) { Text("Your name").font(.headline); name }
            VStack(alignment: .leading, spacing: 6) { Text("Full screen").font(.headline); Toggle("Full screen", isOn: $l.e.vollbild).toggleStyle(.switch).labelsHidden().controlSize(.large) }.frame(maxWidth: .infinity, alignment: .leading)
            wahl("Crosshair", l.e.fadenkreuzDerAera ? "Each era shows its own. Doom had none and gets a thin red plus." : "The Quake III crosshair in every era.") {
                Picker("Crosshair", selection: $l.e.fadenkreuzDerAera) { Text("From the era").tag(true); Text("Standard").tag(false) }
            }
            wahl("Weapon hand", "Left and centre work where the originals had them: Quake II and Unreal. Centre hides the weapon in Quake II, as it did then.") {
                Picker("Weapon hand", selection: $l.e.hand) { Text("Left").tag(Einstellungen.Hand.links); Text("Centre").tag(Einstellungen.Hand.mitte); Text("Right").tag(Einstellungen.Hand.rechts); Text("Hidden").tag(Einstellungen.Hand.aus) }
            }
            wahl("Bobbing while running", l.e.wackeln ? "View and weapon sway as in each original." : "View and weapon stay still.") {
                Picker("Bobbing while running", selection: $l.e.wackeln) { Text("On").tag(true); Text("Off").tag(false) }
            }
            wahl("Switch weapon on pickup", l.e.waffenwechsel ? "A weapon you pick up is drawn at once." : "You keep your weapon until you change it. An empty one still changes by itself.") {
                Picker("Switch weapon on pickup", selection: $l.e.waffenwechsel) { Text("On").tag(true); Text("Off").tag(false) }
            }
            wahl("Music", l.e.musik ? "The music of the originals plays during the match." : "No music. All other sounds stay.") {
                Picker("Music", selection: $l.e.musik) { Text("On").tag(true); Text("Off").tag(false) }
            }
            wahl("Hit sound", l.e.trefferton ? "A short beep tells you that you hit someone." : "No beep when you hit someone, as in most of the originals.") {
                Picker("Hit sound", selection: $l.e.trefferton) { Text("On").tag(true); Text("Off").tag(false) }
            }
            if l.start.koffer == nil {
                VStack(alignment: .leading, spacing: 8) {
                    VStack(alignment: .leading, spacing: 6) { Text("Portable copy").font(.headline); Text("One app with everything inside, for example for a USB stick. It takes up to 7 GB and runs on any Mac with Apple silicon. It contains parts of your games, so keep it to yourself.").font(.callout).foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true) }
                    Button("Make portable …") {
                        let p = NSSavePanel(); p.allowedContentTypes = [.applicationBundle]; p.nameFieldStringValue = "Quadverse Portable.app"; p.message = "Where should the portable copy go?"; p.prompt = "Make portable"
                        if p.runModal() == .OK, let u = p.url { l.packe(nach: u) }
                    }.disabled(!l.bereit).help(l.bereit ? "" : "First set everything up so that you can press Play")
                }
            }
        }
    }
    private func wahl(_ titel: String, _ hilfe: String, @ViewBuilder _ feld: () -> some View) -> some View {
        VStack(alignment: .leading, spacing: 6) {
            Text(titel).font(.headline); feld().pickerStyle(.segmented).labelsHidden()
            Text(hilfe).font(.callout).foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
        }
    }

    private var daten: some View {
        VStack(alignment: .leading, spacing: 16) {
            if l.start.koffer != nil {
                Text("This is a portable copy. It plays the games it was made with. To change them, make a new copy with the installed app.").foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
                ForEach(Spiel.nachJahr.filter(l.e.daten.spiele.contains)) { Label(name($0), systemImage: "checkmark.circle.fill") }
            } else {
            Text("You need Quake III Arena or OpenArena, and at least one more. Each game adds an era with its own arenas. The files are only read, and the converted copy stays on this Mac.").foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
            LazyVGrid(columns: [GridItem(.adaptive(minimum: 290), spacing: 32)], spacing: 16) { ForEach(Spiel.nachJahr) { datei($0) } }
            }
        }
    }
    private func name(_ s: Spiel) -> String { s == .q3 && l.openArena ? OpenArena.titel : s.titel }
    /// Wo es ein Spiel umsonst gibt, solange keins gewählt ist
    @ViewBuilder private func gratis(_ s: Spiel) -> some View {
        if let g = s.gratis {
            Link("Get it free", destination: URL(string: g.url)!).underline().accessibilityLabel("Get \(s.titel) free, opens the browser")
            Text(g.mac.isEmpty ? "Install it, then choose \(g.windows)." : "Then choose “\(g.mac)” in Library, Application Support. Its OldUnreal app has to be in Applications.").foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
        } else if s == .q3 {
            Link("No Quake III? OpenArena is free", destination: URL(string: OpenArena.url)!).underline()
            Text("Unpack it, then choose its baseoa folder.").foregroundStyle(.secondary)
        }
    }
    private func datei(_ s: Spiel) -> some View {
        let f = l.fehler[s], ohne = s.freiwillig && l.e.daten[s].isEmpty   // freiwillig
        return HStack(spacing: 10) {
            Image(systemName: ohne ? "circle.dashed" : f != nil ? "exclamationmark.triangle.fill" : l.geprueft ? "checkmark.circle.fill" : "circle.dotted")
                .foregroundStyle(ohne ? Color.secondary : f != nil ? .orange : l.geprueft ? .green : .secondary)
                .accessibilityLabel(ohne ? "Optional" : f != nil ? "Problem" : l.geprueft ? "OK" : "Checking")
            VStack(alignment: .leading, spacing: 2) {
                Text(name(s))
                Text(ohne ? "Optional" : f ?? l.e.daten[s]).font(.system(size: 13)).foregroundStyle(f != nil ? .primary : .secondary).lineLimit(f != nil ? 3 : 1).truncationMode(.middle).help(l.e.daten[s])
                if l.e.daten[s].isEmpty { gratis(s).font(.system(size: 13)) }
            }
            Spacer()
            if s.freiwillig, !ohne { Button("Remove") { l.e.daten[s] = "" }.accessibilityLabel("Play without \(s.titel)") }
            Button("Choose …") { waehle(s) }.accessibilityLabel("\(s.titel): choose \(s.datei)")
        }
    }

    /// Eigene Bilder in höherer Auflösung für die drei Spiele mit den gröbsten
    private var pakete: some View {
        VStack(alignment: .leading, spacing: 16) {
            Text("Doom II, Duke Nukem 3D, Hexen II and Blood have the coarsest pictures. If you own an HD texture pack for one of them, choose its .zip, .pk3 or unpacked folder. Whatever is missing in the pack keeps its original picture. Only you see the change, so friends can join without it.").foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
            ForEach(Spiel.nachJahr.filter { $0.hd != nil }) { paket($0) }
            Text("The next start after a change converts the data again, which takes a few minutes. Skies and 3D models from packs are not used.").font(.callout).foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
        }
    }
    private func paket(_ s: Spiel) -> some View {
        let p = l.e.daten.hd[s.hd!], stand = l.hdStand[s] ?? "Checking …", f = stand.hasPrefix("!")
        return HStack(spacing: 10) {
            Image(systemName: p == nil ? "circle.dashed" : f ? "exclamationmark.triangle.fill" : "checkmark.circle.fill").foregroundStyle(p == nil ? Color.secondary : f ? .orange : .green).accessibilityLabel(p == nil ? "No pack" : f ? "Problem" : "OK")
            VStack(alignment: .leading, spacing: 2) {
                Text(s.titel)
                Text(p == nil ? (fehlt(s) ? "Add the game first" : ["doom": "Packs for GZDoom, with a hires folder", "duke": "Packs for EDuke32, with .def files", "hexen": "Packs with a textures folder", "blood": "Packs for NBlood or Raze, with .def files. Unpack a pack that contains further .zip files"][s.hd!]!) : f ? String(stand.dropFirst()) : l.start.hdTreffer(s, l.e.daten).map { "\(stand), \($0) in use" } ?? stand)
                    .font(.system(size: 13)).foregroundStyle(f && p != nil ? .primary : .secondary).lineLimit(3).fixedSize(horizontal: false, vertical: true).help(p ?? "")
            }
            Spacer()
            if p != nil { Button("Remove") { l.e.daten.hd[s.hd!] = nil }.accessibilityLabel("Remove the HD pack for \(s.titel)") }
            Button("Choose …") {
                let o = NSOpenPanel(); o.canChooseDirectories = true; o.canChooseFiles = true; o.message = "\(s.titel): choose an HD pack (.zip, .pk3 or its folder)"; o.prompt = "Choose"
                if o.runModal() == .OK, let u = o.url { l.e.daten.hd[s.hd!] = u.path }
            }.disabled(fehlt(s)).accessibilityLabel("Choose an HD pack for \(s.titel)")
        }
    }

    /// Wie ungleich sind die Ären? Zwei Größen mit eigenem Maßstab, stärkste Ära oben. Rechts die Waffen der angeklickten.
    @ViewBuilder private var aeren: some View {
        let w = Aerenwert.alle, a = w.first!, b = w.last!, tempo = CGFloat(w.map(\.tempo).max()!), schaden = CGFloat(w.map(\.schaden).max()!)
        let rechts: CGFloat = gross.width < 860 ? 250 : 310, spalte = max(90, (gross.width - 2 * rand - rechts - 24 - 16 - 122) / 2)
        HStack(alignment: .top, spacing: 24) {
            VStack(alignment: .leading, spacing: 1) {
                HStack(alignment: .bottom, spacing: 0) {
                    Text("Era").frame(width: 122, alignment: .leading)
                    ForEach([("Running speed", "units per second"), ("Weapons", "damage per second")], id: \.0) { t in VStack(alignment: .leading, spacing: 0) { Text(t.0); Text(t.1).font(.system(size: 12)).foregroundStyle(.secondary) }.frame(width: spalte, alignment: .leading) }
                }.font(.system(size: 14, weight: .semibold)).padding(.horizontal, 8).padding(.bottom, 5)
                ForEach(w, id: \.aera) { z in
                    Button { blick = z.aera } label: {
                        HStack(spacing: 0) {
                            HStack(spacing: 7) { Circle().fill(z.aera.farbe).frame(width: 10, height: 10); Text(z.aera.kurz).lineLimit(1) }.frame(width: 122, alignment: .leading)
                            balken(z.tempo, tempo, spalte, z.aera); balken(z.schaden, schaden, spalte, z.aera)
                        }.font(.system(size: 14)).padding(.horizontal, 8).frame(height: 31).background(.white.opacity(blick == z.aera ? 0.16 : 0), in: .rect(cornerRadius: 8)).contentShape(.rect)
                    }.buttonStyle(.plain).accessibilityLabel("\(z.aera.titel): speed \(z.tempo), damage per second \(z.schaden)").accessibilityAddTraits(blick == z.aera ? .isSelected : [])
                }
            }
            waffen(blick).frame(width: rechts)
        }
        VStack(alignment: .leading, spacing: 3) {
            Text("Most unfair match-up").foregroundStyle(.secondary)
            Text("\(a.aera.titel) against \(b.aera.titel)").font(.system(size: 18, weight: .bold))
            Text("\(a.aera.titel) runs \(mal(a.tempo, b.tempo)) times as fast and deals \(mal(a.schaden, b.schaden)) times the damage, if both play with original weapons and original speed.").fixedSize(horizontal: false, vertical: true)
        }.font(.system(size: 14)).padding(14).frame(maxWidth: .infinity, alignment: .leading).background(.white.opacity(0.06), in: .rect(cornerRadius: 10))
        VStack(alignment: .leading, spacing: 6) {
            Text("With your rules").font(.headline); Text(Aerenwert.regeln(l.e)).font(.system(size: 14)).fixedSize(horizontal: false, vertical: true)
            Text("Original values, strongest era first. Weapons: the middle one of all guns, if every shot hits. Aim, range, splash and head shots are not counted, nor is the sprint in Enemy Territory (352).").font(.system(size: 13)).foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
        }
    }
    private func mal(_ x: Int, _ y: Int) -> String { String(format: "%.1f", locale: Locale(identifier: "en_US"), Double(x) / Double(y)) }
    private func balken(_ v: Int, _ voll: CGFloat, _ spalte: CGFloat, _ s: Spiel) -> some View {
        HStack(spacing: 6) { UnevenRoundedRectangle(bottomTrailingRadius: 4, topTrailingRadius: 4).fill(s == blick ? s.farbe : .white.opacity(0.32)).frame(width: (spalte - 44) * CGFloat(v) / voll, height: 11); Text("\(v)").monospacedDigit() }.frame(width: spalte, alignment: .leading)
    }
    private func waffen(_ s: Spiel) -> some View {
        VStack(alignment: .leading, spacing: 0) {
            Color.clear.frame(height: 88).overlay { RaumBild(spiel: s, breite: 310, hoehe: 88) }.clipped()
            VStack(alignment: .leading, spacing: 10) {
                VStack(alignment: .leading, spacing: 2) { Text(s.titel).font(.system(size: 19, weight: .bold)).foregroundStyle(s.farbe); Text(s.gefuehl).foregroundStyle(.secondary) }
                Grid(alignment: .topLeading, horizontalSpacing: 12, verticalSpacing: 5) {
                    ForEach(Array(zip(Spiel.waffenArten, s.waffen)).filter { !$0.1.isEmpty }, id: \.0) { t in GridRow { Text(t.0).foregroundStyle(.secondary); Text(t.1).fontWeight(.semibold).fixedSize(horizontal: false, vertical: true) } }
                }
                VStack(alignment: .leading, spacing: 2) { Text("With the full arsenal also").foregroundStyle(.secondary); Text(s.waffen.last!).fixedSize(horizontal: false, vertical: true) }
                Button { l.e.aera = s } label: { Text(l.e.aera == s ? "This is your era" : fehlt(s) ? "Not set up" : "Play as \(s.kurz)").frame(maxWidth: .infinity) }.controlSize(.large).disabled(l.e.aera == s || fehlt(s))
            }.font(.system(size: 14)).padding(14).frame(maxWidth: .infinity, alignment: .leading)
        }.background(.white.opacity(0.06)).clipShape(.rect(cornerRadius: 12))
    }

    private func waehle(_ s: Spiel) {
        let p = NSOpenPanel()
        p.canChooseFiles = s.istDatei; p.canChooseDirectories = !p.canChooseFiles || s == .turok   // der Ordner des Remasters geht auch
        p.message = "\(s.titel): choose \(s.datei)"; p.prompt = "Choose"
        if !l.e.daten[s].isEmpty { p.directoryURL = URL(filePath: l.e.daten[s]).deletingLastPathComponent() }
        else if let g = s.gratis?.mac, !g.isEmpty, case let o = URL.applicationSupportDirectory.appending(path: g), FileManager.default.fileExists(atPath: o.path) { p.directoryURL = o }   // der Finder versteckt Library
        if p.runModal() == .OK, let u = p.url { l.e.daten[s] = u.path }
    }
}

/// Auswählbare Kachel: Rahmen in der Farbe der Ära, sichtbar auch ohne Farbe durch den Haken. voll: gefüllt statt gerahmt.
struct Kachel: ButtonStyle {
    let an: Bool, farbe: Color; var voll = false
    func makeBody(configuration c: Configuration) -> some View {
        c.label.foregroundStyle(voll && an ? .black : .primary).background(voll && an ? farbe : .white.opacity(an ? 0.12 : c.isPressed ? 0.1 : 0.05)).clipShape(.rect(cornerRadius: 10))
            .overlay { RoundedRectangle(cornerRadius: 10).strokeBorder(an ? farbe : .white.opacity(0.12), lineWidth: an ? 2 : 1) }
    }
}

let spielname = "Quadverse"
struct StarterApp: App {
    @State private var l = Lage()   // einmal hier: im body erzeugt, meldet jede Prüfung eine Änderung und baut die nächste Lage, ohne Ende
    var body: some Scene {
        Window(spielname, id: "starter") { StarterView(lage: l).task { _ = Updates.da.dienst } }.defaultSize(width: StarterView.breite, height: StarterView.hoehe + 28).windowResizability(.contentSize).windowStyle(.hiddenTitleBar)
            .commands { CommandGroup(after: .appInfo) { if let d = Updates.da.dienst { Button("Check for Updates …") { d.checkForUpdates(nil) } } } }
    }
}

/// Bild des Fensters ohne Bildschirmaufnahme (für Tests): `--bild <Ordner> <Ziel.png> [Seite oder -] [BreitexHöhe]`, Höhe mit Titelleiste
@MainActor func starterBild(_ start: Spielstart, _ ziel: URL, teil: StarterView.Teil?, gross: String?) throws {
    let m = gross?.split(separator: "x").compactMap { Double($0) } ?? [], g = m.count == 2 ? NSSize(width: m[0], height: m[1]) : NSSize(width: StarterView.breite, height: StarterView.hoehe + 28)
    let v = NSHostingView(rootView: StarterView(lage: Lage(start: start), offen: teil, gross: .init(width: g.width, height: g.height - 28)))
    let f = NSWindow(contentRect: .init(origin: .zero, size: g), styleMask: [.titled, .fullSizeContentView], backing: .buffered, defer: false)
    f.appearance = NSAppearance(named: .darkAqua); f.contentView = v; f.setContentSize(g); f.setFrameOrigin(.init(x: -5000, y: 0)); f.orderFront(nil); RunLoop.main.run(until: .now + 2); f.makeFirstResponder(nil); v.layoutSubtreeIfNeeded()
    let b = v.bitmapImageRepForCachingDisplay(in: v.bounds)!; v.cacheDisplay(in: v.bounds, to: b); try b.representation(using: .png, properties: [:])!.write(to: ziel)
}
#endif
