/*
 * Reading tools/log_session.py's CSV for replay. The rows are real ones from
 * captures/2026-11-28-handson.csv.
 */

#include "check.hpp"
#include "gina/capture.hpp"

using Kind = gina::CaptureEvent::Kind;

static const char *const CSV = "wall_time,t_s,source,char,hex,uint_le\n"
                               "14:01:06.969,3.028,read,battery,64,100\n"
                               "14:01:06.970,3.029,notify,1522,40690000,26944\n"
                               "14:01:07.013,3.072,read,1523,e0540000,21728\n"
                               "14:01:07.059,3.118,read,1524,00,0\n"
                               "14:01:07.106,3.165,read,1525,00,0\n"
                               "14:02:05.964,62.023,notify,battery,61,97\n"
                               "garbage line\n"
                               "14:06:08.405,304.461,event,disconnect,,\n";

static void testTheEventsAReplayNeeds()
{
    const auto ev = gina::parseCapture(CSV);
    CHECK(ev.size() == 4);
    CHECK(ev[0].kind == Kind::Battery && ev[0].value == 100);
    CHECK(ev[1].kind == Kind::Weight && ev[1].value == 26944);
    NEAR(ev[1].t, 3.029, 1e-9);
    CHECK(ev[2].kind == Kind::Calibration && ev[2].value == 21728);
    CHECK(ev[3].kind == Kind::Battery && ev[3].value == 97);
}

static void testNothingParsesToNothing()
{
    CHECK(gina::parseCapture("").empty());
    CHECK(gina::parseCapture("wall_time,t_s,source,char,hex,uint_le\n").empty());
}

int main()
{
    testTheEventsAReplayNeeds();
    testNothingParsesToNothing();
    return ginatest::summary("capture");
}
