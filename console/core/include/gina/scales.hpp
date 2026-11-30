#pragma once

/*
 * The scales the console can read, and the ones in range right now.
 *
 * A model is known by what it advertises: its service, or the start of its
 * name. Today there is one, the Gina; docs/scales.md lists the candidates
 * for a second. A new model needs a row here and a way to decode its weight
 * (the link reads the Gina's characteristics for now).
 *
 * FoundScales is the list behind the "which scale?" screen: what a scan has
 * turned up, in the order it turned up, so the list doesn't shuffle under
 * the marker; a scale not heard from for a while drops off it.
 */

#include <string>
#include <vector>

namespace gina
{

struct ScaleModel
{
    const char *id;          // "gina"
    const char *name;        // "Goat Story Gina"
    const char *namePrefix;  // advertised names start with this, in any case
    const char *serviceUuid; // the service it advertises, lower case
};

const std::vector<ScaleModel> &scaleModels();

// The model an advertisement is from, or nullptr when it is no scale the
// console knows: by one of its services, or else by its name.
const ScaleModel *scaleModelFor(const std::string &_name,
                                const std::vector<std::string> &_serviceUuids);

struct FoundScale
{
    std::string id;   // what the link connects by: an address, or the Mac's identifier
    std::string name; // as advertised ("GINA1379")
    const ScaleModel *model = nullptr;
    double seenAt = 0.0;
};

class FoundScales
{
public:
    // How long after its last advertisement a scale stays on the list.
    static constexpr double KEEP_S = 60.0;

    // A compatible scale advertised at _t. A name once known is kept when a
    // later advertisement comes without one.
    void found(const std::string &_id, const std::string &_name, const ScaleModel *_model,
               double _t);

    // The scales heard from within KEEP_S of _now, first found first.
    std::vector<FoundScale> list(double _now) const;

    void clear();

private:
    std::vector<FoundScale> scales_;
};

} // namespace gina
