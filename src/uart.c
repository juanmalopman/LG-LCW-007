
//
// DEPENDENCIES
//

#include "framework.h"
#include "critical_section.h"
#include "rtt.h"
#include "tick.h"
#include "uart.h"

//
// CONFIGURATION CONSTANTS
//

constexpr uint16_t uart_buffer_size = 2048U; /* One for each direction. At 9600 baud it fills up in 2.1 s. */

// 9600 baud from a clock of 83.33 MHz: 83333333 / (434 * 20) = 9600.6. HalRuartSetBaudRateRtl8195a() in rtl8195a_uart.c falls back to these values.
constexpr uint32_t uart_divisor = 434U;
constexpr uint32_t uart_samples_per_bit = 20U;

constexpr uint32_t uart_interrupt_priority = 6U; /* The same as in Realtek's serial_api.c. More urgent than the Wi-Fi, which has 14. */

//
// TYPES
//

// Circular buffer. One side is the interrupt and the other one the main task.
// Each side only moves its own position, so they don't need critical sections.
typedef struct
{
	volatile uint8_t bytes[uart_buffer_size];
	volatile uint16_t in; /* Where the next byte goes in. */
	volatile uint16_t out; /* Where the next byte comes out. The same as "in" when the buffer is empty. */
} uart_buffer_t;

//
// GLOBAL VARIABLES
//

static uart_buffer_t from_ac = {};
static uart_buffer_t to_ac = {};

// The interrupt takes note of what goes wrong, and uart_check_errors() prints it.
static volatile uint32_t receive_errors = 0;
static volatile uint32_t receive_error_bits = 0; /* Every error bit of the line status register seen so far. */
static volatile uint32_t lost_bytes = 0;

//
// FORWARD DECLARATIONS
//

static void internal_enable_peripheral(void);
static void internal_setup_line(void);
static void internal_enable_interrupt(void);
static void internal_interrupt(void* data);
static uint32_t internal_read_line_status(void);
static void internal_send_bytes(void);
static bool internal_buffer_put(uart_buffer_t* buffer, uint8_t byte);
static bool internal_buffer_take(uart_buffer_t* buffer, uint8_t* byte);

//
// FUNCTIONS
//

// UART0 at 9600 baud, 8N1, without flow control. TX is PA_7 and RX is PA_6.
// The steps are the ones of HalRuartInitRtl8195a_Patch() in rtl8195a_uart.c. LG's firmware does the same with these two pins.
void uart_setup(void)
{
	internal_enable_peripheral();
	internal_setup_line();
	internal_enable_interrupt();

	rtt_console("\nUART: Listening to the A/C.");
}

static void internal_enable_peripheral(void)
{
	// REG_PESOC_PERI_CLK_CTRL0 (rtl8195a_peri_on.h)
	HAL_PERI_ON_WRITE32(REG_PESOC_PERI_CLK_CTRL0, HAL_PERI_ON_READ32(REG_PESOC_PERI_CLK_CTRL0) |
		BIT_SOC_ACTCK_UART0_EN |	/* Clock while the chip is active. */
		BIT_SOC_SLPCK_UART0_EN);	/* Clock while it sleeps. */

	// HalPinCtrlRtl8195A() (hal_pinmux.h), a function in the chip's ROM
	PinCtrl(UART0, S2, ON); /* S2 is the pin group with PA_7 and PA_6. */

	// REG_SOC_PERI_FUNC0_EN (rtl8195a_peri_on.h)
	HAL_PERI_ON_WRITE32(REG_SOC_PERI_FUNC0_EN, HAL_PERI_ON_READ32(REG_SOC_PERI_FUNC0_EN) | BIT_PERI_UART0_EN);

	// REG_SOC_PERI_BD_FUNC0_EN (rtl8195a_peri_on.h)
	HAL_PERI_ON_WRITE32(REG_SOC_PERI_BD_FUNC0_EN, HAL_PERI_ON_READ32(REG_SOC_PERI_BD_FUNC0_EN) | BIT_PERI_UART0_BD_EN);
}

