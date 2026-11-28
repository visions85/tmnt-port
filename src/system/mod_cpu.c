/* MOD: players the game plays itself (CPU players), a level each from 1 (it does not help much) to 8 (it does all
   the work).

   A CPU seat's controls are made here every frame, after the board's are read (read_inputs, mod_seats_read_inputs),
   in the seat's own bytes: its inputs and presses, which the game reads as it reads a player's, so the seat plays as
   a player would, on the turtle game's stages and the other game's alike, in TMNT, TMNT Arcade and the headless
   runners the same, from the game's memory alone. Until the seat is in play its board's controls go on through (the
   console's join presses its coin and attack there).

   What it does, by its level (k_levels):
   - It picks an enemy on the screen to beat: the nearest, within its reach of the players (a low level only those
     near it or near a player, a high one anywhere on the screen), comes to it at its depth, a blow's length off,
     facing it, and strikes, at its level's pace. A high level steps out of the way of an enemy striking at it.
   - Level 1 is nearly no help: slow to think and to strike, standing about, swinging at the air or from too far.
   - From level 3 up it sees an enemy's blow coming (level 8: 30 frames ahead) by stepping through the enemy's
     animation as the engine will (its frames with a blow: sprites.c, step_animation and check_attacks), the
     turtle game's enemies' wind-up too (their routine 3), and gets out of its way, in depth or across, the quicker;
     or strikes first when its own blow comes out sooner; or jumps when a jump clears it; a gunman or a thrower aiming
     along its line, it leaves that line.
   - From level 6 up it keeps off a Foot soldier's line: a soldier starts an attack only within its attack records'
     depth of its target (4), and a turtle's blow reaches 8, so it comes at one from a little above or below.
   - From a middling level up it jumps: over a danger coming at it across the floor; now and then at an enemy alone a
     jump's length ahead, in a jump kick. Few, by measure: its standing blows beat more enemies, at less cost.
   - The special attack (jump and attack together) it keeps: none below level 4; at levels 4 and 5 a blow in a
     hundred or so; from level 6 up mostly at a stage's boss (a sixth to a quarter of its blows there), and now and
     then when enemies are close on both its sides. Never with its health at 3 bars or less.
   - Hurt (its bars low), at a middling level or higher, it goes for food lying on the screen, or the turtle game's
     pizza; never with its health full. Food it has gone for 6 seconds and not got to (out of its reach, as on top
     of Moe's Tavern's bar) it lets be 15 seconds.
   - From level 4 up, with nothing in hand, it goes for a weapon lying on the screen that its character takes, and
     uses it: the mop and the hammer as its blows, the slingshot, and a thing or an animal it carries, from afar, at
     the enemy's depth. It never presses jump and attack together with something in hand (that throws it away).
   - From level 5 up an extra character teams up with a player's extra character standing still beside it (the other
     game's team-ups, system/mod_team.c): it comes beside it and stands still. Only two of the other game's characters,
     not the same one, team up: a turtle never goes to, nor does an extra character go to a turtle. Teamed, it adds blows when an enemy is
     near; it steers only beside another CPU player, as the one who leads.
   - With no enemy to beat it follows the players, a little behind the nearest; a high level (or one left alone)
     walks on to the screen's right edge, where the screen moves on.
   - A low level now and then stands about, and thinks again later; a high one thinks every frame or two.
   - Stuck (its place the same for a while as it walks), it steps up or down out of the way, then the other way,
     then (from level 3) jumps over what is in its way.
   - With no lives left it is out for three minutes; then, a player of the players' still in play, it comes back in
     with a credit's lives (free), pressing attack as a player joining does. A CPU seat that has not been in the game
     comes in at once, the same way (TMNT Arcade and the runners: the console's choice joins it by itself). In TMNT's
     SPLINTER WAY its coming back is a continue, as a player's START would be, and none once they are used
     (mod_cpu_set_return: console/console.c, console_cpu_may_return).

   Its seats and levels: mod_cpu_set (the console's choice screen, console/menu.c), or TMNT_CPU=seat:level,... (seats
   1 to 8), for TMNT Arcade and the tests; TMNT_CPU_COOL=frames shortens its three minutes out, TMNT_CPU_LOG logs
   each seat in play every second and each CPU player's hurt. */
#include "game.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CPU_LEFT    0x01u
#define CPU_RIGHT   0x02u
#define CPU_UP      0x04u
#define CPU_DOWN    0x08u
#define CPU_JUMP    0x10u
#define CPU_ATTACK  0x20u

#define SCREEN_LEFT     0x60    /* (the screen's edges in an object's screen_x, and where the players are held) */
#define SCREEN_RIGHT    0x1A0
#define WALK_LEFT       0x90
#define WALK_RIGHT      0x160
#define COOL_DOWN       cool_down() /* (out of lives: three minutes before it comes back) */
#define AIR_BLOW        20u         /* (a jump kick's blow: frames into the jump) */
#define FULL_BARS       10u         /* (a life's bars, full: system/frame.c) */
#define FOOD_GIVE_UP    360u        /* (frames going for the same food before it is let be, out of its reach) */
#define FOOD_SKIP       900u        /* (... and how long it is let be) */

typedef struct
{
	uint8_t think;          /* frames between its decisions */
	uint8_t strike;         /* frames between its blows */
	uint8_t idle;           /* in 100, how often a decision is to stand about */
	uint16_t reach;         /* how far from it, or from a player, an enemy it goes for may be */
	uint8_t depth;          /* how near its depth it must be to strike */
	uint8_t dodges;         /* steps out of an enemy's blow */
	uint8_t leads;          /* walks on with no enemy about, rather than following */
	uint8_t hungry;         /* goes for food at this many bars or fewer (0: never) */
	uint8_t shake;          /* held or down: frames between its presses to break free (8 frees it) */
	uint8_t jumps;          /* in 100, how often, an enemy alone a jump's length ahead, it comes at it in a jump kick;
	                           and (not 0) it jumps over a danger coming at it. Few: measured, the kicks beat fewer
	                           enemies and cost more lives than standing blows, on both games' stages */
	uint8_t specials;       /* in 100, how often a blow of its at a boss is the special attack */
	uint8_t specials_any;   /* in 100, how often a blow at another enemy is (a level that is careful: only when
	                           enemies are close on both its sides) */
	uint8_t arms;           /* takes the weapons lying, and uses them */
	uint8_t teams;          /* an extra character: teams up with a player's */
	uint8_t sees;           /* frames ahead it sees an enemy's blow coming (0: never), and gets out of its way or
	                           strikes first */
	uint8_t whiffs;         /* in 100, how often a decision of its is a swing at nothing, or from too far */
	uint8_t careful;        /* jumps and the special attack only with no blow coming */
	uint8_t spacing;        /* keeps off the line a Foot soldier attacks along: strikes it from a little above or
	                           below, where its blow reaches and theirs is never started */
} cpu_level;

