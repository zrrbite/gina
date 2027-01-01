import AppKit
import SwiftUI
import Testing
import Wrist

@testable import WristViews

/// The watch's screens as pictures, to look at without a watch:
///
///     GINA_PICTURES=/tmp/watch ios/check.sh --filter drawTheWatch
///
/// Drawn on the Mac, so the watch's own title and clock are stand-ins, and a
/// long page is drawn whole where the watch would scroll it.
@MainActor @Test(.enabled(if: ProcessInfo.processInfo.environment["GINA_PICTURES"] != nil)) func drawTheWatch() throws {
    let folder = URL(filePath: ProcessInfo.processInfo.environment["GINA_PICTURES"]!)
    try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
    // The screens of a 40 mm and a 45 mm watch.
    for (size, name) in [(CGSize(width: 162, height: 197), "40"), (CGSize(width: 198, height: 242), "45")] {
        let shots = pages.map { page in
            VStack(spacing: 6) {
                Screen(title: page.title, size: size, scrolls: page.scrolls, page: page.view)
                Text(page.name).font(.system(size: 10)).foregroundStyle(.white)
            }
        }
        let sheet = Grid(alignment: .top, horizontalSpacing: 16, verticalSpacing: 16) {
            ForEach(0..<(shots.count + 4) / 5, id: \.self) { row in
                GridRow { ForEach(row * 5..<min(row * 5 + 5, shots.count), id: \.self) { shots[$0] } }
            }
        }
        .padding(16)
        .background(Color(white: 0.25))
        let renderer = ImageRenderer(content: sheet.environment(\.colorScheme, .dark))
        renderer.scale = 3
        let image = try #require(renderer.cgImage)
        let png = try #require(NSBitmapImageRep(cgImage: image).representation(using: .png, properties: [:]))
        try png.write(to: folder.appending(path: "watch-\(name).png"))
    }
}

private struct Screen: View {
    let title: String
    let size: CGSize
    let scrolls: Bool
    let page: AnyView

    var body: some View {
        VStack(alignment: .leading, spacing: 6) {
            HStack {
                Text(title).font(.system(size: 15, weight: .semibold, design: .rounded)).foregroundStyle(WristLook.coffee)
                Spacer()
                Text("10:09").font(.system(size: 14, weight: .medium, design: .rounded))
            }
            .padding(.horizontal, 10)
            .frame(height: 24)
            if scrolls {
                page.fixedSize(horizontal: false, vertical: true).frame(minHeight: size.height - 42, alignment: .top)
            } else {
                page.frame(height: size.height - 42)
            }
        }
        .padding(.horizontal, 6)
        .padding(.vertical, 6)
        .frame(width: size.width)
        .foregroundStyle(.white)
        .background(.black, in: RoundedRectangle(cornerRadius: 30))
    }
}

private struct Page {
    let name: String
    let title: String
    let scrolls: Bool
    let view: AnyView

    init(_ name: String, _ title: String, scrolls: Bool = false, @ViewBuilder _ view: () -> some View) {
        self.name = name
        self.title = title
        self.scrolls = scrolls
        self.view = AnyView(view())
    }
}

private let now = Date(timeIntervalSince1970: 1_798_200_000)

private func timer(_ title: String, _ minutes: Double, left: Double, rings: Bool? = true) -> WristTimer {
    let ends = now.addingTimeInterval(left)
    return WristTimer(id: UUID(), title: title, startedAt: ends.addingTimeInterval(-minutes * 60), endsAt: ends, rings: rings)
}

private let oven = WristKitchenTimer(title: "OVEN", startedAt: now.addingTimeInterval(-300),
                                     endsAt: now.addingTimeInterval(1500), isMuted: false)
private let recents = [WristRecent(title: "EGGS", minutes: 7), WristRecent(title: "TIMER", minutes: 25),
                       WristRecent(title: "PIZZA STONE", minutes: 45)]

