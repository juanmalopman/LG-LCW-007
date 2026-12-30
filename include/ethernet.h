#pragma once

//
// DEPENDENCIES
//

#include "framework.h"

//
// CONFIGURATION CONSTANTS
//

constexpr uint8_t ethernet_clients = 8U; /* How many can be connected at the same time, numbered from 0. A browser opens up to 6. */
constexpr uint16_t ethernet_data_size = 1024U; /* Longest answer to a client. */

//
// FUNCTIONS
//

// All of them are for the main task only.
void ethernet_check_link(void);
void ethernet_process_frame(void);
void ethernet_check_clients(void);

// For http.c, which answers the clients.
bool ethernet_is_waiting(uint8_t number);
void ethernet_answer(uint8_t number, const uint8_t* data, uint16_t length);
