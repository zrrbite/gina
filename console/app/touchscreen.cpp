#include "touchscreen.hpp"

#if defined(__linux__)

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace gina
{

namespace
{

constexpr std::size_t LONG_BITS = 8 * sizeof(unsigned long);

bool reportsTouch(int _fd)
{
    unsigned long keys[(KEY_MAX + LONG_BITS) / LONG_BITS] = {};
    if (::ioctl(_fd, EVIOCGBIT(EV_KEY, sizeof keys), keys) < 0)
    {
        return false;
    }
    return (keys[BTN_TOUCH / LONG_BITS] >> (BTN_TOUCH % LONG_BITS)) & 1UL;
}

std::string deviceName(int _fd)
{
    char name[256] = {};
    ::ioctl(_fd, EVIOCGNAME(sizeof name - 1), name);
    return name;
}

class EvdevTouchscreen : public Touchscreen
{
public:
    EvdevTouchscreen(int _fd, std::string _name) : fd_(_fd), name_(std::move(_name)) {}

    ~EvdevTouchscreen() override
    {
        ::close(fd_);
    }

    int taps() override
    {
        int n = 0;
        input_event ev;
        while (::read(fd_, &ev, sizeof ev) == static_cast<ssize_t>(sizeof ev))
        {
            if (ev.type == EV_KEY && ev.code == BTN_TOUCH)
            {
                if (ev.value == 1 && !down_)
                {
                    ++n;
                }
                down_ = ev.value != 0;
            }
        }
        return n;
    }

    const std::string &name() const override
    {
        return name_;
    }

private:
    int fd_;
    std::string name_;
    bool down_ = false;
};

} // namespace

std::unique_ptr<Touchscreen> openTouchscreen(const std::string &_device, std::string &_problem)
{
    _problem.clear();
    if (_device != "auto")
    {
        const int fd = ::open(_device.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0)
        {
            _problem = "can't open " + _device + ": " + std::strerror(errno);
            return nullptr;
        }
        return std::make_unique<EvdevTouchscreen>(fd, deviceName(fd));
    }
    bool deniedAny = false;
    for (int i = 0; i < 32; ++i)
    {
        const std::string path = "/dev/input/event" + std::to_string(i);
        const int fd = ::open(path.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0)
        {
            deniedAny = deniedAny || errno == EACCES;
            continue;
        }
        if (reportsTouch(fd))
        {
            return std::make_unique<EvdevTouchscreen>(fd, deviceName(fd));
        }
        ::close(fd);
    }
    _problem = deniedAny ? "no touchscreen readable under /dev/input (is this user in `input`?)"
                         : "no touchscreen under /dev/input";
    return nullptr;
}

} // namespace gina

#else

namespace gina
{

std::unique_ptr<Touchscreen> openTouchscreen(const std::string &, std::string &_problem)
{
    _problem.clear(); // no touchscreen here; mouse clicks stand in
    return nullptr;
}

} // namespace gina

#endif
