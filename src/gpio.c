
//
// DEPENDENCIES
//

#include "framework.h"
#include "rtt.h"
#include "gpio.h"

//
// CONFIGURATION CONSTANTS
//

static constexpr uint32_t led_pin = PORT_PB12;
static constexpr uint32_t status_enable_pin = PORT_PB16;
static constexpr uint32_t user_button_pin = PORT_PB17;
static constexpr uint32_t user_button_pin_number = 17;

static constexpr uint32_t EIC_INTFLAG_EXTINT1_Msk = (1UL << 1);

//
// FUNCTIONS
//

static void internal_enable_user_button_pin_interrupt(void)
{
	GCLK_REGS->GCLK_PCHCTRL[4] = GCLK_PCHCTRL_GEN_GCLK0 | GCLK_PCHCTRL_CHEN_Msk;

	PORT_REGS->GROUP[1].PORT_PINCFG[17] = PORT_PINCFG_PMUXEN_Msk | PORT_PINCFG_INEN_Msk;;

	// Select function A (EIC) for PB17 (odd pin → PMUXO, index 8)
	PORT_REGS->GROUP[1].PORT_PMUX[(user_button_pin_number  % 32) / 2] =
						(PORT_REGS->GROUP[1].PORT_PMUX[(user_button_pin_number  % 32) / 2] & 0x0F) |	/* Preserve even pin (PB16) */
    					(0x0 << 4);                                 							/* PMUXO = A = EIC. Enable interrupt.*/

	// Disable EIC before configuring
	EIC_REGS->EIC_CTRLA = 0;
	while (EIC_REGS->EIC_SYNCBUSY & EIC_SYNCBUSY_ENABLE_Msk);

	// Falling edge on EXTINT[1] (button press to GND)
	EIC_REGS->EIC_CONFIG[0] =
	    (EIC_REGS->EIC_CONFIG[0] & ~EIC_CONFIG_SENSE1_Msk) |
	    EIC_CONFIG_SENSE1_FALL;

	// Enable the interrupt for EXTINT[1]
	EIC_REGS->EIC_INTENSET = EIC_INTFLAG_EXTINT1_Msk;

	// Re-enable EIC
	EIC_REGS->EIC_CTRLA = EIC_CTRLA_ENABLE_Msk;
	while (EIC_REGS->EIC_SYNCBUSY & EIC_SYNCBUSY_ENABLE_Msk);


    // 6.3 NVIC Programmers Model — ARM Cortex-M4 TRM
    NVIC_ClearPendingIRQ(EIC_EXTINT_1_IRQn);
	NVIC_SetPriority(EIC_EXTINT_1_IRQn, 3);
	NVIC_EnableIRQ(EIC_EXTINT_1_IRQn);
}

void gpio_setup(void)
{	
	// 32.8.1 Data Direction
	PORT_REGS->GROUP[1].PORT_DIRCLR = led_pin; /* Configure USER LED pin as an input (disabled) */
	PORT_REGS->GROUP[1].PORT_DIRSET = status_enable_pin; /* Configure mosfet gate pin for STATUS LED as an output */
	PORT_REGS->GROUP[1].PORT_DIRCLR = user_button_pin; /* Configure user button pin as an input */

	// 32.8.5 Data Output Value
	PORT_REGS->GROUP[1].PORT_OUT |= led_pin; /* Turn on USER LED (pin HIGH), will only shine if pin is set as output */
	PORT_REGS->GROUP[1].PORT_OUTSET = status_enable_pin; /* Disable STATUS LED (pin HIGH) */

	internal_enable_user_button_pin_interrupt(); /* Enable interrupt for button pin */
	
}

void gpio_toggle_led(void)
{
	// 32.8.8 Data Output Value Toggle.
	PORT_REGS->GROUP[1].PORT_OUTTGL = led_pin; /* LED pin toggle */
}

static volatile bool leds_enabled = false;

void gpio_interrupt_button(void)
{
    EIC_REGS->EIC_INTFLAG = EIC_INTFLAG_EXTINT1_Msk;

   	rtt_console("User button pressed !");

    leds_enabled = !leds_enabled;

    if (leds_enabled)
    {
        PORT_REGS->GROUP[1].PORT_DIRCLR = led_pin; /* Configure USER LED pin as an input to disable it */
        PORT_REGS->GROUP[1].PORT_OUTSET = status_enable_pin; /* Disable STATUS LED (pin HIGH) */
    }
    else
    {
        PORT_REGS->GROUP[1].PORT_DIRSET = led_pin; /* Configure USER LED pin as an output to enable it */
        PORT_REGS->GROUP[1].PORT_OUTCLR = status_enable_pin; /* Enable STATUS LED (pin LOW) */
    }
}