private func bake(_ folds: Int) -> WristBake {
    WristBake(steps: [.init(id: 0, name: "PREFERMENT", minutes: 20), .init(id: 1, name: "FIRST STRETCH", minutes: 30),
                      .init(id: 2, name: "COIL FOLD", minutes: 60), .init(id: 3, name: "COLD RETARD", minutes: 0)],
              folds: folds, isUnderWay: folds > 0)
}

private func brew(_ phase: WristBrew.Phase, _ zone: WristBrew.Zone, _ grams: Double, of target: Double = 250,
                  at elapsed: Double, poured: Double? = nil) -> WristBrew {
    WristBrew(phase: phase, zone: zone, grams: grams, targetG: target, doseMinG: 15, doseMaxG: 16, elapsedS: elapsed,
              readAt: now, pouredS: poured, pourWindow: 105...120, doseG: 15.4, battery: 80)
}

@MainActor private var pages: [Page] {
    let pour = brew(.brewing, .under, 106.4, at: 57)
    var recipe = brew(.brewing, .under, 142, at: 62)
    recipe.profile = "Pour-over"
    (recipe.step, recipe.steps) = (1, 5)
    (recipe.now, recipe.then) = ("Pour to 150 g by 1:15", "Wait until 1:30")
    var long = recipe
    long.now = "Close the valve and pour to 200 g by 1:45"
    let busy = WristState(timers: [timer("EGGS", 7, left: 0), timer("BREAD", 45, left: 1512)], recents: recents,
                          kitchen: [oven], bake: bake(2))
    let baking = WristState(timers: [timer("COIL FOLD 2", 60, left: 2114)], bake: bake(2))
    return [
        Page("Home, nothing on", "Gina", scrolls: true) { HomePage(state: WristState(recents: recents), brew: nil, trouble: nil, now: now) },
        Page("Home, a brew and timers", "Gina", scrolls: true) { HomePage(state: busy, brew: pour, trouble: nil, now: now) },
        Page("A timer", "") { TimerPage(timer: busy.timers[1], now: now) },
        Page("Silent in the kitchen", "") { TimerPage(timer: timer("BREAD", 45, left: 1512, rings: false), now: now) },
        Page("One of the kitchen's", "") { TimerPage(kitchen: oven, now: now) },
        Page("A new timer", "") { NewTimerPage(minutes: .constant(25), name: .constant("")) },
        Page("A long one, named", "") { NewTimerPage(minutes: .constant(105), name: .constant("Brisket")) },
        Page("Bread", "Bread", scrolls: true) { BakePage(state: baking, now: now) },
        Page("Coffee: weighing", "Coffee") { BrewPage(brew: brew(.coffee, .under, 12.3, at: 0), now: now) },
        Page("Coffee: ready", "Coffee") { BrewPage(brew: brew(.ready, .under, 0, at: 0), now: now) },
        Page("Coffee: pouring", "Coffee") { BrewPage(brew: pour, now: now) },
        Page("Coffee: a recipe", "Coffee") { BrewPage(brew: recipe, now: now) },
        Page("Coffee: a long step", "Coffee") { BrewPage(brew: long, now: now) },
        Page("Coffee: below the rings", "Coffee", scrolls: true) { BrewDetails(brew: recipe) },
        Page("Coffee: on target", "Coffee") { BrewPage(brew: brew(.brewing, .on, 250.6, at: 114, poured: 112), now: now) },
        Page("Coffee: too much, too late", "Coffee") { BrewPage(brew: brew(.brewing, .over, 262, at: 131), now: now) },
        Page("Coffee: done", "Coffee") { BrewPage(brew: brew(.done, .on, 250.6, at: 202, poured: 112), now: now) },
        Page("Coffee: none", "Coffee") { NoBrewPage(note: nil) },
        Page("Something wrong", "Gina", scrolls: true) {
            HomePage(state: WristState(recents: recents), brew: nil,
                     trouble: "No answer from the phone. Check the phone before trying again.", now: now)
        },
    ]
}
