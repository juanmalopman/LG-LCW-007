
//
// DEPENDENCIES
//

#include "framework.h"
#include "FreeRTOS.h"
#include "task.h"
#include "tick.h"

//
// CONFIGURATION CONSTANTS
//

static_assert(configTICK_RATE_HZ == 1000, "The functions below need a FreeRTOS tick of 1 ms.");

//
// FUNCTIONS
//

// Blocking wait. Only for the task that calls it, the others keep running.
void tick_delay(int ms)
{
	/* TODO: Check for if ms < 1 ? */
	vTaskDelay(ms);
}

// Non-blocking wait.
void tick_timer_start(tick_timer_t *counter_target, uint32_t wait_ms)
{
	uint32_t max_wait = 0x7FFFFFFFU;
	// TODO: assert(wait_ms <= max_wait && "FATAL: tick_start_timer() called with a wait exceeding max_wait.");
	if (wait_ms > max_wait) { wait_ms = max_wait; }

	*counter_target = xTaskGetTickCount() + wait_ms;
}

bool tick_timer_running(tick_timer_t *counter_target)
{
    // By casting to signed 32-bit, any target in the future results in a negative number, even across the rollover boundary!
    return ((int32_t)(xTaskGetTickCount() - *counter_target) < 0);
}
