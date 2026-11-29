/**
 *    Name:        mod_pickups.c
 *    Description: MOD: the other game's things to pick up: its food, and its three weapons for the extra characters
 *
 *    What a thing is, how it looks, what a food gives and how the ones that jump out of things there fall come
 *    from that game's data (assets/simpsons/data.bin, the pickups' block: mod/tools/build_simpsons.py,
 *    pickups_block). As there:
 *      Taking a thing, an extra character stops and shows that it has it.
 *      food    is eaten by the player that touches it: its life goes up by what the food gives, of a life of 40
 *              there, of 10 bars here. The food that jumps out bounces three times, lower each time, lies 64
 *              frames and is gone; the other lies until it is eaten.
 *      a weapon (the mop, the hammer, the slingshot) is taken by a player that touches it and presses attack with
 *              nothing in hand. Its attacks are the weapon's swing, a blow twice as hard as the bare-handed one,
 *              or the slingshot's shot, whose pellet flies straight ahead at 10 a frame until it hits an enemy
 *              or leaves the screen. The slingshot has 20 shots; the mop and the hammer last, through blows too,
 *              until the player throws them away (jump and attack together): the weapon flies ahead at 3 a
 *              frame and hits as hard as a swing. A new stage starts without them. A turtle takes the slingshot
 *              and, where its pictures with them were made (mod/tools/build_simpsons.py, turtle_weapon_block),
 *              the mop, which it holds, swings and shoots with in its pictures; it never takes the hammer, which
 *              it has none with. Without them it takes only the slingshot, which shows nothing in its hand and
 *              shoots with its own attack. With turtles alone in the game only the weapons they take come; a
 *              turtle drops its weapon (jump and attack together), having no throw of one. What is carried
 *              over the head (an animal, a thing of a scene's: objects/mod_goon.c) a turtle carries and throws
 *              too, walking and attacking as it always does.
 *    Where they come from is this mod's: the turtle game's stages have no places for them, so a beaten enemy
 *    leaves one now and then (mod_enemy_beaten), jumping out as food does there; and the things that lie in that
 *    game's stages, or are brought in there, lie in the turtle game's too, in the order that game's stages have
 *    them, one each 480 pixels the screen moves on (mod_things_placed).
 */
#include "game.h"

/* OPTIONS > MOD > JAPANESE FEATURES' switch on for the stage (runtime/src/mod_japanese.c): the Japanese set's way */
#define JAPANESE(feature) mod_japanese(MOD_SIMPSONS_JAPANESE_##feature)
/* (a swing's blow there to a bare-handed one's: twice, or three times with the Japanese set's harder weapons) */
#define SWING_TIMES (JAPANESE(WEAPON_DAMAGE) ? 3u : 2u)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PICKUP_KIND 0x7Du       /* a kind none of the game's tables has: run_objects hands it here (by mod_goon_run) */
#define LYING_AT_MOST 3u        /* things lying at a time */

enum { FALLING = 1, LYING = 2, TAKEN = 3, GOING = 4, FLYING = 5, COMING = 6 };  /* its routines */
/* what it is: a food's number; a weapon's (0-2) with WEAPON; the pellet; a weapon thrown away, flying (both, and its number) */
enum { WEAPON = 0x40, PELLET = 0x80 };

typedef struct
{
	uint8_t what;
	uint8_t bounces;        /* left */
	uint8_t shooter;        /* the pellet's: the player that shot it */
	uint16_t timer;
	uint64_t seen;          /* the frame it last ran, plus one */
} pickup;

static pickup g_pickups[64];
static uint8_t g_shot_in[SEATS];    /* frames until the player's slingshot shoots (0: no shot coming) */
static uint8_t g_strike_in[SEATS];  /* frames until the player's hammer comes to its swing's hit frame, where it sounds */
static uint8_t g_thrown_in[SEATS];  /* frames until the weapon the player throws away leaves its hand, and which */
static uint8_t g_thrown[SEATS];
static uint8_t g_taking[SEATS];     /* the attack the player starts is its taking of a weapon: no use of it */

static pickup *pickup_of(uint32_t object)
{
	return &g_pickups[((object - OBJECT_ADDRESS(0)) / 0x50u) & 63u];
}

static bool logging(void)
{
	return getenv("TMNT_PICKUPS_LOG") != NULL;
}

/* ---- the block ---- */

static unsigned foods(void)             /* (those that lie where they are put, then those that jump out) */
{
	return DATA32(mod_pickups_block());
}

static unsigned jumping_foods(void)
{
	return DATA32(mod_pickups_block() + 4u);
}

static uint32_t record(unsigned what)   /* its animations lying and taken, then what a food gives or a weapon's uses */
{
	return what & WEAPON ? mod_pickups_block() + MOD_PICKUPS_WEAPONS + 16u * (what & 3u)
		: mod_pickups_block() + MOD_PICKUPS_FOODS + 12u * what;
}

/* its animation lying, or taken; the Japanese set's own food (the strongbox's, MOD_JAPANESE_FOOD) has its pictures in
   the block of the type MOD_JAPANESE_FOOD_TYPE (mod/tools/simpjapan.py), its looks 1 and 2 */
static uint32_t animation_of(unsigned what, unsigned taken)
{
	if (what == MOD_JAPANESE_FOOD)
		return DATA32(mod_goon_block_of(MOD_JAPANESE_FOOD_TYPE) + 4u + 4u * (1u + taken));
	return DATA32(record(what) + 4u * taken);
}

/* what a food gives of a life of 40; the Japanese set's own as its pickups count it, by its food 0B's kind of hit */
static unsigned gives_of(unsigned what)
{
	if (what == MOD_JAPANESE_FOOD)
		return mod_japanese_byte("pickup_vitality", (mod_japanese_byte("food_hit_kinds", 0x0Bu, 0xF9u) + 7u) & 0xFFu, 16u);
	return DATA32(record(what) + 8u);
}

/* ---- the players ---- */

static bool in_play(unsigned player)
{
	return (players_in_play & (1u << player)) != 0u && OBJECT(SEAT_OBJECT(player))->flags != 0u;
}

static void turtle_stands_again(uint32_t turtle);

/* whether a turtle takes the weapon (a weapon's 'what': 0 the mop, 1 the hammer, 2 the slingshot): the slingshot,
   whose pellet is a thing of its own, and one the turtles have pictures with in hand */
static bool turtle_takes(unsigned weapon)
{
	return weapon == 2u || mod_turtle_weapon_pictures(6u + weapon);
}

static bool extra_character_in_play(void)
{
	for (unsigned player = 0; player < SEATS; player++)
		if (in_play(player) && mod_player_character[player] >= 4u)
			return true;
	return false;
}

/* ---- starting one ---- */

/* a free object for it, away from the enemies' own: in the fourth group, else the second */
static uint32_t free_object(void)
{
	uint32_t object = 0, free = 0;

	take_free_object_in_group(3u, &object, &free);
	if (!free)
		take_free_object_in_group(1u, &object, &free);
	return free ? object : 0u;
}

