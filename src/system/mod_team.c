/**
 *    Name:        system/mod_team.c
 *    Description: MOD: the other game's team-ups, two of its characters as one
 *
 *    As there (that game's players/states.c, player_team_*, motion.c, reactions.c and objects/collisions.c): two
 *    players of the other game's characters, each standing still on the floor for 32 frames, holding nothing, who touch
 *    (32 across, 16 deep, 48 in height of each other) team up. The pair's record says which of the two leads, the move
 *    the pair makes and the line one of them says; the leader's animations show the two of them, the other is hidden,
 *    out of the blows' reach, and kept where the leader is. A jump of either undoes it while it waits; either's
 *    attack or stick starts it, for 480 frames (then the two part, where they stand), as one:
 *      0 Marge and Homer roll together, 1 Bart and Lisa run hand in hand: one of them steers (the first who moves),
 *        the other adds blows; every 16 frames they strike what they touch (4, a flinch), and an attack is a blow
 *        that sends flying (4);
 *      2 Marge with Bart or Lisa: harmless as they go; an attack (or the time running out) is her swing of the kid
 *        (12, sending flying), and then her throw: the kid flies straight across at 8 a frame, 56 up, striking (8, a
 *        flinch), from one side of the screen to the other and back three times, and drops; the team is over;
 *      3 Homer with Bart or Lisa on his shoulders: an attack is the kid's strike on the floor (12, sending flying) or
 *        a dive in a jump, and they go on.
 *    Either's jump is the pair's (Marge and Homer bounce on a hard landing). A blow that hurts the leader parts them:
 *    the other takes the same reaction and loses as much life. The stage's end parts them too.
 *
 *    The pair's moves are the turtle game's walk (its walk's code moves the leader by the stick the pair steers with,
 *    pushing the screen as a player does) and the leader's animations from the mod's data (mod/tools/build_simpsons.py,
 *    team_block): its blows strike by their frames' boxes, as a turtle's, and they are that game's to its enemies
 *    here (mod_team_blow; src/objects/mod_goon.c, mod_player_damage). The original's two slips are put right: the
 *    pair's box by the move it makes (not its last one), and Homer's kid's strike is the team's blow (not the kid's
 *    last own).
 */
#include "game.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TEAM_FRAMES     480u
/* (a still player is offered a team-up after 32 frames, the Japanese set's 24: JAPANESE PLAYER MOVES) */
#define STILL_FRAMES    (mod_japanese(MOD_SIMPSONS_JAPANESE_PLAYER_MOVES) ? 0x18u : 0x20u)
#define JUMP_UP         0x780
#define LEDGE_HOP       0x600
#define THROWN_UP       0x38            /* (the thrown kid's height over Marge's) */
#define THROWN_SPEED    0x800
#define FLIGHTS         3u
#define LEFT_EDGE       0x90            /* (that game's screen's 70 and 140, the turtle game's 20 further) */
#define RIGHT_EDGE      0x160
#define INPUT_JUMP      0x10u           /* (the turtle game's buttons: that game's are the other way round) */
#define INPUT_ATTACK    0x20u
#define INPUT_STICK     0x0Fu

enum { T_NONE, T_READY, T_MOVING, T_JUMP, T_FALL, T_SWING, T_STRIKE, T_DIVE, T_THROWN, T_DROP, T_AFTER_THROW, T_HIDDEN };
enum { A_READY = 0xE0, A_START = 0xE4, A_STILL = 0xE8, A_MOVING = 0xEC, A_JUMP = 0xF0, A_FALL = 0xF4, A_FLOOR = 0xF8,
	A_AIR = 0xFC, A_THROWN = 0xF9 };
/* the blows there: what each takes, and its kind (11 a flinch, 13 sends flying) */
#define BLOW_TOUCH      0x0411u
#define BLOW_PRESS      0x0413u
#define BLOW_TEAM       0x0C13u
#define BLOW_THROWN     0x0811u

