/*
 * The live link: a Core Bluetooth central that finds the Gina, reads its
 * calibration factor and battery, and subscribes to its weight.
 *
 * Objective-C++ because Core Bluetooth can't be called from plain C++. The
 * manager runs on its own serial dispatch queue, so no run loop is needed on
 * the console's thread; every callback turns into an Event on a mutex-guarded
 * queue that the console drains once a frame.
 *
 * Read-only by design, like tools/: it never writes a characteristic, only
 * the notification-enable flag Core Bluetooth sets for setNotifyValue.
 *
 * The executable must embed NSBluetoothAlwaysUsageDescription (Info.plist,
 * see console/CMakeLists.txt), or macOS kills it on the first call here.
 */

#include "gina/decode.hpp"
#include "source.hpp"

#import <CoreBluetooth/CoreBluetooth.h>
#import <Foundation/Foundation.h>

namespace
{
NSString *const GINA_SERVICE = @"91341521-BAC2-42D9-BBB3-942F7A10976C";
NSString *const WEIGHT = @"91341522-BAC2-42D9-BBB3-942F7A10976C";
NSString *const CALIBRATION = @"91341523-BAC2-42D9-BBB3-942F7A10976C";
NSString *const BATTERY_SERVICE = @"180F";
NSString *const BATTERY_LEVEL = @"2A19";
constexpr double RETRY_SECONDS = 1.0;
} // namespace

@interface GinaCentral : NSObject <CBCentralManagerDelegate, CBPeripheralDelegate>
- (instancetype)initWithQueue:(gina::EventQueue *)_queue;
// Let go of the Gina (NO) or find her again (YES).
- (void)setActive:(BOOL)_active;
@end

@implementation GinaCentral
{
    gina::EventQueue *queue_;
    dispatch_queue_t dispatch_;
    CBCentralManager *central_;
    CBPeripheral *peripheral_; // strong: Core Bluetooth drops a peripheral nobody holds
    NSString *name_;
    BOOL active_; // NO while the console's screen sleeps
}

- (instancetype)initWithQueue:(gina::EventQueue *)_queue
{
    if ((self = [super init]))
    {
        queue_ = _queue;
        active_ = YES;
        dispatch_ = dispatch_queue_create("gina.ble", DISPATCH_QUEUE_SERIAL);
        central_ = [[CBCentralManager alloc] initWithDelegate:self queue:dispatch_];
    }
    return self;
}

- (void)status:(NSString *)_text
{
    queue_->push({gina::Event::Kind::Status, 0, std::string(_text.UTF8String)});
}

- (void)setActive:(BOOL)_active
{
    dispatch_async(dispatch_, ^{
      self->active_ = _active;
      if (_active)
      {
          [self scan];
          return;
      }
      [self->central_ stopScan];
      if (self->peripheral_ != nil)
      {
          [self->central_ cancelPeripheralConnection:self->peripheral_];
      }
    });
}

- (void)scan
{
    if (!active_ || peripheral_ != nil || central_.state != CBManagerStatePoweredOn)
    {
        return;
    }
    NSArray<CBUUID *> *services = @[ [CBUUID UUIDWithString:GINA_SERVICE] ];
    // A Gina already connected to this Mac doesn't advertise, so ask for it
    // by service before scanning.
    NSArray<CBPeripheral *> *already = [central_ retrieveConnectedPeripheralsWithServices:services];
    if (already.count > 0)
    {
        [self connect:already.firstObject name:already.firstObject.name];
        return;
    }
    [self status:@"scanning for a Gina"];
    [central_ scanForPeripheralsWithServices:services options:nil];
}

- (void)retryLater
{
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(RETRY_SECONDS * NSEC_PER_SEC)),
                   dispatch_, ^{
                     [self scan];
                   });
}

- (void)connect:(CBPeripheral *)_p name:(NSString *)_name
{
    [central_ stopScan];
    peripheral_ = _p;
    peripheral_.delegate = self;
    name_ = _name.length > 0 ? _name : @"Gina";
    [self status:[NSString stringWithFormat:@"connecting to %@", name_]];
    [central_ connectPeripheral:_p options:nil];
}

// -- CBCentralManagerDelegate ----------------------------------------------------

- (void)centralManagerDidUpdateState:(CBCentralManager *)_central
{
    switch (_central.state)
    {
    case CBManagerStatePoweredOn:
        [self scan];
        break;
    case CBManagerStatePoweredOff:
        [self status:@"Bluetooth is off"];
        break;
    case CBManagerStateUnauthorized:
        [self status:@"Bluetooth not allowed: System Settings > Privacy & Security > Bluetooth"];
        break;
    case CBManagerStateUnsupported:
        [self status:@"this Mac has no Bluetooth LE"];
        break;
    default:
        [self status:@"waiting for Bluetooth"];
        break;
    }
}