/*        think strike idle reach depth dodges leads hungry shake jumps specials specials_any arms teams sees whiffs careful
          spacing */
static const cpu_level k_levels[9] = {
	{ 0 },
	{ 44, 60, 60, 40, 14, 0, 0, 0, 24, 0, 0, 0, 0, 0, 0, 55, 0, 0 },    /* (nearly no help: slow, wild, swings at air) */
	{ 30, 40, 42, 56, 12, 0, 0, 0, 18, 0, 0, 0, 0, 0, 0, 25, 0, 0 },
	{ 22, 32, 30, 80, 10, 0, 0, 3, 14, 4, 0, 0, 0, 0, 3, 12, 0, 0 },
	{ 16, 24, 20, 110, 8, 0, 0, 4, 10, 6, 3, 1, 1, 0, 6, 5, 0, 0 },
	{ 10, 18, 10, 160, 7, 1, 0, 4, 7, 6, 5, 1, 1, 1, 10, 0, 0, 0 },
	{ 7, 14, 5, 220, 6, 1, 1, 5, 5, 6, 15, 10, 1, 1, 16, 0, 1, 1 },
	{ 4, 11, 0, 320, 5, 1, 1, 6, 3, 5, 20, 10, 1, 1, 22, 0, 1, 1 },
	{ 2, 8, 0, 999, 4, 1, 1, 7, 2, 4, 25, 10, 1, 1, 30, 0, 1, 1 },    /* (a pro: sees every blow coming) */
};

typedef struct
{
	uint8_t level;          /* 0: a player's own seat */
	uint8_t stick;          /* its directions held, from its last decision */
	uint8_t wait;           /* frames to its next decision */
	uint8_t strike_in;      /* frames to its next blow */
	uint8_t aside;          /* frames left of a step out of the way, and which way */
	uint8_t aside_way;
	uint16_t still;         /* frames its place has stayed while it walked */
	uint16_t last_x, last_y;
	uint32_t cool;          /* frames out of lives, toward COOL_DOWN */
	bool been_in;           /* it has been in this game */
	uint8_t bars_were;      /* (TMNT_CPU_LOG: its bars last frame) */
	uint8_t shaken;         /* held or down: frames since its last press */
	uint8_t shake_way;
	uint8_t air;            /* frames since its jump began (0: not jumping), the stick it keeps in the air, and whether
	                           its blow in the air is struck */
	uint8_t air_way;
	bool air_struck;
	uint32_t target;        /* the enemy its last decision went for, and whether it may jump at it */
	bool may_jump;
	bool teamed;
	bool seeking;           /* (going to a player to team up) */
	uint8_t still_aside;    /* frames its way out of a blow has not moved it */
	uint8_t still_spacing;  /* frames its step off a Foot soldier's line has not moved it */
	uint8_t stuck_tries;    /* its ways out of being stuck tried */
	uint32_t random;
	uint32_t food;          /* the food it goes for and the frames it has gone for it, and food it lets be and how long */
	uint16_t food_frames;
	uint32_t food_skipped;
	uint16_t skip_frames;
} cpu_seat;

static cpu_seat g_cpu[SEATS];
static uint8_t g_danger[128 / 8];  /* kinds of object (not enemies) that have hurt a CPU player: kept clear of */
static bool g_env_read;
static uint8_t g_game_was;
static bool (*g_may_return)(unsigned seat);    /* (TMNT: whether its continue is open, counting it) */

/* the frames out of lives before a CPU player comes back: three minutes (TMNT_CPU_COOL, frames, for tests) */
static uint32_t cool_down(void)
{
	static uint32_t frames;

	if (!frames)
	{
		const char *text = getenv("TMNT_CPU_COOL");

		frames = text && atoi(text) > 0 ? (uint32_t)atoi(text) : 180u * 60u;
	}
	return frames;
}

static unsigned roll(cpu_seat *c, unsigned below)
{
	c->random = c->random * 1103515245u + 12345u;
	return below ? ((c->random >> 16) & 0x7FFFu) % below : 0u;
}

void mod_cpu_set(unsigned seat, unsigned level)
{
	if (seat >= SEATS)
		return;
	memset(&g_cpu[seat], 0, sizeof(g_cpu[seat]));
	g_cpu[seat].level = (uint8_t)(level > 8u ? 8u : level);
	g_cpu[seat].random = 0x9E3779B9u * (seat + 1u);
}

void mod_cpu_set_return(bool (*may_return)(unsigned seat))
{
	g_may_return = may_return;
}

unsigned mod_cpu_level(unsigned seat)
{
	return seat < SEATS ? g_cpu[seat].level : 0u;
}

/* frames left of a CPU seat's three minutes out (0: none) */
unsigned mod_cpu_cool_left(unsigned seat)
{
	if (seat >= SEATS || !g_cpu[seat].level || !g_cpu[seat].cool)
		return 0u;
	return g_cpu[seat].cool >= COOL_DOWN ? 0u : COOL_DOWN - g_cpu[seat].cool;
}

/* TMNT_CPU=seat:level,... (seats 1 to 8) */
static void read_env(void)
{
	const char *list = getenv("TMNT_CPU");

	g_env_read = true;
	while (list && *list)
	{
		char *end;
		const long seat = strtol(list, &end, 10);

		if (end == list || *end != ':')
			break;
		list = end + 1;
		const long level = strtol(list, &end, 10);
		if (end == list)
			break;
		if (seat >= 1 && seat <= (long)SEATS && level >= 0 && level <= 8)
			mod_cpu_set((unsigned)(seat - 1), (unsigned)level);
		list = *end == ',' ? end + 1 : end;
	}
}

static bool seat_in_play(unsigned seat)
{
	return (players_in_play & (1u << seat)) != 0u && (OBJECT(SEAT_OBJECT(seat))->flags & 1u) != 0u;
}

/* whether a seat no CPU plays is in play: a player's */
static bool a_player_in_play(void)
{
	for (unsigned seat = 0; seat < SEATS; seat++)
		if (!g_cpu[seat].level && (players_in_play & (1u << seat)) != 0u)
			return true;
	return false;
}

static int sx(uint32_t object)
{
	return (int16_t)OBJECT(object)->screen_x;
}

static int sy(uint32_t object)
{
	return (int16_t)OBJECT(object)->screen_y;
}

static bool on_screen(uint32_t object)
{
	return sx(object) > SCREEN_LEFT + 4 && sx(object) < SCREEN_RIGHT - 4;
}

/* the half width of an object's body as its frame has it */
static int half_width(uint32_t object)
{
	const uint32_t box = body_boxes_ADDRESS + (int16_t)ANIMATION_FRAME(OBJECT(object)->frame)->body_box;

	return BODY_BOX(box)->half_width;
}