/* (the mod's characters 4 to 7: Lisa, Bart, Marge, Homer; that game's kinds: 0 Marge, 1 Homer, 2 Bart, 3 Lisa) */
static const uint8_t k_kind_of[4] = { 3u, 2u, 0u, 1u };

/* the pair's record, by the two kinds (team_moves, 039EB1): its move, its leader's kind, its line (3F1C and the one
   who says it), and whether the leader faces away from the other (else toward) */
static const struct { uint8_t a, b, move, leader; uint16_t line; bool away; } k_pairs[6] = {
	{ 0u, 1u, 0u, 0u, 0x3F1Du, false }, { 2u, 3u, 1u, 2u, 0x3F1Eu, false },
	{ 0u, 2u, 2u, 2u, 0x3F1Cu, true }, { 0u, 3u, 2u, 3u, 0x3F1Cu, true },
	{ 1u, 2u, 3u, 2u, 0x3F1Eu, true }, { 1u, 3u, 3u, 3u, 0x3F1Fu, true } };

static struct
{
	uint8_t still, state, partner, move, flights, presses, jumping;
	int8_t steerer;                 /* (who steers moves 0 and 1: a seat, -1 not yet) */
	bool leads;
	uint16_t timer, left;           /* (the team's frames left; the frames left of the animation shown once) */
	unsigned shown, blow, gravity;
	uint16_t life;                  /* (the leader's health last frame) */
} g_team[SEATS];

static bool logging(void)
{
	return getenv("TMNT_GOONS_LOG") != NULL;
}

static bool in_play(unsigned seat)
{
	return seat < SEATS && (players_in_play & (1u << seat)) != 0u && OBJECT(SEAT_OBJECT(seat))->flags != 0u;
}

/* that game's kind of a seat's character, -1 for a turtle */
static int kind_of(unsigned seat)
{
	const unsigned character = mod_player_character[seat & 7u];

	return character >= 4u && character < 8u ? k_kind_of[character - 4u] : -1;
}

static uint8_t held(unsigned seat)
{
	return PLAYER_INPUT(turtle_inputs_ADDRESS + SEAT_BANK_OF(seat) + (seat & 3u))->bits;
}

static uint8_t pressed(unsigned seat)
{
	return PLAYER_INPUT(turtle_presses_ADDRESS + SEAT_BANK_OF(seat) + (seat & 3u))->bits;
}

static bool on_floor(uint32_t object)
{
	return (OBJECT(object)->height >> 8) <= OBJECT(object)->floor_height;
}

/* a team animation of the leader's set (team_block): shown from its start; its frames once through */
static void show(unsigned seat, unsigned number)
{
	const uint32_t block = mod_team_block();
	const int kind = kind_of(seat);
	uint32_t entry, animation;
	uint32_t kept = 0;

	if (!block || kind < 0 || number < 0xE0u || number > 0xFFu)
		return;
	entry = block + 8u * (32u * (unsigned)kind + (number - 0xE0u));
	animation = DATA32(entry);
	if (animation == 0u)
		return;
	set_animation(kept, SEAT_OBJECT(seat), animation);
	g_team[seat].shown = number;
	g_team[seat].left = (uint16_t)(DATA8(entry + 4u) << 8 | DATA8(entry + 5u));
}

/* ... unless it is the one shown */
static void keep_showing(unsigned seat, unsigned number)
{
	if (g_team[seat].shown != number)
		show(seat, number);
}

static void face(uint32_t object, bool left)
{
	if (left)
		OBJECT(object)->flags |= 0x40u;
	else
		OBJECT(object)->flags &= (uint8_t)~0x40u;
}

/* its blow struck or not this frame: the turtle game's attack (its turtle's first swing for a flinch, its combo's last
   move for one that sends flying), and the blow there (mod_team_blow) */
