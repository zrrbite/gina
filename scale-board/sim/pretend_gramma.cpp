/*
 * A Gramma to connect to: the simulated scale, the brew of brew.hpp on it,
 * and her Bluetooth table as scale-board/access.md has it, on a local socket
 * in place of the air (bluetooth_shim.c). In real time, since gina-console is.
 *
 *   pretend_gramma <socket> [--loss 0.3] [--block 60:0.6]... [--timeout 0.42]
 *                  [--interval 0.045] [--asleep-until S] [--for S]
 *
 * Prints what happens, and the weight on the platform, a line each:
 * "<seconds> <what>".
 */

#include "brew.hpp"
#include "gramma.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <poll.h>
#include <string>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <vector>

namespace
{

using Bytes = std::vector<uint8_t>;

// "47d4xxxx-99aa-4f88-926c-dbf4d93e78b8" as sent: last byte first.
Bytes own(uint16_t _x)
{
    return {0xb8,
            0x78,
            0x3e,
            0xd9,
            0xf4,
            0xdb,
            0x6c,
            0x92,
            0x88,
            0x4f,
            0xaa,
            0x99,
            static_cast<uint8_t>(_x),
            static_cast<uint8_t>(_x >> 8),
            0xd4,
            0x47};
}

Bytes small(uint16_t _x)
{
    return {static_cast<uint8_t>(_x), static_cast<uint8_t>(_x >> 8)};
}

struct Attribute
{
    Bytes type;
    Bytes value;
    bool paired = false; // refused without pairing
};

constexpr uint16_t WEIGHT = 15, WEIGHT_CCC = 16;

// Handle 1 is the first. Properties: 02 read, 08 write, 10 notify.
std::vector<Attribute> table()
{
    std::vector<Attribute> t;
    auto service = [&](const Bytes &_uuid) { t.push_back({small(0x2800), _uuid}); };
    auto value = [&](const Bytes &_uuid, uint8_t _props, const Bytes &_v, bool _paired = false)
    {
        Bytes decl = {_props};
        const Bytes handle = small(static_cast<uint16_t>(t.size() + 2));
        decl.insert(decl.end(), handle.begin(), handle.end());
        decl.insert(decl.end(), _uuid.begin(), _uuid.end());
        t.push_back({small(0x2803), decl});
        t.push_back({_uuid, _v, _paired});
        if (_props & 0x10)
        {
            t.push_back({small(0x2902), {0, 0}, _paired});
        }
    };
    auto text = [](const char *_s) { return Bytes(_s, _s + std::strlen(_s)); };
    service(small(0x1800));
    value(small(0x2A00), 0x02, text("Gramma"));
    service(small(0x180F));
    value(small(0x2A19), 0x12, {82});
    service(small(0x180A));
    value(small(0x2A24), 0x02, text("draft 3"));
    value(small(0x2A26), 0x02, text("sim"));
    service(own(1));
    value(own(2), 0x12, Bytes(13, 0));
    value(own(3), 0x08, {}, true);
    value(own(4), 0x12, {1, 0, 0, 0});
    value(own(5), 0x0A, {}, true);
    value(own(6), 0x10, {}, true);
    return t;
}

struct Peer
{
    int fd = -1;
    bool up = false;
    bool subscribed = false;
    double lastGood = 0.0;
    double next = 0.0;
    std::vector<Bytes> out;  // waiting for the next meeting
    std::size_t weights = 0; // of those, weights
};

Bytes refuse(uint8_t _op, uint16_t _h, uint8_t _why)
{
    return {0x01, _op, static_cast<uint8_t>(_h), static_cast<uint8_t>(_h >> 8), _why};
}

// The answer to one request, by the Attribute Protocol, at an MTU of 23.
Bytes answer(std::vector<Attribute> &_t, Peer &_p, const Bytes &_q)
{
    auto u16 = [&](std::size_t _i)
    { return static_cast<uint16_t>(_i + 1 < _q.size() ? _q[_i] | _q[_i + 1] << 8 : 0); };
    const uint8_t op = _q[0];
    const uint16_t h = u16(1);
    const bool is = h >= 1 && h <= _t.size();
    switch (op)
    {
    case 0x02:
        return {0x03, 23, 0};
    case 0x04: // descriptors
    {
        Bytes r = {0x05, 1};
        for (uint16_t i = h; i <= u16(3) && i <= _t.size() && r.size() <= 19; ++i)
        {
            const Attribute &a = _t[i - 1u];
            if (a.type.size() != 2)
            {
                break;
            }
            r.insert(r.end(),
                     {static_cast<uint8_t>(i), static_cast<uint8_t>(i >> 8), a.type[0], a.type[1]});
        }
        return r.size() > 2 ? r : refuse(op, h, 0x0A);
    }
    case 0x08: // by type
    {
        Bytes r = {0x09, 0};
        for (uint16_t i = h; i <= u16(3) && i <= _t.size(); ++i)
        {
            const Attribute &a = _t[i - 1u];
            const std::size_t n = std::min<std::size_t>(a.value.size(), 19) + 2;
            if (a.type != Bytes(_q.begin() + 5, _q.end()))
            {
                continue;
            }
            if ((r[1] != 0 && r[1] != n) || r.size() + n > 23)
            {
                break;
            }
            r[1] = static_cast<uint8_t>(n);
            r.insert(r.end(), {static_cast<uint8_t>(i), static_cast<uint8_t>(i >> 8)});
            r.insert(r.end(), a.value.begin(), a.value.begin() + static_cast<long>(n - 2));
        }
        return r[1] != 0 ? r : refuse(op, h, 0x0A);
    }
    case 0x0A:
    {
        if (!is || _t[h - 1u].paired)
        {
            return refuse(op, h, is ? 0x05 : 0x01);
        }
        Bytes r = {0x0B};
        r.insert(r.end(), _t[h - 1u].value.begin(), _t[h - 1u].value.end());
        return r;
    }
    case 0x12:
        if (!is || _t[h - 1u].paired)
        {
            return refuse(op, h, is ? 0x05 : 0x01);
        }
        if (h == WEIGHT_CCC)
        {
            _p.subscribed = _q.size() > 3 && (_q[3] & 1) != 0;
        }
        return {0x13};
    default:
        return refuse(op, 0, 0x06);
    }
}

} // namespace

