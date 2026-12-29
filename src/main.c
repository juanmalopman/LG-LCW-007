
//
// DEPENDENCIES
//

#include "framework.h"
#include "FreeRTOS.h"
#include "task.h"
#include "rtt.h"
#include "tick.h"
#include "main.h"

//
// CONFIGURATION CONSTANTS
//

constexpr uint16_t main_task_stack = 512U; /* In words of 4 bytes, so 2 KB. */
constexpr uint32_t main_task_priority = 1U; /* From 0, the idle task, to 10, the most urgent. */

//
// FORWARD DECLARATIONS
//

static void internal_main_task(void* parameters);
static void internal_loop(void);

//
// FUNCTIONS
//

// Realtek's start-up code calls it once clocks, RAM and interrupts are ready.
int main(void)
{
	rtt_setup(); /* Debugging rtt_console init */

	// FreeRTOS only runs tasks, so the infinite loop has to be one.
	xTaskCreate(internal_main_task, "main", main_task_stack, nullptr, main_task_priority, nullptr);

	vTaskStartScheduler(); /* Runs the tasks from here on. */

	rtt_console("\nFreeRTOS had no memory left to start.");

	while(true) { /* Wait */ }
}

static void internal_main_task(void* parameters)
{
	(void)parameters; /* FreeRTOS passes one to every task. */

	while(true) { internal_loop(); }
}

// Infinite loop.
static void internal_loop(void)
{
	static uint32_t counter = 0;
	const uint32_t count_interval = 1000;

	rtt_console("\nCounter: ");
	rtt_console_number(counter);
	counter++;

	tick_delay(count_interval);
}