static void strike(unsigned seat, unsigned blow)
{
	const uint32_t object = SEAT_OBJECT(seat);
	unsigned attack;

	g_team[seat].blow = blow;
	if (!blow)
	{
		OBJECT(object)->flags &= (uint8_t)~0x0Cu;
		return;
	}
	attack = (unsigned)turtle_attack_firsts[mod_turtle_of(OBJECT(object)->kind) & 3u] + ((blow & 0xFFu) == 0x13u ? 4u : 0u);
	OBJECT(object)->damage = turtle_attack_damages[attack & 0x7Fu];
	if (OBJECT(object)->flags & 0x40u)
		attack |= 0x80u;
	OBJECT(object)->attack = (uint8_t)attack;
	OBJECT(object)->flags = (uint8_t)((OBJECT(object)->flags & ~0x08u) | 0x04u);
}

/* a pair's blow there, for that game's enemies (src/objects/mod_goon.c): 0 for anyone else's */
unsigned mod_team_blow(uint32_t object)
{
	return is_seat_object(object) && g_team[seat_of(object)].leads && (OBJECT(object)->flags & 4u) ? g_team[seat_of(object)].blow : 0u;
}

bool mod_team_on(unsigned seat)
{
	return seat < SEATS && g_team[seat].state != T_NONE;
}

/* for a CPU player (system/mod_cpu.c): a teamed seat's partner (-1: none), whether it leads, and the frames a seat has
   stood still toward a team-up */
int mod_team_partner(unsigned seat, bool *leads)
{
	if (seat >= SEATS || g_team[seat].state == T_NONE)
		return -1;
	if (leads)
		*leads = g_team[seat].leads;
	return g_team[seat].partner;
}

unsigned mod_team_still(unsigned seat)
{
	return seat < SEATS ? g_team[seat].still : 0u;
}

static void stand(unsigned seat)
{
	uint32_t ignored = 0, ignored_2 = 0, ignored_3 = 0;
	const uint32_t object = SEAT_OBJECT(seat);

	OBJECT(object)->x_speed = 0;
	OBJECT(object)->y_speed = 0;
	OBJECT(object)->height_speed = 0;
	OBJECT(object)->flags = (uint8_t)((OBJECT(object)->flags & ~0x0Cu) | 0x82u);
	turtle_set_state(0x000u, object, &ignored, &ignored_2, &ignored_3);
}

static void untie(unsigned seat)
{
	memset(&g_team[seat], 0, sizeof(g_team[seat]));
}

/* the two part where they are: both standing (the leader's 'state' kept for the one that goes on its own) */
static void part(unsigned leader, const char *why)
{
	const unsigned other = g_team[leader].partner;
	const uint32_t object = SEAT_OBJECT(leader), hidden = SEAT_OBJECT(other);

	OBJECT(hidden)->x = OBJECT(object)->x;
	OBJECT(hidden)->y = OBJECT(object)->y;
	OBJECT(hidden)->height = (uint16_t)(OBJECT(object)->floor_height << 8);
	OBJECT(hidden)->floor_height = OBJECT(object)->floor_height;
	stand(other);
	stand(leader);
	untie(leader);
	untie(other);
	if (logging())
		fprintf(stderr, "team frame %llu: players %u and %u part (%s)\n", (unsigned long long)tmnt_board.frame, leader, other, why);
}

