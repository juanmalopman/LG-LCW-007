
//
// DEPENDENCIES
//

#include "framework.h"
#include "ac.h"
#include "fan.h"
#include "rtt.h"
#include "tick.h"

//
// CONFIGURATION CONSTANTS
//

// The further the room is from the target, the faster the fan. From these gaps on (in half degrees), it runs at F2, F3, F4 and F5, and below them at F1.
// There's no PID on purpose: the A/C already regulates the temperature with its compressor, and a second controller for the same thing would work against it.
static const int32_t fan_gaps[] = {2, 3, 4, 6};

constexpr uint32_t fan_pause = 120000U; /* In ms, between two changes of the speed. The A/C beeps at each one. */
constexpr uint32_t fan_ignored_pause = 600000U; /* The same after a change that the A/C has ignored. */
constexpr uint32_t fan_settle_time = 2000U; /* In ms. What belongs together, like jet and its target, can come in several messages. */

//
// CONSTANTS
//

// Numbers and values of LG's protocol.
constexpr uint16_t field_power = 0x1F7U;
constexpr uint16_t field_mode = 0x1F9U;
constexpr uint16_t field_fan = 0x1FAU;
constexpr uint16_t field_room = 0x1FDU; /* In half degrees, like the target. */
constexpr uint16_t field_target = 0x1FEU;
constexpr uint16_t field_saving = 0x20DU;
constexpr uint16_t field_jet = 0x323U;

constexpr uint32_t mode_cool = 0U;
constexpr uint32_t mode_heat = 4U;
constexpr uint32_t mode_auto = 6U;

constexpr uint32_t speed_lowest = 2U; /* F1. The others follow it, up to 6 for F5. */

//
// TYPES
//

// What somebody can change with the remote control or a command, as far as it matters here.
typedef struct
{
	uint32_t power;
	uint32_t mode;
	uint32_t fan;
	uint32_t target;
	uint32_t saving;
	uint32_t jet;
} settings_t;

//
// GLOBAL VARIABLES
//

static bool is_automatic = false;
static uint32_t chosen_speed = 0; /* The last one from here. */
static bool is_change_unconfirmed = false; /* The A/C has got that speed, but nobody has checked yet whether it has taken it. */
static tick_timer_t pause_timer = 0; /* Until the next change of the speed. */

static settings_t seen = {}; /* The A/C's settings at the last look, or the ones that it should have after a command from here. */
static bool fan_was_changed = false; /* Not from here, and nobody has reacted to it yet. */
static bool others_were_changed = false; /* The same for all other settings. */
static tick_timer_t settle_timer = 0; /* Starts again with every change and every command. */

//
// FORWARD DECLARATIONS
//

static void internal_look_at(const settings_t* now);
static bool internal_get_settings(settings_t* settings);
static bool internal_has_target(uint32_t mode);
static bool internal_choose_speed(const settings_t* settings, uint32_t* speed);
static uint32_t internal_get_speed(int32_t gap);
static bool internal_is_over(tick_timer_t* timer);

//
// FUNCTIONS
//

// While the fan is automatic, changes its speed whenever the room has got closer to the target or further away from it.
void fan_process(void)
{
	if (!is_automatic) { return; }

	const bool pause_is_over = internal_is_over(&pause_timer);

	settings_t now;
	if (!ac_is_connected() || ac_get_command() == AC_COMMAND_RUNNING || !internal_get_settings(&now))
	{
		tick_timer_start(&settle_timer, fan_settle_time);
		return;
	}

	internal_look_at(&now);
	if (!internal_is_over(&settle_timer)) { return; }

	const bool is_in_charge = now.power != 0 && now.jet == 0 && internal_has_target(now.mode); /* Jet has a speed of its own, and dry and fan only have no target. */
	const bool is_urgent = others_were_changed;

	// ASSUMPTION: The remote control always sends all its settings at once. So if others have changed too, nobody has asked for this speed.
	const bool is_picked_by_hand = fan_was_changed && !others_were_changed;
	fan_was_changed = false;
	others_were_changed = false;

	if (!is_in_charge) { return; }

	if (is_picked_by_hand)
	{
		is_automatic = false;
		rtt_console("\nFan: Somebody has picked a speed, so it isn't automatic any more.");
		return;
	}

	if (is_change_unconfirmed)
	{
		is_change_unconfirmed = false;
		if (now.fan != chosen_speed && !is_urgent)
		{
			tick_timer_start(&pause_timer, fan_ignored_pause);
			rtt_console("\nFan: The A/C has ignored the new speed.");
			return;
		}
	}

	uint32_t speed;
	if ((!pause_is_over && !is_urgent) || !internal_choose_speed(&now, &speed) || speed == now.fan) { return; }

	// The A/C only takes these three together
	const ac_field_t fields[] =
	{
		{ .number = field_mode, .value = (uint16_t)now.mode },
		{ .number = field_fan, .value = (uint16_t)speed },
		{ .number = field_target, .value = (uint16_t)now.target }
	};
	ac_send_command(fields, sizeof(fields) / sizeof(fields[0]));

	chosen_speed = speed;
	is_change_unconfirmed = true;
	tick_timer_start(&pause_timer, fan_pause);

	rtt_console("\nFan: Automatic change to F");
	rtt_console_number(speed - speed_lowest + 1U);
}

