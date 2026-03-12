#ifndef INPUT_H
#define INPUT_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
	bool w, a, s, d;
} InputHold;

typedef struct {
	bool lut_changed;
	bool exit;

} InputEdge;

typedef struct {
	InputHold hold;
	InputEdge edge;
} InputState;

extern uint8_t fg_lut_idx;
extern uint8_t bg_lut_idx;

InputState *input_state_data(void);
void input_state_init(void);
void input_state_clear_edges(InputState *state);
void input_state_clear_hold(InputState *state);

#endif // INPUT_H
