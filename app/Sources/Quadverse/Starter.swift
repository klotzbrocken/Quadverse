#if canImport(SwiftUI)
import SwiftUI

extension Spiel {
    var farbe: Color { [Color(red: 0.96, green: 0.42, blue: 0.34), Color(red: 0.86, green: 0.67, blue: 0.36), Color(red: 0.52, green: 0.80, blue: 0.42), Color(red: 0.46, green: 0.72, blue: 1), Color(red: 0.74, green: 0.58, blue: 1), Color(red: 1, green: 0.84, blue: 0.24), Color(red: 0.32, green: 0.84, blue: 0.82)][rawValue] }
    var kurz: String { ["Doom", "Quake 1", "Quake 2", "Quake III", "Unreal", "Duke 3D", "UT2004"][rawValue] }
    var gefuehl: String { ["Fast, with a long slide", "Steers in mid-air", "Direct and a bit heavier", "Precise and balanced", "Nimble, wild weapons", "High jumps, big boots", "Double jumps and dodges"][rawValue] }
    var datei: String { ["DOOM2.WAD", "id1 folder", "baseq2 folder", "baseq3 folder", "game folder with Maps and System", "DUKE3D.GRP", "game folder with Animations and Maps"][rawValue] }
}

@MainActor @Observable final class Lage {
    let start: Spielstart
    var e: Einstellungen { didSet { if e != oldValue { try? start.sichere(e); if e.daten != oldValue.daten { pruefe() }; if e.modus != oldValue.modus || e.internet != oldValue.internet { netz() } } } }
    var fehler: [Spiel: String] = [:]
    var geprueft = false
    var fortschritt: (Double, String)?
    var laeuft = false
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

    init(ordner: URL = Spielstart.standard) { start = Spielstart(ordner: ordner); e = start.lade(); if Einstellungen.sauber(e.name).isEmpty { e.name = Einstellungen().name }; pruefe(); netz() }

    func pruefe() {
        let d = e.daten; geprueft = false
        Task {
            let f = await Task.detached { d.spiele.reduce(into: [Spiel: String]()) { $0[$1] = Spieldaten.pruefe($1, d[$1]) } }.value
            if d == e.daten { fehler = f; geprueft = true }
        }
    }
    var bereit: Bool { geprueft && fehler.isEmpty && e.hindernis == nil && fortschritt == nil && !laeuft }

    func spiele() {
        let e = e, start = start; meldung = nil; fortschritt = (0, "Preparing")
        Task {
            do {
                if e.modus == .gast {   // erst fragen, dann laden: So kommt die Absage hier an und nicht als Text im Spiel
                    guard let p = await Task.detached(operation: { Netz.frage(e.adresse, frist: 3).first }).value else { throw ImportFehler(text: "No game answers at \(e.adresse). Is it running, and is the address right?") }
                    if let h = p.hindernis(e) { throw ImportFehler(text: h) }
                }
                let p = try await Task.detached { try start.bereite(e) { a, t in Task { @MainActor in if self.fortschritt != nil { self.fortschritt = (a, t) } } } }.value
                p.terminationHandler = { p in
                    let schlecht = p.terminationStatus != 0 || p.terminationReason == .uncaughtSignal || start.fehlerzeile != nil
                    Task { @MainActor in
                        self.laeuft = false; NSApp.unhide(nil); NSApp.activate()
                        if schlecht { self.meldung = start.fehlerzeile ?? "The game quit unexpectedly. Details: \(start.protokoll.path)" }
                    }
                }
                try p.run(); fortschritt = nil; laeuft = true; NSApp.hide(nil)
            } catch { fortschritt = nil; meldung = error.localizedDescription }
        }
    }
}

/// Sichtbar ist nur, was vor fast jedem Spiel neu entschieden wird: Ära, Modus, Spielen. Arena, Bots und Regeln stehen als Kachel mit der
/// jetzigen Wahl da und öffnen sich beim Klick. Was man einmal einstellt, liegt in den Einstellungen.
struct StarterView: View {
    enum Teil: String { case arena, bots, regeln, freunde, allgemein, spiele }
    static let breite = 940, hoehe = 592   // dazu kommen 28 Punkte Titelleiste
    @State private var l: Lage
    @State private var offen: Teil?
    @MainActor init(lage: Lage? = nil, offen: Teil? = nil) { _l = State(initialValue: lage ?? Lage()); _offen = State(initialValue: offen) }

