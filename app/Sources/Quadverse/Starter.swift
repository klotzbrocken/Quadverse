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

/// Reihenfolge von oben nach unten = Reihenfolge der Entscheidungen: Ära, Arena, Gegner, Regeln, Spielen.
struct StarterView: View {
    @State private var l: Lage
    @State private var zeigeDaten = false
    @State private var zeigeSicht = false
    @MainActor init(lage: Lage? = nil) { _l = State(initialValue: lage ?? Lage()) }

    var body: some View {
        VStack(spacing: 0) {
            kopf
            VStack(alignment: .leading, spacing: 22) {
                block("Your era") { HStack(spacing: 8) { ForEach(Spiel.allCases) { karte($0) } } }
                if l.e.modus == .gast { beitritt } else {
                HStack(alignment: .top, spacing: 28) {
                    block("Arena") { arenen }.frame(width: 330)
                    block("Players") { mitspieler }.overlay(alignment: .topTrailing) {
                        if l.e.bots.count > 1 {
                            Menu("Skill for all") { ForEach(1...5, id: \.self) { n in Button(Einstellungen.staerken[n - 1]) { for i in l.e.bots.indices { l.e.bots[i].skill = n } } } }.menuStyle(.borderlessButton).fixedSize()
                        }
                    }
                }
                block("Rules") { regeln }
                }
            }.padding(.horizontal, 28).padding(.vertical, 18)
            Spacer(minLength: 0)
            fuss.padding(.horizontal, 28).padding(.vertical, 14).background(.black.opacity(0.35))
        }
        .frame(width: 940, height: 706)   // dazu kommen 28 Punkte Titelleiste
        .background(Color(red: 0.085, green: 0.082, blue: 0.09))
        .tint(l.e.aera.farbe).preferredColorScheme(.dark)
        .disabled(l.fortschritt != nil || l.laeuft)
        .sheet(isPresented: $zeigeDaten) { daten }
        .sheet(isPresented: $zeigeSicht) { sicht }
        .task {   // macOS markiert beim Öffnen den Namen, der erste Tastendruck würde ihn löschen. Auch dann, wenn das Fenster im Hintergrund aufgeht.
            for _ in 0..<40 {
                if let w = NSApp.windows.first(where: { $0.firstResponder is NSText }) { w.makeFirstResponder(nil); break }
                try? await Task.sleep(for: .milliseconds(25))
            }
        }
        .onChange(of: l.geprueft) { if l.geprueft, !l.fehler.isEmpty { zeigeDaten = true } }   // ohne Spieldaten geht nichts, also gleich dorthin
        .onReceive(NotificationCenter.default.publisher(for: NSApplication.didBecomeActiveNotification)) { _ in if !l.fehler.isEmpty { l.pruefe() } }  // Laufwerk inzwischen angesteckt?
    }

    private func block(_ titel: String, @ViewBuilder _ inhalt: () -> some View) -> some View {
        VStack(alignment: .leading, spacing: 10) { Text(titel).font(.headline).accessibilityAddTraits(.isHeader); inhalt() }.frame(maxWidth: .infinity, alignment: .leading)
    }

    private var kopf: some View {
        ZStack(alignment: .bottomLeading) {
            HStack(alignment: .bottom) {
                VStack(alignment: .leading, spacing: 2) {
                    Text(spielname).font(.system(size: 46, weight: .black)).fontWidth(.compressed).accessibilityAddTraits(.isHeader)
                    Text(l.e.modus == .gast || l.e.spielart == .uebernahme ? "Whoever frags you drags you into their era." : l.e.spielart == .bleiben ? "One arena, and everyone stays in their own era." : "Slip into another era whenever you like.").font(.title3).foregroundStyle(.white.opacity(0.85))
                }.shadow(color: .black, radius: 6)
                Spacer()
                Picker("Match", selection: $l.e.modus) { Text("Play alone").tag(Einstellungen.Modus.allein); Text("Host").tag(Einstellungen.Modus.gastgeber); Text("Join").tag(Einstellungen.Modus.gast) }
                    .pickerStyle(.segmented).labelsHidden().controlSize(.large).fixedSize().padding(.trailing, 18)
                VStack(alignment: .leading, spacing: 4) {
                    Text("Your name").font(.callout)
                    TextField("Your name", text: $l.e.name).labelsHidden().textFieldStyle(.roundedBorder).controlSize(.large).frame(width: 200)
                }
            }.padding(.horizontal, 28).padding(.bottom, 18)
        }
        .frame(width: 940, height: 148, alignment: .bottom)
        .background(alignment: .bottom) {   // 28 Punkte höher als der Kopf, damit das Bild unter die Titelleiste reicht
            ZStack {
                RaumBild(spiel: l.e.aera, breite: 940, hoehe: 176).id(l.e.aera).transition(.opacity)
                LinearGradient(colors: [.black.opacity(0.75), .black.opacity(0.1), .black.opacity(0.55)], startPoint: .leading, endPoint: .trailing)
            }.frame(height: 176)
        }.animation(.easeOut(duration: 0.25), value: l.e.aera)
    }

