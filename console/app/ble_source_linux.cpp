/*
 * The live link on Linux: a GATT client over an LE L2CAP socket on the
 * Attribute Protocol's fixed channel, straight to the kernel.
 *
 * Why not BlueZ over D-Bus: on the office Pi the D-Bus development headers
 * aren't installed (and nothing gets installed there), and user `pi` isn't in
 * the `bluetooth` group that bluetoothd's D-Bus policy wants. A socket needs
 * neither: no root, no daemon, only the kernel headers that are there.
 *
 * The scale to connect to is given by its address (choose()). Whether that
 * is a random or a public address isn't in the address itself, so connecting
 * tries random first (the usual choice for a gadget like this) and then
 * public, and keeps whichever worked.
 *
 * Finding scales (setScanning) is a raw HCI socket: two commands to the
 * controller, and its advertising reports read back (adv.hpp). Sending those
 * commands needs the CAP_NET_RAW capability, which the Pi's unit grants
 * (console/pi/README.md); without it the "which scale?" screen says so, and
 * a scale named with --address still works.
 *
 * Listening for AirPods (setListening) is the same socket, scanning
 * passively, and only when it can't get in the way of the scale: while her
 * link is up, and between attempts to connect to her, never during one. The
 * worker says it is about to connect (connecting_) and then waits for any
 * scan to end (scanOn_); the scanner says it is about to scan and then checks
 * that nobody is connecting. Each sets its flag before reading the other's,
 * so they never both go ahead.
 *
 * Like the Mac link it never writes to a Gina, only the notification-enable
 * flag on the weight's (and battery's) Client Characteristic Configuration.
 * A scale that stays silent until spoken to is sent its model's one start
 * command (gina/scales.hpp), and nothing else.
 */

// Linux only. CMake builds it only there; the guard is for tools that read
// every source on any machine (clang-tidy in the pre-push hook, on the Mac).
#if defined(__linux__)

#include "adv.hpp"
#include "att.hpp"
#include "gina/decode.hpp"
#include "gina/nearby.hpp"
#include "gina/scales.hpp"
#include "links.hpp"
#include "source.hpp"

#include <algorithm>
#include <atomic>
#include <bluetooth/bluetooth.h>
#include <bluetooth/hci.h>
#include <bluetooth/l2cap.h>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <map>
#include <mutex>
#include <poll.h>
#include <sys/ioctl.h>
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
constexpr uint8_t PROP_WRITE = 0x08;
constexpr uint8_t PROP_NOTIFY = 0x10;
constexpr uint8_t WRITE_CMD = 0x52; // a write that isn't answered
constexpr uint8_t LOW_ENERGY = 0x80; // the kernel's own number for a Low Energy link
constexpr uint16_t MOST_LINKS = 16;  // more than the controller holds at once

// A characteristic's UUID as written: four hex digits, or all thirty-two.
std::string uuidText(const att::Characteristic &_c)
{
    static const char *const digits = "0123456789abcdef";
    std::string out;
    if (_c.is16)
    {
        for (int shift = 12; shift >= 0; shift -= 4)
        {
            out += digits[(_c.uuid16 >> shift) & 0xF];
        }
        return out;
    }
    for (auto b = _c.uuid128.rbegin(); b != _c.uuid128.rend(); ++b) // sent last byte first
    {
        out += digits[*b >> 4];
        out += digits[*b & 0xF];
    }
    return out;
}

class LinuxBleSource : public Source
{
public:
    explicit LinuxBleSource(std::string _address) : wanted_(std::move(_address))
    {
        worker_ = std::thread([this] { run(); });
        scanner_ = std::thread([this] { runScanner(); });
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
        if (scanner_.joinable())
        {
            scanner_.join();
        }
    }

    void setActive(bool _active) override
    {
        active_ = _active;
    }

    void setScanning(bool _scanning) override
    {
        scanning_ = _scanning;
    }

    void setListening(bool _listening) override
    {
        listening_ = _listening;
    }

