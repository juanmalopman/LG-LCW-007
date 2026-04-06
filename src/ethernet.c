
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// Includes.

#include "framework.h"
#include "tick.h"
#include "secrets.h"

// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// Global variables.

__attribute__((aligned(8))) rxDescriptorGMAC rxDescriptors[RX_BUFFER_QUANTITY] = {0};
__attribute__((aligned(8))) uint8_t rxBuffers[RX_BUFFER_QUANTITY][RX_BUFFER_SIZE];
uint8_t rxDescriptorToReadFrom = RX_BUFFER_QUANTITY - 1;
rxDescriptorGMAC *rxDescriptor = (rxDescriptorGMAC *)&rxDescriptors[0];
uint8_t *rxBuffer = (uint8_t *)&rxBuffers[0];
__attribute__((aligned(8))) txDescriptorGMAC txDescriptor = {0};
__attribute__((aligned(8))) uint8_t txBuffer[TX_BUFFER_SIZE];
uint32_t sequenceMCU = 0;
uint8_t macRemoteHost[6] = {0};
uint8_t ipRemoteHost[4] = {0};
uint16_t portRemoteHost = 0;
uint32_t sequenceRemoteHost = 0;
uint8_t ipHasBeenBroadcasted = 0;
uint32_t ipHeaderLength = 0;
uint16_t receivedTcpPayloadLength = 0;
volatile uint16_t lamp_red = 0; // LEDs have 8 bit PWM but are separated in 2 circuits for each channel
volatile uint16_t lamp_green = 0;
volatile uint16_t lamp_blue = 0;
volatile uint16_t lamp_white = 0;
volatile bool i2c_lights_update_pending = 0;
uint8_t whatIsCurrentStateOfLighting = 0;
volatile bool specialRequestGET = 0;
// Client Mode Globals (For updating the Public IP elsewhere by acting as a client)
uint8_t macGateway[6] = {0};             // We need to learn this via ARP
uint8_t clientState = 0; 
// 0 = Idle, 1 = ARP Sent, 2 = SYN Sent, 3 = Connected/Request Sent

// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// Functions.

// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void setupGMAC().

void setupGMAC()
{
	setupPinsGMAC();
	setupConfGMAC();
	ipHasBeenBroadcasted = 0;
}


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void setupPinsGMAC().

void setupPinsGMAC()
{
	// ==============================================================================================
	// Configutre GMAC pins multiplexing. Peripheral 'L' = GMAC
	// ==============================================================================================
	// SIGNAL:		PIN#:		PINPORT:
	// REFCK		31			PA14
    // TXEN			36			PA17
	// TXD0			37			PA18
	// TXD1			38			PA19
	// CRSDV		35			PA16	
	// RXD0			30			PA13
	// RXD1			29			PA12
	// RXER			32 (GND)	PA15
	// MDC			27			PB14
	// MDIO			28			PB15
	// 

	// ==============================================================================================
	// 32.8.13 Peripheral Multiplexing n
	// ==============================================================================================
	// PORTA->       offset: PMUX
	// 0x41008000U           0x30 + n*0x01 [n=0..15]
	(*(volatile uint8_t*)0x41008036U) = 0xBBU;
	// Bits 7:4 – PMUXO[3:0] Peripheral Multiplexing for Odd-Numbered Pin = (PA13) 0xB, Peripheral function L selected 
	// Bits 3:0 – PMUXE[3:0] Peripheral Multiplexing for Even-Numbered Pin = (PA12) 0xB, Peripheral function L selected
	(*(volatile uint8_t*)0x41008037U) = 0xBBU;
	// Bits 7:4 – PMUXO[3:0] Peripheral Multiplexing for Odd-Numbered Pin = (PA15) 0xB, Peripheral function L selected 
	// Bits 3:0 – PMUXE[3:0] Peripheral Multiplexing for Even-Numbered Pin = (PA14) 0xB, Peripheral function L selected
	(*(volatile uint8_t*)0x41008038U) = 0xBBU;
	// Bits 7:4 – PMUXO[3:0] Peripheral Multiplexing for Odd-Numbered Pin = (PA17) 0xB, Peripheral function L selected 
	// Bits 3:0 – PMUXE[3:0] Peripheral Multiplexing for Even-Numbered Pin = (PA16) 0xB, Peripheral function L selected
	(*(volatile uint8_t*)0x41008039U) = 0xBBU;
	// Bits 7:4 – PMUXO[3:0] Peripheral Multiplexing for Odd-Numbered Pin = (PA19) 0xB, Peripheral function L selected 
	// Bits 3:0 – PMUXE[3:0] Peripheral Multiplexing for Even-Numbered Pin = (PA18) 0xB, Peripheral function L selected
	// PORTB->       offset: PMUX
	// 0x41008080U           0x30 + n*0x01 [n=0..15]
	(*(volatile uint8_t*)0x410080B7U) = 0xBBU;
	// Bits 7:4 – PMUXO[3:0] Peripheral Multiplexing for Odd-Numbered Pin = (PB15) 0xB, Peripheral function L selected 
	// Bits 3:0 – PMUXE[3:0] Peripheral Multiplexing for Even-Numbered Pin = (PB14) 0xB, Peripheral function L selected


	// ==============================================================================================
	// 32.8.13 Peripheral Multiplexing n
	// ==============================================================================================
	// PORTA->       offset: PINCFG
	// 0x41008000U           0x40 + n*0x01 [n=0..31]
	//									 8   4   0
	//									 |   |   |
	(*(volatile uint8_t*)0x4100804CU) = 0b00000011U;
	// Bit 1 – INEN Input Enable = 1, Input buffer for the I/O pin is enabled, and the input value will be sampled when required.
	// Bit 0 – – PMUXEN Peripheral Multiplexer Enable = 1, (PA12) enables the peripheral selection in PMUXn to control the pad.
	//									 8   4   0
	//									 |   |   |
	(*(volatile uint8_t*)0x4100804DU) = 0b00000011U;
	// Bit 1 – INEN Input Enable = 1, Input buffer for the I/O pin is enabled, and the input value will be sampled when required.
	// Bit 0 – – PMUXEN Peripheral Multiplexer Enable = 1, (PA13) enables the peripheral selection in PMUXn to control the pad.
	//									 8   4   0
	//									 |   |   |
	(*(volatile uint8_t*)0x4100804EU) = 0b00000011U;
	// Bit 1 – INEN Input Enable = 1, Input buffer for the I/O pin is enabled, and the input value will be sampled when required.
	// Bit 0 – – PMUXEN Peripheral Multiplexer Enable = 1, (PA14) enables the peripheral selection in PMUXn to control the pad.
	//									 8   4   0
	//									 |   |   |
	(*(volatile uint8_t*)0x4100804FU) = 0b00000011U;
	// Bit 1 – INEN Input Enable = 1, Input buffer for the I/O pin is enabled, and the input value will be sampled when required.
	// Bit 0 – – PMUXEN Peripheral Multiplexer Enable = 1, (PA15) enables the peripheral selection in PMUXn to control the pad.
	//									 8   4   0
	//									 |   |   |
	(*(volatile uint8_t*)0x41008050U) = 0b00000011U;
	// Bit 1 – INEN Input Enable = 1, Input buffer for the I/O pin is enabled, and the input value will be sampled when required.
	// Bit 0 – – PMUXEN Peripheral Multiplexer Enable = 1, (PA16) enables the peripheral selection in PMUXn to control the pad.
	//									 8   4   0
	//									 |   |   |
	(*(volatile uint8_t*)0x41008051U) = 0b00000011U;
	// Bit 1 – INEN Input Enable = 1, Input buffer for the I/O pin is enabled, and the input value will be sampled when required.
	// Bit 0 – – PMUXEN Peripheral Multiplexer Enable = 1, (PA17) enables the peripheral selection in PMUXn to control the pad.
	//									 8   4   0
	//									 |   |   |
	(*(volatile uint8_t*)0x41008052U) = 0b00000011U;
	// Bit 1 – INEN Input Enable = 1, Input buffer for the I/O pin is enabled, and the input value will be sampled when required.
	// Bit 0 – – PMUXEN Peripheral Multiplexer Enable = 1, (PA18) enables the peripheral selection in PMUXn to control the pad.
	//									 8   4   0
	//									 |   |   |
	(*(volatile uint8_t*)0x41008053U) = 0b00000011U;
	// Bit 1 – INEN Input Enable = 1, Input buffer for the I/O pin is enabled, and the input value will be sampled when required.
	// Bit 0 – – PMUXEN Peripheral Multiplexer Enable = 1, (PA19) enables the peripheral selection in PMUXn to control the pad.
	// PORTB->       offset: PINCFG
	// 0x41008080U           0x40 + n*0x01 [n=0..31]
	//									 8   4   0
	//									 |   |   |
	(*(volatile uint8_t*)0x410080CEU) = 0b00000011U;
	// Bit 1 – INEN Input Enable = 1, Input buffer for the I/O pin is enabled, and the input value will be sampled when required.
	// Bit 0 – – PMUXEN Peripheral Multiplexer Enable = 1, (PB14) enables the peripheral selection in PMUXn to control the pad.
		//									 8   4   0
	//									 |   |   |
	(*(volatile uint8_t*)0x410080CFU) = 0b00000011U;
	// Bit 1 – INEN Input Enable = 1, Input buffer for the I/O pin is enabled, and the input value will be sampled when required.
	// Bit 0 – – PMUXEN Peripheral Multiplexer Enable = 1, (PB15) enables the peripheral selection in PMUXn to control the pad.
}


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void setupConfGMAC().

