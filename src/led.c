
//
// DEPENDENCIES
//

#include "framework.h"
#include "hal_gpio.h"
#include "rtl8195a_gpio.h"
#include "led.h"
#include "tick.h"

//
// CONFIGURATION CONSTANTS
//

// The LED's anode is at PB_3, so it shines while the pin is high. ASSUMPTION: PB_3 is pin 4 of the chip, no data sheet of the RTL8711AM has confirmed it.
// Inside the chip, the pin belongs to bit 2 of the GPIO's port A and not to its port B: _GPIO_PinMap_Chip2IP_8195a in the chip's ROM says so.
constexpr uint32_t led_bit = 1U << 2;

constexpr uint32_t led_flash_time = 200U; /* In ms. */

//
// GLOBAL VARIABLES
//

static bool is_on = false;
static tick_timer_t flash_timer = 0; /* Until the LED goes off. */

//
// FUNCTIONS
//

// PB_3 as an output, with the LED off. The steps are the ones of HAL_GPIO_Init() in hal_gpio.c and HAL_GPIO_Init_8195a() in the chip's ROM.
void led_setup(void)
{
	// REG_SOC_PERI_FUNC1_EN (rtl8195a_peri_on.h)
	HAL_PERI_ON_WRITE32(REG_SOC_PERI_FUNC1_EN, HAL_PERI_ON_READ32(REG_SOC_PERI_FUNC1_EN) | BIT_PERI_GPIO_EN);

	// REG_PESOC_CLK_CTRL (rtl8195a_peri_on.h)
	HAL_PERI_ON_WRITE32(REG_PESOC_CLK_CTRL, HAL_PERI_ON_READ32(REG_PESOC_CLK_CTRL) |
		BIT_SOC_ACTCK_GPIO_EN |	/* Clock while the chip is active. */
		BIT_SOC_SLPCK_GPIO_EN);	/* Clock while it sleeps. */

	// REG_GPIO_PULL_CTRL0 (rtl8195a_peri_on.h)
	HAL_PERI_ON_WRITE32(REG_GPIO_PULL_CTRL0, HAL_PERI_ON_READ32(REG_GPIO_PULL_CTRL0) &
		~(uint32_t)BIT_GPIO_GPB3_PULL_CTRL(BIT_MASK_GPIO_GPB3_PULL_CTRL)); /* No pull-up and no pull-down. */

	// GPIO_PORTA_DR (rtl8195a_gpio.h). Before the pin becomes an output, so the LED doesn't flash
	HAL_WRITE32(GPIO_REG_BASE, GPIO_PORTA_DR, HAL_READ32(GPIO_REG_BASE, GPIO_PORTA_DR) & ~led_bit);

	// GPIO_PORTA_DDR (rtl8195a_gpio.h)
	HAL_WRITE32(GPIO_REG_BASE, GPIO_PORTA_DDR, HAL_READ32(GPIO_REG_BASE, GPIO_PORTA_DDR) | led_bit); /* Output. */

	// REG_GPIO_SHTDN_CTRL (rtl8195a_peri_on.h)
	HAL_PERI_ON_WRITE32(REG_GPIO_SHTDN_CTRL, HAL_PERI_ON_READ32(REG_GPIO_SHTDN_CTRL) | BIT_GPIO_GPB_SHTDN_N); /* Supply of the pins PB_0 to PB_7. */
}

// Switches the LED on and returns at once, led_process() switches it off. During a flash, the time starts again.
void led_flash(void)
{
	// GPIO_PORTA_DR (rtl8195a_gpio.h)
	HAL_WRITE32(GPIO_REG_BASE, GPIO_PORTA_DR, HAL_READ32(GPIO_REG_BASE, GPIO_PORTA_DR) | led_bit);
	is_on = true;
	tick_timer_start(&flash_timer, led_flash_time);
}

// Switches the LED off once the flash is over.
void led_process(void)
{
	if (!is_on || tick_timer_running(&flash_timer)) { return; }

	// GPIO_PORTA_DR (rtl8195a_gpio.h)
	HAL_WRITE32(GPIO_REG_BASE, GPIO_PORTA_DR, HAL_READ32(GPIO_REG_BASE, GPIO_PORTA_DR) & ~led_bit);
	is_on = false;
}