    private func karte(_ s: Spiel) -> some View {
        let an = l.e.aera == s
        return Button { l.e.aera = s } label: {
            VStack(alignment: .leading, spacing: 0) {
                RaumBild(spiel: s, breite: 119, hoehe: 58)
                    .overlay(alignment: .topTrailing) { if an { Image(systemName: "checkmark.circle.fill").font(.title3).foregroundStyle(.black, s.farbe).padding(5) } }
                VStack(alignment: .leading, spacing: 2) {
                    Text(s == .ut4 ? "UT 2004" : s.titel).font(.system(size: 14, weight: .bold)).lineLimit(1).minimumScaleFactor(0.7)
                    Text(s.gefuehl).font(.caption).foregroundStyle(.secondary).lineLimit(2, reservesSpace: true).fixedSize(horizontal: false, vertical: true)
                }.padding(8)
            }.frame(width: 119)
        }.buttonStyle(Kachel(an: an, farbe: s.farbe)).accessibilityLabel("\(s.titel). \(s.gefuehl)").accessibilityAddTraits(an ? .isSelected : [])
    }

    private func arena(_ m: Einstellungen.Karte) -> some View {
        let an = l.e.map == m.id
        return Button { l.e.map = m.id } label: {
            HStack {
                VStack(alignment: .leading, spacing: 3) { Text(m.titel).font(.system(size: 15, weight: .semibold)); Text(m.info).font(.callout).foregroundStyle(.secondary) }
                Spacer(); if an { Image(systemName: "checkmark.circle.fill").foregroundStyle(l.e.aera.farbe) }
            }.padding(.horizontal, 14).frame(height: 50).contentShape(.rect)
        }.buttonStyle(Kachel(an: an, farbe: l.e.aera.farbe)).accessibilityAddTraits(an ? .isSelected : [])
    }
    /// Alle Maps, nach Spiel geordnet. Die gewählte steht beim Öffnen im Bild.
    private var arenen: some View {
        ScrollViewReader { r in
            ScrollView {
                LazyVStack(alignment: .leading, spacing: 6) {
                    ForEach(Spiel.allCases) { s in
                        Text("From \(s.titel)").font(.caption).foregroundStyle(.secondary).padding(.top, 4)
                        ForEach(Einstellungen.maps.filter { $0.heimat == s }) { arena($0).id($0.id) }
                    }
                }.padding(.trailing, 12)
            }.frame(height: 140).onAppear { r.scrollTo(l.e.map, anchor: .center) }
        }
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
            block("Address") {
                TextField("Address", text: $l.e.adresse, prompt: Text("192.168.1.20")).labelsHidden().textFieldStyle(.roundedBorder).controlSize(.large)
                Text("The host sees the address in their launcher. Arena, rules and bots come from the host.").font(.callout).foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
            }.frame(width: 300)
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
    /// Was der Gastgeber seinen Freunden sagt.
    @ViewBuilder private var einladung: some View {
        let heim = Netz.eigene.map { "\($0):\(Netz.port)" }
        VStack(alignment: .leading, spacing: 3) {
            if l.e.internet {
                switch l.aussen {
                case .wartet: Text("Asking the router to open the port …")
                case .offen(let a): adresse("Over the Internet:", a)
                case .nein: Text("The router did not open the port. Forward UDP \(String(Netz.port)) to this Mac by hand, or play on one network.")
                }
            }
            if let heim { adresse("On this network:", heim) } else { Text("This Mac is not connected to a network.") }
        }.font(.callout).foregroundStyle(.secondary)
    }
    private func adresse(_ wo: String, _ a: String) -> some View {
        HStack(spacing: 6) {
            Text(wo); Text(a).monospaced().foregroundStyle(.primary).textSelection(.enabled)
            Button { NSPasteboard.general.clearContents(); NSPasteboard.general.setString(a, forType: .string) } label: { Image(systemName: "doc.on.doc") }.buttonStyle(.borderless).help("Copy the address").accessibilityLabel("Copy address \(a)")
        }
    }

    private var mitspieler: some View {
        VStack(alignment: .leading, spacing: 10) {
            LazyVGrid(columns: Array(repeating: GridItem(.flexible(), spacing: 8), count: 4), spacing: 8) {
                platz("You", l.e.aera.titel, l.e.aera.farbe).accessibilityElement(children: .combine)
                ForEach(Array(zip(l.e.bots.indices, l.e.botAeren)), id: \.0) { i, a in bot(i, a) }
                if l.e.bots.count < Einstellungen.maxBots {
                    Button { l.e.bots.append(.init(skill: l.e.bots.last?.skill ?? 3)) } label: { Label("Bot", systemImage: "plus").frame(maxWidth: .infinity).frame(height: 58).contentShape(.rect) }
                        .buttonStyle(.plain).foregroundStyle(.secondary).overlay { RoundedRectangle(cornerRadius: 8).strokeBorder(.white.opacity(0.25), style: StrokeStyle(lineWidth: 1, dash: [5, 4])) }.accessibilityLabel("Add bot")
                }
            }
        }
    }
    private func platz(_ name: String, _ unten: String, _ farbe: Color) -> some View {
        HStack(spacing: 8) {
            RoundedRectangle(cornerRadius: 2).fill(farbe).frame(width: 4, height: 34)
            VStack(alignment: .leading, spacing: 1) { Text(name).font(.system(size: 14, weight: .semibold)); Text(unten).font(.caption).foregroundStyle(.secondary).lineLimit(1).minimumScaleFactor(0.8) }
            Spacer(minLength: 0)
        }.padding(.horizontal, 9).frame(maxWidth: .infinity).frame(height: 58).background(.white.opacity(0.07), in: .rect(cornerRadius: 8)).contentShape(.rect)
    }
    private func bot(_ i: Int, _ a: Spiel) -> some View {
        let b = l.e.bots[i], staerke = Einstellungen.staerken[b.skill - 1]
        return Menu {
            Picker("Era", selection: $l.e.bots[i].aera) { Text("Automatic").tag(Spiel?.none); ForEach(Spiel.allCases) { Text($0.titel).tag(Spiel?.some($0)) } }.pickerStyle(.inline)
            Picker("Skill", selection: $l.e.bots[i].skill) { ForEach(1...5, id: \.self) { Text(Einstellungen.staerken[$0 - 1]).tag($0) } }.pickerStyle(.inline)
            Divider(); Button("Remove", role: .destructive) { l.e.bots.remove(at: i) }
        } label: { platz(Einstellungen.botNamen[i], "\(a.kurz), \(staerke)", a.farbe) }
            .buttonStyle(.plain).menuIndicator(.hidden).help("Change era and skill")
            .accessibilityLabel("\(Einstellungen.botNamen[i]), \(a.titel)\(b.aera == nil ? ", automatic" : ""), \(staerke)")
    }

    private var duell: Bool { l.e.bots.count == 1 && l.e.modus == .allein }
    private var regeln: some View {
        VStack(alignment: .leading, spacing: 12) {
            HStack(spacing: 14) {
                Picker("Mode", selection: $l.e.spielart) { Text("Takeover").tag(Einstellungen.Spielart.uebernahme); Text("Stay in Era").tag(Einstellungen.Spielart.bleiben); Text("Slipstream").tag(Einstellungen.Spielart.slipstream) }.pickerStyle(.segmented).labelsHidden().fixedSize()
                Text(["The last era standing wins the round.", "Plain deathmatch: everyone keeps their era, the most frags win.", "Deathmatch where Q and E switch your era while you play."][l.e.spielart.rawValue]).font(.callout).foregroundStyle(.secondary)
            }
            HStack(alignment: .top, spacing: 22) {
                regel("Weapons", ["Five matching weapons", "Every weapon of your era, secondary fire in Unreal", "Rockets only, no pickups"][l.e.raketen ? 2 : l.e.arsenal ? 1 : 0]) {
                    Picker("Weapons", selection: $l.e.waffen) { Text("Fair five").tag(Einstellungen.Waffen.fair); Text("Full arsenal").tag(Einstellungen.Waffen.arsenal); Text("Rocket Arena").tag(Einstellungen.Waffen.raketen) }.labelsHidden().fixedSize()
                }
                regel("Speed", l.e.echtesTempo ? "Every era as in the original" : "All eras are about equally fast") {
                    Picker("Speed", selection: $l.e.echtesTempo) { Text("Balanced").tag(false); Text("Original").tag(true) }.labelsHidden().fixedSize()
                }
                if l.e.spielart != .uebernahme {
                    regel("Frag limit", "Whoever gets there first wins") {
                        Picker("Frag limit", selection: $l.e.fraggrenze) { ForEach([10, 20, 30, 50], id: \.self) { Text("\($0) frags").tag($0) }; Text("No limit").tag(0) }.labelsHidden().fixedSize()
                    }
                } else {
                    regel("Rounds", duell ? "Always 15 in a duel" : "Highest score at the end wins") {
                        if duell { Text("15").frame(height: 24) } else { Stepper(value: $l.e.runden, in: 1...15) { Text("\(l.e.runden)").monospacedDigit().frame(width: 22, alignment: .leading) } }
                    }
                }
                regel(l.e.spielart == .uebernahme ? "Time per round" : "Time limit", l.e.spielart == .uebernahme ? "Then the largest era wins" : "Then the most frags win") {
                    Picker("Time", selection: $l.e.zeitlimit) { ForEach([5, 10, 15, 20], id: \.self) { Text("\($0) minutes").tag($0) }; Text("No limit").tag(0) }.labelsHidden().fixedSize()
                }
                VStack(alignment: .leading, spacing: 8) { if l.e.spielart == .uebernahme { Toggle("Same era is allied", isOn: $l.e.verbuendet) }; Toggle("Full screen", isOn: $l.e.vollbild); if l.e.modus == .gastgeber { Toggle("Open to the Internet", isOn: $l.e.internet).help("Asks your router to pass the game port to this Mac. Anyone who knows the address can join.") } }.fixedSize()
            }
        }
    }
    private func regel(_ titel: String, _ hilfe: String, @ViewBuilder _ feld: () -> some View) -> some View {
        VStack(alignment: .leading, spacing: 5) {
            Text(titel).font(.callout.weight(.medium)); feld().frame(height: 24)
            Text(hilfe).font(.caption).foregroundStyle(.secondary).lineLimit(2, reservesSpace: true)
        }.frame(width: 160, alignment: .leading)
    }

    private var fuss: some View {
        HStack(spacing: 14) {
            Button { zeigeDaten = true } label: {
                if !l.geprueft { Label("Checking game data", systemImage: "circle.dotted") }
                else if l.fehler.isEmpty { Label("Game data ready", systemImage: "checkmark.circle") }
                else { Label(l.fehler.count == 1 ? "1 game missing" : "\(l.fehler.count) games missing", systemImage: "exclamationmark.triangle.fill") }
            }.help("View or change the folders of your games")
            Button { zeigeSicht = true } label: { Label("View options", systemImage: "scope") }.help("Weapon hand, bobbing and crosshair")
            if let (a, t) = l.fortschritt { ProgressView(value: a) { Text(t).font(.callout) }.frame(maxWidth: 340) }
            else if let m = l.meldung ?? l.e.hindernis { Label(m, systemImage: "exclamationmark.triangle.fill").font(.callout).lineLimit(3).textSelection(.enabled) }
            else if l.laeuft { Text("The game is running.").foregroundStyle(.secondary) }
            else if l.e.modus == .gastgeber { einladung }
            else if l.geprueft, l.fehler.isEmpty, l.start.importNoetig(l.e.daten) { Text("The next start converts the data once. This takes about a minute.").font(.callout).foregroundStyle(.secondary) }
            Spacer()
            Button { l.spiele() } label: { Text(l.e.modus == .gast ? "Join" : "Play").font(.system(size: 17, weight: .bold)).foregroundStyle(l.bereit ? .black : .white.opacity(0.6)).frame(width: 150, height: 40).background(l.bereit ? AnyShapeStyle(l.e.aera.farbe) : AnyShapeStyle(.white.opacity(0.12)), in: .rect(cornerRadius: 9)) }
                .buttonStyle(.plain).keyboardShortcut(.defaultAction).disabled(!l.bereit)
        }.frame(minHeight: 40)
    }

    /// Gilt nur für das eigene Bild, deshalb auch beim Beitreten wählbar.
    private var sicht: some View {
        VStack(alignment: .leading, spacing: 18) {
            Text("View options").font(.title2.bold())
            wahl("Weapon hand", "Left and centre work where the originals had them: Quake II and Unreal. Centre hides the weapon in Quake II, as it did then.") {
                Picker("Weapon hand", selection: $l.e.hand) { Text("Left").tag(Einstellungen.Hand.links); Text("Centre").tag(Einstellungen.Hand.mitte); Text("Right").tag(Einstellungen.Hand.rechts); Text("Hidden").tag(Einstellungen.Hand.aus) }
            }
            wahl("Crosshair", l.e.fadenkreuzDerAera ? "Each era shows its own. Doom had none." : "The Quake III crosshair in every era.") {
                Picker("Crosshair", selection: $l.e.fadenkreuzDerAera) { Text("From the era").tag(true); Text("Standard").tag(false) }
            }
            wahl("Bobbing while running", l.e.wackeln ? "View and weapon sway as in each original." : "View and weapon stay still.") {
                Picker("Bobbing while running", selection: $l.e.wackeln) { Text("On").tag(true); Text("Off").tag(false) }
            }
            HStack { Spacer(); Button("Done") { zeigeSicht = false }.keyboardShortcut(.defaultAction) }
        }.padding(24).frame(width: 480)
    }
    private func wahl(_ titel: String, _ hilfe: String, @ViewBuilder _ feld: () -> some View) -> some View {
        VStack(alignment: .leading, spacing: 6) {
            Text(titel).font(.headline); feld().pickerStyle(.segmented).labelsHidden()
            Text(hilfe).font(.callout).foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
        }
    }

    private var daten: some View {
        VStack(alignment: .leading, spacing: 16) {
            Text("Game data").font(.title2.bold())
            Text("Show Quadverse where your games are. You need Quake III Arena and at least one more. Each game adds an era with three arenas. The files are only read, and the converted copy stays on this Mac.").foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
            ForEach(Spiel.allCases) { datei($0) }
            HStack { Spacer(); Button("Done") { zeigeDaten = false }.keyboardShortcut(.defaultAction) }
        }.padding(24).frame(width: 560)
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

/// Bild des Fensters ohne Bildschirmaufnahme (für Tests): `--bild <Ordner> <Ziel.png>`
@MainActor func starterBild(_ ordner: URL, _ ziel: URL) throws {
    let v = NSHostingView(rootView: StarterView(lage: Lage(ordner: ordner))), f = NSWindow(contentRect: .init(x: 0, y: 0, width: 940, height: 706), styleMask: [.titled, .fullSizeContentView], backing: .buffered, defer: false)
    f.appearance = NSAppearance(named: .darkAqua); f.contentView = v; f.setContentSize(.init(width: 940, height: 734)); f.setFrameOrigin(.init(x: -5000, y: 0)); f.orderFront(nil); RunLoop.main.run(until: .now + 2); f.makeFirstResponder(nil); v.layoutSubtreeIfNeeded()
    let z = f.attachedSheet?.contentView ?? v, b = z.bitmapImageRepForCachingDisplay(in: z.bounds)!; z.cacheDisplay(in: z.bounds, to: b); try b.representation(using: .png, properties: [:])!.write(to: ziel)
}
#endif
