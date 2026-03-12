#include "../src/input.h"

#include <string.h>

static InputState g_input __attribute__((section(".bss")));

bool check_stream_buffer = true;

InputState *input_state_data(void) {
	return &g_input;
}

void input_state_init(void) {
	memset(&g_input, 0, sizeof(g_input));
}

void input_state_clear_hold(InputState *state) {

}

void input_state_clear_edges(InputState *state) {
	state->edge.exit = false;

}
