// swift-tools-version:5.9
import PackageDescription

// The app without its alarms: the console's own recipes and time formats
// (CKitchen, through symlinks to ../../console/kitchen) and its brewing (CBrew,
// to ../../console/core), the timers, the link to the Gina,
// and the screens, which build on the Mac too, so they are tested without a
// phone. Wrist is what the phone and the watch say to each other, WristViews
// the watch's screens. ProofingKit is the proofing box's page, the same files as
// in the Proofing app's own repo (docs/iphone.md): change them there first.
let package = Package(
    name: "GinaKit",
    platforms: [.iOS("26.0"), .macOS(.v14), .watchOS("11.0")],
    products: [
        .library(name: "GinaKit", targets: ["GinaKit"]),
        .library(name: "GinaViews", targets: ["GinaViews"]),
        .library(name: "ProofingKit", targets: ["ProofingKit"]),
        .library(name: "Wrist", targets: ["Wrist"]),
        .library(name: "WristViews", targets: ["WristViews"]),
    ],
    targets: [
        .target(name: "CKitchen", cxxSettings: [.headerSearchPath("headers")]),
        .target(name: "CBrew", cxxSettings: [.headerSearchPath("headers")]),
        .target(name: "GinaKit", dependencies: ["CKitchen", "CBrew", "Wrist"]),
        .target(name: "Wrist"),
        .target(name: "ProofingKit"),
        .target(name: "WristViews", dependencies: ["Wrist"]),
        .target(name: "GinaViews", dependencies: ["GinaKit", "ProofingKit", "Wrist"]),
        .testTarget(name: "GinaKitTests", dependencies: ["GinaKit", "GinaViews", "ProofingKit", "Wrist", "WristViews"]),
        .testTarget(name: "ProofingKitTests", dependencies: ["ProofingKit"]),
    ],
    cxxLanguageStandard: .cxx17
)