// Every register here is in rtl8195a_uart.h.
static void internal_setup_line(void)
{
	// RUART_INTERRUPT_EN_REG_OFF
	HAL_RUART_WRITE32(0, RUART_INTERRUPT_EN_REG_OFF, 0); /* No interrupts during the setup. */

	// RUART_STS_REG_OFF
	HAL_RUART_WRITE32(0, RUART_STS_REG_OFF, HAL_RUART_READ32(0, RUART_STS_REG_OFF) | RUART_STS_REG_RESET_RCV); /* Stop the receiver. */

	// RUART_FIFO_CTL_REG_OFF
	HAL_RUART_WRITE32(0, RUART_FIFO_CTL_REG_OFF,
		RUART_FIFO_CTL_REG_FIFO_ENABLE |	/* Bits 7:6 stay at 0: interrupt at the first received byte. */
		RUART_FIFO_CTL_REG_CLEAR_RXFIFO |	/* Throw away what has arrived before. */
		RUART_FIFO_CTL_REG_CLEAR_TXFIFO);

	// RUART_STS_REG_OFF
	HAL_RUART_WRITE32(0, RUART_STS_REG_OFF, HAL_RUART_READ32(0, RUART_STS_REG_OFF) & ~RUART_STS_REG_RESET_RCV); /* Start it again. */

	// RUART_LINE_CTL_REG_OFF
	HAL_RUART_WRITE32(0, RUART_LINE_CTL_REG_OFF, RUART_LINE_CTL_REG_DLAB_ENABLE); /* Give access to the divisor. */

	// RUART_DLL_OFF, RUART_DLM_OFF
	HAL_RUART_WRITE32(0, RUART_DLL_OFF, uart_divisor & 0xFF);
	HAL_RUART_WRITE32(0, RUART_DLM_OFF, uart_divisor >> 8);

	// RUART_STS_REG_OFF
	HAL_RUART_WRITE32(0, RUART_STS_REG_OFF, (HAL_RUART_READ32(0, RUART_STS_REG_OFF) & ~(RUART_STS_REG_XFACTOR)) |
		((uart_samples_per_bit - 5) << 4)); /* The register wants the samples minus 5. */

	// RUART_SCRATCH_PAD_REG_OFF
	HAL_RUART_WRITE32(0, RUART_SCRATCH_PAD_REG_OFF, (HAL_RUART_READ32(0, RUART_SCRATCH_PAD_REG_OFF) & ~RUART_SP_REG_XFACTOR_ADJ) | /* No extra samples. */
		RUART_SP_REG_RXBREAK_INT_STATUS); /* Writing 1 clears it. */

	// RUART_LINE_CTL_REG_OFF
	HAL_RUART_WRITE32(0, RUART_LINE_CTL_REG_OFF, BIT_LCR_WLS(RUART_WLS_8BITS)); /* 8 bits, no parity, 1 stop bit. It also closes the access to the divisor. */
}

static void internal_enable_interrupt(void)
{
	// IRQ_HANDLE and UART0_IRQ (hal_irqn.h). Both functions are in the chip's ROM (hal_api.h) and only read the handle, so it can be a local variable
	IRQ_HANDLE handle = { .IrqFun = internal_interrupt, .IrqNum = UART0_IRQ, .Data = 0, .Priority = uart_interrupt_priority };
	InterruptRegister(&handle);
	InterruptEn(&handle);

	// RUART_INTERRUPT_EN_REG_OFF (rtl8195a_uart.h)
	HAL_RUART_WRITE32(0, RUART_INTERRUPT_EN_REG_OFF, RUART_IER_ERBI); /* When a byte arrives. */
}

// Runs when a byte arrives, and when the UART is ready for the next byte to send. It must never call FreeRTOS.
// Like _UartIrqHandle() in the chip's ROM, it asks the UART up to five times if something is pending. Reading that register also ends the interrupt for sending.
static void internal_interrupt(void* data)
{
	(void)data;

	for (int round = 0; round < 5; round++)
	{
		// RUART_INT_ID_REG_OFF (rtl8195a_uart.h)
		if ((HAL_RUART_READ32(0, RUART_INT_ID_REG_OFF) & RUART_IIR_INT_PEND) != 0) { return; } /* The bit is 1 when nothing is pending. */

		while ((internal_read_line_status() & RUART_LINE_STATUS_REG_DR) != 0) /* Data Ready: there's at least one byte. */
		{
			// RUART_REV_BUF_REG_OFF (rtl8195a_uart.h)
			uint8_t byte = (uint8_t)HAL_RUART_READ32(0, RUART_REV_BUF_REG_OFF);
			if (!internal_buffer_put(&from_ac, byte)) { lost_bytes++; }
		}

		internal_send_bytes();
	}
}

// Reading this register clears its error bits, so this is the only function that does it.
static uint32_t internal_read_line_status(void)
{
	// RUART_LINE_STATUS_REG_OFF (rtl8195a_uart.h)
	uint32_t status = HAL_RUART_READ32(0, RUART_LINE_STATUS_REG_OFF);

	uint32_t errors = status & (RUART_LINE_STATUS_ERR_OVERRUN | RUART_LINE_STATUS_ERR_FRAMING | RUART_LINE_STATUS_ERR_BREAK);
	if (errors != 0)
	{
		receive_error_bits |= errors;
		receive_errors++;
	}

	return status;
}

