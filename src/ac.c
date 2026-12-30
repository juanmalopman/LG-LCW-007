
//
// DEPENDENCIES
//

#include <string.h>
#include "framework.h"
#include "ac.h"
#include "rtt.h"
#include "tick.h"
#include "uart.h"

//
// CONFIGURATION CONSTANTS
//

// All in ms. They follow what LG's own module does on this link.
constexpr uint32_t ac_quiet_time = 10U; /* If the A/C stops in the middle of a message for this long, the rest isn't coming. A byte takes 1 ms. */
constexpr uint32_t ac_pause = 26U; /* Between two of our messages there have to be 25. One more, because the first tick may be almost over. */
constexpr uint32_t ac_answer_time = 220U; /* The A/C acknowledges a message within 200 ms, mostly within 5. After that, it gets it again. */
constexpr uint32_t ac_report_time = 1000U; /* After a command, the A/C sends what has changed. Mostly within 250 ms, later if it's busy, and never if it ignores the command. */
constexpr uint32_t ac_values_time = 1000U; /* The answer to the question for all values takes longer than the acknowledgement of anything else, and it comes instead of one. */
constexpr uint32_t ac_silence_time = 60000U; /* The A/C never stays quiet for longer than 34 s, even when it's off. */
constexpr uint32_t ac_search_time = 5000U; /* Until the next attempt to reach the A/C. */

constexpr uint8_t ac_tries = 5U; /* How often a message goes out until the A/C counts as gone. */
constexpr uint8_t ac_all_values_length = 64U; /* With all its values, the A/C's message has over 100 bytes of data. With only the ones that have changed, it's much shorter. */

//
// CONSTANTS
//

// Parts of a message, in this order. After the length come the data and a checksum of 2 bytes over everything before it.
static const uint8_t message_start[] = {0x04, 0x00, 0x00, 0x00};
constexpr uint8_t offset_sender = 4U;
constexpr uint8_t offset_group = 5U;
constexpr uint8_t offset_type = 6U;
constexpr uint8_t offset_sequence = 7U; /* An acknowledgement carries the number of the message that it belongs to. */
constexpr uint8_t offset_length = 8U; /* Length of the data. */
constexpr uint8_t offset_data = 9U;
constexpr uint16_t message_overhead = offset_data + 2U;
constexpr uint16_t message_size = message_overhead + 255U; /* Longest possible message. */

constexpr uint8_t sender_module = 0x65U;
constexpr uint8_t sender_ac = 0x87U;

constexpr uint8_t group_link = 0x01U; /* About the connection between both. */
constexpr uint8_t group_data = 0x02U; /* About the A/C itself. */

constexpr uint8_t type_command = 0x01U;
constexpr uint8_t type_question = 0x02U;
constexpr uint8_t type_values = 0x04U;
constexpr uint8_t type_acknowledgement = 0x10U;

constexpr uint16_t field_raw = 0x399U; /* Its value is how many bytes follow it that aren't fields. */

// What LG's module sends at the start, with its sequence numbers.
static const ac_field_t hello[] = {{0x2A9U, 3U}}; /* Group link, type 01, sequence number 01. */
static const ac_field_t ask_for_all_values[] = {{0x1F5U, 2U}}; /* Group data, type question, sequence number 02. */

//
// TYPES
//

typedef enum
{
	LINK_SEARCHING, /* The A/C hasn't answered our hello yet. */
	LINK_ASKING, /* It has, and it's sending all its values. */
	LINK_WORKING
} link_state_t;

// A message of ours that the A/C has to acknowledge. There's only one at a time.
typedef struct
{
	uint8_t bytes[message_size];
	uint16_t length; /* 0 when there's none. */
	uint32_t wait_ms; /* How long the A/C has for its answer. */
	uint8_t tries; /* How often it can still go out. */
	bool is_sent; /* At least once. */
	tick_timer_t timer; /* When it runs out, it goes out (again). */
} outgoing_t;

typedef struct
{
	uint8_t group;
	uint8_t sequence;
} acknowledgement_t;

//
// GLOBAL VARIABLES
//

static link_state_t link_state = LINK_SEARCHING;
static tick_timer_t link_timer = 0; /* While searching: time for the next hello. While asking: time for the values. */
static tick_timer_t silence_timer = 0; /* Starts again with every message of the A/C. */

static uint8_t received[message_size]; /* What has come from the A/C and isn't a complete message yet. */
static uint16_t received_length = 0;

