#pragma once

#include <stdint.h>

enum heard { READING, SILENT, STUCK };

int amplifier_start(void);
/* Waits for the next of its 80 readings a second. */
enum heard amplifier_read(int32_t *v);