    var body: some View {
        VStack(spacing: 0) {
            kopf
            VStack(alignment: .leading, spacing: 24) {
                block("Your era", l.e.aera.gefuehl) { HStack(spacing: 8) { ForEach(Spiel.allCases) { karte($0) } } }
                    .overlay(alignment: .topTrailing) {
                        Picker("Your character", selection: $l.e.figur) { ForEach(0..<2, id: \.self) { Text(Einstellungen.figuren[l.e.aera.rawValue][$0]).tag($0) } }.pickerStyle(.segmented).labelsHidden().fixedSize().help("Your character").offset(y: -4)
                    }
                if l.e.modus == .gast { beitritt } else {
                    block("Game mode", ["The last era standing wins the round.", "Everyone keeps their era. The most frags win.", "Press Q and E to change your era while you play. The most frags win.", "Players suddenly swap era and gear. The most frags win.", "Each part of the map belongs to an era. Walk in and you change. The most frags win."][l.e.spielart.rawValue]) {
                        Picker("Game mode", selection: $l.e.spielart) { Text("Takeover").tag(Einstellungen.Spielart.uebernahme); Text("Stay in Era").tag(Einstellungen.Spielart.bleiben); Text("Slipstream").tag(Einstellungen.Spielart.slipstream); Text("Absolute Chaos").tag(Einstellungen.Spielart.chaos); Text("Multiverse").tag(Einstellungen.Spielart.multiverse) }
                            .pickerStyle(.segmented).labelsHidden().controlSize(.large)
                    }
                    kacheln
                }
            }.padding(.horizontal, 28).padding(.vertical, 20)
            Spacer(minLength: 0)
            fuss.padding(.horizontal, 28).padding(.vertical, 14).background(.black.opacity(0.35))
        }
        .frame(width: CGFloat(Self.breite), height: CGFloat(Self.hoehe))
        .background(Color(red: 0.085, green: 0.082, blue: 0.09))
        .tint(l.e.aera.farbe).preferredColorScheme(.dark)
        .disabled(l.fortschritt != nil || l.laeuft)
        .sheet(isPresented: zeigt([.allgemein, .spiele])) { einstellungen }
        .task {   // macOS markiert beim Öffnen das erste Textfeld, der erste Tastendruck würde es löschen. Auch dann, wenn das Fenster im Hintergrund aufgeht.
            for _ in 0..<40 {
                if let w = NSApp.windows.first(where: { $0.firstResponder is NSText }) { w.makeFirstResponder(nil); break }
                try? await Task.sleep(for: .milliseconds(25))
            }
        }
        .onChange(of: l.geprueft) { if l.geprueft, !l.fehler.isEmpty { offen = .spiele } }   // ohne Spieldaten geht nichts, also gleich dorthin
        .onReceive(NotificationCenter.default.publisher(for: NSApplication.didBecomeActiveNotification)) { _ in if !l.fehler.isEmpty { l.pruefe() } }  // Laufwerk inzwischen angesteckt?
    }
    private func zeigt(_ t: [Teil]) -> Binding<Bool> { Binding { offen.map(t.contains) ?? false } set: { if !$0, offen.map(t.contains) ?? false { offen = nil } } }

    /// Inhalt einer Kachel oder der Einstellungen, auch einzeln für die Testbilder
    @ViewBuilder func inhalt(_ t: Teil) -> some View {
        switch t {
        case .arena: arenen
        case .bots: mitspieler
        case .regeln: regeln
        case .freunde: einladung
        case .allgemein, .spiele: einstellungen
        }
    }

    private func block(_ titel: String, _ hinweis: String = "", @ViewBuilder _ inhalt: () -> some View) -> some View {
        VStack(alignment: .leading, spacing: 10) {
            HStack(alignment: .firstTextBaseline, spacing: 10) { Text(titel).font(.headline).accessibilityAddTraits(.isHeader); Text(hinweis).font(.callout).foregroundStyle(.secondary) }
            inhalt()
        }.frame(maxWidth: .infinity, alignment: .leading)
    }

