
//
// DEPENDENCIES
//

#include "framework.h"
#include "tick.h"

//
// LOCAL VARIABLES
//

volatile uint32_t millis = 0; /* TODO: Make it static */

//
// FUNCTIONS
//

void tick_setup(void)
{	
	/* TODO: Make it so that a single configuration constant sets the MCU frequency and this decrementing counter ? */
	// 10.22.2 SysTick Reload Value Register
	SysTick->LOAD = 119999 & SysTick_LOAD_RELOAD_Msk;
	// Sets the decrementing timer value when reseting. When clock runs at 120Mhz decrementing from 119999 to 0 takes 1ms.

	// 10.22.3 SysTick Current Value Register
	SysTick->VAL = 0;
	// Current counter value register. Writing anything to it makes it reset.

	// 6.3 NVIC programmers model, ARM Cortex M4 Manual
	const uint8_t systick_offset = 11; // SysTick is system exception 15. (15 - 4 = 11 for the SHP array index).
	const uint8_t systick_priority = 0b00010000U; // Priority = 1 (shifted to the MSB, which equates to 0x10 or 0b00010000).
	SCB->SHP[systick_offset] = systick_priority;

	// 10.22.1 SysTick Control and Status Register
	SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | /* Clock source = MCK */
                    SysTick_CTRL_TICKINT_Msk   | /* Enable interrupt */
                    SysTick_CTRL_ENABLE_Msk;     /* Enable decrementing clock */
}

void tick_systick_handler(void)
{
	millis++;
}

// Blocking wait.
void tick_delay(int ms)
{
	uint32_t start_time = millis;
	/* TODO: Check for if ms < 1 ? */
	/* TODO: Conditionally enter a core hibernation state to save on power */
	while((millis - start_time) < ms) { /* Wait */ }
}

// Non-blocking wait.
void tick_timer_start(tick_timer_t *counter_target, uint32_t wait_ms)
{
	uint32_t max_wait = 0x7FFFFFFFU;
	// TODO: assert(wait_ms <= max_wait && "FATAL: tick_start_timer() called with a wait exceeding max_wait.");
	if (wait_ms > max_wait) { wait_ms = max_wait; } 

	*counter_target = millis + wait_ms;
}

bool tick_timer_running(tick_timer_t *counter_target)
{
    // By casting to signed 32-bit, any target in the future results in a negative number, even across the rollover boundary!
    return ((int32_t)(millis - *counter_target) < 0);
}