#pragma once

//
// DEPENDENCIES
//

//
// TYPEDEFS
//

typedef uint32_t tick_timer_t;

//
// CONFIGURATION CONSTANTS
//

//
// GLOBAL VARIABLES
//

// TODO: Replace all waits with tick functions and remove the global variable millis.
extern volatile uint32_t millis;

//
// FUNCTION PROTOTYPES
//

void tick_setup(void);
void tick_systick_handler(void);
void tick_delay(int ms);
void tick_timer_start(tick_timer_t *counter_target, uint32_t wait_ms);
bool tick_timer_running(tick_timer_t *counter_target);
