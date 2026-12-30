
//
// DEPENDENCIES
//

#include "framework.h"
#include "ac.h"
#include "regulator.h"
#include "rtt.h"
#include "tick.h"

//
// CONFIGURATION CONSTANTS
//

// The further the room is from the target, the faster the fan. From these gaps on (in half degrees), it runs at F2, F3, F4 and F5, and below them at F1.
// There's no PID on purpose: the A/C already regulates the temperature with its compressor, and a second controller for the same thing would work against it.
static const int32_t fan_gaps[] = {2, 3, 4, 6};

constexpr uint32_t fan_pause = 120000U; /* In ms, between two changes of the speed. The A/C beeps at each one. */

// The A/C often goes on past the target, above all in heat. The exact target stops it with a target that it has passed for sure (braking), until the room is back.
// Every time that happens, the A/C's normal target also moves a bit further away from the wanted one (the correction), so it stops earlier by itself the next time.
constexpr int32_t exact_tolerance = 2; /* In half degrees, like the next three. The room may be less than this away from the wanted target. */
constexpr int32_t exact_brake = 12; /* How far the A/C's target is from the wanted one while braking. */
constexpr int32_t exact_step = 2; /* How much the correction grows each time. */
constexpr int32_t exact_most = 12; /* Largest correction. */
constexpr uint32_t exact_pause = 120000U; /* In ms. The A/C needs some time to react to a target. */
constexpr uint32_t exact_shrink_pause = 1200000U; /* In ms. If the room doesn't get to the target, the correction shrinks this often, by half a degree. */

constexpr uint32_t ignored_pause = 600000U; /* In ms, after a change that the A/C has ignored. */
constexpr uint32_t settle_time = 2000U; /* In ms. What belongs together, like jet and its target, can come in several messages. */

//
// CONSTANTS
//

// Numbers and values of LG's protocol.
constexpr uint16_t field_working = 0x06CU; /* 1 while the A/C is cooling or heating. */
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

constexpr uint32_t target_lowest = 36U; /* In cool and auto. */
constexpr uint32_t target_lowest_heat = 32U;
constexpr uint32_t target_lowest_saving = 44U; /* In cool with energy saving. */
constexpr uint32_t target_highest = 60U;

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

static bool is_fan_automatic = false;
static tick_timer_t fan_timer = 0; /* Until the next change of the speed. */

static bool is_target_exact = false;
static uint32_t wanted_target = 0; /* What somebody has asked for. With the exact target, the A/C can have another one. */
static int32_t correction = 0; /* See exact_step. Only for the current mode. */
static bool is_braking = false;
static tick_timer_t target_timer = 0; /* Until the next change of the A/C's target. */
static tick_timer_t shrink_timer = 0; /* Until the correction can shrink. */

static settings_t chosen = {}; /* The fan and the target of the last command. Without one, the A/C's own. */
static bool is_change_unconfirmed = false; /* The A/C has got that command, but nobody has checked yet whether it has obeyed. */

static settings_t seen = {}; /* The A/C's settings at the last look, or the ones that it should have after a command. */
static bool fan_was_changed = false; /* Not from here, and nobody has reacted to it yet. */
static bool others_were_changed = false; /* The same for all other settings. */
static tick_timer_t settle_timer = 0; /* Starts again with every change and every command. */

//
// FORWARD DECLARATIONS
//

static void internal_look_at(const settings_t* now);
static bool internal_get_settings(settings_t* settings);
static bool internal_has_target(uint32_t mode);
static bool internal_get_gap(uint32_t mode, int32_t* gap);
static uint32_t internal_choose_speed(const settings_t* settings);
static uint32_t internal_get_speed(int32_t gap);
static void internal_adjust_target(uint32_t mode, bool can_shrink);
static uint32_t internal_get_ac_target(uint32_t mode);
static uint32_t internal_get_lowest_target(const settings_t* settings);
static void internal_start_target_timers(void);
static bool internal_is_over(tick_timer_t* timer);

//
// FUNCTIONS
//

