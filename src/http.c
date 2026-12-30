
//
// DEPENDENCIES
//

#include <string.h>
#include "framework.h"
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-variable" /* Of everything in it, this file only needs the password. */
#include "secrets.h"
#pragma GCC diagnostic pop
#include "ac.h"
#include "ethernet.h"
#include "http.h"
#include "led.h"
#include "regulator.h"
#include "rtt.h"

//
// CONFIGURATION CONSTANTS
//

constexpr uint16_t http_line_size = 256U; /* The first line of a request, with a zero at the end. A command with 16 values and a password of 70 characters fit. */
constexpr uint16_t http_head_size = 160U; /* Room in an answer for everything before its text. */
constexpr uint16_t http_value_size = 16U; /* The same for each value, like ",3FF:4294967295" with a zero at the end. */

//
// TYPES
//

typedef enum
{
	REQUEST_NONE, /* It has got its answer, or the client is gone. */
	REQUEST_ARRIVING,
	REQUEST_WAITING, /* It's a command, and the A/C is still busy with another one. */
	REQUEST_RUNNING /* The A/C has its command. */
} request_state_t;

// A request looks like this: "GET /?PASSWORD1F7:1,1F9:0 HTTP/1.1", more lines that nobody needs here, and an empty one.
typedef struct
{
	request_state_t state;
	char line[http_line_size]; /* Its first line. */
	uint16_t line_length; /* http_line_size if it doesn't fit. */
	bool line_is_complete;
	uint32_t last_bytes; /* The last four, to recognise the empty line. */
	ac_field_t fields[ac_max_fields]; /* Its command. */
	uint8_t field_count;
} request_t;

// Text that's being put together, always with a zero at the end.
typedef struct
{
	char text[ethernet_data_size];
	uint16_t length;
} text_t;

//
// GLOBAL VARIABLES
//

static request_t requests[ethernet_clients] = {}; /* One for each client. */

static text_t answer = {};
static text_t state = {};

//
// FORWARD DECLARATIONS
//

static void internal_process_request(uint8_t number);
static bool internal_parse_command(request_t* request, const char* text);
static const char* internal_skip(const char* text, const char* start);
static void internal_answer_state(uint8_t number);
static void internal_add_value(uint16_t number, uint32_t value);
static void internal_answer(uint8_t number, const char* status, const char* text);
static void internal_add(text_t* target, const char* text);
static void internal_add_number(text_t* target, uint32_t number);

//
// FUNCTIONS
//

void http_open(uint8_t number)
{
	requests[number] = (request_t){ .state = REQUEST_ARRIVING };
}

void http_receive(uint8_t number, const uint8_t* bytes, uint16_t length, bool is_end)
{
	request_t* request = &requests[number];

	for (uint16_t i = 0; i < length && request->state == REQUEST_ARRIVING; i++)
	{
		const char character = (char)bytes[i];

		if (character == '\r' || character == '\n') { request->line_is_complete = true; }
		else if (request->line_is_complete) { /* Nobody needs the other lines. */ }
		else if (request->line_length < sizeof(request->line) - 1U) { request->line[request->line_length++] = character; }
		else { request->line_length = sizeof(request->line); }

		request->last_bytes = (request->last_bytes << 8) | bytes[i];
		if (request->last_bytes == 0x0D0A0D0AU || (request->last_bytes & 0xFFFFU) == 0x0A0AU) { internal_process_request(number); }
	}

	if (is_end && request->state == REQUEST_ARRIVING)
	{
		ethernet_answer(number, nullptr, 0); /* It hangs up before the end of its request. */
		request->state = REQUEST_NONE;
	}
}

// Passes the commands on to the A/C, one after the other, and answers them.
void http_process(void)
{
	static uint8_t next = 0; /* Who's first this time, so that nobody has to wait forever. */

	const ac_command_t command = ac_get_command();
	if (command == AC_COMMAND_RUNNING) { return; }

	// The answer comes first, because the next command changes the values. If the client has given up, ethernet.c ignores it.
	for (uint8_t i = 0; i < ethernet_clients; i++)
	{
		if (requests[i].state != REQUEST_RUNNING) { continue; }

		if (command == AC_COMMAND_DONE) { internal_answer_state(i); }
		else { internal_answer(i, "504 Gateway Timeout", "No answer from the A/C"); }
	}

	for (uint8_t i = 0; i < ethernet_clients; i++)
	{
		const uint8_t number = (uint8_t)((next + i) % ethernet_clients);
		request_t* request = &requests[number];

		if (request->state != REQUEST_WAITING) { continue; }

		if (!ethernet_is_waiting(number)) { request->state = REQUEST_NONE; } /* The client has given up, so its command doesn't count any more. */
		else if (!ac_is_connected()) { internal_answer(number, "504 Gateway Timeout", "No connection to the A/C"); }
		else
		{
			request->field_count = regulator_prepare_command(request->fields, request->field_count);
			if (request->field_count == 0) /* It was only about the module, so the A/C has nothing to do. */
			{
				internal_answer_state(number);
				continue;
			}

			ac_send_command(request->fields, request->field_count);
			request->state = REQUEST_RUNNING;
			next = (uint8_t)(number + 1U);
			return;
		}
	}
}

