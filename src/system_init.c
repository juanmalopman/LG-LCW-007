
//
// DEPENDENCIES
//

#include "framework.h"


//
// FUNCTIONS
//

static void internal_stop_dma(void)
{
	// 24.9.1 GMAC Network Control Register
    GMAC_REGS->GMAC_NCR &= ~(GMAC_NCR_TXEN_Msk | GMAC_NCR_RXEN_Msk); // Stop tx and rx data in the GMAC.

	// 24.9.12 GMAC Interrupt Disable Register
    GMAC_REGS->GMAC_IDR = GMAC_IDR_Msk; // Disable all GMAC interrupts. Write only register.
}

static void internal_setup_ram(void)
{
	// Copy initial values for the .data section from Flash to RAM.
    const uint32_t *src = &start_data_flash;
    uint32_t *dst 		= &start_data_ram;

    while (dst < &end_data_ram)
    {
    	*dst = *src;
    	dst++;
    	src++;
    }

	// Variables in .bss section need zeroing out.
    dst = &start_bss_ram;

    while (dst < &end_bss_ram)
	{
        *dst = 0;
        dst++;
    }
}

static void internal_setup_flash(void)
{
	// 25.8.1 Control A
	NVMCTRL_REGS->NVMCTRL_CTRLA &= ~NVMCTRL_CTRLA_RWS_Msk;
	NVMCTRL_REGS->NVMCTRL_CTRLA |= NVMCTRL_CTRLA_RWS(5ul); // 5 wait states for flash reads (slower than 120Mhz).
}

static void internal_setup_clkgen_src(void)
{
	// 28.8.5 Status
	while ( ( OSCCTRL_REGS->OSCCTRL_STATUS & OSCCTRL_STATUS_DFLLRDY_Msk ) == 0 ) { /* Wait for clock synchronization. */ } 

	// 14.8.3 Generator Control - Feed 2MHz (48MHz / 24) to the DPLL
	GCLK_REGS->GCLK_GENCTRL[1] = 	GCLK_GENCTRL_DIV(24)     | /* Division Factor = 24 */
                                 	GCLK_GENCTRL_DIVSEL_DIV1 | /* Linear division mode */
                                    GCLK_GENCTRL_GENEN_Msk   | /* Enable generator clock */
                                    GCLK_GENCTRL_SRC_DFLL;     /* Source = DFLL48M oscillator */

	// 14.8.2 Synchronization Busy
	while ( GCLK_REGS->GCLK_SYNCBUSY & GCLK_SYNCBUSY_GENCTRL_GCLK1 ) { /* Wait for generator synchronization. */ }
}

static void internal_setup_dpll(void)
{
	// 14.8.4 Peripheral Channel Control
	GCLK_REGS->GCLK_PCHCTRL[1] = 	GCLK_PCHCTRL_CHEN_Msk | /* Peripheral channel enabled */
									GCLK_PCHCTRL_GEN_GCLK1; /* Generator 1 selected (2MHz) */

	// 14.8.4 Peripheral Channel Control
	while ( (GCLK_REGS->GCLK_PCHCTRL[1] & GCLK_PCHCTRL_CHEN_Msk) == 0 ) { /* Wait for channel to be enabled */ }

	// 28.8.12 DPLL Control A
	OSCCTRL_REGS->DPLL[0].OSCCTRL_DPLLCTRLA &= ~OSCCTRL_DPLLCTRLA_ENABLE_Msk; /* Disable DPLL */

	// 28.8.15 DPLL Synchronization Busy
	while( OSCCTRL_REGS->DPLL[0].OSCCTRL_DPLLSYNCBUSY & OSCCTRL_DPLLSYNCBUSY_ENABLE_Msk ) { /* Wait for DPLL synchronization */ }

	// 28.8.13 DPLL Ratio Control
	OSCCTRL_REGS->DPLL[0].OSCCTRL_DPLLRATIO = OSCCTRL_DPLLRATIO_LDR(59) | OSCCTRL_DPLLRATIO_LDRFRAC(0);
	// Bits 20:16 – LDRFRAC[4:0] Loop Divider Ratio Fractional Part = 0, F_dpll = F_ref * (LDR + 1 + LDRFRAC / 32).
	// Bits 12:0 – LDR[12:0] Loop Divider Ratio = 59, 120Mhz = 2Mhz * (59 + 1 + 0 / 32) = 2Mhz * 60.

	// 28.8.14 DPLL Control B
	OSCCTRL_REGS->DPLL[0].OSCCTRL_DPLLCTRLB = 0;
	// Bits 26:16 – DIV[10:0] Clock Divider = 0, would make a clock division if XOSC source was used: (fXOSC / 2 × DIV + 1).
	// Bits 7:5 – REFCLK[2:0] Reference Clock Selection = 0, GCLK clock reference.

	// 28.8.12 DPLL Control A
	OSCCTRL_REGS->DPLL[0].OSCCTRL_DPLLCTRLA = OSCCTRL_DPLLCTRLA_ENABLE_Msk; /* Enable DPLLn */

	// 28.8.15 DPLL Synchronization Busy
	while( OSCCTRL_REGS->DPLL[0].OSCCTRL_DPLLSYNCBUSY & OSCCTRL_DPLLSYNCBUSY_ENABLE_Msk ) { /* Wait for DPLL synchronization */ }

	// 28.8.16 DPLL Status
	while( !(OSCCTRL_REGS->DPLL[0].OSCCTRL_DPLLSTATUS & OSCCTRL_DPLLSTATUS_LOCK_Msk) ) { /* Wait for DPLL to reach and lock desired frequency */ }
}

