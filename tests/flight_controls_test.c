/* Exercise production adapters and FEINPUT with a headless host. No game data,
 * SDL window, physical controller or GPU is required. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "aeron/aeron.h"
#include "tie/tie.h"
#include "tie/feinput.h"
#include "tie_runtime/input/input.h"
#include "tie_runtime/input/keyboard_flight.h"
#include "tie_runtime/input/keyboard_mapping.h"
#include "tie_runtime/input/mouse_flight.h"
#include "tie_runtime/input/controller_mapping.h"
#include "tie_runtime/hooks/axis_input.h"
#include "tie_runtime/snapshot/snapshot.h"
#include "tie_runtime/runtime/replay_format.h"

static AeronInputSnapshot host;
static TieSnapshot snapshot;
static bool paused;
static bool controller_throttle;
static uint16_t throttle_position;
int16_t mouseflag, joystickflag, joystickx, joysticky, joybuttons, mousebuttons;
int16_t keypress, deltamx, deltamy, inputbuttons, inputkey, inputdeltax, inputdeltay;

const AeronInputSnapshot* Aeron_InputSnapshot(void) { return &host; }
const TieSnapshot* TieSnapshot_Current(void) { return &snapshot; }
bool TieFlightPause_IsActive(void) { return paused; }
int Aeron_SetRelativeMouseMode(int enabled) {
	(void)enabled;
	return true;
}
int Aeron_SetHostCursorVisible(int enabled) {
	(void)enabled;
	return true;
}
int Aeron_WarpMouseLogical(int x, int y) {
	(void)x;
	(void)y;
	return true;
}
const TieFramebuffer* TieClassicFramebuffer_Current(void) { return NULL; }
int TieControllerMapping_Present(void) { return 0; }
void TieControllerMapping_Update(const AeronInputSnapshot* in) { (void)in; }
bool TieControllerMapping_ThrottleSample(uint16_t* position, uint32_t* generation) {
	*position = throttle_position;
	*generation = 1;
	return controller_throttle;
}
const char* AeronKey_Name(AeronKey key) {
	(void)key;
	return "Key";
}
uint8_t AeronKey_Modifier(AeronKey key) {
	if (key == AERON_KEY_LSHIFT || key == AERON_KEY_RSHIFT)
		return AERON_KEY_MOD_SHIFT;
	if (key == AERON_KEY_LCTRL || key == AERON_KEY_RCTRL)
		return AERON_KEY_MOD_CTRL;
	if (key == AERON_KEY_LALT || key == AERON_KEY_RALT)
		return AERON_KEY_MOD_ALT;
	return 0;
}

static TieKeyboardBindings classic;
static void Bind(int key, int mods, TieInputAction action) {
	classic.bindings[classic.count++] = (TieKeyboardBinding) { { (uint16_t)key, (uint8_t)mods }, action };
}
static int Key(char ch) { return AERON_KEY_A + ch - 'a'; }
static void Frame(void) {
	TieInput_UpdateCapture(&snapshot, false);
	TieInput_UpdateKeyboard(&host, false);
	TieInput_BeginFrame(4000);
	host.key_event_count = 0;
}
static void Event(char key, int mods, bool down, bool repeat) {
	const int sc = Key(key);
	host.key_down[sc] = down;
	host.key_events[host.key_event_count++] =
		(AeronKeyEvent) { { (uint16_t)sc, (uint8_t)mods }, down, repeat };
	Frame();
}
static void Reset(bool modern) {
	memset(&host, 0, sizeof host);
	memset(&snapshot, 0, sizeof snapshot);
	host.has_focus = 1;
	snapshot.scene_kind = TIE_SCENE_FLIGHT;
	snapshot.flight_screen = TIE_FLIGHT_SCREEN_NORMAL;
	paused = false;
	TieMouseFlightOptions options = { true, TIE_MOUSE_CLASSIC, 5, false, modern, 25 };
	TieMouseFlight_SetOptions(&options);
	TieKeyboardMapping_Install(&classic);
	TieInput_ShowCursor(false);
	TieInput_ClearKeys();
	TieInput_ResetThrottle();
	Frame();
}

static void TestBindings(void) {
	Reset(true);
	const char* movement = "wsqe";
	for (int i = 0; i < 4; ++i) {
		Event(movement[i], 0, true, false);
		for (int repeat = 0; repeat < 5; ++repeat)
			Event(movement[i], 0, true, true);
		assert(!TieInput_KeyPending());
		Event(movement[i], 0, false, false);
	}
	const char* displaced = "wsqe";
	for (int i = 0; i < 4; ++i) {
		Event(displaced[i], AERON_KEY_MOD_CTRL, true, false);
		assert(TieInput_ReadKey() == displaced[i]);
		Event(displaced[i], AERON_KEY_MOD_CTRL, false, false);
	}
	Event('w', AERON_KEY_MOD_SHIFT, true, false);
	assert(TieInput_ReadKey() == 'W');
	assert(!TieKeyboardMapping_Held(TIE_INPUT_ACTION_FLIGHT_THROTTLE_UP));
	Event('w', AERON_KEY_MOD_SHIFT, false, false);
	Event('e', AERON_KEY_MOD_ALT, true, false);
	assert(TieInput_ReadKey() == 0 && TieInput_ReadKey() == 0x12);
	Reset(false);
	for (int i = 0; i < 4; ++i) {
		Event(movement[i], 0, true, false);
		assert(TieInput_ReadKey() == movement[i]);
		assert(TieKeyboardFlight_Roll() == 0);
		Event(movement[i], 0, false, false);
	}
}

static void TestThrottle(void) {
	const uint32_t steps[] = { 28000, 16000, 8000, 4000, 1000, 100 };
	for (size_t rate = 0; rate < sizeof steps / sizeof steps[0]; ++rate) {
		Reset(true);
		Event('w', 0, true, false);
		uint16_t current = 0;
		for (uint32_t elapsed = 0; elapsed < 2000000;) {
			uint32_t dt = steps[rate];
			if (dt > 2000000 - elapsed)
				dt = 2000000 - elapsed;
			current = (uint16_t)TieKeyboardFlight_Throttle(current, dt, 25);
			elapsed += dt;
		}
		assert(current == 32767);
		Event('w', 0, false, false);
		assert(TieKeyboardFlight_Throttle(current, 100000, 25) == UINT32_MAX);
		Event('s', 0, true, false);
		assert(TieKeyboardFlight_Throttle(current, 4000000, 25) == 0);
		Event('w', 0, true, false);
		assert(TieKeyboardFlight_Throttle(1000, 1000000, 25) == UINT32_MAX);
		Event('s', 0, false, false);
		assert(TieKeyboardFlight_Throttle(65000, 1000000, 25) == UINT16_MAX);
		/* A preset / speed match changed the engine's current value. */
		assert(TieKeyboardFlight_Throttle(1000, 1000000, 10) == 7553);
	}
	Reset(true);
	Event('w', 0, true, false);
	uint16_t tiny = 0;
	for (int i = 0; i < 100000; ++i) {
		/* The user input path polls the physical throttle before keyboard input. */
		assert(TieInput_ReadThrottleCommand(true) == UINT32_MAX);
		tiny = (uint16_t)TieKeyboardFlight_Throttle(tiny, 1, 1);
	}
	assert(tiny == 65); /* Sub-unit travel must accumulate even at zero throttle. */
	Reset(true);
	controller_throttle = true;
	throttle_position = 20000;
	assert(TieInput_ReadThrottleCommand(true) == UINT32_MAX);
	throttle_position = 40000;
	assert(TieInput_ReadThrottleCommand(true) == 40000);
	assert(TieInput_ReadThrottleCommand(true) == UINT32_MAX);
	controller_throttle = false;
}

