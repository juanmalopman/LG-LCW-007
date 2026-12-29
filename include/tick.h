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

//
// FUNCTION PROTOTYPES
//

void tick_delay(int ms);
void tick_timer_start(tick_timer_t* counter_target, uint32_t wait_ms);
bool tick_timer_running(tick_timer_t* counter_target);
