import Foundation
import Wrist

/// The brew on the kitchen display, as its page tells it (/brew.json). It is
/// only looked at from here: the Gina is the display's.
public struct KitchenBrew: Decodable, Equatable {
    public let look: CoffeeLook
    /// The recipe's name; nil for a free brew.
    public let profile: String?
    public let steps: Int
    /// What to do, and what comes after.
    public let now: String?
    public let then: String?

    /// Something is being weighed out there: worth following closely.
    public var isUnderWay: Bool { WristBrew(self)?.isUnderWay == true }

    private enum Key: String, CodingKey {
        case phase, netG, waterG, targetG, doseMinG, doseMaxG, doseG, elapsedS, pouredS, pourFromS, pourToS
        case zone, battery, batteryLow, batteryOld, abandoned, profile, step, steps, now, then
    }

    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: Key.self)
        let phase = try c.decode(String.self, forKey: .phase)
        let zone = try c.decode(String.self, forKey: .zone)
        var look = CoffeeLook()
        look.phase = switch phase {
        case "coffee": .weighingCoffee
        case "ready": .ready
        case "brewing": .brewing
        case "done": .done
        default: .noReading
        }
        look.zone = switch zone {
        case "on": .on
        case "over": .over
        default: .under
        }
        look.netG = try c.decode(Double.self, forKey: .netG)
        look.waterG = try c.decode(Double.self, forKey: .waterG)
        look.targetG = try c.decode(Double.self, forKey: .targetG)
        let least = try c.decode(Double.self, forKey: .doseMinG)
        look.doseRange = try least...max(least, c.decode(Double.self, forKey: .doseMaxG))
        look.doseG = try c.decodeIfPresent(Double.self, forKey: .doseG)
        look.elapsedS = try c.decode(Double.self, forKey: .elapsedS)
        look.pouredS = try c.decodeIfPresent(Double.self, forKey: .pouredS)
        look.pourWindow = try CoffeeLook.window(c.decodeIfPresent(Double.self, forKey: .pourFromS),
                                                c.decodeIfPresent(Double.self, forKey: .pourToS))
        look.battery = try c.decodeIfPresent(Int.self, forKey: .battery)
        look.batteryIsLow = try c.decodeIfPresent(Bool.self, forKey: .batteryLow) ?? false
        look.batteryIsOld = try c.decodeIfPresent(Bool.self, forKey: .batteryOld) ?? false
        look.isAbandoned = try c.decodeIfPresent(Bool.self, forKey: .abandoned) ?? false
        look.step = try c.decodeIfPresent(Int.self, forKey: .step) ?? 0
        self.look = look
        profile = try c.decodeIfPresent(String.self, forKey: .profile)
        steps = try c.decodeIfPresent(Int.self, forKey: .steps) ?? 0
        now = try c.decodeIfPresent(String.self, forKey: .now)
        then = try c.decodeIfPresent(String.self, forKey: .then)
    }
}