void setupConfGMAC()
{
	// ==============================================================================================
	// Configutre GMAC MDIO and MDC
	// ==============================================================================================

	// ==============================================================================================
	// 24.9.1 GMAC Network Control Register
	// ==============================================================================================
	// GMAC->        offset: NCR
	// 0x42000800U           0x000
	//									  32  28  24  20  16  12  8   4   0
	//									  |   |   |   |   |   |   |   |   |
	(*(volatile uint32_t*)0x42000800U) = 0b00000000000000000000000000010000U;
	// Bit 4 – MPE Management Port Enable = 1, Management Port is enabled.

	// ==============================================================================================
	// 24.9.2 GMAC Network Configuration Register
	// ==============================================================================================
	// GMAC->        offset: NCFGR
	// 0x42000800U           0x004
	//									  32  28  24  20  16  12  8   4   0
	//									  |   |   |   |   |   |   |   |   |
	(*(volatile uint32_t*)0x42000804U) = 0b00000000000011000000000000000001U;
	// Bits 20:18 – CLK[2:0] MDC Clock Division = 3 , MCK_48 MCK divided by 48 (MCK up to 120MHz)
	// Bit 3 – JFRAME Jumbo Frame Size = 1, enables jumbo frames of up to 10240 bytes to be accepted.
	// Bit 0 – SPD Speed = 1, 100Mbps operation

	// ==============================================================================================
	// 24.9.14 GMAC PHY Maintenance Register
	// ==============================================================================================
	// GMAC->        offset: MAN
	// 0x42000800U           0x034U
	//									  32  28  24  20  16  12  8   4   0
	//									  |   |   |   |   |   |   |   |   |
	(*(volatile uint32_t*)0x42000834U) = 0b01100000000000100000000000000000U;
	// Bit 31 – WZO ZERO = 0, must be 0.
	// Bit 30 – CLTTO Clause Operation = 1, clause 22 operation per PHY datasheet.
	// Bits 29:28 – OP[1:0] Operation = 0b10, Read.
	// Bits 27:23 – PHYA[4:0] PHY Address = 0b00000, 0 is the broadcast address per PHY datasheet and you skipped pull-ups.
	// Bits 22:18 – REGA[4:0] Register Address = 0x0, PHY Identifier 0
	// Bits 17:16 – WTN[1:0] Write Ten = 0b10, must be 0b10.
	// Bits 15:0 – DATA[15:0] PHY Data = After a read operation, this field contains the data read from the PHY.


	uint32_t timeoutMillis = millis + 100;
	// ==============================================================================================
	// 24.9.3 GMAC Network Status Register
	// ==============================================================================================
	// GMAC->        offset: NSR
	// 0x42000800U           0x008U
	//                                                                         | Non-initialized designators become "0"
	while( !((*(volatile uint32_t*)0x42000808U) & *(uint32_t*)&(struct myBits) { .b02 = 1 }) )
	// Bit 2 – IDLE PHY Management Logic Idle = 1, the PHY management logic is idle (i.e., has completed).
	{
		/* Wait PHY configuration interface */
		if (millis > timeoutMillis)
		{
			rtt_console("Error setting GMAC up.");
		}
	}


	// ==============================================================================================
	// 24.9.14 GMAC PHY Maintenance Register
	// ==============================================================================================
	// GMAC->        offset: MAN
	// 0x42000800U           0x034U
	if ((*(volatile uint32_t*)0x42000834U) & (1 << 13)) { rtt_console("\nGMAC: Speed 100Mbps"); } else
	{ rtt_console("\nGMAC: Speed 10Mbps"); }
	if ((*(volatile uint32_t*)0x42000834U) & (1 << 12)) { rtt_console("\nGMAC: Auto-Negotiation Enabled"); } else
	{ rtt_console("\nGMAC: Auto-Negotiation Disabled"); }
	if ((*(volatile uint32_t*)0x42000834U) & (1 << 8)) { rtt_console("\nGMAC: Full-duplex"); } else
	{ rtt_console("\nGMAC: Half-duplex"); }

	// ==============================================================================================
	// Configure rx and tx GMAC buffers.
	// ==============================================================================================
	
    // Set buffer address.
    for (int i = 0; i < RX_BUFFER_QUANTITY; i++) rxDescriptors[i].address = (uint32_t)&rxBuffers[i];
    for (int i = 0; i < RX_BUFFER_QUANTITY; i++) rxDescriptors[i].address &= 0xFFFFFFFC;
    // Bit 0 - Ownership bit = 0, GMAC owns the buffer control now.
    // Bit 1 - Wrap bit = 1, more than one buffer could exist, and the last needs the wrap bit set. You use one only buffer.
    rxDescriptors[RX_BUFFER_QUANTITY - 1].address |= 0b10;
    // Clear status. Indicates if it has been written.
    for (int i = 0; i < RX_BUFFER_QUANTITY; i++) rxDescriptors[i].status = 0;
    
	// ==============================================================================================
	// 24.9.7 GMAC Receive Buffer Queue Base Address Register
	// ==============================================================================================
	// GMAC->        offset: RBQB
	// 0x42000800U           0x018U
    (*(volatile uint32_t*)0x42000818U) = (uint32_t)rxDescriptors;
    // Bits 31:2 – ADDR[29:0] Receive Buffer Queue Base Address, address of the start of the receive queue.

	// ==============================================================================================
	// 24.9.5 GMAC DMA Configuration Register
	// ==============================================================================================
	// GMAC->        offset: DCFGR
	// 0x42000800U           0x010U
	//									  32  28  24  20  16  12  8   4   0
	//									  |   |   |   |   |   |   |   |   |
	(*(volatile uint32_t*)0x42000810U) = 0b00000000000010000000100000000000U | ((RX_BUFFER_SIZE / 64) << 16);
    // Bits 23:16 – DRBS[7:0] DMA Receive Buffer Size. (Value in multiples of 64 bytes, ie. 16 x 64 = 1024bytes
    // Bit 11 – TXCOEN Transmitter Checksum Generation Offload Enable = 1, checksum generation engine calculates and substitutes checksums for transmit frames

    // Set buffer address.
    txDescriptor.address = (uint32_t)&txBuffer;
    // Bit 30 - Ownership bit = 1,  mark it as 'used' by the CPU.
    // Bit 31 - Wrap bit = 1, more than one buffer could exist, and the last needs the wrap bit set. You use one only buffer.
    txDescriptor.status = (1 << 30) | (1 << 31);
    txDescriptor.dummyAddress = txDescriptor.address;
    txDescriptor.dummyStatus = txDescriptor.status;

	// ==============================================================================================
	// 24.9.8 GMAC Transmit Buffer Queue Base Address Register
	// ==============================================================================================
	// GMAC->        offset: TBQB
	// 0x42000800U           0x01CU
    (*(volatile uint32_t*)0x4200081CU) = (uint32_t)&txDescriptor;
    // Bits 31:2 – ADDR[29:0] Receive Buffer Queue Base Address, address of the start of the receive queue.

    // Construct SAB0: bytes 0-3
    uint32_t SAB0 = (macMCU[3] << 24) | (macMCU[2] << 16) | (macMCU[1] << 8) | macMCU[0];
    // Construct SAT0: bytes 4-5
    uint32_t SAT0 = (macMCU[5] << 8) | macMCU[4];
    
    // ==============================================================================================
	// 24.9.22 GMAC Specific Address n Bottom Register
	// ==============================================================================================
	// GMAC->        offset: SAB
	// 0x42000800U           0x088U
    (*(volatile uint32_t*)0x42000888U) = SAB0;

    // ==============================================================================================
	// 24.9.23 GMAC Specific Address n Top Register
	// ==============================================================================================
	// GMAC->        offset: SAT
	// 0x42000800U           0x08CU + n*0x08 [n=0..3]
    (*(volatile uint32_t*)0x4200088CU) = SAT0;

    // ==============================================================================================
	// 24.9.1 GMAC Network Control Register
	// ==============================================================================================
	// GMAC->        offset: NCR
	// 0x42000800U           0x000U
    (*(volatile uint32_t*)0x42000800U) |= (1 << 3) | (0 << 2);
    // Bit 3 – TXEN Transmit Enable = 1, enables the GMAC transmitter to send data
    // Bit 2 – RXEN Receive Enable = 0, still not enabling the GMAC to receive data
}


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void checkLinkGMAC().

void checkLinkGMAC()
{
	uint32_t timeoutMillisMain = millis + 1000;
	while (millis < timeoutMillisMain)
	{
		// ==============================================================================================
		// 24.9.14 GMAC PHY Maintenance Register
		// ==============================================================================================
		// GMAC->        offset: MAN
		// 0x42000800U           0x034U
		//									  32  28  24  20  16  12  8   4   0
		//									  |   |   |   |   |   |   |   |   |
		(*(volatile uint32_t*)0x42000834U) = 0b01100000000001100000000000000000U;
		// Bit 31 – WZO ZERO = 0, must be 0.
		// Bit 30 – CLTTO Clause Operation = 1, clause 22 operation per PHY datasheet.
		// Bits 29:28 – OP[1:0] Operation = 0b10, Read.
		// Bits 27:23 – PHYA[4:0] PHY Address = 0b00000, 0 is the broadcast address per PHY datasheet and you skipped pull-ups.
		// Bits 22:18 – REGA[4:0] Register Address = 0x1, PHY Identifier 1
		// Bits 17:16 – WTN[1:0] Write Ten = 0b10, must be 0b10.
		// Bits 15:0 – DATA[15:0] PHY Data = After a read operation, this field contains the data read from the PHY.


		uint32_t timeoutMillis = millis + 100;
		// ==============================================================================================
		// 24.9.3 GMAC Network Status Register
		// ==============================================================================================
		// GMAC->        offset: NSR
		// 0x42000800U           0x008U
		//                                                                         | Non-initialized designators become "0"
		while( !((*(volatile uint32_t*)0x42000808U) & *(uint32_t*)&(struct myBits) { .b02 = 1 }) )
		// Bit 2 – IDLE PHY Management Logic Idle = 1, the PHY management logic is idle (i.e., has completed).
		{
			/* Wait PHY configuration interface */
			if (millis > timeoutMillis)
			{
				rtt_console("\nFailed to read MDIO and MDC registers. Restarting PHY setup...");
				setupGMAC();
				return;
			}
		}

		// ==============================================================================================
		// 24.9.14 GMAC PHY Maintenance Register
		// ==============================================================================================
		// GMAC->        offset: MAN
		// 0x42000800U           0x034U
		if ((*(volatile uint32_t*)0x42000834U) & (1 << 2))
		{
			if ( !ipHasBeenBroadcasted )
			{
				rtt_console("\nGMAC: Link is up");
				if (broadcastStaticIP())
				{
					startListeningGMAC();
					ipHasBeenBroadcasted = 1;
				}
			}
			return;
		}

		timeoutMillis = millis + 50;
		while (millis > timeoutMillis) { /* Wait */ }
		
	}

	rtt_console("\nGMAC: Link is down. Restarting PHY setup...");
	stopListeningGMAC();
	setupGMAC();
}


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void broadcastStaticIP().

