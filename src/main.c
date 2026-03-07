
//
// DEPENDENCIES
//

#include "framework.h"
#include "vector_table.h"
#include "system_init.h"
#include "debug_rtt.h"
#include "ethernet.h"
#include "i2c.h"
#include "tick.h"
#include "gpio.h"
#include "main.h"

//
// FORWARD DECLARATIONS
//

static void internal_loop(void);
static void internal_housekeeping(void);

//
// FUNCTIONS
//

// No Reset_Handler(). This is the very entry of the program.
int main(void)
{
	system_init_mcu(); // Initialize the SAM3 system.

	tick_setup(); // Configure SysTick for 1ms interrupts.

	gpio_setup(); // Turn on LED on pin 25.

	setupRTT(); // Debugging console init.

	setupGMAC(); // Set up GMAC.

	checkLinkGMAC(); // Check for connectivity.

	setupI2C(); // Set up I2C.

	while(1) internal_loop();
}

// Infinite loop.
static void internal_loop(void)
{
	static uint8_t update_ip_countdown = 10;
	const uint32_t blink_interval = 1000;
	const uint32_t blink_on_time = 4;
	const uint32_t tcp_wait = 50;


	tick_delay(blink_on_time);

	gpio_toggle_led();

	tick_delay(tcp_wait);

	tick_timer_t t;
	tick_timer_start(&t, blink_interval - tcp_wait);
	while(tick_timer_running(&t)) { internal_housekeeping(); }

	gpio_toggle_led();

	if (!update_ip_countdown--) requestServerUpdate(); // Runs once per overflow.
}


// Takes care of any I2C update to connected devices.
static void internal_housekeeping(void)
{
	sendLightsUpdateI2C();

	if (specialRequestGET != 1) return;
	
	specialRequestGET = 0;

	console("\nExecuting \"More\" button triggered action...");

	// Do something you want to test, triggered by the More button.
}