static void form(unsigned first, unsigned second)
{
	const int kind_a = kind_of(first), kind_b = kind_of(second);
	const int low = kind_a < kind_b ? kind_a : kind_b, high = kind_a < kind_b ? kind_b : kind_a;
	unsigned record = 0, leader, other;
	uint32_t object, hidden;

	while (record < 6u && !(k_pairs[record].a == low && k_pairs[record].b == high))
		record++;
	if (record >= 6u)
		return;
	leader = kind_a == k_pairs[record].leader ? first : second;
	other = leader == first ? second : first;
	object = SEAT_OBJECT(leader);
	hidden = SEAT_OBJECT(other);
	/* (the pair stands where the first of the two stood) */
	if (leader != first)
	{
		OBJECT(object)->x = OBJECT(SEAT_OBJECT(first))->x;
		OBJECT(object)->y = OBJECT(SEAT_OBJECT(first))->y;
	}
	face(object, ((int16_t)OBJECT(hidden)->screen_x >= (int16_t)OBJECT(object)->screen_x) == k_pairs[record].away);
	for (unsigned seat = 0; seat < 2u; seat++)
	{
		const unsigned it = seat ? other : leader;

		untie(it);
		g_team[it].state = seat ? T_HIDDEN : T_READY;
		g_team[it].partner = (uint8_t)(seat ? leader : other);
		g_team[it].move = k_pairs[record].move;
		g_team[it].leads = !seat;
		g_team[it].steerer = -1;
		OBJECT(SEAT_OBJECT(it))->x_speed = 0;
		OBJECT(SEAT_OBJECT(it))->y_speed = 0;
	}
	OBJECT(hidden)->flags &= (uint8_t)~0x8Eu;
	g_team[leader].life = (uint16_t)(OBJECT(object)->health_bars << 8 | OBJECT(object)->health);
	show(leader, A_READY + k_pairs[record].move);
	mod_sound_command(k_pairs[record].line);
	{
		/* (its speech balloon over the pair, the line of the one who says it, that game's pair_balloon_players:
		   Homer's with Marge, Marge's with a kid, Bart's with Homer or Lisa, Lisa's with Homer) */
		static const uint8_t k_speaker[6] = { 1u, 2u, 0u, 0u, 2u, 3u };

		mod_team_balloon(leader, k_speaker[record], 0);
	}
	if (logging())
		fprintf(stderr, "team frame %llu: players %u and %u team up (move %u, player %u leads)\n",
			(unsigned long long)tmnt_board.frame, first, second, k_pairs[record].move, leader);
}

/* each frame, before the players move: who stands still, and who touches whom */
void mod_team_frame(void)
{
	static int off = -1;

	if (off < 0)
		off = getenv("TMNT_NO_TEAM") != NULL;   /* (for tests whose players stand about: no team-ups) */
	if (off)
		return;
	for (unsigned seat = 0; seat < SEATS; seat++)
	{
		const uint32_t object = SEAT_OBJECT(seat);
		const bool still = in_play(seat) && kind_of(seat) >= 0 && g_team[seat].state == T_NONE && OBJECT(object)->routine == 0u
			&& on_floor(object) && (held(seat) | pressed(seat)) == 0u && mod_weapon(seat) < MOD_HELD_ANIMAL
			&& OBJECT(object)->turtle.invulnerable_time == 0u && !mod_simpsons_controls_cut();

		if (g_team[seat].state != T_NONE && !in_play(seat))
		{
			const unsigned other = g_team[seat].partner;

			untie(seat);
			if (g_team[other].state != T_NONE)
			{
				stand(other);
				untie(other);
			}
			continue;
		}
		if (g_team[seat].state == T_NONE)
			g_team[seat].still = still ? (uint8_t)(g_team[seat].still < STILL_FRAMES ? g_team[seat].still + 1u : STILL_FRAMES) : 0u;
	}
	if (!mod_team_block())
		return;
	for (unsigned first = 0; first < SEATS; first++)
		for (unsigned second = first + 1u; second < SEATS; second++)
		{
			const uint32_t a = SEAT_OBJECT(first), b = SEAT_OBJECT(second);

			if (g_team[first].still < STILL_FRAMES || g_team[second].still < STILL_FRAMES || kind_of(first) == kind_of(second))
				continue;
			if (abs((int16_t)OBJECT(a)->screen_x - (int16_t)OBJECT(b)->screen_x) > 32
				|| abs((int16_t)OBJECT(a)->screen_y - (int16_t)OBJECT(b)->screen_y) > 16
				|| abs((int)OBJECT(a)->height_whole - (int)OBJECT(b)->height_whole) > 48)
				continue;
			form(first, second);
		}
}