uint8_t broadcastStaticIP()
{
	// --- Ethernet Header (14 bytes) ---
    // Destination MAC: Broadcast (FF:FF:FF:FF:FF:FF)
    for (int i = 0; i < 6; i++) txBuffer[i] = 0xFF;
    // Source MAC: Our MAC
    for (int i = 0; i < 6; i++) txBuffer[i + 6] = macMCU[i];
    // EtherType: 0x0806 for ARP
    txBuffer[12] = 0x08;
    txBuffer[13] = 0x06;

    // --- ARP Packet (28 bytes) ---
    // Hardware Type: Ethernet (0x0001)
    txBuffer[14] = 0x00; txBuffer[15] = 0x01;
    // Protocol Type: IPv4 (0x0800)
    txBuffer[16] = 0x08; txBuffer[17] = 0x00;
    // Hardware Address Length: 6
    txBuffer[18] = 6;
    // Protocol Address Length: 4
    txBuffer[19] = 4;
    // Opcode: Request (0x0001)
    txBuffer[20] = 0x00; txBuffer[21] = 0x01;
    // Sender MAC Address: Our MAC
    for (int i = 0; i < 6; i++) txBuffer[i + 22] = macMCU[i];
    // Sender IP Address: Our IP
    for (int i = 0; i < 4; i++) txBuffer[i + 28] = ipMCU[i];
    // Target MAC Address: Don't care (00:00:00:00:00:00)
    for (int i = 0; i < 6; i++) txBuffer[i + 32] = 0x00;
    // Target IP Address: Our IP (This makes it a gARP)
    for (int i = 0; i < 4; i++) txBuffer[i + 38] = ipMCU[i];

	// Set the length of the packet (must be at least 60, but check Bit 16 below)
   	// Bit 15 - Last buffer bit = 1, because this packet spreads this buffer only.
    // Bit 16 - CRC and padding = 0, packets are automatically padded and the CRC performed
    // Bit 30 - Ownership bit = 0,  mark it as 'unused' by the CPU.
    // Bit 31 - Wrap bit = 0, using one only buffer and bugs the MAC. You restart the MAC to use the only buffer always.
    txDescriptor.status = 42 | (1 << 15) | (0 << 30) | (0 << 31);
	
	// Disabling the transmiter and re-enabling it makes the Transmit Queue Pointer Register point to the start of the transmit descriptor list.
	(*(volatile uint32_t*)0x42000800U) &= 0xFFFFFFFF ^ (1 << 3);
	(*(volatile uint32_t*)0x42000800U) |= (1 << 3);

	// Start the transmission
	// Writing 1 to TSTART tells the GMAC to check the descriptors and send.
	(*(volatile uint32_t*)0x42000800U) |= (1 << 9);

	// Wait for transmission to complete (polling method)
	uint32_t timeoutMillis = millis + 100;
	while (!((*(volatile uint32_t*)0x42000814U) & (1 << 5)))
	{
	    // 24.9.6 GMAC Transmit Status Register
	    // Bit 5 - TXCOMP: Transmit Complete
	    if (millis > timeoutMillis)
	    {
	        rtt_console("\nError: Timed out waiting for gARP transmission to complete.");
	        setupGMAC();
	        return 0;
	    }
	}

	if ((*(volatile uint32_t*)0x42000814U) & (1 << 5))
	{
	    // Important: Clear the status bit by writing a 1 to it
	    (*(volatile uint32_t*)0x42000814U) = (1 << 5);
	    rtt_console("\ngARP packet sent successfully!");
	    ipHasBeenBroadcasted = 1;
	    return 1;
	}
}


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void startListeningGMAC().

void startListeningGMAC()
{
	// ==============================================================================================
	// 24.9.10 GMAC Interrupt Status Register
	// ==============================================================================================
	// GMAC->        offset: ISR
	// 0x42000800U           0x024U
    if ((*(volatile uint32_t*)0x42000824U)) { millis++; }
    // Bit 1 – RCOMP Receive Complete. A frame has been stored in memory. Cleared on read.

	// ==============================================================================================
	// 24.9.11 GMAC Interrupt Enable Register
	// ==============================================================================================
	// GMAC->        offset: IER
	// 0x42000800U           0x028U
    (*(volatile uint32_t*)0x42000828U) |= (1 << 1);
    // Bit 1 – RCOMP Receive Complete = 1, enable interrupt for when a frame has been stored in memory.

    // ==============================================================================================
	// 6.3 NVIC programmers model, ARM Cortex M4 Manual
	// ==============================================================================================
    // GMAC, IRQ 84 -> Register index = 84 / 32 = 2
    // GMAC, IRQ 84 -> Bit position  = 84 % 32 = 20
    (*(volatile uint32_t*)0xE000E288U) = (1 << 20);
    // Writing a '1' to a bit clears the pending state for that interrupt.

    // ==============================================================================================
	// 6.3 NVIC programmers model, ARM Cortex M4 Manual
	// ==============================================================================================
    // GMAC, IRQ 84 -> 0xE000E400 (base) + 84 = 0xE000E454
    (*(volatile uint8_t*)0xE000E454U) = 0x3 << 5;
    // Writing 0x3 sets the priority level. Lower values are higher priority.

    // ==============================================================================================
	// 6.3 NVIC programmers model, ARM Cortex M4 Manual
	// ==============================================================================================
    // GMAC, IRQ 84 -> Register index = 84 / 32 = 2
    // GMAC, IRQ 84 -> Bit position  = 84 % 32 = 20
    (*(volatile uint32_t*)0xE000E108U) = (1 << 20);
    // Writing a '1' to a bit enables that interrupt.


	// ==============================================================================================
	// 24.9.1 GMAC Network Control Register
	// ==============================================================================================
	// GMAC->        offset: NCR
	// 0x42000800U           0x000U
    (*(volatile uint32_t*)0x42000800U) |= (1 << 2);
    // Bit 2 – RXEN Receive Enable = 0, enable the GMAC to receive data
}


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void stopListeningGMAC().

void stopListeningGMAC()
{
	ipHasBeenBroadcasted = 0;

	// ==============================================================================================
	// 24.9.12 GMAC Interrupt Disable Register
	// ==============================================================================================
	// GMAC->        offset: IDR
	// 0x42000800U           0x02CU
    (*(volatile uint32_t*)0x4200082CU) |= (1 << 1);
    // Bit 1 – RCOMP Receive Complete = 1, disable interrupt for when a frame has been stored in memory.

	// ==============================================================================================
	// 24.9.1 GMAC Network Control Register
	// ==============================================================================================
	// GMAC->        offset: NCR
	// 0x42000800U           0x000U
    (*(volatile uint32_t*)0x42000800U) &= 0xFFFFFFFF ^ (1 << 2);
    // Bit 2 – RXEN Receive Enable = 0, disable the GMAC to stop receiveing data
}


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void interruptGMAC().


void interruptGMAC()
{
	// ==============================================================================================
	// 24.9.10 GMAC Interrupt Status Register
	// ==============================================================================================
	// GMAC->        offset: ISR
	// 0x42000800U           0x024U
    if ((*(volatile uint32_t*)0x42000824U) & (1 << 1))
    { 
    	rtt_console("\nFrame received!");
	}
	else
	{
		rtt_console("\nUnknown interrupt. Restarting PHY setup...");
		setupGMAC();
	}
    // Bit 1 – RCOMP Receive Complete. A frame has been stored in memory. Cleared on read.

	while (1)
	{
		uint8_t rxDescriptorToReadFromTest = rxDescriptorToReadFrom + 1;
		if (rxDescriptorToReadFromTest > RX_BUFFER_QUANTITY - 1) { rxDescriptorToReadFromTest = 0; }
		uint32_t addressTest = rxDescriptors[rxDescriptorToReadFromTest].address;
		// If the next descriptor is both owned by the MCU but also written, continue packet parsing
		if (!(addressTest & 1)  || !rxDescriptors[rxDescriptorToReadFromTest].status)
		{
			return;
		}

		rxDescriptorToReadFrom = rxDescriptorToReadFromTest;
		rxDescriptor = (rxDescriptorGMAC *)&rxDescriptors[rxDescriptorToReadFrom];
	    rxBuffer = (uint8_t *)&rxBuffers[rxDescriptorToReadFrom];
	    uint32_t status = rxDescriptor->status;

	    // ============================================================
		// SAFETY CHECK: GMAC DMA Fragmentation
		// ============================================================
		
		// Bit 14 = SOF (Start of Frame), Bit 15 = EOF (End of Frame)
		// We don't implement scatter-gather (chaining) for frames bigger than 1518 bytes (jumbo frames), we must drop it.
		uint8_t frameFitsInOneSingleBuffer = ((status & (1 << 14)) && (status & (1 << 15)));
		if (!frameFitsInOneSingleBuffer) 
		{
		    rtt_console("\nERROR: Received one frame larger than one whole rxBuffer (GMAC DMA fragmentation). Resetting GMAC...");

		    // Drop this frame by returning ownership to GMAC of all descriptors this jumbo frame spans.
		    for(uint8_t i = 0; i < RX_BUFFER_QUANTITY; i++)
		    {
		    	rxDescriptorToReadFrom++;
		    	if (!(rxDescriptorToReadFrom < RX_BUFFER_QUANTITY))
		    	{
		    		rxDescriptorToReadFrom = 0;
		    	}
		    	frameFitsInOneSingleBuffer = ((status & (1 << 14)) && (status & (1 << 15)));
				if (!frameFitsInOneSingleBuffer)
				{
					// Return ownership to GMAC of this descriptor.
		    		rxDescriptor->address &= 0xFFFFFFFE; 
				}
		    }

		    // Return rxDescriptorToReadFrom to the right value for next interruptGMAC call.
		    if (!rxDescriptorToReadFrom)
		    {
		    	rxDescriptorToReadFrom = RX_BUFFER_QUANTITY;
		    }
		    else
		    {
		    	rxDescriptorToReadFrom--;
		    }
		    return;
		}
		// ============================================================


	    // ============================================================
        // DEBUG: Print Frame Hex Dump
        // ============================================================
        #if 0
        // 1. Get the actual frame length. 
        // In most GMAC descriptors, bits [12:0] of the Status word contain the length.
        // We limit it to RX_BUFFER_SIZE just in case of a DMA error.
        uint32_t frameLen = rxDescriptor->status & 0x0FFF; 
        if (frameLen > RX_BUFFER_SIZE) frameLen = RX_BUFFER_SIZE;

        rtt_console("\n--- RX FRAME START ---\n");
        
        const char hexChars[] = "0123456789ABCDEF";
        char strBuf[4]; // Holds "XY " + null terminator

        for (uint32_t i = 0; i < frameLen; i++)
        {
            uint8_t byte = rxBuffer[i];
            
            // Manual integer to hex string conversion to avoid sprintf overhead
            strBuf[0] = hexChars[(byte >> 4) & 0x0F]; // High nibble
            strBuf[1] = hexChars[byte & 0x0F];        // Low nibble
            strBuf[2] = ' ';                          // Space for readability
            strBuf[3] = '\0';                         // Terminator
            
            rtt_console(strBuf);

            // Print a newline every 16 bytes (like Wireshark/HeixView)
            if ((i + 1) % 16 == 0)
            {
                rtt_console("\n");
            }
        }
        rtt_console("\n--- RX FRAME END ---\n");
        #endif
        // ============================================================


	    // ==============================================================================================
		// Process ethernet header
		// ==============================================================================================
		for (int j = 0; j < 6; j++) macRemoteHost[j] = rxBuffer[6 + j]; // Sender's MAC from received packet
		if (rxBuffer[12] == 0x08U && rxBuffer[13] == 0x00U)
	    {
	        rtt_console("\nIt's an IP packet!");
	        processPacketIP();
	        rxDescriptor->address &= 0xFFFFFFFE; // Release the buffer
	    }
	    else if (rxBuffer[12] == 0x08U && rxBuffer[13] == 0x06U)
	    {
	    	// It's an ARP packet! But not necessarily meant for us.
	    	processPacketARP();
	    	rxDescriptor->address &= 0xFFFFFFFE; // Release the buffer
	    }
	    else
	    {
	    	rtt_console("\nUnknown ethernet packet header!");
			rxDescriptor->address &= 0xFFFFFFFE; // Bit 0 - Ownership bit = 0, GMAC owns the buffer control now.
	    	return;
	    }

	}

	// Clearing interrupts after potentially processing more than one packet in the while loop
	// ==============================================================================================
	// 24.9.10 GMAC Interrupt Status Register
	// ==============================================================================================
	// GMAC->        offset: ISR
	// 0x42000800U           0x024U
    if ((*(volatile uint32_t*)0x42000824U) & (1 << 1)) { millis++; }
}


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void processPacketIP().