/* the directions toward a place, 'slack' pixels short of it either way counting as there */
static uint8_t toward(uint32_t self, int x, int y, int slack_x, int slack_y)
{
	uint8_t stick = 0;

	if (x > sx(self) + slack_x)
		stick |= CPU_RIGHT;
	else if (x < sx(self) - slack_x)
		stick |= CPU_LEFT;
	if (y > sy(self) + slack_y)
		stick |= CPU_UP;
	else if (y < sy(self) - slack_y)
		stick |= CPU_DOWN;
	return stick;
}

/* the nearest player's object in play but its own (0: none), and the furthest right's */
static uint32_t nearest_player(unsigned seat, uint32_t *rightmost)
{
	const uint32_t self = SEAT_OBJECT(seat);
	uint32_t best = 0, right = 0;
	int best_distance = 0x7FFF;

	for (unsigned other = 0; other < SEATS; other++)
	{
		const uint32_t object = SEAT_OBJECT(other);
		int distance;

		if (other == seat || !seat_in_play(other))
			continue;
		if (!right || sx(object) > sx(right))
			right = object;
		if (g_cpu[other].level)
			continue;    /* (it follows the players, not the others the game plays) */
		distance = abs(sx(object) - sx(self)) + abs(sy(object) - sy(self));
		if (distance < best_distance)
		{
			best = object;
			best_distance = distance;
		}
	}
	if (rightmost)
		*rightmost = right;
	return best;
}

/* the enemy it goes for (0: none): the nearest on the screen within its level's reach of it, or of a player */
static uint32_t pick_enemy(unsigned seat, const cpu_level *l, uint32_t player)
{
	const uint32_t self = SEAT_OBJECT(seat);
	uint32_t best = 0;
	int best_score = 0x7FFF;

	for (uint32_t object = OBJECT_ADDRESS(4); object < OBJECT_ADDRESS(40); object += 0x50u)
	{
		int kind, distance, from_player;

		if ((OBJECT(object)->flags & 3u) != 3u || !on_screen(object))
			continue;
		kind = mod_cpu_target(object);
		if (!kind)
			continue;
		distance = abs(sx(object) - sx(self)) + 2 * abs(sy(object) - sy(self));
		from_player = player ? abs(sx(object) - sx(player)) + 2 * abs(sy(object) - sy(player)) : distance;
		if (distance > l->reach && from_player > l->reach)
			continue;
		if (kind == 2)
			distance += 160;    /* (a thing to strike, as a tree: after the enemies) */
		if (distance < best_score)
		{
			best = object;
			best_score = distance;
		}
	}
	return best;
}

/* an enemy striking near it, at its depth (0: none) */
static uint32_t striker_near(uint32_t self)
{
	for (uint32_t object = OBJECT_ADDRESS(4); object < OBJECT_ADDRESS(40); object += 0x50u)
		if ((OBJECT(object)->flags & 5u) == 5u && mod_cpu_target(object) == 1 && abs(sx(object) - sx(self)) < 44
			&& abs(sy(object) - sy(self)) < 10)
			return object;
	return 0u;
}

/* the object nearest it, but players' (0: none) */
static uint32_t nearest_object(uint32_t self)
{
	uint32_t near = 0;
	int best = 0x7FFF;

	for (uint32_t object = OBJECT_ADDRESS(4); object < OBJECT_ADDRESS(40); object += 0x50u)
		if ((OBJECT(object)->flags & 1u) && abs(sx(object) - sx(self)) + abs(sy(object) - sy(self)) < best)
		{
			best = abs(sx(object) - sx(self)) + abs(sy(object) - sy(self));
			near = object;
		}
	return near;
}

/* hurt with no enemy the nearest: the nearest's kind is a danger from now on */
static void learn_danger(uint32_t self)
{
	const uint32_t near = nearest_object(self);

	if (near && (OBJECT(near)->flags & 2u) == 0u && abs(sx(near) - sx(self)) < 40 && abs(sy(near) - sy(self)) < 24
		&& (OBJECT(near)->kind & 0x7Fu) != 0x7Du && (OBJECT(near)->kind & 0x7Fu) != 0x7Eu)
		g_danger[(OBJECT(near)->kind & 0x7Fu) >> 3] |= (uint8_t)(1u << (OBJECT(near)->kind & 7u));
}

/* a danger near it (0: none) */
static uint32_t danger_near(uint32_t self)
{
	for (uint32_t object = OBJECT_ADDRESS(4); object < OBJECT_ADDRESS(40); object += 0x50u)
		if ((OBJECT(object)->flags & 3u) == 1u && (g_danger[(OBJECT(object)->kind & 0x7Fu) >> 3] >> (OBJECT(object)->kind & 7u) & 1u)
			&& abs(sx(object) - sx(self)) < 40 && abs(sy(object) - sy(self)) < 16)
			return object;
	return 0u;
}

/* whether enemies are close on both its sides, at its depth: it steps out from between them */
static bool pinched(uint32_t self)
{
	bool left = false, right = false;

	for (uint32_t object = OBJECT_ADDRESS(4); object < OBJECT_ADDRESS(40); object += 0x50u)
		if ((OBJECT(object)->flags & 3u) == 3u && mod_cpu_target(object) == 1 && abs(sy(object) - sy(self)) < 10
			&& abs(sx(object) - sx(self)) < 52)
		{
			left = left || sx(object) < sx(self);
			right = right || sx(object) >= sx(self);
		}
	return left && right;
}

/* TMNT_CPU_LOG: what it does, as it begins it */
static void log_move(unsigned seat, const char *what)
{
	if (getenv("TMNT_CPU_LOG"))
		fprintf(stderr, "cpu %u frame %u: %s\n", seat + 1u, (unsigned)frame_count, what);
}

/* the turtle game's pizza lying on the screen nearest it (0: none) */
static uint32_t pizza_lying(uint32_t self)
{
	uint32_t best = 0;
	int best_distance = 0x7FFF;

	for (uint32_t object = OBJECT_ADDRESS(4); object < OBJECT_ADDRESS(40); object += 0x50u)
	{
		const unsigned kind = OBJECT(object)->kind & 0x7Fu;
		int distance;

		if ((OBJECT(object)->flags & 4u) == 0u || kind >= 0x7Du || !on_screen(object)
			|| ROUTINE_ENTRY(object_routine_tables[kind] + (uint32_t)OBJECT(object)->routine * 4u) != pizza_wait_ADDRESS)
			continue;
		distance = abs(sx(object) - sx(self)) + 2 * abs(sy(object) - sy(self));
		if (distance < best_distance)
		{
			best = object;
			best_distance = distance;
		}
	}
	return best;
}

#define X_STEP          2           /* (pixels a frame it walks across, and in depth) */
#define Y_STEP          1
#define BLOW_OUT        3           /* (frames from its press of attack to its own blow's frame) */

/* an object's animation frame after 'frame', as the engine steps it (sprites.c, step_animation), and its time */
static uint32_t frame_after(uint32_t frame, unsigned *time)
{
	uint32_t next = frame + 0xAu;

	if (ANIMATION_FRAME(frame)->attack_depth >= 0)
		next += 8u;
	*time = ANIMATION_FRAME(next)->time;
	if (*time == 0u)
	{
		if (ANIMATION_FRAME(next)->last_sprite == 0u)
			return 0u;    /* (the animation ends: it stays) */
		next = ANIMATION_FRAME(next)->sprites;
		*time = ANIMATION_FRAME(next)->time;
	}
	return next;
}

