//
// DEPENDENCIES
//

#include "framework.h"
#include "tick.h"
#include "ethernet.h"
#include "rtt.h"

//
// CONSTANTS
//

constexpr uint32_t I2C_TIMEOUT_SYNCBUSY_MS = 5U;   /* Max wait for any SYNCBUSY flag to clear */
constexpr uint32_t I2C_TIMEOUT_MB_FLAG_MS  = 10U;  /* Max wait for MB (Master on Bus) interrupt flag */
constexpr uint32_t I2C_TIMEOUT_BUS_IDLE_MS = 10U;  /* Max wait for the I2C bus to return to IDLE */
constexpr uint32_t I2C_TIMEOUT_GCLK_MS     = 5U;   /* Max wait for GCLK peripheral channel enable */

//
// FORWARD DECLARATIONS
//

static int8_t internal_issue_stop(void);
static int8_t internal_write_byte(uint8_t data);

//
// FUNCTIONS
//

static void internal_setup_pins(void)
{
	// Configure I2C pins multiplexing. Peripheral 'C' = I2C.
	// SIGNAL:		PIN#:		PINPORT:	SERCOM0:
	// SDA			17			PA08		PAD[0]
    // SCL			18			PA09		PAD[1]

	PORT_REGS->GROUP[0].PORT_PMUX[PIN_PA08C_SERCOM0_PAD0 / 2U] =	PORT_PMUX_PMUXO(MUX_PA09C_SERCOM0_PAD1) |   /* PA09 → peripheral C */
        														    PORT_PMUX_PMUXE(MUX_PA08C_SERCOM0_PAD0);    /* PA08 → peripheral C */

    PORT_REGS->GROUP[0].PORT_PINCFG[PIN_PA08C_SERCOM0_PAD0] =	PORT_PINCFG_PMUXEN_Msk |	/* Enable peripheral mux */
        														PORT_PINCFG_INEN_Msk;		/* Input enable */

    PORT_REGS->GROUP[0].PORT_PINCFG[PIN_PA09C_SERCOM0_PAD1] =	PORT_PINCFG_PMUXEN_Msk |	/* Enable peripheral mux */
        														PORT_PINCFG_INEN_Msk;		/* Input enable */
}

