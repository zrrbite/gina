import SwiftUI

/// A scored loaf, for SOURDOUGH's tab: the system's symbols have no bread. A
/// template, so the tab bar colours it as it does the others.
enum Loaf {
    static let size = CGSize(width: 28, height: 28)

    /// Of the picture's 28 points, like the others in the bar.
    @MainActor static let image: Image = {
        #if canImport(UIKit)
        let picture = UIGraphicsImageRenderer(size: size).image { draw($0.cgContext) }
        return Image(uiImage: picture.withRenderingMode(.alwaysTemplate))
        #else
        let picture = NSImage(size: size, flipped: true) { _ in
            NSGraphicsContext.current.map { draw($0.cgContext) }
            return true
        }
        picture.isTemplate = true
        return Image(nsImage: picture)
        #endif
    }()

    private static func draw(_ canvas: CGContext) {
        func at(_ x: Double, _ y: Double) -> CGPoint { CGPoint(x: x, y: y) }
        let loaf = CGMutablePath()
        loaf.move(to: at(2.5, 17.6))
        loaf.addCurve(to: at(14, 6), control1: at(2.5, 10.6), control2: at(7.6, 6))
        loaf.addCurve(to: at(25.5, 17.6), control1: at(20.4, 6), control2: at(25.5, 10.6))
        loaf.addCurve(to: at(21.5, 21.6), control1: at(25.5, 20.2), control2: at(24, 21.6))
        loaf.addLine(to: at(6.5, 21.6))
        loaf.addCurve(to: at(2.5, 17.6), control1: at(4, 21.6), control2: at(2.5, 20.2))
        loaf.closeSubpath()
        canvas.addPath(loaf)
        canvas.setFillColor(CGColor(gray: 0, alpha: 1))
        canvas.fillPath()
        // The cuts go through it.
        let cuts = CGMutablePath()
        for (from, bend, to) in [(at(8.2, 15.2), at(8.6, 11.6), at(11.2, 9.2)),
                                 (at(13.2, 15.6), at(13.6, 11.4), at(16.4, 8.4)),
                                 (at(18.4, 15.8), at(18.8, 12.6), at(21, 10.4))] {
            cuts.move(to: from)
            cuts.addQuadCurve(to: to, control: bend)
        }
        canvas.addPath(cuts)
        canvas.setBlendMode(.clear)
        canvas.setLineWidth(1.9)
        canvas.setLineCap(.round)
        canvas.strokePath()
    }
}
