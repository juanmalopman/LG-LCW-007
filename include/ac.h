#pragma once

//
// DEPENDENCIES
//

#include "framework.h"

//
// CONFIGURATION CONSTANTS
//

constexpr uint16_t ac_fields = 0x400U; /* The A/C's values have numbers from 0 to 3FF, in hexadecimal like everywhere here. */
constexpr uint8_t ac_max_fields = 16U; /* Most values in one command. */

//
// TYPES
//

// One of the A/C's values, like number 1FE for the temperature that it should reach.
typedef struct
{
	uint16_t number;
	uint16_t value;
} ac_field_t;

// How far the last command has got.
typedef enum
{
	AC_COMMAND_NONE, /* There hasn't been one yet. */
	AC_COMMAND_RUNNING,
	AC_COMMAND_DONE, /* The A/C has got it, and the values say what has become of it. */
	AC_COMMAND_FAILED /* The A/C doesn't answer. */
} ac_command_t;

//
// FUNCTIONS
//

// All of them are for the main task only.
void ac_process(void);
bool ac_is_connected(void); /* True once the A/C has sent all its values. */
bool ac_get_value(uint16_t number, uint32_t* value); /* False if the A/C hasn't sent this one. */
void ac_send_command(const ac_field_t* fields, uint8_t count); /* Only while it's connected and no other command is running. */
ac_command_t ac_get_command(void);