static uint32_t start(uint32_t at, unsigned what, unsigned routine)
{
	const uint32_t object = free_object();
	pickup *p;

	if (object == 0u)
		return 0u;
	memset(OBJECT(object), 0, 0x50u);
	OBJECT(object)->kind = PICKUP_KIND;
	OBJECT(object)->routine = (uint8_t)routine;
	OBJECT(object)->flags = 0x80u;
	OBJECT(object)->colour = 0xFFu;
	OBJECT(object)->depth = 4u;
	OBJECT(object)->shadow = common_shadow_ADDRESS;
	if (is_seat_object(at))
	{
		/* (from a player: its place on the screen as a place in the area, as the engine works one out from the
		   other for an object that is no player; a player's own place in the area is kept another way) */
		OBJECT(object)->x = (uint32_t)(((int32_t)(int16_t)OBJECT(at)->screen_x - 0x1A0) * 256) + (spawn_x & ~0xFFu);
		OBJECT(object)->y = (uint32_t)(((int32_t)(int16_t)OBJECT(at)->screen_y - 0x100) * 256) + (spawn_y & ~0xFFu);
	}
	else
	{
		OBJECT(object)->x = OBJECT(at)->x;
		OBJECT(object)->y = OBJECT(at)->y;
	}
	OBJECT(object)->screen_x = OBJECT(at)->screen_x;        /* (until the engine works them out, the next frame) */
	OBJECT(object)->screen_y = OBJECT(at)->screen_y;
	OBJECT(object)->floor_height = OBJECT(at)->floor_height;
	if (mod_raised_floors())        /* (Springfield Butte's, Channel 6's: the raised floor under it, an enemy knocked
	                                   down there being at 0) */
	{
		const int cell = mod_simpsons_floor_under(object);

		if (cell > 0 && cell != 0xFF && 8 * cell > OBJECT(object)->floor_height)
			OBJECT(object)->floor_height = (uint8_t)(8 * cell);
	}
	OBJECT(object)->height = (uint16_t)((uint16_t)OBJECT(object)->floor_height << 8);
	p = pickup_of(object);
	memset(p, 0, sizeof(*p));
	p->what = (uint8_t)what;
	p->seen = tmnt_board.frame + 1u;
	set_animation(0u, object, what == PELLET ? DATA32(mod_pickups_block() + MOD_PICKUPS_PELLET) : animation_of(what & ~(unsigned)PELLET, 0u));
	return object;
}

static unsigned lying(void)
{
	unsigned count = 0;

	for (unsigned number = 0; number < 64u; number++)
		count += g_pickups[number].seen != 0u && tmnt_board.frame + 1u - g_pickups[number].seen <= 1u
			&& !(g_pickups[number].what & PELLET);
	return count;
}

/* An enemy is beaten, where 'object' is: one in four leaves a thing, while fewer than three lie. Of those, with an
   extra character in the game one in three is a weapon; the rest are food, three in four the food that jumps out.
   (For tests, TMNT_PICKUPS names the one thing every beaten enemy leaves: a food's number, or 64 to 66 for the mop,
   the hammer and the slingshot; 63 the Japanese set's own food, the strongbox's.) */
/* a food jumps out of a thing of the stage's that is hit (the other game's tree, the girl's burger): one of those that
   jump out at random, or the one named (mod_food_jumps_out_as: 0 the apple, 1 the orange) */