/* the team's blow by its move: its swing for Marge and a kid, its strike or dive for Homer and a kid */
static void team_attack(unsigned seat, bool air)
{
	const uint32_t object = SEAT_OBJECT(seat);
	const bool left = (OBJECT(object)->flags & 0x40u) != 0u;
	const unsigned move = g_team[seat].move;

	if (air)                /* (player_start_jump_attack: by its height over the floor) */
	{
		const bool high = (int)(OBJECT(object)->height >> 8) - (int)OBJECT(object)->floor_height >= 0x40;

		OBJECT(object)->height_speed = (int16_t)(high ? -0x100 : 0x280);
		OBJECT(object)->x_speed = (int16_t)(high ? (left ? -0x400 : 0x400) : (left ? -0x200 : 0x200));
		g_team[seat].gravity = move == 2u ? 0x60u : high ? 0x40u : 0x30u;
		mod_sound_command(0x3F20u + (unsigned)kind_of(seat));
	}
	else
	{
		OBJECT(object)->x_speed = 0;
		OBJECT(object)->y_speed = 0;
	}
	g_team[seat].state = move == 2u ? T_SWING : air ? T_DIVE : T_STRIKE;
	show(seat, (air ? A_AIR : A_FLOOR) + move);
	strike(seat, BLOW_TEAM);
	if (logging())
		fprintf(stderr, "team frame %llu: player %u's pair %s\n", (unsigned long long)tmnt_board.frame, seat,
			move == 2u ? "swings the kid" : air ? "dives" : "strikes");
}

/* Marge throws the kid: the two apart, the kid flying across, Marge after her throw */
static void throw_kid(unsigned seat)
{
	const unsigned other = g_team[seat].partner;
	const uint32_t object = SEAT_OBJECT(seat), marge = SEAT_OBJECT(other);
	const bool left = (OBJECT(object)->flags & 0x40u) != 0u;

	OBJECT(marge)->x = OBJECT(object)->x;
	OBJECT(marge)->y = OBJECT(object)->y;
	OBJECT(marge)->height = (uint16_t)(OBJECT(object)->floor_height << 8);
	OBJECT(marge)->x_speed = 0;
	OBJECT(marge)->y_speed = 0;
	OBJECT(marge)->flags = (uint8_t)((OBJECT(marge)->flags & ~0x4Cu) | 0x82u | (left ? 0x40u : 0u));
	g_team[other].state = T_AFTER_THROW;
	g_team[other].leads = false;
	show(other, A_THROWN);
	OBJECT(object)->height = (uint16_t)((OBJECT(object)->floor_height + THROWN_UP) << 8);
	OBJECT(object)->x_speed = (int16_t)(left ? -THROWN_SPEED : THROWN_SPEED);
	OBJECT(object)->y_speed = 0;
	OBJECT(object)->height_speed = 0;
	g_team[seat].state = T_THROWN;
	g_team[seat].flights = FLIGHTS;
	show(seat, A_THROWN);
	strike(seat, BLOW_THROWN);
	if (logging())
		fprintf(stderr, "team frame %llu: player %u throws player %u\n", (unsigned long long)tmnt_board.frame, other, seat);
}

/* the team's frames: once they run out, Marge's swing and throw; else the two part */
static bool team_time(unsigned seat)
{
	if (g_team[seat].timer == 0u || --g_team[seat].timer != 0u)
		return false;
	if (g_team[seat].move == 2u && g_team[seat].state != T_SWING)
	{
		team_attack(seat, !on_floor(SEAT_OBJECT(seat)));
		return true;
	}
	if (g_team[seat].move != 2u)
	{
		part(seat, "its time is over");
		return true;
	}
	return false;
}

/* the pair walked by a stick, by the turtle game's walk (its code reads it from the leader's controls) */
static void walk(uint32_t object, uint32_t inputs, uint8_t stick)
{
	const uint8_t own = PLAYER_INPUT(inputs)->bits;

	PLAYER_INPUT(inputs)->bits = (uint8_t)((own & ~INPUT_STICK) | (stick & INPUT_STICK));
	turtle_move(object, inputs);
	PLAYER_INPUT(inputs)->bits = own;
}

