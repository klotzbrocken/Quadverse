#if canImport(SwiftUI)
import Sparkle
import SwiftUI

/// Neue Versionen über Sparkle. Der Feed hängt als appcast.xml am neuesten Release auf GitHub (release.sh). Ob von selbst gesucht wird, fragt Sparkle beim zweiten Start.
@MainActor final class Updates: NSObject, SPUUpdaterDelegate {
    static let da = Updates()
    var spielLaeuft = false   // dann nicht suchen: Das Fenster käme mitten in der Partie nach vorn
    /// nil in der portablen Kopie, die Sparkle nicht enthält, und beim Start ohne App
    private(set) lazy var dienst: SPUStandardUpdaterController? = Bundle.main.object(forInfoDictionaryKey: "SUFeedURL") == nil || Spielstart.standard.koffer != nil ? nil
        : SPUStandardUpdaterController(startingUpdater: true, updaterDelegate: self, userDriverDelegate: nil)

    nonisolated func updater(_ updater: SPUUpdater, mayPerform updateCheck: SPUUpdateCheck) throws {
        if MainActor.assumeIsolated({ spielLaeuft }) { throw ImportFehler(text: "Finish your game first, then look for updates.") }
    }
}

struct UeberView: View {
    static let version = Bundle.main.object(forInfoDictionaryKey: "CFBundleShortVersionString") as? String
    @State private var selbst = Updates.da.dienst?.updater.automaticallyChecksForUpdates ?? false

    var body: some View {
        VStack(alignment: .leading, spacing: 18) {
            HStack(spacing: 14) {
                Image(nsImage: NSApp.applicationIconImage).resizable().frame(width: 64, height: 64).accessibilityHidden(true)
                VStack(alignment: .leading, spacing: 2) {
                    Text("Quadverse").font(.title2.bold()); if let v = Self.version { Text("Version \(v)").foregroundStyle(.secondary).textSelection(.enabled) }
                    Text("One arena, a different era for everyone.")
                }
            }
            Text("Free and open source, made by Maik Klotz. Quadverse contains no original game data. It needs your own Quake III Arena or the free OpenArena, and at least one more game. All games and their names belong to their owners.").foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
            HStack(spacing: 10) {
                Link("quadverse.org", destination: URL(string: "https://quadverse.org")!)
                Link("GitHub", destination: URL(string: "https://github.com/klotzbrocken/Quadverse")!)
                Link("Buy me a coffee", destination: URL(string: "https://ko-fi.com/N4N11K1NC")!)
            }.buttonStyle(.bordered).controlSize(.large)
            if let d = Updates.da.dienst {
                Divider()
                HStack(alignment: .top, spacing: 16) {
                    VStack(alignment: .leading, spacing: 6) {
                        Text("Updates").font(.headline)
                        Toggle("Look for new versions automatically", isOn: $selbst).onChange(of: selbst) { d.updater.automaticallyChecksForUpdates = selbst }
                        Text("Quadverse asks GitHub once a day and never installs anything without asking you.").font(.callout).foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
                    }
                    Spacer(minLength: 0)
                    Button("Check now") { d.checkForUpdates(nil) }
                }
            }
        }
    }
}
#endif
