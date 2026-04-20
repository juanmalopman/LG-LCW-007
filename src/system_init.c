
//
// DEPENDENCIES
//

#include "framework.h"
#include "main.h"
#include "vector_table.h"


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
	MCLK_REGS->MCLK_APBAMASK = 0b00000000000000000001010011111111U;
	// Bit 12 – SERCOM0 APBA Clock Enable
	// Bit 10 – EIC EIC APBA Clock Enable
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

	// 6: Call main();
	main();
}