/* an enemy's blow: the frames until its animation's next frame with a blow (0: one now; -1: none within
   'horizon'), that frame, and the frames it lasts */
static int next_blow(uint32_t object, int horizon, uint32_t *blow, int *lasts)
{
	uint32_t frame = OBJECT(object)->frame;
	unsigned time = OBJECT(object)->frame_time;
	int at = 0;

	for (unsigned steps = 0; steps < 12u && frame && at <= horizon; steps++)
	{
		if (ATTACK_FRAME(frame)->attack_depth >= 0)
		{
			*blow = frame;
			*lasts = (int)(time ? time : 1u);
			return at;
		}
		at += (int)time;
		frame = frame_after(frame, &time);
		time += OBJECT(object)->animation_delay;
	}
	return -1;
}

/* whether a blow of an enemy (its frame) reaches it where it stands, 'ahead' frames on (the enemy moved by its
   speed), as check_attacks lands one, with 'margin' pixels more each way */
static bool blow_reaches_lifted(uint32_t object, uint32_t blow, uint32_t self, int ahead, int margin, int lift);

static bool blow_reaches(uint32_t object, uint32_t blow, uint32_t self, int ahead, int margin)
{
	return blow_reaches_lifted(object, blow, self, ahead, margin, 0);
}

/* (... with it 'lift' pixels higher: in a jump) */
static bool blow_reaches_lifted(uint32_t object, uint32_t blow, uint32_t self, int ahead, int margin, int lift)
{
	const uint32_t box = body_boxes_ADDRESS + (int16_t)ANIMATION_FRAME(OBJECT(self)->frame)->body_box;
	const int attack_x = (OBJECT(object)->flags & 0x40u) ? -ATTACK_FRAME(blow)->attack_x : ATTACK_FRAME(blow)->attack_x;
	const int x = sx(object) + (OBJECT(object)->x_speed * ahead) / 256;
	const int height = (int)OBJECT(object)->height_whole + ATTACK_FRAME(blow)->attack_y - (int)OBJECT(self)->height_whole - lift;

	if (abs(sy(object) - sy(self)) > ATTACK_FRAME(blow)->attack_depth + OBJECT(self)->depth + margin)
		return false;
	if (abs(attack_x + x - sx(self)) > ATTACK_FRAME(blow)->attack_width + BODY_BOX(box)->half_width + margin)
		return false;
	return height >= 0 ? height <= ATTACK_FRAME(blow)->attack_height + BODY_BOX(box)->height : height + ATTACK_FRAME(blow)->attack_height >= 0;
}

/* the move a turtle game's enemy makes in its attack (its routine enemy_attack), as that routine picks it (0: none) */
static uint32_t enemy_move(uint32_t object)
{
	const unsigned kind = OBJECT(object)->kind & 0x7Fu;

	if (kind >= 0x7Du || ROUTINE_ENTRY(object_routine_tables[kind] + (uint32_t)OBJECT(object)->routine * 4u) != enemy_attack_ADDRESS)
		return 0u;
	return TABLE32(enemy_attacks, (uint32_t)(int16_t)OBJECT(object)->enemy.move);
}

/* whether an enemy's move is a shot or a throw: straight ahead at its depth, across the screen */
static bool shoots(uint32_t move)
{
	return move == enemy_shoot_gun_ADDRESS || move == enemy_throw_shuriken_ADDRESS || move == enemy_throw_knife_ADDRESS;
}


/* whether an object is one of the turtle game's Foot soldiers, whose thinking (enemy_think) starts its attacks by
   its attack records */
static bool foot_soldier(uint32_t object)
{
	const unsigned kind = OBJECT(object)->kind & 0x7Fu;

	return kind < 0x7Du && (OBJECT(object)->flags & 3u) == 3u
		&& ROUTINE_ENTRY(object_routine_tables[kind] + 2u * 4u) == enemy_think_ADDRESS;
}

/* the depth a Foot soldier starts its attacks within (its records' reach_y: past it, none is started) */
static int foot_reach_y(uint32_t object)
{
	return ATTACK_RECORD(OBJECT(object)->enemy.definition + 0x28u)->reach_y;
}

/* whether it stands where a Foot soldier may start an attack at it (enemy_attack_chance: one of its records' reach
   across, within its depth, a chance not 0), 'margin' pixels nearer counting */
static bool in_reach_of(uint32_t object, uint32_t self, int margin)
{
	const uint32_t attack = OBJECT(object)->enemy.definition + 0x28u;
	const int dx = abs(sx(self) - sx(object)), dy = abs(sy(self) - sy(object));

	for (unsigned r = 0; r < 4u; r++)
	{
		const struct attack_record *record = ATTACK_RECORD(attack + 0xCu * r);

		if (record->reach_y + margin < dy)
			return false;
		if (record->chance && dx + margin >= record->reach_x_min && dx <= record->reach_x_max + margin)
			return true;
	}
	return false;
}

/* the soonest enemy's blow within 'horizon' frames that would reach it (-1: none): the frames until it, the enemy,
   and the way out of it (in depth or across, the quicker) and the frames that takes */
static bool g_jump_clears;    /* (blow_coming: whether a jump begun now clears the soonest blow) */

/* a jump's height 'frames' after it begins (0x500 up, 0x50 less a frame: the turtle game's; with 'theirs', the other
   game's, jump held: 0x780 up, 0x40 less a frame, as an extra character jumps everywhere and every player on that
   game's stages: objects/mod_moves.c) */
static int jump_height(int frames, bool theirs)
{
	if (frames <= 0)
		return 0;
	if (theirs)
		return (0x780 * frames - 0x40 * frames * (frames - 1) / 2) / 256;
	return (5 * frames * 256 - 0x50 * frames * frames / 2) / 256;
}

/* whether a player jumps the other game's jump (held, it rises for 30 frames: the CPU holds it so long) */
static bool their_jump(uint32_t self)
{
	return mod_own_moves(OBJECT(self)->kind & 7u) || mod_springfield();
}

/* how deep a player's blow on the floor reaches (its frames' attack_depth): a turtle's 4, an extra character's 6 */
static int own_blow_depth(uint32_t self)
{
	return mod_own_moves(OBJECT(self)->kind & 7u) ? 6 : 4;
}

