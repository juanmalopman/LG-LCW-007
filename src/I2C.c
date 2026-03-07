
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// Includes.

#include "framework.h"
#include "tick.h"

// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// Global variables.


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// Functions.


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void setupI2C().

void setupI2C()
{
	setupPinsI2C();
	setupConfHostI2C();
}


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void setupPinsI2C().

void setupPinsI2C()
{
	// ==============================================================================================
	// Configutre I2C pins multiplexing. Peripheral 'C' = I2C
	// ==============================================================================================
	// SIGNAL:		PIN#:		PINPORT:	SERCOM0:
	// SDA			17			PA08		PAD[0]
    // SCL			18			PA09		PAD[1]
	// 

	// ==============================================================================================
	// 32.8.13 Peripheral Multiplexing n
	// ==============================================================================================
	// PORTA->       offset: PMUX
	// 0x41008000U           0x30 + n*0x01 [n=0..15]
	(*(volatile uint8_t*)0x41008034U) = 0x22U;
	// Bits 7:4 – PMUXO[3:0] Peripheral Multiplexing for Odd-Numbered Pin = (PA09) 0x2, Peripheral function C selected 
	// Bits 3:0 – PMUXE[3:0] Peripheral Multiplexing for Even-Numbered Pin = (PA08) 0x2, Peripheral function C selected

	// ==============================================================================================
	// 32.8.13 Peripheral Multiplexing n
	// ==============================================================================================
	// PORTA->       offset: PINCFG
	// 0x41008000U           0x40 + n*0x01 [n=0..31]
	//									 8   4   0
	//									 |   |   |
	(*(volatile uint8_t*)0x41008048U) = 0b00000011U;
	// Bit 1 – INEN Input Enable = 1, Input buffer for the I/O pin is enabled, and the input value will be sampled when required.
	// Bit 0 – – PMUXEN Peripheral Multiplexer Enable = 1, (PA08) enables the peripheral selection in PMUXn to control the pad.
	//									 8   4   0
	//									 |   |   |
	(*(volatile uint8_t*)0x41008049U) = 0b00000011U;
	// Bit 1 – INEN Input Enable = 1, Input buffer for the I/O pin is enabled, and the input value will be sampled when required.
	// Bit 0 – – PMUXEN Peripheral Multiplexer Enable = 1, (PA09) enables the peripheral selection in PMUXn to control the pad.
}


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void setupConfHostI2C().