static void TestAxesAndReplay(void) {
	Reset(true);
	assert(!TieInput_JoystickPresent());
	Event('q', 0, true, false);
	assert(TieKeyboardFlight_Roll() == -15240);
	/* Exercise the actual FEINPUT merge with mouse yaw/pitch and no joystick. */
	mouseflag = 1;
	joystickflag = 0;
	mousebuttons = 1;
	deltamx = 20;
	deltamy = -20;
	feinput_checkinput();
	assert(inputdeltax == 2560 && inputdeltay == -1280);
	assert(inputdeltaroll == -15240 && (inputbuttons & 1));
	assert(TieAxisInputHook_Scale(0x4000, inputdeltaroll) == -7620);
	assert(TieAxisInputHook_Scale(0x2000, inputdeltaroll) == -3810);
	Event('e', 0, true, false);
	assert(TieKeyboardFlight_Roll() == 0);
	joystickflag = 1;
	joystickroll = 50;
	feinput_checkinput();
	assert(inputdeltaroll == 0); /* Both keys neutralize even a physical roll axis. */
	Event('q', 0, false, false);
	assert(TieKeyboardFlight_Roll() == 15240);
	Event('e', 0, false, false);
	joystickflag = 1;
	joystickroll = -50;
	feinput_checkinput();
	assert(inputdeltaroll == -6000); /* Physical roll remains available. */
	TieMouseFlightOptions options = *TieMouseFlight_Options();
	options.mode = TIE_MOUSE_VIRTUAL_STICK;
	TieMouseFlight_SetOptions(&options);
	TieMouseFlight_SetFlightActive(true);
	int16_t x, y;
	assert(TieMouseFlight_ReadStick(&x, &y));
	host.mouse.relative_x = 40;
	host.mouse.relative_y = -20;
	TieMouseFlight_Collect(&host, 4000);
	assert(TieMouseFlight_ReadStick(&x, &y) && x > 0 && y > 0);
	options.invert_y = true;
	TieMouseFlight_SetOptions(&options);
	TieMouseFlight_ReadStick(&x, &y);
	TieMouseFlight_Collect(&host, 4000);
	TieMouseFlight_ReadStick(&x, &y);
	assert(y < 0);
	/* The production raw-input path activates mouse virtual-stick axes even
	 * when device enumeration reports no joystick. Roll still merges after it. */
	Event('q', 0, true, false);
	feinput_getrawinput();
	feinput_checkinput();
	assert(joystickflag && inputdeltax > 0 && inputdeltay < 0 && inputdeltaroll < 0);
	ReplayInputFrame frame = { 0 }, decoded;
	frame.delta_us = 4000;
	frame.deltax = x * 120;
	frame.deltay = y * 50;
	frame.deltaroll = -15240;
	frame.throttle_command = 32767;
	frame.buttons = 1;
	uint8_t bytes[REPLAYINPUTFRAME_DISK_SIZE];
	TieReplayFormat_EncodeInputFrame(bytes, &frame);
	TieReplayFormat_DecodeInputFrame(&decoded, bytes);
	assert(REPLAY_FORMAT_VERSION == 6 && sizeof bytes == 18);
	assert(decoded.deltax == frame.deltax && decoded.deltay == frame.deltay);
	assert(decoded.deltaroll == -15240 && decoded.throttle_command == 32767 && decoded.buttons == 1);
}

