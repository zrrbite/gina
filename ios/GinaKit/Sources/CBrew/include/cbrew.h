#pragma once

/*
 * The console's brewing code (console/core, C++) as plain C, which Swift can
 * call: one Gina's bytes in, what a brew screen shows out. Time is passed in,
 * in seconds on any clock that keeps going.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

    typedef struct cb_brew cb_brew;

    typedef enum
    {
        CB_NO_READING,
        CB_WEIGHING_COFFEE,
        CB_READY, // the dose is locked: pour
        CB_BREWING,
        CB_DONE
    } cb_phase;

    typedef struct
    {
        cb_phase phase;
        double netG;   // since the tare
        double doseG;  // below 0: none
        double waterG; // since the dose
        double targetG;
        double doseMinG; // what the size asks for
        double doseMaxG;
        double elapsedS;
        double pouredS;   // when the water was all in; below 0: not yet
        double pourFromS; // the window to have it all in; 0 and 0: no goal
        double pourToS;
        int zone;         // -1 under the target, 0 on it, 1 over
        int battery;      // percent; below 0: not known yet
        int step;         // of the profile; its step count when all are done
        bool waitsForTap; // the step ends when you say so, not on a reading
        bool abandoned;   // ended by nobody coming back to it
        double quietS;    // since the weight moved or a button was pressed
    } cb_look;

    cb_brew *cb_new(double _now);
    void cb_free(cb_brew *_b);

    // The sizes a brew comes in, 0 to cb_sizes() - 1; the last is by ratio.
    int cb_sizes(void);
    double cb_size_water(int _size);
    void cb_choose(cb_brew *_b, int _size, double _now);

    // The recipes with steps, 0 to cb_profiles() - 1. Texts go into _out,
    // cut to _size, the end included.
    int cb_profiles(void);
    void cb_profile_name(int _profile, char *_out, size_t _size);
    int cb_steps(int _profile);
    void cb_step(int _profile, int _step, char *_out, size_t _size);
    // One of them, or -1 for a free brew of the size chosen.
    void cb_choose_profile(cb_brew *_b, int _profile, double _now);
    // "Done", for a step that waits for it.
    void cb_confirm(cb_brew *_b, double _now);

    // Which scale the bytes come from, by the UUID of its weight characteristic;
    // the Gina until told otherwise. False for one the console can't read.
    bool cb_scale(cb_brew *_b, const char *_weightUuid);
    // The scale's own bytes. False for bytes that aren't a value of its.
    bool cb_weight(cb_brew *_b, const uint8_t *_data, size_t _n, double _now);
    bool cb_calibration(cb_brew *_b, const uint8_t *_data, size_t _n);
    void cb_battery(cb_brew *_b, int _percent, bool _read, double _now);
    // The link is gone: what came before it doesn't vote on what comes after.
    void cb_lost(cb_brew *_b);

    void cb_tare(cb_brew *_b, double _now);
    // "The coffee's in": locks it, or zeroes with the coffee already on.
    void cb_coffee_in(cb_brew *_b, double _now);
    void cb_stop(cb_brew *_b, double _now);

    // Call now and then: gives up on a brew nobody came back to.
    cb_look cb_see(cb_brew *_b, double _now);

    // The brew that has just finished, as a line of the console's brews.csv;
    // false when there is none. Each is handed over once. _when is the local
    // time, "2026-11-28 16:50".
    bool cb_take_record(cb_brew *_b, const char *_when, char *_out, size_t _size);

    typedef struct
    {
        char when[24];
        char profile[48]; // empty: a free brew
        double doseG;     // below 0: not weighed
        double waterG;
        double seconds; // below 0: nobody marked its end
        double pouredS; // below 0: never all in
        int onTime;     // 1 yes, 0 no, -1 no goal
    } cb_record;
    // One line of the file; false for one that isn't a brew.
    bool cb_read_record(const char *_line, cb_record *_out);
    void cb_header(char *_out, size_t _size);

    typedef struct
    {
        int brews;
        int onTime;
        int streak;
        int bestStreak;
        double closestS; // below 0: none
    } cb_stats;
    cb_stats cb_count(const char *_csv);

#ifdef __cplusplus
}
#endif