static void land(unsigned seat)
{
	const uint32_t object = SEAT_OBJECT(seat);

	OBJECT(object)->height = (uint16_t)(OBJECT(object)->floor_height << 8);
	OBJECT(object)->height_speed = 0;
	OBJECT(object)->x_speed = 0;
	OBJECT(object)->y_speed = 0;
}

static void back_together(unsigned seat)
{
	g_team[seat].state = T_MOVING;
	strike(seat, 0u);
	land(seat);
	if (g_team[seat].move != 0u)
		show(seat, A_MOVING + g_team[seat].move);
}

/* a player of a pair, each frame in place of the turtle game's control and move: true when it is one */
bool mod_team_turtle(uint32_t object, uint32_t inputs, uint32_t presses)
{
	const unsigned seat = seat_of(object);
	const unsigned other = g_team[seat].partner;
	const unsigned move = g_team[seat].move;
	const uint32_t hidden = SEAT_OBJECT(other);
	uint8_t either_held, either_pressed;

	(void)presses;
	if (!is_seat_object(object) || g_team[seat].state == T_NONE)
		return false;
	switch (g_team[seat].state)
	{
	case T_HIDDEN:          /* (where the leader is, out of sight and out of reach) */
		OBJECT(object)->x = OBJECT(SEAT_OBJECT(other))->x;
		OBJECT(object)->y = OBJECT(SEAT_OBJECT(other))->y;
		OBJECT(object)->height = OBJECT(SEAT_OBJECT(other))->height;
		OBJECT(object)->x_speed = 0;
		OBJECT(object)->y_speed = 0;
		OBJECT(object)->flags &= (uint8_t)~0x8Eu;
		return true;
	case T_AFTER_THROW:     /* (Marge after her throw, then on her own) */
		if (g_team[seat].left == 0u || --g_team[seat].left == 0u)
		{
			stand(seat);
			untie(seat);
		}
		return true;
	case T_DROP:            /* (the thrown kid dropping, then on its own) */
		OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed - 0x40);
		OBJECT(object)->height = (uint16_t)(OBJECT(object)->height + OBJECT(object)->height_speed);
		if ((int16_t)OBJECT(object)->height_speed < 0 && on_floor(object))
		{
			stand(seat);
			untie(seat);
		}
		return true;
	case T_THROWN:          /* (flying across, from one side to the other) */
		move_object(object);
		if (((int16_t)OBJECT(object)->screen_x <= LEFT_EDGE && OBJECT(object)->x_speed < 0)
			|| ((int16_t)OBJECT(object)->screen_x >= RIGHT_EDGE && OBJECT(object)->x_speed > 0))
		{
			if (--g_team[seat].flights != 0u)
			{
				OBJECT(object)->x_speed = (int16_t)-OBJECT(object)->x_speed;
				face(object, OBJECT(object)->x_speed < 0);
				strike(seat, BLOW_THROWN);
			}
			else
			{
				strike(seat, 0u);
				OBJECT(object)->x_speed = 0;
				OBJECT(object)->height_speed = LEDGE_HOP;
				g_team[seat].state = T_DROP;
			}
		}
		return true;
	default:
		break;
	}
	/* the leader */
	if (!in_play(other) || g_team[other].state != T_HIDDEN)
	{
		stand(seat);
		untie(seat);
		return false;
	}
	if (OBJECT(object)->routine == 4u)      /* (hurt: the two part, the other hurt as it is) */
	{
		uint32_t ignored = 0, ignored_2 = 0, ignored_3 = 0;
		const uint16_t life = (uint16_t)(OBJECT(object)->health_bars << 8 | OBJECT(object)->health);
		const unsigned lost = g_team[seat].life > life ? g_team[seat].life - life : 0u;
		const uint16_t its = (uint16_t)(OBJECT(hidden)->health_bars << 8 | OBJECT(hidden)->health);
		const uint16_t left = (uint16_t)(its > lost ? its - lost : 0u);

		OBJECT(hidden)->x = OBJECT(object)->x;
		OBJECT(hidden)->y = OBJECT(object)->y;
		OBJECT(hidden)->height = OBJECT(object)->height;
		OBJECT(hidden)->health_bars = (uint8_t)(left >> 8);
		OBJECT(hidden)->health = (uint8_t)left;
		/* (the same blow, from the same side: its own reaction to it as the leader's, objects/mod_moves.c) */
		OBJECT(hidden)->flags = (uint8_t)((OBJECT(hidden)->flags & ~0x4Eu) | (OBJECT(object)->flags & 0x40u) | 0x80u);
		OBJECT(hidden)->hit = OBJECT(object)->hit;
		OBJECT(hidden)->hit_routine = OBJECT(object)->hit_routine;
		OBJECT(hidden)->turtle.hit_by = OBJECT(object)->turtle.hit_by;
		turtle_set_state((uint16_t)(0x400u | OBJECT(object)->state), hidden, &ignored, &ignored_2, &ignored_3);
		untie(seat);
		untie(other);
		if (logging())
			fprintf(stderr, "team frame %llu: player %u's pair is hit and parts\n", (unsigned long long)tmnt_board.frame, seat);
		return false;
	}
	if (mod_simpsons_controls_cut())
	{
		part(seat, "the stage's end");
		return true;
	}
	g_team[seat].life = (uint16_t)(OBJECT(object)->health_bars << 8 | OBJECT(object)->health);
	either_held = (uint8_t)(held(seat) | held(other));
	either_pressed = (uint8_t)(pressed(seat) | pressed(other));
	if (g_team[seat].left)
		g_team[seat].left--;
	switch (g_team[seat].state)
	{
	case T_READY:
		if (either_pressed & INPUT_JUMP)
		{
			part(seat, "a jump");
			return false;   /* (the leader's own jump at once, if it was its) */
		}
		if (either_pressed & (INPUT_ATTACK | INPUT_STICK))
		{
			g_team[seat].timer = g_team[other].timer = (uint16_t)TEAM_FRAMES;
			g_team[seat].state = T_MOVING;
			show(seat, A_START + move);
			/* (on that game's first stage, for Marge and Homer or Bart and Lisa, the hint how to use the pair, at its
			   first press, in its line's balloon's place: player_team_ready) */
			if (move < 2u && mod_stage_chosen() == 1u)
				mod_team_balloon(seat, 0u, 1);
		}
		return true;
	case T_MOVING:
		if (team_time(seat))
			return true;
		if (!on_floor(object))
		{
			OBJECT(object)->height_speed = LEDGE_HOP;
			g_team[seat].state = T_FALL;
			show(seat, A_FALL + move);
			strike(seat, 0u);
			return true;
		}
		if (either_pressed & INPUT_JUMP)
		{
			OBJECT(object)->height_speed = JUMP_UP;
			g_team[seat].jumping = 0u;
			g_team[seat].state = T_JUMP;
			show(seat, A_JUMP + move);
			strike(seat, 0u);
			return true;
		}
		if (move >= 2u && (either_pressed & INPUT_ATTACK))
		{
			team_attack(seat, false);
			return true;
		}
		{
			uint8_t stick;

			if (move >= 2u)         /* (the parent's stick first, then the kid's) */
				stick = (held(other) & INPUT_STICK) ? held(other) : held(seat);
			else
			{
				if (g_team[seat].steerer < 0)
					g_team[seat].steerer = (int8_t)((held(seat) | pressed(seat)) & (INPUT_STICK | INPUT_ATTACK) ? seat
						: (held(other) | pressed(other)) & (INPUT_STICK | INPUT_ATTACK) ? other : -1);
				stick = g_team[seat].steerer < 0 ? either_held : held((unsigned)g_team[seat].steerer);
				/* (their blows: every 16 frames what they touch, and on an attack; in the Japanese set a team that
				   does not move touches nothing) */
				strike(seat, (frame_count & 0x0Fu) == 0u
					&& (!mod_japanese(MOD_SIMPSONS_JAPANESE_PLAYER_MOVES) || (stick & INPUT_STICK) != 0u) ? BLOW_TOUCH
					: (either_pressed & INPUT_ATTACK) ? BLOW_PRESS : 0u);
				if (g_team[seat].move == 1u && (either_pressed & INPUT_ATTACK) && ++g_team[seat].presses % 3u == 0u)
					mod_sound_command((pressed(seat) & INPUT_ATTACK) ? 0x3F2Au : 0x3F2Bu);
			}
			stick &= INPUT_STICK;
			if (stick)
			{
				walk(object, inputs, stick);
				if (move == 0u)
					keep_showing(seat, g_team[seat].shown == A_FALL ? A_FALL : A_START);
				else
					keep_showing(seat, A_MOVING + move);
			}
			else if (move == 0u)
				OBJECT(object)->frame_time = 2u;        /* (Marge and Homer still: their frame held) */
			else
				keep_showing(seat, A_STILL + move);
		}
		return true;
	case T_JUMP:
	case T_FALL:
		if (team_time(seat))
			return true;
		if (move >= 2u && (either_pressed & INPUT_ATTACK))
		{
			team_attack(seat, true);
			return true;
		}
		walk(object, inputs, either_held);
		OBJECT(object)->height = (uint16_t)(OBJECT(object)->height + OBJECT(object)->height_speed);
		if (g_team[seat].state == T_JUMP)
		{
			g_team[seat].jumping++;
			OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed - 0x40);
			if (OBJECT(object)->height_speed < 0 || (!(either_held & INPUT_JUMP) && g_team[seat].jumping > 3u))
			{
				g_team[seat].state = T_FALL;
				show(seat, A_FALL + move);
			}
			return true;
		}
		if (OBJECT(object)->height_speed < 0 && on_floor(object))
		{
			const int bounce = OBJECT(object)->height_speed >> 1;

			/* (Marge and Homer bounce: from a fall at 0800, the Japanese set's from one at 0600) */
			if (move == 0u && OBJECT(object)->height_speed
				< (mod_japanese(MOD_SIMPSONS_JAPANESE_PLAYER_MOVES) ? -0x600 : -0x800))
			{
				OBJECT(object)->height = (uint16_t)(OBJECT(object)->floor_height << 8);
				OBJECT(object)->height_speed = (int16_t)-bounce;
				show(seat, A_FALL + move);
				return true;
			}
			back_together(seat);
			return true;
		}
		OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed - 0x40);
		if (OBJECT(object)->height_speed > -0x300)
			OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed - 0x80);
		return true;
	case T_SWING:           /* (Marge's swing of the kid, then her throw) */
	case T_DIVE:            /* (Homer's kid's dive, until they land) */
		if (g_team[seat].state == T_SWING && team_time(seat))
			return true;
		if (!on_floor(object) || OBJECT(object)->height_speed > 0)
		{
			move_object_blocked(object);
			OBJECT(object)->height = (uint16_t)(OBJECT(object)->height + OBJECT(object)->height_speed);
			OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed - (int)g_team[seat].gravity);
			if (OBJECT(object)->height_speed < 0 && on_floor(object))
			{
				land(seat);
				if (g_team[seat].state == T_DIVE)
				{
					back_together(seat);
					return true;
				}
			}
		}
		if (g_team[seat].state == T_SWING && g_team[seat].left == 0u)
			throw_kid(seat);
		return true;
	case T_STRIKE:          /* (Homer's kid's strike on the floor, then on together) */
		if (team_time(seat))
			return true;
		if (g_team[seat].left == 0u)
			back_together(seat);
		return true;
	default:
		return true;
	}
}
