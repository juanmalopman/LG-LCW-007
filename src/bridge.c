
//
// DEPENDENCIES
//

#include "framework.h"
#include "bridge.h"
#include "ethernet.h"
#include "rtt.h"
#include "tick.h"
#include "uart.h"

//
// CONFIGURATION CONSTANTS
//

constexpr uint32_t bridge_quiet_time = 5U; /* In ms. Once the A/C has been quiet for this long, its message is complete. A byte takes 1 ms. */

//
// GLOBAL VARIABLES
//

static uint8_t message[ethernet_data_size]; /* What the A/C has sent and ethernet.c hasn't taken yet. */
static uint16_t message_length = 0;

//
// FORWARD DECLARATIONS
//

static bool internal_receive_from_ac(void);
static void internal_log(const char* direction, const uint8_t* bytes, uint16_t length);

//
// FUNCTIONS
//

// From the A/C to the client. The other direction starts in ethernet.c, when a packet with data arrives.
void bridge_process(void)
{
	static bool is_for_nobody = false;

	bool is_quiet = internal_receive_from_ac();

	if (!ethernet_has_client()) { is_for_nobody = true; }

	if (!is_quiet && message_length < sizeof(message)) { return; } /* There may be more to come. */

	if (message_length > 0)
	{
		if (is_for_nobody)
		{
			internal_log("\nA/C -> nobody: ", message, message_length);
			message_length = 0;
		}
		else if (ethernet_send(message, message_length))
		{
			internal_log("\nA/C -> client: ", message, message_length);
			message_length = 0;
		}
		else { /* The client has to acknowledge something first. Until then, new bytes wait in the buffer of uart.c. */ }
	}

	if (is_quiet) { is_for_nobody = false; } /* Only here, so a client that connects in the middle of a message doesn't get half of it. */
}

// Adds the new bytes to the message. Returns true if the A/C is quiet.
static bool internal_receive_from_ac(void)
{
	static tick_timer_t quiet_timer = 0;
	static bool is_quiet = true;

	bool time_is_up = !tick_timer_running(&quiet_timer); /* Before looking for new bytes. The other way round, one that arrives in between would go unnoticed. */

	uint16_t received = uart_read(&message[message_length], sizeof(message) - message_length);
	if (received > 0)
	{
		message_length += received;
		tick_timer_start(&quiet_timer, bridge_quiet_time);
		is_quiet = false;
	}
	else if (time_is_up && message_length < sizeof(message)) { is_quiet = true; } /* A full message leaves no room to look for more. */

	return is_quiet;
}

// Returns how many of the bytes there was room for.
uint16_t bridge_send_to_ac(const uint8_t* bytes, uint16_t length)
{
	uint16_t sent = uart_write(bytes, length);
	if (sent > 0) { internal_log("\nClient -> A/C: ", bytes, sent); }

	return sent;
}

// How many bytes bridge_send_to_ac() has room for.
uint16_t bridge_get_free_space(void)
{
	return uart_get_free_space();
}

static void internal_log(const char* direction, const uint8_t* bytes, uint16_t length)
{
	rtt_console(direction);
	rtt_console_hex(bytes, length);
}
