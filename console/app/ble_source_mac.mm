/*
 * The live link: a Core Bluetooth central that lists the compatible scales
 * in range, connects to the chosen one, and reads its weight, its factor and
 * its battery the way gina/scales.hpp says that kind of scale gives them.
 *
 * A scale is chosen by the identifier this Mac gave it (a UUID; Core
 * Bluetooth doesn't show addresses). It means nothing on another machine.
 *
 * Objective-C++ because Core Bluetooth can't be called from plain C++. The
 * manager runs on its own serial dispatch queue, so no run loop is needed on
 * the console's thread; every callback turns into an Event on a mutex-guarded
 * queue that the console drains once a frame.
 *
 * While listening it also hears AirPods saying their battery (gina/nearby.hpp),
 * from the same scan, alongside the scale's connection; it never connects to
 * them.
 *
 * It never writes to a Gina, only the notification-enable flag Core Bluetooth
 * sets for setNotifyValue. A scale that stays silent until spoken to (the
 * Decent Scale) is sent its model's one start command, and nothing else.
 *
 * The executable must embed NSBluetoothAlwaysUsageDescription (Info.plist,
 * see console/CMakeLists.txt), or macOS kills it on the first call here.
 */

#include "gina/decode.hpp"
#include "gina/nearby.hpp"
#include "gina/scales.hpp"
#include "source.hpp"

#import <CoreBluetooth/CoreBluetooth.h>
#import <Foundation/Foundation.h>

namespace
{
// Every scale's battery is looked for in the standard place; the rest of
// what the link reads is its model's row in gina/scales.hpp.
NSString *const BATTERY_LEVEL = @"2A19";
constexpr double RETRY_SECONDS = 1.0;

bool isUuid(CBUUID *_uuid, const char *_text)
{
    return gina::sameUuid(_uuid.UUIDString.UTF8String, _text);
}
} // namespace

@interface GinaCentral : NSObject <CBCentralManagerDelegate, CBPeripheralDelegate>
- (instancetype)initWithQueue:(gina::EventQueue *)_queue;
// Let go of the scale (NO) or find it again (YES).
- (void)setActive:(BOOL)_active;
// Look for compatible scales and report each (YES), or go back to the chosen one.
- (void)setScanning:(BOOL)_scanning;
// Listen for AirPods saying their battery (YES), alongside everything else.
- (void)setListening:(BOOL)_listening;
// The scale to connect to: the identifier this Mac gave it. Empty: none.
- (void)choose:(NSString *)_identifier;
@end

@implementation GinaCentral
{
    gina::EventQueue *queue_;
    dispatch_queue_t dispatch_;
    CBCentralManager *central_;
    CBPeripheral *peripheral_; // strong: Core Bluetooth drops a peripheral nobody holds
    NSString *name_;
    BOOL active_;                   // NO while the console's screen sleeps
    BOOL connected_;                // peripheral_ is connected, not just being waited for
    BOOL scanning_;                 // the "which scale?" screen is up: report, don't connect
    BOOL listening_;                // hear AirPods: keep a scan going whatever else happens
    BOOL batteryRead_;              // the first battery value after connecting is the read
    NSString *chosen_;              // the chosen scale's identifier; nil: none chosen
    const gina::ScaleModel *model_; // what the connected scale turned out to be
    CBCharacteristic *command_;     // where its start command goes, if it has one
    BOOL weightOn_;                 // its weight is subscribed to
    BOOL started_;                  // the start command has been sent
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
      if (!_active)
      {
          [self->central_ stopScan];
          [self drop];
      }
      [self seek];
    });
}

- (void)setScanning:(BOOL)_scanning
{
    dispatch_async(dispatch_, ^{
      self->scanning_ = _scanning;
      [self->central_ stopScan];
      // The scale in use stays connected: the console shows it apart from
      // the list, which is of the others.
      [self seek];
    });
}

