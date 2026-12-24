import CoreBluetooth

/// The Gina over Core Bluetooth, as docs/protocol.md has her. Nothing is ever
/// written to her: a wrong value in her calibration would spoil every reading.
///
/// The manager is made at the first connect, since that is when iOS asks
/// whether the app may use Bluetooth. Its callbacks come on the main queue.
@MainActor public final class GinaLink: NSObject, ScaleLink {
    public var onEvent: ((ScaleEvent) -> Void)?

    private static let service = CBUUID(string: "91341521-bac2-42d9-bbb3-942f7a10976c")
    private static let weight = CBUUID(string: "91341522-bac2-42d9-bbb3-942f7a10976c")
    private static let calibration = CBUUID(string: "91341523-bac2-42d9-bbb3-942f7a10976c")
    private static let batteryService = CBUUID(string: "180F")
    private static let batteryLevel = CBUUID(string: "2A19")

    private var central: CBCentralManager?
    private var gina: CBPeripheral? // held, or Core Bluetooth forgets her
    private var isWanted = false
    private var hasReadBattery = false

    public func connect() {
        isWanted = true
        if central == nil {
            central = CBCentralManager(delegate: self, queue: nil) // seeks once it is on
        } else {
            seek()
        }
    }

    public func disconnect() {
        isWanted = false
        let held = gina
        gina = nil
        guard let central, central.state == .poweredOn else { return }
        central.stopScan()
        if let held { central.cancelPeripheralConnection(held) }
    }

    private func seek() {
        guard isWanted, gina == nil, let central else { return }
        switch central.state {
        case .poweredOn:
            central.scanForPeripherals(withServices: [Self.service])
        case .poweredOff:
            fail("Bluetooth is off. Turn it on, then connect again.")
        case .unauthorized:
            fail("Gina may not use Bluetooth. Allow it in Settings → Apps → Gina.")
        case .unsupported:
            fail("This device has no Bluetooth for the scale.")
        default:
            break // it isn't up yet, and says so when it is
        }
    }

    private func fail(_ why: String) {
        isWanted = false
        gina = nil
        onEvent?(.unavailable(why))
    }

    private func gone(_ peripheral: CBPeripheral) {
        guard peripheral === gina else { return } // let go of on purpose
        gina = nil
        onEvent?(.lost)
        seek()
    }
}

extension GinaLink: CBCentralManagerDelegate {
    nonisolated public func centralManagerDidUpdateState(_ central: CBCentralManager) {
        MainActor.assumeIsolated {
            if central.state != .poweredOn { gina = nil }
            seek()
        }
    }

    nonisolated public func centralManager(_ central: CBCentralManager, didDiscover peripheral: CBPeripheral,
                                           advertisementData: [String: Any], rssi: NSNumber) {
        MainActor.assumeIsolated {
            guard isWanted, gina == nil else { return }
            gina = peripheral
            peripheral.delegate = self
            central.stopScan()
            central.connect(peripheral)
        }
    }

    nonisolated public func centralManager(_ central: CBCentralManager, didConnect peripheral: CBPeripheral) {
        MainActor.assumeIsolated {
            guard peripheral === gina else { return central.cancelPeripheralConnection(peripheral) }
            hasReadBattery = false
            peripheral.discoverServices([Self.service, Self.batteryService])
        }
    }

    nonisolated public func centralManager(_ central: CBCentralManager, didFailToConnect peripheral: CBPeripheral,
                                           error: Error?) {
        MainActor.assumeIsolated { gone(peripheral) }
    }

    nonisolated public func centralManager(_ central: CBCentralManager, didDisconnectPeripheral peripheral: CBPeripheral,
                                           error: Error?) {
        MainActor.assumeIsolated { gone(peripheral) }
    }
}

extension GinaLink: CBPeripheralDelegate {
    nonisolated public func peripheral(_ peripheral: CBPeripheral, didDiscoverServices error: Error?) {
        MainActor.assumeIsolated {
            for service in peripheral.services ?? [] {
                peripheral.discoverCharacteristics([Self.weight, Self.calibration, Self.batteryLevel], for: service)
            }
        }
    }

    nonisolated public func peripheral(_ peripheral: CBPeripheral, didDiscoverCharacteristicsFor service: CBService,
                                       error: Error?) {
        MainActor.assumeIsolated {
            for c in service.characteristics ?? [] {
                switch c.uuid {
                case Self.weight:
                    peripheral.setNotifyValue(true, for: c)
                case Self.calibration:
                    peripheral.readValue(for: c)
                case Self.batteryLevel:
                    peripheral.readValue(for: c)
                    peripheral.setNotifyValue(true, for: c)
                default:
                    break
                }
            }
        }
    }

    nonisolated public func peripheral(_ peripheral: CBPeripheral,
                                       didUpdateNotificationStateFor c: CBCharacteristic, error: Error?) {
        MainActor.assumeIsolated {
            guard peripheral === gina, c.uuid == Self.weight else { return }
            if c.isNotifying {
                onEvent?(.connected)
            } else {
                central?.cancelPeripheralConnection(peripheral) // no weight to be had: try again
            }
        }
    }

    nonisolated public func peripheral(_ peripheral: CBPeripheral, didUpdateValueFor c: CBCharacteristic,
                                       error: Error?) {
        MainActor.assumeIsolated {
            guard peripheral === gina, error == nil, let value = c.value else { return }
            switch c.uuid {
            case Self.weight:
                onEvent?(.weight(value))
            case Self.calibration:
                onEvent?(.calibration(value))
            case Self.batteryLevel:
                guard let percent = value.first else { return }
                onEvent?(.battery(Int(percent), isRead: !hasReadBattery))
                hasReadBattery = true
            default:
                break
            }
        }
    }
}