static outgoing_t outgoing = {};
static acknowledgement_t acknowledgements[4]; /* The ones that we still owe the A/C. */
static uint8_t acknowledgement_count = 0;
static tick_timer_t pause_timer = 0; /* Between two of our messages. */

static ac_command_t command = AC_COMMAND_NONE;
static ac_field_t command_fields[ac_max_fields];
static uint8_t command_field_count = 0;
static bool command_is_acknowledged = false;
static tick_timer_t report_timer = 0;

static uint32_t values[ac_fields];
static bool is_known[ac_fields];

//
// FORWARD DECLARATIONS
//

static void internal_receive(void);
static void internal_process_message(const uint8_t* message, uint16_t length);
static bool internal_is_command_fulfilled(void);
static bool internal_store_values(const uint8_t* data, uint16_t length);
static void internal_send_acknowledgements(void);
static void internal_send_outgoing(void);
static void internal_check_link(void);
static void internal_search(const char* reason);
static void internal_start_message(uint8_t group, uint8_t type, uint8_t sequence, const ac_field_t* fields, uint8_t count, uint32_t wait_ms);
static uint16_t internal_build_message(uint8_t* message, uint8_t group, uint8_t type, uint8_t sequence, const uint8_t* data, uint8_t length);
static void internal_send(const uint8_t* message, uint16_t length);
static uint32_t internal_get_duration(uint16_t length);
static uint16_t internal_calculate_checksum(const uint8_t* bytes, uint16_t length);
static void internal_log(const char* direction, const uint8_t* bytes, uint16_t length);

//
// FUNCTIONS
//

// Talks with the A/C. The protocol is LG's CN_LINK, over the UART.
void ac_process(void)
{
	internal_receive();
	internal_send_acknowledgements();
	internal_send_outgoing();
	internal_check_link();
}

bool ac_is_connected(void)
{
	return link_state == LINK_WORKING;
}

bool ac_get_value(uint16_t number, uint32_t* value)
{
	if (number >= ac_fields || !is_known[number]) { return false; }

	*value = values[number];
	return true;
}

void ac_send_command(const ac_field_t* fields, uint8_t count)
{
	internal_start_message(group_data, type_command, 0, fields, count, ac_answer_time);
	memcpy(command_fields, fields, count * sizeof(fields[0]));
	command_field_count = count;
	command = AC_COMMAND_RUNNING;
	command_is_acknowledged = false;
}

ac_command_t ac_get_command(void)
{
	return command;
}

// Takes the new bytes from uart.c and finds the messages in them.
static void internal_receive(void)
{
	static tick_timer_t quiet_timer = 0;

	const bool time_is_up = !tick_timer_running(&quiet_timer); /* Before looking for new bytes. The other way round, one that arrives in between would go unnoticed. */

	const uint16_t new_bytes = uart_read(&received[received_length], sizeof(received) - received_length);
	if (new_bytes > 0)
	{
		received_length += new_bytes;
		tick_timer_start(&quiet_timer, ac_quiet_time);
	}
	else if (time_is_up && received_length > 0)
	{
		internal_log("\nA/C: Dropping what isn't a message: ", received, received_length);
		received_length = 0;
		return;
	}

	uint16_t start = 0;
	while (received_length - start >= offset_data)
	{
		const uint8_t* message = &received[start];

		if (memcmp(message, message_start, sizeof(message_start)) != 0 || message[offset_sender] != sender_ac)
		{
			start++; /* It doesn't start here. */
			continue;
		}

		const uint16_t length = message_overhead + message[offset_length];
		if (received_length - start < length) { break; } /* The rest is still on its way. */

		const uint16_t checksum = (uint16_t)((message[length - 2U] << 8) | message[length - 1U]);
		if (internal_calculate_checksum(message, length - 2U) == checksum)
		{
			internal_process_message(message, length);
			start += length;
		}
		else
		{
			rtt_console("\nA/C: Wrong checksum.");
			start++; /* The next message may start somewhere in this one. */
		}
	}

	received_length -= start;
	memmove(received, &received[start], received_length);
}