void setupConfHostI2C()
{
	// Table 14-9. PCHCTRLm Mapping - 7 - GCLK_SERCOM0_CORE - SERCOM0 Core

	// ==============================================================================================
	// 14.8.3 Generator Control
	// ==============================================================================================
	// GCLK->        offset: PCHCTRL7
	// 0x40001C00U           0x80 + m*0x04 [m=0..47]
	//									  32  28  24  20  16  12  8   4   0
	//									  |   |   |   |   |   |   |   |   |
	(*(volatile uint32_t*)0x40001C9CU) = 0b00000000000000000000000000000000U;
	// Bit 6 – CHEN Channel Enable = 0, The Peripheral Channel is disabled
	//									   32  28  24  20  16  12  8   4   0
	//									   |   |   |   |   |   |   |   |   |
 	(*(volatile uint32_t*)0x40001C9CU) |= 0b00000000000000000000000000000001U;
	// Bits 3:0 – GEN[3:0] Generator Selection = 1, Generic Clock Generator 1 (2Mhz)
 	//									   32  28  24  20  16  12  8   4   0
	//									   |   |   |   |   |   |   |   |   |
 	(*(volatile uint32_t*)0x40001C9CU) |= 0b00000000000000000000000001000000U;
	// Bit 6 – CHEN Channel Enable = 1, The Peripheral Channel is enabled.

	while(!((*(volatile uint32_t*)0x40001C9CU) & (1 << 6))) { /* Wait for channel to be enabled */ }

 	// Very similar to the GCLK-> offset: PCHCTRL1 setup used for the MCU DLL.

 	// GCLK_SERCOM_SLOW is not configured. It's needed if using SMBus timing.

	// ==============================================================================================
	// 36.10.1 Control A
	// ==============================================================================================
	// SERCOM0->     offset: CTRLA
	// 0x40003000U           0x00
	//									   32  28  24  20  16  12  8   4   0
	//									   |   |   |   |   |   |   |   |   |
	(*(volatile uint32_t*)0x40003000U) |= 0b00000000000000000000000000000001U;
	// Bit 0 – SWRST Software Reset = 1, resets all registers in the SERCOM, except DBGCTRL, to their initial state, and the SERCOM will be disabled.

	// ==============================================================================================
	// 36.10.9 Synchronization Busy
	// ==============================================================================================
	// SERCOM0->     offset: SYNCBUSY 
	// 0x40003000U           0x1C
	//                                                                        | Non-initialized designators become "0"
	while( ((*(volatile uint32_t*)0x4000301CU) & *(uint32_t*)&(struct myBits) { .b00 = 1 }) ) { /* Wait */ }
	// Bit 0 – SWRST Software Reset Synchronization Busy = 1, SWRST synchronization is busy

	// ==============================================================================================
	// 36.10.1 Control A
	// ==============================================================================================
	// SERCOM0->     offset: CTRLA
	// 0x40003000U           0x00
	//									   32  28  24  20  16  12  8   4   0
	//									   |   |   |   |   |   |   |   |   |
	(*(volatile uint32_t*)0x40003000U) |= 0b00000000001000000000000010010100U;
	// Bits 21:20 – SDAHOLD[1:0] = 0x2, 300-600ns hold time
	// Bit 7 – RUNSTDBY Run in Standby = 1, GCLK_SERCOMx_CORE is enabled in all sleep modes
	// Bits 4:2 – MODE[2:0] Operating Mode = 0x5, HOST and not client.

	// ==============================================================================================
	// 36.10.4 Baud Rate
	// ==============================================================================================
	// SERCOM0->     offset: BAUD
	// 0x40003000U           0x0C
	//									  32  28  24  20  16  12  8   4   0
	//									  |   |   |   |   |   |   |   |   |
	(*(volatile uint32_t*)0x4000300CU) = 0b00000000000000000000000000000101U;
	// T_RISE is driven by bus capacitance and pull-up resistors value. It's almost negligible.
	// Bits 7:0 – BAUD[7:0] Host Baud Rate = 5, 99.4KHz = f_SCL = f_GCLK / (10 + 2*BAUD + f_GCLK * T_RISE)

	// ==============================================================================================
	// 36.10.1 Control A
	// ==============================================================================================
	// SERCOM0->     offset: CTRLA
	// 0x40003000U           0x00
	//									   32  28  24  20  16  12  8   4   0
	//									   |   |   |   |   |   |   |   |   |
	(*(volatile uint32_t*)0x40003000U) |= 0b00000000000000000000000000000010U;
	// Bit 1 – ENABLE Enable = 1, The peripheral is enabled.

	// ==============================================================================================
	// 36.10.9 Synchronization Busy
	// ==============================================================================================
	// SERCOM0->     offset: SYNCBUSY
	// 0x40003000U           0x1C
	//                                                                        | Non-initialized designators become "0"
	while( ((*(volatile uint32_t*)0x4000301CU) & *(uint32_t*)&(struct myBits) { .b01 = 1 }) ) { /* Wait */ }
	// Bit 1 – ENABLE SERCOM Enable Synchronization Busy = 1, enable synchronization is busy.

	// ==============================================================================================
	// 36.10.8 Status
	// ==============================================================================================
	// SERCOM0->     offset: STATUS
	// 0x40003000U           0x1A
	//									  16  12  8   4   0
	//								      |   |   |   |   |
	(*(volatile uint16_t*)0x4000301AU) = 0b0000000000010000U;
	// Bits 5:4 – BUSSTATE[1:0] Bus State = 1, IDLE, The Bus state is waiting for a transaction to be initialized

	console("\nConfigured as a I2C Host!");
}


// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void writeByteI2C().

// SERCOM0 I2C Register Base Address
#define SERCOM0_I2CM_BASE 0x40003000U

// Helper function to write a single byte and handle ACK/NACK
// Returns 0 on success (ACK), -1 on error (NACK)
static int8_t writeByteI2C(uint8_t data)
{
    volatile uint8_t* INTFLAG = (uint8_t*)(SERCOM0_I2CM_BASE + 0x18);
    volatile uint16_t* STATUS  = (uint16_t*)(SERCOM0_I2CM_BASE + 0x1A);
    volatile uint32_t* DATA    = (uint32_t*)(SERCOM0_I2CM_BASE + 0x28);

    // Write the next data byte
    *DATA = data;

    // Wait for the Host Ready to Transmit flag (Master on Bus) (set after a data byte OR the address is sent).
    uint32_t waitMillis;
    uint8_t tenTimes = 10;
    while (!(*INTFLAG & (1 << 0)) && tenTimes) {if(tenTimes != 10){console("\nStuck here! ID:15");} tenTimes--; waitMillis = millis + 1; while(millis<waitMillis){/* Wait for MB flag */ } }

    // After the flag is set, check if the client sent a NACK (Not Acknowledge)
    if (*STATUS & (1 << 2)) { /* Check RXNACK bit 2*/ return -1; /* Error: Client NACK'd*/ }
    
    return 0; // Success
}




// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// void sendLightsUpdateI2C().

