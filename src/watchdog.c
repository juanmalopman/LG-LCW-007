
//
// DEPENDENCIES
//

#include "framework.h"
#include "watchdog.h"

//
// CONFIGURATION CONSTANTS
//

constexpr uint32_t watchdog_timeout = 30000U; /* In ms. Much longer than the main loop ever needs for one round, even while it starts the radio. */
constexpr uint32_t start_from_ram = 1U << 27; /* Bit of REG_SOC_FUNC_EN that has no name in the SDK. The chip's ROM checks it after every restart. */

//
// REALTEK'S FUNCTIONS
//

void WDGStart(void); /* It's in hal_32k.c like the others, but no header declares it. */

//
// FUNCTIONS
//

// The watchdog is a timer of the chip that restarts it when it runs out. It counts even if the CPU has crashed.
// Realtek's three functions write its only register, at VENDOR_REG_BASE (hal_platform.h). WDG_REG in rtl8195a_wdt.h describes the bits.
void watchdog_setup(void)
{
	// build.ps1 -Program sets this bit, like Realtek's rtl_gdb_ramdebug_jlink.txt, and the chip starts the firmware in RAM.
	// A restart by the watchdog leaves it set, and a second start from the same RAM crashes (seen on the module). Without it, the flash starts.
	// REG_SOC_FUNC_EN (rtl8195a_peri_on.h)
	HAL_PERI_ON_WRITE32(REG_SOC_FUNC_EN, HAL_PERI_ON_READ32(REG_SOC_FUNC_EN) & ~start_from_ram);

	WDGInitial(watchdog_timeout);
	WDGStart();
}

// Sets the timer back to the beginning. Only the main loop calls it, so whatever stops that loop restarts the module.
void watchdog_feed(void)
{
	WDGRefresh();
}
