#ifndef INPUT_H
#define INPUT_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
	bool unused; // placeholder for future hold states
} InputHold;

typedef struct {
	bool exit;
	bool toggled_stream_buffer_check;

} InputEdge;

typedef struct {
	InputHold hold;
	InputEdge edge;
} InputState;

extern bool check_stream_buffer;


InputState *input_state_data(void);
void input_state_init(void);
void input_state_clear_edges(InputState *state);
void input_state_clear_hold(InputState *state);

#endif // INPUT_H
