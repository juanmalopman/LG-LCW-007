#pragma once

//
// DEPENDENCIES
//

#include "framework.h"
#include "ac.h"

//
// CONFIGURATION CONSTANTS
//

// Values of the module's own in requests and answers. The A/C doesn't know them, so they have the first numbers after its own.
constexpr uint16_t regulator_fan_number = 0x400U; /* Automatic fan: 1 on, 0 off. */
constexpr uint16_t regulator_exact_number = 0x401U; /* Exact target: 1 on, 0 off. */
constexpr uint16_t regulator_ac_target_number = 0x402U; /* The target that the A/C really has. Only to read. */
constexpr uint8_t regulator_own_fields = 3U;

static_assert(regulator_fan_number == ac_fields, "The A/C's values and the module's own need different numbers.");

//
// FUNCTIONS
//

// All of them are for the main task only.
void regulator_process(void);
bool regulator_get_value(uint16_t number, uint32_t* value); /* The A/C's values and the ones from here. False if the A/C hasn't sent this one. */
uint8_t regulator_prepare_command(ac_field_t* fields, uint8_t count); /* For every command before the A/C gets it, with room for ac_max_fields. Returns how many values are left for the A/C. */
