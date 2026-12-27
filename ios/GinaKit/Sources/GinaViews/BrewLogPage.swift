import GinaKit
import SwiftUI
import Wrist

/// The brews, the phone's and the kitchen display's, newest first.
struct BrewLogPage: View {
    @ObservedObject var log: BrewLog
    let feel: PourFeel
    @State private var showsFeel = false
    @State private var asked: Brew? // to be removed, if they are sure
    @Environment(\.dismiss) private var dismiss

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 12) {
                HStack {
                    Text("BREWS").font(.title.weight(.bold)).foregroundStyle(.white)
                    Spacer()
                    if !log.brews.isEmpty {
                        ShareLink(item: log.csv, preview: SharePreview("brews.csv")) {
                            Image(systemName: "square.and.arrow.up").frame(width: 44, height: 44)
                        }
                        .accessibilityLabel("Share the log")
                    }
                    Button("Close") { dismiss() }.frame(minHeight: 44)
                }
                .foregroundStyle(Look.coffee)
                .buttonStyle(.plain)

                if let trouble = log.trouble { Text(trouble).foregroundStyle(Look.done) }
                if log.brews.isEmpty {
                    Text("None yet. A brew is kept here when it is done.").foregroundStyle(Look.dim)
                } else {
                    HStack {
                        number("brews", log.count.brews)
                        number("on time", log.count.onTime)
                        number("in a row", log.count.streak)
                        number("best run", log.count.bestStreak)
                    }
                    .padding(.vertical, 12)
                    .background(Look.card, in: RoundedRectangle(cornerRadius: 18))
                }
                WideButton(title: "WHAT YOU FEEL", detail: "while pouring") { showsFeel = true }
                LazyVStack(spacing: 12) { ForEach(log.brews) { row($0) } }
            }
            .padding()
        }
        .background(Look.paper)
        .sheet(isPresented: $showsFeel) { FeelPage(feel: feel) }
        .confirmationDialog("Remove this brew from the log?", isPresented: isAsking,
                            titleVisibility: .visible, presenting: asked) { brew in
            Button("Remove", role: .destructive) {
                log.remove(brew)
                asked = nil
            }
            Button("Keep it", role: .cancel) { asked = nil }
        }
    }

    private var isAsking: Binding<Bool> { Binding { asked != nil } set: { if !$0 { asked = nil } } }

    private func number(_ name: String, _ value: Int) -> some View {
        VStack(spacing: 2) {
            Text("\(value)").font(.system(size: 30, weight: .bold, design: .rounded)).foregroundStyle(.white)
            Text(name).font(.caption).foregroundStyle(Look.dim)
        }
        .frame(maxWidth: .infinity)
    }

    private func row(_ brew: Brew) -> some View {
        HStack {
            VStack(alignment: .leading, spacing: 3) {
                Text(brew.profile.isEmpty ? "Free brew" : brew.profile).font(.headline).foregroundStyle(.white)
                Text(amounts(brew)).font(.subheadline.monospacedDigit()).foregroundStyle(.white)
                Text(times(brew)).font(.footnote.monospacedDigit())
                    .foregroundStyle(brew.onTime == true ? Look.on : Look.dim)
            }
            Spacer()
            if brew.isKitchens {
                Text("kitchen").font(.caption).foregroundStyle(Look.dim)
            } else {
                Button { asked = brew } label: {
                    Image(systemName: "xmark").frame(width: 44, height: 44).foregroundStyle(Look.dim)
                }
                .buttonStyle(.plain)
                .accessibilityLabel("Remove the brew of \(brew.when)")
            }
        }
        .padding()
        .background(Look.card, in: RoundedRectangle(cornerRadius: 14))
    }

    private func amounts(_ b: Brew) -> String {
        let water = String(format: "%.0f g water", b.waterG)
        return b.doseG.map { String(format: "%.1f g coffee, ", $0) + water } ?? water
    }

    private func times(_ b: Brew) -> String {
        [b.when, b.pouredS.map { "poured in \(brewClock($0))" + (b.onTime == true ? ", on time" : "") },
         b.seconds.map { "done in \(brewClock($0))" }]
            .compactMap { $0 }.joined(separator: " · ")
    }
}