// While the fan is automatic or the target exact, gives the A/C another speed or target whenever the room needs it.
void regulator_process(void)
{
	if (!is_fan_automatic && !is_target_exact) { return; }

	const bool can_change_fan = internal_is_over(&fan_timer);
	const bool can_change_target = internal_is_over(&target_timer);
	const bool can_shrink = internal_is_over(&shrink_timer);

	settings_t now;
	if (!ac_is_connected() || ac_get_command() == AC_COMMAND_RUNNING || !internal_get_settings(&now))
	{
		tick_timer_start(&settle_timer, settle_time);
		return;
	}

	internal_look_at(&now);
	if (!internal_is_over(&settle_timer)) { return; }

	const bool is_in_charge = now.power != 0 && now.jet == 0 && internal_has_target(now.mode); /* Jet has a speed and a target of its own, and dry and fan only have no target. */
	const bool is_urgent = others_were_changed;

	// ASSUMPTION: The remote control always sends all its settings at once. So if others have changed too, nobody has asked for this speed.
	const bool is_picked_by_hand = fan_was_changed && !others_were_changed;
	fan_was_changed = false;
	others_were_changed = false;

	if (!is_in_charge) { return; }

	if (is_picked_by_hand && is_fan_automatic)
	{
		is_fan_automatic = false;
		rtt_console("\nRegulator: Somebody has picked a speed, so it isn't automatic any more.");
		return;
	}

	const bool is_ignored = is_change_unconfirmed && (now.fan != chosen.fan || now.target != chosen.target);
	is_change_unconfirmed = false;
	if (is_ignored && !is_urgent && !is_picked_by_hand)
	{
		tick_timer_start(&fan_timer, ignored_pause);
		tick_timer_start(&target_timer, ignored_pause);
		rtt_console("\nRegulator: The A/C has ignored the last change.");
		return;
	}
	chosen = now;

	if (is_target_exact && is_urgent)
	{
		internal_start_target_timers(); /* The A/C has to react to the new settings first. */
		chosen.target = internal_get_ac_target(now.mode);
	}
	else if (is_target_exact && can_change_target)
	{
		internal_adjust_target(now.mode, can_shrink);
		chosen.target = internal_get_ac_target(now.mode);
	}

	if (is_fan_automatic && (is_urgent || can_change_fan)) { chosen.fan = internal_choose_speed(&now); }

	if (chosen.fan == now.fan && chosen.target == now.target) { return; }

	// The A/C only takes these three together
	const ac_field_t fields[] =
	{
		{ .number = field_mode, .value = (uint16_t)now.mode },
		{ .number = field_fan, .value = (uint16_t)chosen.fan },
		{ .number = field_target, .value = (uint16_t)chosen.target }
	};
	ac_send_command(fields, sizeof(fields) / sizeof(fields[0]));

	is_change_unconfirmed = true;
	if (chosen.fan != now.fan) { tick_timer_start(&fan_timer, fan_pause); }

	rtt_console("\nRegulator: New fan and target for the A/C: ");
	rtt_console_number(chosen.fan);
	rtt_console(", ");
	rtt_console_number(chosen.target);
}

// The A/C's own values are the real ones, with one exception: while the target is exact, it's the wanted one, just like in the commands.
bool regulator_get_value(uint16_t number, uint32_t* value)
{
	switch (number)
	{
		case regulator_fan_number:
			*value = is_fan_automatic ? 1U : 0U;
			return true;

		case regulator_exact_number:
			*value = is_target_exact ? 1U : 0U;
			return true;

		case regulator_ac_target_number:
			return ac_get_value(field_target, value);

		case field_target:
		{
			uint32_t mode;
			const bool is_known = ac_get_value(field_target, value);
			if (is_known && is_target_exact && ac_get_value(field_mode, &mode) && internal_has_target(mode)) { *value = wanted_target; }
			return is_known;
		}

		default:
			return ac_get_value(number, value);
	}
}

