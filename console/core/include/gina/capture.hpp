#pragma once

/*
 * Reading a capture written by tools/log_session.py, for replay.
 *
 *   wall_time,t_s,source,char,hex,uint_le
 *   14:01:06.970,3.028,notify,1522,40690000,26944
 */

#include <cstdint>
#include <string>
#include <vector>

namespace gina
{

struct CaptureEvent
{
    enum class Kind
    {
        Weight,      // 0x91341522
        Calibration, // 0x91341523
        Battery      // 0x2A19
    };
    double t = 0.0;
    Kind kind = Kind::Weight;
    uint32_t value = 0;
};

// The events a replay needs, in file order. Other rows (the header, 1524,
// 1525, disconnects) are skipped, as is any row that doesn't parse.
std::vector<CaptureEvent> parseCapture(const std::string &_csv);

} // namespace gina
