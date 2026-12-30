#include "kitchen/doughs.hpp"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdlib>

namespace kitchen
{

namespace
{

std::vector<std::string> split(const std::string &_s, char _by)
{
    std::vector<std::string> out;
    for (std::size_t from = 0;;)
    {
        const std::size_t at = _s.find(_by, from);
        out.push_back(_s.substr(from, at == std::string::npos ? at : at - from));
        if (at == std::string::npos)
        {
            return out;
        }
        from = at + 1;
    }
}

// The whole of _field as a number from _min to _max, or false.
bool number(const std::string &_field, double _min, double _max, double &_out)
{
    if (_field.empty())
    {
        return false;
    }
    char *end = nullptr;
    errno = 0;
    _out = std::strtod(_field.c_str(), &end);
    return errno == 0 && end == _field.c_str() + _field.size() && std::isfinite(_out) &&
           _out >= _min && _out <= _max;
}

bool whole(const std::string &_field, int _min, int _max, int &_out)
{
    double d = 0.0;
    if (!number(_field, _min, _max, d) || d != std::floor(d))
    {
        return false;
    }
    _out = static_cast<int>(d);
    return true;
}

} // namespace

std::optional<Doughs> parseDoughs(const std::string &_out)
{
    const std::vector<std::string> lines = split(_out, '\n');
    const std::vector<std::string> head = split(lines.front(), '\t');
    Doughs d;
    constexpr int MANY = 100000;
    if (head.size() != 4 || head[0] != "doughs" || !whole(head[1], 0, MANY, d.now) ||
        !whole(head[2], 0, MANY, d.waiting) || !whole(head[3], 0, MANY, d.bakes))
    {
        return std::nullopt;
    }
    for (std::size_t i = 1; i < lines.size(); ++i)
    {
        const std::vector<std::string> f = split(lines[i], '\t');
        const std::string &what = f[0];
        if (what == "dough" && f.size() == 4)
        {
            Dough dough;
            dough.stage = f[1] == "now"       ? Dough::Stage::Now
                          : f[1] == "waiting" ? Dough::Stage::Waiting
                                              : Dough::Stage::Bakes;
            dough.name = f[2];
            dough.label = f[3];
            d.all.push_back(dough);
            continue;
        }
        if (d.all.empty())
        {
            continue;
        }
        Dough &dough = d.all.back();
        if (what == "title" && f.size() == 2)
        {
            dough.title = f[1];
        }
        else if (what == "sub" && f.size() == 2)
        {
            dough.sub = f[1];
        }
        else if (what == "step" && f.size() == 2)
        {
            dough.step = f[1];
        }
        else if (what == "bulk" && f.size() == 3)
        {
            if (whole(f[1], 0, 100, dough.bulkPct))
            {
                dough.bulkText = f[2];
            }
        }
        else if (what == "graph" && f.size() == 4)
        {
            double low = 0.0;
            double high = 0.0;
            const std::vector<std::string> values = split(f[3], ',');
            if (!number(f[1], -50.0, 100.0, low) || !number(f[2], -50.0, 100.0, high) ||
                low >= high || values.size() > static_cast<std::size_t>(DOUGH_COLS_MAX))
            {
                continue;
            }
            std::vector<std::optional<Dough::Reading>> temps;
            bool ok = true;
            for (const std::string &v : values)
            {
                // "24.10~26.30", or one number for both.
                const std::vector<std::string> ends = split(v, '~');
                Dough::Reading r;
                if (v == "-")
                {
                    temps.push_back(std::nullopt);
                }
                else if (ends.size() <= 2 && number(ends.front(), -50.0, 100.0, r.coldest) &&
                         number(ends.back(), -50.0, 100.0, r.warmest) && r.coldest <= r.warmest)
                {
                    temps.push_back(r);
                }
                else
                {
                    ok = false;
                }
            }
            if (ok)
            {
                dough.low = low;
                dough.high = high;
                dough.temps = temps;
            }
        }
        else if (what == "mark" && f.size() == 5)
        {
            Dough::Mark m;
            if (whole(f[1], 0, DOUGH_COLS_MAX - 1, m.col) &&
                whole(f[2], 0, DOUGH_COLS_MAX - 1, m.left) && !f[3].empty())
            {
                m.text = f[3];
                m.kind = f[4] == "now"      ? Dough::Mark::Kind::Now
                         : f[4] == "fridge" ? Dough::Mark::Kind::Fridge
                         : f[4] == "next"   ? Dough::Mark::Kind::Next
                                            : Dough::Mark::Kind::Done;
                dough.marks.push_back(m);
            }
        }
        else if (what == "hour" && f.size() == 3)
        {
            Dough::Hour h;
            if (whole(f[1], 0, DOUGH_COLS_MAX - 1, h.left) && !f[2].empty())
            {
                h.text = f[2];
                dough.hours.push_back(h);
            }
        }
        else if (what == "fact" && f.size() == 3)
        {
            dough.facts.push_back({f[1], f[2]});
        }
    }
    return d;
}

std::string stageName(Dough::Stage _s)
{
    return _s == Dough::Stage::Now ? "NOW" : _s == Dough::Stage::Waiting ? "WAITING" : "BAKES";
}

std::string doughsLine(const Doughs &_d)
{
    if (_d.now + _d.waiting + _d.bakes == 0)
    {
        return "no doughs yet";
    }
    const std::string dot = " \xC2\xB7 ";
    return std::to_string(_d.now) + " now" + dot + std::to_string(_d.waiting) + " waiting" + dot +
           std::to_string(_d.bakes) + (_d.bakes == 1 ? " bake" : " bakes");
}

DoughSpan doughSpan(const Dough &_d)
{
    double lowest = _d.low;
    double highest = _d.high;
    for (const std::optional<Dough::Reading> &t : _d.temps)
    {
        if (t)
        {
            lowest = std::min(lowest, t->coldest);
            highest = std::max(highest, t->warmest);
        }
    }
    // The top is the range's own, so that the range fills the graph. It
    // goes higher, with room, only where a reading shows as over the range:
    // to a tenth, as the phone judges it.
    const bool over = std::round(highest * 10.0) / 10.0 > _d.high;
    return {std::floor(lowest) - 1.0, over ? std::ceil(highest + 0.5) : _d.high};
}

int doughHalf(double _celsius, const DoughSpan &_span, int _halves)
{
    if (_halves <= 1 || _span.top <= _span.bottom)
    {
        return 0;
    }
    const double share = (_span.top - _celsius) / (_span.top - _span.bottom);
    return std::clamp(static_cast<int>(std::lround(share * (_halves - 1))), 0, _halves - 1);
}

} // namespace kitchen
