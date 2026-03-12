#include "../src/input.h"

#include <string.h>

static InputState g_input __attribute__((section(".bss")));

uint8_t fg_lut_idx = 0;
uint8_t bg_lut_idx = 0;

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
	state->edge.lut_changed = false;
}
