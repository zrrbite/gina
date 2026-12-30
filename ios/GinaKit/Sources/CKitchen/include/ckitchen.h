#pragma once

/*
 * The console's kitchen code (console/kitchen, C++) as plain C, which Swift
 * can call. Text goes out into the caller's buffer of _size bytes, cut to
 * fit and always ended. A bake and a pizza are passed as the text of the
 * console's own files, so their format and limits are the console's.
 */

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C"
{
#endif

    // "12:30" left, rounded up; "2:41:00" from an hour.
    void ck_left(double _s, char *_out, size_t _size);
    // "45 min", "1 h 30 min".
    void ck_length(int _minutes, char *_out, size_t _size);
    // One press of - or +, as an arrow on the console.
    int ck_adjust_minutes(int _minutes, int _dir);
    // A title as the console writes it: upper case, 16 letters at most. Empty
    // if nothing is left of it.
    void ck_title(const char *_text, char *_out, size_t _size);

    // A recipe goes out as "<grams>\t<name>\n", an ingredient a line.

    // The bake: _bake is a file's text, or empty for the starting recipe.
    typedef struct
    {
        int flourG;
        int waterPct;
        int folds;
        bool underWay;
        int next; // the step to start next, -1 with no bake under way
    } ck_bake_info;
    ck_bake_info ck_bake_read(const char *_bake);
    void ck_bake_parts(const char *_bake, char *_out, size_t _size);
    void ck_bake_adjust(const char *_bake, int _flourDir, int _waterDir, char *_out, size_t _size);
    // The steps, 0 to ck_bake_steps() - 1; the last has no timer (0 minutes)
    // and ends the bake.
    int ck_bake_steps(void);
    void ck_bake_step_name(int _step, char *_out, size_t _size);
    int ck_bake_step_minutes(int _step);
    // Starts _step at _now (Unix seconds): the bake's new text, and its timer's
    // title, empty for the last step.
    void ck_bake_start(const char *_bake, int _step, double _now, char *_out, size_t _size,
                       char *_title, size_t _titleSize);
    // The timer titled _title was removed before it ended: a fold isn't counted.
    void ck_bake_removed(const char *_bake, const char *_title, double _now, char *_out,
                         size_t _size);
    // The timer titled _title rang at _at: the bake goes on to the step after.
    void ck_bake_ended(const char *_bake, const char *_title, double _at, char *_out, size_t _size);
    // Something was done with the bake at _now: it isn't forgotten.
    void ck_bake_touch(const char *_bake, double _now, char *_out, size_t _size);
    // Ends a bake nobody has touched for 12 hours, if none of its timers runs.
    void ck_bake_expire(const char *_bake, bool _running, double _now, char *_out, size_t _size);

    // The pizza: _pizza is a file's text, or empty for the starting dough.
    void ck_pizza_parts(const char *_pizza, char *_out, size_t _size);
    // Its lines to set: "<name>\t<value>\n" each.
    void ck_pizza_lines(const char *_pizza, char *_out, size_t _size);
    void ck_pizza_adjust(const char *_pizza, int _line, int _dir, char *_out, size_t _size);

#ifdef __cplusplus
}
#endif