void processPacketIP()
{
	if ((rxBuffer[14] >> 4) != 4)
	{
        // Not an IPv4 packet, do nothing.
        rtt_console("\nThe IP packet is not IPv4!");
    	rxDescriptor->address &= 0xFFFFFFFE; // Bit 0 - Ownership bit = 0, GMAC owns the buffer control now.
        return;
    }

    // ============================================================
	// SAFETY CHECK: IP Fragmentation
	// ============================================================
	// Bit 13 (0x2000) is "More Fragments" flag.
    // Low 13 bits (0x1FFF) are the "Fragment Offset"

    uint16_t ipFragmentationRelevantBytes = (rxBuffer[14 + 6] << 8) | rxBuffer[14 + 7];
    if (ipFragmentationRelevantBytes & 0x3FFF)
    {
        rtt_console("\nReceived data splitted into more than one frame (IP fragmentation). Dropping packet.");
        return; 
    }
    // ============================================================

    ipHeaderLength = rxBuffer[14];
    ipHeaderLength &= 0xF;
    ipHeaderLength *= 4;

    for (int j = 0; j < 4; j++) ipRemoteHost[j] = rxBuffer[14 + 12 + j]; // Sender's IP from received packet

    uint8_t protocol = rxBuffer[23];
    if (protocol == 0x6)
    {
    	rtt_console("\nTCP protocol detected!");
    	processPacketTCP();
    }
    else if (protocol == 0x01)
    {
        rtt_console("\nICMP protocol detected!");
        processPacketICMP();
    }
    else
    {
    	// Not a packet to parse, do nothing.
        rtt_console("\nThe protocol is not TCP nor ICMP!");
    	return;
    }
}


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void processPacketTCP().

void processPacketTCP()
{
	uint32_t tcpOffset = 14 + ipHeaderLength;
	uint32_t typeOfPacketPosTCP = tcpOffset + 13;

	// Read the Destination Port from the incoming packet (bytes 2 and 3 of TCP header).
    // This is the port the remote host wants to talk to (e.g., 80 or 50000).
    // We set our portMCU to this so our replies match the session.
    portMCU = (rxBuffer[tcpOffset + 2] << 8) | rxBuffer[tcpOffset + 3];

	portRemoteHost = (rxBuffer[tcpOffset] << 8) | rxBuffer[tcpOffset + 1];

	sequenceRemoteHost = (rxBuffer[tcpOffset + 4] << 24) |
     (rxBuffer[tcpOffset + 5] << 16) |
     (rxBuffer[tcpOffset + 6] << 8)  |
      rxBuffer[tcpOffset + 7];


    // --- CALCULATE PAYLOAD LENGTH ---
	// 1. Get Total IP Length from the IP header (bytes 2 and 3 of IP header)
	uint16_t totalIpLength = (rxBuffer[14 + 2] << 8) | rxBuffer[14 + 3];
	// 2. Get the TCP Header Length from the TCP header (at tcpOffset + 12)
	// The length is the high 4 bits of the byte, multiplied by 4.
	uint8_t tcpHeaderLength = (rxBuffer[tcpOffset + 12] >> 4) * 4;
	// 3. Calculate the TCP Payload (Data) Length
	receivedTcpPayloadLength = totalIpLength - ipHeaderLength - tcpHeaderLength;
	// Calculate where the Data (GET HTTP Message) starts in the buffer
	uint32_t payloadStartIndex = tcpOffset + tcpHeaderLength;


	if (rxBuffer[typeOfPacketPosTCP] == 0b00000010)
	{
		rtt_console("\nTCP packet is a SYN request!");
		// Increment remote sequence to acknowledge the SYN flag. Done here because PSH+ACK needs different treatment.
		sequenceRemoteHost++; 
		sendTCPACK(0b00010010); // Send SYN-ACK 
	}
	// Check for Payload Length > 0 instead of relying on PSH flag.
	else if (receivedTcpPayloadLength > 0)
	{
		rtt_console("\nTCP packet contains Payload (Data)!");

		// If acting as a client, this PSH-ACK would contain the payload as a response to out GET request.
		if (clientState)
		{
			// 1. Calculate the absolute end of the payload in the buffer
			uint16_t payloadEndIndex = payloadStartIndex + receivedTcpPayloadLength;
			uint16_t ipStartIndex = 0;

			// 2. Trim trailing whitespace/invisible characters
		    while (payloadEndIndex > payloadStartIndex && rxBuffer[payloadEndIndex - 1] <= 32)
		    {
		        payloadEndIndex--;
		    }

			// 3. Scan backwards from the end to find the space ' '
			for (int32_t i = payloadEndIndex - 1; i > payloadStartIndex; i--)
			{
			    if (rxBuffer[i] == ' ')
			    {
			        ipStartIndex = i + 1; // The IP starts one char after the space
			        break;
			    }
			}

			// 3. If we found the start of the IP
			if (ipStartIndex)
			{
			    uint32_t ipLength = payloadEndIndex - ipStartIndex;
			    
			    // Safety check: Ensure IP fits in your buffer (IPv4 max length is 15)
			    if (ipLength > 0 && ipLength < 17)
			    {
			        char theReceivedPublicIP[18] = { };
			        
			        // Copy the characters
			        for (uint32_t i = 0; i < ipLength; i++)
			        {
			            theReceivedPublicIP[i] = rxBuffer[ipStartIndex + i];
			        }

			        uint8_t isValidIP = 1;
			        uint8_t index = 0;
			        while (theReceivedPublicIP[index])
			        {
			        	if (theReceivedPublicIP[index] < '.' || theReceivedPublicIP[index] > '9')
			        	{
			        		isValidIP = 0;
			        		break;
			        	}
			        	index++;
			        }

			        if (isValidIP)
			        {
			        	rtt_console("\nOur updated local IP is: ");
			        	rtt_console(theReceivedPublicIP);
			        }
			        else
			        {
			        	rtt_console("\nWARNING: Packet without a trailing IP. Packet ends with: ");
				        char lastCharacters[21] = { };
				        uint8_t i = 0;
				        if (payloadEndIndex < 20)
				        {
				        	i = 20 - payloadEndIndex;
				        }
				        for (; i < 20; i++)
				        {
				            lastCharacters[i] = rxBuffer[payloadEndIndex - 20 + i];
				            if (lastCharacters[i] < '!')
				            {
				            	lastCharacters[i] = '$';
				            }
				        }
				        rtt_console(lastCharacters);
			        }
			        
			    }
			    else
			    {
			        rtt_console("\nERROR: IP length invalid. Packet ends with: ");
			        char lastCharacters[21] = { };
			        uint8_t i = 0;
			        if (payloadEndIndex < 20)
			        {
			        	i = 20 - payloadEndIndex;
			        }
			        for (; i < 20; i++)
			        {
			            lastCharacters[i] = rxBuffer[payloadEndIndex - 20 + i];
			            if (lastCharacters[i] < '!')
			            {
			            	lastCharacters[i] = '$';
			            }
			        }
			        rtt_console(lastCharacters);
			        
			    }
			}
			else
			{
			    rtt_console("\nERROR: Separator space not found in search for an IP. Packet ends with: ");
		        char lastCharacters[21] = { };
		        uint8_t i = 0;
		        if (payloadEndIndex < 20)
		        {
		        	i = 20 - payloadEndIndex;
		        }
		        for (; i < 20; i++)
		        {
		            lastCharacters[i] = rxBuffer[payloadEndIndex - 20 + i];
		            if (lastCharacters[i] < '!')
		            {
		            	lastCharacters[i] = '$';
		            }
		        }
		        rtt_console(lastCharacters);
			}

			// 1. Update sequenceRemoteHost so we ACK the data we just received
			// Extract the Sequence Number from the incoming packet
			uint32_t incomingSeq = (rxBuffer[tcpOffset + 4] << 24) |
			                       (rxBuffer[tcpOffset + 5] << 16) |
			                       (rxBuffer[tcpOffset + 6] << 8)  |
			                        rxBuffer[tcpOffset + 7];
			// We must ACK the Sequence Number + The Data Length
			sequenceRemoteHost = incomingSeq + receivedTcpPayloadLength;

			// Now send an ACK to the first part of a split TCP or a FIN-ACK to the last frame with ot without an IP.
			uint8_t serverSentFinSoLastFrame = rxBuffer[typeOfPacketPosTCP] & 0x01; // Check Bit 0 (FIN)
			uint8_t finVsFinAck;
			if (serverSentFinSoLastFrame)
			{
				clientState = 0;
				finVsFinAck = 0x11;
				sequenceRemoteHost++; // Fin calls for +1 here.
				rtt_console ("\nSending now FIN-ACK.");
			}
			else
			{
				finVsFinAck = 0x10;
				rtt_console ("\nSending now ACK.");
			}

			sendTCPACK(finVsFinAck);
			return;
			
		}

		// If acting as a server, I'm not sure why would we send a HTTP200OK and not just stop responding. Just to fail gracefully I guess.
		if (!(receivedTcpPayloadLength > 4 &&
			rxBuffer[payloadStartIndex]     == 'G' && 
			rxBuffer[payloadStartIndex + 1] == 'E' && 
			rxBuffer[payloadStartIndex + 2] == 'T'))
		{
			sendTCPPSHACKandHTTP200OK();
			return;
		}

		rtt_console("\nDetected HTTP GET Request!");
		// Standard Header: "GET /?PASSWORDr=100&g=50 HTTP/1.1", but there's some variation.
		uint8_t questionMarkFound = 0;        
        for (uint16_t i = 0; i < receivedTcpPayloadLength; i++)
        {
            if (rxBuffer[payloadStartIndex + i] == '?')
            {
                // We found it! 
                // Set payloadStartIndex to point to the character IMMEDIATELY AFTER the '?'

                payloadStartIndex += (i + 1);

                for (uint16_t j; payloadStartIndex < receivedTcpPayloadLength && j < sizeof(password); payloadStartIndex++, j++)
                {
                	if (password[j] != rxBuffer[payloadStartIndex])
                	{
       					/* Wrong password - Return empty 200 OK */
						rtt_console("Wrong password found in GET payload.");
						sendTCPPSHACKandHTTP200OK();
						return;
                	}
                }

                payloadStartIndex += (i + 1);
                questionMarkFound = 1;
                break;
            }
        }

        if (!questionMarkFound)
		{
			/* No info found - Return empty 200 OK */
			rtt_console("No '?' found in GET payload.");
			sendTCPPSHACKandHTTP200OK();
			return;
		}

		/* If this is not an update to lights brightess but an attempt to get feedback */
		if (rxBuffer[payloadStartIndex] == 'Z')
		{
			/* Set global variable to answer properly what current state of lighting is */
			whatIsCurrentStateOfLighting = 1;
			rtt_console("\nRequest to return current state of lighting received.");
			sendTCPPSHACKandHTTP200OK();
			return;
		}

		/* If this is not an update to lights brightess but a special request pressing More... */
		if (rxBuffer[payloadStartIndex] == 'X')
		{
			/* Set global variable to answer properly what current state of lighting is */
			specialRequestGET = 1;
			rtt_console("\nSpecial request received.");
			sendTCPPSHACKandHTTP200OK();
			return;
		}

		// Decode instantly (Subtract 'A' which is 65)
		// We cast to uint16_t before shifting to ensure space for the bits
		rtt_console("\nRed:\n");
		lamp_red = ((uint16_t)(rxBuffer[payloadStartIndex++] - 'A') << 8);
		lamp_red |= ((uint16_t)(rxBuffer[payloadStartIndex++]  - 'A') << 4); 
        lamp_red |= (rxBuffer[payloadStartIndex++]  - 'A');
		rtt_console_number(lamp_red);		
		rtt_console("\nGreen:\n");
		lamp_green = ((uint16_t)(rxBuffer[payloadStartIndex++] - 'A') << 8);
		lamp_green |= ((uint16_t)(rxBuffer[payloadStartIndex++]  - 'A') << 4); 
        lamp_green |= (rxBuffer[payloadStartIndex++]  - 'A');
		rtt_console_number(lamp_green);		
		rtt_console("\nBlue:\n");
		lamp_blue = ((uint16_t)(rxBuffer[payloadStartIndex++] - 'A') << 8);
		lamp_blue |= ((uint16_t)(rxBuffer[payloadStartIndex++]  - 'A') << 4); 
        lamp_blue |= (rxBuffer[payloadStartIndex++]  - 'A');
		rtt_console_number(lamp_blue);		
		rtt_console("\nWhite:\n");
		lamp_white = ((uint16_t)(rxBuffer[payloadStartIndex++] - 'A') << 8);
		lamp_white |= ((uint16_t)(rxBuffer[payloadStartIndex++]  - 'A') << 4); 
        lamp_white |= (rxBuffer[payloadStartIndex++]  - 'A');
		rtt_console_number(lamp_white);

		i2c_lights_update_pending = 1;

		sendTCPPSHACKandHTTP200OK();
	}
	else if (rxBuffer[typeOfPacketPosTCP] == 0b00010000 )
	{
		rtt_console("\nTCP packet is a pure ACK!");
	}
	else if (rxBuffer[typeOfPacketPosTCP] == 0b00010001)
	{
		rtt_console("\nTCP packet is a FIN-ACK request!");
		// Increment remote sequence to acknowledge the SYN flag. Done here because PSH+ACK needs different treatment.
		sequenceRemoteHost++; 
		// If inside the hashMyIP.php functionality, any FIN packet received means end of it all.
		clientState = 0;
		sendTCPACK(0b00010000); // Send pure ACK
	}
	else if (rxBuffer[typeOfPacketPosTCP] == 0b00010010)
	{
		rtt_console("\nTCP packet is a SYN-ACK request!");
		if (clientState != 2) // If we didn't send a SYN, we shouldn't be waiting for a SYN-ACK
    	{
    		return;
    	}
    	rtt_console("\nNow sending Request...");
    	// Update sequence numbers
        // Incoming SEQ becomes our ACK number
        sequenceRemoteHost = (rxBuffer[tcpOffset + 4] << 24) |
                             (rxBuffer[tcpOffset + 5] << 16) |
                             (rxBuffer[tcpOffset + 6] << 8)  |
                              rxBuffer[tcpOffset + 7];
        
        sequenceRemoteHost++; // Consume the SYN flag
        // You don't need to increment sequenceMCU because sendTCPACK() is already doing it.
        // sequenceMCU++;        // Our SYN consumed 1
        
        // Send ACK + HTTP Request
        sendHTTPGetRequest();
        clientState = 3; // Request Sent
        return;
	}
	else
	{
		rtt_console("\nUnknown TCP packet!");
    	return;
	}
}


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void sendTCPSYNACK().