static int blow_coming(uint32_t self, int horizon, uint32_t *by, uint8_t *way, int *need)
{
	const uint32_t box = body_boxes_ADDRESS + (int16_t)ANIMATION_FRAME(OBJECT(self)->frame)->body_box;
	int soonest = -1;

	for (uint32_t object = OBJECT_ADDRESS(4); object < OBJECT_ADDRESS(40); object += 0x50u)
	{
		uint32_t blow = 0, move;
		int until, lasts = 1, hit_at = -1;

		if ((OBJECT(object)->flags & 1u) == 0u || mod_cpu_target(object) != 1 || abs(sx(object) - sx(self)) > 300
			|| abs(sy(object) - sy(self)) > 48)
			continue;
		move = enemy_move(object);
		if (shoots(move))
		{
			/* (a shot or a throw coming: out of the shooter's depth, if it is ahead of it; enemies' pictures face left,
			   0x40 turned right) */
			const bool ahead_of_it = (sx(self) > sx(object)) == ((OBJECT(object)->flags & 0x40u) != 0u);
			const int d = sy(self) - sy(object);

			if (!ahead_of_it || abs(d) > 14 || (soonest >= 0 && soonest <= 6))
				continue;
			soonest = 6;
			*by = object;
			g_jump_clears = false;
			*way = d >= 0 ? CPU_UP : CPU_DOWN;
			*need = (15 - abs(d) + Y_STEP - 1) / Y_STEP;
			continue;
		}
		if ((OBJECT(object)->flags & 4u) == 0u && !move && !(OBJECT(object)->routine == 3u && (OBJECT(object)->kind & 0x7Fu) < 0x7Du))
			continue;    /* (no blow out, nor an attack winding up: the turtle game's enemies attack in their routine 3) */
		if ((until = next_blow(object, horizon, &blow, &lasts)) < 0)
			continue;
		for (int ahead = until; ahead <= (abs(OBJECT(object)->x_speed) > 0x100 ? horizon : until + lasts + 6) && ahead <= horizon; ahead++)
			if (blow_reaches(object, blow, self, ahead, 3))
			{
				hit_at = ahead;
				break;
			}
		if (hit_at < 0 || (soonest >= 0 && hit_at >= soonest))
			continue;
		soonest = hit_at;
		*by = object;
		g_jump_clears = hit_at >= 2;
		for (int ahead = hit_at; ahead <= hit_at + lasts + 2 && g_jump_clears; ahead++)
			if (blow_reaches_lifted(object, blow, self, ahead, 3, jump_height(ahead, their_jump(self))))
				g_jump_clears = false;
		{
			/* (out of its depth: past the blow's depth and its own, either side; or across, past its width) */
			const int depth_reach = ATTACK_FRAME(blow)->attack_depth + OBJECT(self)->depth + 4;
			const int d = sy(self) - sy(object);
			const int attack_x = (OBJECT(object)->flags & 0x40u) ? -ATTACK_FRAME(blow)->attack_x : ATTACK_FRAME(blow)->attack_x;
			const int e = sx(self) - (sx(object) + attack_x + (OBJECT(object)->x_speed * hit_at) / 256);
			const int width_reach = ATTACK_FRAME(blow)->attack_width + BODY_BOX(box)->half_width + 4;
			const int frames_y = (depth_reach + 1 - abs(d) + Y_STEP - 1) / Y_STEP;
			const int frames_x = (width_reach + 1 - abs(e) + X_STEP - 1) / X_STEP;

			if (frames_y <= frames_x || abs(OBJECT(object)->x_speed) >= 0x200)
			{
				*way = d >= 0 ? CPU_UP : CPU_DOWN;
				*need = frames_y;
			}
			else
			{
				*way = e >= 0 ? CPU_RIGHT : CPU_LEFT;
				*need = frames_x;
			}
		}
	}
	return soonest;
}

/* whether an enemy is a stage's boss: the other game's by its type (objects/mod_goon.c), the turtle game's by its
   life (Rocksteady's 12 bars and the like, its Foot soldiers' 3) */
static bool boss(uint32_t object)
{
	if ((OBJECT(object)->kind & 0x7Fu) >= 0x7Du)
		return mod_goon_boss(object);
	return OBJECT(object)->health_bars >= 6u;
}

/* whether two characters team up: two of the other game's (4 to 7), not the same one; never a turtle (mod_team.c
   pairs none) */
static bool team_pair(unsigned character, unsigned other)
{
	return character >= 4u && character < 8u && other >= 4u && other < 8u && character != other;
}

/* an extra character's player beside it to team up with (0: none): a player's (not a CPU's), another of the four,
   holding nothing, not teamed, standing still a while */
static uint32_t team_mate(unsigned seat)
{
	const uint32_t self = SEAT_OBJECT(seat);

	if (mod_player_character[seat] < 4u || mod_player_character[seat] >= 8u || mod_weapon(seat) != 0u || !mod_team_block() || mod_team_on(seat))
		return 0u;    /* (a turtle never goes to team up) */
	for (unsigned other = 0; other < SEATS; other++)
	{
		const uint32_t object = SEAT_OBJECT(other);

		if (other == seat || g_cpu[other].level || !seat_in_play(other) || !team_pair(mod_player_character[seat], mod_player_character[other])
			|| mod_weapon(other) != 0u || mod_team_on(other)
			|| mod_team_still(other) < 12u || abs(sx(object) - sx(self)) > 140 || abs(sy(object) - sy(self)) > 48)
			continue;
		return object;
	}
	return 0u;
}

/* whether an object is coming at it across the floor */
static bool coming_at(uint32_t object, uint32_t self)
{
	const int speed = OBJECT(object)->x_speed;

	return (sx(object) < sx(self) && speed > 0x80) || (sx(object) > sx(self) && speed < -0x80);
}

/* teamed: blows when an enemy is near; it steers only as the leader beside another CPU player */
static uint8_t teamed(unsigned seat, cpu_seat *c, const cpu_level *l, int partner, bool leads)
{
	const uint32_t self = SEAT_OBJECT(seat);
	const uint32_t lead = leads ? self : SEAT_OBJECT((unsigned)partner);
	uint8_t out = 0;

	c->stick = 0;
	c->air = 0;
	for (uint32_t object = OBJECT_ADDRESS(4); object < OBJECT_ADDRESS(40); object += 0x50u)
		if ((OBJECT(object)->flags & 3u) == 3u && mod_cpu_target(object) == 1 && on_screen(object)
			&& abs(sx(object) - sx(lead)) < half_width(object) + 44 && abs(sy(object) - sy(lead)) <= l->depth + 4)
		{
			if (!c->strike_in)
			{
				out |= CPU_ATTACK;
				c->strike_in = (uint8_t)(2u * l->strike);
			}
			break;
		}
	if (leads && g_cpu[(unsigned)partner].level)
	{
		const uint32_t enemy = pick_enemy(seat, l, 0u);

		out |= enemy ? toward(lead, sx(enemy) + (sx(lead) < sx(enemy) ? -24 : 24), sy(enemy), 8, l->depth / 2)
			: toward(lead, WALK_RIGHT + 8, sy(lead), 4, 0);
	}
	return out;
}