    private var kopf: some View {
        ZStack(alignment: .bottomLeading) {
            HStack(alignment: .bottom) {
                VStack(alignment: .leading, spacing: 2) {
                    Text(spielname).font(.system(size: 46, weight: .black)).fontWidth(.compressed).accessibilityAddTraits(.isHeader)
                    Text("One arena, a different era for everyone.").font(.title3).foregroundStyle(.white.opacity(0.85))
                }.shadow(color: .black, radius: 6)
                Spacer()
                Picker("Match", selection: $l.e.modus) { Text("Play alone").tag(Einstellungen.Modus.allein); Text("Host").tag(Einstellungen.Modus.gastgeber); Text("Join").tag(Einstellungen.Modus.gast) }
                    .pickerStyle(.segmented).labelsHidden().controlSize(.large).fixedSize()
            }.padding(.horizontal, 28).padding(.bottom, 18)
        }
        .frame(width: CGFloat(Self.breite), height: 148, alignment: .bottom)
        .background(alignment: .bottom) {   // 28 Punkte höher als der Kopf, damit das Bild unter die Titelleiste reicht
            ZStack {
                RaumBild(spiel: l.e.aera, breite: Self.breite, hoehe: 176).id(l.e.aera).transition(.opacity)
                LinearGradient(colors: [.black.opacity(0.75), .black.opacity(0.1), .black.opacity(0.55)], startPoint: .leading, endPoint: .trailing)
            }.frame(height: 176)
        }.animation(.easeOut(duration: 0.25), value: l.e.aera)
    }

    /// Ein Spiel, das noch nicht eingerichtet ist, führt gleich zu seinen Dateien statt zu einer Fehlermeldung.
    private func karte(_ s: Spiel) -> some View {
        let an = l.e.aera == s, da = !fehlt(s)
        return Button { if da { l.e.aera = s } else { offen = .spiele } } label: {
            VStack(alignment: .leading, spacing: 0) {
                RaumBild(spiel: s, breite: 119, hoehe: 76).opacity(da ? 1 : 0.3)
                    .overlay(alignment: .topTrailing) { if an { Image(systemName: "checkmark.circle.fill").font(.title3).foregroundStyle(.black, s.farbe).padding(5) } }
                    .overlay { if !da { Label("Add game", systemImage: "plus").font(.callout) } }
                Text(s == .ut4 ? "UT 2004" : s == .ut ? "UT 99" : s.titel).font(.system(size: 14, weight: .bold)).lineLimit(1).minimumScaleFactor(0.7).frame(height: 17).foregroundStyle(da ? .primary : .secondary).padding(.horizontal, 8).padding(.vertical, 9)
            }.frame(width: 119)
        }.buttonStyle(Kachel(an: an, farbe: s.farbe)).help(s.gefuehl).accessibilityLabel(da ? "\(s.titel). \(s.gefuehl)" : "Add \(s.titel)").accessibilityAddTraits(an ? .isSelected : [])
    }

    // MARK: Kacheln