// Takes the module's own values out of a command, because the A/C doesn't know them, and puts in the speed and the target that the A/C should get. That way, it only beeps once.
// A command with a speed and without the automatic fan switches it off: somebody has picked that speed.
uint8_t regulator_prepare_command(ac_field_t* fields, uint8_t count)
{
	settings_t before;
	internal_get_settings(&before);
	settings_t settings = before; /* The ones that the A/C should have after this command. */

	ac_field_t* mode = nullptr;
	ac_field_t* fan = nullptr;
	ac_field_t* target = nullptr;
	bool is_automatic = false;
	bool is_automatic_mentioned = false;
	bool is_exact = is_target_exact;
	bool is_exact_mentioned = false;
	uint8_t left = 0;

	for (uint8_t i = 0; i < count; i++)
	{
		const ac_field_t field = fields[i];
		ac_field_t* place = &fields[left];

		switch (field.number)
		{
			case regulator_fan_number:
				is_automatic = (field.value != 0);
				is_automatic_mentioned = true;
				continue;

			case regulator_exact_number:
				is_exact = (field.value != 0);
				is_exact_mentioned = true;
				continue;

			case field_power: settings.power = field.value; break;
			case field_jet: settings.jet = field.value; break;
			case field_mode: mode = place; break;
			case field_fan: fan = place; break;
			case field_target: target = place; break;
			default: break;
		}

		*place = field;
		left++;
	}

	if (!is_automatic_mentioned && !is_exact_mentioned && fan == nullptr) { return left; } /* It doesn't change anything here. */
	if (!is_automatic_mentioned && fan == nullptr) { is_automatic = is_fan_automatic; }

	// Without the exact target, the A/C gets the wanted one back. While it's off, that would switch it on
	if (is_target_exact && !is_exact && fan == nullptr && settings.power != 0 && before.target != wanted_target && left + 3U <= ac_max_fields)
	{
		mode = &fields[left++];
		fan = &fields[left++];
		target = &fields[left++];
		*mode = (ac_field_t){ .number = field_mode, .value = (uint16_t)before.mode };
		*fan = (ac_field_t){ .number = field_fan, .value = (uint16_t)before.fan };
		*target = (ac_field_t){ .number = field_target, .value = (uint16_t)wanted_target };
	}

	const bool is_complete = (mode != nullptr && fan != nullptr && target != nullptr); /* Otherwise, the A/C ignores them. */
	if (is_complete)
	{
		if (target->value > target_highest) { return left; } /* It ignores the whole command. */

		settings.power = 1; /* These three also switch it on. */
		settings.mode = mode->value;
		settings.fan = fan->value;
		settings.target = target->value;
		if (internal_has_target(settings.mode) && settings.target < internal_get_lowest_target(&settings)) { settings.target = internal_get_lowest_target(&settings); }
	}

	if (!is_target_exact || settings.mode != before.mode) { correction = 0; }
	if (is_complete || !is_target_exact)
	{
		if (!is_target_exact || settings.mode != before.mode || settings.target != wanted_target) { is_braking = false; } /* A new speed alone doesn't end it. */
		wanted_target = settings.target;
	}

	is_fan_automatic = is_automatic;
	is_target_exact = is_exact;

	if (is_complete)
	{
		if (is_fan_automatic) { settings.fan = internal_choose_speed(&settings); }
		if (is_target_exact) { settings.target = internal_get_ac_target(settings.mode); }
		fan->value = (uint16_t)settings.fan;
		target->value = (uint16_t)settings.target;
	}

	chosen = settings;
	is_change_unconfirmed = is_complete;
	tick_timer_start(&fan_timer, is_complete ? fan_pause : 0);
	internal_start_target_timers();

	seen = settings; /* What comes with this command doesn't count as a change later. */
	seen.target = before.target; /* The new one is in chosen. If the A/C ignores it, the old one doesn't count as a change either. */
	fan_was_changed = false;
	others_were_changed = false;

	return left;
}

