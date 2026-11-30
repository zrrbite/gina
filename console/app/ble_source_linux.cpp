/*
 * The live link on Linux: a GATT client over an LE L2CAP socket on the
 * Attribute Protocol's fixed channel, straight to the kernel.
 *
 * Why not BlueZ over D-Bus: on the office Pi the D-Bus development headers
 * aren't installed (and nothing gets installed there), and user `pi` isn't in
 * the `bluetooth` group that bluetoothd's D-Bus policy wants. A socket needs
 * neither: no root, no daemon, only the kernel headers that are there.
 *
 * The one thing a socket can't do without root is scan, so the Gina's address
 * is given (--address). Whether it is a random or a public address isn't in
 * the address itself, so connecting tries random first (the usual choice for
 * a gadget like this) and then public, and keeps whichever worked.
 *
 * Read-only, like the Mac link: the only write is the notification-enable
 * flag on the weight's (and battery's) Client Characteristic Configuration.
 */

// Linux only. CMake builds it only there; the guard is for tools that read
// every source on any machine (clang-tidy in the pre-push hook, on the Mac).
#if defined(__linux__)

#include "att.hpp"
#include "gina/decode.hpp"
#include "source.hpp"

#include <atomic>
#include <bluetooth/bluetooth.h>
#include <bluetooth/l2cap.h>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <poll.h>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>

namespace gina
{

namespace
{

constexpr uint16_t ATT_CID = 4; // the Attribute Protocol's fixed L2CAP channel
constexpr int CONNECT_TIMEOUT_MS = 8000;
constexpr int REQUEST_TIMEOUT_MS = 5000;
constexpr int RETRY_MS = 2000;
constexpr uint8_t PROP_NOTIFY = 0x10;

const char *const WEIGHT_UUID = "91341522-bac2-42d9-bbb3-942f7a10976c";
const char *const CALIBRATION_UUID = "91341523-bac2-42d9-bbb3-942f7a10976c";

class LinuxBleSource : public Source
{
public:
    explicit LinuxBleSource(std::string _address) : address_(std::move(_address))
    {
        worker_ = std::thread([this] { run(); });
    }

    ~LinuxBleSource() override
    {
        running_ = false;
        const int fd = fd_.exchange(-1);
        if (fd >= 0)
        {
            ::shutdown(fd, SHUT_RDWR);
        }
        if (worker_.joinable())
        {
            worker_.join();
        }
    }

    void setActive(bool _active) override
    {
        active_ = _active;
    }

    // The worker can't see the console's clock, so events are stamped as they
    // are drained: at most a frame (50 ms) late, as on the Mac.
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
    void status(const std::string &_text)
    {
        queue_.push({Event::Kind::Status, 0, _text, 0.0});
    }

    // Sleeps up to _ms, waking early when the console is closing.
    void pause(int _ms)
    {
        for (int waited = 0; waited < _ms && running_; waited += 100)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }

    void run()
    {
        const auto addr = att::addressFromString(address_);
        if (!addr)
        {
            status("--address " + address_ + " isn't a Bluetooth address (XX:XX:XX:XX:XX:XX)");
            return;
        }
        while (running_)
        {
            if (!active_)
            {
                pause(200);
                continue;
            }
            const bool hadLink = session(*addr);
            if (hadLink)
            {
                queue_.push({Event::Kind::Disconnected, 0, "", 0.0});
            }
            pause(RETRY_MS);
        }
    }