    private var kacheln: some View {
        let m = Einstellungen.maps.first { $0.id == l.e.map }, n = l.e.bots.count, staerken = Set(l.e.bots.map(\.skill)), frei = Einstellungen.maxBots - n
        let zeit = l.e.zeitlimit == 0 ? "no time limit" : "\(l.e.zeitlimit) min\(l.e.spielart == .uebernahme ? " each" : "utes")", ende = l.e.spielart == .uebernahme ? "\(duell ? 15 : l.e.runden) rounds" : l.e.fraggrenze == 0 ? "no frag limit" : "\(l.e.fraggrenze) frags"
        return HStack(spacing: 10) {
            feld(.arena, "Arena", m?.titel ?? "", m.map { fehlt($0.heimat) ? "Needs \($0.heimat.titel)" : "\($0.heimat.kurz), \($0.info.split(separator: ", ", maxSplits: 1).last ?? "")" } ?? "")
            feld(.bots, "Bots", n == 0 ? "None" : n == 1 ? "1 bot" : "\(n) bots", l.e.modus == .gastgeber ? (frei == 1 ? "1 seat for friends" : "\(frei) seats for friends") : n == 0 ? "You are on your own" : staerken.count == 1 ? Einstellungen.staerken[staerken.first! - 1] : "Mixed skill")
            feld(.regeln, "Rules", l.e.raketen ? "Rocket Arena" : l.e.arsenal ? "Full arsenal" : "Fair five", "\(ende), \(zeit)")
            if l.e.modus == .gastgeber { feld(.freunde, "Invite friends", heim ?? "No network", l.e.internet ? "Open to the Internet" : "On this network") }
        }
    }
    private func fehlt(_ s: Spiel) -> Bool { !l.e.daten.spiele.contains(s) || l.e.daten[s].isEmpty }
    private func feld(_ t: Teil, _ titel: String, _ wert: String, _ detail: String) -> some View {
        Button { offen = t } label: {
            HStack(spacing: 8) {
                VStack(alignment: .leading, spacing: 3) {
                    Text(titel).font(.callout).foregroundStyle(.secondary)
                    Text(wert).font(.system(size: 16, weight: .semibold)).lineLimit(1).minimumScaleFactor(0.7).frame(height: 20)
                    HStack(spacing: 4) {
                        if t == .bots { ForEach(Array(l.e.botAeren.enumerated()), id: \.offset) { Circle().fill($1.farbe).frame(width: 7, height: 7) } }
                        Text(detail).font(.callout).foregroundStyle(.secondary).lineLimit(1).minimumScaleFactor(0.8).padding(.leading, t == .bots && !l.e.bots.isEmpty ? 3 : 0)
                    }.frame(height: 16)
                }
                Spacer(minLength: 0); Image(systemName: "chevron.down").font(.callout.weight(.semibold)).foregroundStyle(.secondary)
            }.padding(.horizontal, 14).frame(maxWidth: .infinity).frame(height: 84).contentShape(.rect)
        }.buttonStyle(Kachel(an: offen == t, farbe: l.e.aera.farbe)).accessibilityLabel("\(titel): \(wert), \(detail)").accessibilityHint("Opens the choices")
            .popover(isPresented: zeigt([t]), arrowEdge: .top) { inhalt(t) }
    }

    /// Je Spiel eine Zeile mit seinen vier Arenen: alles auf einen Blick, ohne Rollen. Ein Klick wählt und schließt.
    private var arenen: some View {
        Grid(alignment: .leading, horizontalSpacing: 6, verticalSpacing: 6) {
            ForEach(Spiel.allCases.filter { l.e.daten.spiele.contains($0) }) { s in
                GridRow {
                    Text(s.kurz).font(.callout).foregroundStyle(s.farbe).frame(width: 66, alignment: .leading)
                    ForEach(Einstellungen.maps.filter { $0.heimat == s }) { arena($0) }
                }
            }
        }.padding(16)
    }
    private func arena(_ m: Einstellungen.Karte) -> some View {
        let an = l.e.map == m.id
        return Button { l.e.map = m.id; offen = nil } label: {
            HStack(spacing: 6) {
                VStack(alignment: .leading, spacing: 2) {
                    Text(m.titel).font(.system(size: 13, weight: .semibold)).lineLimit(1).minimumScaleFactor(0.8)
                    Text(m.info.split(separator: ", ", maxSplits: 1).last.map(String.init) ?? "").font(.caption).foregroundStyle(.secondary).lineLimit(1)
                }
                Spacer(minLength: 0); if an { Image(systemName: "checkmark.circle.fill").foregroundStyle(l.e.aera.farbe) }
            }.padding(.horizontal, 10).frame(width: 206, height: 42).contentShape(.rect)
        }.buttonStyle(Kachel(an: an, farbe: l.e.aera.farbe)).help(m.info).accessibilityAddTraits(an ? .isSelected : [])
    }

    // MARK: Beitreten