// Notices what has changed since the last look.
static void internal_look_at(const settings_t* now)
{
	const bool is_fan_different = now->fan != seen.fan;
	const bool is_target_different = now->target != seen.target;
	const bool are_others_different = now->power != seen.power || now->mode != seen.mode || now->saving != seen.saving || now->jet != seen.jet;

	if (!is_fan_different && !is_target_different && !are_others_different) { return; }

	if (is_fan_different) { fan_was_changed = (now->fan != chosen.fan); } /* Our own speed may only arrive now, and our own target too. */

	const bool is_target_picked = is_target_different && now->target != chosen.target;
	if (is_target_picked) { chosen.target = now->target; }

	// With a new speed, the remote control also sends the target that it shows. If that's the wanted one, nobody has changed it
	if (are_others_different || (is_target_picked && now->target != wanted_target))
	{
		others_were_changed = true;
		is_braking = false;
	}

	if (now->mode != seen.mode) { correction = 0; }
	if (is_target_picked || now->mode != seen.mode) { wanted_target = now->target; }

	seen = *now;
	tick_timer_start(&settle_timer, settle_time);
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

// How far the A/C still has to cool or heat until the wanted target. If the room is already past it, the gap is negative.
// Returns false if there's nothing to go by, because the mode has no target or the A/C hasn't sent the room temperature.
static bool internal_get_gap(uint32_t mode, int32_t* gap)
{
	uint32_t room;
	if (!internal_has_target(mode) || !ac_get_value(field_room, &room)) { return false; }

	// In auto, the A/C goes for the target from both sides and doesn't tell from which one
	*gap = (int32_t)room - (int32_t)wanted_target;
	if (mode == mode_heat || (mode == mode_auto && *gap < 0)) { *gap = -*gap; }
	return true;
}

// Without a gap to go by, the speed stays.
static uint32_t internal_choose_speed(const settings_t* settings)
{
	int32_t gap;
	if (!internal_get_gap(settings->mode, &gap)) { return settings->fan; }

	// While the gap closes, the fan slows down half a degree later than it would speed up. Otherwise, it would change all the time at the border between two speeds.
	const uint32_t lowest = internal_get_speed(gap);
	const uint32_t highest = internal_get_speed(gap + 1);
	return (settings->fan < lowest) ? lowest : (settings->fan > highest) ? highest : settings->fan;
}

static uint32_t internal_get_speed(int32_t gap)
{
	uint32_t speed = speed_lowest;
	for (uint8_t i = 0; i < sizeof(fan_gaps) / sizeof(fan_gaps[0]); i++) { if (gap >= fan_gaps[i]) { speed++; } }
	return speed;
}

// Starts and stops braking, and learns the correction from it. In auto, nobody knows whether the A/C has gone too far or is on its way back, so its gap is never negative.
static void internal_adjust_target(uint32_t mode, bool can_shrink)
{
	int32_t gap;
	if (!internal_get_gap(mode, &gap)) { return; }

	uint32_t is_working = 1;
	ac_get_value(field_working, &is_working);

	if (is_braking)
	{
		if (gap <= -exact_tolerance) { return; }
		is_braking = false;
	}
	else if (gap <= -exact_tolerance && is_working != 0) /* Once it has stopped by itself, the room only needs time. */
	{
		is_braking = true;
		correction += exact_step;
		if (correction > exact_most) { correction = exact_most; }
	}
	else if (gap >= exact_tolerance && correction > 0 && can_shrink) { correction--; }
	else { return; }

	internal_start_target_timers();
}

// The target for the A/C, so that the room ends up at the wanted one.
static uint32_t internal_get_ac_target(uint32_t mode)
{
	const uint32_t distance = (uint32_t)(is_braking ? exact_brake : correction);

	if (mode == mode_heat) { return (wanted_target < target_lowest_heat + distance) ? target_lowest_heat : wanted_target - distance; }
	if (mode == mode_cool) { return (wanted_target + distance > target_highest) ? target_highest : wanted_target + distance; }
	return wanted_target;
}

// The A/C makes this one of a lower target.
static uint32_t internal_get_lowest_target(const settings_t* settings)
{
	if (settings->mode == mode_heat) { return target_lowest_heat; }
	return (settings->mode == mode_cool && settings->saving != 0) ? target_lowest_saving : target_lowest;
}

static void internal_start_target_timers(void)
{
	tick_timer_start(&target_timer, exact_pause);
	tick_timer_start(&shrink_timer, exact_shrink_pause);
}

// Starts a timer that's over again, so it stays over. Left alone, it would count as running from 25 days later on.
static bool internal_is_over(tick_timer_t* timer)
{
	if (tick_timer_running(timer)) { return false; }

	tick_timer_start(timer, 0);
	return true;
}
