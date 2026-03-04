
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// Includes.

#include "framework.h"


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void setupMCU().

void setupMCU()
{
	// ==============================================================================================
	// Stop any DMA that would corrupt your RAM.
	// ==============================================================================================

	// ==============================================================================================
	// 24.9.1 GMAC Network Control Register
	// ==============================================================================================
	// GMAC->        offset: NCR
	// 0x42000800U           0x000U
    (*(volatile uint32_t*)0x42000800U) = 0;
    // Reset Value = 0x00000000
    // Bit 3 – TXEN Transmit Enable = 0, disable the GMAC to stop transmitting data
    // Bit 2 – RXEN Receive Enable = 0, disable the GMAC to stop receiveing data

	// ==============================================================================================
	// 24.9.12 GMAC Interrupt Disable Register
	// ==============================================================================================
	// GMAC->        offset: IDR
	// 0x42000800U           0x02CU
    (*(volatile uint32_t*)0x4200082CU) |= 0b00111111111111001111110011111111;
    // 1 = 1: Disables the corresponding interrupt -> Disable all interrupts
    // Bit 1 – RCOMP Receive Complete = 1, disable interrupt for when a frame has been stored in memory.

	// ==============================================================================================
	// Initialized variables need the RAM to be updated with the corresponding values stored in Flash.
	// ==============================================================================================

    uint32_t *source = &sourceInFlashOfInitializedVariablesValuesPointer; // Pointer to where the Flash section containing the RAM values begins
    uint32_t *destination = &startOfInitializedVariablesPointer; // Pointer to where the soon to be initialized RAM .data section begins
	
	// While the pointer to the soon to be initialized variables in RAM hasn't reached the end of the section of initialized RAM variables
    while (destination < &endOfInitializedVariablesPointer)
	{
		// Copy the value stored in Flash to the variable itself in RAM and increment both pointers to continue copying in the while loop
        *destination++ = *source++;
    }

	// ==============================================================================================
	// Uninitialized variables need the RAM to be updated to have all 0 values.
	// ==============================================================================================

    destination = &startOfUninitializedVariablesPointer; // Pointer to where the uninitialized RAM .bss section begins
	// While the pointer to the uninitialized variables in RAM hasn't reached the end of the section of uninitialized RAM variables
    while (destination < &endOfUninitializedVariablesPointer)
	{
		// Make each of the RAM values of uninitialized variables equal to 0 and increment the pointer to continue zeroing in the while loop
        *destination++ = 0;
    }

	// ==============================================================================================
	// STEP 1: Configure NVM controller wait states to use for flash access for a 120MHz clock.
	// ==============================================================================================

	// ==============================================================================================
	// 25.8.1 Control A
	// ==============================================================================================
	// NVMCTRL->     offset: CTRLA
	// 0x41004000U           0x00U
	//									   16  12  8   4   0
	//									   |   |   |   |   |
	(*(volatile uint32_t*)0x41004000U) &= 0b1111000011111111U;
	(*(volatile uint32_t*)0x41004000U) |= 0b0000010100000000U;
	// Bits 11:8 – RWS[3:0] NVM Read Wait States = 5 wait states for flash reads (slower than 120Mhz)


	// ==============================================================================================
	// STEP 2: Configure GCLK Generator 1 to use the internal DFLL48M as a source.
	// ==============================================================================================

	// ==============================================================================================
	// 28.8.5 Status
	// ==============================================================================================
	// STATUS->      offset: STATUS
	// 0x40001000U           0x10U
	//                                                                         | Non-initialized designators become "0"
	while( !((*(volatile uint32_t*)0x40001010U) & *(uint32_t*)&(struct myBits) { .b08 = 1 }) ) { /* Wait */ }
	// Bit 8 – DFLLRDY DFLL Ready = 1, DFLL is stable and ready to be used as a clock source.


	// ==============================================================================================
	// 14.8.3 Generator Control
	// ==============================================================================================
	// GCLK->        offset: GENCTRL1
	// 0x40001C00U           0x24U
	(*(volatile uint32_t*) 0x40001C24U) = *(uint32_t*)&(struct myBits) { invertMacro(
	// --------------------------------------------------------------------------------------------------
	/*|    B31    |    B30    |    B29    |    B28    |    B27    |    B26    |    B25    |    B24    |*/
			0     ,     0     ,     0     ,     0     ,     0     ,     0     ,     0     ,     0    ,
	// --------------------------------------------------------------------------------------------------
	/*|    B23    |    B22    |    B21    |    B20    |    B19    |    B18    |    B17    |    B16    |*/
			0     ,     0     ,     0     ,     1     ,     1     ,     0     ,     0     ,     0     ,
	// --------------------------------------------------------------------------------------------------
	/*|    B15    |    B14    |    B13    |    B12    |    B11    |    B10    |    B09    |    B08    |*/
			0     ,     0     ,     0     ,     0     ,     0     ,     0     ,     0     ,     1     ,
	// --------------------------------------------------------------------------------------------------
	/*|    B07    |    B06    |    B05    |    B04    |    B03    |    B02    |    B01    |    B00    |*/
			0     ,     0     ,     0     ,     0     ,     0     ,     1     ,     1     ,     0      )};
	// Bits 31:16 – DIV[15:0] Division Factor = Divide by 24, can't feed 48Mhz to the DLL
	// Bit 12 – DIVSEL Divide Selection = 0, The Generator clock frequency equals the clock source frequency divided by GENCTRLn.DIV
	// Bit 8 – GENEN Generator Enable = 1, enable clock generator
	// Bits 3:0 – SRC[3:0] Generator Clock Source Selection = 0x06 DFLL DFLL48M oscillator output


	// ==============================================================================================
	// 14.8.2 Synchronization Busy
	// ==============================================================================================
	// GCLK->        offset: SYNCBUSY
	// 0x40001C00U           0x04U
	//                                                                       | Non-initialized designators become "0"
	while( (*(volatile uint32_t*)0x40001C04U) & *(uint32_t*)&(struct myBits) { .b03 = 1 } ) { /* Wait */ }
	// Bit 3 – GENCTRL1 Generator Control 1 Synchronization Busy = Clears when the clk is ready


	// ==============================================================================================
	// STEP 3: Configure the DPLL0 using GCLK1 (48MHz) as the reference. Target frequency: 120 MHz.
	// ==============================================================================================

	// ==============================================================================================
	// 14.8.4 Peripheral Channel Control
	// ==============================================================================================
	// GCLK->     offset: PCHCTRL1
	// 0x40001C00U           0x84U
	(*(volatile uint32_t*) 0x40001C84U) = *(uint32_t*)&(struct myBits) { invertMacro(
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
			0     ,     1     ,     0     ,     0     ,     0     ,     0     ,     0     ,     1      )};
	// Bit 6 – CHEN Channel Enable = 1, The Peripheral Channel is enabled
	// Bits 3:0 – GEN[3:0] Generator Selection = 1, Generic Clock Generator 1 (2Mhz)


	// ==============================================================================================
	// 14.8.4 Peripheral Channel Control
	// ==============================================================================================
	// GCLK->        offset: PCHCTRL1
	// 0x40001C00U           0x84U
	//                                                                         | Non-initialized designators become "0"
	while( !((*(volatile uint32_t*)0x40001C84U) & *(uint32_t*)&(struct myBits) { .b06 = 1 }) ) { /* Wait */ }
	// Bit 6 – CHEN Channel Enable = 1, The Peripheral Channel is enabled


    // ==============================================================================================
	// 28.8.12 DPLL Control A
	// ==============================================================================================
	// OSCCTRL->     offset: DPLL0 DPLLCTRLA
	// 0x40001000U           0x30U
	(*(volatile uint8_t*) 0x40001030U) = 0;
	// Bit 1 – ENABLE DPLL Enable = 0, the DPLLn is disabled


	// ==============================================================================================
	// 28.8.15 DPLL Synchronization Busy
	// ==============================================================================================
	// OSCCTRL->     offset: DPLL0 DPLLSYNCBUSY
	// 0x40001000U           0x3CU
	//                                                                       | Non-initialized designators become "0"
	while( (*(volatile uint32_t*)0x4000103CU) & *(uint32_t*)&(struct myBits) { .b01 = 1 } ) { /* Wait */ }
	// Bit 1 – ENABLE DPLL Enable Synchronization Status = 0, the DPLLnCTRLA.ENABLE bit has been synchronized


	// ==============================================================================================
	// 28.8.13 DPLL Ratio Control
	// ==============================================================================================
	// OSCCTRL->     offset: DPLL0 DPLLRATIO
	// 0x40001000U           0x34U
	(*(volatile uint32_t*) 0x40001034U) = *(uint32_t*)&(struct myBits) { invertMacro(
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
			0     ,     0     ,     1     ,     1     ,     1     ,     0     ,     1     ,     1      )};
	// Bits 20:16 – LDRFRAC[4:0] Loop Divider Ratio Fractional Part = 0, F_dpll = F_ref * (LDR + 1 + LDRFRAC / 32)
	// Bits 12:0 – LDR[12:0] Loop Divider Ratio = 1, 120Mhz = 48Mhz * (1 + 1 + 16 / 32) = 2Mhz * 60


	// ==============================================================================================
	// 28.8.14 DPLL Control B
	// ==============================================================================================
	// OSCCTRL->     offset: DPLL0 DPLLCTRLB
	// 0x40001000U           0x38U
	(*(volatile uint32_t*) 0x40001038U) = 0;
	// Bits 26:16 – DIV[10:0] Clock Divider = 0, would make a clock division if XOSC source was used: (fXOSC / 2 × DIV + 1)
	// Bits 7:5 – REFCLK[2:0] Reference Clock Selection = 0, GCLK clock reference


    // ==============================================================================================
	// 28.8.12 DPLL Control A
	// ==============================================================================================
	// OSCCTRL->     offset: DPLL0 DPLLCTRLA
	// 0x40001000U           0x30U
	//									  8   4   0
	//									  |   |   |
	(*(volatile uint8_t*) 0x40001030U) = 0b00000010U;
	// Bit 1 – ENABLE DPLL Enable = 1, the DPLLn is enabled


	// ==============================================================================================
	// 28.8.15 DPLL Synchronization Busy
	// ==============================================================================================
	// OSCCTRL->     offset: DPLLSYNCBUSY
	// 0x40001000U           0x3CU
	//                                                                       | Non-initialized designators become "0"
	while( (*(volatile uint32_t*)0x4000103CU) & *(uint32_t*)&(struct myBits) { .b01 = 1 } ) { /* Wait */ }
	// Bit 1 – ENABLE DPLL Enable Synchronization Status = 0, the DPLLnCTRLA.ENABLE bit has been synchronized

	// ==============================================================================================
	// 28.8.16 DPLL Status
	// ==============================================================================================
	// OSCCTRL->     offset: DPLL0 DPLLSTATUS
	// 0x40001000U           0x3CU
	//                                                                         | Non-initialized designators become "0"
	while( !((*(volatile uint32_t*)0x40001040U) & *(uint32_t*)&(struct myBits) { .b00 = 1 }) ) { /* Wait */ }
	// Bit 1 – DPLL Lock Status frequency not locked or DPLL disabled = 0. Desired frequency is reached = 1.


	// ==============================================================================================
	// STEP 4: Switch Main Clock (GCLK0) to use DPLL0 as a source.
	// ==============================================================================================

    // ==============================================================================================
	// 14.8.3 Generator Control
	// ==============================================================================================
	// GCLK->        offset: GENCTRL0
	// 0x40001C00U           0x20U
	(*(volatile uint32_t*) 0x40001C20U) = *(uint32_t*)&(struct myBits) { invertMacro(
	// --------------------------------------------------------------------------------------------------
	/*|    B31    |    B30    |    B29    |    B28    |    B27    |    B26    |    B25    |    B24    |*/
			0     ,     0     ,     0     ,     0     ,     0     ,     0     ,     0     ,     0    ,
	// --------------------------------------------------------------------------------------------------
	/*|    B23    |    B22    |    B21    |    B20    |    B19    |    B18    |    B17    |    B16    |*/
			0     ,     0     ,     0     ,     0     ,     0     ,     0     ,     0     ,     1     ,
	// --------------------------------------------------------------------------------------------------
	/*|    B15    |    B14    |    B13    |    B12    |    B11    |    B10    |    B09    |    B08    |*/
			0     ,     0     ,     0     ,     0     ,     0     ,     0     ,     0     ,     1     ,
	// --------------------------------------------------------------------------------------------------
	/*|    B07    |    B06    |    B05    |    B04    |    B03    |    B02    |    B01    |    B00    |*/
			0     ,     0     ,     0     ,     0     ,     0     ,     1     ,     1     ,     1      )};
	// Bits 31:16 – DIV[15:0] Division Factor = Divide by 1, doesn't matter because we won't be dividing
	// Bit 12 – DIVSEL Divide Selection = 0, don't divide
	// Bit 8 – GENEN Generator Enable = 1, enable clock generator
	// Bits 3:0 – SRC[3:0] Generator Clock Source Selection = 0x07 DPLL0 FDPLL200M0 output


	// ==============================================================================================
	// 14.8.2 Synchronization Busy
	// ==============================================================================================
	// GCLK->        offset: SYNCBUSY
	// 0x40001C00U           0x04U
	//                                                                       | Non-initialized designators become "0"
	while( (*(volatile uint32_t*)0x40001C04U) & *(uint32_t*)&(struct myBits) { .b02 = 1 } ) { /* Wait */ }
	// Bit 2 – GENCTRL0 Generator Control 0 Synchronization Busy = Clears when the clk is ready


	// ==============================================================================================
	// STEP 5: Set the CPU Clock Divider to 1.
	// ==============================================================================================

    // ==============================================================================================
	// 15.8.5 CPU Clock Division
	// ==============================================================================================
	// MCLK->        offset: CPUDIV
	// 0x40000800U           0x05U
	//									  8   4   0
	//									  |   |   |
	(*(volatile uint8_t*) 0x40000805U) = 0b00000001U;
	// Bits 7:0 – DIV[7:0] CPU Clock Division Factor = 1, divide by 1


	// ==============================================================================================
	// 15.8.3 Interrupt Flag Status and Clear
	// ==============================================================================================
	// MCLK->        offset: INTFLAG
	// 0x40000800U           0x03U
	while (!(*(volatile uint8_t*)0x40000803U)) { /* Wait */ }
	// Bit 0 – CKRDY Clock Ready = Set when the synchronous CPU, APBx, and AHBx clocks are stable


	// ==============================================================================================
	// STEP 6: Disable all non-essential clocks, leaving GPIO (PORT) and Ethernet (GMAC) active.
	// ==============================================================================================
	
	
    // ==============================================================================================
	// 15.8.6 AHB Mask
	// ==============================================================================================
	// MCLK->        offset: AHBMASK
	// 0x40000800U           0x10U
	//									  32  28  24  20  16  12  8   4   0
	//									  |   |   |   |   |   |   |   |   |
	(*(volatile uint32_t*)0x40000810U) = 0b00000000100001100101101111110111U;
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
	// MCLK->        offset: APBAMASK
	// 0x40000800U           0x14U
	//									  32  28  24  20  16  12  8   4   0
	//									  |   |   |   |   |   |   |   |   |
	(*(volatile uint32_t*)0x40000814U) = 0b00000000000000000001000011111111U;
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
	// MCLK->        offset: APBBMASK
	// 0x40000800U           0x18U
	//									  32  28  24  20  16  12  8   4   0
	//									  |   |   |   |   |   |   |   |   |
	(*(volatile uint32_t*)0x40000818U) = 0b00000000000000000000000000010100U;
	// Bit 4 – PORT PORT APBB Clock Enable
	// Bit 2 – NVMCTRL NVMCTRL APBB Clock Enable


	// ==============================================================================================
	// 15.8.9 APBC Mask
	// ==============================================================================================
	// MCLK->        offset: APBCMASK
	// 0x40000800U           0x1CU
	//									  32  28  24  20  16  12  8   4   0
	//									  |   |   |   |   |   |   |   |   |
	(*(volatile uint32_t*)0x4000081CU) = 0b00000000000000000000000010000100U;
	// Bit 7 – PDEC PDEC APBC Mask Clock Enable
	// Bit 2 – GMAC GMAC APBC Mask Clock Enable


    // ==============================================================================================
	// 15.8.10 APBD Mask
	// ==============================================================================================
	// MCLK->        offset: APBDMASK
	// 0x40000800U           0x20U
	//									  32  28  24  20  16  12  8   4   0
	//									  |   |   |   |   |   |   |   |   |
	(*(volatile uint32_t*)0x40000820U) = 0b00000000000000000000000000000000U;
	// All disabled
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