    private var beitritt: some View {
        HStack(alignment: .top, spacing: 28) {
            block("Games on this network") {
                VStack(alignment: .leading, spacing: 8) {
                    if let p = l.partien, !p.isEmpty { ScrollView { VStack(spacing: 6) { ForEach(p) { partie($0) } } }.frame(maxHeight: 250) }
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
        let an = l.e.adresse == p.adresse, h = p.hindernis(l.e)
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
        }.padding(16).frame(width: 340, alignment: .leading)
    }
    private func adresse(_ wo: String, _ a: String) -> some View {
        HStack(spacing: 6) {
            Text(wo); Text(a).monospaced().foregroundStyle(.primary).textSelection(.enabled)
            Button { NSPasteboard.general.clearContents(); NSPasteboard.general.setString(a, forType: .string) } label: { Image(systemName: "doc.on.doc") }.buttonStyle(.borderless).help("Copy the address").accessibilityLabel("Copy address \(a)")
        }
    }

    private var mitspieler: some View {
        VStack(alignment: .leading, spacing: 12) {
            HStack(spacing: 24) {
                Stepper(value: Binding { l.e.bots.count } set: { n in while l.e.bots.count > n { l.e.bots.removeLast() }; while l.e.bots.count < n { l.e.bots.append(.init(skill: l.e.bots.last?.skill ?? 3)) } }, in: 0...Einstellungen.maxBots) { Text("Number of bots: \(l.e.bots.count)").monospacedDigit() }
                Spacer(minLength: 0)
                if l.e.bots.count > 1 { Menu("Skill for all") { ForEach(1...5, id: \.self) { n in Button(Einstellungen.staerken[n - 1]) { for i in l.e.bots.indices { l.e.bots[i].skill = n } } } }.fixedSize() }
            }
            if !l.e.bots.isEmpty { Divider() }
            ForEach(Array(zip(l.e.bots.indices, l.e.botAeren)), id: \.0) { i, a in bot(i, a) }
        }.padding(16).frame(width: 440)
    }
    private func bot(_ i: Int, _ a: Spiel) -> some View {
        HStack(spacing: 8) {
            Circle().fill(a.farbe).frame(width: 9, height: 9).accessibilityHidden(true)
            Text(Einstellungen.botNamen[i]).frame(width: 60, alignment: .leading)
            Picker("Era of \(Einstellungen.botNamen[i])", selection: Binding { i < l.e.bots.count ? l.e.bots[i].aera : nil } set: { if i < l.e.bots.count { l.e.bots[i].aera = $0 } }) {
                Text(i < l.e.bots.count && l.e.bots[i].aera == nil ? "Automatic (\(a.kurz))" : "Automatic").tag(Spiel?.none)
                ForEach(Spiel.allCases.filter { l.e.daten.spiele.contains($0) || $0 == a }) { Text($0.titel).tag(Spiel?.some($0)) }
            }.frame(width: 190)
            Picker("Skill of \(Einstellungen.botNamen[i])", selection: Binding { i < l.e.bots.count ? l.e.bots[i].skill : 3 } set: { if i < l.e.bots.count { l.e.bots[i].skill = $0 } }) { ForEach(1...5, id: \.self) { Text(Einstellungen.staerken[$0 - 1]).tag($0) } }.frame(width: 112)
        }.labelsHidden()
    }

    private var duell: Bool { l.e.bots.count == 1 && l.e.modus == .allein }
    private var regeln: some View {
        VStack(alignment: .leading, spacing: 14) {
            regel("Weapons", ["Five matching weapons, no era has better guns.", "Every weapon of your era, secondary fire in Unreal. Not balanced.", "Rockets only, no pickups."][l.e.raketen ? 2 : l.e.arsenal ? 1 : 0]) {
                Picker("Weapons", selection: $l.e.waffen) { Text("Fair five").tag(Einstellungen.Waffen.fair); Text("Full arsenal").tag(Einstellungen.Waffen.arsenal); Text("Rocket Arena").tag(Einstellungen.Waffen.raketen) }
            }
            regel("Speed", l.e.echtesTempo ? "Every era moves as in the original." : "All eras are about equally fast.") {
                Picker("Speed", selection: $l.e.echtesTempo) { Text("Balanced").tag(false); Text("Original").tag(true) }
            }
            if l.e.spielart == .uebernahme {
                regel("Rounds", duell ? "Always 15 in a duel." : "The highest score at the end wins.") {
                    if duell { Text("15") } else { HStack { Text("\(l.e.runden)").monospacedDigit(); Stepper("Rounds", value: $l.e.runden, in: 1...15) } }
                }
            } else {
                regel("Frag limit", "Whoever gets there first wins.") {
                    Picker("Frag limit", selection: $l.e.fraggrenze) { ForEach([10, 20, 30, 50], id: \.self) { Text("\($0) frags").tag($0) }; Text("No limit").tag(0) }
                }
            }
            regel(l.e.spielart == .uebernahme ? "Time per round" : "Time limit", l.e.spielart == .uebernahme ? "Then the largest era wins." : "Then the most frags win.") {
                Picker("Time", selection: $l.e.zeitlimit) { ForEach([5, 10, 15, 20], id: \.self) { Text("\($0) minutes").tag($0) }; Text("No limit").tag(0) }
            }
            if l.e.spielart == .uebernahme { regel("Allies", "Players in the same era cannot hurt each other.") { Toggle("Allies", isOn: $l.e.verbuendet).toggleStyle(.switch) } }
        }.padding(16).frame(width: 400)
    }
    private func regel(_ titel: String, _ hilfe: String, @ViewBuilder _ feld: () -> some View) -> some View {
        HStack(alignment: .top) {
            VStack(alignment: .leading, spacing: 2) { Text(titel); Text(hilfe).font(.caption).foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true) }
            Spacer(minLength: 12); feld().labelsHidden().fixedSize()
        }
    }

    private var fuss: some View {
        HStack(spacing: 14) {
            Button { offen = .allgemein } label: { Label("Settings", systemImage: "gearshape") }.controlSize(.large).help("Your name, display and game files")
            // Nur melden, was den Start verhindert oder verzögert
            if let (a, t) = l.fortschritt { ProgressView(value: a) { Text(t).font(.callout) }.frame(maxWidth: 340) }
            else if let m = l.meldung { warnung(m) }
            else if l.laeuft { Text("The game is running.").foregroundStyle(.secondary) }
            else if !l.geprueft { Text("Checking your games …").font(.callout).foregroundStyle(.secondary) }
            else if let s = Spiel.allCases.first(where: { l.fehler[$0] != nil }), !l.e.daten[s].isEmpty { warnung("The files of \(s.titel) were not found."); Button("Show games") { offen = .spiele } }
            else if let m = l.e.hindernis {
                let karte = Einstellungen.maps.first { $0.id == l.e.map }, spieleFehlen = fehlt(.q3) || l.e.daten.spiele.count < 2 || fehlt(l.e.aera)
                if !spieleFehlen, l.e.modus != .gast, let k = karte, fehlt(k.heimat) { hinweis("\(k.titel) needs \(k.heimat.titel)."); Button("Change arena") { offen = .arena } }
                else { hinweis(m); if spieleFehlen { Button("Choose games") { offen = .spiele } } else if l.e.modus != .gast, l.e.bots.contains(where: { $0.aera.map(fehlt) ?? false }) { Button("Change bots") { offen = .bots } } }
            }
            else if l.start.importNoetig(l.e.daten) { Text("The next start converts the data once. This takes about a minute.").font(.callout).foregroundStyle(.secondary) }
            Spacer()
            Button { l.spiele() } label: { Text(l.e.modus == .gast ? "Join" : "Play").font(.system(size: 17, weight: .bold)).foregroundStyle(l.bereit ? .black : .white.opacity(0.6)).frame(width: 150, height: 40).background(l.bereit ? AnyShapeStyle(l.e.aera.farbe) : AnyShapeStyle(.white.opacity(0.12)), in: .rect(cornerRadius: 9)) }
                .buttonStyle(.plain).keyboardShortcut(.defaultAction).disabled(!l.bereit)
        }.frame(minHeight: 40)
    }
    private func hinweis(_ t: String) -> some View { Label(t, systemImage: "info.circle").font(.callout).lineLimit(3) }
    private func warnung(_ t: String) -> some View { Label(t, systemImage: "exclamationmark.triangle.fill").font(.callout).lineLimit(3).textSelection(.enabled) }

    private var einstellungen: some View {
        VStack(alignment: .leading, spacing: 18) {
            Picker("Settings", selection: Binding { offen == .spiele ? Teil.spiele : .allgemein } set: { offen = $0 }) { Text("General").tag(Teil.allgemein); Text("Games").tag(Teil.spiele) }.pickerStyle(.segmented).labelsHidden().controlSize(.large)
            if offen == .spiele { daten } else { sicht }
            HStack { Spacer(); Button("Done") { offen = nil }.keyboardShortcut(.defaultAction) }
        }.padding(24).frame(width: 560)
    }

    /// Gilt nur für das eigene Bild, deshalb auch beim Beitreten wählbar.
    private var sicht: some View {
        VStack(alignment: .leading, spacing: 18) {
            HStack(alignment: .bottom) { VStack(alignment: .leading, spacing: 6) { Text("Your name").font(.headline); name.frame(width: 240) }; Spacer(); Toggle("Full screen", isOn: $l.e.vollbild) }
            wahl("Crosshair", l.e.fadenkreuzDerAera ? "Each era shows its own. Doom had none and gets the plus of its own font." : "The Quake III crosshair in every era.") {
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
            Text("You need Quake III Arena and at least one more. Each game adds an era with four arenas. The files are only read, and the converted copy stays on this Mac.").foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
            ForEach(Spiel.allCases) { datei($0) }
        }
    }
    private func datei(_ s: Spiel) -> some View {
        let f = l.fehler[s], ohne = s.freiwillig && l.e.daten[s].isEmpty   // freiwillig
        return HStack(spacing: 10) {
            Image(systemName: ohne ? "circle.dashed" : f != nil ? "exclamationmark.triangle.fill" : l.geprueft ? "checkmark.circle.fill" : "circle.dotted")
                .foregroundStyle(ohne ? Color.secondary : f != nil ? .orange : l.geprueft ? .green : .secondary)
                .accessibilityLabel(ohne ? "Optional" : f != nil ? "Problem" : l.geprueft ? "OK" : "Checking")
            VStack(alignment: .leading, spacing: 2) {
                Text(s.titel)
                Text(ohne ? "Optional" : f ?? l.e.daten[s]).font(.caption).foregroundStyle(f != nil ? .primary : .secondary).lineLimit(f != nil ? 3 : 1).truncationMode(.middle).help(l.e.daten[s])
            }
            Spacer()
            if s.freiwillig, !ohne { Button("Remove") { l.e.daten[s] = "" }.accessibilityLabel("Play without \(s.titel)") }
            Button("Choose …") { waehle(s) }.accessibilityLabel("\(s.titel): choose \(s.datei)")
        }
    }

    private func waehle(_ s: Spiel) {
        let p = NSOpenPanel()
        p.canChooseFiles = s == .doom || s == .duke; p.canChooseDirectories = !p.canChooseFiles
        p.message = "\(s.titel): choose \(s.datei)"; p.prompt = "Choose"
        if !l.e.daten[s].isEmpty { p.directoryURL = URL(filePath: l.e.daten[s]).deletingLastPathComponent() }
        if p.runModal() == .OK, let u = p.url { l.e.daten[s] = u.path }
    }
}

/// Auswählbare Kachel: Rahmen in der Farbe der Ära, sichtbar auch ohne Farbe durch den Haken.
struct Kachel: ButtonStyle {
    let an: Bool, farbe: Color
    func makeBody(configuration c: Configuration) -> some View {
        c.label.background(.white.opacity(an ? 0.12 : c.isPressed ? 0.1 : 0.05)).clipShape(.rect(cornerRadius: 10))
            .overlay { RoundedRectangle(cornerRadius: 10).strokeBorder(an ? farbe : .white.opacity(0.12), lineWidth: an ? 2 : 1) }
    }
}

let spielname = "Quadverse"
struct StarterApp: App {
    var body: some Scene {
        Window(spielname, id: "starter") { StarterView() }.windowResizability(.contentSize).windowStyle(.hiddenTitleBar)
    }
}

/// Bild des Fensters ohne Bildschirmaufnahme (für Tests): `--bild <Ordner> <Ziel.png> [Teil]`. Ein Teil ist der Inhalt einer Kachel.
@MainActor func starterBild(_ ordner: URL, _ ziel: URL, teil: StarterView.Teil?) throws {
    let s = StarterView(lage: Lage(ordner: ordner), offen: teil), v = teil.map { NSHostingView(rootView: AnyView(s.inhalt($0).preferredColorScheme(.dark).background(Color(white: 0.16)))) } ?? NSHostingView(rootView: AnyView(s))
    let g = teil == nil ? NSSize(width: StarterView.breite, height: StarterView.hoehe + 28) : v.fittingSize
    let f = NSWindow(contentRect: .init(origin: .zero, size: g), styleMask: teil == nil ? [.titled, .fullSizeContentView] : [.borderless], backing: .buffered, defer: false)
    f.appearance = NSAppearance(named: .darkAqua); f.contentView = v; f.setContentSize(g); f.setFrameOrigin(.init(x: -5000, y: 0)); f.orderFront(nil); RunLoop.main.run(until: .now + 2); f.makeFirstResponder(nil); v.layoutSubtreeIfNeeded()
    let z = f.attachedSheet?.contentView ?? v, b = z.bitmapImageRepForCachingDisplay(in: z.bounds)!; z.cacheDisplay(in: z.bounds, to: b); try b.representation(using: .png, properties: [:])!.write(to: ziel)
}
#endif
