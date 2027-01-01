/* The four keys and the knob, read on the pins in docs/HARDWARE.md. */
#pragma once

#include "dc/dc_controls.h"
#include "esp_err.h"

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    dc_input_t in;
    int detents; /* for DC_IN_TURN */
    uint64_t at_us;
} controls_event_t;

/* Start reading. Call early, so that keys held at power-on are seen. */
esp_err_t controls_start(void);

/* Which keys are down now: one bit per dc_input_t. */
uint8_t controls_held(void);

/* The next thing the operator did, oldest first. False when there is none. */
bool controls_next(controls_event_t *event);
