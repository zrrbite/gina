#include "ckitchen.h"

#include "kitchen/pizza.hpp"
#include "kitchen/sourdough.hpp"
#include "kitchen/timers.hpp"

#include <algorithm>
#include <cstring>
#include <string>

namespace
{

void give(const std::string &_text, char *_out, std::size_t _size)
{
    if (_out == nullptr || _size == 0)
    {
        return;
    }
    const std::size_t n = std::min(_text.size(), _size - 1);
    std::memcpy(_out, _text.data(), n);
    _out[n] = '\0';
}

std::string listed(const std::vector<kitchen::Part> &_parts)
{
    std::string out;
    for (const kitchen::Part &p : _parts)
    {
        out += p.grams + "\t" + p.name + "\n";
    }
    return out;
}

bool isStep(int _step)
{
    return _step >= 0 && _step < kitchen::BAKE_STEPS;
}

} // namespace

void ck_left(double _s, char *_out, size_t _size)
{
    give(kitchen::formatLeft(_s), _out, _size);
}

void ck_length(int _minutes, char *_out, size_t _size)
{
    give(kitchen::formatLength(_minutes), _out, _size);
}

int ck_adjust_minutes(int _minutes, int _dir)
{
    return kitchen::adjustMinutes(_minutes, _dir);
}

void ck_title(const char *_text, char *_out, size_t _size)
{
    give(kitchen::timerTitle(_text), _out, _size);
}

ck_bake_info ck_bake_read(const char *_bake)
{
    const kitchen::Bake b = kitchen::parseBake(_bake);
    return {b.flourG, b.waterPct, b.folds, b.next.has_value(),
            b.next ? static_cast<int>(*b.next) : -1};
}

void ck_bake_parts(const char *_bake, char *_out, size_t _size)
{
    const kitchen::Bake b = kitchen::parseBake(_bake);
    give(listed(kitchen::amountsParts(b.flourG, b.waterPct)), _out, _size);
}

void ck_bake_adjust(const char *_bake, int _flourDir, int _waterDir, char *_out, size_t _size)
{
    kitchen::Bake b = kitchen::parseBake(_bake);
    if (_flourDir != 0)
    {
        b.flourG = kitchen::adjustFlour(b.flourG, _flourDir);
    }
    if (_waterDir != 0)
    {
        b.waterPct = kitchen::adjustWater(b.waterPct, _waterDir);
    }
    give(kitchen::formatBake(b), _out, _size);
}

int ck_bake_steps(void)
{
    return kitchen::BAKE_STEPS;
}

void ck_bake_step_name(int _step, char *_out, size_t _size)
{
    give(isStep(_step) ? kitchen::stepName(static_cast<kitchen::BakeStep>(_step)) : "", _out,
         _size);
}

int ck_bake_step_minutes(int _step)
{
    return isStep(_step) ? kitchen::stepMinutes(static_cast<kitchen::BakeStep>(_step)) : 0;
}

void ck_bake_start(const char *_bake, int _step, double _now, char *_out, size_t _size,
                   char *_title, size_t _titleSize)
{
    kitchen::Bake b = kitchen::parseBake(_bake);
    std::string title;
    if (isStep(_step))
    {
        const auto step = static_cast<kitchen::BakeStep>(_step);
        if (kitchen::stepMinutes(step) > 0)
        {
            title = kitchen::startStep(b, step, _now);
        }
        else
        {
            kitchen::endBake(b);
        }
    }
    give(kitchen::formatBake(b), _out, _size);
    give(title, _title, _titleSize);
}

void ck_bake_removed(const char *_bake, const char *_title, double _now, char *_out, size_t _size)
{
    kitchen::Bake b = kitchen::parseBake(_bake);
    if (const auto step = kitchen::bakeStepOf(_title))
    {
        kitchen::stepRemoved(b, *step, _now);
    }
    give(kitchen::formatBake(b), _out, _size);
}

void ck_bake_ended(const char *_bake, const char *_title, double _at, char *_out, size_t _size)
{
    kitchen::Bake b = kitchen::parseBake(_bake);
    if (const auto step = kitchen::bakeStepOf(_title))
    {
        kitchen::stepEnded(b, *step, _at);
    }
    give(kitchen::formatBake(b), _out, _size);
}

void ck_bake_touch(const char *_bake, double _now, char *_out, size_t _size)
{
    kitchen::Bake b = kitchen::parseBake(_bake);
    b.lastAt = _now;
    give(kitchen::formatBake(b), _out, _size);
}

void ck_bake_expire(const char *_bake, bool _running, double _now, char *_out, size_t _size)
{
    kitchen::Bake b = kitchen::parseBake(_bake);
    kitchen::expireBake(b, _running, _now);
    give(kitchen::formatBake(b), _out, _size);
}

void ck_pizza_parts(const char *_pizza, char *_out, size_t _size)
{
    give(listed(kitchen::pizzaParts(kitchen::parsePizza(_pizza))), _out, _size);
}

void ck_pizza_lines(const char *_pizza, char *_out, size_t _size)
{
    const kitchen::Pizza p = kitchen::parsePizza(_pizza);
    std::string out;
    for (const kitchen::PizzaLine line : kitchen::pizzaLines(p))
    {
        switch (line)
        {
        case kitchen::PizzaLine::Balls:
            out += "BALLS\t" + std::to_string(p.balls);
            break;
        case kitchen::PizzaLine::Weight:
            out += "EACH\t" + std::to_string(p.ballG) + " g";
            break;
        case kitchen::PizzaLine::Water:
            out += "WATER\t" + std::to_string(p.waterPct) + " %";
            break;
        case kitchen::PizzaLine::Rising:
            out += "RISING\t" + kitchen::risingName(p.rising);
            break;
        case kitchen::PizzaLine::Sourdough:
            out += "SOURDOUGH\t" + kitchen::shareText(kitchen::sourdoughOf(p), 0) + " %";
            break;
        case kitchen::PizzaLine::DryYeast:
            out += "DRY YEAST\t" + kitchen::shareText(kitchen::dryYeastOf(p), 2) + " %";
            break;
        case kitchen::PizzaLine::Salt:
            out += "SALT\t" + kitchen::shareText(p.saltShare, 1) + " %";
            break;
        }
        out += "\n";
    }
    give(out, _out, _size);
}

void ck_pizza_adjust(const char *_pizza, int _line, int _dir, char *_out, size_t _size)
{
    kitchen::Pizza p = kitchen::parsePizza(_pizza);
    kitchen::adjustPizza(p, _line, _dir);
    give(kitchen::formatPizza(p), _out, _size);
}