    void choose(const std::string &_id) override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (_id != wanted_)
        {
            wanted_ = _id;
            rechosen_ = true; // the worker lets go of the old one
        }
    }

    std::string scanProblem() const override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return scanProblem_;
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

    // Whether to keep the link (or the attempt at one) going: not while the
    // console sleeps, or once another scale has been chosen. A scan doesn't
    // end a link that is up: the scale in use stays connected while the
    // list of the others is on screen.
    bool linkWanted() const
    {
        return running_ && active_ && !rechosen_;
    }

    // Whether to scan for the "which scale?" list: the worker is either
    // holding a link or parked. Never while it is connecting, when a scan
    // started behind the kernel's back could get in the way.
    bool listScan() const
    {
        return active_ && scanning_ && (held_ || parked_);
    }

    // Whether to listen for AirPods: whenever nothing is being connected to,
    // and while the link is up. Asleep too: the scale is let go then, so
    // the radio is free.
    bool listenScan() const
    {
        return listening_ && (!connecting_ || held_);
    }

    bool scanAllowed() const
    {
        return running_ && (listScan() || listenScan());
    }

    void runScanner()
    {
        while (running_)
        {
            if (scanAllowed())
            {
                scan();
            }
            else
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
        }
    }

    void run()
    {
        std::string said; // the last "nothing to connect to" status, said once
        while (running_)
        {
            if (!active_)
            {
                endLeftover();
                pause(200);
                continue;
            }
            idle_ = false;
            if (scanning_)
            {
                // No new link while the list is up: the scanner has the radio.
                parked_ = true;
                pause(200);
                said.clear();
                continue;
            }
            parked_ = false;
            std::string wanted;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                wanted = wanted_;
                rechosen_ = false;
            }
            if (wanted != address_)
            {
                // The old scale's link is ended here and now, the kernel's
                // two seconds not waited for, so it can't be left up.
                endLinkTo(address_);
                address_ = wanted;
                preferredType_ = BDADDR_LE_RANDOM; // another scale: nothing known
            }
            const auto addr = att::addressFromString(address_);
            if (!addr)
            {
                const std::string text =
                    address_.empty() ? "no scale chosen"
                                     : address_ + " isn't a Bluetooth address (XX:XX:XX:XX:XX:XX)";
                if (text != said)
                {
                    status(text);
                    said = text;
                }
                pause(200);
                continue;
            }
            said.clear();
            // Any listening stops before connecting, and none starts until
            // the link is up or the attempt is over.
            connecting_ = true;
            for (int waited = 0; scanOn_ && waited < 2000; waited += 20)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
            const bool hadLink = session(*addr);
            connecting_ = false;
            if (hadLink)
            {
                queue_.push({Event::Kind::Disconnected, 0, "", 0.0});
            }
            for (int waited = 0; waited < RETRY_MS && linkWanted(); waited += 100)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
        }
    }

    // The links the kernel has up, as `hcitool con` lists them. Anyone may
    // ask: it takes no capability and no bound socket.
    static std::vector<links::Link> kernelLinks()
    {
        std::vector<links::Link> out;
        const int fd = ::socket(AF_BLUETOOTH, SOCK_RAW | SOCK_CLOEXEC, BTPROTO_HCI);
        if (fd < 0)
        {
            return out;
        }
        // The request is a header and then room for the answers.
        std::vector<uint8_t> room(sizeof(hci_conn_list_req) + MOST_LINKS * sizeof(hci_conn_info));
        auto *list = reinterpret_cast<hci_conn_list_req *>(room.data());
        list->dev_id = 0; // hci0, the adapter the link uses
        list->conn_num = MOST_LINKS;
        if (::ioctl(fd, HCIGETCONNLIST, list) == 0)
        {
            const auto *info = reinterpret_cast<const hci_conn_info *>(room.data() + sizeof *list);
            for (uint16_t i = 0; i < list->conn_num && i < MOST_LINKS; ++i)
            {
                links::Link l;
                l.handle = info[i].handle;
                std::memcpy(l.address.data(), info[i].bdaddr.b, l.address.size());
                l.lowEnergy = info[i].type == LOW_ENERGY;
                out.push_back(l);
            }
        }
        ::close(fd);
        return out;
    }

    // Ends the link with _handle as `hcitool ledc` does, with an HCI command
    // straight to the controller; the kernel hears the link end like any
    // other. It takes the capability the scan takes (CAP_NET_RAW).
    static bool endLink(uint16_t _handle)
    {
        const int fd = ::socket(AF_BLUETOOTH, SOCK_RAW | SOCK_CLOEXEC, BTPROTO_HCI);
        if (fd < 0)
        {
            return false;
        }
        sockaddr_hci local{};
        local.hci_family = AF_BLUETOOTH;
        local.hci_dev = 0;
        local.hci_channel = HCI_CHANNEL_RAW;
        const std::vector<uint8_t> cmd = links::disconnect(_handle);
        const bool sent = ::bind(fd, reinterpret_cast<sockaddr *>(&local), sizeof local) == 0 &&
                          ::write(fd, cmd.data(), cmd.size()) == static_cast<ssize_t>(cmd.size());
        ::close(fd);
        return sent;
    }

    // Whether a link to the scale at _address was up, and is now being ended.
    // False too when it is up and couldn't be ended.
    bool endLinkTo(const std::string &_address)
    {
        const auto addr = att::addressFromString(_address);
        if (!addr)
        {
            return false;
        }
        const auto handle = links::linkTo(kernelLinks(), *addr);
        if (!handle)
        {
            return false;
        }
        if (endLink(*handle))
        {
            return true;
        }
        if (!saidCantEnd_)
        {
            saidCantEnd_ = true;
            status("a link to the scale is still up, and this console isn't allowed to end it: "
                   "see console/pi/README.md, \"Without bluetoothd\"");
        }
        return false;
    }

    // Let go: the kernel should drop the link two seconds after the socket
    // closed. Now and then it doesn't (links.hpp), and the scale stays
    // connected, lit and sending weight to nobody. So the worker looks a few
    // times while it has nothing else to do, and ends what is still there.
    void endLeftover()
    {
        const auto now = std::chrono::steady_clock::now();
        if (!idle_)
        {
            idle_ = true;
            idleSince_ = now;
            lookedMs_ = -1;
        }
        const auto since =
            std::chrono::duration_cast<std::chrono::milliseconds>(now - idleSince_).count();
        const int sinceMs = static_cast<int>(std::min<long long>(since, 3600000));
        if (!links::lookDue(sinceMs, lookedMs_))
        {
            return;
        }
        lookedMs_ = sinceMs;
        if (endLinkTo(address_))
        {
            queue_.push({Event::Kind::Leftover, 0, "", 0.0});
        }
    }

    void setScanProblem(const std::string &_text)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        scanProblem_ = _text;
    }

    // Scans until the console stops asking, or a scan of the other kind is
    // wanted: actively for the list, reporting every compatible scale each
    // time it advertises, or passively to listen, reporting AirPods saying
    // their battery.
    void scan()
    {
        // Said before asking whether to scan, so a worker about to connect
        // either sees it and waits, or has already said so and is seen.
        scanOn_ = true;
        struct Clear
        {
            std::atomic<bool> &flag;
            ~Clear()
            {
                flag = false;
            }
        } clear{scanOn_};
        if (!scanAllowed())
        {
            return;
        }
        const bool forList = listScan();
        const int fd = ::socket(AF_BLUETOOTH, SOCK_RAW | SOCK_CLOEXEC, BTPROTO_HCI);
        if (fd < 0)
        {
            setScanProblem(std::string("Can't scan for scales: ") + std::strerror(errno));
            scanOn_ = false; // not scanning: don't hold up a connection meanwhile
            pause(1000);
            return;
        }
        sockaddr_hci local{};
        local.hci_family = AF_BLUETOOTH;
        local.hci_dev = 0; // hci0, the adapter the link uses too
        local.hci_channel = HCI_CHANNEL_RAW;
        // Only LE Meta events: that is where advertising reports come.
        hci_filter filter{};
        filter.type_mask = 1u << HCI_EVENT_PKT;
        filter.event_mask[EVT_LE_META_EVENT / 32] = 1u << (EVT_LE_META_EVENT % 32);
        const auto params = adv::setScanParameters(forList);
        const auto on = adv::setScanEnable(true);
        const auto off = adv::setScanEnable(false);
        auto put = [&](const std::vector<uint8_t> &_cmd)
        { return ::write(fd, _cmd.data(), _cmd.size()) == static_cast<ssize_t>(_cmd.size()); };
        // Off first: the parameters can't change while a scan is running, and
        // one may have been left on.
        if (::bind(fd, reinterpret_cast<sockaddr *>(&local), sizeof local) < 0 ||
            ::setsockopt(fd, SOL_HCI, HCI_FILTER, &filter, sizeof filter) < 0 || !put(off) ||
            !put(params) || !put(on))
        {
            setScanProblem(errno == EPERM
                               ? "This console isn't allowed to scan for scales: see "
                                 "console/pi/README.md, \"Choosing a scale\""
                               : std::string("Can't scan for scales: ") + std::strerror(errno));
            ::close(fd);
            scanOn_ = false;
            pause(1000);
            return;
        }
        setScanProblem("");
        if (forList && !held_)
        {
            status("looking for scales");
        }

        // A name and the services can come in different reports (the
        // advertisement and the scan response), so they are put together per
        // address before asking whether it is a scale.
        struct Seen
        {
            std::string name;
            std::vector<std::string> services;
        };
        std::map<std::string, Seen> seen;
        uint8_t buf[512];
        while (scanAllowed() && listScan() == forList)
        {
            pollfd p{fd, POLLIN, 0};
            if (::poll(&p, 1, 200) <= 0)
            {
                continue;
            }
            const ssize_t n = ::read(fd, buf, sizeof buf);
            // [packet type, event code, length, parameters...]
            if (n < 4 || buf[0] != HCI_EVENT_PKT || buf[1] != EVT_LE_META_EVENT)
            {
                continue;
            }
            for (const adv::Report &r : adv::parseReports(buf + 3, static_cast<std::size_t>(n) - 3))
            {
                heard(r);
                if (!forList)
                {
                    continue; // listening can go on for hours: nothing kept
                }
                Seen &s = seen[r.address];
                if (!r.name.empty())
                {
                    s.name = r.name;
                }
                s.services.insert(s.services.end(), r.services.begin(), r.services.end());
                if (s.services.size() > 16)
                {
                    s.services.resize(16); // the same ones, over and over
                }
                if (scaleModelFor(s.name, s.services) != nullptr)
                {
                    Event e{Event::Kind::Found, 0, s.name, 0.0};
                    e.id = r.address;
                    queue_.push(e);
                }
            }
        }
        put(off);
        ::close(fd);
    }

    // AirPods saying their battery, in Apple's manufacturer data (company
    // 0x004C, little-endian), become a Heard event.
    void heard(const adv::Report &_r)
    {
        const std::vector<uint8_t> &m = _r.manufacturer;
        if (!listening_ || m.size() <= 2 || m[0] != 0x4C || m[1] != 0x00 ||
            !decodePods(m.data() + 2, m.size() - 2))
        {
            return;
        }
        Event e{Event::Kind::Heard, 0, "", 0.0};
        e.bytes.assign(m.begin() + 2, m.end());
        queue_.push(e);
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
        for (int waited = 0; waited < CONNECT_TIMEOUT_MS && linkWanted(); waited += 200)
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

    // One PDU from the scale within _timeoutMs. False: nothing yet. Sets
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

    // Notifications, indications and the scale's own requests, which can arrive
    // at any time, including between a request and its response.
    void unsolicited(int _fd, const att::Pdu &_pdu)
    {
        if (auto n = att::parseNotification(_pdu.data(), _pdu.size()))
        {
            if (n->handle == weightHandle_ && model_ != nullptr)
            {
                if (const auto r = decodeScale(*model_, n->value.data(), n->value.size()))
                {
                    queue_.push({r->kind == ScaleReading::Kind::Weight ? Event::Kind::Weight
                                                                       : Event::Kind::Battery,
                                 r->value, "", 0.0});
                }
            }
            else if (n->handle == batteryHandle_)
            {
                if (const auto value = decodeLe(n->value.data(), n->value.size()))
                {
                    queue_.push({Event::Kind::Battery, *value, "", 0.0});
                }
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
            // Any other request: say so, or the scale would wait for an answer.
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
        for (int waited = 0; waited < REQUEST_TIMEOUT_MS && linkWanted() && !linkDown_;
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
        while (linkWanted() && !linkDown_)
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

    // Notifications if the characteristic gives them, indications if not.
    bool subscribe(int _fd, uint16_t _cccd, uint8_t _props)
    {
        const uint8_t how = (_props & PROP_NOTIFY) != 0 ? 0x01 : 0x02;
        const auto rsp = request(_fd, att::writeRequest(_cccd, {how, 0x00}), att::WRITE_RSP);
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
            return "the scale";
        }
        const std::size_t len = std::min<std::size_t>((*rsp)[1], rsp->size() - 2);
        return len > 2 ? std::string(rsp->begin() + 4, rsp->begin() + 2 + len) : "the scale";
    }

    // One connection, from connecting to losing it. Returns whether there was a
    // link to lose.
    bool session(const att::Address &_addr)
    {
        status("connecting to the scale at " + address_);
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
            if (!linkWanted())
            {
                // Let go in the middle of it. No second attempt as the other
                // kind of address: the kernel would start one for the console
                // to give up at once, and nothing went wrong to report.
                return false;
            }
        }
        if (fd < 0)
        {
            // Busy: a link to her already exists that isn't ours, and she
            // takes one. Usually bluetoothd adopted one we gave up on.
            status(
                busy
                    ? "the scale is held by a stale Bluetooth link: sudo hcitool ledc <handle from "
                      "hcitool con>, and see console/pi/README.md"
                    : "can't reach the scale at " + address_ + ": " + std::strerror(errno));
            return false;
        }
        linkDown_ = false;
        weightHandle_ = batteryHandle_ = 0;

        const std::string name = deviceName(fd);
        const auto all = discover(fd);
        std::vector<std::string> uuids;
        for (const auto &c : all)
        {
            uuids.push_back(uuidText(c));
        }
        model_ = scaleModelWith(uuids);
        uint16_t calHandle = 0;
        uint16_t commandHandle = 0;
        uint8_t weightProps = 0;
        uint8_t batteryProps = 0;
        uint8_t commandProps = 0;
        for (std::size_t i = 0; i < all.size(); ++i)
        {
            const auto &c = all[i];
            if (model_ != nullptr && sameUuid(uuids[i], model_->weightUuid))
            {
                weightHandle_ = c.valueHandle;
                weightProps = c.properties;
            }
            else if (model_ != nullptr && sameUuid(uuids[i], model_->calibrationUuid))
            {
                calHandle = c.valueHandle;
            }
            else if (model_ != nullptr && sameUuid(uuids[i], model_->commandUuid))
            {
                commandHandle = c.valueHandle;
                commandProps = c.properties;
            }
            else if (c.is16 && c.uuid16 == att::UUID_BATTERY_LEVEL)
            {
                batteryHandle_ = c.valueHandle;
                batteryProps = c.properties;
            }
        }

        if (weightHandle_ == 0)
        {
            status("connected, but it has no weight the console can read");
        }
        else
        {
            queue_.push({Event::Kind::Connected, 0, name, 0.0});
            if (model_->countsPerKg > 0)
            {
                queue_.push({Event::Kind::Calibration, model_->countsPerKg, "fixed", 0.0});
            }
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
                        subscribe(fd, c, batteryProps);
                    }
                }
            }
            const uint16_t cccd = cccdFor(fd, weightHandle_, all);
            if (cccd == 0 || !subscribe(fd, cccd, weightProps))
            {
                status("connected, but couldn't subscribe to the weight");
            }
            else if (commandHandle != 0 && !model_->start.empty())
            {
                att::Pdu start = att::writeRequest(commandHandle, model_->start);
                if ((commandProps & PROP_WRITE) != 0)
                {
                    request(fd, start, att::WRITE_RSP);
                }
                else
                {
                    start[0] = WRITE_CMD;
                    send(fd, start);
                }
            }
            held_ = true;
            while (linkWanted() && !linkDown_)
            {
                att::Pdu pdu;
                if (receive(fd, pdu, 200))
                {
                    unsolicited(fd, pdu);
                }
            }
            held_ = false;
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

    mutable std::mutex mutex_; // wanted_, rechosen_'s setting, scanProblem_
    std::string wanted_;       // the scale to connect to; empty: none chosen
    std::string scanProblem_;
    std::atomic<bool> rechosen_{false};
    std::atomic<bool> scanning_{false};
    std::atomic<bool> listening_{false};
    std::atomic<bool> connecting_{false}; // the worker is connecting, or about to
    std::atomic<bool> scanOn_{false};     // the scanner is scanning, or about to
    std::string address_;                 // worker thread only: the one it is on
    bool idle_ = false;                   // worker thread only: let go, nothing to do
    std::chrono::steady_clock::time_point idleSince_; // when that began
    int lookedMs_ = -1;        // its last look for a leftover link; -1: not yet
    bool saidCantEnd_ = false; // said once: it may not end a leftover link
    uint8_t preferredType_ = BDADDR_LE_RANDOM;
    std::atomic<bool> running_{true};
    std::atomic<bool> active_{true}; // false while the screen sleeps
    std::atomic<int> fd_{-1};
    bool linkDown_ = false;           // worker thread only
    std::atomic<bool> held_{false};   // the worker is in a link's receive loop
    std::atomic<bool> parked_{false}; // the worker is waiting for a scan to end
    std::thread scanner_;
    const ScaleModel *model_ = nullptr; // what the connected scale turned out to be
    uint16_t weightHandle_ = 0;
    uint16_t batteryHandle_ = 0;
    EventQueue queue_;
    std::thread worker_; // last: started once everything above exists
};

} // namespace

std::unique_ptr<Source> makeBleSource(const std::string &_address)
{
    return std::make_unique<LinuxBleSource>(_address);
}

} // namespace gina

#endif // __linux__
