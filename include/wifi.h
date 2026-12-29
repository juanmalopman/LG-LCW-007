#pragma once

//
// DEPENDENCIES
//

#include "framework.h"

//
// CONFIGURATION CONSTANTS
//

constexpr uint16_t wifi_frame_size = 1514U; /* Largest Ethernet frame: 14 bytes of header and 1500 of data. */

//
// TYPES
//

// A received frame. The library turns the Wi-Fi ones into Ethernet ones, so everything above works as with a cable.
typedef struct
{
	uint16_t length;
	uint8_t data[wifi_frame_size];
} wifi_frame_t;

//
// EXTERN GLOBAL VARIABLES
//

extern uint8_t wifi_mac[6]; /* Known once wifi_setup() has finished. */

//
// FUNCTIONS
//

// All of them are for the main task only.
bool wifi_setup(void);
void wifi_check_link(void);
bool wifi_is_joined(void);
bool wifi_send(const uint8_t* frame, uint16_t length);
const wifi_frame_t* wifi_receive(uint32_t wait_ms);
void wifi_release(const wifi_frame_t* frame);