    // A socket connected to _addr as _type, or -1 with errno set.
    int connectAs(const att::Address &_addr, uint8_t _type)
    {
        const int fd = ::socket(AF_BLUETOOTH, SOCK_SEQPACKET | SOCK_NONBLOCK, BTPROTO_L2CAP);
        if (fd < 0)
        {
            return -1;
        }
        sockaddr_l2 local{};
        local.l2_family = AF_BLUETOOTH;
        local.l2_cid = htobs(ATT_CID);
        local.l2_bdaddr_type = BDADDR_LE_PUBLIC; // any local adapter
        sockaddr_l2 remote{};
        remote.l2_family = AF_BLUETOOTH;
        remote.l2_cid = htobs(ATT_CID);
        remote.l2_bdaddr_type = _type;
        std::memcpy(remote.l2_bdaddr.b, _addr.data(), _addr.size());

        if (::bind(fd, reinterpret_cast<sockaddr *>(&local), sizeof local) < 0 ||
            (::connect(fd, reinterpret_cast<sockaddr *>(&remote), sizeof remote) < 0 &&
             errno != EINPROGRESS))
        {
            const int e = errno;
            ::close(fd);
            errno = e;
            return -1;
        }
        fd_ = fd;
        pollfd p{fd, POLLOUT, 0};
        for (int waited = 0; waited < CONNECT_TIMEOUT_MS && running_ && active_; waited += 200)
        {
            const int r = ::poll(&p, 1, 200);
            if (r > 0)
            {
                int err = 0;
                socklen_t len = sizeof err;
                ::getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &len);
                if (err == 0)
                {
                    return fd;
                }
                errno = err;
                break;
            }
        }
        if (p.revents == 0)
        {
            errno = ETIMEDOUT;
        }
        const int e = errno;
        fd_ = -1;
        ::close(fd);
        errno = e;
        return -1;
    }

    bool send(int _fd, const att::Pdu &_pdu)
    {
        return ::send(_fd, _pdu.data(), _pdu.size(), 0) == static_cast<ssize_t>(_pdu.size());
    }

    // One PDU from the Gina within _timeoutMs. False: nothing yet. Sets
    // linkDown_ when the link has gone.
    bool receive(int _fd, att::Pdu &_out, int _timeoutMs)
    {
        pollfd p{_fd, POLLIN, 0};
        const int r = ::poll(&p, 1, _timeoutMs);
        if (r <= 0)
        {
            return false;
        }
        if (p.revents & (POLLHUP | POLLERR))
        {
            linkDown_ = true;
            return false;
        }
        uint8_t buf[512];
        const ssize_t n = ::recv(_fd, buf, sizeof buf, 0);
        if (n <= 0)
        {
            linkDown_ = n == 0 || (errno != EAGAIN && errno != EINTR);
            return false;
        }
        _out.assign(buf, buf + n);
        return true;
    }

    // Notifications, indications and the Gina's own requests, which can arrive
    // at any time, including between a request and its response.
    void unsolicited(int _fd, const att::Pdu &_pdu)
    {
        if (auto n = att::parseNotification(_pdu.data(), _pdu.size()))
        {
            const auto value = decodeLe(n->value.data(), n->value.size());
            if (value && n->handle == weightHandle_)
            {
                queue_.push({Event::Kind::Weight, *value, "", 0.0});
            }
            else if (value && n->handle == batteryHandle_)
            {
                queue_.push({Event::Kind::Battery, *value, "", 0.0});
            }
            if (_pdu[0] == att::INDICATE)
            {
                send(_fd, {att::CONFIRM});
            }
            return;
        }
        const uint8_t op = _pdu[0];
        if (op == att::MTU_REQ)
        {
            send(_fd, att::mtuResponse(23));
        }
        else if ((op & 0x01) == 0 && op < 0x20 && op != att::CONFIRM)
        {
            // Any other request: say so, or the Gina would wait for an answer.
            send(_fd, att::errorResponse(op, 0x0000, att::ERR_REQUEST_NOT_SUPPORTED));
        }
    }

    // Sends _req and returns its response (or its error response), handling
    // whatever else arrives meanwhile. Nothing on timeout or a lost link.
    std::optional<att::Pdu> request(int _fd, const att::Pdu &_req, uint8_t _rspOpcode)
    {
        if (!send(_fd, _req))
        {
            linkDown_ = true;
            return std::nullopt;
        }
        for (int waited = 0; waited < REQUEST_TIMEOUT_MS && running_ && active_ && !linkDown_;
             waited += 200)
        {
            att::Pdu pdu;
            if (!receive(_fd, pdu, 200))
            {
                continue;
            }
            if (pdu[0] == _rspOpcode || att::errorFor(pdu.data(), pdu.size(), _req[0]))
            {
                return pdu;
            }
            unsolicited(_fd, pdu);
        }
        return std::nullopt;
    }

