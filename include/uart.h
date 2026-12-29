#pragma once

//
// DEPENDENCIES
//

#include "framework.h"

//
// FUNCTIONS
//

// All of them are for the main task only.
void uart_setup(void);
void uart_check_errors(void);
uint16_t uart_read(uint8_t* bytes, uint16_t size);
uint16_t uart_write(const uint8_t* bytes, uint16_t length);
uint16_t uart_get_free_space(void);