static void internal_switch_clock(void)
{
	// 14.8.3 Generator Control
	GCLK_REGS->GCLK_GENCTRL[0] = GCLK_GENCTRL_DIV(1) | GCLK_GENCTRL_GENEN_Msk | GCLK_GENCTRL_SRC_DPLL0;
	// Bits 31:16 – DIV[15:0] Division Factor = Divide by 1, doesn't matter because we won't be dividing.
	// Bit 12 – DIVSEL Divide Selection = 0, don't divide.
	// Bit 8 – GENEN Generator Enable = 1, enable clock generator.
	// Bits 3:0 – SRC[3:0] Generator Clock Source Selection = 0x07 DPLL0 FDPLL200M0 output.

	// 14.8.2 Synchronization Busy
	while( GCLK_REGS->GCLK_SYNCBUSY & GCLK_SYNCBUSY_GENCTRL_GCLK0 ) { /* Wait for generator synchronization. */ }
}

static void internal_setup_clk_divider(void)
{
	// 15.8.5 CPU Clock Division
	MCLK_REGS->MCLK_CPUDIV = MCLK_CPUDIV_DIV_DIV1;
	// Bits 7:0 – DIV[7:0] CPU Clock Division Factor = 1, divide by 1

	// 15.8.3 Interrupt Flag Status and Clear
	while (!(MCLK_REGS->MCLK_INTFLAG & MCLK_INTFLAG_CKRDY_Msk)) { /* Wait */ }
	// Bit 0 – CKRDY Clock Ready = Set when the synchronous CPU, APBx, and AHBx clocks are stable
}

