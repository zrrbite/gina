#include "gina/capture.hpp"

#include <cstdlib>
#include <sstream>

namespace gina
{

namespace
{

std::vector<std::string> fields(const std::string &_line)
{
    std::vector<std::string> out;
    std::string f;
    std::istringstream in(_line);
    while (std::getline(in, f, ','))
    {
        out.push_back(f);
    }
    if (!_line.empty() && _line.back() == ',')
    {
        out.emplace_back();
    }
    return out;
}

bool number(const std::string &_s, double &_out)
{
    if (_s.empty())
    {
        return false;
    }
    char *end = nullptr;
    _out = std::strtod(_s.c_str(), &end);
    return end != nullptr && (*end == '\0' || *end == '\r');
}

} // namespace

std::vector<CaptureEvent> parseCapture(const std::string &_csv)
{
    std::vector<CaptureEvent> out;
    std::istringstream in(_csv);
    std::string line;
    while (std::getline(in, line))
    {
        const auto f = fields(line);
        if (f.size() < 6)
        {
            continue;
        }
        CaptureEvent e;
        double value = 0;
        if (!number(f[1], e.t) || !number(f[5], value) || value < 0)
        {
            continue; // the header, or a row without a value
        }
        const std::string &source = f[2];
        const std::string &ch = f[3];
        if (ch == "1522" && source == "notify")
        {
            e.kind = CaptureEvent::Kind::Weight;
        }
        else if (ch == "1523")
        {
            e.kind = CaptureEvent::Kind::Calibration;
        }
        else if (ch == "battery")
        {
            e.kind = CaptureEvent::Kind::Battery;
        }
        else
        {
            continue;
        }
        e.value = static_cast<uint32_t>(value);
        out.push_back(e);
    }
    return out;
}

} // namespace gina