    std::vector<att::Characteristic> discover(int _fd)
    {
        std::vector<att::Characteristic> all;
        uint16_t start = 0x0001;
        while (running_ && active_ && !linkDown_)
        {
            const auto rsp =
                request(_fd, att::readByTypeRequest(start, 0xFFFF, att::UUID_CHARACTERISTIC),
                        att::READ_BY_TYPE_RSP);
            if (!rsp || (*rsp)[0] != att::READ_BY_TYPE_RSP)
            {
                break; // ATTRIBUTE_NOT_FOUND: the end of the list
            }
            const auto cs = att::parseCharacteristics(rsp->data(), rsp->size());
            if (cs.empty())
            {
                break;
            }
            all.insert(all.end(), cs.begin(), cs.end());
            if (cs.back().valueHandle == 0xFFFF)
            {
                break;
            }
            start = static_cast<uint16_t>(cs.back().valueHandle + 1);
        }
        return all;
    }

    // The CCCD of the characteristic whose value is at _valueHandle: the 0x2902
    // descriptor between it and the next declaration.
    uint16_t cccdFor(int _fd, uint16_t _valueHandle, const std::vector<att::Characteristic> &_all)
    {
        uint16_t end = 0xFFFF;
        for (const auto &c : _all)
        {
            if (c.declHandle > _valueHandle && c.declHandle - 1 < end)
            {
                end = static_cast<uint16_t>(c.declHandle - 1);
            }
        }
        if (_valueHandle >= end)
        {
            return 0;
        }
        const auto rsp =
            request(_fd, att::findInformationRequest(static_cast<uint16_t>(_valueHandle + 1), end),
                    att::FIND_INFO_RSP);
        if (!rsp)
        {
            return 0;
        }
        for (const auto &[handle, uuid] : att::parseFindInformation(rsp->data(), rsp->size()))
        {
            if (uuid == att::UUID_CCCD)
            {
                return handle;
            }
        }
        return 0;
    }

    bool subscribe(int _fd, uint16_t _cccd)
    {
        const auto rsp = request(_fd, att::writeRequest(_cccd, {0x01, 0x00}), att::WRITE_RSP);
        return rsp && (*rsp)[0] == att::WRITE_RSP;
    }

    std::optional<uint32_t> readValue(int _fd, uint16_t _handle)
    {
        const auto rsp = request(_fd, att::readRequest(_handle), att::READ_RSP);
        if (!rsp || (*rsp)[0] != att::READ_RSP)
        {
            return std::nullopt;
        }
        return decodeLe(rsp->data() + 1, rsp->size() - 1);
    }

    std::string deviceName(int _fd)
    {
        const auto rsp = request(_fd, att::readByTypeRequest(0x0001, 0xFFFF, att::UUID_DEVICE_NAME),
                                 att::READ_BY_TYPE_RSP);
        // [0x09, length, handle (2), name (length - 2)]
        if (!rsp || (*rsp)[0] != att::READ_BY_TYPE_RSP || rsp->size() < 4)
        {
            return "Gina";
        }
        const std::size_t len = std::min<std::size_t>((*rsp)[1], rsp->size() - 2);
        return len > 2 ? std::string(rsp->begin() + 4, rsp->begin() + 2 + len) : "Gina";
    }