static void internal_disable_unused_clks(void)
{
	    // ==============================================================================================
	// 15.8.6 AHB Mask
	// ==============================================================================================
	MCLK_REGS->MCLK_AHBMASK = 0b00000000100001100101101111110111U;
	// Bit 23 – NVMCTRL_CACHE Clock Enable
	// Bits 17, 18 – CANn CANn AHB Clock Enable
	// Bit 14 – GMAC GMAC AHB Clock Enable
	// Bit 12 - PAC (Peripheral Access Controller) Clock Enable
	// Bit 11 – "Note: All "Reserved" bits should be set to 1"
	// Bit 9 – DMAC Clock Enable
	// Bit 8 – CMCC Clock Enable
	// Bit 7 – "Note: All "Reserved" bits should be set to 1"
	// Bit 6 – NVMCTRL NVMCTRL AHB Clock Enable
	// Bit 5 – "Note: All "Reserved" bits should be set to 1"
	// Bit 4 – DSU (Debug and Security Unit) Clock Enable
	// Bit 2 – HPB2 AHB-APB Bridge C AHB Clock Enable AHB Clock Enable
    // Bit 1 – HPB1 AHB-APB Bridge B AHB Clock Enable AHB Clock Enable
    // Bit 0 – HPB0 AHB-APB Bridge A AHB Clock Enable AHB Clock Enable
	

    // ==============================================================================================
	// 15.8.7 APBA Mask
	// ==============================================================================================
	MCLK_REGS->MCLK_APBAMASK = 0b00000000000000000001000011111111U;
	// Bit 12 – SERCOM0 APBA Clock Enable
	// Bit  7 – GCLK GCLK APBA Clock Enable
	// Bit  6 – SUPC SUPC APBA Clock Enable
	// Bit  5 – OSC32KCTRL OSC32KCTRL APBA Clock Enable
	// Bit  4 – OSCCTRL OSCCTRL APBA Clock Enable
	// Bit  3 – RSTC RSTC APBA Clock Enable
	// Bit  2 – MCLK MCLK APBA Clock Enable
	// Bit  1 – PM PM APBA Clock Enable
	// Bit  0 – PAC PAC APBA Clock Enable
	

	// ==============================================================================================
	// 15.8.8 APBB Mask
	// ==============================================================================================
	MCLK_REGS->MCLK_APBBMASK = 0b00000000000000000000000000010100U;
	// Bit 4 – PORT PORT APBB Clock Enable
	// Bit 2 – NVMCTRL NVMCTRL APBB Clock Enable


	// ==============================================================================================
	// 15.8.9 APBC Mask
	// ==============================================================================================
	MCLK_REGS->MCLK_APBCMASK = 0b00000000000000000000000010000100U;
	// Bit 7 – PDEC PDEC APBC Mask Clock Enable
	// Bit 2 – GMAC GMAC APBC Mask Clock Enable


    // ==============================================================================================
	// 15.8.10 APBD Mask
	// ==============================================================================================
	MCLK_REGS->MCLK_APBDMASK = 0b00000000000000000000000000000000U;
	// All disabled
}

// Initialize memories and clocks.
void system_init_mcu(void)
{
	// Stop any active DMA from corrupting RAM.
	internal_stop_dma();

	// Initialize RAM variables to startup values.
	internal_setup_ram();

	// Configure flash wait states for a 120MHz clock.
	internal_setup_flash();

	// 1: Configure GCLK Generator 1 to use the internal DFLL48M as a source.
	internal_setup_clkgen_src();

	// 2: Configure the DPLL0 using GCLK1 (48MHz) as the reference. Target frequency: 120 MHz.
	internal_setup_dpll();

	// 3: Switch Main Clock (GCLK0) to use DPLL0 as a source.
	internal_switch_clock();
	
	// 4: Set the CPU Clock Divider to 1.
	internal_setup_clk_divider();
	
	// 5: Disable all non-essential clocks, leaving GPIO (PORT) and Ethernet (GMAC) active.
	internal_disable_unused_clks();
}


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void setupSysTick().

