
//
// DEPENDENCIES
//

#include "framework.h"
#include "gpio.h"

//
// CONFIGURATION CONSTANTS
//

static const uint32_t led_pin = PORT_PB12;

//
// FUNCTIONS
//

void gpio_setup(void)
{	
	// 32.8.1 Data Direction
	PORT_REGS->GROUP[1].PORT_DIR = led_pin; /* Configure LED pin as an output */

	// 32.8.5 Data Output Value
	PORT_REGS->GROUP[1].PORT_OUT = led_pin; /* Turn on LED (pin high) */
}

void gpio_toggle_led(void)
{
	// 32.8.8 Data Output Value Toggle.
	PORT_REGS->GROUP[1].PORT_OUTTGL = led_pin; /* LED pin toggle */
}