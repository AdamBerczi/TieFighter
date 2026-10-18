/* Fail-fast fixtures for unrelated functions in recovered translation units.
 * Some Windows linkers resolve references even in discarded sections. */
#include <stdlib.h>
#include <string.h>
#include "tie/tie.h"
#include "tie/mouse2.h"
#include "tie/xtimer.h"
#include "landru/joy.h"
#include "tie_runtime/input/input.h"
#include "tie_runtime/input/controller_mapping.h"
#include "tie_runtime/input/keyboard_mapping.h"
#include "tie_runtime/timing/flight_timing.h"
#include "tie_runtime/storage/storage.h"
#include "tie_runtime/runtime/quicksave.h"

void TieQuicksave_Request(bool load) { (void)load; }

int16_t flightResolution, mousex, mousey, joystickcount, detaillevel, ngstickflag;
uint8_t graphicsmode;
OutCharFunc outchar;
ClearWindowFunc clearwindow;
ScreenFunc blank, unblank;
void *initgraph, *savepalette, *restorepalette, *savebox, *restorebox;
void (*buildpalette)(const uint8_t*, uint16_t, uint16_t);
uint32_t (*calcposition)(uint16_t, uint16_t);
void (*drawshape)(const void*, int16_t, int16_t, int16_t, uint16_t);
void (*fillbox)(uint16_t, uint16_t, uint16_t, uint16_t);

int16_t xjoy_Joystick_Init(void) { return (int16_t)TieInput_JoystickPresent(); }
int16_t xjoy_Joystick_Read_Axes(int16_t* axes, int n, int16_t port) {
	uint16_t buttons = 0;
	TieInput_ReadJoystick(port, axes, n, &buttons);
	return (int16_t)buttons;
}
void TieControllerMapping_Read(int16_t* axes, int n, uint16_t* buttons) {
	memset(axes, 0, n * sizeof *axes);
	*buttons = TieKeyboardMapping_ReadButtons();
}
int mouse2_checkformouse(void) { return 1; }
int16_t mouse2_readmouse(int16_t* x, int16_t* y) {
	int16_t buttons;
	TieInput_GetMousePosition(&buttons, x, y);
	return buttons;
}
void mouse2_deltamouse(int16_t* x, int16_t* y) { TieInput_GetMouseMovement(x, y); }
uint32_t xtimer_Time_Elapsed(void) { abort(); }
void TieFlightTiming_Save(TieFlightTimingCheckpoint* out) {
	(void)out;
	abort();
}
bool TieProfile_UsesTie98Logic(void) { abort(); }
size_t TieStorage_Read(void* buffer, size_t size, size_t count, TieFile* file) {
	(void)buffer;
	(void)size;
	(void)count;
	(void)file;
	abort();
}
size_t TieStorage_Write(const void* buffer, size_t size, size_t count, TieFile* file) {
	(void)buffer;
	(void)size;
	(void)count;
	(void)file;
	abort();
}

/* Never enter rendering in these headless input tests. */
#define UNUSED_GRAPHICS(name)                                                                                \
	void name(void) { abort(); }
UNUSED_GRAPHICS(logbuf2_graphsetup)
UNUSED_GRAPHICS(rtsvga2_initgraphVGA)
UNUSED_GRAPHICS(rtsvga2_blankVGA)
UNUSED_GRAPHICS(rtsvga2_unblankVGA)
UNUSED_GRAPHICS(rtsvga2_buildpaletteVGA)
UNUSED_GRAPHICS(rtsvga2_savepaletteVGA)
UNUSED_GRAPHICS(rtsvga2_restorepaletteVGA)
UNUSED_GRAPHICS(rtsvga2_calcpositionVGA)
UNUSED_GRAPHICS(rtsvga2_drawshapeVGA)
UNUSED_GRAPHICS(rtsvga2_outcharVGA)
UNUSED_GRAPHICS(rtsvga2_clearwindowVGA)
UNUSED_GRAPHICS(rtsvga2_fillboxVGA)
UNUSED_GRAPHICS(rtsvga2_saveboxVGA)
UNUSED_GRAPHICS(rtsvga2_restoreboxVGA)
UNUSED_GRAPHICS(rtsvga2_outchar32VGA)
UNUSED_GRAPHICS(rtsvga2_drawshapeVGA_tie98)
UNUSED_GRAPHICS(rtsvga2_outchar32VGA_tie98)
UNUSED_GRAPHICS(rtsvga2_clearwindowVGA_tie98)
UNUSED_GRAPHICS(rtsvga2_fillboxVGA_tie98)
UNUSED_GRAPHICS(rtsvga2_saveboxVGA_tie98)
UNUSED_GRAPHICS(rtsvga2_restoreboxVGA_tie98)