void setupSysTick()
{
	// ==============================================================================================
	// 10.22.2 SysTick Reload Value Register
	// ==============================================================================================
	// SysTick->     offset: LOAD
	// 0xE000E010U           0x00000004U
	(*(volatile uint32_t*)0xE000E014U) = 119999;
	// Sets the decrementing timer value when reseting. When clock runs at 120Mhz decrementing from 119999 to 0 takes 1ms.

	// ==============================================================================================
	// 10.22.3 SysTick Current Value Register
	// ==============================================================================================
	// SysTick->     offset: VAL
	// 0xE000E010U           0x00000008U
	(*(volatile uint32_t*)0xE000E018U) = 0;
	// Current counter value register. Writing anything to it makes it reset.

    // ==============================================================================================
	// 6.3 NVIC programmers model, ARM Cortex M4 Manual
	// ==============================================================================================
	//									  8   4   0
	//									  |   |   |
	(*(volatile uint8_t*) 0xE000ED23U) = 0b00010000U;
	// SysTick system interrupt priority = 1. The highest priority after 0.

	// ==============================================================================================
	// 10.22.1 SysTick Control and Status Register
	// ==============================================================================================
	// SysTick->     offset: CTRL
	// 0xE000E010U           0x00000000U
	(*(volatile uint32_t*)0xE000E010U) = *(uint32_t*)&(struct myBits) { invertMacro(
	// --------------------------------------------------------------------------------------------------
	/*|    B31    |    B30    |    B29    |    B28    |    B27    |    B26    |    B25    |    B24    |*/
			0     ,     0     ,     0     ,     0     ,     0     ,     0     ,     0     ,     0    ,
	// --------------------------------------------------------------------------------------------------
	/*|    B23    |    B22    |    B21    |    B20    |    B19    |    B18    |    B17    |    B16    |*/
			0     ,     0     ,     0     ,     0     ,     0     ,     0     ,     0     ,     0     ,
	// --------------------------------------------------------------------------------------------------
	/*|    B15    |    B14    |    B13    |    B12    |    B11    |    B10    |    B09    |    B08    |*/
			0     ,     0     ,     0     ,     0     ,     0     ,     0     ,     0     ,     0     ,
	// --------------------------------------------------------------------------------------------------
	/*|    B07    |    B06    |    B05    |    B04    |    B03    |    B02    |    B01    |    B00    |*/
			0     ,     0     ,     0     ,     0     ,     0     ,     1     ,     1     ,     1      )};
	// Clock source = MCK. Enable interrupt. Enable decrementing clock.

}


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void setupGPIO().

void setupGPIO()
{
	// ==============================================================================================
	// Configure PB12 as an output. By default, the pin multiplexer (PMUX) is set to GPIO function.
	// ==============================================================================================

	// ==============================================================================================
	// 32.8.1 Data Direction
	// ==============================================================================================
	// PORTB->       offset: DIR
	// 0x41008080U           0x00U
	//									  32  28  24  20  16  12  8   4   0
	//									  |   |   |   |   |   |   |   |   |
	(*(volatile uint32_t*)0x41008080U) = 0b00000000000000000001000000000000U;
	// Bits 31:0 – DIR[31:0] Port Data Direction = 1, I/O pin configured as an output (0 = input)


	// ==============================================================================================
	// 32.8.5 Data Output Value
	// ==============================================================================================
	// PORTB->       offset: OUT
	// 0x41008080U           0x10U
	//									  32  28  24  20  16  12  8   4   0
	//									  |   |   |   |   |   |   |   |   |
	(*(volatile uint32_t*)0x41008090U) = 0b00000000000000000001000000000000U;
	// Bits 31:0 – OUT[31:0] PORT Data Output Value = 1, is high or pull-up if input (0 = low or pull-down)
}


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void setupPWM().