/* its controls for this frame, in play */
static uint8_t play(unsigned seat, cpu_seat *c)
{
	const cpu_level *l = &k_levels[c->level];
	const uint32_t self = SEAT_OBJECT(seat);
	const bool standing = OBJECT(self)->routine <= 1u;
	const unsigned weapon = mod_weapon(seat);
	const bool ranged = weapon == 8u || weapon >= MOD_HELD_ANIMAL;    /* (the slingshot, or a thing carried: from afar) */
	uint32_t rightmost = 0, player = nearest_player(seat, &rightmost), enemy, food, danger, arm = 0, mate;
	uint8_t stick = c->stick, buttons = 0;
	bool arm_reached = false, leads = false;
	int partner;

	/* (whether its last frame moved it: its place then, before it is kept for the next) */
	const bool moved = sx(self) != c->last_x || sy(self) != c->last_y;

	if (c->food && c->food_frames < 0xFFFFu)
		c->food_frames++;
	if (c->skip_frames && --c->skip_frames == 0u)
		c->food_skipped = 0u;

	/* (stuck: its place the same while it walks; a step up or down, then the other way, then a jump over what is in
	   its way, the way it was going) */
	if (c->stick && standing && !moved)
	{
		if (++c->still > 40u)
		{
			c->still = 0;
			if (c->stuck_tries >= 2u && c->level >= 3u)
			{
				c->stuck_tries = 0;
				c->air = 1u;
				c->air_way = c->stick & (CPU_LEFT | CPU_RIGHT);
				c->air_struck = true;
				c->last_x = (uint16_t)sx(self);
				c->last_y = (uint16_t)sy(self);
				log_move(seat, "jumps over what is in its way");
				return (uint8_t)(CPU_JUMP | c->air_way);
			}
			c->aside = 30u;
			c->aside_way = (sy(self) > 0x58) != (c->stuck_tries == 1u) ? CPU_DOWN : CPU_UP;
			c->stuck_tries++;
		}
	}
	else
	{
		c->still = 0;
		if (sx(self) != c->last_x)
			c->stuck_tries = 0;
	}
	c->last_x = (uint16_t)sx(self);
	c->last_y = (uint16_t)sy(self);

	if (c->strike_in)
		c->strike_in--;
	if (OBJECT(self)->routine == 4u)
	{
		/* (hit, held or down: presses, the stick one way and the other with attack, to break free) */
		c->stick = 0;
		c->air = 0;
		if (++c->shaken < l->shake)
			return 0;
		c->shaken = 0;
		c->shake_way ^= 1u;
		return c->shake_way ? (uint8_t)(CPU_LEFT | CPU_ATTACK) : CPU_RIGHT;
	}
	if ((partner = mod_team_partner(seat, &leads)) >= 0)
	{
		if (!c->teamed)
			log_move(seat, "teamed up");
		c->teamed = true;
		return teamed(seat, c, l, partner, leads);
	}
	c->teamed = false;
	if (c->air)
	{
		/* (in the air: jump held for the first frames (higher), the stick kept, and its blow on the way down, at the
		   jump's 20th frame: earlier, below 0x38 up, a turtle's blow in the air is the kick that rises again) */
		uint8_t out = c->air_way;

		if (++c->air > 4u && standing)
			c->air = 0;    /* (landed, or no jump began) */
		else
		{
			if (c->air < (their_jump(self) ? 30u : 12u))     /* (the other game's jump: held to its top) */
				out |= CPU_JUMP;
			if (!c->air_struck && c->air >= AIR_BLOW)
			{
				out |= CPU_ATTACK;
				c->air_struck = true;
			}
			if (c->air > 120u)
				c->air = 0;
			return out;
		}
	}
	if (l->spacing && standing && !c->strike_in)
	{
		/* (in a Foot soldier's reach, where it may start an attack: its own blow first when it is in reach and faced
		   (measured: better than stepping away), else a step off its line) */
		for (uint32_t object = OBJECT_ADDRESS(4); object < OBJECT_ADDRESS(40); object += 0x50u)
			if (foot_soldier(object) && on_screen(object) && in_reach_of(object, self, 1))
			{
				const int dx = sx(object) - sx(self);

				if (weapon < MOD_HELD_ANIMAL && abs(dx) <= half_width(object) + 30 && (dx < 0) == ((OBJECT(self)->flags & 0x40u) != 0u)
					&& abs(sy(object) - sy(self)) <= own_blow_depth(self) + OBJECT(object)->depth)
				{
					c->strike_in = (uint8_t)(l->strike + roll(c, l->strike / 3u + 1u));
					return CPU_ATTACK;
				}
				c->aside = 3u;
				c->aside_way = (uint8_t)((sy(self) >= sy(object) ? CPU_UP : CPU_DOWN) | (c->stick & (CPU_LEFT | CPU_RIGHT)));
				if (moved)
					c->still_spacing = 0;
				else if (c->still_spacing++ > 1u)
					c->aside_way ^= CPU_UP | CPU_DOWN;     /* (that way blocked, by a wall: the other) */
				return c->aside_way;
			}
	}
	if (l->sees && standing)
	{
		/* (a blow coming that would reach it: its own blow first, at the one who strikes, when that lands sooner;
		   else out of its way, in depth or across, the quicker) */
		uint32_t by = 0;
		uint8_t way = 0;
		int need = 0;
		const int until = blow_coming(self, l->sees, &by, &way, &need);

		if (until >= 0)
		{
			const int dx = sx(by) - sx(self);

			if (until > BLOW_OUT && !c->strike_in && weapon < MOD_HELD_ANIMAL && abs(dx) <= half_width(by) + 30
				&& abs(sy(by) - sy(self)) <= l->depth && (dx < 0) == ((OBJECT(self)->flags & 0x40u) != 0u))
			{
				c->strike_in = (uint8_t)(l->strike + roll(c, l->strike / 3u + 1u));
				return CPU_ATTACK;
			}
			if (need > until && g_jump_clears && l->jumps && weapon < MOD_HELD_ANIMAL)
			{
				c->air = 1u;
				c->air_way = 0u;
				c->air_struck = true;
				log_move(seat, "jumps over a blow");
				return CPU_JUMP;
			}
			if (c->aside_way != way || !c->aside)
				log_move(seat, "out of a blow's way");
			c->aside = (uint8_t)(need + 2 > 40 ? 40 : need + 2);
			c->aside_way = way;
			if (moved)
				c->still_aside = 0;
			else if (c->still_aside++ > 1u)
				c->aside_way = (way & (CPU_UP | CPU_DOWN)) ? (sx(by) <= sx(self) ? CPU_RIGHT : CPU_LEFT)
					: (sy(by) <= sy(self) ? CPU_UP : CPU_DOWN);    /* (that way is blocked: the other) */
			return c->aside_way;
		}
	}
	if (c->aside)
	{
		c->aside--;
		return (uint8_t)(c->aside_way | (c->stick & (CPU_LEFT | CPU_RIGHT)));
	}
	if (l->jumps && standing && weapon < MOD_HELD_ANIMAL && (danger = danger_near(self)) != 0u && coming_at(danger, self))
	{
		/* (a danger coming at it across the floor: over it, straight up) */
		c->air = 1u;
		c->air_way = 0u;
		c->air_struck = true;
		log_move(seat, "jumps over a danger");
		return CPU_JUMP;
	}
	if (l->dodges && standing && (danger = danger_near(self)) != 0u)
	{
		/* (a danger: away from it, in depth, and across) */
		c->aside = 10u;
		c->aside_way = (uint8_t)((sy(danger) <= sy(self) ? CPU_UP : CPU_DOWN) | (sx(danger) <= sx(self) ? CPU_RIGHT : CPU_LEFT));
		return c->aside_way;
	}
	if (l->dodges && standing && (pinched(self) || (!l->sees && striker_near(self) && roll(c, 100) < 30u)))
	{
		c->aside = 14u;
		c->aside_way = sy(self) > 0x58 ? CPU_DOWN : CPU_UP;
		return c->aside_way;
	}
	if (c->wait)
	{
		c->wait--;
		enemy = 0;
	}
	else
	{
		c->wait = (uint8_t)(l->think + roll(c, l->think / 2u + 1u));
		if (roll(c, 100) < l->idle)
		{
			c->stick = 0;
			return 0;
		}
		if (l->whiffs && standing && roll(c, 100) < l->whiffs)
		{
			c->stick = 0;
			c->strike_in = (uint8_t)l->strike;
			return CPU_ATTACK;    /* (a swing at the air) */
		}
		food = 0u;
		if (l->hungry && PLAYER(SEAT_RECORD(seat))->health_bars < FULL_BARS && PLAYER(SEAT_RECORD(seat))->health_bars <= l->hungry
			&& (food = mod_pickup_food_lying(self)) == 0u)
			food = pizza_lying(self);
		if (food && food == c->food_skipped)
			food = 0u;      /* (food it could not get to, let be a while) */
		if (food != c->food)
		{
			c->food = food;
			c->food_frames = 0u;
			if (food && getenv("TMNT_CPU_LOG"))
				fprintf(stderr, "cpu %u frame %u: goes for food (%u bars)\n", seat + 1u, (unsigned)frame_count,
					PLAYER(SEAT_RECORD(seat))->health_bars);
		}
		else if (food && c->food_frames > FOOD_GIVE_UP)
		{
			log_move(seat, "lets food it cannot get to be");
			c->food_skipped = food;
			c->skip_frames = FOOD_SKIP;
			c->food = 0u;
			food = 0u;
		}
		if (!food && l->arms && weapon == 0u)
			arm = mod_pickup_weapon_lying(self, NULL);
		enemy = food ? 0u : pick_enemy(seat, l, player);
		if (arm && enemy && abs(sx(enemy) - sx(self)) + 2 * abs(sy(enemy) - sy(self)) < 56)
			arm = 0u;    /* (an enemy at hand first) */
		if (arm && abs(sx(arm) - sx(self)) + 2 * abs(sy(arm) - sy(self)) > 240)
			arm = 0u;
		c->target = enemy;
		c->may_jump = enemy && !arm && roll(c, 100) < l->jumps;
		mate = !food && !arm && !enemy && l->teams ? team_mate(seat) : 0u;
		if (mate && !c->seeking)
			log_move(seat, "goes to team up");
		c->seeking = mate != 0u;
		if (food)
			stick = toward(self, sx(food), sy(food), 3, 2);
		else if (arm)
			stick = toward(self, sx(arm), sy(arm), 3, 2);
		else if (enemy)
		{
			/* (a blow's length off its side it stands on, at its depth; from afar with the slingshot or a thing; a
			   Foot soldier, with spacing, a little above or below its line, past the depth it attacks within) */
			const int off = ranged ? 72 : half_width(enemy) + 16;
			const int side = sx(self) < sx(enemy) ? -1 : 1;

			if (l->spacing && !ranged && foot_soldier(enemy) && foot_reach_y(enemy) + 2 <= own_blow_depth(self) + OBJECT(enemy)->depth)
			{
				const int above = sy(self) >= sy(enemy) ? 1 : -1;

				stick = toward(self, sx(enemy) + side * off, sy(enemy) + above * (foot_reach_y(enemy) + 2), 6, 0);
			}
			else
				stick = toward(self, sx(enemy) + side * off, sy(enemy), ranged ? 24 : 6, ranged ? 2 : l->depth / 2);
		}
		else if (mate)
			stick = toward(self, sx(mate) + (sx(self) < sx(mate) ? -18 : 18), sy(mate), 6, 3);    /* (beside it, then still) */
		else if (l->leads || !player)
			stick = toward(self, WALK_RIGHT + 8, sy(self), 4, 0);    /* (on: to the right edge, where the screen moves) */
		else
		{
			const int behind = sx(player) - 36 < WALK_LEFT ? WALK_LEFT : sx(player) - 36;

			stick = toward(self, rightmost && sx(rightmost) >= WALK_RIGHT - 8 ? sx(rightmost) - 24 : behind, sy(player),
				20, 12);
		}
		c->stick = stick;
	}

	/* (food it goes for in reach, with the Japanese set's FOOD BY BUTTON: taken with a press of attack) */
	if (mod_japanese(MOD_SIMPSONS_JAPANESE_FOOD_BY_BUTTON) && c->food && standing && !c->strike_in
		&& mod_pickup_food_reached(self))
	{
		c->strike_in = 6u;
		log_move(seat, "takes food with a press");
		return (uint8_t)(stick | CPU_ATTACK);
	}

	/* (a weapon in reach, nothing in hand: taken with a press of attack) */
	if (l->arms && weapon == 0u && standing && !c->strike_in && mod_pickup_weapon_lying(self, &arm_reached) && arm_reached)
	{
		c->strike_in = 6u;
		log_move(seat, "takes a weapon");
		return (uint8_t)(stick | CPU_ATTACK);
	}

	/* (a jump kick: the enemy it goes for a jump's length ahead, at its depth, faced, and nothing in hand) */
	if (c->may_jump && standing && weapon == 0u && c->target && (OBJECT(c->target)->flags & 3u) == 3u && on_screen(c->target)
		&& !(l->careful && blow_coming(self, 48, &(uint32_t){ 0 }, &(uint8_t){ 0 }, &(int){ 0 }) >= 0))
	{
		const int dx = sx(c->target) - sx(self), reach = half_width(c->target);

		bool alone = true;    /* (and the enemy alone: among others, its landing is theirs to strike) */

		for (uint32_t object = OBJECT_ADDRESS(4); object < OBJECT_ADDRESS(40); object += 0x50u)
				if (object != c->target && (OBJECT(object)->flags & 3u) == 3u && mod_cpu_target(object) == 1
					&& abs(sx(object) - sx(c->target)) < 110 && abs(sy(object) - sy(c->target)) < 40)
					alone = false;
		if (alone && abs(sy(c->target) - sy(self)) <= l->depth && abs(dx) >= reach + 34 && abs(dx) <= reach + 64
			&& (dx < 0) == ((OBJECT(self)->flags & 0x40u) != 0u))
		{
			c->may_jump = false;
			c->air = 1u;
			c->air_way = dx < 0 ? CPU_LEFT : CPU_RIGHT;
			c->air_struck = false;
			log_move(seat, "jump kick");
			return (uint8_t)(CPU_JUMP | c->air_way);
		}
	}

	/* (striking: of the enemies at its depth within a blow's length, either side, the nearest, one swinging at it
	   counting as nearer; faced first; with the slingshot or a thing carried, those at its depth across the screen) */
	{
		uint32_t best = 0;
		int best_dx = 0, best_score = 0x7FFF;

		for (uint32_t object = OBJECT_ADDRESS(4); object < OBJECT_ADDRESS(40) && standing; object += 0x50u)
		{
			int dx, dy, score;

			if ((OBJECT(object)->flags & 3u) != 3u || !mod_cpu_target(object) || !on_screen(object))
				continue;
			dx = sx(object) - sx(self);
			dy = sy(object) - sy(self);
			if (abs(dy) > (ranged ? 6 : l->spacing ? own_blow_depth(self) + mod_blow_depth(object) : l->depth) || abs(dx) > (ranged ? 200 : half_width(object) + 30))
				continue;
			score = abs(dx) - ((OBJECT(object)->flags & 4u) ? 24 : 0) + (mod_cpu_target(object) == 2 ? 200 : 0);
			if (score < best_score)
			{
				best = object;
				best_dx = dx;
				best_score = score;
			}
		}
		if (best)
		{
			if ((best_dx < 0) != ((OBJECT(self)->flags & 0x40u) != 0u))
				stick = best_dx < 0 ? CPU_LEFT : CPU_RIGHT;    /* (turns to it) */
			else
			{
				stick &= (uint8_t)~(CPU_LEFT | CPU_RIGHT);     /* (stands, and strikes at its pace) */
				if (!c->strike_in)
				{
					buttons |= CPU_ATTACK;
					/* (the special attack: jump and attack together, nothing in hand, its health not low; at a boss
					   its level's share of its blows, at another enemy seldom, a careful level only with enemies
					   close on both its sides; and a careful one with no blow coming) */
					const bool at_boss = boss(best);
					const unsigned share = at_boss ? l->specials : !l->careful || pinched(self) ? l->specials_any : 0u;

					if (weapon == 0u && mod_cpu_target(best) == 1 && PLAYER(SEAT_RECORD(seat))->health_bars > 3u && share
						&& roll(c, 100) < share && !(l->careful && blow_coming(self, 40, &(uint32_t){ 0 }, &(uint8_t){ 0 }, &(int){ 0 }) >= 0))
					{
						buttons |= CPU_JUMP;
						log_move(seat, at_boss ? "special attack at a boss" : "special attack");
					}
					c->strike_in = (uint8_t)(l->strike + roll(c, l->strike / 3u + 1u));
				}
			}
		}
	}
	return (uint8_t)(stick | buttons);
}

