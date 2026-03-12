
#include "f256lib.h"
#include "../src/input.h"

#include <stddef.h>


static void record_key_state(InputState *state, char key, bool pressed) {
	switch (key) {
		
		case 'x': case 'X': if (pressed) state->edge.exit = true; break;
		case 's': case 'S': if (pressed) {check_stream_buffer = !check_stream_buffer; 
			state->edge.toggled_stream_buffer_check = true;} 
			break;
		default: break;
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