    // One connection, from connecting to losing it. Returns whether there was a
    // link to lose.
    bool session(const att::Address &_addr)
    {
        status("connecting to the Gina at " + address_);
        int fd = -1;
        bool busy = false; // either address type: the other one's error mustn't hide it
        for (const uint8_t type : {preferredType_, otherType(preferredType_)})
        {
            fd = connectAs(_addr, type);
            if (fd >= 0)
            {
                preferredType_ = type;
                break;
            }
            busy = busy || errno == EBUSY;
        }
        if (fd < 0)
        {
            // Busy: a link to her already exists that isn't ours, and she
            // takes one. Usually bluetoothd adopted one we gave up on.
            status(
                busy ? "the Gina is held by a stale Bluetooth link: sudo hcitool ledc <handle from "
                       "hcitool con>, and see console/pi/README.md"
                     : "can't reach the Gina at " + address_ + ": " + std::strerror(errno));
            return false;
        }
        linkDown_ = false;
        weightHandle_ = batteryHandle_ = 0;

        const std::string name = deviceName(fd);
        const auto all = discover(fd);
        const auto weightUuid = att::uuidFromString(WEIGHT_UUID);
        const auto calUuid = att::uuidFromString(CALIBRATION_UUID);
        uint16_t calHandle = 0;
        uint8_t batteryProps = 0;
        for (const auto &c : all)
        {
            if (!c.is16 && c.uuid128 == *weightUuid)
            {
                weightHandle_ = c.valueHandle;
            }
            else if (!c.is16 && c.uuid128 == *calUuid)
            {
                calHandle = c.valueHandle;
            }
            else if (c.is16 && c.uuid16 == att::UUID_BATTERY_LEVEL)
            {
                batteryHandle_ = c.valueHandle;
                batteryProps = c.properties;
            }
        }

        if (weightHandle_ == 0)
        {
            status("connected, but found no weight characteristic");
        }
        else
        {
            queue_.push({Event::Kind::Connected, 0, name, 0.0});
            if (calHandle != 0)
            {
                if (const auto v = readValue(fd, calHandle))
                {
                    queue_.push({Event::Kind::Calibration, *v, "", 0.0});
                }
            }
            if (batteryHandle_ != 0)
            {
                if (const auto v = readValue(fd, batteryHandle_))
                {
                    queue_.push({Event::Kind::Battery, *v, "read", 0.0});
                }
                if (batteryProps & PROP_NOTIFY)
                {
                    if (const uint16_t c = cccdFor(fd, batteryHandle_, all))
                    {
                        subscribe(fd, c);
                    }
                }
            }
            const uint16_t cccd = cccdFor(fd, weightHandle_, all);
            if (cccd == 0 || !subscribe(fd, cccd))
            {
                status("connected, but couldn't subscribe to the weight");
            }
            while (running_ && active_ && !linkDown_)
            {
                att::Pdu pdu;
                if (receive(fd, pdu, 200))
                {
                    unsolicited(fd, pdu);
                }
            }
        }
        // The destructor may have shut the socket down already; it never
        // closes it, so closing here is always this thread's job.
        fd_ = -1;
        ::close(fd);
        return true;
    }

    static uint8_t otherType(uint8_t _t)
    {
        return _t == BDADDR_LE_RANDOM ? BDADDR_LE_PUBLIC : BDADDR_LE_RANDOM;
    }

    std::string address_;
    uint8_t preferredType_ = BDADDR_LE_RANDOM;
    std::atomic<bool> running_{true};
    std::atomic<bool> active_{true}; // false while the screen sleeps
    std::atomic<int> fd_{-1};
    bool linkDown_ = false; // worker thread only
    uint16_t weightHandle_ = 0;
    uint16_t batteryHandle_ = 0;
    EventQueue queue_;
    std::thread worker_; // last: started once everything above exists
};

class NoAddressSource : public Source
{
public:
    std::vector<Event> poll(double _now) override
    {
        if (said_)
        {
            return {};
        }
        said_ = true;
        return {{Event::Kind::Status, 0,
                 "Linux needs --address <the Gina's address> (sudo hcitool lescan finds it)",
                 _now}};
    }

private:
    bool said_ = false;
};

} // namespace

std::unique_ptr<Source> makeBleSource(const std::string &_address)
{
    if (_address.empty())
    {
        return std::make_unique<NoAddressSource>();
    }
    return std::make_unique<LinuxBleSource>(_address);
}

} // namespace gina

#endif // __linux__
