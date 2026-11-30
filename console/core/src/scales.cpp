#include "gina/scales.hpp"

#include <algorithm>
#include <cctype>
#include <iterator>

namespace gina
{

namespace
{

std::string lower(std::string _s)
{
    for (char &c : _s)
    {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return _s;
}

} // namespace

const std::vector<ScaleModel> &scaleModels()
{
    static const std::vector<ScaleModel> models = {
        {"gina", "Goat Story Gina", "gina", "91341521-bac2-42d9-bbb3-942f7a10976c"},
    };
    return models;
}

const ScaleModel *scaleModelFor(const std::string &_name,
                                const std::vector<std::string> &_serviceUuids)
{
    const std::string name = lower(_name);
    for (const ScaleModel &m : scaleModels())
    {
        for (const std::string &uuid : _serviceUuids)
        {
            if (lower(uuid) == m.serviceUuid)
            {
                return &m;
            }
        }
        if (name.rfind(m.namePrefix, 0) == 0)
        {
            return &m;
        }
    }
    return nullptr;
}

void FoundScales::found(const std::string &_id, const std::string &_name, const ScaleModel *_model,
                        double _t)
{
    for (FoundScale &s : scales_)
    {
        if (s.id == _id)
        {
            if (!_name.empty())
            {
                s.name = _name;
            }
            if (_model != nullptr)
            {
                s.model = _model;
            }
            s.seenAt = _t;
            return;
        }
    }
    scales_.push_back({_id, _name, _model, _t});
}

std::vector<FoundScale> FoundScales::list(double _now) const
{
    std::vector<FoundScale> out;
    std::copy_if(scales_.begin(), scales_.end(), std::back_inserter(out),
                 [&](const FoundScale &_s) { return _now - _s.seenAt <= KEEP_S + 1e-9; });
    return out;
}

void FoundScales::clear()
{
    scales_.clear();
}

} // namespace gina
