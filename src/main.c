
//
// DEPENDENCIES
//

#include "framework.h"
#include "FreeRTOS.h"
#include "task.h"
#include "ac.h"
#include "ethernet.h"
#include "http.h"
#include "led.h"
#include "regulator.h"
#include "rtt.h"
#include "tick.h"
#include "uart.h"
#include "watchdog.h"
#include "wifi.h"
#include "main.h"

//
// CONFIGURATION CONSTANTS
//

constexpr uint16_t main_task_stack = 1280U; /* In words of 4 bytes, so 5 KB. Realtek also starts the Wi-Fi with this size (wlan_network.c). */
constexpr uint32_t main_task_priority = 1U; /* From 0, the idle task, to 10, the most urgent. */

//
// FORWARD DECLARATIONS
//

static void internal_main_task(void* parameters);
static void internal_loop(void);
static void internal_housekeeping(void);

//
// FUNCTIONS
//

// Realtek's start-up code calls it once clocks, RAM and interrupts are ready.
int main(void)
{
	led_setup(); /* First, because the LED shines until then. */
	rtt_setup(); /* Debugging rtt_console init */
	watchdog_setup(); /* If anything gets stuck from here on, the module restarts by itself. */

	// FreeRTOS only runs tasks, so the infinite loop has to be one.
	xTaskCreate(internal_main_task, "main", main_task_stack, nullptr, main_task_priority, nullptr);

	vTaskStartScheduler(); /* Runs the tasks from here on. */

	rtt_console("\nFreeRTOS had no memory left to start.");

	while(true) { /* Wait */ }
}

// All of my code runs in this task. The Wi-Fi library has its own tasks.
static void internal_main_task(void* parameters)
{
	(void)parameters; /* FreeRTOS passes one to every task. */

	if (!wifi_setup())
	{
		rtt_console("\nNothing else to do without Wi-Fi. The watchdog restarts the module soon.");
		while(true) { tick_delay(1000); }
	}

	uart_setup();

	while(true) { internal_loop(); }
}

// Infinite loop.
static void internal_loop(void)
{
	watchdog_feed();
	wifi_check_link();
	ethernet_check_link();
	ethernet_process_frame(); /* Waits a moment for one, which also leaves time for the other tasks. */
	ethernet_check_clients();
	ac_process();
	http_process();
	regulator_process();
	led_process();
	uart_check_errors();
	internal_housekeeping();
}

// Prints how little memory was left at the worst moment so far. As long as it does, the firmware is alive.
static void internal_housekeeping(void)
{
	static tick_timer_t print_timer = 0;
	const uint32_t print_interval = 10000;

	if (tick_timer_running(&print_timer)) { return; }
	tick_timer_start(&print_timer, print_interval);

	rtt_console("\nLowest free memory: heap ");
	rtt_console_number(xPortGetMinimumEverFreeHeapSize());
	rtt_console(" bytes, stack of the main task ");
	rtt_console_number(uxTaskGetStackHighWaterMark(nullptr) * sizeof(StackType_t));
	rtt_console(" bytes.");
}