bool fan_is_automatic(void)
{
	return is_automatic;
}

// Takes the automatic fan out of a command, because the A/C doesn't know it. While it's on, the speed in the command becomes the right one, so the A/C only beeps once.
// A command with a speed and without the automatic fan switches it off: somebody has picked that speed.
uint8_t fan_prepare_command(ac_field_t* fields, uint8_t count)
{
	settings_t settings; /* The ones that the A/C should have after this command. */
	internal_get_settings(&settings);

	ac_field_t* fan = nullptr;
	bool is_mentioned = false;
	bool is_wanted = false;
	uint8_t left = 0;

	for (uint8_t i = 0; i < count; i++)
	{
		const ac_field_t field = fields[i];

		if (field.number == fan_auto_number)
		{
			is_mentioned = true;
			is_wanted = (field.value != 0);
			continue;
		}

		fields[left] = field;
		if (field.number == field_mode) { settings.mode = field.value; }
		if (field.number == field_fan) { fan = &fields[left]; }
		if (field.number == field_target) { settings.target = field.value; }
		if (field.number == field_jet) { settings.jet = field.value; }
		left++;
	}

	if (!is_mentioned && fan == nullptr) { return left; } /* It doesn't change anything here. */

	is_automatic = is_wanted;
	is_change_unconfirmed = false;
	fan_was_changed = false;
	others_were_changed = false;
	tick_timer_start(&pause_timer, 0);

	if (is_automatic && fan != nullptr)
	{
		uint32_t speed;
		if (internal_choose_speed(&settings, &speed)) { fan->value = (uint16_t)speed; }

		chosen_speed = fan->value;
		is_change_unconfirmed = true;
		tick_timer_start(&pause_timer, fan_pause);

		settings.power = 1; /* Mode, fan and target also switch the A/C on. */
		settings.fan = chosen_speed;
	}
	seen = settings; /* What comes with this command doesn't count as a change later. */

	return left;
}

// Notices what has changed since the last look.
static void internal_look_at(const settings_t* now)
{
	const bool is_fan_different = now->fan != seen.fan;
	const bool are_others_different = now->power != seen.power || now->mode != seen.mode || now->target != seen.target || now->saving != seen.saving || now->jet != seen.jet;

	if (!is_fan_different && !are_others_different) { return; }

	if (is_fan_different) { fan_was_changed = (now->fan != chosen_speed); } /* Our own speed may only arrive now. */
	if (are_others_different) { others_were_changed = true; }

	seen = *now;
	tick_timer_start(&settle_timer, fan_settle_time);
}

// Returns false if the A/C hasn't sent all of them yet.
static bool internal_get_settings(settings_t* settings)
{
	*settings = (settings_t){};

	ac_get_value(field_saving, &settings->saving); /* Without these two, the rest works all the same. */
	ac_get_value(field_jet, &settings->jet);

	return ac_get_value(field_power, &settings->power) && ac_get_value(field_mode, &settings->mode) &&
		ac_get_value(field_fan, &settings->fan) && ac_get_value(field_target, &settings->target);
}

static bool internal_has_target(uint32_t mode)
{
	return mode == mode_cool || mode == mode_heat || mode == mode_auto;
}

// Returns false if there's nothing to go by, because the mode has no target or the A/C hasn't sent the room temperature.
static bool internal_choose_speed(const settings_t* settings, uint32_t* speed)
{
	uint32_t room;
	if (!internal_has_target(settings->mode) || !ac_get_value(field_room, &room)) { return false; }

	// How far the A/C still has to cool or heat. If the room is already past the target, it only needs time, so the gap is negative and the fan slow.
	// In auto, the A/C goes for the target from both sides and doesn't tell from which one.
	int32_t gap = (int32_t)room - (int32_t)settings->target;
	if (settings->mode == mode_heat || (settings->mode == mode_auto && gap < 0)) { gap = -gap; }

	// While the gap closes, the fan slows down half a degree later than it would speed up. Otherwise, it would change all the time at the border between two speeds.
	const uint32_t lowest = internal_get_speed(gap);
	const uint32_t highest = internal_get_speed(gap + 1);
	*speed = (settings->fan < lowest) ? lowest : (settings->fan > highest) ? highest : settings->fan;
	return true;
}

static uint32_t internal_get_speed(int32_t gap)
{
	uint32_t speed = speed_lowest;
	for (uint8_t i = 0; i < sizeof(fan_gaps) / sizeof(fan_gaps[0]); i++) { if (gap >= fan_gaps[i]) { speed++; } }
	return speed;
}

// Starts a timer that's over again, so it stays over. Left alone, it would count as running from 25 days later on.
static bool internal_is_over(tick_timer_t* timer)
{
	if (tick_timer_running(timer)) { return false; }

	tick_timer_start(timer, 0);
	return true;
}