// The first line of a request is complete, and the rest of it as well.
static void internal_process_request(uint8_t number)
{
	request_t* request = &requests[number];

	if (request->line_length >= sizeof(request->line))
	{
		internal_answer(number, "400 Bad Request", "The request is too long");
		return;
	}
	request->line[request->line_length] = '\0';

	const char* text = internal_skip(request->line, "GET /?");
	char* end = strchr(request->line, ' ');
	end = (end != nullptr) ? strchr(end + 1, ' ') : nullptr;
	if (end != nullptr) { *end = '\0'; } /* Without " HTTP/1.1". */

	if (text == nullptr)
	{
		internal_answer(number, "400 Bad Request", "Only GET /? works here");
		return;
	}

	text = internal_skip(text, password);
	if (text == nullptr)
	{
		rtt_console("\nHTTP: Wrong password.");
		internal_answer(number, "403 Forbidden", "Wrong password");
		return;
	}

	rtt_console("\nHTTP: ");
	rtt_console(text); /* Without the password. */

	if (strcmp(text, "Z") == 0) /* Only asks for the state. */
	{
		if (ac_is_connected()) { internal_answer_state(number); }
		else { internal_answer(number, "504 Gateway Timeout", "No connection to the A/C"); }
	}
	else if (internal_parse_command(request, text))
	{
		request->state = REQUEST_WAITING;
		led_flash(); /* For each command. Asking for the state doesn't count, and what regulator.c changes by itself doesn't either. */
	}
	else { internal_answer(number, "400 Bad Request", "Wrong command"); }
}

// A command looks like "1F7:1,1F9:0": number of the value in hexadecimal, always 3 digits, and the value in decimal.
static bool internal_parse_command(request_t* request, const char* text)
{
	request->field_count = 0;

	while (request->field_count < ac_max_fields)
	{
		uint16_t number = 0;
		for (uint8_t i = 0; i < 3; i++)
		{
			const char digit = text[i];
			if (digit >= '0' && digit <= '9') { number = (uint16_t)(number * 16U + (uint16_t)(digit - '0')); }
			else if (digit >= 'A' && digit <= 'F') { number = (uint16_t)(number * 16U + (uint16_t)(digit - 'A') + 10U); }
			else if (digit >= 'a' && digit <= 'f') { number = (uint16_t)(number * 16U + (uint16_t)(digit - 'a') + 10U); }
			else { return false; }
		}
		const bool is_switch = (number == regulator_fan_number || number == regulator_exact_number); /* The module's own ones. */
		if ((number >= ac_fields && !is_switch) || text[3] != ':') { return false; }
		text += 4;

		uint32_t value = 0;
		uint8_t digits = 0;
		while (*text >= '0' && *text <= '9')
		{
			value = value * 10U + (uint32_t)(*text - '0');
			text++;
			digits++;
			if (digits > 5 || value > UINT16_MAX) { return false; }
		}
		if (digits == 0 || (is_switch && value > 1)) { return false; }

		request->fields[request->field_count++] = (ac_field_t){ .number = number, .value = (uint16_t)value };

		if (*text == '\0') { return true; }
		if (*text != ',') { return false; }
		text++;
	}

	return false; /* Too many values. */
}

// Returns what comes after start, or nullptr if the text doesn't begin with it.
static const char* internal_skip(const char* text, const char* start)
{
	const size_t length = strlen(start);
	return (strncmp(text, start, length) == 0) ? text + length : nullptr;
}

// All values that the A/C has sent so far and the module's own ones, in the same form as a command.
static void internal_answer_state(uint8_t number)
{
	state.length = 0;
	state.text[0] = '\0';

	for (uint16_t field = 0; field < ac_fields; field++)
	{
		uint32_t value;
		if (!regulator_get_value(field, &value)) { continue; }

		if (state.length + http_head_size + (1U + regulator_own_fields) * http_value_size > sizeof(answer.text)) /* This one, and the module's own ones at the end. */
		{
			rtt_console("\nHTTP: There's no room for all of the A/C's values.");
			break;
		}

		internal_add_value(field, value);
	}

	for (uint16_t field = ac_fields; field < ac_fields + regulator_own_fields; field++)
	{
		uint32_t value;
		if (regulator_get_value(field, &value)) { internal_add_value(field, value); }
	}

	internal_answer(number, "200 OK", state.text);
}

// Adds a value to the state.
static void internal_add_value(uint16_t number, uint32_t value)
{
	if (state.length > 0) { internal_add(&state, ","); }

	const char digits[] = { "0123456789ABCDEF"[number >> 8], "0123456789ABCDEF"[(number >> 4) & 0x0FU], "0123456789ABCDEF"[number & 0x0FU], ':', '\0' };
	internal_add(&state, digits);
	internal_add_number(&state, value);
}

// The headers are the same as in the lights controller, plus the length and the type of the text.
static void internal_answer(uint8_t number, const char* status, const char* text)
{
	answer.length = 0;
	internal_add(&answer, "HTTP/1.1 ");
	internal_add(&answer, status);
	internal_add(&answer, "\r\nAccess-Control-Allow-Origin: *\r\nConnection: close\r\nContent-Type: text/plain\r\nContent-Length: ");
	internal_add_number(&answer, strlen(text));
	internal_add(&answer, "\r\n\r\n");
	internal_add(&answer, text);

	ethernet_answer(number, (const uint8_t*)answer.text, answer.length);
	requests[number].state = REQUEST_NONE;
}

static void internal_add(text_t* target, const char* text)
{
	const size_t length = strlen(text);
	if (target->length + length >= sizeof(target->text))
	{
		rtt_console("\nHTTP: The answer is too long.");
		return;
	}

	memcpy(&target->text[target->length], text, length + 1U); /* With the zero at the end. */
	target->length += (uint16_t)length;
}

static void internal_add_number(text_t* target, uint32_t number)
{
	char digits[11]; /* 4294967295 and a zero. */
	uint8_t i = sizeof(digits) - 1U;
	digits[i] = '\0';

	do
	{
		digits[--i] = (char)('0' + number % 10U);
		number /= 10U;
	} while (number > 0);

	internal_add(target, &digits[i]);
}
