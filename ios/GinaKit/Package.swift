// swift-tools-version:5.9
import PackageDescription

// The app without its alarms: the console's own recipes and time formats
// (CKitchen, through symlinks to ../../console/kitchen), the timers, and the
// screens, which build on the Mac too, so they are tested without a phone.
let package = Package(
    name: "GinaKit",
    platforms: [.iOS("26.0"), .macOS(.v14)],
    products: [
        .library(name: "GinaKit", targets: ["GinaKit"]),
        .library(name: "GinaViews", targets: ["GinaViews"]),
    ],
    targets: [
        .target(name: "CKitchen", cxxSettings: [.headerSearchPath("headers")]),
        .target(name: "GinaKit", dependencies: ["CKitchen"]),
        .target(name: "GinaViews", dependencies: ["GinaKit"]),
        .testTarget(name: "GinaKitTests", dependencies: ["GinaKit"]),
    ],
    cxxLanguageStandard: .cxx17
)