// Gives the UART bytes until it's busy. The interrupt for sending is only on while there are more.
// Only for the interrupt and for critical sections.
static void internal_send_bytes(void)
{
	uint8_t byte = 0;
	while (to_ac.out != to_ac.in)
	{
		// RUART_INTERRUPT_EN_REG_OFF (rtl8195a_uart.h). It comes before the status, so the UART can't get ready unnoticed between the two
		HAL_RUART_WRITE32(0, RUART_INTERRUPT_EN_REG_OFF, RUART_IER_ERBI | RUART_IER_ETBEI); /* When a byte arrives, and when the UART is ready for the next one. */
		if ((internal_read_line_status() & RUART_LINE_STATUS_REG_THRE) == 0) { return; } /* Transmit Holding Register Empty: it isn't. */

		internal_buffer_take(&to_ac, &byte);
		// RUART_TRAN_HOLD_REG_OFF (rtl8195a_uart.h)
		HAL_RUART_WRITE32(0, RUART_TRAN_HOLD_REG_OFF, byte);
	}

	// RUART_INTERRUPT_EN_REG_OFF (rtl8195a_uart.h)
	HAL_RUART_WRITE32(0, RUART_INTERRUPT_EN_REG_OFF, RUART_IER_ERBI); /* Only when a byte arrives. */
}

// Takes what the A/C has sent so far. Returns how many bytes that is, up to size.
uint16_t uart_read(uint8_t* bytes, uint16_t size)
{
	uint16_t length = 0;
	while (length < size && internal_buffer_take(&from_ac, &bytes[length])) { length++; }

	return length;
}

// Leaves bytes for the A/C and returns at once, the interrupt sends them. Returns how many of them there was room for.
uint16_t uart_write(const uint8_t* bytes, uint16_t length)
{
	uint16_t written = 0;
	while (written < length && internal_buffer_put(&to_ac, bytes[written])) { written++; }

	critical_section_enter();
	internal_send_bytes(); /* The interrupt only comes after the UART has sent something, so the first byte goes out from here. */
	critical_section_leave();

	return written;
}

// How many bytes uart_write() has room for.
uint16_t uart_get_free_space(void)
{
	uint16_t used = (to_ac.in + uart_buffer_size - to_ac.out) % uart_buffer_size;
	return (uart_buffer_size - 1 - used);
}

// Prints what has gone wrong since the last time, once a second at most.
void uart_check_errors(void)
{
	static tick_timer_t print_timer = 0;
	static uint32_t receive_errors_printed = 0;
	static uint32_t lost_bytes_printed = 0;
	const uint32_t print_interval = 1000;

	if (tick_timer_running(&print_timer)) { return; }
	tick_timer_start(&print_timer, print_interval);

	if (receive_errors != receive_errors_printed)
	{
		receive_errors_printed = receive_errors;

		rtt_console("\nUART: Receive errors so far: ");
		rtt_console_number(receive_errors_printed);
		if ((receive_error_bits & RUART_LINE_STATUS_ERR_FRAMING) != 0) { rtt_console(" (framing)"); } /* No stop bit where it should be: wrong speed, noise or an inverted line. */
		if ((receive_error_bits & RUART_LINE_STATUS_ERR_BREAK) != 0) { rtt_console(" (break)"); } /* The line was low for longer than a byte: nobody drives it, or it's inverted. */
		if ((receive_error_bits & RUART_LINE_STATUS_ERR_OVERRUN) != 0) { rtt_console(" (overrun)"); } /* A byte got lost, because the interrupt came too late. */
	}

	if (lost_bytes != lost_bytes_printed)
	{
		lost_bytes_printed = lost_bytes;

		rtt_console("\nUART: Bytes from the A/C lost so far, because the buffer was full: ");
		rtt_console_number(lost_bytes_printed);
	}
}

// Returns false if the buffer is full. One place always stays free, or a full buffer would look like an empty one.
static bool internal_buffer_put(uart_buffer_t* buffer, uint8_t byte)
{
	uint16_t next = (buffer->in + 1) % uart_buffer_size;
	if (next == buffer->out) { return false; }

	buffer->bytes[buffer->in] = byte;
	buffer->in = next; /* The last step, because the other side reads the byte as soon as it sees this. */
	return true;
}

// Returns false if the buffer is empty.
static bool internal_buffer_take(uart_buffer_t* buffer, uint8_t* byte)
{
	if (buffer->out == buffer->in) { return false; }

	*byte = buffer->bytes[buffer->out];
	buffer->out = (buffer->out + 1) % uart_buffer_size; /* The last step, because the other side writes there as soon as it sees this. */
	return true;
}
