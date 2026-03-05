
//
// DEPENDENCIES
//

#include "framework.h"
#include "vector_table.h"
#include "system_init.h"
#include "debug_rtt.h"
#include "ethernet.h"
#include "i2c.h"
#include "interrupts.h" // For millis only.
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

	setupSysTick(); // Configure SysTick for 1ms interrupts.

	setupGPIO(); // Turn on LED on pin 25.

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
	const uint32_t tcp_timeout = 50;


	uint32_t start_time = millis;		
	while((millis - start_time) < blink_on_time) { /* Wait */ }

	// 32.8.8 Data Output Value Toggle.
	PORT_REGS->GROUP[1].PORT_OUTTGL = PORT_PB12; // LED pin toggle.

	start_time = millis;		

	while ((millis - start_time) < blink_interval)
		/* TODO: Maybe don't leave the GMAC interrupt until there's a timeout or transactions have finished */
		if ((millis - start_time) > tcp_timeout) /* Time to handle any TCP transaction closure */
			internal_housekeeping();

	// 32.8.8 Data Output Value Toggle.
	PORT_REGS->GROUP[1].PORT_OUTTGL = PORT_PB12; // LED pin toggle.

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