void sendTCPACK(uint8_t flags)
{
    // --- Ethernet Header (14 bytes) ---
    for (int i = 0; i < 6; i++) txBuffer[i] = macRemoteHost[i];
    for (int i = 0; i < 6; i++) txBuffer[i + 6] = macMCU[i];
    txBuffer[12] = 0x08; txBuffer[13] = 0x00; // EtherType: 0x0800 for IP

	// --- IPv4 Header (20 bytes) ---
	txBuffer[14] = 0x45; // Version (4) + IHL (5)
	txBuffer[15] = 0x00; // DSCP + ECN
	uint16_t ipTotalLen = 20 + ((flags & 0x02) ? 24 : 20); // IP(20) + TCP(24 or 20)
	txBuffer[16] = (ipTotalLen >> 8) & 0xFF; 
	txBuffer[17] = ipTotalLen & 0xFF;
	txBuffer[18] = 0x00; txBuffer[19] = 0x00; // Identification
	txBuffer[20] = 0x40; txBuffer[21] = 0x00; // Flags + Fragment Offset (Don't Fragment)
	txBuffer[22] = 64;   // TTL
	txBuffer[23] = 0x06; // Protocol: TCP (6)
	txBuffer[24] = 0x00; txBuffer[25] = 0x00; // Header checksum (to be calculated later)
	for (int i = 0; i < 4; i++) txBuffer[26 + i] = ipMCU[i]; // Source IP Address
	for (int i = 0; i < 4; i++) txBuffer[30 + i] = ipRemoteHost[i]; // Destination IP Address

	// --- TCP Header (20 bytes) ---
	uint8_t tcpOffset = 34;
	txBuffer[tcpOffset + 0] = (portMCU >> 8) & 0xFF; // Source Port
	txBuffer[tcpOffset + 1] = portMCU & 0xFF;
	txBuffer[tcpOffset + 2] = (portRemoteHost >> 8) & 0xFF; // Destination Port (sender of SYN)
	txBuffer[tcpOffset + 3] = portRemoteHost & 0xFF;
	txBuffer[tcpOffset + 4] = (sequenceMCU >> 24) & 0xFF;
	txBuffer[tcpOffset + 5] = (sequenceMCU >> 16) & 0xFF;
	txBuffer[tcpOffset + 6] = (sequenceMCU >> 8) & 0xFF;
	txBuffer[tcpOffset + 7] = sequenceMCU & 0xFF;
	// FIX: Only increment sequenceMCU if we are sending a SYN or FIN flag.
    // Pure ACKs (0x10) do NOT consume sequence numbers.
    if ((flags & 0x02) || (flags & 0x01)) // If SYN (bit 1) or FIN (bit 0) is set
    {
        sequenceMCU++; // When to Increment sequenceMCU 1. After Sending a SYN Packet (Consumes 1 Number) 2. After Sending a Packet with Data (Consumes N Numbers)
    }
	// No sequenceRemoteHost++;. If you receive a SYN, you must ACK +1. If you receive 10 bytes of HTTP data, you must ACK +10. Let processPacketTCP(); handle this.
	txBuffer[tcpOffset + 8] = (sequenceRemoteHost >> 24) & 0xFF;
	txBuffer[tcpOffset + 9] = (sequenceRemoteHost >> 16) & 0xFF;
	txBuffer[tcpOffset +10] = (sequenceRemoteHost >> 8) & 0xFF;
	txBuffer[tcpOffset +11] = sequenceRemoteHost & 0xFF;
	// Calculate TCP Header Length dynamically
    // If SYN bit (Bit 1) is set, we are adding MSS option (4 bytes), so header is 24 bytes (6 words)
    // Otherwise, header is 20 bytes (5 words)
    uint8_t headerWords = (flags & 0x02) ? 6 : 5;
    txBuffer[tcpOffset +12] = (headerWords << 4);
	txBuffer[tcpOffset +13] = flags;     // Flags: ACK, SYN-ACK, FIN-ACK, SYN... 
	txBuffer[tcpOffset +14] = 0x72; txBuffer[tcpOffset +15] = 0x10; // Window Size - example: 29200
	txBuffer[tcpOffset +16] = 0; // Checksum placeholder (must compute)
	txBuffer[tcpOffset +17] = 0;
	txBuffer[tcpOffset +18] = 0; // Urgent Pointer
	txBuffer[tcpOffset +19] = 0;

	// ============================================================
    // 3. Append MSS Option (Only if SYN flag is set)
    // ============================================================
    // This option asks the other end to not send more bytes that we can store in one of our buffers.
    // Format: Kind(1 byte), Length(1 byte), Value(2 bytes)
    // Option 2 = MSS
    if (flags & 0x02)
    {
        txBuffer[tcpOffset + 20] = 0x02; // Kind: MSS
        txBuffer[tcpOffset + 21] = 0x04; // Length: 4 bytes
        // MSS Value: 1460 (0x05B4)
        uint16_t theLargestWeCanHandle = RX_BUFFER_SIZE - 14 - 20 - 20;
        txBuffer[tcpOffset + 22] = (uint8_t)theLargestWeCanHandle >> 8; 
        txBuffer[tcpOffset + 23] = (uint8_t)theLargestWeCanHandle & 0xFF; 
    }



	// Set the length of the packet (must be at least 60, but check Bit 16 below)
	uint16_t packetLen = 14 + ipTotalLen;
   	// Bit 15 - Last buffer bit = 1, because this packet spreads this buffer only.
    // Bit 16 - CRC and padding = 0, packets are automatically padded and the CRC performed
    // Bit 30 - Ownership bit = 0,  mark it as 'unused' by the CPU.
    // Bit 31 - Wrap bit = 0, using one only buffer and bugs the MAC. You restart the MAC to use the only buffer always.
    txDescriptor.status = packetLen | (1 << 15) | (0 << 30) | (0 << 31);
	
	// Disabling the transmiter and re-enabling it makes the Transmit Queue Pointer Register point to the start of the transmit descriptor list.
	(*(volatile uint32_t*)0x42000800U) &= 0xFFFFFFFF ^ (1 << 3);
	(*(volatile uint32_t*)0x42000800U) |= (1 << 3);

	// Writing 1 to TSTART tells the GMAC to check the descriptors and send.
	(*(volatile uint32_t*)0x42000800U) |= (1 << 9);

	// 4. Wait for transmission to complete
	uint32_t timeoutMillis = millis + 100;
	while (!((*(volatile uint32_t*)0x42000814U) & (1 << 5)))
	{
	    if (millis > timeoutMillis)
	    {
	        rtt_console("\nError: Timed out waiting for a custom ACK transmission to complete.");
	        break;
	    }
	}

	if ((*(volatile uint32_t*)0x42000814U) & (1 << 5))
	{
	    // Important: Clear the status bit by writing a 1 to it
	    (*(volatile uint32_t*)0x42000814U) = (1 << 5);
	    rtt_console("\nSome sort of TCP frame (ACK, SYN-ACK, FIN-ACK, SYN) sent successfully!");
	}
}


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void sendTCPPSHACKandHTTP200OK().

