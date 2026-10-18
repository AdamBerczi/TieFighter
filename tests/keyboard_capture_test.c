/* Exercise the actual UI capture state machine without graphics or a window.
 * Include the implementation so its private capture update can be tested;
 * drawing/interaction stubs abort if entered. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "../aeron/src/scene/ui/rebind_keyboard.c"

int ui_layout_row(AeronUiContext* ctx, float height, UiRect* out) {
	(void)ctx;
	(void)height;
	(void)out;
	abort();
}
AeronUiId ui_make_id(AeronUiContext* ctx, const char* label) {
	(void)ctx;
	(void)label;
	abort();
}
UiLayout* ui_layout_top(AeronUiContext* ctx) {
	(void)ctx;
	abort();
}
void ui_play_sound(AeronUiContext* ctx, AeronUiSound sound) {
	(void)ctx;
	(void)sound;
	abort();
}
void ui_record_widget(AeronUiContext* ctx, AeronUiId id, const UiRect* rect, int focusable) {
	(void)ctx;
	(void)id;
	(void)rect;
	(void)focusable;
	abort();
}
int ui_widget_behavior(AeronUiContext* ctx, AeronUiId id, const UiRect* rect, int focusable) {
	(void)ctx;
	(void)id;
	(void)rect;
	(void)focusable;
	abort();
}
int ui_is_focused(const AeronUiContext* ctx, AeronUiId id) {
	(void)ctx;
	(void)id;
	abort();
}
void ui_draw_row_focus_bg(AeronUiContext* ctx, const UiRect* row, const AeronRectI* clip) {
	(void)ctx;
	(void)row;
	(void)clip;
	abort();
}
UiRect ui_form_row_split(AeronUiContext* ctx, const char* label, const UiRect* row, const AeronRectI* clip) {
	(void)ctx;
	(void)label;
	(void)row;
	(void)clip;
	abort();
}
void ui_draw_surface(AeronUiContext* ctx, const UiRect* rect, const AeronUiColor bg,
					 const AeronUiColor bg_low, int gradient, const AeronUiColor border_color,
					 float border_px, int bevel, const AeronRectI* clip) {
	(void)ctx;
	(void)rect;
	(void)bg;
	(void)bg_low;
	(void)gradient;
	(void)border_color;
	(void)border_px;
	(void)bevel;
	(void)clip;
	abort();
}
const AeronFontAtlas* ui_font_regular(const AeronUiContext* ctx) {
	(void)ctx;
	abort();
}
void ui_draw_text(AeronUiContext* ctx, const AeronFontAtlas* font, float x, float y, AeronTextAlign align,
				  float size_px, const AeronUiColor color, const char* text, int len,
				  const AeronRectI* clip) {
	(void)ctx;
	(void)font;
	(void)x;
	(void)y;
	(void)align;
	(void)size_px;
	(void)color;
	(void)text;
	(void)len;
	(void)clip;
	abort();
}
void AeronUi_CancelControllerCapture(AeronUiContext* ctx) {
	(void)ctx;
	abort();
}

uint8_t AeronKey_Modifier(AeronKey key) {
	if (key == AERON_KEY_LCTRL || key == AERON_KEY_RCTRL)
		return AERON_KEY_MOD_CTRL;
	if (key == AERON_KEY_LSHIFT || key == AERON_KEY_RSHIFT)
		return AERON_KEY_MOD_SHIFT;
	if (key == AERON_KEY_LALT || key == AERON_KEY_RALT)
		return AERON_KEY_MOD_ALT;
	if (key == AERON_KEY_LGUI || key == AERON_KEY_RGUI)
		return AERON_KEY_MOD_GUI;
	return 0;
}

int main(void) {
	/* Hungarian accent keys occupy the US punctuation/number positions. ISO
	 * and international keys are also valid physical sources. Composed text
	 * must neither replace the scan code nor prevent its capture. */
	const int keys[] = { 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 100, 135, 136, 137 };
	for (size_t k = 0; k < sizeof keys / sizeof keys[0]; ++k) {
		for (int mods = 0; mods < 16; ++mods) {
			AeronInputSnapshot input = { .frame_id = 2, .has_focus = 1, .key_event_count = 1 };
			AeronUiContext ctx = { .input = &input,
								   .dt = 0.016f,
								   .keyboard_capture = { .activation_frame = 1, .armed = 1 } };
			input.key_events[0] = (AeronKeyEvent) { { (uint16_t)keys[k], (uint8_t)mods }, 1, 0 };
			memcpy(input.text, "\xc3\xa9\xc3\xa1\xc5\xb1-.,", 10);
			input.text_length = 9;
			AeronKeyChord out = { 0 };
			assert(keyboard_capture_update(&ctx, &out) == AERON_UI_KEYBOARD_CAPTURE_CAPTURED);
			assert(out.key == keys[k] && out.modifiers == mods);
		}
	}
	AeronInputSnapshot input = { .frame_id = 1, .has_focus = 1 };
	AeronUiContext ctx = { .input = &input, .keyboard_capture = { .activation_frame = 1, .armed = 0 } };
	AeronKeyChord out = { 0 };
	assert(keyboard_capture_update(&ctx, &out) == AERON_UI_KEYBOARD_CAPTURE_NONE);
	input.frame_id++;
	input.key_down[AERON_KEY_RETURN] = 1;
	assert(keyboard_capture_update(&ctx, &out) == AERON_UI_KEYBOARD_CAPTURE_NONE);
	assert(!ctx.keyboard_capture.armed);
	input.key_down[AERON_KEY_RETURN] = 0;
	assert(keyboard_capture_update(&ctx, &out) == AERON_UI_KEYBOARD_CAPTURE_NONE);
	assert(ctx.keyboard_capture.armed);
	input.key_event_count = 1;
	input.key_down[AERON_KEY_LCTRL] = 1;
	input.key_events[0] = (AeronKeyEvent) { { AERON_KEY_LCTRL, AERON_KEY_MOD_CTRL }, 1, 0 };
	assert(keyboard_capture_update(&ctx, &out) == AERON_UI_KEYBOARD_CAPTURE_NONE);
	input.key_events[0].down = 0;
	input.key_down[AERON_KEY_LCTRL] = 0;
	assert(keyboard_capture_update(&ctx, &out) == AERON_UI_KEYBOARD_CAPTURE_CAPTURED);
	assert(out.key == AERON_KEY_LCTRL && !out.modifiers);
	input.key_events[0] = (AeronKeyEvent) { { AERON_KEY_PERIOD, 0 }, 1, 1 };
	assert(keyboard_capture_update(&ctx, &out) == AERON_UI_KEYBOARD_CAPTURE_NONE);
	input.has_focus = 0;
	assert(keyboard_capture_update(&ctx, &out) == AERON_UI_KEYBOARD_CAPTURE_CANCELLED);
	input.has_focus = 1;
	input.key_events_overflow = 1;
	assert(keyboard_capture_update(&ctx, &out) == AERON_UI_KEYBOARD_CAPTURE_CANCELLED);
	input.key_events_overflow = 0;
	input.key_pressed[AERON_KEY_ESCAPE] = 1;
	assert(keyboard_capture_update(&ctx, &out) == AERON_UI_KEYBOARD_CAPTURE_CANCELLED);
	input.key_pressed[AERON_KEY_ESCAPE] = 0;
	ctx.dt = 5.0f;
	assert(keyboard_capture_update(&ctx, &out) == AERON_UI_KEYBOARD_CAPTURE_CANCELLED);
	puts("PASS: international/punctuation capture, modifiers, release arming and cancellation");
}
