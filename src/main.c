
//
// DEPENDENCIES
//

#include "framework.h"
#include "vector_table.h"
#include "system_init.h"
#include "rtt.h"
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
	system_init_mcu(); /* Initialize the SAM3 system */

	tick_setup(); /* Configure SysTick for 1ms interrupts */

	gpio_setup(); /* Turn on LED on pin 25 */

	rtt_setup(); /* Debugging rtt_console init */

	ethernet_setup(); /* Set up GMAC */

	ethernet_check_link(); /* Check for connectivity */

	i2c_setup(); /* Set up I2C */

	while(true) { internal_loop(); }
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

	if (!update_ip_countdown--) ethernet_request_server_update(); /* Runs once per overflow */
}


// Takes care of any I2C update to connected devices.
static void internal_housekeeping(void)
{
	if (i2c_lights_update_pending == true) { i2c_update_lights(); }

	if (special_request_get == true)
	{
		special_request_get = false;

		rtt_console("\nExecuting \"More\" button triggered action...");

		// Do something you want to test, triggered by the More button.
	}
}