static void internal_process_message(const uint8_t* message, uint16_t length)
{
	internal_log("\nA/C -> module: ", message, length);
	tick_timer_start(&silence_timer, ac_silence_time);

	const uint8_t group = message[offset_group];
	const uint8_t type = message[offset_type];

	if (type == type_acknowledgement)
	{
		// The sequence number doesn't count: the A/C has once sent 00 instead of the right one.
		if (outgoing.length > 0 && outgoing.is_sent && outgoing.bytes[offset_group] == group)
		{
			outgoing.length = 0;

			if (link_state == LINK_SEARCHING)
			{
				link_state = LINK_ASKING;
				internal_start_message(group_data, type_question, 0x02, ask_for_all_values, sizeof(ask_for_all_values) / sizeof(ask_for_all_values[0]), ac_values_time);
			}
			else if (link_state == LINK_ASKING) { tick_timer_start(&link_timer, ac_values_time); }
			else if (command == AC_COMMAND_RUNNING)
			{
				command_is_acknowledged = true;
				tick_timer_start(&report_timer, ac_report_time);
				if (internal_is_command_fulfilled()) { command = AC_COMMAND_DONE; } /* Nothing changes, so nothing comes. */
			}
			else { /* Nothing waits for it. */ }
		}
		return; /* Acknowledgements don't get one themselves. */
	}

	if (acknowledgement_count == sizeof(acknowledgements) / sizeof(acknowledgements[0]))
	{
		memmove(&acknowledgements[0], &acknowledgements[1], sizeof(acknowledgements) - sizeof(acknowledgements[0]));
		acknowledgement_count--; /* The A/C sends its message again. */
	}
	acknowledgements[acknowledgement_count++] = (acknowledgement_t){ .group = group, .sequence = message[offset_sequence] };

	if (group == group_data && type == type_values)
	{
		const bool is_about_command = internal_store_values(&message[offset_data], message[offset_length]);

		if (link_state == LINK_ASKING && message[offset_length] >= ac_all_values_length)
		{
			outgoing.length = 0; /* That's the answer to our question. */
			link_state = LINK_WORKING;
			rtt_console("\nA/C: Connected.");
		}

		// Now and then, something else like the room temperature comes first.
		if (command == AC_COMMAND_RUNNING && command_is_acknowledged && is_about_command) { command = AC_COMMAND_DONE; }
	}
	else { /* Its versions, its capabilities or something about the link. */ }
}

// True if the A/C has all the command's values already.
static bool internal_is_command_fulfilled(void)
{
	for (uint8_t i = 0; i < command_field_count; i++)
	{
		const ac_field_t* field = &command_fields[i];
		if (!is_known[field->number] || values[field->number] != field->value) { return false; }
	}

	return true;
}

// Each value starts with two bytes: 10 bits of number, 2 bits for how many more bytes it has, and the first 4 bits of the value.
// Returns true if one of the last command's values is among them.
static bool internal_store_values(const uint8_t* data, uint16_t length)
{
	bool is_about_command = false;
	uint16_t i = 0;
	while (i + 2U <= length)
	{
		const uint16_t number = (uint16_t)((data[i] << 2) | (data[i + 1U] >> 6));
		const uint8_t more_bytes = (data[i + 1U] >> 4) & 0x03U;
		uint32_t value = data[i + 1U] & 0x0FU;
		i += 2U;

		if (i + more_bytes > length) { break; }
		for (uint8_t j = 0; j < more_bytes; j++) { value = (value << 8) | data[i++]; }

		if (number == field_raw) { i += (value < length) ? (uint16_t)value : length; }
		else
		{
			values[number] = value;
			is_known[number] = true;
			for (uint8_t j = 0; j < command_field_count; j++) { if (command_fields[j].number == number) { is_about_command = true; } }
		}
	}

	return is_about_command;
}

// Without an acknowledgement, the A/C sends its message again after 320 ms.
static void internal_send_acknowledgements(void)
{
	if (acknowledgement_count == 0 || tick_timer_running(&pause_timer) || uart_get_free_space() < message_overhead) { return; }

	uint8_t message[message_overhead];
	internal_build_message(message, acknowledgements[0].group, type_acknowledgement, acknowledgements[0].sequence, nullptr, 0);
	internal_send(message, sizeof(message));

	acknowledgement_count--;
	memmove(&acknowledgements[0], &acknowledgements[1], acknowledgement_count * sizeof(acknowledgements[0]));
}

// The message that the A/C has to acknowledge goes out, again if necessary.
static void internal_send_outgoing(void)
{
	if (outgoing.length == 0 || tick_timer_running(&outgoing.timer) || tick_timer_running(&pause_timer) || uart_get_free_space() < outgoing.length) { return; }

	if (outgoing.tries == 0)
	{
		internal_search("It doesn't answer.");
		return;
	}

	internal_send(outgoing.bytes, outgoing.length);
	outgoing.tries--;
	outgoing.is_sent = true;
	tick_timer_start(&outgoing.timer, internal_get_duration(outgoing.length) + outgoing.wait_ms);
}

