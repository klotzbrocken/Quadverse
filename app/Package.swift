// swift-tools-version:5.9
import PackageDescription
let package = Package(name: "Quadverse", platforms: [.macOS(.v14)], dependencies: [.package(url: "https://github.com/sparkle-project/Sparkle", exact: "2.9.4")], targets: [
    .executableTarget(name: "Quadverse", dependencies: [.product(name: "Sparkle", package: "Sparkle", condition: .when(platforms: [.macOS]))], resources: [.process("Resources")],
                      linkerSettings: [.unsafeFlags(["-Xlinker", "-weak_framework", "-Xlinker", "Sparkle", "-Xlinker", "-rpath", "-Xlinker", "@executable_path/../Frameworks"], .when(platforms: [.macOS]))]),   // schwach gebunden: Die portable Kopie läuft ohne Sparkle
])