- (void)setListening:(BOOL)_listening
{
    dispatch_async(dispatch_, ^{
      self->listening_ = _listening;
      if (!_listening && !self->scanning_)
      {
          [self->central_ stopScan];
      }
      [self seek];
    });
}

// Keeps a scan going while listening: everything in range, duplicates on,
// since AirPods repeat themselves as their levels change. Core Bluetooth
// connects to the scale alongside it.
- (void)listen
{
    if (listening_ && central_.state == CBManagerStatePoweredOn)
    {
        [central_
            scanForPeripheralsWithServices:nil
                                   options:@{CBCentralManagerScanOptionAllowDuplicatesKey : @YES}];
    }
}

- (void)choose:(NSString *)_identifier
{
    dispatch_async(dispatch_, ^{
      NSString *chosen = _identifier.length > 0 ? _identifier : nil;
      if (self->peripheral_ != nil &&
          ![self->peripheral_.identifier.UUIDString isEqualToString:chosen ?: @""])
      {
          [self drop];
      }
      self->chosen_ = chosen;
      [self seek];
    });
}

// Lets go of the scale, connected or still being waited for. Core Bluetooth
// doesn't always call back for a connection that was only pending, so this
// forgets the peripheral itself and the callbacks ignore anything stale.
- (void)drop
{
    if (peripheral_ == nil)
    {
        return;
    }
    CBPeripheral *p = peripheral_;
    const BOOL was = connected_;
    peripheral_ = nil;
    connected_ = NO;
    [central_ cancelPeripheralConnection:p];
    if (was)
    {
        queue_->push({gina::Event::Kind::Disconnected, 0, ""});
    }
}

// The services of every scale the console knows: what a scan asks for.
- (NSArray<CBUUID *> *)scaleServices
{
    NSMutableArray<CBUUID *> *services = [NSMutableArray array];
    for (const gina::ScaleModel &m : gina::scaleModels())
    {
        if (m.serviceUuid[0] != '\0')
        {
            [services addObject:[CBUUID UUIDWithString:@(m.serviceUuid)]];
        }
    }
    return services;
}

- (void)report:(CBPeripheral *)_p name:(NSString *)_name
{
    NSString *name = _name.length > 0 ? _name : (_p.name ?: @"");
    gina::Event e{gina::Event::Kind::Found, 0, std::string(name.UTF8String)};
    e.id = _p.identifier.UUIDString.UTF8String;
    queue_->push(e);
}

// Does whatever the state calls for: scan for the list, wait for the chosen
// scale, or say that none is chosen.
- (void)seek
{
    // Listening goes on while the console sleeps: the scale is let go then.
    [self listen];
    if (!active_ || central_.state != CBManagerStatePoweredOn)
    {
        return;
    }
    if (scanning_)
    {
        if (!connected_)
        {
            [self status:@"looking for scales"];
        }
        // A scale already connected to this Mac doesn't advertise.
        for (CBPeripheral *p in
             [central_ retrieveConnectedPeripheralsWithServices:[self scaleServices]])
        {
            [self report:p name:p.name];
        }
        // Everything in range, sorted out as it is heard: some scales go by
        // their name, not a service. Duplicates on: every advertisement is
        // reported, which is how the console knows a scale is still there.
        [central_
            scanForPeripheralsWithServices:nil
                                   options:@{CBCentralManagerScanOptionAllowDuplicatesKey : @YES}];
        return;
    }
    if (peripheral_ != nil)
    {
        return; // connected, or waiting for it to advertise
    }
    if (chosen_ == nil)
    {
        [self status:@"no scale chosen"];
        return;
    }
    NSUUID *uuid = [[NSUUID alloc] initWithUUIDString:chosen_];
    NSArray<CBPeripheral *> *known =
        uuid != nil ? [central_ retrievePeripheralsWithIdentifiers:@[ uuid ]] : @[];
    if (known.count == 0)
    {
        // The identifier is this Mac's own name for a scale: one from another
        // machine, or from before the Mac forgot it, means nothing here.
        [self status:@"the chosen scale isn't known to this Mac: choose again (c, then d)"];
        return;
    }
    // A connection request doesn't time out: it completes when the scale
    // next advertises, so there is no scanning to do for a known one.
    [self connect:known.firstObject name:known.firstObject.name];
}

