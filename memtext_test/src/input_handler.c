
#include "f256lib.h"
#include "../src/input.h"

#include <stddef.h>


static void record_key_state(InputState *state, char key, bool pressed) {
	switch (key) {
		
		case 'x': case 'X': if (pressed) state->edge.exit = true; break;
		case 'f': case 'F': if (pressed) { fg_lut_idx = 1 - fg_lut_idx; state->edge.lut_changed = true; } break;
		case 'b': case 'B': if (pressed) { bg_lut_idx = 1 - bg_lut_idx; state->edge.lut_changed = true; } break;

	}
}


void input_handler_init(void) {
	input_state_init();
}

void input_handler_poll(void) {
	InputState *state = input_state_data();

	while (kernelGetPending() > 0) {
		kernelNextEvent();
		size_t type = kernelEventData.type;

		if (type == kernelEvent(key.PRESSED) || type == kernelEvent(key.RELEASED)) {
			bool pressed = (type == kernelEvent(key.PRESSED));
			record_key_state(state, kernelEventData.key.ascii, pressed);
		}
	}
}
