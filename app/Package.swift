// swift-tools-version:5.9
import PackageDescription
let package = Package(name: "Quadverse", platforms: [.macOS(.v14)], targets: [
    .executableTarget(name: "Quadverse", resources: [.process("Resources")]),
])
