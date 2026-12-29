
//
// DEPENDENCIES
//

#include <string.h>
#include "framework.h"
#include "hal_spi_flash.h"
#include "flash_api.h"

//
// CONFIGURATION CONSTANTS
//

constexpr uint32_t sector_size = 4096U; /* The smallest part of the flash that can be erased. */
constexpr uint32_t header_size = 16U; /* In front of every firmware in the flash: size, RAM address and 8 letters. */

constexpr uint32_t boot_loader_address = 0x0000U;
constexpr uint32_t marker_address = 0x0034U; /* 4 bytes of the boot loader. Without them, the chip's ROM doesn't start it. */
constexpr uint32_t marker_size = 4U;
constexpr uint32_t firmware_address = 0xB000U; /* Where the boot loader looks for it. */
constexpr uint32_t second_copy_address = 0x100000U; /* LG has another copy of its firmware here, for updates. The first word at 0x9000 says so. */

constexpr uint8_t expected_id[] = {0x0B, 0x40, 0x16}; /* The last byte is the size: 2^0x16 = 4 MB. */

// Write protection of the flash. All of these bits have to be 0.
constexpr uint8_t protected_blocks = 0x7C; /* First status register, BP4 to BP0. */
constexpr uint8_t protected_complement = 0x40; /* Second one, CMP. It swaps the protected blocks and the others. */

// Before the ROM starts a boot loader from the flash, it switches the debug port off.
// The boot loader only switches it on again if bit 0 of this eFuse byte is 1.
constexpr uint16_t debug_port_efuse = 211U;

//
// TYPES
//

// Reasons not to write the flash, one bit each.
typedef enum
{
	problem_other_flash = 1,
	problem_protected = 2,
	problem_debug_port = 4
} problem_t;

typedef enum
{
	result_working = 1,
	result_same,		/* The flash holds this build. */
	result_different,	/* It holds something else. */
	result_refused,		/* There are problems, so nothing was written. */
	result_ignored,		/* The flash ignored the first write, so nothing has changed. */
	result_failed		/* The flash doesn't hold what was written. */
} result_t;

// How this program and build.ps1 talk to each other, through the J-Link. build.ps1 has the same numbers.
typedef struct
{
	uint32_t order;		/* From build.ps1: 1 = write the flash. With anything else, this program only looks. */
	uint32_t result;	/* build.ps1 sets it to 0 before the start. */
	uint32_t problems;
	uint32_t address;	/* The part of the flash it's working on, or the first byte that isn't the right one. */
	uint8_t id[3];
	uint8_t status[2];
	uint8_t efuse;
} report_t;

//
// GLOBAL VARIABLES
//

// At 0x1006F000 thanks to the linker script. The firmware has RTT's control block there, but this program doesn't use RTT.
__attribute__((section(".rtt_control_block"), used))
static volatile report_t report;

// Both files as they go into the flash. build.ps1 puts them into this program.
extern const uint8_t boot_loader[];
extern const uint8_t boot_loader_end[];
extern const uint8_t firmware[];
extern const uint8_t firmware_end[];

static flash_t flash = {};

//
// FORWARD DECLARATIONS
//

static void internal_measure(void);
static uint8_t internal_read_second_status(void);
static result_t internal_compare_all(void);
static result_t internal_write_all(void);
static void internal_erase(uint32_t address, uint32_t size);
static bool internal_write(uint32_t address, const uint8_t* data, uint32_t size);
static bool internal_compare(uint32_t address, const uint8_t* data, uint32_t size);

// In the chip's ROM. Realtek's headers don't have it, but the boot loader reads the same byte with a copy of this function.
// The one of the library, HALEFUSEOneByteReadRAM() in hal_efuse.h, answers 0xFF for this byte without reading it.
_LONG_CALL_ROM_ extern u32 HALEFUSEOneByteReadROM(IN u32 CtrlSetting, IN u16 Addr, OUT u8* Data, IN u8 L25OutVoltage);

//
// FUNCTIONS
//

// This isn't part of the firmware, it's a program of its own. build.ps1 loads it into the RAM instead of the firmware,
// to look at the flash (-CheckFlash) or to write it (-Install). The firmware itself can't write the flash, see wifi_stubs.c.
int main(void)
{
	report.result = result_working;

	internal_measure();
	report.result = (report.order == 1) ? internal_write_all() : internal_compare_all();

	__BKPT(0); /* Stops the CPU, so the J-Link knows that it's done. */
	while(true) { /* Wait */ }
}

