#include "tie_runtime/input/keyboard_flight.h"
#include "tie_runtime/input/keyboard_mapping.h"

static bool flight_active;
static int64_t throttle_remainder;

void TieKeyboardFlight_ResetThrottle(void) { throttle_remainder = 0; }

void TieKeyboardFlight_SetActive(bool active) {
	if (flight_active != active)
		TieKeyboardFlight_ResetThrottle();
	flight_active = active;
}

bool TieKeyboardFlight_Active(void) { return flight_active; }

bool TieKeyboardFlight_RollHeld(void) {
	return flight_active && (TieKeyboardMapping_Held(TIE_INPUT_ACTION_FLIGHT_ROLL_LEFT) ||
							 TieKeyboardMapping_Held(TIE_INPUT_ACTION_FLIGHT_ROLL_RIGHT));
}

int16_t TieKeyboardFlight_Roll(void) {
	if (!flight_active)
		return 0;
	return 120 * 127 *
		   ((int)TieKeyboardMapping_Held(TIE_INPUT_ACTION_FLIGHT_ROLL_RIGHT) -
			(int)TieKeyboardMapping_Held(TIE_INPUT_ACTION_FLIGHT_ROLL_LEFT));
}

uint32_t TieKeyboardFlight_Throttle(uint16_t current, uint32_t delta_us, int percent_per_second) {
	const int direction = (int)TieKeyboardMapping_Held(TIE_INPUT_ACTION_FLIGHT_THROTTLE_UP) -
						  (int)TieKeyboardMapping_Held(TIE_INPUT_ACTION_FLIGHT_THROTTLE_DOWN);
	if (!flight_active || !direction || percent_per_second < 1 || percent_per_second > 100) {
		TieKeyboardFlight_ResetThrottle();
		return UINT32_MAX;
	}
	/* Integrate admitted simulation time, never host/render frame count. Carry
	 * sub-unit travel so unlocked frame rates cannot lose small increments.
	 * Start from the engine's current setting on every sample: presets, speed
	 * matching and physical throttles remain authoritative between samples. */
	const int64_t numerator =
		throttle_remainder + (int64_t)direction * percent_per_second * UINT16_MAX * delta_us;
	const int64_t denominator = 100000000;
	int64_t next = current + numerator / denominator;
	throttle_remainder = numerator % denominator;
	if ((next <= 0 && direction < 0) || (next >= UINT16_MAX && direction > 0)) {
		next = next <= 0 ? 0 : UINT16_MAX;
		TieKeyboardFlight_ResetThrottle();
	}
	return (uint32_t)next;
}
