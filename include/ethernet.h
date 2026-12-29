#pragma once

//
// DEPENDENCIES
//

#include "framework.h"

//
// CONFIGURATION CONSTANTS
//

constexpr uint16_t ethernet_data_size = 536U; /* Most data for the client at once. Every system has to accept IP packets of 576 bytes (RFC 791), and 40 are headers. */

//
// FUNCTIONS
//

// All of them are for the main task only.
void ethernet_check_link(void);
void ethernet_process_frame(void);
void ethernet_check_client(void);
bool ethernet_has_client(void);
bool ethernet_send(const uint8_t* data, uint16_t length);
