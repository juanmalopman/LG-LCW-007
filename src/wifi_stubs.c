
//
// DEPENDENCIES
//

#include "framework.h"
#include "FreeRTOS.h"
#include "task.h"
#include "rtt.h"

//
// FORWARD DECLARATIONS
//

static int internal_unexpected_call(const char* name);
static void internal_blocked_write(const char* name, uint32_t address);

//
// FUNCTIONS THE LIBRARY DOES CALL
//

// Time in ms, for its power saving code.
uint32_t osKernelSysTick(void) { return xTaskGetTickCount(); }

// It asks while joining. 0 means that there's no EAP login going on.
int get_eap_phase(void) { return 0; }

//
// EMPTY FUNCTIONS
//

// Realtek's Wi-Fi library can do more than I use, and it doesn't link without the functions for it.
// They should never be called. If one is, the log says so.
static int internal_unexpected_call(const char* name)
{
	rtt_console("\nWi-Fi: The library called an empty function: ");
	rtt_console(name);
	return 0; /* No pointer, no number, no success. */
}

// Networks with a user and a certificate (EAP)
int eap_autoreconnect_hdl(void) { return internal_unexpected_call(__func__); }
int get_eap_method(void) { return internal_unexpected_call(__func__); }

// Listening to what others send (promiscuous mode)
int promisc_deinit(void) { return internal_unexpected_call(__func__); }
int promisc_recv_func(void) { return internal_unexpected_call(__func__); }

// WPA3
int crypto_ec_point_from_bin(void) { return internal_unexpected_call(__func__); }
int crypto_ec_point_to_bin(void) { return internal_unexpected_call(__func__); }
int dh_groups_get(void) { return internal_unexpected_call(__func__); }
int rtw_platform_set_calloc_free(void) { return internal_unexpected_call(__func__); }

int rtw_crypto_bignum_add_bignum(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_bignum_add_int(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_bignum_add_mod(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_bignum_assign(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_bignum_bitlen(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_bignum_cmp_bignum(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_bignum_cmp_int(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_bignum_copy(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_bignum_div_bignum(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_bignum_exp_mod(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_bignum_free(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_bignum_get_bit(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_bignum_init(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_bignum_init_int(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_bignum_init_set(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_bignum_inverse(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_bignum_mod_bignum(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_bignum_mul_mod(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_bignum_read_binary(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_bignum_shift_r(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_bignum_size(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_bignum_sub_bignum(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_bignum_sub_int(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_bignum_write_binary(void) { return internal_unexpected_call(__func__); }

int rtw_crypto_ecc_free(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_ecc_get_param_a(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_ecc_get_param_b(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_ecc_get_param_order(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_ecc_get_param_prime(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_ecc_init(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_ecc_point_add_point(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_ecc_point_cmp(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_ecc_point_free(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_ecc_point_init(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_ecc_point_is_at_infinity(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_ecc_point_is_on_curve(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_ecc_point_mul_bignum(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_ecc_point_read_bignum(void) { return internal_unexpected_call(__func__); }
int rtw_crypto_ecc_point_write_bignum(void) { return internal_unexpected_call(__func__); }

//
// FLASH AND EFUSES
//

// The library only writes them after a private command, and I never send one.
// As a safety net, build.ps1 has the linker (-wrap) replace the functions that write with these, which only log.
static void internal_blocked_write(const char* name, uint32_t address)
{
	const uint8_t bytes[] = {(uint8_t)(address >> 24), (uint8_t)(address >> 16), (uint8_t)(address >> 8), (uint8_t)address};

	rtt_console("\nBlocked a call to ");
	rtt_console(name);
	rtt_console(", address ");
	rtt_console_hex(bytes, sizeof(bytes));
}

// flash_api.c
void __wrap_flash_erase_sector(void* flash, uint32_t address)
{
	(void)flash;
	internal_blocked_write("flash_erase_sector", address);
}

// flash_api.c. The real one returns 1 for success.
int __wrap_flash_stream_write(void* flash, uint32_t address, uint32_t length, uint8_t* data)
{
	(void)flash; (void)length; (void)data;
	internal_blocked_write("flash_stream_write", address);
	return 0;
}

// hal_efuse.h. The real one returns 1 for success.
uint32_t __wrap_HALEFUSEOneByteWriteRAM(uint32_t setting, uint16_t address, uint8_t data, uint8_t voltage)
{
	(void)setting; (void)data; (void)voltage;
	internal_blocked_write("HALEFUSEOneByteWriteRAM", address);
	return 0;
}
