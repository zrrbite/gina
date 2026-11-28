/*
 * The live source off macOS, until the BlueZ backend exists (see
 * docs/superpowers/specs/2026-11-28-touch-console-design.md, "Running on the
 * Pi"). It says so once on the status line; --demo and --replay work in full.
 */

#include "source.hpp"

namespace gina
{

namespace
{

class NoBleSource : public Source
{
public:
    std::vector<Event> poll(double _now) override
    {
        if (said_)
        {
            return {};
        }
        said_ = true;
        return {{Event::Kind::Status, 0, "no Bluetooth on this platform yet: try --demo", _now}};
    }

private:
    bool said_ = false;
};

} // namespace

std::unique_ptr<Source> makeBleSource()
{
    return std::make_unique<NoBleSource>();
}

} // namespace gina
