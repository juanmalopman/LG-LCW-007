#pragma once

//
// DEPENDENCIES
//

#include "system_init.h"
#include "tick.h"
#include "ethernet.h"
#include "gpio.h"

//
// INLINE FUNCTIONS
//

static inline void dummy_handler(void)
{
#ifndef NDEBUG
    while (1); // Trap execution.
#endif
}

//
// VECTOR TABLE
//

// Microchip ATSAME53J20A Cortex M4 MCU
__attribute__ ((section(".vectors")))
const void* exception_table[170] = {

	/* Core Exceptions (Vectors 0-15) */
	(void*) (&end_stack), 			/* 0: Initial Stack Pointer */
	(void*) system_init_mcu,		/* 1: Reset Handler */
	(void*) dummy_handler,         	/* 2: NMI Handler (sourced from EIC NMI) */
	(void*) dummy_handler,         	/* 3: Hard Fault Handler */
	(void*) dummy_handler,         	/* 4: Memory Management Fault Handler */
	(void*) dummy_handler,         	/* 5: Bus Fault Handler */
	(void*) dummy_handler,         	/* 6: Usage Fault Handler */
	(void*) 0,                    	/* 7: Reserved */
	(void*) 0,                    	/* 8: Reserved */
	(void*) 0,                    	/* 9: Reserved */
	(void*) 0,                    	/* 10: Reserved */
	(void*) dummy_handler,         	/* 11: SVCall Handler */
	(void*) dummy_handler,         	/* 12: Debug Monitor Handler */
	(void*) 0,                    	/* 13: Reserved */
	(void*) dummy_handler,         	/* 14: PendSV Handler */
	(void*) tick_systick_handler, 	/* 15: SysTick */
	
	/* Peripheral Interrupts (Vectors 16-152, IRQ0 to IRQ136) */
	(void*) dummy_handler,     			/* 16: IRQ0 - Power Manager SLEEPRDY */
	(void*) dummy_handler,     			/* 17: IRQ1 - Main Clock CKRDY */
	(void*) dummy_handler,     			/* 18: IRQ2 - OSCTRL XOSCFDY0 */
	(void*) dummy_handler,     			/* 19: IRQ3 - OSCTRL XOSCFAIL1 */
	(void*) dummy_handler,     			/* 20: IRQ4 - OSCTRL DFLLLCKC/DFLLLCKF/DFLLOOB/DFLLRCS */
	(void*) dummy_handler,     			/* 21: IRQ5 - OSCTRL DPLL0LCKR/DPLL0LCKF/DPLL0LTO/DPLL0LDRTO */
	(void*) dummy_handler,     			/* 22: IRQ6 - OSCTRL DPLL1LCKR/DPLL1LCKF/DPLL1LTO */
	(void*) dummy_handler,     			/* 23: IRQ7 - OSC32KCTRL XOSC32KFAIL/XOSC32KRDY */
	(void*) dummy_handler,     			/* 24: IRQ8 - SUPC BOD33RDY/BOD33DET/VREGRDY/VCOREDET */
	(void*) dummy_handler,     			/* 25: IRQ9 - WDT EW */
	(void*) dummy_handler,     			/* 26: IRQ10 - RTC CMP0/CMP1 */
	(void*) dummy_handler,     			/* 27: IRQ11 - RTC CMP2 */
	(void*) dummy_handler,     			/* 28: IRQ12 - EIC EXTINT 0 */
	(void*) gpio_interrupt_button,    	/* 29: IRQ13 - EIC EXTINT 1 */
	(void*) dummy_handler,     			/* 30: IRQ14 - EIC EXTINT 2 */
	(void*) dummy_handler,     			/* 31: IRQ15 - EIC EXTINT 3 */
	(void*) dummy_handler,     			/* 32: IRQ16 - EIC EXTINT 4 */
	(void*) dummy_handler,     			/* 33: IRQ17 - EIC EXTINT 5 */
	(void*) dummy_handler,     			/* 34: IRQ18 - EIC EXTINT 6 */
	(void*) dummy_handler,     			/* 35: IRQ19 - EIC EXTINT 7 */
	(void*) dummy_handler,     			/* 36: IRQ20 - EIC EXTINT 8 */
	(void*) dummy_handler,     			/* 37: IRQ21 - EIC EXTINT 9 */
	(void*) dummy_handler,     			/* 38: IRQ22 - EIC EXTINT 10 */
	(void*) dummy_handler,     			/* 39: IRQ23 - EIC EXTINT 11 */
	(void*) dummy_handler,     			/* 40: IRQ24 - EIC EXTINT 12 */
	(void*) dummy_handler,     			/* 41: IRQ25 - EIC EXTINT 13 */
	(void*) dummy_handler,     			/* 42: IRQ26 - EIC EXTINT 14 */
	(void*) dummy_handler,     			/* 43: IRQ27 - EIC EXTINT 15 */
	(void*) dummy_handler,     			/* 44: IRQ28 - FREQM DONE */
	(void*) dummy_handler,     			/* 45: IRQ29 - NVMCTRL DONE/ADDRE/PROGE/LOCKE/ECCSE/ECCDE/NVME/SUSPE */
	(void*) dummy_handler,     			/* 46: IRQ30 - NVMCTRL SEESFULL/SEESOVF/SEEWRC */
	(void*) dummy_handler,     			/* 47: IRQ31 - DMAC SUSP/TCMPL/TERR Channel 0 */
	(void*) dummy_handler,     			/* 48: IRQ32 - DMAC SUSP/TCMPL/TERR Channel 1 */
	(void*) dummy_handler,     			/* 49: IRQ33 - DMAC SUSP/TCMPL/TERR Channel 2 */
	(void*) dummy_handler,     			/* 50: IRQ34 - DMAC SUSP/TCMPL/TERR Channel 3 */
	(void*) dummy_handler,     			/* 51: IRQ35 - DMAC SUSP/TCMPL/TERR Channels 4 to 31 */
	(void*) dummy_handler,     			/* 52: IRQ36 - EVSYS EVD/OVR Channel 0 */
	(void*) dummy_handler,     			/* 53: IRQ37 - EVSYS EVD/OVR Channel 1 */
	(void*) dummy_handler,     			/* 54: IRQ38 - EVSYS EVD/OVR Channel 2 */
	(void*) dummy_handler,     			/* 55: IRQ39 - EVSYS EVD/OVR Channel 3 */
	(void*) dummy_handler,     			/* 56: IRQ40 - EVSYS EVD/OVR Channels 4 to 11 */
	(void*) dummy_handler,     			/* 57: IRQ41 - PAC ERR */
	(void*) 0,                			/* 58: IRQ42 - Reserved */
	(void*) 0,                			/* 59: IRQ43 - Reserved */
	(void*) 0,                			/* 60: IRQ44 - Reserved */
	(void*) dummy_handler,     			/* 61: IRQ45 - RAM ECC SINGLEE/DUALE */
	(void*) dummy_handler,     			/* 62: IRQ46 - SERCOM0 Interrupt 0 */
	(void*) dummy_handler,	  			/* 63: IRQ47 - SERCOM0 Interrupt 1 */
	(void*) dummy_handler,     			/* 64: IRQ48 - SERCOM0 Interrupt 2 */
	(void*) dummy_handler,     			/* 65: IRQ49 - SERCOM0 Interrupts 3/4/5/7 */
	(void*) dummy_handler,     			/* 66: IRQ50 - SERCOM1 Interrupt 0 */
	(void*) dummy_handler,     			/* 67: IRQ51 - SERCOM1 Interrupt 1 */
	(void*) dummy_handler,     			/* 68: IRQ52 - SERCOM1 Interrupt 2 */
	(void*) dummy_handler,     			/* 69: IRQ53 - SERCOM1 Interrupts 3/4/5/7 */
	(void*) dummy_handler,     			/* 70: IRQ54 - SERCOM2 Interrupt 0 */
	(void*) dummy_handler,     			/* 71: IRQ55 - SERCOM2 Interrupt 1 */
	(void*) dummy_handler,     			/* 72: IRQ56 - SERCOM2 Interrupt 2 */
	(void*) dummy_handler,     			/* 73: IRQ57 - SERCOM2 Interrupts 3/4/5/7 */
	(void*) dummy_handler,     			/* 74: IRQ58 - SERCOM3 Interrupt 0 */
	(void*) dummy_handler,     			/* 75: IRQ59 - SERCOM3 Interrupt 1 */
	(void*) dummy_handler,     			/* 76: IRQ60 - SERCOM3 Interrupt 2 */
	(void*) dummy_handler,     			/* 77: IRQ61 - SERCOM3 Interrupts 3/4/5/7 */
	(void*) dummy_handler,     			/* 78: IRQ62 - SERCOM4 Interrupt 0 */
	(void*) dummy_handler,     			/* 79: IRQ63 - SERCOM4 Interrupt 1 */
	(void*) dummy_handler,     			/* 80: IRQ64 - SERCOM4 Interrupt 2 */
	(void*) dummy_handler,     			/* 81: IRQ65 - SERCOM4 Interrupts 3/4/5/7 */
	(void*) dummy_handler,     			/* 82: IRQ66 - SERCOM5 Interrupt 0 */
	(void*) dummy_handler,     			/* 83: IRQ67 - SERCOM5 Interrupt 1 */
	(void*) dummy_handler,     			/* 84: IRQ68 - SERCOM5 Interrupt 2 */
	(void*) dummy_handler,     			/* 85: IRQ69 - SERCOM5 Interrupts 3/4/5/7 */
	(void*) dummy_handler,     			/* 86: IRQ70 - SERCOM6 Interrupt 0 */
	(void*) dummy_handler,     			/* 87: IRQ71 - SERCOM6 Interrupt 1 */
	(void*) dummy_handler,     			/* 88: IRQ72 - SERCOM6 Interrupt 2 */
	(void*) dummy_handler,     			/* 89: IRQ73 - SERCOM6 Interrupts 3/4/5/7 */
	(void*) dummy_handler,     			/* 90: IRQ74 - SERCOM7 Interrupt 0 */
	(void*) dummy_handler,     			/* 91: IRQ75 - SERCOM7 Interrupt 1 */
	(void*) dummy_handler,     			/* 92: IRQ76 - SERCOM7 Interrupt 2 */
	(void*) dummy_handler,     			/* 93: IRQ77 - SERCOM7 Interrupts 3/4/5/7 */
	(void*) dummy_handler,     			/* 94: IRQ78 - CAN0 LINE 0/1 */
	(void*) dummy_handler,     			/* 95: IRQ79 - CAN1 LINE 0/1 */
	(void*) dummy_handler,     			/* 96: IRQ80 - USB EORSM/DNRSM/EORST/RST/LPM/DCONN/LPMSUSP/DDISC/RAMACER/RXSTP/TXSTP/STALL0/STALL1/SUSPEND/TRFAIL0/TRFAIL1/PERR/UPRSM/WAKEUP */
	(void*) dummy_handler,     			/* 97: IRQ81 - USB SOF/HSOF */
	(void*) dummy_handler,     			/* 98: IRQ82 - USB TRCPT0 0..7 */
	(void*) dummy_handler,     			/* 99: IRQ83 - USB TRCPT1 0..7 */
	(void*) ethernet_interrupt_gmac,    /* 100: IRQ84 - GMAC GMAC/WOL */
	(void*) dummy_handler,     			/* 101: IRQ85 - TCC0 CNT/DFS/ERR/FAULTA/FAULTB/FAULT0/FAULT1/OVF/TRG/UFS */
	(void*) dummy_handler,     			/* 102: IRQ86 - TCC0 MC0 */
	(void*) dummy_handler,     			/* 103: IRQ87 - TCC0 MC1 */
	(void*) dummy_handler,     			/* 104: IRQ88 - TCC0 MC2 */
	(void*) dummy_handler,     			/* 105: IRQ89 - TCC0 MC3 */
	(void*) dummy_handler,     			/* 106: IRQ90 - TCC0 MC4 */
	(void*) dummy_handler,     			/* 107: IRQ91 - TCC0 MC5 */
	(void*) dummy_handler,     			/* 108: IRQ92 - TCC1 CNT/DFS/ERR/FAULTA/FAULTB/FAULT0/FAULT1/OVF/TRG/UFS */
	(void*) dummy_handler,     			/* 109: IRQ93 - TCC1 MC0 */
	(void*) dummy_handler,     			/* 110: IRQ94 - TCC1 MC1 */
	(void*) dummy_handler,     			/* 111: IRQ95 - TCC1 MC2 */
	(void*) dummy_handler,     			/* 112: IRQ96 - TCC1 MC3 */
	(void*) dummy_handler,     			/* 113: IRQ97 - TCC2 CNT/DFS/ERR/FAULTA/FAULTB/FAULT0/FAULT1/OVF/TRG/UFS */
	(void*) dummy_handler,     			/* 114: IRQ98 - TCC2 MC0 */
	(void*) dummy_handler,     			/* 115: IRQ99 - TCC2 MC1 */
	(void*) dummy_handler,     			/* 116: IRQ100 - TCC2 MC2 */
	(void*) dummy_handler,     			/* 117: IRQ101 - TCC3 CNT/DFS/ERR/FAULTA/FAULTB/FAULT0/FAULT1/OVF/TRG/UFS */
	(void*) dummy_handler,     			/* 118: IRQ102 - TCC3 MC0 */
	(void*) dummy_handler,     			/* 119: IRQ103 - TCC3 MC1 */
	(void*) dummy_handler,     			/* 120: IRQ104 - TCC4 CNT/DFS/ERR/FAULTA/FAULTB/FAULT0/FAULT1/OVF/TRG/UFS */
	(void*) dummy_handler,     			/* 121: IRQ105 - TCC4 MC0 */
	(void*) dummy_handler,     			/* 122: IRQ106 - TCC4 MC1 */
	(void*) dummy_handler,     			/* 123: IRQ107 - TC0 ERR/OVF */
	(void*) dummy_handler,     			/* 124: IRQ108 - TC0 MC0 */
	(void*) dummy_handler,     			/* 125: IRQ109 - TC0 MC1 */
	(void*) dummy_handler,     			/* 126: IRQ110 - TC1 ERR/OVF */
	(void*) dummy_handler,     			/* 127: IRQ111 - TC1 MC0 */
	(void*) dummy_handler,     			/* 128: IRQ112 - TC1 MC1 */
	(void*) dummy_handler,     			/* 129: IRQ113 - TC2 ERR/OVF */
	(void*) dummy_handler,     			/* 130: IRQ114 - TC2 MC0 */
	(void*) dummy_handler,     			/* 131: IRQ115 - TC2 MC1 */
	(void*) dummy_handler,     			/* 132: IRQ116 - TC3 ERR/OVF */
	(void*) dummy_handler,     			/* 133: IRQ117 - TC3 MC0 */
	(void*) dummy_handler,     			/* 134: IRQ118 - TC3 MC1 */
	(void*) dummy_handler,     			/* 135: IRQ119 - TC4 ERR/OVF */
	(void*) dummy_handler,     			/* 136: IRQ120 - TC4 MC0 */
	(void*) dummy_handler,     			/* 137: IRQ121 - TC4 MC1 */
	(void*) dummy_handler,     			/* 138: IRQ122 - TC5 ERR/OVF */
	(void*) dummy_handler,     			/* 139: IRQ123 - TC5 MC0 */
	(void*) dummy_handler,     			/* 140: IRQ124 - TC5 MC1 */
	(void*) dummy_handler,     			/* 141: IRQ125 - TC6 ERR/OVF */
	(void*) dummy_handler,     			/* 142: IRQ126 - TC6 MC0 */
	(void*) dummy_handler,     			/* 143: IRQ127 - TC6 MC1 */
	(void*) dummy_handler,     			/* 144: IRQ128 - TC7 ERR/OVF */
	(void*) dummy_handler,     			/* 145: IRQ129 - TC7 MC0 */
	(void*) dummy_handler,     			/* 146: IRQ130 - TC7 MC1 */
	(void*) dummy_handler,     			/* 147: IRQ131 - PDEC DIR/ERR/OVF/VLC */
	(void*) dummy_handler,     			/* 148: IRQ132 - PDEC MC0 */
	(void*) dummy_handler,     			/* 149: IRQ133 - PDEC MC1 */
	(void*) dummy_handler,     			/* 150: IRQ134 - ADC0 OVERRUN/WINMON */
	(void*) dummy_handler,     			/* 151: IRQ135 - ADC0 RESRDY */
	(void*) dummy_handler,     			/* 152: IRQ136 - ADC1 OVERRUN/WINMON */
	(void*) dummy_handler,     			/* 153: IRQ137 - ADC1 RESRDY */
	(void*) dummy_handler,     			/* 154: IRQ138 - AC COMPO/COMP1/WINO */
	(void*) dummy_handler,     			/* 155: IRQ139 - DAC OVERRUN0/OVERRUN1 */
	(void*) dummy_handler,     			/* 156: IRQ140 - DAC UNDERRUN0/UNDERRUN1 */
	(void*) dummy_handler,     			/* 157: IRQ141 - DAC EMPTY0 */
	(void*) dummy_handler,     			/* 158: IRQ142 - DAC EMPTY1 */
	(void*) dummy_handler,     			/* 159: IRQ143 - DAC RESRDY0 */
	(void*) dummy_handler,     			/* 160: IRQ144 - DAC RESRDY1 */
	(void*) dummy_handler,     			/* 161: IRQ145 - I2S RXOR0/RXOR1/RXRDY0/RXRDY1/TXRDY0/TXRDY1/TXUR0/TXUR1 */
	(void*) dummy_handler,     			/* 162: IRQ146 - PCC DRDY/OVRE */
	(void*) dummy_handler,     			/* 163: IRQ147 - AES ENCCMP/GFMCMP */
	(void*) dummy_handler,     			/* 164: IRQ148 - TRNG DATARDY */
	(void*) dummy_handler,     			/* 165: IRQ149 - ICM All Interrupts */
	(void*) 0,                			/* 166: IRQ150 - Reserved */
	(void*) dummy_handler,     			/* 167: IRQ151 - QSPI RXC/DRE/TXC/ERROR/CSRISE/INSTREND */
	(void*) dummy_handler,     			/* 168: IRQ152 - SDHC0 All Interrupts */
	(void*) dummy_handler      			/* 169: IRQ153 - SDHC1 All Interrupts */
};