void sendLightsUpdateI2C()
{
	if (!sendLightsUpdateFromOutsideInterruptI2C) { return; }

	sendLightsUpdateFromOutsideInterruptI2C = 0;

	console("\nSending I2C...");
    
    uint8_t lightData[12] = {
        (redMainLamps >> 1), (greenMainLamps >> 1), (blueMainLamps >> 1),
        (redMainLamps & 1) | (redMainLamps >> 1), (greenMainLamps & 1) | (greenMainLamps >> 1), (blueMainLamps & 1) | (blueMainLamps >> 1),
        (whiteMainLamps >> 1), 0, 0,
        (whiteMainLamps & 1) | (whiteMainLamps >> 1), 0, 0
    };

    // const uint8_t SLAVE_ADDRESS = 0x0CU; // 0b0001100
    const uint8_t SLAVE_ADDRESS = 0x14; // 0b0010100

    
    volatile uint32_t* ADDR   = (uint32_t*)(SERCOM0_I2CM_BASE + 0x24);
    volatile uint16_t* STATUS = (uint16_t*)(SERCOM0_I2CM_BASE + 0x1A);
    volatile uint32_t* CTRLB  = (uint32_t*)(SERCOM0_I2CM_BASE + 0x04);
    uint8_t tenTimes = 10;
    uint32_t waitMillis;

    // 1. Wait for the bus to be IDLE before starting a new transaction
    // BUSSTATE bits 5:4 must be 0b01
    while ((((*STATUS >> 4) & 0x3) != 1) && tenTimes) {if(tenTimes != 10){console("\nStuck here! ID:7");} tenTimes--; waitMillis = millis + 1; while(millis<waitMillis){/* Wait for bus to be IDLE */} }
    
    // 2. Issue a START condition by writing the slave address + write bit (0)
    *ADDR = (SLAVE_ADDRESS << 1) | 0;

    // 3. Wait for the address to be sent and check for ACK/NACK, he MB (Master on Bus) flag will be set after the address is sent.
    volatile uint8_t* INTFLAG = (uint8_t*)(SERCOM0_I2CM_BASE + 0x18);

    tenTimes = 10;
    while (!(*INTFLAG & (1 << 0)) && tenTimes) {if(tenTimes != 10){console("\nStuck here! ID:3");} tenTimes--; waitMillis = millis + 1; while(millis<waitMillis){/* Wait for MB flag */ } }
    // Check for the ACK/NACK.
    if (*STATUS & (1 << 2)) { *CTRLB |= (3 << 16); console("\nSlave did not ACK address!"); return; }

    // 4. Loop through the data and send it

    // First enable the I2CtoPWM-LP5012RUKR chip. 8.6.1 DEVICE_CONFIG0 bit 6 to 1 = LP50xx enabled.
    if (writeByteI2C(0x00U) != 0) { *CTRLB |= (3 << 16); console("\nI2C command failed. ID:9"); return; }
    if (writeByteI2C(0b01000000U) != 0) { *CTRLB |= (3 << 16); console("\nI2C command failed. ID:10"); return; }

     // 5. Wait the last packet to get completely sent and issue the STOP condition afterwards.
    tenTimes = 10;
    while (!(*INTFLAG & (1 << 0)) && tenTimes) {if(tenTimes != 10){console("\nStuck here! ID:16");} tenTimes--; waitMillis = millis + 1; while(millis<waitMillis){/* Wait for MB flag */ } }
    *CTRLB |= (3 << 16); // CMD = 3

    // 6. Wait for the bus to be IDLE again
    // BUSSTATE bits 5:4 must be 0b01
    tenTimes = 10;
    while ((((*STATUS >> 4) & 0x3) != 1) && tenTimes) {if(tenTimes != 10){console("\nStuck here! ID:7");} tenTimes--; waitMillis = millis + 1; while(millis<waitMillis){/* Wait for bus to be IDLE */} }
    
    // 7. Issue a second START condition by writing the slave address + write bit (0)
    *ADDR = (SLAVE_ADDRESS << 1) | 0;

    // 8. Wait for the address to be sent and check for ACK/NACK
    // The MB (Master on Bus) flag will be set after the address is sent.
    tenTimes = 10;
    while (!(*INTFLAG & (1 << 0)) && tenTimes) {if(tenTimes != 10){console("\nStuck here! ID:3");} tenTimes--; waitMillis = millis + 1; while(millis<waitMillis){/* Wait for MB flag */ } }
    // Check for the ACK/NACK.
    if (*STATUS & (1 << 2)) { *CTRLB |= (3 << 16); console("\nSlave did not ACK address!"); return; }

    // 9. Set the register to the fist color register.
	if (writeByteI2C(0x0BU) != 0) { *CTRLB |= (3 << 16); console("\nI2C command failed. ID:2"); return; }

    // 9. Loop through the color data writing to registers OUT0_COLOR 0Bh , OUT1_COLOR 0Ch etc.
    for (int i = 0; i < 12; i++)
    {
        // Then the value.
        if (writeByteI2C( lightData[i] ) != 0) { *CTRLB |= (3 << 16); console("\nI2C command failed. ID:4"); return; }
    }

    // 10. Wait the last packet to get completely sent and issue the STOP condition afterwards.
    tenTimes = 10;
    while (!(*INTFLAG & (1 << 0)) && tenTimes) {if(tenTimes != 10){console("\nStuck here! ID:15");} tenTimes--; waitMillis = millis + 1; while(millis<waitMillis){/* Wait for MB flag */ } }
    *CTRLB |= (3 << 16); // CMD = 3

    console("\nLights I2C command sent!");
}

// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// --------------------------------------------------------------------------------------------------
// INTERRUPTS (DISABLED)


void interruptI2CAMATCH() { dummyHandler(); } 
void interruptI2CDRDY() { dummyHandler(); }
void interruptI2CPREC() { dummyHandler(); }