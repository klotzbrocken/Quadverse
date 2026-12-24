// swift-tools-version:5.9
import PackageDescription
let package = Package(name: "Quadverse", platforms: [.macOS(.v14)], targets: [
    .executableTarget(name: "Quadverse", resources: [.copy("Resources/q3dm1.txt"), .copy("Resources/q2dm1.txt")]),
])