- (void)centralManager:(CBCentralManager *)_central
    didDiscoverPeripheral:(CBPeripheral *)_p
        advertisementData:(NSDictionary<NSString *, id> *)_adv
                     RSSI:(NSNumber *)_rssi
{
    if (peripheral_ != nil)
    {
        return;
    }
    NSString *name = _adv[CBAdvertisementDataLocalNameKey] ?: _p.name;
    [self connect:_p name:name];
}

- (void)centralManager:(CBCentralManager *)_central didConnectPeripheral:(CBPeripheral *)_p
{
    queue_->push({gina::Event::Kind::Connected, 0, std::string(name_.UTF8String)});
    [_p discoverServices:@[
        [CBUUID UUIDWithString:GINA_SERVICE], [CBUUID UUIDWithString:BATTERY_SERVICE]
    ]];
}

- (void)centralManager:(CBCentralManager *)_central
    didFailToConnectPeripheral:(CBPeripheral *)_p
                         error:(NSError *)_error
{
    peripheral_ = nil;
    [self status:[NSString stringWithFormat:@"couldn't connect: %@",
                                            _error.localizedDescription ?: @"no reason given"]];
    [self retryLater];
}

- (void)centralManager:(CBCentralManager *)_central
    didDisconnectPeripheral:(CBPeripheral *)_p
                      error:(NSError *)_error
{
    peripheral_ = nil;
    queue_->push({gina::Event::Kind::Disconnected, 0, ""});
    [self retryLater];
}

// -- CBPeripheralDelegate --------------------------------------------------------

- (void)peripheral:(CBPeripheral *)_p didDiscoverServices:(NSError *)_error
{
    for (CBService *s in _p.services)
    {
        [_p discoverCharacteristics:nil forService:s];
    }
}

- (void)peripheral:(CBPeripheral *)_p
    didDiscoverCharacteristicsForService:(CBService *)_service
                                   error:(NSError *)_error
{
    for (CBCharacteristic *c in _service.characteristics)
    {
        if ([c.UUID isEqual:[CBUUID UUIDWithString:WEIGHT]])
        {
            [_p setNotifyValue:YES forCharacteristic:c];
        }
        else if ([c.UUID isEqual:[CBUUID UUIDWithString:CALIBRATION]])
        {
            [_p readValueForCharacteristic:c];
        }
        else if ([c.UUID isEqual:[CBUUID UUIDWithString:BATTERY_LEVEL]])
        {
            [_p readValueForCharacteristic:c];
            if (c.properties & CBCharacteristicPropertyNotify)
            {
                [_p setNotifyValue:YES forCharacteristic:c];
            }
        }
    }
}

- (void)peripheral:(CBPeripheral *)_p
    didUpdateValueForCharacteristic:(CBCharacteristic *)_c
                              error:(NSError *)_error
{
    if (_error != nil || _c.value == nil)
    {
        return;
    }
    const auto value =
        gina::decodeLe(static_cast<const uint8_t *>(_c.value.bytes), _c.value.length);
    if (!value)
    {
        return;
    }
    gina::Event::Kind kind;
    if ([_c.UUID isEqual:[CBUUID UUIDWithString:WEIGHT]])
    {
        kind = gina::Event::Kind::Weight;
    }
    else if ([_c.UUID isEqual:[CBUUID UUIDWithString:CALIBRATION]])
    {
        kind = gina::Event::Kind::Calibration;
    }
    else if ([_c.UUID isEqual:[CBUUID UUIDWithString:BATTERY_LEVEL]])
    {
        kind = gina::Event::Kind::Battery;
    }
    else
    {
        return;
    }
    queue_->push({kind, *value, ""});
}

- (void)peripheral:(CBPeripheral *)_p
    didUpdateNotificationStateForCharacteristic:(CBCharacteristic *)_c
                                          error:(NSError *)_error
{
    if (_error != nil)
    {
        [self status:[NSString
                         stringWithFormat:@"couldn't subscribe: %@", _error.localizedDescription]];
    }
}

@end

namespace gina
{

namespace
{

class BleSource : public Source
{
public:
    BleSource() : central_([[GinaCentral alloc] initWithQueue:&queue_]) {}

    // Core Bluetooth's callbacks don't know the console's clock, so events
    // are stamped as they are drained: at most one frame (50 ms) late.
    void setActive(bool _active) override
    {
        [central_ setActive:_active ? YES : NO];
    }

    std::vector<Event> poll(double _now) override
    {
        auto events = queue_.drain();
        for (Event &e : events)
        {
            e.t = _now;
        }
        return events;
    }

private:
    EventQueue queue_; // declared first: central_ holds a pointer to it
    GinaCentral *central_;
};

} // namespace

std::unique_ptr<Source> makeBleSource(const std::string &)
{
    return std::make_unique<BleSource>();
}

} // namespace gina