int main(int _argc, char **_argv)
{
    double loss = 0.0, timeout = 0.42, interval = 0.045, asleepUntil = 0.0, runFor = 180.0;
    std::vector<std::pair<double, double>> blocks;
    for (int i = 2; i + 1 < _argc; i += 2)
    {
        const std::string a = _argv[i];
        char *rest = nullptr;
        const double v = std::strtod(_argv[i + 1], &rest);
        if (a == "--loss")
        {
            loss = v;
        }
        else if (a == "--timeout")
        {
            timeout = v;
        }
        else if (a == "--interval")
        {
            interval = v;
        }
        else if (a == "--asleep-until")
        {
            asleepUntil = v;
        }
        else if (a == "--for")
        {
            runFor = v;
        }
        else if (a == "--block" && *rest == ':')
        {
            blocks.emplace_back(v, v + std::strtod(rest + 1, nullptr));
        }
        else
        {
            std::fprintf(stderr, "pretend_gramma: what is %s?\n", a.c_str());
            return 2;
        }
    }
    if (_argc < 2)
    {
        std::fprintf(stderr, "pretend_gramma <socket> [options, see the source]\n");
        return 2;
    }
    const int door = ::socket(AF_UNIX, SOCK_SEQPACKET | SOCK_NONBLOCK, 0);
    sockaddr_un at{};
    at.sun_family = AF_UNIX;
    std::strncpy(at.sun_path, _argv[1], sizeof at.sun_path - 1);
    ::unlink(_argv[1]);
    if (::bind(door, reinterpret_cast<sockaddr *>(&at), sizeof at) < 0 || ::listen(door, 8) < 0)
    {
        std::perror("pretend_gramma");
        return 1;
    }

    auto attributes = table();
    sim::Gramma gramma;
    std::vector<Peer> peers;
    std::mt19937 rng(7);
    std::uniform_real_distribution<double> uniform(0.0, 1.0);
    double said = -1.0;
    const auto t0 = std::chrono::steady_clock::now();
    for (;;)
    {
        const double t =
            std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        if (t > runFor)
        {
            return 0;
        }
        const bool blocked = std::any_of(blocks.begin(), blocks.end(), [&](const auto &_b)
                                         { return t >= _b.first && t < _b.second; });
        while (gramma.now() < t)
        {
            gramma.load(sim::brewG(gramma.now()));
            gramma.splash(sim::pouring(gramma.now()) ? sim::SPLASH_G : 0.0);
            if (const auto r = gramma.step())
            {
                attributes[WEIGHT - 1].value.assign(r->bytes.begin(), r->bytes.end());
                for (Peer &p : peers)
                {
                    if (p.subscribed && p.weights < 3)
                    {
                        Bytes n = {0x1B, WEIGHT, 0};
                        n.insert(n.end(), r->bytes.begin(), r->bytes.end());
                        p.out.push_back(n);
                        ++p.weights;
                    }
                }
            }
        }
        if (t - said >= 0.1)
        {
            said = t;
            std::printf("%.2f on %.2f\n", t, sim::brewG(t));
        }
        if (const int fd = ::accept4(door, nullptr, nullptr, SOCK_NONBLOCK); fd >= 0)
        {
            Peer p;
            p.fd = fd;
            peers.push_back(p);
        }
        for (Peer &p : peers)
        {
            if (!p.up)
            {
                uint8_t b;
                if (::recv(p.fd, &b, 1, 0) == 0) // gave up
                {
                    ::close(p.fd);
                    p.fd = -1;
                }
                else if (t >= asleepUntil && !blocked)
                {
                    const uint8_t yes = 1;
                    ::send(p.fd, &yes, 1, MSG_NOSIGNAL);
                    p.up = true;
                    p.lastGood = p.next = t;
                    std::printf("%.2f connected\n", t);
                }
                continue;
            }
            if (t < p.next)
            {
                continue;
            }
            p.next += interval;
            if (blocked || uniform(rng) < loss)
            {
                if (t - p.lastGood > timeout)
                {
                    std::printf("%.2f lost\n", t);
                    ::close(p.fd);
                    p.fd = -1;
                }
                continue;
            }
            p.lastGood = t;
            for (const Bytes &b : p.out)
            {
                ::send(p.fd, b.data(), b.size(), MSG_NOSIGNAL);
            }
            p.out.clear();
            p.weights = 0;
            Bytes q(64);
            const ssize_t n = ::recv(p.fd, q.data(), q.size(), 0);
            if (n == 0)
            {
                std::printf("%.2f let go\n", t);
                ::close(p.fd);
                p.fd = -1;
            }
            else if (n > 0)
            {
                q.resize(static_cast<std::size_t>(n));
                const Bytes a = answer(attributes, p, q);
                if (a[0] == 0x01 && a[4] == 0x05)
                {
                    std::printf("%.2f refused a request that needs pairing\n", t);
                }
                p.out.push_back(a);
            }
        }
        peers.erase(
            std::remove_if(peers.begin(), peers.end(), [](const Peer &_p) { return _p.fd < 0; }),
            peers.end());
        std::fflush(stdout);
        ::usleep(2000);
    }
}