void setupPWM()
{

	// ==============================================================================================
	// 28.15.21 PMC Write Protect Mode Register
	// ==============================================================================================
	// Instance ID:      				24
	// Instance Name:    				SPI0
	// Instance Description:			Serial Peripheral Interface 0
	// PMC->         offset: PMC_PCER0
	// 0x400E0600U           0x000000E4U
	(*(volatile uint32_t*)0x400E06E4U) = 0x504D4300U;
	// WPEN: Write Protect Enable: 0 = Disables the Write Protect if WPKEY corresponds to 0x504D43 (“PMC” in ASCII).

	// ==============================================================================================
	// 28.15.23 PMC Peripheral Clock Enable Register 1
	// ==============================================================================================
	// Instance ID:      				36
	// Instance Name:    				PWM
	// Instance Description:			Pulse Width Modulation Controller
	// PMC->         offset: PMC_PCER1
	// 0x400E0600U           0x00000100U
	//                                                                | Non-initialized designators become "0"
	(*(volatile uint32_t*)0x400E0700U) = *(uint32_t*)&(struct myBits) { .b04 = 1 };


	// ==============================================================================================
	// PWM Lines:
	// PIOC 24 PWML7 PERIPHERAL B
	// PIOC 23 PWML6 PERIPHERAL B
	// PIOC 22 PWML5 PERIPHERAL B
	// PIOC 21 PWML4 PERIPHERAL B
	// ==============================================================================================

	// PIOC->        offset: PIO_PDR
	// 0x400E1200U           0x00000004U
	//                                                                | Non-initialized designators become "0"
	(*(volatile uint32_t*)0x400E1204U) = *(uint32_t*)&(struct myBits) { .b24 = 1, .b23 = 1, .b22 = 1, .b21 = 1 };
	// Disable PIO and let the pin be driven by peripheral.

	// PIOC->        offset: PIO_ABSR
	// 0x400E1200U           0x00000070U
	//									  32  28  24  20  16  12  8   4   0
	//									  |   |   |   |   |   |   |   |   |
	(*(volatile uint32_t*)0x400E1270U) = 0b00000001111000000000000000000000U;
	// Peripheral B and not A.

	// ==============================================================================================
	// 38.7.31 PWM Write Protect Control Register
	// ==============================================================================================
	// PWM->         offset: PWM_WPCR
	// 0x40094000U           0x000000E4U
	(*(volatile uint32_t*)0x400940E4U) = 0x50574DFCU;
	// WPEN: Write Protect Enable: 0 = Disables the Write Protect if WPKEY corresponds to 0x50574D (“PWM” in ASCII).

	// ==============================================================================================
	// 38.7.1 PWM Clock Register
	// ==============================================================================================
	// PWM->         offset: PWM_CLK
	// 0x40094000U           0x00000000U
	(*(volatile uint32_t*)0x40094000U) = 0x00000000U;
	// Clock A and B disabled. You're not feeding these clocks but using MCK as is.

	// ==============================================================================================
	// 38.7.37 PWM Channel Mode Register
	// ==============================================================================================
	// PWM->         offset: PWM_CMR4, 5, 6, 7
	// 0x40094000U           0x00000280U, 0x000002A0U, 0x000002C0U, 0x000002E0U
	//									  32  28  24  20  16  12  8   4   0
	//									  |   |   |   |   |   |   |   |   |
	(*(volatile uint32_t*)0x40094280U) = 0b00000000000000000000000000000000U;
	(*(volatile uint32_t*)0x400942A0U) = 0b00000000000000000000000000000000U;
	(*(volatile uint32_t*)0x400942C0U) = 0b00000000000000000000000000000000U;
	(*(volatile uint32_t*)0x400942E0U) = 0b00000000000000000000000000000000U;
	// Clock B. The period is left aligned. The OCx output waveform (output from the comparator) starts at a (LOW FOR TESTING; BIT 9) high level. The dead-time generator is disabled.

	// ==============================================================================================
	// 38.7.40 PWM Channel Period Register
	// ==============================================================================================
	// PWM->         offset: PWM_CPRD4, 5, 6, 7
	// 0x40094000U           0x0000028CU, 0x000002ACU, 0x000002CCU, 0x000002ECU
	(*(volatile uint32_t*)0x4009428C) = 4000;
	(*(volatile uint32_t*)0x400942ACU) = 4000;
	(*(volatile uint32_t*)0x400942CCU) = 4000;
	(*(volatile uint32_t*)0x400942ECU) = 4000;
	// If counting up to 4000, PWM cycles happen at 21KHz.

	// ==============================================================================================
	// 38.7.38 PWM Channel Duty Cycle Register
	// ==============================================================================================
	// PWM->         offset: WM_CDTY4, 5, 6, 7
	// 0x40094000U           0x00000284U, 0x000002A4U, 0x000002C4U, 0x000002E4U
	(*(volatile uint32_t*)0x40094284U) = 0;
	(*(volatile uint32_t*)0x400942A4U) = 0;
	(*(volatile uint32_t*)0x400942C4U) = 0;
	(*(volatile uint32_t*)0x400942E4U) = 0;
	// 50% duty cycle at startup.

	// You tried to set the registers with the "Update Register"s from the get-go, but they wouldn't ever reach the end of first period to come in effect.

	// ==============================================================================================
	// 38.7.2 PWM Enable Register
	// ==============================================================================================
	// PWM->         offset: PWM_ENA
	// 0x40094000U           0x00000004U
	//							  		  8   4   0
	//									  |   |   |
	(*(volatile uint32_t*)0x40094004U) = 0b11010000U;
	// Enable PWM output for channel x. 8 channels in total.

}