static void internal_setup_conf_host(void)
{
    tick_timer_t timeout;

	// 14.8.3 Generator Control
	GCLK_REGS->GCLK_PCHCTRL[7] = 0U; /* Clear register */

	// 14.8.3 Generator Control
	GCLK_REGS->GCLK_PCHCTRL[7] |= GCLK_PCHCTRL_GEN_GCLK1; /* Set GEN[3:0] = 1 → Generic Clock Generator 1 (2 MHz) */

 	// 14.8.3 Generator Control
	GCLK_REGS->GCLK_PCHCTRL[7] |= GCLK_PCHCTRL_CHEN_Msk; /* Set CHEN = 1 → Enable the Peripheral Channel */

	// 14.8.3 Generator Control
	tick_timer_start(&timeout, I2C_TIMEOUT_GCLK_MS);
	while (((GCLK_REGS->GCLK_PCHCTRL[7] & GCLK_PCHCTRL_CHEN_Msk) == 0U) && (tick_timer_running(&timeout) != false)) { /* wait */ } /* Wait for channel enable to take effect */

	// 36.10.1 Control A
	SERCOM0_REGS->I2CM.SERCOM_CTRLA |= SERCOM_I2CM_CTRLA_SWRST_Msk; // SWRST = 1, resets all registers except DBGCTRL, and the SERCOM will be disabled.

	// 36.10.9 Synchronization Busy
	tick_timer_start(&timeout, I2C_TIMEOUT_SYNCBUSY_MS);
	while (((SERCOM0_REGS->I2CM.SERCOM_SYNCBUSY & SERCOM_I2CM_SYNCBUSY_SWRST_Msk) != 0U) && (tick_timer_running(&timeout) != false)) { /* Wait */ } /* SWRST synchronization is busy */

	// 36.10.1 Control A
	SERCOM0_REGS->I2CM.SERCOM_CTRLA |=	SERCOM_I2CM_CTRLA_MODE_I2C_MASTER	|   /* MODE[2:0] = 0x5, Host/Master and not Slave/Client. */
    								SERCOM_I2CM_CTRLA_SDAHOLD_450NS  	|   /* SDAHOLD[1:0] = 0x2 (300-600ns). */
    								SERCOM_I2CM_CTRLA_RUNSTDBY_Msk;         /* RUNSTDBY = 1, GCLK_SERCOMx_CORE is enabled in all sleep modes. */

	// 36.10.4 Baud Rate
	SERCOM0_REGS->I2CM.SERCOM_BAUD = SERCOM_I2CM_BAUD_BAUD(5U);
	// T_RISE is driven by bus capacitance and pull-up resistors value. It's almost negligible.
	// Bits 7:0 – BAUD[7:0] Host Baud Rate = 5, 99.4KHz = f_SCL = f_GCLK / (10 + 2*BAUD + f_GCLK * T_RISE)

	// 36.10.1 Control A
	SERCOM0_REGS->I2CM.SERCOM_CTRLA |= SERCOM_I2CM_CTRLA_ENABLE_Msk; /* The peripheral is enabled */

	// 36.10.9 Synchronization Busy                                          | Non-initialized designators become "0"
	tick_timer_start(&timeout, I2C_TIMEOUT_SYNCBUSY_MS);
	while (((SERCOM0_REGS->I2CM.SERCOM_SYNCBUSY & SERCOM_I2CM_SYNCBUSY_ENABLE_Msk) != 0U) && (tick_timer_running(&timeout) != false)) { /* Wait */ } /* Enable Synchronization Busy */

	// 36.10.8 Status
	SERCOM0_REGS->I2CM.SERCOM_STATUS = SERCOM_I2CM_STATUS_BUSSTATE(SERCOM_I2CM_STATUS_BUSSTATE_IDLE_Val); /* The Bus state is waiting for a transaction to be initialized */

	rtt_console("\nConfigured as a I2C Host!");
}

// Helper function to issue a STOP condition and wait for it to complete.
// Returns 0 on success, -1 if the SYNCBUSY wait timed out.
static int8_t internal_issue_stop(void)
{
    tick_timer_t timeout;
    int8_t result = 0;

    // 36.10.2 Control B
    SERCOM0_REGS->I2CM.SERCOM_CTRLB |= SERCOM_I2CM_CTRLB_CMD(3U); /* Issue STOP */

    // 36.10.9 Synchronization Busy
    tick_timer_start(&timeout, I2C_TIMEOUT_SYNCBUSY_MS);
    while (((SERCOM0_REGS->I2CM.SERCOM_SYNCBUSY & SERCOM_I2CM_SYNCBUSY_SYSOP_Msk) != 0U) && (tick_timer_running(&timeout) != false)) { /* Wait */ }

    if ((SERCOM0_REGS->I2CM.SERCOM_SYNCBUSY & SERCOM_I2CM_SYNCBUSY_SYSOP_Msk) != 0U) { result = -1; } /* Timed out waiting for STOP to complete */

    return result;
}

// Helper function to write a single byte and handle ACK/NACK.
// Returns 0 on success (ACK), -1 on error (NACK or timeout).
static int8_t internal_write_byte(uint8_t data)
{
    tick_timer_t timeout;
    int8_t result = 0;

    SERCOM0_REGS->I2CM.SERCOM_DATA = SERCOM_I2CM_DATA_DATA(data); /* Write the next data byte */

    // Wait for the Host Ready to Transmit flag (Master on Bus) (set after a data byte OR the address is sent).
    tick_timer_start(&timeout, I2C_TIMEOUT_MB_FLAG_MS);
    while (((SERCOM0_REGS->I2CM.SERCOM_INTFLAG & SERCOM_I2CM_INTFLAG_MB_Msk) == 0U) && (tick_timer_running(&timeout) != false)) { /* Wait for MB flag */ }

    if ((SERCOM0_REGS->I2CM.SERCOM_INTFLAG & SERCOM_I2CM_INTFLAG_MB_Msk) == 0U)
    {
        result = -1; /* Timed out waiting for MB flag */
    }
    // After the flag is set, check if the client sent a NACK (Not Acknowledge)
    else if ((SERCOM0_REGS->I2CM.SERCOM_STATUS & SERCOM_I2CM_STATUS_RXNACK_Msk) != 0U) { /* Check RXNACK bit 2 */ result = -1; /* Error: Client NACK'd */ }
    else { /* ACK received, result stays 0 */ }

    return result;
}