static void food_jumps_out(uint32_t object, int which)
{
	const uint32_t hitter = 0x60000u | OBJECT(object)->attacker;
	uint32_t made;

	if (mod_pickups_block() == 0u || jumping_foods() == 0u || lying() >= LYING_AT_MOST + 2u)
		return;
	if ((made = start(object, foods() + (which >= 0 && (unsigned)which < jumping_foods() ? (unsigned)which
		: (unsigned)random_below((uint16_t)jumping_foods(), object)), FALLING)) == 0u)
		return;
	OBJECT(made)->height = (uint16_t)(OBJECT(made)->height + 0x2000u);
	OBJECT(made)->height_speed = (int16_t)DATA32(mod_pickups_block() + 16u);
	OBJECT(made)->x_speed = (int16_t)DATA32(mod_pickups_block() + 12u);
	if (is_seat_object(hitter) && (int16_t)OBJECT(hitter)->screen_x > (int16_t)OBJECT(object)->screen_x)
		OBJECT(made)->x_speed = (int16_t)-OBJECT(made)->x_speed;
	pickup_of(made)->bounces = 3u;
	if (logging())
		fprintf(stderr, "pickup %u frame %llu: food %u jumps out of object %u\n", (unsigned)((made - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame, pickup_of(made)->what, (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u));
}

void mod_food_jumps_out(uint32_t object)
{
	food_jumps_out(object, -1);
}

void mod_food_jumps_out_as(uint32_t object, unsigned which)
{
	food_jumps_out(object, (int)which);
}

void mod_enemy_beaten(uint32_t object)
{
	const char *forced = getenv("TMNT_PICKUPS");
	const uint32_t hitter = 0x60000u | OBJECT(object)->attacker;
	uint32_t made;
	unsigned what;

	if (mod_pickups_block() == 0u || lying() >= LYING_AT_MOST)
		return;
	if (forced)
		what = (unsigned)atoi(forced);
	else
	{
		if (random_below(4u, object) != 0u)
			return;
		/* (a weapon one time in three; with only turtles in the game, one they can take: the slingshot, or the mop
		   where they have pictures with it) */
		if (random_below(3u, object) == 0u)
			what = WEAPON | (extra_character_in_play() ? (unsigned)random_below(3u, object)
				: turtle_takes(0u) && random_below(2u, object) == 0u ? 0u : 2u);
		else if (random_below(4u, object) == 0u)
			what = (unsigned)random_below((uint16_t)foods(), object);
		else
			what = foods() + (unsigned)random_below((uint16_t)jumping_foods(), object);
	}
	/* (TMNT_PICKUPS=63 the Japanese set's own food, MOD_JAPANESE_FOOD, where its pictures are) */
	if (what & WEAPON ? (what & 3u) > 2u || (!extra_character_in_play() && !turtle_takes(what & 3u))
		: what >= foods() + jumping_foods() && !(what == MOD_JAPANESE_FOOD && mod_goon_block_of(MOD_JAPANESE_FOOD_TYPE) != 0u))
		return;
	if ((made = start(object, what, FALLING)) == 0u)
		return;
	/* (as food jumps out there: up, and across away from what knocked it out; three bounces) */
	OBJECT(made)->height_speed = (int16_t)DATA32(mod_pickups_block() + 16u);
	OBJECT(made)->x_speed = (int16_t)DATA32(mod_pickups_block() + 12u);
	if (is_seat_object(hitter) && (int16_t)OBJECT(hitter)->screen_x > (int16_t)OBJECT(object)->screen_x)
		OBJECT(made)->x_speed = (int16_t)-OBJECT(made)->x_speed;
	pickup_of(made)->bounces = 3u;
	if (logging())
		fprintf(stderr, "pickup %u frame %llu: thing %02x jumps out\n", (unsigned)((made - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame, what);
}

/* ---- the things that lie in the stages ---- */

/* What lies in the other game's stages, or is brought in by a passer-by there, in the order its stages have them
   (its spawn lists: objects of list 1 types FC, the thing lying, 27, the food lying, and F9, the one who brings a
   thing): the hammer; the slingshot; a plate, a hot dog, the slingshot; the slingshot; the mop, a plate, the hammer,
   a burger, the slingshot. The hot dog and the burger come there only from level 3 (the players less one, and the
   difficulty setting), here from the turtle game's difficulty 4 (the setting, and the players). */
enum { PLACE_EVERY = 480, PLACE_LEVEL = 4 };
static const struct { uint8_t what, level; } k_placed[] = {
	{ WEAPON | 1u, 0 }, { WEAPON | 2u, 0 }, { 3u, 0 }, { 1u, PLACE_LEVEL }, { WEAPON | 2u, 0 }, { WEAPON | 2u, 0 },
	{ WEAPON | 0u, 0 }, { 2u, 0 }, { WEAPON | 1u, 0 }, { 0u, PLACE_LEVEL }, { WEAPON | 2u, 0 } };

/* The next of them, for the players in the game (the mop and the hammer only with an extra character in it, as a
   beaten enemy's); NOTHING when there is none. */
enum { NOTHING = 0xFFu };

static unsigned next_placed(unsigned *turn)
{
	for (unsigned tries = 0; tries < sizeof(k_placed) / sizeof(k_placed[0]); tries++)
	{
		const unsigned at = (*turn)++ % (sizeof(k_placed) / sizeof(k_placed[0]));
		const unsigned what = k_placed[at].what;

		if (difficulty < k_placed[at].level || (what & WEAPON && (what & 3u) != 2u && !extra_character_in_play()))
			continue;
		return what;
	}
	return NOTHING;
}

/* Every frame of an area of the turtle game's (objects/spawns.c, beside the other game's enemies): once the screen
   has moved on 480 pixels since the last, the next thing is put just past the side it moves toward (as the other
   game's list puts one 48 pixels past the screen's side, lying), at the depth of a player in play and on its floor;
   it lies there, and comes in as the screen does (COMING). None in the demo, none while three things lie, none once
   the area's own list is through (its end, its boss), and none where the screen moves on by itself (the highway).
   For tests, TMNT_NO_PLACED=1 leaves them out. */
void mod_things_placed(int list_through)
{
	static uint64_t last_frame, rushing;
	static uint32_t moved, x_before, y_before;
	static int heading;
	static unsigned turn, placed;
	static uint8_t game_before;
	unsigned seats[SEATS], playing = 0, what, player;
	int x_step, y_step, screen_x;
	uint32_t made;

	if (mod_pickups_block() == 0u || getenv("TMNT_NO_PLACED"))
		return;
	if (game_on != 0u && game_before == 0u)         /* (a new game: the first of them again) */
		turn = 0u;
	game_before = game_on;
	if (tmnt_board.frame > last_frame + 60u)        /* (an area starts) */
	{
		moved = 0u;
		x_before = spawn_x;
		y_before = spawn_y;
		heading = 0;
	}
	last_frame = tmnt_board.frame;
	x_step = (int)(int32_t)(spawn_x - x_before);
	y_step = (int)(int32_t)(spawn_y - y_before);
	x_before = spawn_x;
	y_before = spawn_y;
	if (abs(x_step) < 0x2000 && abs(y_step) < 0x2000)       /* (not a jump to another part) */
	{
		moved += (uint32_t)(abs(x_step) + abs(y_step));
		if (x_step != 0)
			heading = x_step > 0 ? 1 : -1;
		if (abs(x_step) + abs(y_step) > 0x300)
			rushing = tmnt_board.frame;
	}
	if (game_on == 0u || list_through || (rushing != 0u && tmnt_board.frame < rushing + 120u))
	{
		moved = 0u;
		return;
	}
	if (moved < (uint32_t)PLACE_EVERY << 8 || lying() >= LYING_AT_MOST)
		return;
	for (unsigned seat = 0; seat < SEATS; seat++)
		if (in_play(seat) && OBJECT(SEAT_OBJECT(seat))->routine != 4u)
			seats[playing++] = seat;
	if (playing == 0u)
		return;
	moved = 0u;
	if ((what = next_placed(&turn)) == NOTHING)
		return;
	player = seats[placed++ % playing];
	screen_x = heading < 0 ? MOD_SCREEN_LEFT - 24 : MOD_SCREEN_RIGHT + 24;
	if ((made = start(SEAT_OBJECT(player), what, COMING)) == 0u)
		return;
	OBJECT(made)->x += (uint32_t)((screen_x - (int16_t)OBJECT(SEAT_OBJECT(player))->screen_x) * 256);
	OBJECT(made)->screen_x = (uint16_t)screen_x;
	OBJECT(made)->height = (uint16_t)((uint16_t)OBJECT(SEAT_OBJECT(player))->floor_height << 8);
	pickup_of(made)->timer = 0u;
	if (logging())
		fprintf(stderr, "pickup %u frame %llu: thing %02x placed past the %s side, at player %u's depth\n",
			(unsigned)((made - OBJECT_ADDRESS(0)) / 0x50u), (unsigned long long)tmnt_board.frame, what,
			heading < 0 ? "left" : "right", player);
}

/* A placed thing as it comes on the screen: where there is no floor under it (a wall, a ledge's edge, a floor of
   another height), the nearest depth that has one, 8 pixels at a time and 32 at most, or it is gone. */
static bool floor_found(uint32_t object)
{
	static const int8_t k_tries[] = { 0, -8, 8, -16, 16, -24, 24, -32, 32 };
	const uint32_t y = OBJECT(object)->y;
	const uint16_t screen_y = OBJECT(object)->screen_y;

	for (unsigned at = 0; at < sizeof(k_tries); at++)
	{
		OBJECT(object)->y = y + (uint32_t)(k_tries[at] * 256);
		OBJECT(object)->screen_y = (uint16_t)(screen_y + k_tries[at]);
		read_floor_cells_on_screen(object);
		if (floor_cell == 1u)
			return true;
	}
	OBJECT(object)->y = y;
	OBJECT(object)->screen_y = screen_y;
	return false;
}

/* ---- taking one ---- */

static void taken(uint32_t object, pickup *p, unsigned player)
{
	const uint32_t turtle = SEAT_OBJECT(player);
	uint8_t sound = 0x19u;          /* (the turtle game's sound of the pizza taken) */

	if (p->what & WEAPON)
	{
		mod_take_weapon(player, 6u + (p->what & 3u));
		if (mod_player_character[player] < 4u && mod_turtle_weapon_pictures(6u + (p->what & 3u)))
			turtle_stands_again(turtle);    /* (a turtle with pictures of it in hand shows them from now) */
	}
	else
	{
		/* what it gives of a life of 40 there, of the 10 bars here, a bar at least */
		const unsigned gives = gives_of(p->what);
		const unsigned bars = OBJECT(turtle)->health_bars + (gives * 10u + 20u) / 40u + (gives * 10u < 20u ? 1u : 0u);

		/* (at most full, 10 bars; with the Japanese set's LIFE OVER FULL on the other game's stages three times it) */
		const unsigned most = JAPANESE(LIFE_OVER_FULL) && mod_springfield() ? 30u : 10u;

		OBJECT(turtle)->health_bars = (uint8_t)(bars > most ? most : bars);
		turtle_save_health(0u, turtle);
		mod_voice(player, MOD_VOICE_EATING);
	}
	queue_sound(sound);
	if (logging())
		fprintf(stderr, "pickup %u frame %llu: thing %02x taken by player %u (bars %u, weapon %u)\n",
			(unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u), (unsigned long long)tmnt_board.frame, p->what, player,
			OBJECT(turtle)->health_bars, mod_weapon(player));
	/* an extra character standing or walking shows that it has it, as there (its state 1D): the turtle game's
	   attack routine with that animation, no blow, no shout */
	if (mod_player_character[player] >= 4u && OBJECT(turtle)->routine <= 1u && (OBJECT(turtle)->contacts & 1u) != 0u)
	{
		uint32_t ignored = 0, ignored_2 = 0, ignored_3 = 0;

		mod_show_next(player, DATA32(mod_pickups_block() + MOD_PICKUPS_TAKING + 4u * (mod_player_character[player] & 3u)));
		g_taking[player] = 1u;
		OBJECT(turtle)->x_speed = 0;
		OBJECT(turtle)->y_speed = 0;
		OBJECT(turtle)->flags &= (uint8_t)~0xCu;
		OBJECT(turtle)->turtle.combo_step = 0u;
		turtle_set_state(0x300u, turtle, &ignored, &ignored_2, &ignored_3);
	}
	/* it goes up with its balloon for 32 frames, and is gone after 16 more */
	set_animation(0u, object, animation_of(p->what, 1u));
	OBJECT(object)->x_speed = 0;
	OBJECT(object)->y_speed = 0;
	OBJECT(object)->height_speed = 0x100;
	OBJECT(object)->shadow = 0u;
	p->timer = 0x30u;
	OBJECT(object)->routine = TAKEN;
}

/* MOD: a thing thrown up out of what was broken at 'at' (the Japanese set's item boxes: JAPANESE ITEM BOXES), from its
   height: up at 600, down to its floor, then lying, as that set's dropped pickup; 0 when there was no free object */
uint32_t mod_drop_thing(uint32_t at, unsigned what)
{
	uint32_t object;

	if (mod_pickups_block() == 0u || (object = start(at, what, FALLING)) == 0u)
		return 0u;
	if (OBJECT(at)->height > OBJECT(object)->height)
		OBJECT(object)->height = OBJECT(at)->height;
	OBJECT(object)->x_speed = 0;
	OBJECT(object)->height_speed = 0x600;
	pickup_of(object)->bounces = 1u;
	if (logging())
		fprintf(stderr, "pickup %u frame %llu: thing %02x thrown up out of object %u\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame, what, (unsigned)((at - OBJECT_ADDRESS(0)) / 0x50u));
	return object;
}

/* MOD: a thing lying where 'at' is, as one of the other game's stages has it in its list (Moe's Tavern's food and
   slingshot: a food's number, or a weapon's, 64 to 66), 'up' above its floor; 0 when there was no free object */
uint32_t mod_lay_thing(uint32_t at, unsigned what, unsigned up)
{
	uint32_t object;

	if (mod_pickups_block() == 0u || (object = start(at, what, LYING)) == 0u)
		return 0u;
	OBJECT(object)->height = (uint16_t)(OBJECT(object)->height + (up << 8));
	if (logging())
		fprintf(stderr, "pickup %u frame %llu: thing %02x laid\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame, what);
	return object;
}

/* A thing given to a player at once (Krustyland's people: the girl's hot dog, the eating man's cake, Milhouse's hammer:
   a food's number, or a weapon's, 64 to 66), 'up' above where 'at' stands: as if the player had touched it, it is
   theirs, and it shows going up with its balloon and is gone. 0 when there was no free object (nothing given) */
uint32_t mod_give_thing(uint32_t at, unsigned what, unsigned player, unsigned up)
{
	uint32_t object;

	if (mod_pickups_block() == 0u || (object = start(at, what, LYING)) == 0u)
		return 0u;
	OBJECT(object)->height = (uint16_t)(OBJECT(object)->height + (up << 8));
	taken(object, pickup_of(object), player & 7u);
	return object;
}

static bool reaches(uint32_t object, uint32_t turtle)
{
	/* (by their places on the screen: a player's place in the area is kept another way than a thing's) */
	const int across = (int)(int16_t)OBJECT(turtle)->screen_x - (int)(int16_t)OBJECT(object)->screen_x;
	const int in_depth = (int)(int16_t)OBJECT(turtle)->screen_y - (int)(int16_t)OBJECT(object)->screen_y;

	return abs(across) < 16 && abs(in_depth) < 8 && OBJECT(turtle)->height_whole <= OBJECT(object)->height_whole + 16u;
}

/* a player that touches it takes it: food at once (with the Japanese set's FOOD BY BUTTON, as attack is pressed, its
   own or its team partner's); a weapon when it is an extra character with nothing in hand that presses attack */
static bool touched(uint32_t object, pickup *p)
{
	for (unsigned player = 0; player < SEATS; player++)
	{
		const uint32_t turtle = SEAT_OBJECT(player);
		const uint8_t pressed = player_inputs(player) & (uint8_t)~player_inputs_last_frame(player);

		if (!in_play(player) || OBJECT(turtle)->routine == 4u || !reaches(object, turtle))
			continue;
		if (p->what & WEAPON)
		{
			if (mod_player_character[player] < 4u || mod_weapon(player) != 0u || (pressed & 0x20u) == 0u)
				continue;
		}
		else if (JAPANESE(FOOD_BY_BUTTON))
		{
			const int partner = mod_team_partner(player, NULL);
			const uint8_t partner_pressed = partner >= 0 ? (uint8_t)(player_inputs((unsigned)partner)
				& (uint8_t)~player_inputs_last_frame((unsigned)partner)) : 0u;

			if (((pressed | partner_pressed) & 0x20u) == 0u)
				continue;
		}
		taken(object, p, player);
		return true;
	}
	return false;
}

/* ---- the weapon in hand, and what flies from it ---- */

/* a character's record with a weapon: its set with it in hand, how far into its use it strikes or shoots, its
   animation of throwing a thing away and how far into that the thing goes */
static uint8_t g_animal_in[SEATS], g_animal_gone[SEATS];       /* frames until the animal a player throws leaves it; it has left */

static uint32_t set_of(unsigned player, unsigned weapon)
{
	return mod_pickups_block() + MOD_PICKUPS_SETS + MOD_PICKUPS_SET * (MOD_HELD_KINDS * (mod_player_character[player & 7u] & 3u) + (weapon - 6u));
}


/* MOD: an extra character standing or walking that walks into a thing that trips it (Springfield Butte's gorge rocks:
   that game's pose blow, its state 2A) shows its pose of it, 32 frames, as its taking of a thing is shown, and says
   so (its voice 28) */
void mod_stumble(unsigned player)
{
	const uint32_t turtle = SEAT_OBJECT(player & 7u);
	uint32_t ignored = 0, ignored_2 = 0, ignored_3 = 0;

	player &= 7u;
	if (mod_pickups_block() == 0u || mod_player_character[player] < 4u || OBJECT(turtle)->routine > 1u
		|| (OBJECT(turtle)->contacts & 1u) == 0u)
		return;
	mod_show_next(player, DATA32(mod_pickups_block() + MOD_PICKUPS_STUMBLE + 4u * (mod_player_character[player] & 3u)));
	g_taking[player] = 1u;
	OBJECT(turtle)->x_speed = 0;
	OBJECT(turtle)->y_speed = 0;
	OBJECT(turtle)->flags &= (uint8_t)~0xCu;
	OBJECT(turtle)->turtle.combo_step = 0u;
	turtle_set_state(0x300u, turtle, &ignored, &ignored_2, &ignored_3);
	mod_voice(player, MOD_VOICE_DEFEATED);
	if (logging())
		fprintf(stderr, "pickup frame %llu: player %u trips\n", (unsigned long long)tmnt_board.frame, player);
}

/* The player's attack starts (turtle_set_state): the weapon in its hand is used once, and the slingshot shoots when
   its animation comes to its shot */
void mod_attack_started(uint32_t turtle)
{
	const unsigned player = OBJECT(turtle)->kind & 7u;
	unsigned weapon;

	if (g_taking[player])
	{
		g_taking[player] = 0u;
		return;
	}
	weapon = mod_weapon_used(player);
	if (weapon == 0u)
		return;
	if (mod_player_character[player] < 4u)  /* (a turtle: its own attack, with what it carries thrown, or the slingshot's
	                                           pellet shot, 8 frames into it; with its pictures of the slingshot, at
	                                           their shot, and with the mop's, the mop's swing) */
	{
		if (weapon >= MOD_HELD_ANIMAL)
			g_animal_in[player] = 8u;
		else if (weapon == 8u)
			g_shot_in[player] = (uint8_t)(mod_turtle_weapon_pictures(8u) ? 1u + mod_turtle_weapon_delay(8u) : 8u);
		else if (weapon == 6u)
		{
			if (mod_springfield())
				OBJECT(turtle)->damage = (uint16_t)(SWING_TIMES * OBJECT(turtle)->damage);
			if (!mod_sound_command(MOD_SOUND_MOP))
				mod_sound_play(MOD_EFFECT_MOP);
		}
		return;
	}
	if (logging())
		fprintf(stderr, "pickup: frame %llu: player %u uses weapon %u (state %02x, shots left %u)\n",
			(unsigned long long)tmnt_board.frame, player, weapon, OBJECT(turtle)->state, mod_weapon_uses(player));
	if (weapon >= MOD_HELD_ANIMAL)  /* (what it carries leaves its hands where its throw's animation says) */
	{
		g_animal_in[player] = (uint8_t)(1u + DATA32(set_of(player, weapon) + 4u));
		return;
	}
	if (weapon == 8u)
		g_shot_in[player] = (uint8_t)(1u + DATA32(set_of(player, weapon) + 4u));
	else
	{
		/* (a swing's blow is 8 there to a bare-handed blow's 4, on that game's stages: on the turtle game's a blow
		   takes what a turtle's does, which swings none; the mop's swing has its own sound as it starts, the
		   hammer's at its hit frame) */
		if (mod_springfield())
			OBJECT(turtle)->damage = (uint16_t)(SWING_TIMES * OBJECT(turtle)->damage);
		if (weapon == 6u)
		{
			if (!mod_sound_command(MOD_SOUND_MOP))  /* (that game's own sound board, or without it the sample) */
				mod_sound_play(MOD_EFFECT_MOP);
		}
		else if (JAPANESE(WEAPONS_IN_AIR))
			mod_sound_command(MOD_SOUND_HAMMER);    /* (the Japanese set's hammer sounds as its swing starts) */
		else
			g_strike_in[player] = (uint8_t)(1u + DATA32(set_of(player, weapon) + 4u));
	}
}

/* a turtle standing or walking stands again, its standing animation started anew: with a thing taken or put down,
   its pictures of carrying it (mod_animation) shown or its own again at once, not when it next moves */
static void turtle_stands_again(uint32_t turtle)
{
	uint32_t ignored = 0, ignored_2 = 0, ignored_3 = 0;

	if (OBJECT(turtle)->routine > 1u)
		return;
	OBJECT(turtle)->x_speed = 0;
	OBJECT(turtle)->y_speed = 0;
	OBJECT(turtle)->flags &= (uint8_t)~0xCu;
	turtle_set_state(0x000u, turtle, &ignored, &ignored_2, &ignored_3);
}

/* A player on the floor presses its buttons (turtle_stand, turtle_walk), an extra character's:
     attack on a weapon lying there, with nothing in hand: it takes it (taken);
     jump and attack together with a weapon in hand: it throws it away, an attack of the turtle game's that shows
     its character's throw and lands no blow.
   Not 0 when it was one of the two. */
uint32_t mod_weapon_buttons(uint32_t turtle, uint32_t pressed)
{
	const unsigned player = OBJECT(turtle)->kind & 7u;
	const unsigned weapon = mod_weapon(player);
	int carried = 0;

	const bool is_turtle = mod_player_character[player] < 4u;

	if (mod_pickups_block() == 0u || (OBJECT(turtle)->contacts & 1u) == 0u)
		return 0u;
	if (weapon >= MOD_HELD_ANIMAL && (pressed & 0x30u) == 0x30u)    /* (what it carries is put down, not thrown away) */
	{
		mod_animal_let_go(player);
		mod_lose_weapon(player);
		if (is_turtle)
			turtle_stands_again(turtle);    /* (... and its own again, put down) */
		return 1u;
	}
	if (weapon == 0u && (pressed & 0x30u) == 0x20u && (carried = mod_animal_take(turtle)) != 0)    /* (an animal standing there, or
	                                                                                                  a thing lying: carried) */
	{
		uint32_t ignored = 0, ignored_2 = 0, ignored_3 = 0;

		mod_take_weapon(player, carried == 2 ? MOD_HELD_OBSTACLE : MOD_HELD_ANIMAL);
		queue_sound(0x19u);
		if (is_turtle)
			turtle_stands_again(turtle);    /* (a turtle with pictures of carrying shows them from now) */
		if (OBJECT(turtle)->routine <= 1u && !is_turtle)        /* (it shows that it has it, as on taking a weapon) */
		{
			mod_show_next(player, DATA32(mod_pickups_block() + MOD_PICKUPS_TAKING + 4u * (mod_player_character[player] & 3u)));
			g_taking[player] = 1u;
			OBJECT(turtle)->x_speed = 0;
			OBJECT(turtle)->y_speed = 0;
			OBJECT(turtle)->flags &= (uint8_t)~0xCu;
			OBJECT(turtle)->turtle.combo_step = 0u;
			turtle_set_state(0x300u, turtle, &ignored, &ignored_2, &ignored_3);
		}
		if (logging())
			fprintf(stderr, "pickup: frame %llu: player %u picks an animal up\n", (unsigned long long)tmnt_board.frame, player);
		return 1u;
	}
	if (weapon != 0u && (pressed & 0x30u) == 0x30u && is_turtle)    /* (a turtle has no throw of a weapon's: it drops it) */
	{
		mod_lose_weapon(player);
		if (mod_turtle_weapon_pictures(weapon))
			turtle_stands_again(turtle);    /* (... and its own pictures again) */
		return 1u;
	}
	if (weapon != 0u && (pressed & 0x30u) == 0x30u)
	{
		g_thrown[player] = (uint8_t)weapon;
		g_thrown_in[player] = (uint8_t)(1u + DATA32(set_of(player, weapon) + 12u));
		g_shot_in[player] = 0u;
		g_strike_in[player] = 0u;
		mod_show_next(player, DATA32(set_of(player, weapon) + 8u));
		mod_lose_weapon(player);
		turtle_start_attack(0u, turtle);
		if (logging())
			fprintf(stderr, "pickup: frame %llu: player %u throws weapon %u away\n", (unsigned long long)tmnt_board.frame, player, weapon);
		return 1u;
	}
	if (weapon == 0u && (pressed & 0x30u) == 0x20u)
		for (uint32_t object = OBJECT_ADDRESS(4); object < OBJECT_ADDRESS(50); object += 0x50u)
		{
			pickup *p = pickup_of(object);

			if (OBJECT(object)->flags == 0u || (OBJECT(object)->kind & 0x7Fu) != PICKUP_KIND || (p->what & (WEAPON | PELLET)) != WEAPON
				|| (OBJECT(object)->routine != LYING && (OBJECT(object)->routine != FALLING || p->bounces >= 3u))
				|| !reaches(object, turtle) || (is_turtle && !turtle_takes(p->what & 3u)))
				continue;
			taken(object, p, player);
			return 1u;
		}
	return 0u;
}

/* the pellet leaves the player's slingshot (weapon 0), or the weapon it throws away leaves its hand: from the
   player's side, at the height its character shoots from, the way it faces; 10 a frame, the weapon 3 */
static void shoot(unsigned player, unsigned weapon)
{
	const uint32_t turtle = SEAT_OBJECT(player);
	const bool left = (OBJECT(turtle)->flags & 0x40u) != 0u;
	const uint32_t pellet = OBJECT(turtle)->routine == 3u ? start(turtle, weapon ? PELLET | WEAPON | (weapon - 6u) : PELLET, FLYING) : 0u;

	if (pellet == 0u)
		return;
	OBJECT(pellet)->x += (uint32_t)((left ? -4 : 4) * 256);
	/* (from the height the character shoots from; a turtle, from 32 up, or from its slingshot's fork, 44 up, in its
	   pictures with it) */
	OBJECT(pellet)->height = (uint16_t)(OBJECT(turtle)->height + ((mod_player_character[player] < 4u
		? (mod_turtle_weapon_pictures(8u) ? 44u : 32u)
		: DATA32(mod_pickups_block() + MOD_PICKUPS_HEIGHTS + 4u * (mod_player_character[player] & 3u))) << 8));
	/* (a weapon let fly at 0300, twice that in the Japanese set: WEAPON DAMAGE; a shot at 0A00) */
	OBJECT(pellet)->x_speed = (int16_t)((left ? -1 : 1) * (weapon ? (JAPANESE(WEAPON_DAMAGE) ? 0x600 : 0x300) : 0xA00));
	OBJECT(pellet)->flags = (uint8_t)(0x80u | (left ? 0x40u : 0u));
	pickup_of(pellet)->shooter = (uint8_t)player;
	pickup_of(pellet)->timer = weapon ? 160u : 64u;
	if (!mod_sound_command(MOD_SOUND_THROW))        /* (that game's sound of a shot or a throw, or the turtle game's) */
		queue_sound(0x19u);
	if (logging())
		fprintf(stderr, "pickup %u frame %llu: player %u %s (height %u)\n", (unsigned)((pellet - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame, player, weapon ? "lets its weapon fly" : "shoots", OBJECT(pellet)->height_whole);
}

/* the pellet against the enemies: the first it touches takes a blow, as the engine lands a turtle's (check_attacks),
   the shooter's first blow of its combo */
static bool pellet_hits(uint32_t object, pickup *p)
{
	const uint32_t turtle = SEAT_OBJECT(p->shooter & 7u);
	const unsigned attack = turtle_attack_firsts[mod_turtle_of(p->shooter & 7u) & 3u];
	/* (a thrown weapon's is a swing's; a shot's a bare-handed blow's, three times it in the Japanese set: 0C11) */
	const unsigned damage = turtle_attack_damages[attack] * (p->what & WEAPON ? 2u : JAPANESE(WEAPON_DAMAGE) ? 3u : 1u);

	for (uint32_t enemy = OBJECT_ADDRESS(4); enemy < OBJECT_ADDRESS(40); enemy += 0x50u)
	{
		uint32_t box;
		unsigned health;
		int across, in_depth, up;

		if ((OBJECT(enemy)->flags & 2u) == 0u || enemy == object)
			continue;
		box = body_boxes_ADDRESS + (int16_t)ANIMATION_FRAME(OBJECT(enemy)->frame)->body_box;
		across = abs((int16_t)OBJECT(object)->screen_x - (int16_t)OBJECT(enemy)->screen_x);
		in_depth = abs((int16_t)OBJECT(object)->screen_y - (int16_t)OBJECT(enemy)->screen_y);
		up = (int)OBJECT(object)->height_whole - (int)OBJECT(enemy)->height_whole;
		if (across > 4 + BODY_BOX(box)->half_width || in_depth > 4 + OBJECT(enemy)->depth || up < 0 || up > BODY_BOX(box)->height)
			continue;
		OBJECT(enemy)->attacker = (uint16_t)turtle;
		OBJECT(enemy)->hit_routine = (uint16_t)(((uint32_t)OBJECT(enemy)->routine << 8) | OBJECT(enemy)->state);
		OBJECT(enemy)->routine = 4u;
		OBJECT(enemy)->state = 0u;
		OBJECT(enemy)->flags &= (uint8_t)~2u;
		OBJECT(enemy)->hit = (uint8_t)(attack | ((OBJECT(object)->flags & 0x40u) ? 0x80u : 0u));
		health = ((unsigned)OBJECT(enemy)->health_bars << 8) | OBJECT(enemy)->health;
		if ((health & 0xFFu) > (damage & 0xFFu))
			health -= damage & 0xFFu;
		else if (((health & 0xFF00u) | (damage & 0xFFu)) > damage)
			health = ((health & 0xFF00u) | (damage & 0xFFu)) - damage;
		else
		{
			if ((p->shooter & 7u) < 4u)     /* (its point; a player 5 to 8's straight to its score) */
				queue_job((uint16_t)(0x400u | TABLE8(attack_hit_jobs, 3u - (p->shooter & 3u))));
			else
				add_point_to_score(SEAT_RECORD(p->shooter & 7u) + 6u);
			mod_goon_japanese_points(enemy, p->shooter & 7u);     /* (JAPANESE SCORES' own) */
			health = 0u;
		}
		OBJECT(enemy)->health_bars = (uint8_t)(health >> 8);
		OBJECT(enemy)->health = (uint8_t)health;
		if (logging())
			fprintf(stderr, "pickup %u frame %llu: what flew hits object %u (kind %02x, health left %04x)\n",
				(unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u), (unsigned long long)tmnt_board.frame,
				(unsigned)((enemy - OBJECT_ADDRESS(0)) / 0x50u), OBJECT(enemy)->kind, health);
		return true;
	}
	return false;
}

/* ---- a frame ---- */

/* The other game's stage's backdrop shown or not, and where (runtime/src/mod_stage.c: behind the first area, where
   the area's own back layer is): once a frame, from the joins' check (mod_pickups_frame) or, on a frame of a game
   that has none (an area's set-up and its first frames, some 30, before the players come in), at the game's frame's
   end (system/frame.c, run_game). Shown with a player in play, or in a game once the stage's camera has started:
   without that a stage that followed another began over the turtle game's own first area, its layers just put, until
   the joins' check came round again. */
void mod_stage_view_frame(void)
{
	static uint64_t done = ~(uint64_t)0;
	int x = (int)((int32_t)LAYER(LAYER_B)->x >> 8), y = (int)((int32_t)LAYER(LAYER_B)->y >> 8);
	bool playing = false;

	if (done == tmnt_board.frame)
		return;
	done = tmnt_board.frame;
	mod_springfield_opening_before();    /* (Springfield's opening: the players out of sight until it is over) */
	for (unsigned seat = 0; seat < SEATS; seat++)
		playing = playing || in_play(seat);
	/* (before its camera starts, where it will: the layer is where the last stage, or the last game, left it) */
	if (mod_springfield() && !mod_simpsons_stage_started())
		mod_simpsons_start_place(&x, &y);
	mod_stage_camera(mod_springfield() && (playing || (game_on != 0u && mod_simpsons_stage_started())), x, y);
}

/* once a frame (mod_choose_characters): the slingshots' shots that are due */
void mod_pickups_frame(void)
{
	static uint8_t had[SEATS], given[SEATS], stage_before;
	const char *given_weapons = getenv("TMNT_WEAPONS");     /* (for tests: a weapon a seat, 6 to 8, in hand from the start) */

	mod_stage_view_frame();
	if (mod_pickups_block() == 0u)
		return;
	if (stage != stage_before)      /* (a new stage starts with empty hands, as there after a stage's story) */
	{
		stage_before = stage;
		for (unsigned player = 0; player < SEATS; player++)
			mod_lose_weapon(player);
	}
	/* (for tests of what happens once the screen has scrolled: how far it has, every 600 frames) */
	if ((logging() || getenv("TMNT_GOONS_LOG")) && tmnt_board.frame % 600u == 0u)
		fprintf(stderr, "scroll: frame %llu the screen is at %d, %d (stage %u)\n", (unsigned long long)tmnt_board.frame,
			(int)((int32_t)spawn_x >> 8), (int)((int32_t)spawn_y >> 8), stage);
	mod_goon_frame();
	for (unsigned player = 0; player < SEATS; player++)
	{
		if (g_shot_in[player] != 0u && --g_shot_in[player] == 0u)
			shoot(player, 0u);
		if (g_animal_in[player] != 0u && --g_animal_in[player] == 0u)
		{
			mod_animal_throw(player);
			g_animal_gone[player] = 1u;
		}
		/* (a turtle's slingshot is gone with its last shot, once that attack is over) */
		if (mod_player_character[player] < 4u && mod_weapon(player) == 8u && mod_weapon_uses(player) == 0u && g_shot_in[player] == 0u
			&& OBJECT(SEAT_OBJECT(player))->routine != 3u)
		{
			mod_lose_weapon(player);
			if (mod_turtle_weapon_pictures(8u))
				turtle_stands_again(SEAT_OBJECT(player));    /* (its own pictures again) */
		}
		/* (hit, it lets go of what it carries, as there: player_hurt_end, player_drop_held; the thing drops, a thing to
		   throw lies again and an animal runs off: objects/mod_goon.c) */
		if (mod_weapon(player) >= MOD_HELD_ANIMAL && g_animal_in[player] == 0u && OBJECT(SEAT_OBJECT(player))->routine == 4u)
		{
			mod_lose_weapon(player);
			if (logging())
				fprintf(stderr, "pickup: frame %llu: player %u is hit and lets go of what it carries\n",
					(unsigned long long)tmnt_board.frame, player);
		}
		/* (its hands are empty once its throw is over: until then it shows the throw's animation) */
		if (g_animal_gone[player] && g_animal_in[player] == 0u && OBJECT(SEAT_OBJECT(player))->routine != 3u)
		{
			g_animal_gone[player] = 0u;
			if (mod_weapon(player) >= MOD_HELD_ANIMAL)
				mod_lose_weapon(player);
		}
		if (g_thrown_in[player] != 0u && --g_thrown_in[player] == 0u)
			shoot(player, g_thrown[player]);
		if (g_strike_in[player] != 0u && --g_strike_in[player] == 0u && OBJECT(SEAT_OBJECT(player))->routine == 3u)
			mod_sound_command(MOD_SOUND_HAMMER);
		if (given_weapons && !given[player] && in_play(player) && strlen(given_weapons) > 2u * player)
		{
			given[player] = 1u;
			mod_take_weapon(player, (unsigned)(given_weapons[2u * player] - '0'));
		}
		if (logging() && had[player] != mod_weapon(player))
			fprintf(stderr, "pickup: frame %llu: player %u has weapon %u (had %u)\n", (unsigned long long)tmnt_board.frame, player,
				mod_weapon(player), had[player]);
		had[player] = (uint8_t)mod_weapon(player);
	}
}

/* an object of the pickups' kind run for a frame; 0 when the object is none */
uint32_t mod_pickup_run(uint32_t object)
{
	pickup *p = pickup_of(object);
	const int floor = (int)((unsigned)OBJECT(object)->floor_height << 8);

	if ((OBJECT(object)->kind & 0x7Fu) != PICKUP_KIND || mod_pickups_block() == 0u)
		return 0u;
	p->seen = tmnt_board.frame + 1u;
	if (logging() && getenv("TMNT_PICKUPS_LOG")[0] == '2' && (tmnt_board.frame & 7u) == 0u)
		fprintf(stderr, "pickup %u frame %llu: thing %02x routine %u x %d y %d h %d screen %d,%d flags %02x timer %u (player 0 at %d,%d)\n",
			(unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u), (unsigned long long)tmnt_board.frame, p->what, OBJECT(object)->routine,
			(int)((int32_t)OBJECT(object)->x >> 8), (int)((int32_t)OBJECT(object)->y >> 8), (int16_t)OBJECT(object)->height >> 8,
			(int16_t)OBJECT(object)->screen_x, (int16_t)OBJECT(object)->screen_y, OBJECT(object)->flags, p->timer,
			(int)((int32_t)OBJECT(OBJECT_ADDRESS(0))->x >> 8), (int)((int32_t)OBJECT(OBJECT_ADDRESS(0))->y >> 8));
	switch (OBJECT(object)->routine)
	{
	case FALLING:           /* falls and bounces, lower each time; from its first landing it can be taken */
		/* (not past where a player can go to take it: near a side of the screen it comes back in) */
		if (OBJECT(object)->screen_x < 0xA8u)
			OBJECT(object)->x_speed = (int16_t)DATA32(mod_pickups_block() + 12u);
		else if (OBJECT(object)->screen_x >= 0x168u)
			OBJECT(object)->x_speed = (int16_t)-(int)DATA32(mod_pickups_block() + 12u);
		move_object_with_height(object);
		OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed - (int)DATA32(mod_pickups_block() + 8u));
		if ((int16_t)OBJECT(object)->height <= floor)
		{
			OBJECT(object)->height = (uint16_t)floor;
			if (--p->bounces == 0u)
			{
				const bool jumps_out = !(p->what & WEAPON) && p->what >= foods() && p->what < foods() + jumping_foods();

				OBJECT(object)->x_speed = 0;
				OBJECT(object)->height_speed = 0;
				/* (the food that jumps out lies 64 frames, the Japanese set's 128; the rest stays) */
				p->timer = jumps_out ? (JAPANESE(OBSTACLES) ? 0x80u : 0x40u) : 0u;
				OBJECT(object)->routine = LYING;
			}
			else
				OBJECT(object)->height_speed = (int16_t)((2 * p->bounces) << 8);
		}
		if (p->bounces < 3u)
			touched(object, p);
		break;
	case LYING:
		if (touched(object, p))
			break;
		/* (where no player can go to take it, past a side of the screen, it slides back in) */
		if (OBJECT(object)->screen_x < 0xA8u)
			OBJECT(object)->x += 0x100u;
		else if (OBJECT(object)->screen_x >= 0x168u && (OBJECT(object)->flags & 0x20u) == 0u)
			OBJECT(object)->x -= 0x100u;
		if ((OBJECT(object)->flags & 0x20u) != 0u      /* (left behind off the screen; or on Springfield Butte, come down */
			|| (mod_butte() && mod_simpsons_floor_under(object) == 0xFF))  /* where its floor is a wall: in the river) */
			remove_object(object);
		else if (p->timer != 0u && --p->timer == 0u)
		{
			p->timer = 0x20u;
			OBJECT(object)->routine = GOING;
		}
		break;
	case TAKEN:             /* up for 32 frames, then still for 16, blinking, and gone */
		if (p->timer > 0x10u)
			move_object_with_height(object);
		else
			OBJECT(object)->flags = (uint8_t)((OBJECT(object)->flags & ~0x80u) | ((p->timer & 2u) ? 0x80u : 0u));
		if (--p->timer == 0u)
			remove_object(object);
		break;
	case GOING:             /* its time ran out: blinks and is gone */
		if (touched(object, p))
			break;
		OBJECT(object)->flags = (uint8_t)((OBJECT(object)->flags & ~0x80u) | ((p->timer & 2u) ? 0x80u : 0u));
		if (--p->timer == 0u)
			remove_object(object);
		break;
	case COMING:            /* a placed thing, lying past the screen's side until the screen comes to it */
		if ((int16_t)OBJECT(object)->screen_x >= MOD_SCREEN_LEFT && (int16_t)OBJECT(object)->screen_x < MOD_SCREEN_RIGHT)
		{
			const bool found = floor_found(object);

			if (logging())
				fprintf(stderr, "pickup %u frame %llu: thing %02x comes on the screen at %d, %d (%s)\n",
					(unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u), (unsigned long long)tmnt_board.frame, p->what,
					(int16_t)OBJECT(object)->screen_x, (int16_t)OBJECT(object)->screen_y, found ? "lies there" : "no floor: gone");
			if (!found)
				remove_object(object);
			else
				OBJECT(object)->routine = LYING;
		}
		else if (++p->timer >= 1200u)          /* (the screen went the other way, or stopped: gone, unseen) */
			remove_object(object);
		break;
	case FLYING:            /* the pellet: straight on until it hits an enemy, leaves the screen or its time is up */
		move_object(object);
		if (pellet_hits(object, p) || (OBJECT(object)->flags & 0x20u) != 0u || --p->timer == 0u
			|| OBJECT(object)->screen_x < MOD_SCREEN_LEFT || OBJECT(object)->screen_x >= MOD_SCREEN_RIGHT)
			remove_object(object);
		break;
	default:
		remove_object(object);
		break;
	}
	return 1u;
}

/* MOD: for a CPU player (system/mod_cpu.c): the food lying on the screen nearest a player's object (0: none) */
uint32_t mod_pickup_food_lying(uint32_t turtle)
{
	uint32_t best = 0u;
	int best_distance = 0x7FFF;

	for (uint32_t object = OBJECT_ADDRESS(4); object < OBJECT_ADDRESS(40); object += 0x50u)
	{
		int distance;

		if (OBJECT(object)->flags == 0u || (OBJECT(object)->kind & 0x7Fu) != PICKUP_KIND || OBJECT(object)->routine != LYING
			|| (pickup_of(object)->what & (WEAPON | PELLET)) != 0u)
			continue;
		if ((int16_t)OBJECT(object)->screen_x < 0x64 || (int16_t)OBJECT(object)->screen_x > 0x19C)
			continue;
		distance = abs((int16_t)OBJECT(object)->screen_x - (int16_t)OBJECT(turtle)->screen_x)
			+ 2 * abs((int16_t)OBJECT(object)->screen_y - (int16_t)OBJECT(turtle)->screen_y);
		if (distance < best_distance)
		{
			best = object;
			best_distance = distance;
		}
	}
	return best;
}

/* MOD: for a CPU player: the weapon lying on the screen nearest it that its character takes (0: none), and whether it
   is near enough to take it with a press of attack */
/* Whether a food lies in a player's reach (for the CPU players: with FOOD BY BUTTON they press for it) */
bool mod_pickup_food_reached(uint32_t turtle)
{
	for (uint32_t object = OBJECT_ADDRESS(4); object < OBJECT_ADDRESS(40); object += 0x50u)
		if (OBJECT(object)->flags != 0u && (OBJECT(object)->kind & 0x7Fu) == PICKUP_KIND && OBJECT(object)->routine == LYING
			&& (pickup_of(object)->what & (WEAPON | PELLET)) == 0u && reaches(object, turtle))
			return true;
	return false;
}

uint32_t mod_pickup_weapon_lying(uint32_t turtle, bool *in_reach)
{
	const unsigned player = OBJECT(turtle)->kind & 7u;
	uint32_t best = 0u;
	int best_distance = 0x7FFF;

	for (uint32_t object = OBJECT_ADDRESS(4); object < OBJECT_ADDRESS(40); object += 0x50u)
	{
		const pickup *p = pickup_of(object);
		int distance;

		if (OBJECT(object)->flags == 0u || (OBJECT(object)->kind & 0x7Fu) != PICKUP_KIND || OBJECT(object)->routine != LYING
			|| (p->what & (WEAPON | PELLET)) != WEAPON || (mod_player_character[player] < 4u && !turtle_takes(p->what & 3u)))
			continue;
		if ((int16_t)OBJECT(object)->screen_x < 0x64 || (int16_t)OBJECT(object)->screen_x > 0x19C)
			continue;
		distance = abs((int16_t)OBJECT(object)->screen_x - (int16_t)OBJECT(turtle)->screen_x)
			+ 2 * abs((int16_t)OBJECT(object)->screen_y - (int16_t)OBJECT(turtle)->screen_y);
		if (distance < best_distance)
		{
			best = object;
			best_distance = distance;
		}
	}
	if (in_reach)
		*in_reach = best && reaches(best, turtle);
	return best;
}