static void internal_check_link(void)
{
	switch (link_state)
	{
		case LINK_SEARCHING:
			if (outgoing.length == 0 && !tick_timer_running(&link_timer)) { internal_start_message(group_link, type_command, 0x01, hello, sizeof(hello) / sizeof(hello[0]), ac_answer_time); }
			break;

		case LINK_ASKING:
			if (outgoing.length == 0 && !tick_timer_running(&link_timer)) { internal_search("It doesn't send its values."); }
			break;

		case LINK_WORKING:
			if (!tick_timer_running(&silence_timer)) { internal_search("It has been quiet for too long."); }
			break;
	}

	if (command == AC_COMMAND_RUNNING && command_is_acknowledged && !tick_timer_running(&report_timer)) { command = AC_COMMAND_DONE; } /* The A/C has ignored it. */
}

// Forgets everything about the A/C and starts from the beginning.
static void internal_search(const char* reason)
{
	rtt_console("\nA/C: ");
	rtt_console(reason);
	rtt_console(" Searching for it again.");

	link_state = LINK_SEARCHING;
	tick_timer_start(&link_timer, ac_search_time);
	outgoing.length = 0;
	memset(is_known, 0, sizeof(is_known));

	if (command == AC_COMMAND_RUNNING) { command = AC_COMMAND_FAILED; }
}

// The other way round than internal_store_values().
static void internal_start_message(uint8_t group, uint8_t type, uint8_t sequence, const ac_field_t* fields, uint8_t count, uint32_t wait_ms)
{
	uint8_t data[4U * ac_max_fields];
	uint8_t length = 0;

	for (uint8_t i = 0; i < count; i++)
	{
		const uint8_t more_bytes = (fields[i].value <= 0x0FU) ? 0U : (fields[i].value <= 0xFFU) ? 1U : 2U;

		data[length++] = (uint8_t)(fields[i].number >> 2);
		data[length++] = (uint8_t)(((fields[i].number & 0x03U) << 6) | (more_bytes << 4) | ((more_bytes == 0) ? fields[i].value : 0U));
		if (more_bytes == 2) { data[length++] = (uint8_t)(fields[i].value >> 8); }
		if (more_bytes >= 1) { data[length++] = (uint8_t)(fields[i].value & 0xFFU); }
	}

	outgoing.length = internal_build_message(outgoing.bytes, group, type, sequence, data, length);
	outgoing.wait_ms = wait_ms;
	outgoing.tries = ac_tries;
	outgoing.is_sent = false;
	tick_timer_start(&outgoing.timer, 0);
}

// Returns the length of the whole message.
static uint16_t internal_build_message(uint8_t* message, uint8_t group, uint8_t type, uint8_t sequence, const uint8_t* data, uint8_t length)
{
	memcpy(message, message_start, sizeof(message_start));
	message[offset_sender] = sender_module;
	message[offset_group] = group;
	message[offset_type] = type;
	message[offset_sequence] = sequence;
	message[offset_length] = length;
	if (length > 0) { memcpy(&message[offset_data], data, length); }

	const uint16_t checksum = internal_calculate_checksum(message, offset_data + length);
	message[offset_data + length] = (uint8_t)(checksum >> 8);
	message[offset_data + length + 1U] = (uint8_t)(checksum & 0xFFU);

	return message_overhead + length;
}

static void internal_send(const uint8_t* message, uint16_t length)
{
	uart_write(message, length);
	tick_timer_start(&pause_timer, internal_get_duration(length) + ac_pause);
	internal_log("\nModule -> A/C: ", message, length);
}

// How long the UART needs for this many bytes, in ms and rounded up. Each one has 10 bits, at 9600 baud.
static uint32_t internal_get_duration(uint16_t length)
{
	return length * 10000U / 9600U + 1U;
}

// CRC-16/XMODEM.
static uint16_t internal_calculate_checksum(const uint8_t* bytes, uint16_t length)
{
	uint16_t checksum = 0;

	for (uint16_t i = 0; i < length; i++)
	{
		checksum ^= (uint16_t)(bytes[i] << 8);
		for (uint8_t bit = 0; bit < 8; bit++)
		{
			const bool is_highest_bit_set = (checksum & 0x8000U) != 0;
			checksum = (uint16_t)(checksum << 1);
			if (is_highest_bit_set) { checksum ^= 0x1021U; }
		}
	}

	return checksum;
}

static void internal_log(const char* direction, const uint8_t* bytes, uint16_t length)
{
	rtt_console(direction);
	rtt_console_hex(bytes, length);
}
