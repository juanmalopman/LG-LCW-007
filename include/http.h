#pragma once

//
// DEPENDENCIES
//

#include "framework.h"

//
// FUNCTIONS
//

// All of them are for the main task only.
void http_process(void);

// For ethernet.c, which numbers the clients from 0 to ethernet_clients - 1.
void http_open(uint8_t number); /* A new client is connecting. */
void http_receive(uint8_t number, const uint8_t* bytes, uint16_t length, bool is_end); /* is_end: the client won't send anything more. */