/* every frame, after the board's controls are read: the CPU seats' own */
void mod_cpu_inputs(void)
{
	if (!g_env_read)
		read_env();
	if (game_on == 0u)
	{
		if (g_game_was)
			for (unsigned seat = 0; seat < SEATS; seat++)
			{
				g_cpu[seat].been_in = false;
				g_cpu[seat].cool = 0;
			}
		g_game_was = 0;
		return;
	}
	g_game_was = 1;
	for (unsigned seat = 0; seat < SEATS; seat++)
	{
		cpu_seat *c = &g_cpu[seat];
		const uint32_t bank = SEAT_BANK_OF(seat);
		const uint32_t inputs = player_inputs_ADDRESS + bank + (seat & 3u);
		const uint32_t record = SEAT_RECORD(seat);
		uint8_t made;

		if (getenv("TMNT_CPU_LOG") && frame_count % 60u == 0u && (players_in_play & (1u << seat)) != 0u)
		{
			const uint32_t self = SEAT_OBJECT(seat);

			fprintf(stderr, "cpu %u frame %u: level %u at %d,%d routine %u bars %u lives %x score %x, inputs %02x\n",
				seat + 1u, (unsigned)frame_count, c->level, sx(self), sy(self), OBJECT(self)->routine,
				PLAYER(record)->health_bars, PLAYER(record)->lives, (unsigned)PLAYER(record)->score, RAM8(inputs));
		}
		if (!c->level)
			continue;
		if ((players_in_play & (1u << seat)) == 0u)
		{
			/* (out: in at once the first time, after three minutes once its lives are spent; a player still in) */
			if (PLAYER(record)->lives == 0u && (players_joining & (1u << seat)) == 0u)
			{
				if (c->been_in && c->cool < COOL_DOWN)
					c->cool++;
				if ((!c->been_in || c->cool >= COOL_DOWN) && a_player_in_play()
					&& (!c->been_in || !g_may_return || g_may_return(seat)))
				{
					PLAYER(record)->lives = lives_per_credit ? lives_per_credit : 3u;
					c->cool = 0;
				}
			}
			if (PLAYER(record)->lives != 0u && (players_joining & (1u << seat)) == 0u)
			{
				/* (a press of attack, as a player joining: alternate frames) */
				made = (RAM8(player_inputs_last_frame_ADDRESS + bank + (seat & 3u)) & CPU_ATTACK) ? 0u : CPU_ATTACK;
				RAM8(inputs) = made;
				RAM8(player_presses_ADDRESS + bank + (seat & 3u)) =
					made & (uint8_t)~RAM8(player_inputs_last_frame_ADDRESS + bank + (seat & 3u));
			}
			continue;
		}
		c->been_in = true;
		c->cool = 0;
		made = play(seat, c);
		if (PLAYER(record)->health_bars < c->bars_were)
		{
			const uint32_t self = SEAT_OBJECT(seat), near = nearest_object(self);

			learn_danger(self);
			if (getenv("TMNT_CPU_LOG"))
				fprintf(stderr, "cpu %u frame %u: hurt to %u bars at %d,%d; nearest object %u kind %02x flags %02x at %+d,%+d\n",
					seat + 1u, (unsigned)frame_count, PLAYER(record)->health_bars, sx(self), sy(self),
					near ? (unsigned)((near - OBJECT_ADDRESS(0)) / 0x50u) : 0u, near ? OBJECT(near)->kind : 0u,
					near ? OBJECT(near)->flags : 0u, near ? sx(near) - sx(self) : 0, near ? sy(near) - sy(self) : 0);
		}
		c->bars_were = PLAYER(record)->health_bars;
		RAM8(inputs) = made;
		RAM8(player_presses_ADDRESS + bank + (seat & 3u)) =
			made & (uint8_t)~RAM8(player_inputs_last_frame_ADDRESS + bank + (seat & 3u));
	}
}