void sendTCPPSHACKandHTTP200OK()
{
	// --- 1. Define the HTTP Payload ---
	char httpResponse[] = "HTTP/1.1 200 OK\r\nAccess-Control-Allow-Origin: *\r\nConnection: close\r\n\r\n\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0";

	
	// const char contentLength[] = "Content-Length: 12\r\n";
	uint16_t payloadLength = 0;
	if (whatIsCurrentStateOfLighting)
	{
		whatIsCurrentStateOfLighting = 0;
		for (; httpResponse[payloadLength]; payloadLength++) { /* Nothing*/ }
		// for (uint8_t a = 0; httpResponse[payloadLength] = contentLength[a]; payloadLength++, a++) { /* Nothing*/ }
		httpResponse[payloadLength] = ((lamp_red >> 8) & 0x0F) + 'A'; payloadLength++;
		httpResponse[payloadLength] = ((lamp_red >> 4) & 0x0F) + 'A'; payloadLength++;
		httpResponse[payloadLength] = (lamp_red & 0x0F) + 'A'; payloadLength++;
		httpResponse[payloadLength] = ((lamp_green >> 8) & 0x0F) + 'A'; payloadLength++;
		httpResponse[payloadLength] = ((lamp_green >> 4) & 0x0F) + 'A'; payloadLength++;
		httpResponse[payloadLength] = (lamp_green & 0x0F) + 'A'; payloadLength++;
		httpResponse[payloadLength] = ((lamp_blue  >> 8) & 0x0F) + 'A'; payloadLength++;
		httpResponse[payloadLength] = ((lamp_blue  >> 4) & 0x0F) + 'A'; payloadLength++;
		httpResponse[payloadLength] = (lamp_blue  & 0x0F) + 'A'; payloadLength++;
		httpResponse[payloadLength] = ((lamp_white  >> 8) & 0x0F) + 'A'; payloadLength++;
		httpResponse[payloadLength] = ((lamp_white  >> 4) & 0x0F) + 'A'; payloadLength++;
		httpResponse[payloadLength] = (lamp_white  & 0x0F) + 'A'; payloadLength++;

	}
	else
	{
		for (; httpResponse[payloadLength]; payloadLength++) { /* Nothing*/ }
	}   


    // --- 2. Calculate Header and Total Lengths ---
    uint16_t ipHeaderLen = 20;
    uint16_t tcpHeaderLen = 20;
    uint16_t totalIpLength = ipHeaderLen + tcpHeaderLen + payloadLength;
    uint16_t totalPacketLength = 14 + totalIpLength; // Ethernet header + IP packet
    // Ensure minimum Ethernet frame size of 60 bytes
    if (totalPacketLength < 60) {
        totalPacketLength = 60;
    }


    // --- Ethernet Header (14 bytes) ---
    for (int i = 0; i < 6; i++) txBuffer[i] = macRemoteHost[i];
    for (int i = 0; i < 6; i++) txBuffer[i + 6] = macMCU[i];
    txBuffer[12] = 0x08; txBuffer[13] = 0x00; // EtherType: IP

	// --- IPv4 Header (20 bytes) ---
	txBuffer[14] = 0x45; // Version (4) + IHL (5)
	txBuffer[15] = 0x00; // DSCP + ECN
	// --- MODIFIED: Total Length is now dynamic ---
	txBuffer[16] = (totalIpLength >> 8) & 0xFF; 
	txBuffer[17] = totalIpLength & 0xFF;
	txBuffer[18] = 0x00; txBuffer[19] = 0x00; // Identification
	txBuffer[20] = 0x40; txBuffer[21] = 0x00; // Flags + Fragment Offset
	txBuffer[22] = 64;   // TTL
	txBuffer[23] = 0x06; // Protocol: TCP (6)
	txBuffer[24] = 0x00; txBuffer[25] = 0x00; // Checksum placeholder
	for (int i = 0; i < 4; i++) txBuffer[26 + i] = ipMCU[i];
	for (int i = 0; i < 4; i++) txBuffer[30 + i] = ipRemoteHost[i];

	// --- TCP Header (20 bytes) ---
	uint8_t tcpOffset = 14 + ipHeaderLen;
	txBuffer[tcpOffset + 0] = (portMCU >> 8) & 0xFF;
	txBuffer[tcpOffset + 1] = portMCU & 0xFF;
	txBuffer[tcpOffset + 2] = (portRemoteHost >> 8) & 0xFF;
	txBuffer[tcpOffset + 3] = portRemoteHost & 0xFF;
    // Our sequence number (the data we are sending starts here)
	txBuffer[tcpOffset + 4] = (sequenceMCU >> 24) & 0xFF;
	txBuffer[tcpOffset + 5] = (sequenceMCU >> 16) & 0xFF;
	txBuffer[tcpOffset + 6] = (sequenceMCU >> 8) & 0xFF;
	txBuffer[tcpOffset + 7] = sequenceMCU & 0xFF;
    // The ACK number (acknowledging the data they sent us)
	sequenceRemoteHost += receivedTcpPayloadLength;
	txBuffer[tcpOffset + 8] = (sequenceRemoteHost >> 24) & 0xFF;
	txBuffer[tcpOffset + 9] = (sequenceRemoteHost >> 16) & 0xFF;
	txBuffer[tcpOffset +10] = (sequenceRemoteHost >> 8) & 0xFF;
	txBuffer[tcpOffset +11] = sequenceRemoteHost & 0xFF;
	txBuffer[tcpOffset +12] = (tcpHeaderLen / 4) << 4; // Data Offset (5 * 4 = 20 bytes)
	// --- MODIFIED: Set PSH, ACK, and FIN flags to respond and close ---
	txBuffer[tcpOffset +13] = 0x19;     // Flags: PSH (0x08) + ACK (0x10) + FIN (0x01)
	txBuffer[tcpOffset +14] = 0x72; txBuffer[tcpOffset +15] = 0x10; // Window Size
	txBuffer[tcpOffset +16] = 0; // Checksum placeholder
	txBuffer[tcpOffset +17] = 0;
	txBuffer[tcpOffset +18] = 0; // Urgent Pointer
	txBuffer[tcpOffset +19] = 0;


    // --- 3. Add the HTTP Payload to the buffer ---
    for (uint16_t i = 0; httpResponse[i]; i++)
    {
    	txBuffer[tcpOffset + tcpHeaderLen + i] = httpResponse[i];
    }


    // --- 5. Transmit the Packet ---
    // Set the length of the packet (must be at least 60, but check Bit 16 below)
   	// Bit 15 - Last buffer bit = 1, because this packet spreads this buffer only.
    // Bit 16 - CRC and padding = 0, packets are automatically padded and the CRC performed
    // Bit 30 - Ownership bit = 0,  mark it as 'unused' by the CPU.
    // Bit 31 - Wrap bit = 0, using one only buffer and bugs the MAC. You restart the MAC to use the only buffer always.
    txDescriptor.status = totalPacketLength | (1 << 15) | (0 << 30) | (0 << 31);
	
	// ... (your hardware-specific transmit code) ...
	(*(volatile uint32_t*)0x42000800U) &= 0xFFFFFFFF ^ (1 << 3);
	(*(volatile uint32_t*)0x42000800U) |= (1 << 3);
	rxDescriptor->address &= 0xFFFFFFFE;
	(*(volatile uint32_t*)0x42000800U) |= (1 << 9);

    // ... (your wait loop) ...
	uint32_t timeoutMillis = millis + 100;
	uint8_t sentSuccessfully = 0;
	while (!((*(volatile uint32_t*)0x42000814U) & (1 << 5))) {
	    if (millis > timeoutMillis) {
	        rtt_console("\nError: Timed out waiting for HTTP Response transmission.");
	        break;
	    }
	}
	if ((*(volatile uint32_t*)0x42000814U) & (1 << 5)) {
	    (*(volatile uint32_t*)0x42000814U) = (1 << 5);
	    rtt_console("\nHTTP 200 OK Response sent successfully!");
	    sentSuccessfully = 1;
	}


    // --- 6. Update Our Sequence Number State ---
    if (sentSuccessfully) {
        // We must advance our sequence number by the amount of data we sent
        sequenceMCU += payloadLength;
        // The FIN flag also consumes one sequence number
        sequenceMCU++;
    } else {
        // If the send failed, roll back the ACK number calculation
        sequenceRemoteHost -= receivedTcpPayloadLength;
    }
}


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void processPacketARP().

