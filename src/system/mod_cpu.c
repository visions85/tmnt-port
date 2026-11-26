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
   - Hurt (its bars low), at a middling level or higher, it goes for food lying on the screen.
   - With no enemy to beat it follows the players, a little behind the nearest; a high level (or one left alone)
     walks on to the screen's right edge, where the screen moves on.
   - A low level now and then stands about, and thinks again later; a high one thinks every frame or two.
   - Stuck (its place the same for a while as it walks), it steps up or down out of the way.
   - With no lives left it is out for three minutes; then, a player of the players' still in play, it comes back in
     with a credit's lives (free), pressing attack as a player joining does. A CPU seat that has not been in the game
     comes in at once, the same way (TMNT Arcade and the runners: the console's choice joins it by itself).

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
} cpu_level;

static const cpu_level k_levels[9] = {
	{ 0 },
	{ 26, 40, 45, 48, 10, 0, 0, 0, 16 },
	{ 20, 32, 35, 64, 9, 0, 0, 0, 12 },
	{ 16, 26, 25, 88, 8, 0, 0, 3, 10 },
	{ 12, 20, 15, 120, 7, 0, 0, 4, 8 },
	{ 8, 15, 8, 170, 6, 1, 0, 4, 6 },
	{ 6, 12, 4, 230, 5, 1, 1, 5, 4 },
	{ 4, 10, 0, 320, 4, 1, 1, 6, 3 },
	{ 2, 8, 0, 999, 4, 1, 1, 7, 2 },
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
	uint32_t random;
} cpu_seat;

static cpu_seat g_cpu[SEATS];
static uint8_t g_danger[128 / 8];  /* kinds of object (not enemies) that have hurt a CPU player: kept clear of */
static bool g_env_read;
static uint8_t g_game_was;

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

/* its controls for this frame, in play */
static uint8_t play(unsigned seat, cpu_seat *c)
{
	const cpu_level *l = &k_levels[c->level];
	const uint32_t self = SEAT_OBJECT(seat);
	const bool standing = OBJECT(self)->routine <= 1u;
	uint32_t rightmost = 0, player = nearest_player(seat, &rightmost), enemy, food, danger;
	uint8_t stick = c->stick, buttons = 0;

	/* (stuck: its place the same while it walks) */
	if (c->stick && standing && sx(self) == c->last_x && sy(self) == c->last_y)
	{
		if (++c->still > 40u)
		{
			c->aside = 30u;
			c->aside_way = sy(self) > 0x58 ? CPU_DOWN : CPU_UP;
			c->still = 0;
		}
	}
	else
		c->still = 0;
	c->last_x = (uint16_t)sx(self);
	c->last_y = (uint16_t)sy(self);

	if (c->strike_in)
		c->strike_in--;
	if (OBJECT(self)->routine == 4u)
	{
		/* (hit, held or down: presses, the stick one way and the other with attack, to break free) */
		c->stick = 0;
		if (++c->shaken < l->shake)
			return 0;
		c->shaken = 0;
		c->shake_way ^= 1u;
		return c->shake_way ? (uint8_t)(CPU_LEFT | CPU_ATTACK) : CPU_RIGHT;
	}
	if (c->aside)
	{
		c->aside--;
		return (uint8_t)(c->aside_way | (c->stick & (CPU_LEFT | CPU_RIGHT)));
	}
	if (l->dodges && standing && (danger = danger_near(self)) != 0u)
	{
		/* (a danger: away from it, in depth, and across) */
		c->aside = 10u;
		c->aside_way = (uint8_t)((sy(danger) <= sy(self) ? CPU_UP : CPU_DOWN) | (sx(danger) <= sx(self) ? CPU_RIGHT : CPU_LEFT));
		return c->aside_way;
	}
	if (l->dodges && standing && (pinched(self) || (striker_near(self) && roll(c, 100) < 30u)))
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
		food = l->hungry && PLAYER(SEAT_RECORD(seat))->health_bars <= l->hungry ? mod_pickup_food_lying(self) : 0u;
		enemy = food ? 0u : pick_enemy(seat, l, player);
		if (food)
			stick = toward(self, sx(food), sy(food), 3, 2);
		else if (enemy)
		{
			/* (a blow's length off its side it stands on, at its depth) */
			const int off = half_width(enemy) + 16;
			const int side = sx(self) < sx(enemy) ? -1 : 1;

			stick = toward(self, sx(enemy) + side * off, sy(enemy), 6, l->depth / 2);
		}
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

	/* (striking: of the enemies at its depth within a blow's length, either side, the nearest, one swinging at it
	   counting as nearer; faced first) */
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
			if (abs(dy) > l->depth || abs(dx) > half_width(object) + 30)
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
				if ((!c->been_in || c->cool >= COOL_DOWN) && a_player_in_play())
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
