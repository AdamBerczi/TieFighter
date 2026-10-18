#ifndef TIE_KEYBOARD_FLIGHT_H
#define TIE_KEYBOARD_FLIGHT_H

#include <stdbool.h>
#include <stdint.h>

/* Synthesized commands use the same units as physical flight controls. */
void TieKeyboardFlight_SetActive(bool active);
bool TieKeyboardFlight_Active(void);
int16_t TieKeyboardFlight_Roll(void);
bool TieKeyboardFlight_RollHeld(void);
uint32_t TieKeyboardFlight_Throttle(uint16_t current, uint32_t delta_us, int percent_per_second);
void TieKeyboardFlight_ResetThrottle(void);

#endif