void processPacketARP()
{
	// It's an ARP packet. Now, check if it's a request for our IP address.
	// ARP Opcode is at offset 20-21. 1 = request, 2 = reply.
	if (rxBuffer[20] == 0x00 && rxBuffer[21] == 0x01)
	{
		// It's an ARP Request.
		// The Target Protocol Address (the IP being asked for) is at offset 38.
		// Let's see if it's asking for our IP.
		for (int i = 0; i < 4; i++)
		{
			if (rxBuffer[38 + i] != ipMCU[i]) { return; }
		}
	
		// This ARP request is for us! We need to send a reply.
		rtt_console("\nIt's an ARP packet for us! Sending reply...");

		// --- 2. CONSTRUCT THE ARP REPLY ---

		// --- Ethernet Header (14 bytes) ---
		for (int i = 0; i < 6; i++) txBuffer[i] = macRemoteHost[i]; // Destination MAC
		for (int i = 0; i < 6; i++) txBuffer[i + 6] = macMCU[i];   // Source MAC (our MAC)
		txBuffer[12] = 0x08; txBuffer[13] = 0x06; // EtherType: 0x0806 for ARP

		// --- ARP Payload (28 bytes) ---
		txBuffer[14] = 0x00; txBuffer[15] = 0x01; // Hardware Type: Ethernet (1)
		txBuffer[16] = 0x08; txBuffer[17] = 0x00; // Protocol Type: IPv4 (0x0800)
		txBuffer[18] = 6;  // Hardware Address Length (MAC)
		txBuffer[19] = 4;  // Protocol Address Length (IP)
		txBuffer[20] = 0x00; txBuffer[21] = 0x02; // Opcode: Reply (2)

		// Sender Hardware Address (SHA): Our MAC address
		for (int i = 0; i < 6; i++) txBuffer[22 + i] = macMCU[i];
		// Sender Protocol Address (SPA): Our IP address
		for (int i = 0; i < 4; i++) txBuffer[28 + i] = ipMCU[i];

		// Target Hardware Address (THA): The MAC of the original requester
		for (int i = 0; i < 6; i++) txBuffer[32 + i] = macRemoteHost[i];
		// Target Protocol Address (TPA): The IP of the original requester
		for (int i = 0; i < 4; i++) txBuffer[38 + i] = rxBuffer[28 + i];

		// --- 3. SEND THE PACKET (same as your sendTCPACK) ---

		// Set the length of the packet (must be at least 60, but check Bit 16 below)
		// The total packet size is 14 (Eth) + 28 (ARP) = 42 bytes.
	   	// Bit 15 - Last buffer bit = 1, because this packet spreads this buffer only.
	    // Bit 16 - CRC and padding = 0, packets are automatically padded and the CRC performed
	    // Bit 30 - Ownership bit = 0,  mark it as 'unused' by the CPU.
	    // Bit 31 - Wrap bit = 0, using one only buffer and bugs the MAC. You restart the MAC to use the only buffer always.
		txDescriptor.status = 42 | (1 << 15) | (0 << 30) | (0 << 31);

		// Disabling the transmitter and re-enabling it resets the Transmit Queue Pointer.
		(*(volatile uint32_t*)0x42000800U) &= 0xFFFFFFFF ^ (1 << 3);
		(*(volatile uint32_t*)0x42000800U) |= (1 << 3);

		// Writing 1 to TSTART tells the GMAC to check the descriptors and send.
		(*(volatile uint32_t*)0x42000800U) |= (1 << 9);

		// Wait for transmission to complete
		uint32_t timeoutMillis = millis + 100;
		while (!((*(volatile uint32_t*)0x42000814U) & (1 << 5)))
		{
			if (millis > timeoutMillis)
			{
				rtt_console("\nError: Timed out waiting for ARP reply transmission.");
				break;
			}
		}

		// Check if the transmission was successful and clear the status flag
		if ((*(volatile uint32_t*)0x42000814U) & (1 << 5))
		{
			// Important: Clear the status bit by writing a 1 to it
			(*(volatile uint32_t*)0x42000814U) = (1 << 5);
			rtt_console("\nARP Reply sent successfully!");
		}
	}
	// If it's not a request for our IP it can be a REPLY (Opcode 2) from our Gateway
    else if (rxBuffer[20] == 0x00 && rxBuffer[21] == 0x02) // Opcode Reply
    {
    	rtt_console("\nReceived ARP Reply from IP: ");
        rtt_console_number(rxBuffer[28]); rtt_console(".");
        rtt_console_number(rxBuffer[29]); rtt_console(".");
        rtt_console_number(rxBuffer[30]); rtt_console(".");
        rtt_console_number(rxBuffer[31]); 

        // Check if sender IP is our Gateway IP
        uint8_t isGateway = 1;
        for(int i=0; i<4; i++)
        {
            if(rxBuffer[28+i] != ipGateway[i]) {return;}
        }

        
        // Store the Gateway MAC!
        for(int i=0; i<6; i++) macGateway[i] = rxBuffer[22+i];
        rtt_console("\nGateway MAC Address Resolved: ");
    	rtt_console_hex((char*)macGateway, 6);
        
        // If we were waiting for this to start a connection, trigger it now
        if(clientState == 1) 
        {
            initiateTCPConnection();
        }
    }
}


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void requestServerUpdate().

void requestServerUpdate()
{
    rtt_console("\nStarting Server Update Request...");
    
    // 1. Check if we have the Gateway MAC. If not, ARP for it.
    uint8_t hasGatewayMac = 0;
    for(int i=0; i<6; i++) if(macGateway[i] != 0) { hasGatewayMac = 1; }
    
    if(!hasGatewayMac)
    {
        rtt_console("\nGateway MAC unknown. Sending ARP Request...");
        clientState = 1; // Waiting for ARP
        sendARPRequestForGateway();
    }
    else
    {
        initiateTCPConnection();
    }
}


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void sendARPRequestForGateway().

void sendARPRequestForGateway()
{
    // Construct ARP Request for ipGateway
    // Use Broadcast MAC for destination
    for (int i = 0; i < 6; i++) txBuffer[i] = 0xFF; 
    // Source MAC: Us
    for (int i = 0; i < 6; i++) txBuffer[i + 6] = macMCU[i];
    txBuffer[12] = 0x08; txBuffer[13] = 0x06; // EtherType ARP

    // ARP Payload
    txBuffer[14] = 0x00; txBuffer[15] = 0x01; // Hardware Ethernet
    txBuffer[16] = 0x08; txBuffer[17] = 0x00; // Protocol IPv4
    txBuffer[18] = 6; txBuffer[19] = 4;
    txBuffer[20] = 0x00; txBuffer[21] = 0x01; // Opcode REQUEST

    for (int i = 0; i < 6; i++) txBuffer[22 + i] = macMCU[i]; // Sender MAC
    for (int i = 0; i < 4; i++) txBuffer[28 + i] = ipMCU[i];  // Sender IP
    for (int i = 0; i < 6; i++) txBuffer[32 + i] = 0x00;      // Target MAC (Zero)
    for (int i = 0; i < 4; i++) txBuffer[38 + i] = ipGateway[i]; // Target IP (Gateway)

    
    // --- 5. Transmit the Packet ---
    // Set the length of the packet (must be at least 60, but check Bit 16 below)
    // (The length of this frame is 42 bytes )
   	// Bit 15 - Last buffer bit = 1, because this packet spreads this buffer only.
    // Bit 16 - CRC and padding = 0, packets are automatically padded and the CRC performed
    // Bit 30 - Ownership bit = 0,  mark it as 'unused' by the CPU.
    // Bit 31 - Wrap bit = 0, using one only buffer and bugs the MAC. You restart the MAC to use the only buffer always.
    txDescriptor.status = 42 | (1 << 15) | (0 << 30) | (0 << 31);
    
    // Disabling the transmiter and re-enabling it makes the Transmit Queue Pointer Register point to the start of the transmit descriptor list.
	(*(volatile uint32_t*)0x42000800U) &= 0xFFFFFFFF ^ (1 << 3);
	(*(volatile uint32_t*)0x42000800U) |= (1 << 3);

	// Writing 1 to TSTART tells the GMAC to check the descriptors and send.
	(*(volatile uint32_t*)0x42000800U) |= (1 << 9);

	// 4. Wait for transmission to complete
	uint32_t timeoutMillis = millis + 100;
	while (!((*(volatile uint32_t*)0x42000814U) & (1 << 5)))
	{
	    if (millis > timeoutMillis)
	    {
	        rtt_console("\nError: Timed out waiting for an ARP Request For Gateway transmission to complete.");
	        break;
	    }
	}

	if ((*(volatile uint32_t*)0x42000814U) & (1 << 5))
	{
	    // Important: Clear the status bit by writing a 1 to it
	    (*(volatile uint32_t*)0x42000814U) = (1 << 5);
	    rtt_console("\nARP Request For Gateway packet sent successfully!");
	}
}


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void initiateTCPConnection().

void initiateTCPConnection()
{
    rtt_console("\nInitiating TCP Handshake...");
    clientState = 2; // SYN Sent state

    // PREPARE GLOBALS FOR THE SEND FUNCTION
    // 1. Ethernet Destination is the GATEWAY
    for(int i=0; i<6; i++) macRemoteHost[i] = macGateway[i];
    
    // 2. IP Destination is the TARGET SERVER
    for(int i=0; i<4; i++) ipRemoteHost[i] = ipTargetServer[i];
    
    // 3. Ports
    portRemoteHost = 80;
    portMCU = localPort++; // Cycle our port
    
    sequenceMCU = millis; // Random-ish start
    sequenceRemoteHost = 0; 
    
    // Send SYN (0x02)
    sendTCPACK(0x02); 
}

// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void sendHTTPGetRequest().

