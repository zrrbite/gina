#pragma once

#include <stdint.h>

#ifdef CONFIG_BT
int radio_start(void);
/* Sends it to whoever listens. Never waits for them. */
void radio_weight(const uint8_t message[13]);
int radio_connected(void);
#else
static inline int radio_start(void) { return 0; }
static inline void radio_weight(const uint8_t message[13]) { (void)message; }
static inline int radio_connected(void) { return 0; }
#endif
