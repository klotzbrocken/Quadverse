// swift-tools-version:5.9
import PackageDescription
let package = Package(name: "Quadverse", platforms: [.macOS(.v14)], targets: [
    .executableTarget(name: "Quadverse", resources: [.copy("Resources/map01.txt"), .copy("Resources/map07.txt"), .copy("Resources/dm3.txt"), .copy("Resources/dm6.txt"), .copy("Resources/q2dm1.txt"), .copy("Resources/q2dm8.txt"), .copy("Resources/q3dm1.txt"), .copy("Resources/q3dm6.txt"), .copy("Resources/q3dm17.txt"), .copy("Resources/dm-deck16.txt"), .copy("Resources/dm-morpheus.txt")]),
])