void sendHTTPGetRequest()
{
    // 1. Construct Payload
    uint16_t payloadLen = 0;
    while(httpReq[payloadLen]) payloadLen++;

    // 2. Prepare Headers
    // Ethernet: Dest = Gateway MAC
    for (int i = 0; i < 6; i++) txBuffer[i] = macGateway[i];
    for (int i = 0; i < 6; i++) txBuffer[i + 6] = macMCU[i];
    txBuffer[12] = 0x08; txBuffer[13] = 0x00;

    // IP: Dest = Server IP
    uint16_t totalIpLen = 20 + 20 + payloadLen;
    txBuffer[14] = 0x45; txBuffer[15] = 0x00;
    txBuffer[16] = (totalIpLen >> 8) & 0xFF; txBuffer[17] = totalIpLen & 0xFF;
    txBuffer[18] = 0x00; txBuffer[19] = 0x00;
    txBuffer[20] = 0x40; txBuffer[21] = 0x00;
    txBuffer[22] = 64; txBuffer[23] = 0x06; 
    txBuffer[24] = 0x00; txBuffer[25] = 0x00; // Checksum placeholder
    for (int i = 0; i < 4; i++) txBuffer[26 + i] = ipMCU[i];
    for (int i = 0; i < 4; i++) txBuffer[30 + i] = ipTargetServer[i]; // IP of remote server that hashes the MCU public IP

    // TCP
    uint8_t tcpOffset = 34;
    txBuffer[tcpOffset + 0] = (portMCU >> 8) & 0xFF;
    txBuffer[tcpOffset + 1] = portMCU & 0xFF;
    txBuffer[tcpOffset + 2] = (portRemoteHost >> 8) & 0xFF;
    txBuffer[tcpOffset + 3] = portRemoteHost & 0xFF;
    
    // SEQ/ACK
    txBuffer[tcpOffset + 4] = (sequenceMCU >> 24) & 0xFF;
    txBuffer[tcpOffset + 5] = (sequenceMCU >> 16) & 0xFF;
    txBuffer[tcpOffset + 6] = (sequenceMCU >> 8) & 0xFF;
    txBuffer[tcpOffset + 7] = sequenceMCU & 0xFF;
    
    txBuffer[tcpOffset + 8] = (sequenceRemoteHost >> 24) & 0xFF;
    txBuffer[tcpOffset + 9] = (sequenceRemoteHost >> 16) & 0xFF;
    txBuffer[tcpOffset +10] = (sequenceRemoteHost >> 8) & 0xFF;
    txBuffer[tcpOffset +11] = sequenceRemoteHost & 0xFF;
    
    txBuffer[tcpOffset +12] = (20/4) << 4; 
    txBuffer[tcpOffset +13] = 0x18; // PSH | ACK
    txBuffer[tcpOffset +14] = 0x72; txBuffer[tcpOffset +15] = 0x10;
    txBuffer[tcpOffset +16] = 0; txBuffer[tcpOffset +17] = 0;
    txBuffer[tcpOffset +18] = 0; txBuffer[tcpOffset +19] = 0;

    // Copy Payload
    for(int i=0; i<payloadLen; i++) txBuffer[tcpOffset + 20 + i] = httpReq[i];

    // Important: Calculate IP Checksum (Software or enable Hardware Offload)
    // Your setupConfGMAC enabled TXCOEN (Checksum Offload), so the placeholder 0 is fine.
    
        // --- 5. Transmit the Packet ---
    // Set the length of the packet (must be at least 60, but check Bit 16 below)
    uint16_t totalPacketLen = 14 + totalIpLen;
   	// Bit 15 - Last buffer bit = 1, because this packet spreads this buffer only.
    // Bit 16 - CRC and padding = 0, packets are automatically padded and the CRC performed
    // Bit 30 - Ownership bit = 0,  mark it as 'unused' by the CPU.
    // Bit 31 - Wrap bit = 0, using one only buffer and bugs the MAC. You restart the MAC to use the only buffer always.
    txDescriptor.status = totalPacketLen | (1 << 15) | (0 << 30) | (0 << 31);
    
    // Disabling the transmiter and re-enabling it makes the Transmit Queue Pointer Register point to the start of the transmit descriptor list.
	(*(volatile uint32_t*)0x42000800U) &= 0xFFFFFFFF ^ (1 << 3);
	(*(volatile uint32_t*)0x42000800U) |= (1 << 3);

	// Writing 1 to TSTART tells the GMAC to check the descriptors and send.
	(*(volatile uint32_t*)0x42000800U) |= (1 << 9);

	// 4. Wait for transmission to complete
	uint32_t timeoutMillis = millis + 100;
	while (!((*(volatile uint32_t*)0x42000814U) & (1 << 5)))
	{
	    if (millis > timeoutMillis)
	    {
	        rtt_console("\nError: Timed out waiting for a HTTP GET Request transmission to complete.");
	        break;
	    }
	}

	if ((*(volatile uint32_t*)0x42000814U) & (1 << 5))
	{
	    // Important: Clear the status bit by writing a 1 to it
	    (*(volatile uint32_t*)0x42000814U) = (1 << 5);
	    rtt_console("\nHTTP GET Request packet sent successfully!");
	    // Advance Sequence for next packet
    	sequenceMCU += payloadLen;
	}    
}


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void processPacketICMP().

void processPacketICMP()
{
    // 1. Determine offsets and basic headers
    uint8_t ipHdrLenVal = (rxBuffer[14] & 0x0F); // IHL is bottom 4 bits
    uint16_t ipHeaderLengthBytes = ipHdrLenVal * 4;
    uint32_t icmpOffset = 14 + ipHeaderLengthBytes;
    
    // ICMP Type is at offset 0 of the ICMP header
    uint8_t type = rxBuffer[icmpOffset];
    uint8_t code = rxBuffer[icmpOffset + 1];

    if (type == 0x00) // Echo Reply (Pong)
    {
        rtt_console("\nReceived ICMP Echo Reply!");
        // Optional: Print sequence number
        uint16_t receivedSeq = (rxBuffer[icmpOffset + 6] << 8) | rxBuffer[icmpOffset + 7];
        rtt_console(" Seq: "); rtt_console_number(receivedSeq);
    }
    else if (type == 0x08) // Echo Request (Ping)
    {
        rtt_console("\nReceived ICMP Request. Sending Reply...");

        // --- PREPARE RESPONSE IN txBuffer ---

        // 1. Get Total IP Packet Length from RX Buffer (Bytes 2 and 3 of IP header)
        uint16_t totalIpLen = (rxBuffer[16] << 8) | rxBuffer[17];
        uint16_t totalFrameLen = 14 + totalIpLen;
        
        // Ensure we don't exceed buffer size
        if(totalFrameLen > TX_BUFFER_SIZE) return;

        // 2. Ethernet Header: Swap MACs
        for (int i = 0; i < 6; i++) txBuffer[i] = rxBuffer[6 + i]; // Dest = Old Source
        for (int i = 0; i < 6; i++) txBuffer[i + 6] = macMCU[i];   // Source = Us
        txBuffer[12] = 0x08; txBuffer[13] = 0x00; // EtherType IPv4

        // 3. IP Header: Copy RX header, then Swap IPs
        for (int i = 0; i < ipHeaderLengthBytes; i++) {
            txBuffer[14 + i] = rxBuffer[14 + i];
        }
        // Swap IPs
        for (int i = 0; i < 4; i++) txBuffer[26 + i] = ipMCU[i];      // Source IP = Us
        for (int i = 0; i < 4; i++) txBuffer[30 + i] = rxBuffer[26 + i]; // Dest IP = Old Source
        
         // Zero out IP Checksum temporarily
        txBuffer[24] = 0x00; txBuffer[25] = 0x00;

        // Calculate the IPv4 Header Checksum
        // We pass the pointer to the start of the IP header (index 14) and the header length (usually 20)
        uint16_t ipChecksum = calculateChecksumICMP(&txBuffer[14], ipHeaderLengthBytes);
        
        // Write the result back (Big Endian)
        txBuffer[24] = (ipChecksum >> 8) & 0xFF;
        txBuffer[25] = ipChecksum & 0xFF;

        // 4. ICMP Header & Payload: Copy strictly what we received
        uint16_t icmpLen = totalIpLen - ipHeaderLengthBytes;
        for (int i = 0; i < icmpLen; i++) {
            txBuffer[icmpOffset + i] = rxBuffer[icmpOffset + i];
        }

        // 5. Modify for Reply
        txBuffer[icmpOffset] = 0x00;     // Type: Echo Reply
        txBuffer[icmpOffset + 1] = 0x00; // Code: 0
        
        // 6. Recalculate ICMP Checksum
        // Important: Set checksum bytes to 0 before calculation
        txBuffer[icmpOffset + 2] = 0x00;
        txBuffer[icmpOffset + 3] = 0x00;
        
        uint16_t checksum = calculateChecksumICMP(&txBuffer[icmpOffset], icmpLen);
        txBuffer[icmpOffset + 2] = (checksum >> 8) & 0xFF;
        txBuffer[icmpOffset + 3] = checksum & 0xFF;

        #if 0
        rtt_console("\n--- ICMP REPLY FRAME START ---\n");
        
        const char hexChars[] = "0123456789ABCDEF";
        char strBuf[4]; // Holds "XY " + null terminator

        for (uint32_t i = 0; i < totalFrameLen; i++)
        {
            uint8_t byte = txBuffer[i];
            
            // Manual integer to hex string conversion to avoid sprintf overhead
            strBuf[0] = hexChars[(byte >> 4) & 0x0F]; // High nibble
            strBuf[1] = hexChars[byte & 0x0F];        // Low nibble
            strBuf[2] = ' ';                          // Space for readability
            strBuf[3] = '\0';                         // Terminator
            
            rtt_console(strBuf);

            // Print a newline every 16 bytes (like Wireshark/HeixView)
            if ((i + 1) % 16 == 0)
            {
                rtt_console("\n");
            }
        }
        rtt_console("\n--- ICMP REPLY FRAME END ---\n");
        #endif

        // --- TRANSMIT ---
	    // Set the length of the packet (must be at least 60, but check Bit 16 below)
	   	// Bit 15 - Last buffer bit = 1, because this packet spreads this buffer only.
	    // Bit 16 - CRC and padding = 0, packets are automatically padded and the CRC performed
	    // Bit 30 - Ownership bit = 0,  mark it as 'unused' by the CPU.
	    // Bit 31 - Wrap bit = 0, using one only buffer and bugs the MAC. You restart the MAC to use the only buffer always.
	    txDescriptor.status = totalFrameLen | (1 << 15) | (0 << 30) | (0 << 31);
	    
	    // Disabling the transmiter and re-enabling it makes the Transmit Queue Pointer Register point to the start of the transmit descriptor list.
		(*(volatile uint32_t*)0x42000800U) &= 0xFFFFFFFF ^ (1 << 3);
		(*(volatile uint32_t*)0x42000800U) |= (1 << 3);

		// Writing 1 to TSTART tells the GMAC to check the descriptors and send.
		(*(volatile uint32_t*)0x42000800U) |= (1 << 9);

		// 4. Wait for transmission to complete
		uint32_t timeoutMillis = millis + 100;
		while (!((*(volatile uint32_t*)0x42000814U) & (1 << 5)))
		{
		    if (millis > timeoutMillis)
		    {
		        rtt_console("\nError: Timed out waiting for a ICMP Reply transmission to complete.");
		        break;
		    }
		}

		if ((*(volatile uint32_t*)0x42000814U) & (1 << 5))
		{
		    // Important: Clear the status bit by writing a 1 to it
		    (*(volatile uint32_t*)0x42000814U) = (1 << 5);
		    rtt_console("\nICMP Reply sent successfully!");
		}   
    }
}


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void calculateChecksumICMP().

uint16_t calculateChecksumICMP(uint8_t* data, uint16_t length)
{
    uint32_t sum = 0;
    
    // Sum all 16-bit words
    for (int i = 0; i < length; i += 2)
    {
        // Handle odd lengths by padding the last byte with 0
        uint16_t word = (data[i] << 8) | ((i + 1 < length) ? data[i + 1] : 0);
        sum += word;
    }

    // Fold 32-bit sum to 16 bits
    while (sum >> 16)
    {
        sum = (sum & 0xFFFF) + (sum >> 16);
    }

    return ~((uint16_t)sum);
}