- (void)retryLater
{
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(RETRY_SECONDS * NSEC_PER_SEC)),
                   dispatch_, ^{
                     [self seek];
                   });
}

- (void)connect:(CBPeripheral *)_p name:(NSString *)_name
{
    if (!listening_)
    {
        [central_ stopScan];
    }
    peripheral_ = _p;
    peripheral_.delegate = self;
    name_ = _name.length > 0 ? _name : @"the scale";
    [self status:[NSString stringWithFormat:@"looking for %@", name_]];
    [central_ connectPeripheral:_p options:nil];
}

// -- CBCentralManagerDelegate ----------------------------------------------------

- (void)centralManagerDidUpdateState:(CBCentralManager *)_central
{
    switch (_central.state)
    {
    case CBManagerStatePoweredOn:
        [self seek];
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
    NSData *maker = _adv[CBAdvertisementDataManufacturerDataKey];
    if (listening_ && maker.length > 2)
    {
        // Apple's company ID, 0x004C little-endian, then the message.
        const auto *b = static_cast<const uint8_t *>(maker.bytes);
        const std::size_t n = maker.length;
        if (b[0] == 0x4C && b[1] == 0x00 && gina::decodePods(b + 2, n - 2))
        {
            gina::Event e{gina::Event::Kind::Heard, 0, ""};
            e.bytes.assign(b + 2, b + n);
            queue_->push(e);
        }
    }
    if (!scanning_)
    {
        return;
    }
    NSString *name = _adv[CBAdvertisementDataLocalNameKey] ?: _p.name;
    std::vector<std::string> services;
    for (CBUUID *u in _adv[CBAdvertisementDataServiceUUIDsKey])
    {
        services.push_back(u.UUIDString.UTF8String);
    }
    if (gina::scaleModelFor(name != nil ? name.UTF8String : "", services) != nullptr)
    {
        [self report:_p name:name];
    }
}

- (void)centralManager:(CBCentralManager *)_central didConnectPeripheral:(CBPeripheral *)_p
{
    if (_p != peripheral_)
    {
        return; // let go of meanwhile
    }
    connected_ = YES;
    batteryRead_ = NO;
    model_ = nullptr;
    command_ = nil;
    weightOn_ = started_ = NO;
    if (_p.name.length > 0)
    {
        name_ = _p.name;
    }
    queue_->push({gina::Event::Kind::Connected, 0, std::string(name_.UTF8String)});
    // All of them: what kind of scale this is shows in what it has.
    [_p discoverServices:nil];
}

- (void)centralManager:(CBCentralManager *)_central
    didFailToConnectPeripheral:(CBPeripheral *)_p
                         error:(NSError *)_error
{
    if (_p != peripheral_)
    {
        return;
    }
    peripheral_ = nil;
    connected_ = NO;
    [self status:[NSString stringWithFormat:@"couldn't connect: %@",
                                            _error.localizedDescription ?: @"no reason given"]];
    [self retryLater];
}

- (void)centralManager:(CBCentralManager *)_central
    didDisconnectPeripheral:(CBPeripheral *)_p
                      error:(NSError *)_error
{
    if (_p != peripheral_)
    {
        return;
    }
    peripheral_ = nil;
    connected_ = NO;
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
    if (_p != peripheral_)
    {
        return;
    }
    for (CBCharacteristic *c in _service.characteristics)
    {
        if (isUuid(c.UUID, BATTERY_LEVEL.UTF8String))
        {
            [_p readValueForCharacteristic:c];
            if (c.properties & CBCharacteristicPropertyNotify)
            {
                [_p setNotifyValue:YES forCharacteristic:c];
            }
            continue;
        }
        for (const gina::ScaleModel &m : gina::scaleModels())
        {
            if (model_ != nullptr && model_ != &m)
            {
                continue; // one kind of scale at a time
            }
            if (isUuid(c.UUID, m.weightUuid))
            {
                model_ = &m;
                if (m.countsPerKg > 0)
                {
                    queue_->push({gina::Event::Kind::Calibration, m.countsPerKg, "fixed"});
                }
                [_p setNotifyValue:YES forCharacteristic:c];
            }
        }
    }
    // The rest of the model's characteristics, which may have come with an
    // earlier service than the weight did.
    if (model_ == nullptr)
    {
        return;
    }
    for (CBService *s in _p.services)
    {
        for (CBCharacteristic *c in s.characteristics)
        {
            if (isUuid(c.UUID, model_->calibrationUuid) && c.value == nil)
            {
                [_p readValueForCharacteristic:c];
            }
            else if (isUuid(c.UUID, model_->commandUuid))
            {
                command_ = c;
            }
        }
    }
    [self start];
}

// The model's start command, once, when its weight is subscribed to and the
// characteristic that takes it is known.
- (void)start
{
    if (started_ || !weightOn_ || command_ == nil || model_ == nullptr || model_->start.empty())
    {
        return;
    }
    started_ = YES;
    NSData *bytes = [NSData dataWithBytes:model_->start.data() length:model_->start.size()];
    const BOOL acked = (command_.properties & CBCharacteristicPropertyWrite) != 0;
    [peripheral_ writeValue:bytes
          forCharacteristic:command_
                       type:acked ? CBCharacteristicWriteWithResponse
                                  : CBCharacteristicWriteWithoutResponse];
}

- (void)peripheral:(CBPeripheral *)_p
    didUpdateValueForCharacteristic:(CBCharacteristic *)_c
                              error:(NSError *)_error
{
    if (_p != peripheral_ || _error != nil || _c.value == nil)
    {
        return;
    }
    const auto *data = static_cast<const uint8_t *>(_c.value.bytes);
    const std::size_t n = _c.value.length;
    if (model_ != nullptr && isUuid(_c.UUID, model_->weightUuid))
    {
        if (const auto r = gina::decodeScale(*model_, data, n))
        {
            queue_->push({r->kind == gina::ScaleReading::Kind::Weight ? gina::Event::Kind::Weight
                                                                      : gina::Event::Kind::Battery,
                          r->value, ""});
        }
        return;
    }
    const auto value = gina::decodeLe(data, n);
    if (!value)
    {
        return;
    }
    if (model_ != nullptr && isUuid(_c.UUID, model_->calibrationUuid))
    {
        queue_->push({gina::Event::Kind::Calibration, *value, ""});
    }
    else if (isUuid(_c.UUID, BATTERY_LEVEL.UTF8String))
    {
        // The battery is read once on connecting and notified after that; the
        // console trusts the two differently (gina/battery.hpp).
        const BOOL first = !batteryRead_;
        batteryRead_ = YES;
        queue_->push({gina::Event::Kind::Battery, *value, first ? "read" : ""});
    }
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
    else if (_p == peripheral_ && model_ != nullptr && isUuid(_c.UUID, model_->weightUuid))
    {
        weightOn_ = YES;
        [self start];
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
    explicit BleSource(const std::string &_id)
        : central_([[GinaCentral alloc] initWithQueue:&queue_])
    {
        choose(_id);
    }

    void setScanning(bool _scanning) override
    {
        [central_ setScanning:_scanning ? YES : NO];
    }

    void setListening(bool _listening) override
    {
        [central_ setListening:_listening ? YES : NO];
    }

    void choose(const std::string &_id) override
    {
        [central_ choose:@(_id.c_str())];
    }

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

std::unique_ptr<Source> makeBleSource(const std::string &_id)
{
    return std::make_unique<BleSource>(_id);
}

} // namespace gina