static void TestBoundaries(void) {
	for (int boundary = 0; boundary < 8; ++boundary) {
		Reset(true);
		Event('q', 0, true, false);
		Event('w', 0, true, false);
		assert(TieKeyboardFlight_Roll());
		switch (boundary) {
			case 0:
				paused = true;
				break;
			case 1:
				host.has_focus = 0;
				break;
			case 2:
				snapshot.flight_screen = TIE_FLIGHT_SCREEN_MAP;
				break;
			case 3:
				snapshot.replay_mode = 2;
				break;
			case 4:
				snapshot.scene_kind = TIE_SCENE_FRONTEND;
				break;
			case 5:
				TieInput_ShowCursor(true);
				break;
			case 6:
				TieInput_BlockKeyboard();
				break;
			case 7:
				TieInput_UpdateCapture(&snapshot, true);
				TieInput_UpdateKeyboard(&host, true);
				break;
		}
		if (boundary != 6 && boundary != 7)
			Frame();
		assert(TieKeyboardFlight_Roll() == 0);
		assert(TieKeyboardFlight_Throttle(30000, 1000000, 25) == UINT32_MAX);
		paused = false;
		host.has_focus = 1;
		snapshot.scene_kind = TIE_SCENE_FLIGHT;
		snapshot.flight_screen = TIE_FLIGHT_SCREEN_NORMAL;
		snapshot.replay_mode = 0;
		TieInput_ShowCursor(false);
		Frame();
		/* Held keys across a menu/pause boundary must be released first. */
		assert(TieKeyboardFlight_Roll() == 0);
		Event('q', 0, false, false);
		Event('q', 0, true, false);
		assert(TieKeyboardFlight_Roll());
	}
	Reset(true);
	TieInput_ShowCursor(true);
	Frame();
	Event('w', 0, true, false);
	Event('q', 0, true, false);
	assert(!TieInput_KeyPending() && !TieKeyboardFlight_Roll());
	Reset(true);
	Bind(Key('a'), 0, TIE_INPUT_ACTION_FLIGHT_ROLL_LEFT);
	TieKeyboardMapping_Install(&classic);
	Frame();
	Event('a', 0, true, false);
	assert(TieKeyboardFlight_Roll() < 0 && !TieInput_KeyPending());
	Event('a', 0, false, false);
	Event('q', 0, true, false);
	assert(!TieKeyboardFlight_Roll() && !TieInput_KeyPending());
}

int main(void) {
	Bind(Key('w'), 0, TIE_INPUT_ACTION_CYCLE_WEAPON_GROUP);
	Bind(Key('s'), 0, TIE_INPUT_ACTION_CYCLE_SHIELD_MODE);
	Bind(Key('q'), 0, TIE_INPUT_ACTION_END_MISSION);
	Bind(Key('e'), 0, TIE_INPUT_ACTION_TARGET_MY_ATTACKER);
	Bind(Key('w'), AERON_KEY_MOD_SHIFT, TIE_INPUT_ACTION_COMM_STOP_AND_WAIT);
	Bind(Key('e'), AERON_KEY_MOD_ALT, TIE_INPUT_ACTION_EJECT);
	TestBindings();
	TestThrottle();
	TestAxesAndReplay();
	TestBoundaries();
	puts("PASS: bindings, throttle timing/clamps, axes, V6 replay and flight boundaries");
	return 0;
}
