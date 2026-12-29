#pragma once

//
// DEPENDENCIES
//

#include "framework.h"

//
// FUNCTIONS
//

void bridge_process(void);

// For ethernet.c, which has the client's bytes.
uint16_t bridge_send_to_ac(const uint8_t* bytes, uint16_t length);
uint16_t bridge_get_free_space(void);
