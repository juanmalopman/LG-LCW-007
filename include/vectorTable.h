#pragma once

//
// DEPENDENCIES
//


//
// FORWARD DECLARATIONS
//

int main(void);
void dummyHandler(void);
void sysTick(void);
void interruptI2CAMATCH(void);
void interruptI2CDRDY(void);
void interruptI2CPREC(void);
void interruptGMAC(void);

// ============================================================================================================
// Microchip ATSAME53J19A Cortex M4 MCU
// ============================================================================================================

//=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
//-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-
//=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
// Vector table. Assignment of handler functions.

#include "system_init.h"

#pragma once

//
// DEPENDENCIES
//


//
// FORWARD DECLARATIONS
//

__attribute__ ((section(".vectors")))
const void* exception_table[170] = {

	/* Core Exceptions (Vectors 0-15) */
	(void*) (&endOfStackPointer), /* 0: Initial Stack Pointer */
	(void*) main,			      /* 1: main(); -> "Reset Handler" */
	(void*) dummyHandler,         /* 2: NMI Handler (sourced from EIC NMI) */
	(void*) dummyHandler,         /* 3: Hard Fault Handler */
	(void*) dummyHandler,         /* 4: Memory Management Fault Handler */
	(void*) dummyHandler,         /* 5: Bus Fault Handler */
	(void*) dummyHandler,         /* 6: Usage Fault Handler */
	(void*) 0,                    /* 7: Reserved */
	(void*) 0,                    /* 8: Reserved */
	(void*) 0,                    /* 9: Reserved */
	(void*) 0,                    /* 10: Reserved */
	(void*) dummyHandler,         /* 11: SVCall Handler */
	(void*) dummyHandler,         /* 12: Debug Monitor Handler */
	(void*) 0,                    /* 13: Reserved */
	(void*) dummyHandler,         /* 14: PendSV Handler */
	(void*) sysTick,		      /* 15: sysTick(); -> "SysTick" */
	
	/* Peripheral Interrupts (Vectors 16-152, IRQ0 to IRQ136) */
	(void*) dummyHandler,     /* 16: IRQ0 - Power Manager SLEEPRDY */
	(void*) dummyHandler,     /* 17: IRQ1 - Main Clock CKRDY */
	(void*) dummyHandler,     /* 18: IRQ2 - OSCTRL XOSCFDY0 */
	(void*) dummyHandler,     /* 19: IRQ3 - OSCTRL XOSCFAIL1 */
	(void*) dummyHandler,     /* 20: IRQ4 - OSCTRL DFLLLCKC/DFLLLCKF/DFLLOOB/DFLLRCS */
	(void*) dummyHandler,     /* 21: IRQ5 - OSCTRL DPLL0LCKR/DPLL0LCKF/DPLL0LTO/DPLL0LDRTO */
	(void*) dummyHandler,     /* 22: IRQ6 - OSCTRL DPLL1LCKR/DPLL1LCKF/DPLL1LTO */
	(void*) dummyHandler,     /* 23: IRQ7 - OSC32KCTRL XOSC32KFAIL/XOSC32KRDY */
	(void*) dummyHandler,     /* 24: IRQ8 - SUPC BOD33RDY/BOD33DET/VREGRDY/VCOREDET */
	(void*) dummyHandler,     /* 25: IRQ9 - WDT EW */
	(void*) dummyHandler,     /* 26: IRQ10 - RTC CMP0/CMP1 */
	(void*) dummyHandler,     /* 27: IRQ11 - RTC CMP2 */
	(void*) dummyHandler,     /* 28: IRQ12 - EIC EXTINT 0 */
	(void*) dummyHandler,     /* 29: IRQ13 - EIC EXTINT 1 */
	(void*) dummyHandler,     /* 30: IRQ14 - EIC EXTINT 2 */
	(void*) dummyHandler,     /* 31: IRQ15 - EIC EXTINT 3 */
	(void*) dummyHandler,     /* 32: IRQ16 - EIC EXTINT 4 */
	(void*) dummyHandler,     /* 33: IRQ17 - EIC EXTINT 5 */
	(void*) dummyHandler,     /* 34: IRQ18 - EIC EXTINT 6 */
	(void*) dummyHandler,     /* 35: IRQ19 - EIC EXTINT 7 */
	(void*) dummyHandler,     /* 36: IRQ20 - EIC EXTINT 8 */
	(void*) dummyHandler,     /* 37: IRQ21 - EIC EXTINT 9 */
	(void*) dummyHandler,     /* 38: IRQ22 - EIC EXTINT 10 */
	(void*) dummyHandler,     /* 39: IRQ23 - EIC EXTINT 11 */
	(void*) dummyHandler,     /* 40: IRQ24 - EIC EXTINT 12 */
	(void*) dummyHandler,     /* 41: IRQ25 - EIC EXTINT 13 */
	(void*) dummyHandler,     /* 42: IRQ26 - EIC EXTINT 14 */
	(void*) dummyHandler,     /* 43: IRQ27 - EIC EXTINT 15 */
	(void*) dummyHandler,     /* 44: IRQ28 - FREQM DONE */
	(void*) dummyHandler,     /* 45: IRQ29 - NVMCTRL DONE/ADDRE/PROGE/LOCKE/ECCSE/ECCDE/NVME/SUSPE */
	(void*) dummyHandler,     /* 46: IRQ30 - NVMCTRL SEESFULL/SEESOVF/SEEWRC */
	(void*) dummyHandler,     /* 47: IRQ31 - DMAC SUSP/TCMPL/TERR Channel 0 */
	(void*) dummyHandler,     /* 48: IRQ32 - DMAC SUSP/TCMPL/TERR Channel 1 */
	(void*) dummyHandler,     /* 49: IRQ33 - DMAC SUSP/TCMPL/TERR Channel 2 */
	(void*) dummyHandler,     /* 50: IRQ34 - DMAC SUSP/TCMPL/TERR Channel 3 */
	(void*) dummyHandler,     /* 51: IRQ35 - DMAC SUSP/TCMPL/TERR Channels 4 to 31 */
	(void*) dummyHandler,     /* 52: IRQ36 - EVSYS EVD/OVR Channel 0 */
	(void*) dummyHandler,     /* 53: IRQ37 - EVSYS EVD/OVR Channel 1 */
	(void*) dummyHandler,     /* 54: IRQ38 - EVSYS EVD/OVR Channel 2 */
	(void*) dummyHandler,     /* 55: IRQ39 - EVSYS EVD/OVR Channel 3 */
	(void*) dummyHandler,     /* 56: IRQ40 - EVSYS EVD/OVR Channels 4 to 11 */
	(void*) dummyHandler,     /* 57: IRQ41 - PAC ERR */
	(void*) 0,                /* 58: IRQ42 - Reserved */
	(void*) 0,                /* 59: IRQ43 - Reserved */
	(void*) 0,                /* 60: IRQ44 - Reserved */
	(void*) dummyHandler,     /* 61: IRQ45 - RAM ECC SINGLEE/DUALE */
	(void*) dummyHandler,     /* 62: IRQ46 - SERCOM0 Interrupt 0 */
	(void*) interruptI2CAMATCH, /* 63: IRQ47 - SERCOM0 Interrupt 1 */
	(void*) interruptI2CDRDY,   /* 64: IRQ48 - SERCOM0 Interrupt 2 */
	(void*) interruptI2CPREC,   /* 65: IRQ49 - SERCOM0 Interrupts 3/4/5/7 */
	(void*) dummyHandler,     /* 66: IRQ50 - SERCOM1 Interrupt 0 */
	(void*) dummyHandler,     /* 67: IRQ51 - SERCOM1 Interrupt 1 */
	(void*) dummyHandler,     /* 68: IRQ52 - SERCOM1 Interrupt 2 */
	(void*) dummyHandler,     /* 69: IRQ53 - SERCOM1 Interrupts 3/4/5/7 */
	(void*) dummyHandler,     /* 70: IRQ54 - SERCOM2 Interrupt 0 */
	(void*) dummyHandler,     /* 71: IRQ55 - SERCOM2 Interrupt 1 */
	(void*) dummyHandler,     /* 72: IRQ56 - SERCOM2 Interrupt 2 */
	(void*) dummyHandler,     /* 73: IRQ57 - SERCOM2 Interrupts 3/4/5/7 */
	(void*) dummyHandler,     /* 74: IRQ58 - SERCOM3 Interrupt 0 */
	(void*) dummyHandler,     /* 75: IRQ59 - SERCOM3 Interrupt 1 */
	(void*) dummyHandler,     /* 76: IRQ60 - SERCOM3 Interrupt 2 */
	(void*) dummyHandler,     /* 77: IRQ61 - SERCOM3 Interrupts 3/4/5/7 */
	(void*) dummyHandler,     /* 78: IRQ62 - SERCOM4 Interrupt 0 */
	(void*) dummyHandler,     /* 79: IRQ63 - SERCOM4 Interrupt 1 */
	(void*) dummyHandler,     /* 80: IRQ64 - SERCOM4 Interrupt 2 */
	(void*) dummyHandler,     /* 81: IRQ65 - SERCOM4 Interrupts 3/4/5/7 */
	(void*) dummyHandler,     /* 82: IRQ66 - SERCOM5 Interrupt 0 */
	(void*) dummyHandler,     /* 83: IRQ67 - SERCOM5 Interrupt 1 */
	(void*) dummyHandler,     /* 84: IRQ68 - SERCOM5 Interrupt 2 */
	(void*) dummyHandler,     /* 85: IRQ69 - SERCOM5 Interrupts 3/4/5/7 */
	(void*) dummyHandler,     /* 86: IRQ70 - SERCOM6 Interrupt 0 */
	(void*) dummyHandler,     /* 87: IRQ71 - SERCOM6 Interrupt 1 */
	(void*) dummyHandler,     /* 88: IRQ72 - SERCOM6 Interrupt 2 */
	(void*) dummyHandler,     /* 89: IRQ73 - SERCOM6 Interrupts 3/4/5/7 */
	(void*) dummyHandler,     /* 90: IRQ74 - SERCOM7 Interrupt 0 */
	(void*) dummyHandler,     /* 91: IRQ75 - SERCOM7 Interrupt 1 */
	(void*) dummyHandler,     /* 92: IRQ76 - SERCOM7 Interrupt 2 */
	(void*) dummyHandler,     /* 93: IRQ77 - SERCOM7 Interrupts 3/4/5/7 */
	(void*) dummyHandler,     /* 94: IRQ78 - CAN0 LINE 0/1 */
	(void*) dummyHandler,     /* 95: IRQ79 - CAN1 LINE 0/1 */
	(void*) dummyHandler,     /* 96: IRQ80 - USB EORSM/DNRSM/EORST/RST/LPM/DCONN/LPMSUSP/DDISC/RAMACER/RXSTP/TXSTP/STALL0/STALL1/SUSPEND/TRFAIL0/TRFAIL1/PERR/UPRSM/WAKEUP */
	(void*) dummyHandler,     /* 97: IRQ81 - USB SOF/HSOF */
	(void*) dummyHandler,     /* 98: IRQ82 - USB TRCPT0 0..7 */
	(void*) dummyHandler,     /* 99: IRQ83 - USB TRCPT1 0..7 */
	(void*) interruptGMAC,    /* 100: IRQ84 - GMAC GMAC/WOL */
	(void*) dummyHandler,     /* 101: IRQ85 - TCC0 CNT/DFS/ERR/FAULTA/FAULTB/FAULT0/FAULT1/OVF/TRG/UFS */
	(void*) dummyHandler,     /* 102: IRQ86 - TCC0 MC0 */
	(void*) dummyHandler,     /* 103: IRQ87 - TCC0 MC1 */
	(void*) dummyHandler,     /* 104: IRQ88 - TCC0 MC2 */
	(void*) dummyHandler,     /* 105: IRQ89 - TCC0 MC3 */
	(void*) dummyHandler,     /* 106: IRQ90 - TCC0 MC4 */
	(void*) dummyHandler,     /* 107: IRQ91 - TCC0 MC5 */
	(void*) dummyHandler,     /* 108: IRQ92 - TCC1 CNT/DFS/ERR/FAULTA/FAULTB/FAULT0/FAULT1/OVF/TRG/UFS */
	(void*) dummyHandler,     /* 109: IRQ93 - TCC1 MC0 */
	(void*) dummyHandler,     /* 110: IRQ94 - TCC1 MC1 */
	(void*) dummyHandler,     /* 111: IRQ95 - TCC1 MC2 */
	(void*) dummyHandler,     /* 112: IRQ96 - TCC1 MC3 */
	(void*) dummyHandler,     /* 113: IRQ97 - TCC2 CNT/DFS/ERR/FAULTA/FAULTB/FAULT0/FAULT1/OVF/TRG/UFS */
	(void*) dummyHandler,     /* 114: IRQ98 - TCC2 MC0 */
	(void*) dummyHandler,     /* 115: IRQ99 - TCC2 MC1 */
	(void*) dummyHandler,     /* 116: IRQ100 - TCC2 MC2 */
	(void*) dummyHandler,     /* 117: IRQ101 - TCC3 CNT/DFS/ERR/FAULTA/FAULTB/FAULT0/FAULT1/OVF/TRG/UFS */
	(void*) dummyHandler,     /* 118: IRQ102 - TCC3 MC0 */
	(void*) dummyHandler,     /* 119: IRQ103 - TCC3 MC1 */
	(void*) dummyHandler,     /* 120: IRQ104 - TCC4 CNT/DFS/ERR/FAULTA/FAULTB/FAULT0/FAULT1/OVF/TRG/UFS */
	(void*) dummyHandler,     /* 121: IRQ105 - TCC4 MC0 */
	(void*) dummyHandler,     /* 122: IRQ106 - TCC4 MC1 */
	(void*) dummyHandler,     /* 123: IRQ107 - TC0 ERR/OVF */
	(void*) dummyHandler,     /* 124: IRQ108 - TC0 MC0 */
	(void*) dummyHandler,     /* 125: IRQ109 - TC0 MC1 */
	(void*) dummyHandler,     /* 126: IRQ110 - TC1 ERR/OVF */
	(void*) dummyHandler,     /* 127: IRQ111 - TC1 MC0 */
	(void*) dummyHandler,     /* 128: IRQ112 - TC1 MC1 */
	(void*) dummyHandler,     /* 129: IRQ113 - TC2 ERR/OVF */
	(void*) dummyHandler,     /* 130: IRQ114 - TC2 MC0 */
	(void*) dummyHandler,     /* 131: IRQ115 - TC2 MC1 */
	(void*) dummyHandler,     /* 132: IRQ116 - TC3 ERR/OVF */
	(void*) dummyHandler,     /* 133: IRQ117 - TC3 MC0 */
	(void*) dummyHandler,     /* 134: IRQ118 - TC3 MC1 */
	(void*) dummyHandler,     /* 135: IRQ119 - TC4 ERR/OVF */
	(void*) dummyHandler,     /* 136: IRQ120 - TC4 MC0 */
	(void*) dummyHandler,     /* 137: IRQ121 - TC4 MC1 */
	(void*) dummyHandler,     /* 138: IRQ122 - TC5 ERR/OVF */
	(void*) dummyHandler,     /* 139: IRQ123 - TC5 MC0 */
	(void*) dummyHandler,     /* 140: IRQ124 - TC5 MC1 */
	(void*) dummyHandler,     /* 141: IRQ125 - TC6 ERR/OVF */
	(void*) dummyHandler,     /* 142: IRQ126 - TC6 MC0 */
	(void*) dummyHandler,     /* 143: IRQ127 - TC6 MC1 */
	(void*) dummyHandler,     /* 144: IRQ128 - TC7 ERR/OVF */
	(void*) dummyHandler,     /* 145: IRQ129 - TC7 MC0 */
	(void*) dummyHandler,     /* 146: IRQ130 - TC7 MC1 */
	(void*) dummyHandler,     /* 147: IRQ131 - PDEC DIR/ERR/OVF/VLC */
	(void*) dummyHandler,     /* 148: IRQ132 - PDEC MC0 */
	(void*) dummyHandler,     /* 149: IRQ133 - PDEC MC1 */
	(void*) dummyHandler,     /* 150: IRQ134 - ADC0 OVERRUN/WINMON */
	(void*) dummyHandler,     /* 151: IRQ135 - ADC0 RESRDY */
	(void*) dummyHandler,     /* 152: IRQ136 - ADC1 OVERRUN/WINMON */
	(void*) dummyHandler,     /* 153: IRQ137 - ADC1 RESRDY */
	(void*) dummyHandler,     /* 154: IRQ138 - AC COMPO/COMP1/WINO */
	(void*) dummyHandler,     /* 155: IRQ139 - DAC OVERRUN0/OVERRUN1 */
	(void*) dummyHandler,     /* 156: IRQ140 - DAC UNDERRUN0/UNDERRUN1 */
	(void*) dummyHandler,     /* 157: IRQ141 - DAC EMPTY0 */
	(void*) dummyHandler,     /* 158: IRQ142 - DAC EMPTY1 */
	(void*) dummyHandler,     /* 159: IRQ143 - DAC RESRDY0 */
	(void*) dummyHandler,     /* 160: IRQ144 - DAC RESRDY1 */
	(void*) dummyHandler,     /* 161: IRQ145 - I2S RXOR0/RXOR1/RXRDY0/RXRDY1/TXRDY0/TXRDY1/TXUR0/TXUR1 */
	(void*) dummyHandler,     /* 162: IRQ146 - PCC DRDY/OVRE */
	(void*) dummyHandler,     /* 163: IRQ147 - AES ENCCMP/GFMCMP */
	(void*) dummyHandler,     /* 164: IRQ148 - TRNG DATARDY */
	(void*) dummyHandler,     /* 165: IRQ149 - ICM All Interrupts */
	(void*) 0,                /* 166: IRQ150 - Reserved */
	(void*) dummyHandler,     /* 167: IRQ151 - QSPI RXC/DRE/TXC/ERROR/CSRISE/INSTREND */
	(void*) dummyHandler,     /* 168: IRQ152 - SDHC0 All Interrupts */
	(void*) dummyHandler      /* 169: IRQ153 - SDHC1 All Interrupts */
};