static void internal_measure(void)
{
	uint8_t id[sizeof(report.id)] = {};
	flash_read_id(&flash, id, sizeof(id));
	for (uint32_t i = 0; i < sizeof(id); i++) { report.id[i] = id[i]; }

	report.status[0] = flash_get_status(&flash);
	report.status[1] = internal_read_second_status();

	// REG_SYS_EFUSE_CTRL (rtl8195a_sys_on.h)
	uint8_t efuse = 0;
	HALEFUSEOneByteReadROM(HAL_READ32(SYSTEM_CTRL_BASE, REG_SYS_EFUSE_CTRL), debug_port_efuse, &efuse, L25EOUTVOLTAGE);
	report.efuse = efuse;

	uint32_t problems = 0;
	if (memcmp(id, expected_id, sizeof(id)) != 0) { problems |= problem_other_flash; }
	if ((report.status[0] & protected_blocks) || (report.status[1] & protected_complement)) { problems |= problem_protected; }
	if (!(efuse & 1)) { problems |= problem_debug_port; }
	report.problems = problems;
}

// flash_get_status() in flash_api.c only reads the first one. These are its steps, with the command for the second one.
static uint8_t internal_read_second_status(void)
{
	// REG_CPU_PERIPHERAL_CTRL (hal_peri_on.h)
	SPI_FLASH_PIN_FCTRL(ON); /* The pins of the flash. */

	// REG_SPIC_SSIENR, REG_SPIC_CTRLR1, REG_SPIC_DR0 (rtl8195a_spi_flash.h)
	HAL_WRITE32(SPI_FLASH_CTRL_BASE, REG_SPIC_SSIENR, 0); /* Off, or it ignores new settings. */
	HAL_WRITE32(SPI_FLASH_CTRL_BASE, REG_SPIC_CTRLR1, BIT_NDF(1)); /* Bytes to receive. */
	SpicRxCmdRefinedRtl8195A(0x35, flash.SpicInitPara);
	const uint8_t status = HAL_READ8(SPI_FLASH_CTRL_BASE, REG_SPIC_DR0);
	HAL_WRITE32(SPI_FLASH_CTRL_BASE, REG_SPIC_SSIENR, 0);

	SpicDisableRtl8195A(); /* The pins again. */
	return status;
}

static result_t internal_compare_all(void)
{
	if (!internal_compare(boot_loader_address, boot_loader, boot_loader_end - boot_loader)) { return result_different; }
	if (!internal_compare(firmware_address, firmware, firmware_end - firmware)) { return result_different; }
	return result_same;
}

// The same order as in Realtek's rtl_gdb_flash_write_jlink.txt: the firmware, the boot loader and its marker.
// The sectors from 0x5000 to 0xAFFF stay as they are. Realtek's code keeps the calibration of the flash in one of them.
static result_t internal_write_all(void)
{
	if (report.problems) { return result_refused; }

	const uint8_t zeros[header_size] = {};

	// Before anything else, zeros over the old marker. If the module loses its supply from here on, the ROM won't start
	// a half-written flash. It waits with the debug port on instead, so the J-Link can try again.
	if (!internal_write(marker_address, zeros, marker_size)) { return result_ignored; }

	// Zeros over the header of LG's second copy too. The boot loader would start it instead of mine if LG had marked it as the newer one.
	if (!internal_write(second_copy_address, zeros, header_size)) { return result_failed; }

	internal_erase(firmware_address, firmware_end - firmware);
	if (!internal_write(firmware_address, firmware, firmware_end - firmware)) { return result_failed; }

	const uint32_t after_marker = marker_address + marker_size;
	internal_erase(boot_loader_address, boot_loader_end - boot_loader);
	if (!internal_write(boot_loader_address, boot_loader, marker_address)) { return result_failed; }
	if (!internal_write(after_marker, boot_loader + after_marker, boot_loader_end - boot_loader - after_marker)) { return result_failed; }

	// Everything else is in the flash and has been read back, so now it may start.
	if (!internal_write(marker_address, boot_loader + marker_address, marker_size)) { return result_failed; }

	return internal_compare_all();
}

// Erases every sector that the data needs.
static void internal_erase(uint32_t address, uint32_t size)
{
	for (uint32_t end = address + size; address < end; address += sector_size)
	{
		report.address = address;
		flash_erase_sector(&flash, address);
	}
}

// Writes and reads back. Writing can only turn ones into zeros, so the place has to be erased, except for zeros.
static bool internal_write(uint32_t address, const uint8_t* data, uint32_t size)
{
	report.address = address;
	flash_stream_write(&flash, address, size, (uint8_t*)data); /* It doesn't change the data, Realtek only forgot the const. */
	return internal_compare(address, data, size);
}

static bool internal_compare(uint32_t address, const uint8_t* data, uint32_t size)
{
	static uint8_t buffer[sector_size];

	for (uint32_t i = 0; i < size; i++)
	{
		const uint32_t position = i % sizeof(buffer);
		if (position == 0) { flash_stream_read(&flash, address + i, sizeof(buffer), buffer); }

		if (buffer[position] != data[i])
		{
			report.address = address + i;
			return false;
		}
	}

	return true;
}