void i2c_update_lights(void)
{
    tick_timer_t timeout;
    int8_t result = 0;
    uint8_t i;

    rtt_console("\nSending I2C...");

    const uint8_t lightData[12U] = {
        (uint8_t)(lamp_red   >> 1U), (uint8_t)(lamp_green  >> 1U), (uint8_t)(lamp_blue  >> 1U),
        (uint8_t)((lamp_red   & 1U) | (lamp_red   >> 1U)), (uint8_t)((lamp_green  & 1U) | (lamp_green  >> 1U)), (uint8_t)((lamp_blue  & 1U) | (lamp_blue  >> 1U)),
        (uint8_t)(lamp_white >> 1U), 0U, 0U,
        (uint8_t)((lamp_white & 1U) | (lamp_white >> 1U)), 0U, 0U
    };

    const uint8_t SLAVE_ADDRESS = 0x14U; // 0b0010100

    // 36.10.8 Status
    tick_timer_start(&timeout, I2C_TIMEOUT_BUS_IDLE_MS);
    while (((SERCOM0_REGS->I2CM.SERCOM_STATUS & SERCOM_I2CM_STATUS_BUSSTATE_Msk) != SERCOM_I2CM_STATUS_BUSSTATE_IDLE) && (tick_timer_running(&timeout) != false)) { /* Wait for bus to be IDLE */ }

    if ((SERCOM0_REGS->I2CM.SERCOM_STATUS & SERCOM_I2CM_STATUS_BUSSTATE_Msk) != SERCOM_I2CM_STATUS_BUSSTATE_IDLE)
    {
        rtt_console("\nI2C bus did not become IDLE. Will retry.");
        result = -1;
    }

    if (result == 0)
    {
        // 36.10.10 Address
        SERCOM0_REGS->I2CM.SERCOM_ADDR = SERCOM_I2CM_ADDR_ADDR((uint32_t)((uint32_t)(SLAVE_ADDRESS << 1U) | 0U)); /* Issue START + slave address + write bit */

        // 36.10.7 Interrupt Flag Status and Clear
        tick_timer_start(&timeout, I2C_TIMEOUT_MB_FLAG_MS);
        while (((SERCOM0_REGS->I2CM.SERCOM_INTFLAG & SERCOM_I2CM_INTFLAG_MB_Msk) == 0U) && (tick_timer_running(&timeout) != false)) { /* Wait for MB flag: address sent */ }

        // 36.10.8 Status
        if ((SERCOM0_REGS->I2CM.SERCOM_INTFLAG & SERCOM_I2CM_INTFLAG_MB_Msk) == 0U)
        {
            rtt_console("\nTimeout waiting for address ACK. Will retry.");
            result = -1;
        }
        else if ((SERCOM0_REGS->I2CM.SERCOM_STATUS & SERCOM_I2CM_STATUS_RXNACK_Msk) != 0U)
        {
            (void)internal_issue_stop();
            rtt_console("\nSlave did not ACK address!");
            result = -1;
        }
        else { /* Address ACKed, continue */ }
    }

    // First enable the I2C-to-PWM LP5012RUKR chip. 8.6.1 DEVICE_CONFIG0 bit 6 to 1 = LP50xx enabled.
    if (result == 0)
    {
        if (internal_write_byte(0x00U) != 0) { (void)internal_issue_stop(); rtt_console("\nI2C command failed. ID:9");  result = -1; }
    }

    if (result == 0)
    {
        if (internal_write_byte(0x40U) != 0) { (void)internal_issue_stop(); rtt_console("\nI2C command failed. ID:10"); result = -1; }
    }

    if (result == 0)
    {
        // 36.10.7 Interrupt Flag Status and Clear
        tick_timer_start(&timeout, I2C_TIMEOUT_MB_FLAG_MS);
        while (((SERCOM0_REGS->I2CM.SERCOM_INTFLAG & SERCOM_I2CM_INTFLAG_MB_Msk) == 0U) && (tick_timer_running(&timeout) != false)) { /* Wait for MB flag: last byte sent */ }
        // 36.10.2 Control B / 36.10.9 Synchronization Busy
        (void)internal_issue_stop();
    }

    if (result == 0)
    {
        // 36.10.8 Status
        tick_timer_start(&timeout, I2C_TIMEOUT_BUS_IDLE_MS);
        while (((SERCOM0_REGS->I2CM.SERCOM_STATUS & SERCOM_I2CM_STATUS_BUSSTATE_Msk) != SERCOM_I2CM_STATUS_BUSSTATE_IDLE) && (tick_timer_running(&timeout) != false)) { /* Wait for bus to be IDLE */ }

        if ((SERCOM0_REGS->I2CM.SERCOM_STATUS & SERCOM_I2CM_STATUS_BUSSTATE_Msk) != SERCOM_I2CM_STATUS_BUSSTATE_IDLE)
        {
            rtt_console("\nI2C bus did not become IDLE. Will retry.");
            result = -1;
        }
    }

    if (result == 0)
    {
        // 36.10.10 Address
        SERCOM0_REGS->I2CM.SERCOM_ADDR = SERCOM_I2CM_ADDR_ADDR((uint32_t)((uint32_t)(SLAVE_ADDRESS << 1U) | 0U)); /* Issue START + slave address + write bit */

        // 36.10.7 Interrupt Flag Status and Clear
        tick_timer_start(&timeout, I2C_TIMEOUT_MB_FLAG_MS);
        while (((SERCOM0_REGS->I2CM.SERCOM_INTFLAG & SERCOM_I2CM_INTFLAG_MB_Msk) == 0U) && (tick_timer_running(&timeout) != false)) { /* Wait for MB flag: address sent */ }

        // 36.10.8 Status
        if ((SERCOM0_REGS->I2CM.SERCOM_INTFLAG & SERCOM_I2CM_INTFLAG_MB_Msk) == 0U)
        {
            rtt_console("\nTimeout waiting for address ACK. Will retry.");
            result = -1;
        }
        else if ((SERCOM0_REGS->I2CM.SERCOM_STATUS & SERCOM_I2CM_STATUS_RXNACK_Msk) != 0U)
        {
            (void)internal_issue_stop();
            rtt_console("\nSlave did not ACK address!");
            result = -1;
        }
        else { /* Address ACKed, continue */ }
    }

    // Set the register pointer to the first color register OUT0_COLOR (0x0B).
    if (result == 0)
    {
        if (internal_write_byte(0x0BU) != 0) { (void)internal_issue_stop(); rtt_console("\nI2C command failed. ID:2"); result = -1; }
    }

    // Loop through the color data writing to registers OUT0_COLOR 0x0B, OUT1_COLOR 0x0C, etc.
    for (i = 0U; (i < 12U) && (result == 0); i++)
    {
        if (internal_write_byte(lightData[i]) != 0) { (void)internal_issue_stop(); rtt_console("\nI2C command failed. ID:4"); result = -1; }
    }

    if (result == 0)
    {
        // 36.10.7 Interrupt Flag Status and Clear
        tick_timer_start(&timeout, I2C_TIMEOUT_MB_FLAG_MS);
        while (((SERCOM0_REGS->I2CM.SERCOM_INTFLAG & SERCOM_I2CM_INTFLAG_MB_Msk) == 0U) && (tick_timer_running(&timeout) != false)) { /* Wait for MB flag: last byte sent */ }
        // 36.10.2 Control B / 36.10.9 Synchronization Busy
        (void)internal_issue_stop();

        i2c_lights_update_pending = false; /* Clear flag only on full success */
        rtt_console("\nLights I2C command sent!");
    }
    else
    {
        rtt_console("\nI2C transaction failed. Will retry next cycle.");
    }
}

void i2c_setup(void)
{
	internal_setup_pins();
	internal_setup_conf_host();
}