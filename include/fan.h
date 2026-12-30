#pragma once

//
// DEPENDENCIES
//

#include "framework.h"
#include "ac.h"

//
// CONFIGURATION CONSTANTS
//

constexpr uint16_t fan_auto_number = 0x400U; /* The automatic fan in requests and answers: 1 on, 0 off. It isn't one of the A/C's values, so it has the first number after them. */

static_assert(fan_auto_number == ac_fields, "The A/C's values and the automatic fan need different numbers.");

//
// FUNCTIONS
//

// All of them are for the main task only.
void fan_process(void);
bool fan_is_automatic(void);
uint8_t fan_prepare_command(ac_field_t* fields, uint8_t count); /* For every command before the A/C gets it. Returns how many values are left for the A/C. */
