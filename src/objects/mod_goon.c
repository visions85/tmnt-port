/**
 *    Name:        objects/mod_goon.c
 *    Description: MOD: the goon, an enemy of its own kind with its own game's behaviour
 *
 *    The goon thinks as the other game's plain goon does (simpsons-decomp's src/enemies: goon.c, enemy_states.c,
 *    enemy_moves.c, goon_actions.c), from that program's own behaviour record, which the converter copies into
 *    the goon's block (mod/tools/build_simpsons.py, goon_block): it goes after the nearest player, looking again
 *    every 16 frames; with the player in one of the record's four ranges (a depth, from and to across, a chance)
 *    it may start one of the range's four attacks, by their chances; otherwise it runs one of the four moves of
 *    the record's entry it is on, by theirs. Its animations are its own, as the turtle game plays one, and its
 *    strikes' attack boxes are on their frames, so the turtle game's own check of the attacks lands them and
 *    takes the hits it is dealt (check_attacks: a hit sets routine 4, as the other game's hit reaction is state 4).
 *
 *    What is here of it: its place with its target (coming at it, on one of its two sides, kept away while both
 *    are taken, backing off while it is down) and the moves that go with each (0 to 5 and 7); the strikes after a
 *    wait (attacks 00, 01) and at once (02, 03), the jump at its target or a short run (04), the grab (0F), the
 *    dash and strike (17), the stand off (18); its reactions to a hit (flinching, knocked down, sent flying, lying
 *    and getting up, dying). Stopped on its way, it goes round as there (its move 0D). That game's climb of a step
 *    is not here: on the turtle game's floors it hops over a ledge's edge as a Foot soldier does (edge). Its ways
 *    in are some of that game's (goon_in), from the screen's sides on their own timing (mod_turtle_arrivals).
 */
#include "game.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GOON_KIND 0x7Eu         /* a kind none of the game's tables has: run_objects hands it here */
/* OPTIONS > MOD > JAPANESE FEATURES' switch on for the stage (runtime/src/mod_japanese.c): the Japanese set's way */
#define JAPANESE(feature) mod_japanese(MOD_SIMPSONS_JAPANESE_##feature)
#define JAPANESE_STONE_TYPE 202u   /* (Butte's stack's thing's pictures: mod/tools/mapping.py, JAPANESE_BLOCKS) */
#define NOBODY SEATS            /* an enemy's target (a seat, 0 to 7) when it has none */

/* its routines, numbered as the engine expects an enemy's (4: it was hit) */
enum { ENTER = 0, THINK = 2, ATTACK = 3, HIT = 4, REACT = 5, RISING = 6, HAT_OUT = 8, HAT_BACK = 9, BOMB_FLYING = 10, BOMB_BURSTING = 11,
	/* the two that fly: on its way in, flying about a player, attacking, hurt, beaten; the devil's bolt; the
	   saxophone's note flying and bursting */
	FLY_IN = 12, FLY = 13, FLY_ATTACK = 14, FLY_HURT = 15, FLY_BEATEN = 16, BOLT = 17, NOTE_FLYING = 18, NOTE_BURSTING = 19,
	JUMP_IN = 20,           /* the man in a suit's way in */
	NINJA_IN = 21,          /* the ninja's ways in */
	GHOST = 22, SWARM = 23,         /* the ghost on a rope; the swarm */
	GOON_IN = 24,           /* the goons' ways in */
	EDGE = 25,              /* a hop up or down a ledge of the stage's, as a Foot soldier's */
	ANIMAL = 29,            /* an animal that harms nobody */
	WRESTLER = 30,          /* the first stage's boss */
	ROBOT_HURT = 26, PIECE = 27, PART = 28,         /* the robot hit or beaten; a piece of it; the part it sends off */
	TEACUP = 31,            /* Krustyland's teacup goon */
	KRUSTY = 32,            /* Krustyland's boss, the Krusty balloon */
	GANGSTER = 33,          /* the cemetery's boss, the two gangsters */
	FOOTBALL = 34,          /* Moe's Tavern's boss, the football player */
	BEAR = 35,              /* Springfield Butte's boss, the bear */
	MARGE = 36,             /* Dreamland's Marge cloud */
	DREAM = 37,             /* Dreamland's boss */
	KABUKI = 38,            /* Channel 6's boss */
	LEAVE = 39,             /* a ninja its boss's defeat dismisses: gone in its smoke */
	SMITHERS = 40,          /* the power plant's first boss */
	ROBOT_BURNS = 41 };     /* ... and its second, Mr. Burns' robot */

/* the animations of its set */
enum
{
	A_STAND = 0x00, A_WALK = 0x01, A_WALK_FRONT = 0x02, A_WALK_BACK = 0x03, A_WAIT = 0x06, A_STAND_OVER = 0x07, A_DYING = 0x08,
	A_FLINCH = 0x09, A_FLINCH_2 = 0x0A, A_FLINCH_BEHIND = 0x0B, A_KNOCKED_BACK = 0x0C, A_ON_BACK = 0x0D,
	A_KNOCKED_FORWARD = 0x0E, A_GET_UP = 0x0F, A_RUN = 0x10, A_SPINNING = 0x17, A_FLYING = 0x18, A_STRIKE_BACK_NOW = 0x23, A_STRIKE = 0x24, A_STRIKE_NOW = 0x25,
	A_STRIKE_BACK = 0x32, A_DASH_STRIKE = 0x38,
	A_CROUCH = 0x26, A_LEAP = 0x27, A_LAND = 0x28,          /* its jump attack: about to jump, in the air, landing */
	A_HAT = 0x2A, A_THROW_HAT = 0x2B, A_CATCH_HAT = 0x2C,   /* the goon with a hat: its hat flying, its throw, its catch */
	/* on their ways in: the goon hanging from its balloon, the balloon, running in with a bomb and throwing it; the
	   one with a hat's pose and its leap; the one with an umbrella floating down and landed */
	A_HANGING = 0x30, A_BALLOON = 0x36, A_BOMB_RUN = 0x33, A_BOMB_THROW = 0x29, A_POSE = 0x22, A_UP = 0x04,
	A_FLOAT = 0x21, A_FLOATED = 0x22,
	/* the goons with an umbrella or a shovel: its thrust or far strike, its push or close strike, its swing, and
	   the umbrella open after its push */
	A_ARMED_FAR = 0x11, A_ARMED_CLOSE = 0x12, A_ARMED_SWING = 0x20, A_UMBRELLA_OPEN = 0x25,
	A_THROW_BOMB = 0x11, A_SLIDE = 0x39, A_SLIDE_END = 0x3A,        /* the goon with bombs: its throw, its slide into a player */
	/* the fat goon: turned round, its far strike, its swing, its jump and its bounce back, its wind-up, its strike,
	   its belly out */
	A_FAT_TURNED = 0x13, A_FAT_REACH = 0x23, A_FAT_SWING = 0x24, A_FAT_JUMP = 0x28, A_FAT_BOUNCE = 0x29, A_FAT_WIND_UP = 0x2A,
	A_FAT_STRIKE = 0x2B, A_FAT_BUMP = 0x32,
	A_FAT_HOLD = 0x34,      /* ... holding a player: one a character, Marge's, Homer's, Bart's, Lisa's */
	A_ZOMBIE_SWIPE = 0x10, A_ZOMBIE_CROUCH = 0x11, A_ZOMBIE_RISE = 0x12,    /* the zombie: its swipe, its crouch to leap, out of the ground */
	A_BLOW = 0x10, A_LEAPING = 0x11,        /* the lumberjack's, the gorilla's and the rabbit's one blow; the gorilla's leap */
	/* the ninjas: the slash, the throw, going in smoke and coming out of it, the somersault, the strike hopping
	   back, the crouch to jump, the dive and its landing, the star, the run, the low strike, the crouch before it */
	/* (on its way in: in the air, running in, the one that leaves it, landed crouching, climbing) */
	N_AIR = 0x04, N_RUN_IN = 0x10, N_COPY = 0x17, N_CROUCHED = 0x1E, N_CLIMB = 0x26,
	N_SLASH = 0x11, N_THROW = 0x12, N_VANISH = 0x15, N_APPEAR = 0x16, N_SOMERSAULT = 0x18, N_HOP_STRIKE = 0x19,
	N_JUMP_CROUCH = 0x1A, N_DIVE = 0x1C, N_LAND = 0x1D, N_STAR = 0x1F, N_RUN = 0x22, N_LOW_STRIKE = 0x24, N_CROUCH = 0x27,
	/* the zombie that takes hold: its hand out of the ground, its climb out, and holding a player, one a character */
	G_HAND = 0x10, G_CLIMB = 0x11, G_HOLD = 0x12,
	/* the donut: its throw, the small one it throws, its wind-up and its roll */
	D_THROW = 0x10, D_SMALL = 0x12, D_WIND_UP = 0x13, D_ROLL = 0x14,
	D_LANDING = 0x11, A_FAT_HANGING = 0x2F,         /* on their ways in: the donut landing; the fat goon under its balloon */
	/* ... the fat goon carrying a thing in and throwing it; the goon walking up, and its pose stepping out; the one
	   with a hat's step out of its pose */
	A_FAT_CARRY = 0x26, A_FAT_THROW = 0x27, A_WALK_UP = 0x11, A_STEP_OUT = 0x31, A_HAT_STEP = 0x20,
	A_ZOMBIE_SINK = 0x13,   /* the zombie's other: into the ground */
	/* the clown on a ball: its two ways to pause, and its one animation for its strike, its jump and its hops */
	K_PAUSE = 0x06, K_PAUSE_2 = 0x07, K_ROCK = 0x10,
	/* the ghost on a rope: at the foot of its drop, and hanging; the swarm: rising and flying */
	H_DOWN = 0x00, H_HANGING = 0x01, B_RISING = 0x1D, B_FLYING = 0x1E,
	/* the robot: breaking down, winding up, its blows, its shocks far and near, sending a part off, the part as it
	   hangs and as it goes, its shock stepping forward */
	R_BREAK = 0x08, R_WIND_UP = 0x0B, R_PUNCH = 0x10, R_SHOCK_FAR = 0x11, R_SHOCK_NEAR = 0x12, R_LAUNCH = 0x17,
	R_PART = 0x18, R_PART_GOING = 0x19, R_ADVANCE = 0x1D,
	/* the goon with a hose: its wind-up, and the puff it lets out */
	H_WIND_UP = 0x10, H_PUFF = 0x13,
	/* the devil on a cloud: flying, calling its lightning, appearing, hurt, falling, landed; its bolt */
	C_FLY = 0x01, C_LIGHTNING = 0x03, C_APPEAR = 0x04, C_HURT = 0x05, C_FALL = 0x06, C_LANDED = 0x08, C_BOLT = 0x09,
	/* the saxophone: flying, beaten, hurt, its throw of single notes, of three in a row */
	S_FLY = 0x00, S_BEATEN = 0x08, S_HURT = 0x09, S_THROW = 0x10, S_VOLLEY = 0x15,
	A_HOLD = 0x40           /* holding a player: two a character (holding, squeezing), Marge's, Homer's, Bart's, Lisa's */
};

#define NO_MOVE 0xFFu

typedef struct
{
	uint8_t target;         /* the player it is after (4: none) */
	uint8_t retarget;       /* frames until it looks for the nearest again */
	uint8_t entry;          /* the entry of its behaviour's five it takes its moves from */
	uint8_t move, step;     /* the move it is on (NO_MOVE: none) and its step */
	uint8_t action;         /* the attack it is on */
	uint8_t timer;
	uint8_t animation;      /* the animation it shows */
	uint16_t lying;         /* frames it has lain defeated */
	uint8_t holding;        /* the player it holds, plus one (0: none) */
	uint8_t squeeze;        /* frames until it squeezes again */
	uint8_t thrown;         /* the player it held threw it off: it is hurt going back */
	uint8_t behind;         /* its reaction is to a blow from behind */
	uint8_t side;           /* the side of its target it has taken: the player's number plus one, and bit 7 for its left (0: none) */
	uint8_t aim;            /* frames until it aims its walk again */
	uint8_t hitter;         /* the player whose blow it took last, plus one */
	uint64_t seen;          /* the frame it last ran, plus one */
	uint8_t type;           /* 0 the goon, 1 the one with a hat, 2 with an umbrella, 3 with a shovel */
	uint8_t paces;          /* ways it has left to pace */
	uint8_t swings;         /* the lumberjack's swings so far */
	uint8_t hat;            /* it is no goon but a thing one threw: 1 a hat, 2 a bomb, 3 a ninja's star */
	uint8_t way_round;      /* the way it circles its target */
	uint8_t stuck;          /* frames it has been walking and not moving: something stops it */
	/* put in by a stage's own list (Springfield's): it starts its way in where it is; that way's number of frames;
	   it comes from behind the floor's back */
	uint8_t put, put_number, from_back;
	uint8_t shown;          /* frames its animation has shown */
	/* one that flies: its heading (sixteen ways round, and a fraction), the way and the rate it sweeps, where it
	   is in its bobbing, the player it flies about, its height kept while it is hurt, its notes left to throw,
	   the frames it has left to stay */
	uint16_t heading;
	uint8_t sweep_way, sweep_rate, bob, flying_at, kept, shots;
	uint16_t stay;
	uint8_t variant;        /* which of its table's seven ways in and ways to sweep it has */
	uint8_t zoom;           /* its zoom as the other game's sprite chip has it, while it is not its own size: 40 its own,
	                           a smaller number bigger (20 twice), a bigger one smaller (80 half); 0: its own */
	uint8_t zoom_y;         /* ... and up and down, when that is not its zoom across (the Krusty balloon's squash): 0 the same */
	uint8_t front;          /* it is drawn in front of everything (as there while it rises on its way in) */
	uint8_t life;           /* a man in a suit's life with its helmet, as that game counts it */
	uint8_t block;          /* the block its data is in when that is not its type's (0: its type's) */
	int8_t depth_to_target; /* where its target is in depth, for its walk's animation */
	uint32_t its_hat;       /* the hat it threw */
	uint16_t thrown_blow;   /* a thrown thing's blow it was hit by, as that game's (damage, kind), for its next hit */
	uint8_t japanese_hat;   /* a hat thrower of the Japanese set's kind, or that kind's hat (JAPANESE HAT THROWERS) */
} goon;

static goon g_goons[64];
/* the type of the goon being run: 0 the goon, 1 the one with a hat, 2 with an umbrella, 3 with a shovel, 4 with
   bombs, 5 the fat one, 6 to 8 the fat ones that grab, that strike, that grab and jump, 9 the zombie, 10 the lumberjack, 11 the gorilla, 12 the one-eared rabbit, 13 to 15 the ninjas: the one that fights hand to
   hand, the plain one, the one that throws stars, 16 the zombie that takes hold, 17 the donut, 18 the zombie that goes
   under the ground, 19 the devil on a cloud, 20 the saxophone, 21 to 26 the men in suits: with tongs, with tongs
   and a rod, bare-handed, each in its helmet and then without it, 27 the clown on a ball, 28 the goon with a hose,
   29 the man with a mallet, 30 the ghost on a rope, 31 the swarm (its block: mod_goon_block_of) */
static unsigned g_type;
#define TYPES MOD_GOON_TYPES
/* ... and the block its data is in: its type's, but for the goons that are another's type with a behaviour of their
   own (32 to 34 the goon's, 35 the one with a hat's), which have a block each */
static unsigned g_block;

/* What a stage's own list said of an object it put in, for its start (enter): its way in plus one, that
   way's number, and its flags (2 with one life, 4 from behind the floor's back) */
static uint8_t g_put_way[64], g_put_number[64], g_put_flags[64];
enum { J_JUMP, J_STRAIGHT, J_LEAP, J_WALK };    /* a man in a suit's ways in */
/* a ninja's ways in: in a puff of smoke, as two, running in, rising in front and hopping in, leaping in from the
   front, dashing in, falling in from above */
enum { W_SMOKE, W_SPLIT, W_RUN, W_RISE, W_LEAP, W_DASH, W_FALL, W_WAYS, W_HOP = W_WAYS,    /* (the last a list's alone) */
	W_STEP };               /* (... and out of its boss's door, Channel 6's: that game's ninja_step_out) */
/* a goon's ways in: plain, walking in, as all the others; down under a balloon; running in; running in with a
   bomb to throw; the one with a hat's leap in from the front; the one with an umbrella's float down; the one with
   a shovel's charge in */
enum { E_PLAIN, E_BALLOON, E_RUN, E_BOMB, E_LEAP, E_FLOAT, E_CHARGE,
	/* ... and the fat goon's, down from afar under a balloon; the gorilla's walk in; the donut's drop in; the goon
	   with a hose's walk in at a slant */
	E_FAT_BALLOON, E_WALK, E_DROP, E_SLANT,
	E_CARRY, E_POSE,        /* ... the fat goon's with a thing to throw; the goon's and the one with a hat's poses */
	E_FOLLOW,               /* (no more: the way in of a Foot soldier it came in beside, after it) */
	E_FOOT,                 /* ... the goon's and the one with a hat's pose at the screen's foot */
	E_STEEP,                /* ... the goon's and the fat goon's walk in up the screen, a little across */
	E_DOOR,                 /* ... (no way in of the list's: Krustyland's, from a doorway or from behind a thing there:
	                           it stands there out of the blows' reach for the frames its number gives, the goon crouched
	                           and rising, another waiting, then steps forward onto the floor) */
	E_RISE,                 /* ... the cemetery's, onto its elevator (that game's goons.c, goon_jump_in and goon_from_below,
	                           and the fat goon's the same): 128 under its floor, behind the elevator, it rides the shaft's
	                           ground up at the ride's speed (running toward the middle, 2 a frame, when its number is 1:
	                           in from a side), and once up to the floor it leaps onto it, 4 a frame, and fights */
	E_FALL,                 /* ... Dreamland's donut's drop from high up at the screen's side, without its flight first
	                           (that game's donut.c, its way in from step 4, donut_drop_down) */
	E_RIDE };               /* ... Channel 6's lift's two riders (that game's fat_goon.c, fat_goon_drop: its routes
	                           02BC2A): down with the lift, 96 frames; the first gets off at the balcony, where it is
	                           then; the other steps to the lift's middle (32 frames, half a pixel a frame), waits 96,
	                           goes down with it again, 96, and walks out to the front until it is on the floor */
#define RISE_UNDER      128
#define RISE_LEAP       0x400
#define WAYS_IN_STEPS 0x5Au     /* in its block's tables: after the sixteen ways in, how each goes (a step, a slowdown) */

/* a man in a suit, with its helmet or without */
static bool suit(unsigned type)
{
	return type >= 21u && type <= 26u;
}

/* an enemy that takes a blow as that game's enemies with hit animations of their own do (its enemies/hurt.c): the
   men in suits, the clown on a ball, the goon with a hose */
static bool as_there(unsigned type)
{
	return type >= 21u && type <= 28u;      /* (the man with a mallet takes a blow as the fat goons do) */
}

/* How far back on the screen a thing that is to stand on the floor may be put: as far as the players stand (the
   floor's depth is not the other game's, which is half its screen's height everywhere). */
static int floor_back(void)
{
	int back = 0x10;

	for (unsigned player = 0; player < SEATS; player++)
		if ((OBJECT(SEAT_OBJECT(player))->flags & 0x80u) != 0u && (int16_t)OBJECT(SEAT_OBJECT(player))->screen_y > back)
			back = (int16_t)OBJECT(SEAT_OBJECT(player))->screen_y;
	return back;
}

/* a man in a suit that has its helmet yet: beaten, it loses it and is the next type, for one blow more */
static bool helmeted(unsigned type)
{
	return type == 21u || type == 23u || type == 25u;
}

/* one that flies, with code of its own (fly) */
static bool flyer(unsigned type)
{
	return type == 19u || type == 20u;
}

/* an enemy with few animations, which has none of being sent flying (the zombies have) */
static bool few(unsigned type)
{
	return type >= 10u && type != 18u;
}

/* a zombie, which comes up out of the ground */
static bool zombie(unsigned type)
{
	return type == 9u || type == 18u;
}

static goon *goon_of(uint32_t object)
{
	return &g_goons[((object - OBJECT_ADDRESS(0)) / 0x50u) & 63u];
}

/* ---- the goon's block ---- */

static uint32_t animation_address(unsigned number)
{
	const uint32_t block = mod_goon_block_of(g_block);

	return number < DATA32(block) ? DATA32(block + 4u + 4u * number) : DATA32(block + 4u);
}

static uint32_t behaviour(void)        /* 88 bytes: 5 entries of 8, 4 ranges of 12; then 5 waits, its life, its points */
{
	const uint32_t block = mod_goon_block_of(g_block);

	return block + 4u + 4u * DATA32(block);
}

/* ---- the Japanese set's points (JAPANESE SCORES) ---- */

/* An entry of the Japanese set's score table, as points (its BCD word: 0, 1, 2, 3, 5, 10 ... 200) */
static unsigned japanese_score_entry(unsigned entry)
{
	const unsigned high = mod_japanese_byte("score_additions", 2u * (entry & 0x7Fu), 0u);
	const unsigned low = mod_japanese_byte("score_additions", 2u * (entry & 0x7Fu) + 1u, 1u);

	return 1000u * (high >> 4) + 100u * (high & 15u) + 10u * (low >> 4) + (low & 15u);
}

/* With JAPANESE SCORES, what a seat's player beat gives it past the turtle game's one point (which it has had): the
   entry of that set's table its record names (a goon's setup's, which the converter's patches make the Japanese
   set's: its block's points byte), or a boss's own entry */
static void japanese_points(unsigned seat, unsigned entry)
{
	const unsigned points = JAPANESE(SCORES) ? japanese_score_entry(entry) : 1u;

	if (points > 1u)
		mod_add_points(seat & 7u, points - 1u);
}

void mod_goon_japanese_points(uint32_t enemy, unsigned seat)
{
	const goon *g;
	unsigned block;
	uint32_t address;

	if (!JAPANESE(SCORES) || enemy < OBJECT_ADDRESS(0) || (OBJECT(enemy)->kind & 0x7Fu) != GOON_KIND)
		return;
	g = goon_of(enemy);
	block = g->block ? g->block : g->type;
	if (g->hat || block >= MOD_GOON_TYPES || (address = mod_goon_block_of(block)) == 0u)
		return;
	japanese_points(seat, DATA8(address + 4u + 4u * DATA32(address) + 94u));
}

/* ---- small things ---- */

static void play(uint32_t object, goon *g, unsigned number)
{
	if (g->animation == number)
		return;
	g->animation = (uint8_t)number;
	g->shown = 0u;
	set_animation(0u, object, animation_address(number));
}

static void replay(uint32_t object, goon *g, unsigned number)
{
	g->animation = 0xFFu;
	play(object, g, number);
}

/* one of the other game's sounds, which its own sound board plays when the game is built with it (the word that
   game's program queues for it); else the turtle game's sound named, if one is */
static void effect(unsigned word, uint8_t otherwise)
{
	if (!mod_sound_command(word) && otherwise)
		queue_sound(otherwise);
}

static unsigned roll(uint32_t object)
{
	return (unsigned)random_below(0x100u, object) & 0xFFu;
}

/* the players in play, as the other game's tables have them by: 1 to 4 (with more, as for 4: players_all) */
static unsigned players_all(void);

static unsigned players(void)
{
	const unsigned count = players_all();

	return count < 4u ? count : 4u;
}

/* ... and all of them, 1 to 8 */
static unsigned players_all(void)
{
	unsigned count = 0;

	for (unsigned player = 0; player < SEATS; player++)
		count += (players_in_play >> player) & 1u;
	return count ? count : 1u;
}

/* the enemies' walking speed, as the other game has it in play: a pixel a frame, a little more with more players */
static int walk_speed(void)
{
	return 0xF8 + 6 * (int)(players() - 1u);
}

static bool in_play(unsigned player)
{
	return player < SEATS && (players_in_play & (1u << player)) != 0u && OBJECT(SEAT_OBJECT(player))->flags != 0u;
}

/* Where another object is from this one, across and in depth: by their places on the screen, which the engine
   works out for every object. Their places in the area are no measure of it: a player's are kept in another way
   than an enemy's, the screen's scroll apart. */
static int across(uint32_t object, uint32_t other)
{
	return (int)(int16_t)OBJECT(other)->screen_x - (int)(int16_t)OBJECT(object)->screen_x;
}

static int in_depth(uint32_t object, uint32_t other)
{
	return (int)(int16_t)OBJECT(other)->screen_y - (int)(int16_t)OBJECT(object)->screen_y;
}

static unsigned nearest_player(uint32_t object)
{
	unsigned nearest = NOBODY;
	int least = 0;

	for (unsigned player = 0; player < SEATS; player++)
	{
		int distance;

		if (!in_play(player))
			continue;
		distance = abs(across(object, SEAT_OBJECT(player))) + abs(in_depth(object, SEAT_OBJECT(player)));
		if (nearest == NOBODY || distance < least)
		{
			nearest = player;
			least = distance;
		}
	}
	return nearest;
}

static void face(uint32_t object, int toward_x)
{
	if (toward_x < 0)
		OBJECT(object)->flags |= 0x40u;
	else if (toward_x > 0)
		OBJECT(object)->flags &= (uint8_t)~0x40u;
}

static void stand_still(uint32_t object)
{
	OBJECT(object)->x_speed = 0;
	OBJECT(object)->y_speed = 0;
}

/* speeds at (dx, dy) of 'speed' in all, and the walk animation for the way it goes */
static void aim(uint32_t object, goon *g, int dx, int dy, int speed, unsigned run)
{
	const int ax = abs(dx), ay = abs(dy);
	const int length = (ax > ay ? ax + ay / 2 : ay + ax / 2);

	if (!length)
	{
		stand_still(object);
		return;
	}
	OBJECT(object)->x_speed = (int16_t)(dx * speed / length);
	OBJECT(object)->y_speed = (int16_t)(dy * speed / length);
	face(object, dx);
	/* (the goon has one walk, and the zombie; the one with a hat walks sideways level with its target in depth, else seen from the
	   front or from the back by where its target is) */
	play(object, g, run ? run : g->type == 0u || (g->type >= 9u && g->type <= 12u) || (g->type >= 16u && g->type != 29u) || abs(g->depth_to_target) < 0x10 ? A_WALK
		: g->depth_to_target > 0 ? A_WALK_BACK : A_WALK_FRONT);
}

static bool on_screen(uint32_t object)
{
	return OBJECT(object)->screen_x >= 0x68u && OBJECT(object)->screen_x < 0x198u;
}

/* ---- in the air ---- */

static bool in_air(uint32_t object)
{
	/* (above its floor by up to 224: further is under it, the height having gone round) */
	const uint16_t above = (uint16_t)(OBJECT(object)->height - ((uint16_t)OBJECT(object)->floor_height << 8));

	return above != 0u && above < 0xE000u;
}

/* a frame in the air under a gravity; true when it is on its floor (again) */
static bool fall(uint32_t object, int gravity)
{
	move_object_with_height_blocked(object);
	OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed - gravity);
	if (in_air(object))
		return false;
	OBJECT(object)->height = (uint16_t)((uint16_t)OBJECT(object)->floor_height << 8);
	OBJECT(object)->height_speed = 0;
	return true;
}

/* ---- thinking ---- */

static void start_attack(uint32_t object, goon *g, unsigned action)
{
	/* for tests: TMNT_GOONS_ACTION names (in hex) the one attack it makes, whichever its behaviour picks */
	if (getenv("TMNT_GOONS_ACTION"))
		action = (unsigned)strtoul(getenv("TMNT_GOONS_ACTION"), NULL, 16);
	g->action = (uint8_t)action;
	g->step = 0u;
	g->move = NO_MOVE;
	stand_still(object);
	OBJECT(object)->routine = ATTACK;
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "goon %u frame %llu starts attack %02x (its target %d across, %d in depth, at height %u)\n",
			(unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u), (unsigned long long)tmnt_board.frame, action,
			g->target < NOBODY ? across(object, SEAT_OBJECT(g->target)) : 0, g->target < NOBODY ? in_depth(object, SEAT_OBJECT(g->target)) : 0,
			g->target < NOBODY ? OBJECT(SEAT_OBJECT(g->target))->height_whole : 0u);
}

/* one of four by their chances, as the other game takes one: from the last, the roll less each chance passed */
static unsigned choose(uint32_t object, uint32_t choices, uint32_t chances)
{
	unsigned left = roll(object);

	for (int choice = 3; choice > 0; choice--)
	{
		const unsigned chance = DATA8(chances + (unsigned)choice);

		if (left < chance)
			return DATA8(choices + (unsigned)choice);
		left -= chance;
	}
	return DATA8(choices);
}

/* The other game's way of sharing a player out between its enemies (its enemy_think): a player has two sides, and
   an enemy's place in its behaviour's five entries of moves says where it stands with its target:
     0  coming at it. Within 64 of it both ways it takes a side of it, the nearer one if it is free (1); with both
        sides taken it stays away (2);
     1  it has a side: it lines up on that side and attacks. 80 away it gives the side back (0); when its target
        goes down it gives it back and backs off (3);
     2  both sides were taken: it keeps its distance until one is free (0);
     3  backing off from a target that is down, until it is up again (0).
   The sides and the count of enemies after a player are told from the goons themselves, each frame. */

static bool live(const goon *other)
{
	return !other->hat && other->seen != 0u && tmnt_board.frame + 1u - other->seen <= 1u;
}

static unsigned sides_taken(unsigned player)
{
	unsigned sides = 0;

	for (unsigned number = 0; number < 64u; number++)
		if (live(&g_goons[number]) && (g_goons[number].side & 0x7Fu) == player + 1u)
			sides |= (g_goons[number].side & 0x80u) ? 0x40u : 0x80u;
	return sides;
}

/* the goons after a player (not this one), and how many there are in all */
static unsigned attackers(unsigned player, const goon *but, unsigned *all)
{
	unsigned count = 0;

	*all = 0u;
	for (unsigned number = 0; number < 64u; number++)
		if (live(&g_goons[number]))
		{
			++*all;
			count += &g_goons[number] != but && g_goons[number].target == player;
		}
	return count;
}

/* gives back the side it took and comes at its target again */
static void leave_side(goon *g)
{
	g->side = 0u;
	g->entry = 0u;
	g->move = NO_MOVE;
}

/* its target: the nearest player or, when as many are after that one as its share of them (the goons shared out
   between the players), the one the fewest are after */
static unsigned pick_target(uint32_t object, goon *g)
{
	const unsigned nearest = nearest_player(object);
	unsigned all = 0, picked = nearest, fewest;

	if (nearest > 3u)
		return nearest;
	fewest = attackers(nearest, g, &all);
	if (fewest < (all + players() - 1u) / players())
		return nearest;
	for (unsigned player = 0; player < SEATS; player++)
		if (in_play(player) && attackers(player, g, &all) < fewest)
		{
			picked = player;
			fewest = attackers(player, g, &all);
		}
	return picked;
}

static void think(uint32_t object, goon *g)
{
	uint32_t target, entry;
	int dx, dy, ax, ay;
	bool down;

	if (g->retarget == 0u || --g->retarget == 0u || !in_play(g->target))
	{
		const unsigned picked = pick_target(object, g);

		g->retarget = 16u;
		if (picked != g->target)
		{
			if (g->entry == 1u)
				leave_side(g);
			g->target = (uint8_t)picked;
		}
	}
	if (in_air(object))             /* (it came in above its floor: down first) */
	{
		fall(object, 0x40);
		return;
	}
	if (g->target >= NOBODY)
	{
		g->side = 0u;
		stand_still(object);
		play(object, g, A_STAND);
		return;
	}
	target = SEAT_OBJECT(g->target);
	dx = across(object, target);
	dy = in_depth(object, target);
	ax = abs(dx);
	ay = abs(dy);
	g->depth_to_target = (int8_t)(dy > 127 ? 127 : dy < -127 ? -127 : dy);
	down = OBJECT(target)->routine == 4u;       /* (hit, down or held) */

	/* where it stands with its target */
	switch (g->entry)
	{
	case 0:
		if (sides_taken(g->target) == 0xC0u)
		{
			g->entry = 2u;
			g->move = NO_MOVE;
		}
		else if (ax < 0x40 && ay < 0x40)
		{
			const unsigned taken = sides_taken(g->target);
			const bool left = dx >= 0 ? (taken & 0x40u) == 0u : (taken & 0x80u) != 0u;     /* (the side it is on, if free) */

			g->side = (uint8_t)((g->target + 1u) | (left ? 0x80u : 0u));
			g->entry = 1u;
			g->move = NO_MOVE;
		}
		break;
	case 1:
		if (ax >= 0x50 || ay >= 0x50)
			leave_side(g);
		break;
	case 2:
		if (sides_taken(g->target) != 0xC0u)
		{
			g->entry = 0u;
			g->move = NO_MOVE;
		}
		break;
	default:
		break;
	}
	if (down && g->entry == 1u)
	{
		leave_side(g);
		g->entry = 3u;
	}

	/* an attack, in the middle of a move: on the screen, both on their floors, the player up and in one of its
	   ranges, by the range's chance */
	if (g->move != NO_MOVE && !down && on_screen(object) && OBJECT(target)->height_whole == OBJECT(target)->floor_height)
		for (unsigned number = 0; number < 4u; number++)
		{
			const uint32_t range = behaviour() + 40u + 12u * number;

			if ((unsigned)ay > DATA8(range) || (unsigned)ax < DATA8(range + 1u) || (unsigned)ax > DATA8(range + 2u))
				continue;
			if (roll(object) < DATA8(range + 3u))
			{
				face(object, dx);
				start_attack(object, g, choose(object, range + 4u, range + 8u));
				return;
			}
			break;
		}

	/* else its move: a new one from its entry when it has none */
	if (g->move == NO_MOVE)
	{
		entry = behaviour() + 8u * (g->entry < 5u ? g->entry : 0u);
		g->move = (uint8_t)choose(object, entry, entry + 4u);
		if (getenv("TMNT_GOONS_MOVE"))          /* (for tests: every move the one named, in hex) */
			g->move = (uint8_t)strtoul(getenv("TMNT_GOONS_MOVE"), NULL, 16);
		g->step = 0u;
		g->timer = 0xFFu;
		g->aim = 1u;
	}
	switch (g->move)
	{
	default:
	case 0:         /* straight at its target, aiming again every 8 frames, until within 32 of it both ways */
		if (g->step == 0u)
		{
			/* (the walk starts after a delay the enemies take in turn: here by the object's place) */
			g->aim = (uint8_t)(1u + 8u * (((object - OBJECT_ADDRESS(0)) / 0x50u) & 3u));
			g->step = 1u;
		}
		if (ax < 0x20 && ay < 0x20)
		{
			stand_still(object);
			face(object, dx);
			play(object, g, A_STAND);
		}
		else if (--g->aim == 0u)
		{
			/* (each on a line of its own in depth, so that those that come in together do not walk as one) */
			const int line = ax > 0x30 ? 12 * ((int)(((object - OBJECT_ADDRESS(0)) / 0x50u) % 3u) - 1) : 0;

			g->aim = 8u;
			aim(object, g, dx, dy + line, walk_speed(), 0u);
		}
		break;
	case 1:         /* on its side of its target: out to 32 from it across, level with it in depth, then in to 16 short */
	{
		const bool left = (g->side & 0x80u) != 0u;

		if (ay >= 3 && ax < 0x20)                       /* (too near to go round: out on its side first) */
			aim(object, g, left ? -1 : 1, 0, walk_speed(), 0u);
		else if (ay >= 3 && left != (dx > 0))           /* (on the other side: across to its own) */
			aim(object, g, left ? -1 : 1, 0, walk_speed(), 0u);
		else if (ay >= 3)
			aim(object, g, 0, dy, walk_speed(), 0u);
		else if (ax >= 0x10)
			aim(object, g, dx, 0, walk_speed(), 0u);
		else
		{
			stand_still(object);
			play(object, g, A_STAND);
		}
		face(object, dx);
		if (--g->timer == 0u)
			g->move = NO_MOVE;
		break;
	}
	case 2:         /* its distance kept: away within 80 across and 32 in depth, closer beyond 112 or 64 */
		if (ax < 0x50 && ay < 0x20)
			aim(object, g, -dx ? -dx : 1, -dy, walk_speed(), 0u);
		else if (ax >= 0x70 || ay >= 0x40)
		{
			if (--g->aim == 0u)
			{
				g->aim = 16u;
				aim(object, g, dx, dy, walk_speed(), 0u);
			}
		}
		else
		{
			stand_still(object);
			play(object, g, A_STAND_OVER);
			g->aim = 1u;
		}
		face(object, dx);
		if (--g->timer == 0u)
			g->move = NO_MOVE;
		break;
	case 3:         /* backs away for 32 frames at 1 a frame, stands 64, and comes again once its target is up */
		if (g->step == 0u)
		{
			aim(object, g, -dx ? -dx : 1, -dy, 0x100, 0u);
			g->timer = 0x20u;
			g->step = 1u;
		}
		else if (g->step == 1u)
		{
			if (--g->timer == 0u)
			{
				stand_still(object);
				play(object, g, OBJECT(target)->health_bars != 0u ? A_STAND : A_STAND_OVER);
				g->timer = 0x40u;
				g->step = 2u;
			}
		}
		else if (g->timer != 0u)
			g->timer--;
		else if (!down)
		{
			g->entry = 0u;
			g->move = NO_MOVE;
		}
		face(object, dx);
		break;
	case 4:         /* stands */
		stand_still(object);
		play(object, g, A_STAND);
		if (--g->timer == 0u)
			g->move = NO_MOVE;
		break;
	case 5:         /* toward its target across for 64 frames, at 3/4 a frame */
		if (g->step == 0u)
		{
			aim(object, g, dx ? dx : 1, 0, 0xC0, 0u);
			g->timer = 0x40u;
			g->step = 1u;
		}
		if (--g->timer == 0u)
		{
			stand_still(object);
			g->move = NO_MOVE;
		}
		break;
	case 6:         /* round its target: at an angle to it, one way round or the other, at half speed in depth */
		if (g->step == 0u)
		{
			g->way_round = (uint8_t)(roll(object) < 0x80u);
			g->step = 1u;
		}
		if ((OBJECT(object)->contacts & 0x1Eu) != 0u)   /* (stopped: the other way round) */
			g->way_round = !g->way_round;
		/* (the way to its target turned by 5/16 of a turn one way, 3/16 the other) */
		if (g->way_round)
			aim(object, g, (-383 * dx - 924 * dy) / 1000, (924 * dx - 383 * dy) / 1000, walk_speed(), 0u);
		else
			aim(object, g, (383 * dx + 924 * dy) / 1000, (-924 * dx + 383 * dy) / 1000, walk_speed(), 0u);
		OBJECT(object)->y_speed = (int16_t)(OBJECT(object)->y_speed / 2);
		face(object, dx);
		if (--g->timer == 0u)
			g->move = NO_MOVE;
		break;
	case 0x0D:      /* round what it cannot cross (taken when something stops its walk): for 96 frames at an angle to its
	                   target, a random way round, the other way each time it is stopped; stopped a third time, straight on
	                   for 16 frames, along what stops it; then its side of its target given back */
		if (g->step == 0u)
		{
			g->way_round = (uint8_t)(roll(object) < 0x80u);
			g->paces = 3u;
			g->timer = 0x60u;
			g->stuck = 0u;
			g->step = 1u;
		}
		if (--g->timer == 0u)
		{
			leave_side(g);
			g->move = NO_MOVE;
			break;
		}
		if (g->step == 2u)
			break;
		if (g->stuck >= 2u)
		{
			g->stuck = 0u;
			if (--g->paces == 0u)
			{
				const bool across = (OBJECT(object)->contacts & 0x18u) != 0u;   /* (stopped going across: in depth) */

				stand_still(object);
				if (across)
					OBJECT(object)->y_speed = dy < 0 ? -0x100 : 0x100;
				else
					OBJECT(object)->x_speed = dx < 0 ? -0x100 : 0x100;
				g->timer = 0x10u;
				g->step = 2u;
				break;
			}
			g->way_round = !g->way_round;
		}
		if (g->way_round)
			aim(object, g, (-383 * dx - 924 * dy) / 1000, (924 * dx - 383 * dy) / 1000, walk_speed(), 0u);
		else
			aim(object, g, (383 * dx + 924 * dy) / 1000, (-924 * dx + 383 * dy) / 1000, walk_speed(), 0u);
		OBJECT(object)->y_speed = (int16_t)(OBJECT(object)->y_speed / 2);
		break;
	case 8:         /* level with its target in depth, then to and fro before it: 32 frames a way at 1 a frame, 4 ways */
		if (g->step == 0u)
		{
			if (ay >= 3)
				aim(object, g, 0, dy, walk_speed(), 0u);
			else
			{
				aim(object, g, dx ? dx : 1, 0, 0x100, 0u);
				g->timer = 0x20u;
				g->paces = 4u;
				g->step = 1u;
			}
			if (g->step == 0u && --g->timer == 0u)
				g->move = NO_MOVE;
		}
		else if (--g->timer == 0u)
		{
			if (--g->paces == 0u)
			{
				stand_still(object);
				g->move = NO_MOVE;
			}
			else
			{
				OBJECT(object)->x_speed = (int16_t)-OBJECT(object)->x_speed;
				g->timer = 0x20u;
			}
		}
		face(object, dx);
		break;
	case 9:         /* stands still (its target is down); once its target is up, comes at it again (that game's
	                   enemy_wait_for_target_to_stand: its approach's state back to 0. Without it, one whose state-3
	                   row has no other move, Channel 6's robot, stood there for good) */
		stand_still(object);
		play(object, g, A_STAND);
		if (!down)
		{
			g->entry = 0u;
			g->move = NO_MOVE;
		}
		else if (--g->timer == 0u)
			g->move = NO_MOVE;
		break;
	case 0x0A:      /* level with its target in depth, then toward it across to 32 short of it, 1 a frame */
		if (ay >= 3)
			aim(object, g, 0, dy, 0x100, 0u);
		else if (ax >= 0x20)
			aim(object, g, dx, 0, 0x100, 0u);
		else
		{
			stand_still(object);
			play(object, g, A_STAND);
		}
		face(object, dx);
		if (--g->timer == 0u)
			g->move = NO_MOVE;
		break;
	case 0x0C:      /* to a point 80 to its side of its target, aiming again every 8 frames; level with it in depth, at it */
		if (g->step == 0u)
		{
			g->aim = (uint8_t)(1u + 8u * (((object - OBJECT_ADDRESS(0)) / 0x50u) & 3u));
			g->step = 1u;
		}
		if (--g->aim == 0u)
		{
			g->aim = 8u;
			if (ay >= 8)
				aim(object, g, dx + (dx >= 0 ? -0x50 : 0x50), dy, walk_speed(), 0u);
			else
				aim(object, g, dx, dy, walk_speed(), 0u);
		}
		break;
	case 7:         /* the rush: runs at its target across, 2 a frame; within 64 of it, slows to a stop in its last 8 frames */
		if (g->step == 0u)
		{
			aim(object, g, dx ? dx : 1, 0, 0x200, A_RUN);
			g->timer = 0x40u;
			g->step = 1u;
		}
		if (g->step == 1u)
		{
			if (--g->timer == 0u)
				g->move = NO_MOVE;
			else if (ax <= 0x40)
			{
				g->timer = ay < 0x10 || (tmnt_board.frame & 0x80u) == 0u ? 8u : 0x28u;
				g->step = 2u;
			}
		}
		else
		{
			if (--g->timer < 8u)
				OBJECT(object)->x_speed = (int16_t)(OBJECT(object)->x_speed + (OBJECT(object)->x_speed > 0 ? -0x20 : 0x20));
			if (g->timer == 0u)
			{
				stand_still(object);
				g->move = NO_MOVE;
			}
		}
		break;
	}
	{
		/* (walking and not moving, something stops it: after 8 frames of that on its way to its target it goes
		   round, as there before ground it cannot cross) */
		const uint32_t from_x = OBJECT(object)->x, from_y = OBJECT(object)->y;

		move_object_blocked(object);
		if ((OBJECT(object)->x_speed != 0 || OBJECT(object)->y_speed != 0) && OBJECT(object)->x == from_x && OBJECT(object)->y == from_y)
			g->stuck = (uint8_t)(g->stuck < 255u ? g->stuck + 1u : 255u);
		else
			g->stuck = 0u;
		if (g->stuck >= 8u && (g->move == 0u || g->move == 1u || g->move == 5u || g->move == 0x0Au || g->move == 0x0Cu))
		{
			if (getenv("TMNT_GOONS_LOG"))
				fprintf(stderr, "goon %u frame %llu is stopped (contacts %02x): it goes round\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
					(unsigned long long)tmnt_board.frame, OBJECT(object)->contacts);
			g->move = 0x0Du;
			g->step = 0u;
		}
	}
}

/* ---- the jump ---- */

/* The other game's rank as far as it can be told here: the difficulty's term and the players' (of the scene's and
   the time's there are none), at most 1F */
static unsigned rank(void)
{
	/* (its players' term goes on rising past four as it rises from three to four: 3 a player more there) */
	const unsigned more = players_all() > 4u ? players_all() - 4u : 0u;
	const unsigned sum = DATA8(behaviour() + 176u) + DATA8(behaviour() + 177u + (players() - 1u))
		+ more * (unsigned)(DATA8(behaviour() + 177u + 3u) - DATA8(behaviour() + 177u + 2u));

	return sum < 0x1Fu ? sum : 0x1Fu;
}

/* ---- the grab ---- */

/* The hold is the turtle game's own (a turtle held by a Foot soldier, turtle_held: its prompt, a bar lost every
   128 frames, eight presses to break free, when it throws its holder off: OBJECT(holder)->state 3). The goon is
   drawn holding an extra character by its own animation of holding that one, in the player's place, the player
   showing nothing; behind a turtle it stands, and the turtle shows its held animation without the Foot soldier
   in it (mod_animation, by mod_set_held_by_goon). */

/* the other game's character (Marge, Homer, Bart, Lisa: 0-3) of a player's extra character; under 0 for a turtle */
static int held_character(unsigned player)
{
	static const int8_t k_theirs[4] = { 3, 2, 0, 1 };      /* (the extra characters are Lisa, Bart, Marge, Homer) */

	return mod_player_character[player & 7u] >= 4u ? k_theirs[mod_player_character[player & 7u] & 3u] : -1;
}

static void let_go(goon *g)
{
	if (g->holding)
		mod_set_held_by_goon(g->holding - 1u, 0);
	g->holding = 0u;
}

static void grab(uint32_t object, goon *g, uint32_t turtle)
{
	const unsigned player = g->target & 7u;

	/* (what the game's check of the attacks does when a blow lands, the blow a hold: hit 0E) */
	mod_set_held_by_goon(player, 1);
	OBJECT(turtle)->flags &= (uint8_t)~2u;
	OBJECT(turtle)->hit_routine = (uint16_t)(((uint32_t)OBJECT(turtle)->routine << 8) | OBJECT(turtle)->state);
	OBJECT(turtle)->routine = 4u;
	OBJECT(turtle)->state = 0u;
	OBJECT(turtle)->turtle.hit_by = object;
	OBJECT(turtle)->hit = (uint8_t)(0x0Eu | ((OBJECT(object)->flags & 0x40u) ? 0x80u : 0u));
	OBJECT(object)->state = 0u;
	OBJECT(object)->attack = 0u;
	OBJECT(object)->flags &= (uint8_t)~0xCu;
	stand_still(object);
	g->holding = (uint8_t)(player + 1u);
	g->squeeze = 60u;
	/* its place: the player's when it is drawn holding it; else just behind */
	OBJECT(object)->y += (uint32_t)(in_depth(object, turtle) * 256);
	if (held_character(player) >= 0)
	{
		OBJECT(object)->x += (uint32_t)(across(object, turtle) * 256);
		replay(object, g, g->type == 16u ? G_HOLD + (unsigned)held_character(player)
			: g->type >= 5u ? A_FAT_HOLD + (unsigned)held_character(player) : A_HOLD + 2u * (unsigned)held_character(player));
	}
	else
	{
		OBJECT(object)->x += (uint32_t)((across(object, turtle) + ((OBJECT(object)->flags & 0x40u) ? 12 : -12)) * 256);
		replay(object, g, A_WAIT);
	}
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "goon %u frame %llu takes hold of player %u\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame, player);
}

/* holding: until the player breaks free (it throws the goon off: state 3), is beaten or is held no more; on its
   turn it squeezes. False when it holds no more */
static bool hold(uint32_t object, goon *g)
{
	const unsigned player = g->holding - 1u;
	const uint32_t turtle = SEAT_OBJECT(player);
	const int theirs = held_character(player);
	const bool thrown_off = OBJECT(object)->state == 3u && OBJECT(turtle)->routine != 4u;

	if (OBJECT(object)->state == 3u || OBJECT(turtle)->routine != 4u || OBJECT(turtle)->turtle.hit_by != object
		|| OBJECT(turtle)->turtle.reaction_step != 0u
		|| (OBJECT(turtle)->state != 0u && OBJECT(turtle)->turtle.hit_reaction != 0x0Eu))
	{
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "goon %u frame %llu lets go of player %u%s (its routine %u state %u reaction %02x step %u bars %u; state %u)\n",
				(unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u), (unsigned long long)tmnt_board.frame, player,
				thrown_off ? ", thrown off" : "", OBJECT(turtle)->routine, OBJECT(turtle)->state, OBJECT(turtle)->turtle.hit_reaction,
				OBJECT(turtle)->turtle.reaction_step, OBJECT(turtle)->health_bars, OBJECT(object)->state);
		let_go(g);
		OBJECT(object)->state = 0u;
		/* (out of the player's place, where it was drawn holding it: no range of its attacks is that near) */
		if (abs(across(object, turtle)) < 2)
			OBJECT(object)->x += (uint32_t)(((OBJECT(object)->flags & 0x40u) ? 12 : -12) * 256);
		if (thrown_off)         /* the player broke free: a blow's worth of its life, and it is hurt (the fat goon,
		                           which loses half as much again there, two blows' worth, and is knocked down) */
		{
			if (OBJECT(object)->health != 0u)
				OBJECT(object)->health--;
			if (g->type >= 5u && OBJECT(object)->health != 0u)
				OBJECT(object)->health--;
			OBJECT(object)->attacker = (uint16_t)turtle;
			OBJECT(object)->flags &= (uint8_t)~2u;
			OBJECT(object)->routine = HIT;
			g->thrown = g->type >= 5u ? 2u : 1u;
			return true;        /* (hit, the next frame) */
		}
		return false;
	}
	mod_set_held_by_goon(player, 1);
	if (theirs >= 0)
	{
		if (g->type == 16u)             /* (the zombie's goes round of its own) */
			play(object, g, G_HOLD + (unsigned)theirs);
		else if (g->type >= 5u)         /* (the fat goon's hold is one animation, again and again; its squeeze sounds
		                                   every 16 frames) */
		{
			if ((tmnt_board.frame & 15u) == 0u)
				effect(MOD_SOUND_LANDING, 0u);
			if (OBJECT(object)->frame_time == 0u)
				replay(object, g, A_FAT_HOLD + (unsigned)theirs);
		}
		else if (g->animation == A_HOLD + 2u * (unsigned)theirs + 1u)
		{
			if (OBJECT(object)->frame_time == 0u)       /* the squeeze's end: back to holding */
				replay(object, g, A_HOLD + 2u * (unsigned)theirs);
		}
		else if (--g->squeeze == 0u)
		{
			g->squeeze = 60u;
			replay(object, g, A_HOLD + 2u * (unsigned)theirs + 1u);
		}
	}
	return true;
}

/* how far into an animation its strike's box comes: the time of its frames before the first that has one */
static unsigned strikes_at(unsigned number)
{
	uint32_t frame = animation_address(number);
	unsigned time = 0;

	for (unsigned count = 0; count < 32u && DATA8(frame) != 0u && (DATA8(frame + 8u) & 0x80u) != 0u; count++, frame += 10u)
		time += DATA8(frame);
	return time;
}

/* how long an animation is, once through (one that goes round never comes to an end of its own) */
static unsigned time_of(unsigned number)
{
	uint32_t frame = animation_address(number);
	unsigned time = 0;

	for (unsigned count = 0; count < 32u && DATA8(frame) != 0u; count++)
	{
		time += DATA8(frame);
		frame += (DATA8(frame + 8u) & 0x80u) != 0u ? 10u : 18u;
	}
	return time < 255u ? time : 255u;
}

/* whether an animation goes round */
static bool goes_round(unsigned number)
{
	uint32_t frame = animation_address(number);

	for (unsigned count = 0; count < 32u && DATA8(frame) != 0u; count++)
		frame += (DATA8(frame + 8u) & 0x80u) != 0u ? 10u : 18u;
	return DATA8(frame + 1u) != 0u;
}

/* whether the animation it shows is over: at its end, or once round */
static bool over(uint32_t object, const goon *g)
{
	return goes_round(g->animation) ? g->shown >= time_of(g->animation) : OBJECT(object)->frame_time == 0u;
}

/* A free object for a thing an enemy throws: one of its thrower's group, or, that group full (of Foot soldiers,
   mostly), of the fourth group or the second, where the things to pick up are. (The engine's check of the attacks
   goes through all of them alike.) Not zero when there is one */
static uint32_t free_for_thing(uint32_t thrower, uint32_t *thing)
{
	uint32_t free = 0;

	for (unsigned group = 0; group < 4u; group++)
		if (thrower >= object_groups[group] && thrower < object_groups[group] + ((uint32_t)object_group_counts[group] + 1u) * 0x50u)
		{
			take_free_object_in_group((uint16_t)group, thing, &free);
			break;
		}
	if (!free)
		take_free_object_in_group(3u, thing, &free);
	if (!free)
		take_free_object_in_group(1u, thing, &free);
	return free;
}

/* ---- the hat ---- */

/* The goon with a hat throws it from afar (its attack 06): the hat is an object of its own, the goon's kind here,
   that flies the way its thrower faces at 4.5 a frame for 32 frames and back for 32, striking a player it meets,
   and is gone; at once when it strikes or its thrower is hit. */

/* how far into its throw's animation the hat (or the bomb) leaves: the byte after its points in its block */
static unsigned hat_leaves_at(void)
{
	return DATA8(behaviour() + 95u);
}

static uint32_t throw_hat(uint32_t object)
{
	uint32_t hat = 0, free = 0;
	goon *h;

	free = free_for_thing(object, &hat);
	if (!free)
		return 0u;
	memcpy(OBJECT(hat), OBJECT(object), 0x50u);
	h = goon_of(hat);
	memset(h, 0, sizeof(*h));
	h->hat = 1u;
	h->type = 1u;
	h->block = (uint8_t)g_block;
	h->target = NOBODY;
	h->animation = 0xFFu;
	h->timer = 0x20u;
	h->its_hat = object;            /* (its thrower) */
	h->japanese_hat = goon_of(object)->japanese_hat;
	h->seen = tmnt_board.frame + 1u;
	/* (24 in front of its thrower, 32 up; a blow as its thrower's) */
	OBJECT(hat)->x += (uint32_t)(((OBJECT(object)->flags & 0x40u) ? -24 : 24) * 256);
	OBJECT(hat)->height = (uint16_t)(OBJECT(object)->height + 0x2000u);
	OBJECT(hat)->x_speed = (OBJECT(object)->flags & 0x40u) ? -0x480 : 0x480;
	OBJECT(hat)->y_speed = 0;
	OBJECT(hat)->height_speed = 0;
	OBJECT(hat)->flags = (uint8_t)((OBJECT(object)->flags & 0x40u) | 0x84u);
	OBJECT(hat)->attack = (OBJECT(object)->flags & 0x40u) ? 0x80u : 0u;
	OBJECT(hat)->health = 0u;
	OBJECT(hat)->health_bars = 0u;
	OBJECT(hat)->routine = HAT_OUT;
	OBJECT(hat)->state = 0u;
	g_goons[((hat - OBJECT_ADDRESS(0)) / 0x50u) & 63u].animation = A_HAT;
	set_animation(0u, hat, animation_address(A_HAT));
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "goon %u frame %llu throws its hat (object %u)%s\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame, (unsigned)((hat - OBJECT_ADDRESS(0)) / 0x50u),
			h->japanese_hat ? ", the Japanese set's kind" : "");
	return hat;
}

/* the hat for a frame */
static void run_hat(uint32_t hat, goon *h)
{
	const uint32_t thrower = h->its_hat;
	const bool thrower_hit = OBJECT(thrower)->flags == 0u || OBJECT(thrower)->routine == HIT || OBJECT(thrower)->routine == REACT;

	move_object(hat);
	if ((OBJECT(hat)->flags & 8u) != 0u || thrower_hit)     /* (its blow landed, or its thrower was hit) */
	{
		if (getenv("TMNT_GOONS_LOG") && (OBJECT(hat)->flags & 8u) != 0u)
			fprintf(stderr, "hat %u frame %llu strikes a player\n", (unsigned)((hat - OBJECT_ADDRESS(0)) / 0x50u),
				(unsigned long long)tmnt_board.frame);
		h->hat = 0u;
		remove_object(hat);
		return;
	}
	if (h->japanese_hat && (OBJECT(hat)->screen_x < 0x40u || OBJECT(hat)->screen_x >= 0x1C0u))
	{
		h->hat = 0u;            /* (the Japanese set's flies on till it is 64 past the screen's side) */
		remove_object(hat);
		return;
	}
	if (--h->timer != 0u)
		return;
	if (OBJECT(hat)->routine == HAT_OUT && h->japanese_hat)
		h->timer = 0x20u;       /* (and does not turn back) */
	else if (OBJECT(hat)->routine == HAT_OUT)
	{
		OBJECT(hat)->x_speed = (int16_t)-OBJECT(hat)->x_speed;
		OBJECT(hat)->flags ^= 0x40u;
		h->timer = 0x20u;
		OBJECT(hat)->routine = HAT_BACK;
	}
	else
	{
		h->hat = 0u;
		remove_object(hat);
	}
}

/* ---- the star ---- */

/* A ninja's throw (its attack 2D): the star is an object of its own that flies the way its thrower faces, 4 a
   frame, striking the player it meets, until that or the screen's side. The donut's small one is the same (its
   attack 3B). 'animation' is the thing's, of its thrower's set; 'forward' how far in front of it it starts. */
static uint32_t throw_star(uint32_t object, unsigned animation, int forward)
{
	uint32_t star = 0, free = 0;
	goon *t;

	free = free_for_thing(object, &star);
	if (!free)
		return 0u;
	memcpy(OBJECT(star), OBJECT(object), 0x50u);
	t = goon_of(star);
	memset(t, 0, sizeof(*t));
	t->hat = 3u;
	t->type = (uint8_t)g_type;
	t->block = (uint8_t)g_block;
	t->target = NOBODY;
	t->animation = 0xFFu;
	t->timer = 96u;
	t->seen = tmnt_board.frame + 1u;
	/* (in front of its thrower, 24 up) */
	OBJECT(star)->x += (uint32_t)(((OBJECT(object)->flags & 0x40u) ? -forward : forward) * 256);
	OBJECT(star)->height = (uint16_t)(OBJECT(object)->height + 0x1800u);
	OBJECT(star)->x_speed = (OBJECT(object)->flags & 0x40u) ? -0x400 : 0x400;
	OBJECT(star)->y_speed = 0;
	OBJECT(star)->height_speed = 0;
	OBJECT(star)->flags = (uint8_t)((OBJECT(object)->flags & 0x40u) | 0x84u);
	OBJECT(star)->attack = (OBJECT(object)->flags & 0x40u) ? 0x80u : 0u;
	OBJECT(star)->health = 0u;
	OBJECT(star)->health_bars = 0u;
	OBJECT(star)->routine = HAT_OUT;
	OBJECT(star)->state = 0u;
	set_animation(0u, star, animation_address(animation));
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "goon %u frame %llu throws a star (object %u)\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame, (unsigned)((star - OBJECT_ADDRESS(0)) / 0x50u));
	return star;
}

static void run_star(uint32_t star, goon *t)
{
	move_object(star);
	if (getenv("TMNT_GOONS_LOG") && (OBJECT(star)->flags & 8u) != 0u)
		fprintf(stderr, "star %u frame %llu strikes a player\n", (unsigned)((star - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame);
	if ((OBJECT(star)->flags & 8u) != 0u || --t->timer == 0u || (int16_t)OBJECT(star)->screen_x < 0x58
		|| (int16_t)OBJECT(star)->screen_x >= 0x1A8)
	{
		t->hat = 0u;
		remove_object(star);
	}
}

/* ---- the bomb ---- */

/* The goon with bombs throws one (its attack 1B): an object of its own that goes up and forward the way its thrower
   faces, 3 a frame across, and falls under a gravity of 60; where it lands it bursts, a blow to the players about
   it, and is gone at the burst's end. Its two animations are the last two of the goon's block. */
static uint32_t throw_bomb(uint32_t object)
{
	uint32_t bomb = 0, free = 0;
	goon *b;

	free = free_for_thing(object, &bomb);
	if (!free)
		return 0u;
	memcpy(OBJECT(bomb), OBJECT(object), 0x50u);
	b = goon_of(bomb);
	memset(b, 0, sizeof(*b));
	b->hat = 2u;
	b->type = (uint8_t)g_type;
	b->block = (uint8_t)g_block;
	b->target = NOBODY;
	b->animation = 0xFFu;
	b->seen = tmnt_board.frame + 1u;
	/* (24 in front of its thrower, 40 up) */
	OBJECT(bomb)->x += (uint32_t)(((OBJECT(object)->flags & 0x40u) ? -24 : 24) * 256);
	OBJECT(bomb)->height = (uint16_t)(OBJECT(object)->height + 0x2800u);
	OBJECT(bomb)->x_speed = (OBJECT(object)->flags & 0x40u) ? -0x300 : 0x300;
	OBJECT(bomb)->y_speed = 0;
	OBJECT(bomb)->height_speed = 0x200;
	OBJECT(bomb)->flags = (uint8_t)((OBJECT(object)->flags & 0x40u) | 0x80u);
	OBJECT(bomb)->attack = 0u;
	OBJECT(bomb)->health = 0u;
	OBJECT(bomb)->health_bars = 0u;
	OBJECT(bomb)->damage = 0x203u;          /* (its burst is three times an ordinary blow there: two bars every time, as
	                                           the mallet's) */
	OBJECT(bomb)->routine = BOMB_FLYING;
	OBJECT(bomb)->state = 0u;
	set_animation(0u, bomb, animation_address(DATA32(mod_goon_block_of(g_block)) - 2u));
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "goon %u frame %llu throws a bomb (object %u)\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame, (unsigned)((bomb - OBJECT_ADDRESS(0)) / 0x50u));
	return bomb;
}

static void run_bomb(uint32_t bomb, goon *b)
{
	if (OBJECT(bomb)->routine == BOMB_FLYING)
	{
		if (!fall(bomb, 0x60))
			return;
		/* landed: the burst, striking for the frames the engine takes to try every player */
		OBJECT(bomb)->x_speed = 0;
		OBJECT(bomb)->attack = (OBJECT(bomb)->flags & 0x40u) ? 0x80u : 0u;
		OBJECT(bomb)->flags = (uint8_t)((OBJECT(bomb)->flags & 0x40u) | 0x84u);
		set_animation(0u, bomb, animation_address(DATA32(mod_goon_block_of(g_block)) - 1u));
		effect(0x6F00u, 0x11u);         /* (its burst's sound there, or the turtle game's sound of a burst) */
		b->timer = 4u;
		OBJECT(bomb)->routine = BOMB_BURSTING;
		return;
	}
	if (getenv("TMNT_GOONS_LOG") && (OBJECT(bomb)->flags & 8u) != 0u && b->timer != 0u)
		fprintf(stderr, "bomb %u frame %llu its burst strikes a player\n", (unsigned)((bomb - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame);
	if (b->timer != 0u && --b->timer == 0u)
		OBJECT(bomb)->flags &= (uint8_t)~0xCu;
	if (OBJECT(bomb)->frame_time == 0u)
	{
		b->hat = 0u;
		remove_object(bomb);
	}
}

/* ---- the robot ---- */

/* The other game's seventh stage's robot (its src/enemies/robot.c). Its tables are in its block whole, and where
   each is in them, here (RB_*; the places its tables of sparks name are that program's, from RB_PLACE on).
   Its shocks are an animation each, the lightning in its frames; what strikes is sparks that are not seen: on the
   frames its table for the shock names, a box put where the record named says (in front of it and above the
   floor), for as long as the record's number has in its sparks' times.
   Its blows and its sparks strike twice as hard as an ordinary blow. Hit, it flashes and strikes back at once,
   out of the blows' reach, and then does what its table of that says by turns (send a part off, its blows, a
   shock, its combination...), the first and the fifth out of reach; beaten, it breaks down flashing, waits 64
   frames, and bursts into its eight pieces, which fly out, fall, bounce once and end in sparks.
   Not here: its music. */
#define RB_PLACE 0x7B10u
enum { RB_PIECES = 0x000, RB_SPARK_TIMES = 0x0BC, RB_SPARKS_ADVANCE = 0x106, RB_SPARKS_NEAR = 0x12C, RB_SPARKS_FAR = 0x166,
	RB_AFTER_HIT = 0x1A8, RB_STATUS = 0x1B0, RB_PART_SIZES = 0x212 };

static uint32_t robot_table(unsigned offset)
{
	return DATA32(behaviour() + 188u) + offset;
}

/* which frame of an animation shows after it has shown for a time */
static unsigned frame_shown(unsigned number, unsigned shown)
{
	uint32_t frame = animation_address(number);
	unsigned index = 0, time = 0;

	for (; index < 32u && DATA8(frame) != 0u; index++)
	{
		time += DATA8(frame);
		if (shown < time)
			break;
		frame += (DATA8(frame + 8u) & 0x80u) != 0u ? 10u : 18u;
	}
	return index;
}

/* a spark: a box that is not seen, where its record says from the robot, for the record's time */
static void robot_spark(uint32_t object, uint32_t record)
{
	uint32_t spark = 0;
	goon *s;
	const int across_it = DATA16S(record), up = DATA8(record + 4u);

	if (!free_for_thing(object, &spark))
		return;
	memcpy(OBJECT(spark), OBJECT(object), 0x50u);
	s = goon_of(spark);
	memset(s, 0, sizeof(*s));
	s->hat = 4u;
	s->type = (uint8_t)g_type;
	s->block = (uint8_t)g_block;
	s->target = NOBODY;
	s->animation = 0xFFu;
	s->seen = tmnt_board.frame + 1u;
	s->timer = DATA8(robot_table(RB_SPARK_TIMES) + (DATA8(record + 6u) & 3u));
	OBJECT(spark)->x += (uint32_t)(((OBJECT(object)->flags & 0x40u) ? -across_it : across_it) * 256);
	OBJECT(spark)->height = (uint16_t)((OBJECT(object)->floor_height + up) << 8);
	OBJECT(spark)->x_speed = 0;
	OBJECT(spark)->y_speed = 0;
	OBJECT(spark)->height_speed = 0;
	OBJECT(spark)->flags = (uint8_t)((OBJECT(object)->flags & 0x40u) | 0x04u);     /* (striking, not shown) */
	OBJECT(spark)->attack = (OBJECT(object)->flags & 0x40u) ? 0x80u : 0u;
	OBJECT(spark)->health = 0u;
	OBJECT(spark)->health_bars = 0u;
	OBJECT(spark)->shadow = 0u;
	OBJECT(spark)->routine = BOLT;
	OBJECT(spark)->state = 0u;
	set_animation(0u, spark, animation_address(DATA32(mod_goon_block_of(g_block)) - 2u));
}

static void robot_shock_start(uint32_t object, goon *g, unsigned animation)
{
	replay(object, g, animation);
	g->lying = 0u;          /* (the frame of it whose sparks are out, plus one) */
}

/* a frame of a shock: on a new frame of its animation, the spark its table has for it, and its sound on its
   seventh frame; true at its end */
static bool robot_shock(uint32_t object, goon *g, unsigned table)
{
	const unsigned frame = frame_shown(g->animation, g->shown);

	if (frame + 1u != g->lying && frame < 16u)
	{
		const unsigned place = DATA16(robot_table(table) + 2u * frame);

		g->lying = (uint16_t)(frame + 1u);
		if (frame == 6u)
			effect(0x2300u, 0u);
		if (place >= RB_PLACE && place < 0x8000u)
			robot_spark(object, robot_table(place - RB_PLACE));
	}
	return over(object, g);
}

/* its action's end: within the blows' reach again */
static void robot_over(uint32_t object, goon *g)
{
	OBJECT(object)->flags &= (uint8_t)~0xCu;
	OBJECT(object)->flags |= 2u;
	OBJECT(object)->colour = 0xFFu;
	stand_still(object);
	g->move = NO_MOVE;
	OBJECT(object)->routine = THINK;
}

/* the part it sends off: a thing of its own that hangs 92 above it, big, for 32 frames, then goes off into the
   back, half a pixel a frame for 22 frames of its 48, in the sizes its table has, with a sound */
static void robot_send_part(uint32_t object)
{
	uint32_t part = 0;
	goon *p;

	if (!free_for_thing(object, &part))
		return;
	memcpy(OBJECT(part), OBJECT(object), 0x50u);
	p = goon_of(part);
	memset(p, 0, sizeof(*p));
	p->hat = 9u;
	p->type = (uint8_t)g_type;
	p->block = (uint8_t)g_block;
	p->target = NOBODY;
	p->animation = 0xFFu;
	p->seen = tmnt_board.frame + 1u;
	p->timer = 0x20u;
	p->zoom = 0xC0u;        /* (a third of its size, as there: it grows as it comes) */
	OBJECT(part)->height = (uint16_t)(OBJECT(object)->height + 0x5C00u);
	OBJECT(part)->x_speed = 0;
	OBJECT(part)->y_speed = 0;
	OBJECT(part)->flags = (uint8_t)((OBJECT(object)->flags & 0x40u) | 0x80u);
	OBJECT(part)->attack = 0u;
	OBJECT(part)->health = 0u;
	OBJECT(part)->health_bars = 0u;
	OBJECT(part)->shadow = 0u;
	OBJECT(part)->colour = 0xFFu;
	OBJECT(part)->routine = PART;
	OBJECT(part)->state = 0u;
	set_animation(0u, part, animation_address(R_PART));
}

static void run_part(uint32_t part, goon *p)
{
	if (OBJECT(part)->state == 0u)
	{
		if (--p->timer != 0u)
			return;
		set_animation(0u, part, animation_address(R_PART_GOING));
		OBJECT(part)->y_speed = 0x80;
		effect(0x2300u, 0u);
		p->timer = 0x30u;
		OBJECT(part)->state = 1u;
		return;
	}
	move_object(part);
	if (--p->timer == 0u)
	{
		p->hat = 0u;
		p->zoom = 0u;
		remove_object(part);
		return;
	}
	if (p->timer == 0x1Au)
		OBJECT(part)->y_speed = 0;
	p->zoom = DATA8(robot_table(RB_PART_SIZES) + p->timer);         /* (its zoom by the frame, that program's table) */
}

/* a piece of the beaten robot: after its wait it shows, flying out (a pixel a frame its own way, up at its own
   speed) under a gravity of 40; landed, it bounces once (up at 2, a gravity of 30), and where it lands again it
   is sparks, to their end */
static void run_piece(uint32_t piece, goon *p)
{
	switch (OBJECT(piece)->state)
	{
	case 0:
		if (--p->timer == 0u)
		{
			OBJECT(piece)->flags |= 0x80u;
			OBJECT(piece)->state = 1u;
		}
		break;
	case 1:
		if (fall(piece, 0x40))
		{
			OBJECT(piece)->height_speed = 0x200;
			OBJECT(piece)->state = 2u;
		}
		break;
	case 2:
		if (fall(piece, 0x30) && OBJECT(piece)->height_speed <= 0)
		{
			stand_still(piece);
			set_animation(0u, piece, animation_address(DATA32(mod_goon_block_of(g_block)) - 1u));
			p->lying = (uint16_t)time_of(DATA32(mod_goon_block_of(g_block)) - 1u);
			OBJECT(piece)->state = 3u;
		}
		break;
	default:
		if (p->lying == 0u || --p->lying == 0u)
		{
			p->hat = 0u;
			remove_object(piece);
		}
		break;
	}
}

static void swarm_heading(uint32_t object, unsigned way, unsigned speed);

static void robot_burst(uint32_t object)
{
	effect(0x6E00u, 0u);
	for (unsigned number = 0; number < 8u; number++)
	{
		const uint32_t record = robot_table(RB_PIECES) + 4u * number;   /* (how fast up, its wait, its animation, its way) */
		uint32_t piece = 0;
		goon *p;

		if (!free_for_thing(object, &piece))
			break;
		memcpy(OBJECT(piece), OBJECT(object), 0x50u);
		p = goon_of(piece);
		memset(p, 0, sizeof(*p));
		p->hat = 8u;
		p->type = (uint8_t)g_type;
		p->block = (uint8_t)g_block;
		p->target = NOBODY;
		p->animation = 0xFFu;
		p->seen = tmnt_board.frame + 1u;
		p->timer = DATA8(record + 1u) ? DATA8(record + 1u) : 1u;
		OBJECT(piece)->height = (uint16_t)(OBJECT(object)->height + 0x4000u);
		OBJECT(piece)->height_speed = (int16_t)(DATA8(record) << 8);
		swarm_heading(piece, DATA8(record + 3u), 0x20u);
		OBJECT(piece)->flags = 0u;
		OBJECT(piece)->kind = GOON_KIND;
		OBJECT(piece)->attack = 0u;
		OBJECT(piece)->health = 0u;
		OBJECT(piece)->health_bars = 0u;
		OBJECT(piece)->colour = 0xFFu;
		OBJECT(piece)->routine = PIECE;
		OBJECT(piece)->state = 0u;
		set_animation(0u, piece, animation_address(DATA8(record + 2u) & 0x7Fu));
	}
}

/* the engine set it here: a blow landed on it */
static void robot_hit(uint32_t object, goon *g)
{
	OBJECT(object)->flags &= (uint8_t)~0xEu;
	effect(MOD_SOUND_HIT, 0xA8u);
	stand_still(object);
	g->move = NO_MOVE;
	leave_side(g);
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "goon %u frame %llu hit: the robot, type %u, bars %u, health %u\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame, g->type, OBJECT(object)->health_bars, OBJECT(object)->health);
	if (OBJECT(object)->health == 0u && OBJECT(object)->health_bars == 0u)
	{
		replay(object, g, R_BREAK);
		g->step = 2u;
	}
	else
	{
		OBJECT(object)->attack = (OBJECT(object)->flags & 0x40u) ? 0x80u : 0u;
		OBJECT(object)->flags |= 4u;    /* (its strike back) */
		replay(object, g, R_PUNCH);
		g->step = 0u;
	}
	OBJECT(object)->routine = ROBOT_HURT;
}

static void robot_hurt(uint32_t object, goon *g)
{
	OBJECT(object)->colour = (tmnt_board.frame & 1u) != 0u ? 0x07u : 0xFFu;        /* (flashing, in the sprite palette 7) */
	fall(object, 0x60);
	switch (g->step)
	{
	case 0:         /* (its strike back, to its end; then what its table says by turns) */
		if (!over(object, g))
			break;
		OBJECT(object)->flags &= (uint8_t)~0xCu;
		OBJECT(object)->colour = 0xFFu;
		g->swings--;
		g->action = DATA8(robot_table(RB_AFTER_HIT) + (g->swings & 7u));
		if ((DATA8(robot_table(RB_STATUS) + (g->swings & 7u)) & 4u) == 0u)
			OBJECT(object)->flags |= 2u;
		g->step = 0u;
		g->move = NO_MOVE;
		OBJECT(object)->routine = ATTACK;
		break;
	case 2:         /* (beaten: breaking down, to its animation's end) */
		if (over(object, g))
		{
			g->timer = 0x40u;
			g->step = 3u;
		}
		break;
	default:        /* (... its wait, and its pieces) */
		if (--g->timer == 0u)
		{
			OBJECT(object)->colour = 0xFFu;
			robot_burst(object);
			mod_enemy_beaten(object);
			remove_object(object);
		}
		break;
	}
}

/* A thing an enemy lets out that stays where it is put, in front of it and above or below its height, for its
   animation once through, striking on the frames of it that have a box (its thrower's set's animation). Not 0
   when there was an object for it */
static uint32_t put_thing(uint32_t object, unsigned animation, int forward, int up)
{
	uint32_t thing = 0;
	goon *t;
	int height;

	if (!free_for_thing(object, &thing))
		return 0u;
	memcpy(OBJECT(thing), OBJECT(object), 0x50u);
	t = goon_of(thing);
	memset(t, 0, sizeof(*t));
	t->hat = 4u;
	t->type = (uint8_t)g_type;
	t->block = (uint8_t)g_block;
	t->target = NOBODY;
	t->animation = 0xFFu;
	t->seen = tmnt_board.frame + 1u;
	t->timer = (uint8_t)time_of(animation);
	OBJECT(thing)->x += (uint32_t)(((OBJECT(object)->flags & 0x40u) ? -forward : forward) * 256);
	height = (int)OBJECT(object)->height_whole + up;
	OBJECT(thing)->height = (uint16_t)((height > (int)OBJECT(object)->floor_height ? height : (int)OBJECT(object)->floor_height) << 8);
	OBJECT(thing)->x_speed = 0;
	OBJECT(thing)->y_speed = 0;
	OBJECT(thing)->height_speed = 0;
	OBJECT(thing)->flags = (uint8_t)((OBJECT(object)->flags & 0x40u) | 0x84u);
	OBJECT(thing)->attack = (OBJECT(object)->flags & 0x40u) ? 0x80u : 0u;
	OBJECT(thing)->health = 0u;
	OBJECT(thing)->health_bars = 0u;
	OBJECT(thing)->shadow = 0u;
	OBJECT(thing)->colour = 0xFFu;
	OBJECT(thing)->routine = BOLT;
	OBJECT(thing)->state = 0u;
	set_animation(0u, thing, animation_address(animation));
	return thing;
}

/* ---- attacking ---- */

static void strike(uint32_t object, goon *g, unsigned number)
{
	/* (what its blow takes: a Foot soldier's blow's, two bars every third time; the umbrella's push is twice an
	   ordinary blow there, a bar every time, as the robot's blows; the mallet's three times, two bars every time) */
	OBJECT(object)->damage = g->type == 29u ? 0x203u : g->type == 36u || (g->type == 2u && number == A_ARMED_CLOSE) ? 0x102u : 0x201u;
	OBJECT(object)->attack = (OBJECT(object)->flags & 0x40u) ? 0x80u : 0u;      /* (the side it strikes from) */
	OBJECT(object)->flags &= (uint8_t)~8u;
	OBJECT(object)->flags |= 4u;
	replay(object, g, number);
}

static void attack_over(uint32_t object, goon *g)
{
	OBJECT(object)->flags &= (uint8_t)~0xCu;
	stand_still(object);
	g->move = NO_MOVE;
	OBJECT(object)->routine = THINK;
}

static void attack(uint32_t object, goon *g)
{
	const uint32_t target = SEAT_OBJECT(g->target < NOBODY ? g->target : 0u);
	const int dx = across(object, target), dy = in_depth(object, target);

	switch (g->action)
	{
	case 0x00:      /* waits facing its target (by the players), then strikes */
	case 0x01:      /* ... the other way */
		if (g->step == 0u)
		{
			face(object, dx);
			play(object, g, A_WAIT);
			g->timer = OBJECT(target)->height_whole == OBJECT(target)->floor_height
				? (uint8_t)DATA8(behaviour() + 88u + players()) : 1u;
			g->step = 1u;
		}
		else if (g->step == 1u)
		{
			if (g->timer == 0u || --g->timer == 0u)
			{
				face(object, dx);
				strike(object, g, g->action == 0x00u ? A_STRIKE : A_STRIKE_BACK);
				g->step = 2u;
			}
		}
		else if (OBJECT(object)->frame_time == 0u)
			attack_over(object, g);
		break;
	case 0x3D:      /* the goon with a hat that never throws it backs off, the same */
	case 0x3E:      /* the fat goon backs off: away from its target, 1 a frame, for 32 frames */
		if (g->step == 0u)
		{
			face(object, dx);
			stand_still(object);
			OBJECT(object)->x_speed = dx < 0 ? 0x100 : -0x100;
			play(object, g, A_WAIT);
			g->timer = 0x20u;
			g->step = 1u;
		}
		move_object_blocked(object);
		if (--g->timer == 0u)
			attack_over(object, g);
		break;
	case 0x0F:      /* the grab: walks at its target for up to 40 frames; touching it, both on their floors, takes hold */
	case 0x38:      /* ... the fat goon's: for up to 64 frames, at 1.5 a frame */
	case 0x31:      /* ... the zombie's, the same */
		if (g->step == 0u)
		{
			if (g->target >= NOBODY || OBJECT(target)->routine == 4u)    /* (down or held already: gives up) */
			{
				attack_over(object, g);
				break;
			}
			g->timer = g->action != 0x0Fu ? 0x40u : 40u;
			g->step = 1u;
		}
		if (g->step == 1u)
		{
			if (abs(dx) < 16 && abs(dy) < 6 && OBJECT(target)->height_whole == OBJECT(target)->floor_height
				&& OBJECT(target)->routine != 4u && (OBJECT(target)->flags & 2u) != 0u)
			{
				face(object, dx);
				grab(object, g, target);
				g->step = 2u;
				break;
			}
			aim(object, g, dx, dy, g->action != 0x0Fu ? 0x180 : walk_speed(), 0u);
			move_object_blocked(object);
			if (--g->timer == 0u)
				attack_over(object, g);
		}
		else if (!hold(object, g))
			attack_over(object, g);
		break;
	default:
	case 0x02:      /* strikes at once */
	case 0x03:      /* ... the other way */
		if (g->step == 0u)
		{
			face(object, dx);
			strike(object, g, g->action == 0x03u ? A_STRIKE_BACK_NOW : A_STRIKE_NOW);
			g->step = 1u;
		}
		else if (OBJECT(object)->frame_time == 0u)
			attack_over(object, g);
		break;
	case 0x11:      /* the umbrella's swing */
	case 0x16:      /* ... its thrust */
		if (g->step == 0u)
		{
			face(object, dx);
			strike(object, g, g->action == 0x11u ? A_ARMED_SWING : A_ARMED_FAR);
			g->step = 1u;
		}
		else if (OBJECT(object)->frame_time == 0u)
			attack_over(object, g);
		break;
	case 0x13:      /* ... its push with it open, held, then the umbrella open before it and done */
		if (g->step == 0u)      /* (as there: its box out from its marked frame, held 16 frames) */
		{
			face(object, dx);
			strike(object, g, A_ARMED_CLOSE);
			g->lying = (uint16_t)strikes_at(A_ARMED_CLOSE);
			g->timer = 0x10u;
			g->step = 1u;
		}
		else if (g->lying != 0u)
			g->lying--;
		else if (--g->timer == 0u)
		{
			replay(object, g, A_UMBRELLA_OPEN);
			attack_over(object, g);
		}
		break;
	case 0x12:      /* ... its charge: runs on the spot for 8 frames, then on the way it faces with the umbrella's box out,
	                   2 a frame for 8 frames and an eighth of how far its target is */
		if (g->step == 0u)
		{
			face(object, dx);
			stand_still(object);
			replay(object, g, A_RUN);
			g->timer = 8u;
			g->step = 1u;
		}
		else if (g->step == 1u)
		{
			if (--g->timer == 0u)
			{
				strike(object, g, DATA32(mod_goon_block_of(g_block)) - 1u);      /* (its set's last: the run with the box) */
				OBJECT(object)->x_speed = (OBJECT(object)->flags & 0x40u) ? -0x200 : 0x200;
				g->timer = (uint8_t)(8u + (unsigned)(abs(dx) & 0xFF) / 8u);
				g->step = 2u;
			}
		}
		else
		{
			move_object_blocked(object);
			if (--g->timer == 0u)
				attack_over(object, g);
		}
		break;
	case 0x14:      /* the shovel's swing after a wait by the players */
	case 0x33:      /* ... its close strike, the same */
	case 0x15:      /* ... its far strike, after a wait of its own */
		if (g->step == 0u)
		{
			face(object, dx);
			play(object, g, A_STAND);
			g->timer = g->action != 0x15u && OBJECT(target)->height_whole != OBJECT(target)->floor_height ? 1u
				: (uint8_t)DATA8(behaviour() + (g->action == 0x15u ? 182u : 88u) + players());
			g->step = 1u;
		}
		else if (g->step == 1u)
		{
			if (g->timer == 0u || --g->timer == 0u)
			{
				face(object, dx);
				strike(object, g, g->action == 0x14u ? A_ARMED_SWING : g->action == 0x33u ? A_ARMED_CLOSE : A_ARMED_FAR);
				g->step = 2u;
			}
		}
		else if (OBJECT(object)->frame_time == 0u)
			attack_over(object, g);
		break;
	case 0x2B:      /* the ninja's slash */
	case 0x30:      /* ... its strike, hopping back from where its animation says, 2 a frame */
		if (g->step == 0u)
		{
			face(object, dx);
			strike(object, g, g->action == 0x2Bu ? N_SLASH : N_HOP_STRIKE);
			g->timer = (uint8_t)time_of(g->animation);
			g->lying = (uint16_t)(g->action == 0x30u ? 1u + strikes_at(N_HOP_STRIKE) : 0u);
			g->step = 1u;
			break;
		}
		if (g->lying != 0u && --g->lying == 0u)
			OBJECT(object)->x_speed = (OBJECT(object)->flags & 0x40u) ? 0x200 : -0x200;
		move_object_blocked(object);
		if (--g->timer == 0u)
			attack_over(object, g);
		break;
	case 0x37:      /* ... its low strike, after a crouch as long as the players give */
		if (g->step == 0u)
		{
			face(object, dx);
			replay(object, g, N_CROUCH);
			g->timer = (uint8_t)DATA8(behaviour() + 188u + players());
			g->step = 1u;
		}
		else if (g->step == 1u)
		{
			if (g->timer == 0u || --g->timer == 0u)
			{
				face(object, dx);
				strike(object, g, N_LOW_STRIKE);
				g->timer = (uint8_t)time_of(N_LOW_STRIKE);
				g->step = 2u;
			}
		}
		else if (--g->timer == 0u)
			attack_over(object, g);
		break;
	case 0x2D:      /* ... its throw of a star, which leaves where its animation says */
		if (g->step == 0u)
		{
			face(object, dx);
			replay(object, g, N_THROW);
			g->timer = (uint8_t)time_of(N_THROW);
			g->lying = 0u;
			for (uint32_t frame = animation_address(N_THROW), n = 0; n < 7u; n++, frame += 10u)      /* (its eighth frame is the marked one) */
				g->lying = (uint16_t)(g->lying + DATA8(frame));
			g->step = 1u;
			break;
		}
		if (g->lying != 0u && --g->lying == 0u)
			throw_star(object, N_STAR, 40);
		if (--g->timer == 0u)
			attack_over(object, g);
		break;
	case 0x2E:      /* ... its jump: crouches, jumps toward its target (1 a frame across, up at 6, a gravity of 20), turns
	                   over twice, dives with its box out, and lands */
		switch (g->step)
		{
		case 0:
			face(object, dx);
			stand_still(object);
			replay(object, g, N_JUMP_CROUCH);
			g->timer = (uint8_t)time_of(N_JUMP_CROUCH);
			g->step = 1u;
			break;
		case 1:
			if (--g->timer != 0u)
				break;
			replay(object, g, N_SOMERSAULT);
			OBJECT(object)->x_speed = (OBJECT(object)->flags & 0x40u) ? -0x100 : 0x100;
			OBJECT(object)->height_speed = 0x600;
			g->timer = (uint8_t)(2u * time_of(N_SOMERSAULT));
			g->step = 2u;
			break;
		case 2:
			if (g->timer != 0u && --g->timer == 0u)
				strike(object, g, N_DIVE);
			if (g->timer == 0u && OBJECT(object)->height_speed < 0
				&& (int16_t)OBJECT(object)->height - (int16_t)((uint16_t)OBJECT(object)->floor_height << 8) < 0x400)
			{
				OBJECT(object)->flags &= (uint8_t)~0xCu;
				replay(object, g, N_LAND);
				g->step = 3u;
			}
			if (fall(object, 0x20))
			{
				OBJECT(object)->flags &= (uint8_t)~0xCu;
				play(object, g, N_LAND);
				attack_over(object, g);
			}
			break;
		default:
			if (fall(object, 0x10))
				attack_over(object, g);
			break;
		}
		break;
	case 0x2F:      /* ... its rush: from 128 or more it runs at its target, 2 a frame, for up to three times round its run;
	                   nearer it leaps (up at 5, a gravity of 20), and lands into a slash */
		if (g->step == 0u)
		{
			face(object, dx);
			stand_still(object);
			OBJECT(object)->x_speed = (OBJECT(object)->flags & 0x40u) ? -0x200 : 0x200;
			replay(object, g, N_RUN);
			g->lying = (uint16_t)(3u * time_of(N_RUN));
			g->swings = 0u;         /* (it has not bounced) */
			g->step = 1u;
		}
		if (g->step == 1u)
		{
			if (abs(dx) < 0x80)
			{
				replay(object, g, N_SOMERSAULT);
				OBJECT(object)->height_speed = 0x500;
				g->step = 2u;
			}
			else
			{
				move_object_blocked(object);
				if (--g->lying == 0u)
					attack_over(object, g);
			}
		}
		else
		{
			/* (as there: past the screen's side in its leap, once, it comes back off it the other way, up again at 2
			   a frame, with its dive's box out) */
			if (g->swings == 0u && ((int16_t)OBJECT(object)->screen_x < 0x58 || (int16_t)OBJECT(object)->screen_x > 0x1A7))
			{
				OBJECT(object)->x_speed = (int16_t)-OBJECT(object)->x_speed;
				OBJECT(object)->height_speed = 0x200;
				face(object, OBJECT(object)->x_speed);
				strike(object, g, N_AIR);
				g->swings = 1u;
				if (getenv("TMNT_GOONS_LOG"))
					fprintf(stderr, "goon %u frame %llu bounces off the screen's side\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
						(unsigned long long)tmnt_board.frame);
			}
			if (fall(object, 0x20))
			{
				OBJECT(object)->flags &= (uint8_t)~0xCu;
				stand_still(object);
				g->swings = 0u;
				g->action = 0x2Bu;
				g->step = 0u;
			}
		}
		break;
	case 0x32:      /* ... its vanishing: goes in smoke (it cannot be hit from where its animation says), moves unseen
	                   toward its target, 2 a frame for 64 frames, and comes out of smoke */
		switch (g->step)
		{
		case 0:
			stand_still(object);
			replay(object, g, N_VANISH);
			effect(0x6C00u, 0u);            /* (its smoke's sound) */
			g->timer = (uint8_t)time_of(N_VANISH);
			g->lying = 21u;         /* (its ninth frame, the marked one) */
			g->step = 1u;
			break;
		case 1:
			if (g->lying != 0u && --g->lying == 0u)
				OBJECT(object)->flags &= (uint8_t)~2u;
			if (--g->timer != 0u)
				break;
			OBJECT(object)->flags &= (uint8_t)~0x82u;
			OBJECT(object)->x_speed = dx < 0 ? -0x200 : 0x200;
			g->timer = 0x40u;
			g->step = 2u;
			break;
		case 2:
			OBJECT(object)->flags &= (uint8_t)~0x80u;
			move_object_blocked(object);
			if (--g->timer != 0u)
				break;
			stand_still(object);
			OBJECT(object)->flags |= 0x80u;
			face(object, dx);
			replay(object, g, N_APPEAR);
			g->timer = (uint8_t)time_of(N_APPEAR);
			g->step = 3u;
			break;
		default:
			if (--g->timer == 0u)
			{
				OBJECT(object)->flags |= 2u;
				attack_over(object, g);
			}
			break;
		}
		break;
	case 0x22:      /* the lumberjack's swing; after every other one it stands, as many times round as the players give */
	case 0x26:      /* the gorilla's punch */
	case 0x10:      /* the one-eared rabbit's strike */
		if (g->step == 0u)
		{
			face(object, dx);
			strike(object, g, A_BLOW);
			g->timer = (uint8_t)time_of(A_BLOW);
			g->lying = 0u;
			if (g->action == 0x22u)         /* (the lumberjack's swing sounds as it starts and on its marked frame) */
			{
				effect(MOD_SOUND_MOP, 0u);
				g->lying = (uint16_t)strikes_at(A_BLOW);
			}
			g->step = 1u;
		}
		else if (g->step == 1u)
		{
			if (g->lying != 0u && --g->lying == 0u)
				effect(MOD_SOUND_MOP, 0u);
			if (--g->timer != 0u)
				break;
			OBJECT(object)->flags &= (uint8_t)~0xCu;
			if (g->action != 0x22u || (++g->swings & 1u) != 0u)
			{
				attack_over(object, g);
				break;
			}
			replay(object, g, A_WAIT);
			g->lying = (uint16_t)(time_of(A_WAIT) * DATA8(behaviour() + 188u + players()));
			g->step = 2u;
		}
		else if (g->lying == 0u || --g->lying == 0u)
			attack_over(object, g);
		break;
	case 0x2C:      /* the gorilla's leap at its target: 2 a frame across, up by the difficulty, a gravity of 30, its box out
	                   after 8 frames */
		if (g->step == 0u)
		{
			const unsigned level = players() - 1u < 3u ? players() - 1u : 3u;

			face(object, dx);
			replay(object, g, A_LEAPING);
			OBJECT(object)->x_speed = (OBJECT(object)->flags & 0x40u) ? -0x200 : 0x200;
			OBJECT(object)->height_speed = (int16_t)((DATA8(behaviour() + 188u + 2u * level) << 8) | DATA8(behaviour() + 189u + 2u * level));
			g->timer = 8u;
			g->step = 1u;
		}
		else
		{
			if (g->timer != 0u && --g->timer == 0u)
				strike(object, g, DATA32(mod_goon_block_of(g_block)) - 1u);
			if (fall(object, 0x30))
			{
				stand_still(object);
				attack_over(object, g);
			}
		}
		break;
	case 0x35:      /* the gorilla walks off: away from its target, 1.5 a frame, for 32 frames */
	case 0x36:      /* the one-eared rabbit steps back: half a pixel a frame, for 32 */
		if (g->step == 0u)
		{
			face(object, dx);
			stand_still(object);
			OBJECT(object)->x_speed = (int16_t)((dx < 0 ? 1 : -1) * (g->action == 0x35u ? 0x180 : 0x80));
			replay(object, g, g->action == 0x35u ? A_WALK : A_STAND_OVER);
			g->timer = 0x20u;
			g->step = 1u;
		}
		move_object_blocked(object);
		if (--g->timer == 0u)
			attack_over(object, g);
		break;
	case 0x1A:      /* the zombie's swipe, then 32 frames back the way it came, 1 a frame */
		if (g->step == 0u)
		{
			face(object, dx);
			strike(object, g, A_ZOMBIE_SWIPE);
			g->timer = (uint8_t)time_of(A_ZOMBIE_SWIPE);    /* (its swipe is its run too, and goes round) */
			g->step = 1u;
		}
		else if (g->step == 1u)
		{
			if (--g->timer == 0u)
			{
				OBJECT(object)->flags &= (uint8_t)~0xCu;
				replay(object, g, A_WALK);
				OBJECT(object)->x_speed = (OBJECT(object)->flags & 0x40u) ? 0x100 : -0x100;
				g->timer = 0x20u;
				g->step = 2u;
			}
		}
		else
		{
			move_object_blocked(object);
			if (--g->timer == 0u)
				attack_over(object, g);
		}
		break;
	case 0x21:      /* ... its leap: crouches, leaps at its target (1 a frame across, up at 4, a gravity of 10 as it rises and
	                   40 as it falls, its box out), lands, and stands 32 frames each way round */
		switch (g->step)
		{
		case 0:
			face(object, dx);
			stand_still(object);
			replay(object, g, A_ZOMBIE_CROUCH);
			g->timer = (uint8_t)(1u + DATA8(animation_address(A_ZOMBIE_CROUCH)) + DATA8(animation_address(A_ZOMBIE_CROUCH) + 10u)
				+ DATA8(animation_address(A_ZOMBIE_CROUCH) + 20u));       /* (to its marked frame, its fourth) */
			g->step = 1u;
			break;
		case 1:
			if (--g->timer != 0u)
				break;
			effect(MOD_SOUND_JUMP_IN, 0u);
			OBJECT(object)->x_speed = dx < 0 ? -0x100 : 0x100;
			OBJECT(object)->height_speed = 0x400;
			g->step = 2u;
			break;
		case 2:
			if (OBJECT(object)->height_speed < 0 && (OBJECT(object)->flags & 4u) == 0u)     /* (coming down: its box out) */
				strike(object, g, DATA32(mod_goon_block_of(g_block)) - 1u);
			if (fall(object, OBJECT(object)->height_speed >= 0 ? 0x10 : 0x40))
			{
				effect(MOD_SOUND_LANDING, 0u);
				OBJECT(object)->flags &= (uint8_t)~0xCu;
				stand_still(object);
				replay(object, g, A_ZOMBIE_SWIPE);
				g->timer = 0x20u;
				g->step = 3u;
			}
			break;
		case 3:
			if (--g->timer == 0u)
			{
				OBJECT(object)->flags ^= 0x40u;
				replay(object, g, A_ZOMBIE_SWIPE);
				g->timer = 0x20u;
				g->step = 4u;
			}
			break;
		default:
			if (--g->timer == 0u)
				attack_over(object, g);
			break;
		}
		break;
	case 0x1D:      /* the zombie's other goes under the ground: sinks, out of the blows' reach from its sinking's marked
	                   frame, goes toward its target (far across: across, 1.5 a frame for 80 frames; else in depth, 0.5
	                   a frame for 32), and comes up, within their reach again from its rising's marked frame (how far
	                   into each that frame is: its block's first two numbers) */
		switch (g->step)
		{
		case 0:
			stand_still(object);
			replay(object, g, A_ZOMBIE_SINK);
			g->lying = DATA8(behaviour() + 188u);
			g->step = 1u;
			break;
		case 1:
			if (g->lying != 0u && --g->lying == 0u)
				OBJECT(object)->flags &= (uint8_t)~2u;
			if (!over(object, g))
				break;
			OBJECT(object)->flags &= (uint8_t)~2u;
			if (abs(dx) < 0x40)
			{
				OBJECT(object)->y_speed = dy < 0 ? -0x80 : 0x80;
				g->timer = 0x20u;
			}
			else
			{
				OBJECT(object)->x_speed = dx < 0 ? -0x180 : 0x180;
				g->timer = 0x50u;
			}
			g->step = 2u;
			break;
		case 2:
			move_object_blocked(object);
			if (--g->timer == 0u)
			{
				stand_still(object);
				face(object, dx);
				replay(object, g, A_ZOMBIE_RISE);
				effect(0x7B00u, 0u);
				g->lying = DATA8(behaviour() + 189u);
				g->step = 3u;
			}
			break;
		default:
			if (g->lying != 0u && --g->lying == 0u)
				OBJECT(object)->flags |= 2u;
			if (over(object, g))
			{
				OBJECT(object)->flags |= 2u;
				attack_over(object, g);
			}
			break;
		}
		break;
	case 0x23:      /* the robot's shock, near, and far (24): turned to its target, its animation with its sparks */
	case 0x24:
		if (g->step == 0u)
		{
			face(object, dx);
			stand_still(object);
			robot_shock_start(object, g, g->action == 0x23u ? R_SHOCK_NEAR : R_SHOCK_FAR);
			g->step = 1u;
		}
		else if (robot_shock(object, g, g->action == 0x23u ? RB_SPARKS_NEAR : RB_SPARKS_FAR))
			robot_over(object, g);
		break;
	case 0x39:      /* ... its shock stepping forward, half a pixel a frame */
		if (g->step == 0u)
		{
			face(object, dx);
			stand_still(object);
			OBJECT(object)->x_speed = (OBJECT(object)->flags & 0x40u) ? -0x80 : 0x80;
			robot_shock_start(object, g, R_ADVANCE);
			g->step = 1u;
		}
		else
		{
			move_object_blocked(object);
			if (robot_shock(object, g, RB_SPARKS_ADVANCE))
				robot_over(object, g);
		}
		break;
	case 0x25:      /* ... its blows, out of the blows' reach itself as it strikes */
		if (g->step == 0u)
		{
			face(object, dx);
			stand_still(object);
			OBJECT(object)->flags &= (uint8_t)~2u;
			strike(object, g, R_PUNCH);
			g->step = 1u;
		}
		else if (over(object, g))
			robot_over(object, g);
		break;
	case 0x28:      /* ... its combination: a wind-up of 64 frames with a sound, a shock near and one far, a wind-up of 32,
	                   a turn round, and the two shocks again (its 'shots': where it is in it) */
		if (g->step == 0u)
		{
			stand_still(object);
			g->shots = 0u;
			g->step = 1u;
		}
		switch (g->shots)
		{
		case 0:
		case 3:
			if (g->step == 1u)
			{
				replay(object, g, R_WIND_UP);
				effect(0x2700u, 0u);
				g->timer = g->shots == 0u ? 0x40u : 0x20u;
				g->step = 2u;
			}
			else if (--g->timer == 0u)
			{
				OBJECT(object)->flags |= 2u;
				if (g->shots == 3u)             /* (and round it turns) */
					OBJECT(object)->flags ^= 0x40u;
				g->shots++;
				g->step = 1u;
			}
			break;
		case 1:
		case 2:
		case 4:
		case 5:
			if (g->step == 1u)
			{
				robot_shock_start(object, g, (g->shots & 1u) == (g->shots < 3u ? 1u : 0u) ? R_SHOCK_NEAR : R_SHOCK_FAR);
				g->step = 2u;
			}
			else if (robot_shock(object, g, g->animation == R_SHOCK_NEAR ? RB_SPARKS_NEAR : RB_SPARKS_FAR))
			{
				g->shots++;
				g->step = 1u;
			}
			break;
		default:
			robot_over(object, g);
			break;
		}
		break;
	case 0x2A:      /* ... it sends a part of itself off: its animation of that with a sound, the part out at its end, a
	                   wait of 128 frames, a sound */
		if (g->step == 0u)
		{
			stand_still(object);
			replay(object, g, R_LAUNCH);
			effect(0x2700u, 0u);
			g->step = 1u;
		}
		else if (g->step == 1u)
		{
			if (over(object, g))
			{
				OBJECT(object)->flags |= 2u;
				robot_send_part(object);
				g->timer = 0x80u;
				g->step = 2u;
			}
		}
		else if (--g->timer == 0u)
		{
			effect(0x2700u, 0u);
			robot_over(object, g);
		}
		break;
	case 0x0E:      /* the man with a mallet's strike, that game's strongest: its swing at once, its box out and its
	                   sound from its marked frame */
		if (g->step == 0u)
		{
			face(object, dx);
			stand_still(object);
			strike(object, g, A_FAT_REACH);
			g->lying = (uint16_t)strikes_at(A_FAT_REACH);
			g->step = 1u;
		}
		else
		{
			if (g->lying != 0u && --g->lying == 0u)
				effect(MOD_SOUND_LANDING, 0u);
			if (over(object, g))
				attack_over(object, g);
		}
		break;
	case 0x1C:      /* the clown on a ball's strike: its animation once through, its box out on its marked frames */
		if (g->step == 0u)
		{
			face(object, dx);
			stand_still(object);
			strike(object, g, K_ROCK);
			g->step = 1u;
		}
		else if (over(object, g))
			attack_over(object, g);
		break;
	case 0x1E:      /* ... its jump: straight up at 6 a frame near its target, else up at 4 and 1.5 a frame at it, under
	                   a gravity of 20, its box out on the marked frames; to its landing */
		if (g->step == 0u)
		{
			face(object, dx);
			stand_still(object);
			strike(object, g, K_ROCK);
			OBJECT(object)->height_speed = 0x600;
			if (abs(dx) >= 0x20)
			{
				OBJECT(object)->height_speed = 0x400;
				OBJECT(object)->x_speed = dx < 0 ? -0x180 : 0x180;
			}
			g->step = 1u;
		}
		else if (fall(object, 0x20))
			attack_over(object, g);
		break;
	case 0x20:      /* ... its pause, one of two ways, for a time by the rank (its block's numbers) */
		if (g->step == 0u)
		{
			stand_still(object);
			replay(object, g, (roll(object) & 1u) ? K_PAUSE_2 : K_PAUSE);
			g->timer = DATA8(behaviour() + 188u + (rank() >> 3)) ? DATA8(behaviour() + 188u + (rank() >> 3)) : 1u;
			g->step = 1u;
		}
		else if (--g->timer == 0u)
			attack_over(object, g);
		break;
	case 0x34:      /* ... its hops away from its target: four, the first up at 6 a frame and the others at 4, half a
	                   pixel a frame across under a gravity of 60, no further than the screen's sides */
		if (g->step == 0u)
		{
			stand_still(object);
			replay(object, g, K_ROCK);
			OBJECT(object)->height_speed = 0x600;
			OBJECT(object)->x_speed = dx < 0 ? 0x80 : -0x80;
			g->shots = 4u;
			g->step = 1u;
			break;
		}
		if ((int16_t)OBJECT(object)->screen_x < 0x50 || (int16_t)OBJECT(object)->screen_x > 0x1AF)
			OBJECT(object)->x_speed = 0;
		if (fall(object, 0x60))
		{
			if (--g->shots == 0u)
				attack_over(object, g);
			else
				OBJECT(object)->height_speed = 0x400;
		}
		break;
	case 0x08:      /* the goon with a hose: its wind-up, then a puff out in front of it, three times in four, with its
	                   sound */
		if (g->step == 0u)
		{
			face(object, dx);
			stand_still(object);
			replay(object, g, H_WIND_UP);
			g->step = 1u;
		}
		else if (over(object, g))
		{
			if ((++g->swings & 3u) != 0u && put_thing(object, H_PUFF, 0x40, 0x10))
				effect(0x6100u, 0u);
			attack_over(object, g);
		}
		break;
	case 0x3C:      /* the man in a suit's blow */
		if (g->step == 0u)
		{
			face(object, dx);
			stand_still(object);
			strike(object, g, A_BLOW);
			g->step = 1u;
		}
		else if (over(object, g))
			attack_over(object, g);
		break;
	case 0x3A:      /* the donut's roll: winds up, then rolls the way it faces, 3 a frame for 32 frames, its box out */
		if (g->step == 0u)
		{
			face(object, dx);
			stand_still(object);
			replay(object, g, D_WIND_UP);
			g->step = 1u;
		}
		else if (g->step == 1u)
		{
			if (over(object, g))
			{
				strike(object, g, D_ROLL);
				OBJECT(object)->x_speed = (OBJECT(object)->flags & 0x40u) ? -0x300 : 0x300;
				g->timer = 0x20u;
				g->step = 2u;
			}
		}
		else
		{
			move_object_blocked(object);
			if (--g->timer == 0u)
				attack_over(object, g);
		}
		break;
	case 0x3B:      /* ... its throw: the small one leaves on its animation's marked frame, its seventh */
		if (g->step == 0u)
		{
			face(object, dx);
			stand_still(object);
			replay(object, g, D_THROW);
			g->timer = (uint8_t)time_of(D_THROW);
			g->lying = 0u;
			for (uint32_t frame = animation_address(D_THROW), n = 0; n < 6u; n++, frame += 10u)
				g->lying = (uint16_t)(g->lying + DATA8(frame));
			g->step = 1u;
			break;
		}
		if (g->lying != 0u && --g->lying == 0u)
			if (throw_star(object, D_SMALL, 8))
				effect(0x2600u, 0u);
		if (--g->timer == 0u)
			attack_over(object, g);
		break;
	case 0x09:      /* the fat goon walks up: across at its target, 1.5 a frame, for up to 64 frames; within 32 it winds up
	                   (a wait by the players) and swings */
	case 0x0B:      /* ... its strike: the wind-up where it stands, then the strike */
	case 0x0C:      /* ... the same, striking further out */
		if (g->step == 0u)
		{
			face(object, dx);
			if (g->action == 0x09u)
			{
				stand_still(object);
				OBJECT(object)->x_speed = dx < 0 ? -0x180 : 0x180;
				replay(object, g, A_RUN);
				g->timer = 0x40u;
				g->step = 1u;
				break;
			}
			g->step = 2u;
		}
		if (g->step == 1u)
		{
			move_object_blocked(object);
			if (--g->timer == 0u)
				attack_over(object, g);
			else if (abs(dx) < 0x20)
				g->step = 2u;
			break;
		}
		if (g->step == 2u)
		{
			stand_still(object);
			face(object, dx);
			if (OBJECT(target)->height_whole != OBJECT(target)->floor_height)
				g->timer = 1u;
			else
			{
				replay(object, g, A_FAT_WIND_UP);
				g->timer = (uint8_t)DATA8(behaviour() + 88u + players());
			}
			g->step = 3u;
		}
		else if (g->step == 3u)
		{
			if (g->timer == 0u || --g->timer == 0u)
			{
				face(object, dx);
				strike(object, g, g->action == 0x09u ? A_FAT_SWING : g->action == 0x0Bu ? A_FAT_STRIKE : A_FAT_REACH);
				g->step = 4u;
			}
		}
		else if (OBJECT(object)->frame_time == 0u)
			attack_over(object, g);
		break;
	case 0x0A:      /* ... its jump: winds up, jumps at its target (2 a frame across, up at 6, a gravity of 40) and comes down
	                   on it, its box out after 32 frames; landed, bounces back for 8 frames */
		switch (g->step)
		{
		case 0:
			face(object, dx);
			stand_still(object);
			replay(object, g, A_FAT_WIND_UP);
			g->step = 1u;
			break;
		case 1:
			if (OBJECT(object)->frame_time != 0u)
				break;
			replay(object, g, A_FAT_JUMP);
			OBJECT(object)->x_speed = (OBJECT(object)->flags & 0x40u) ? -0x200 : 0x200;
			OBJECT(object)->height_speed = 0x600;
			g->timer = 0x20u;
			g->step = 2u;
			break;
		case 2:
			if (g->timer != 0u && --g->timer == 0u)         /* (coming down: its set's last animation, the box out) */
				strike(object, g, DATA32(mod_goon_block_of(g_block)) - 1u);
			if (fall(object, 0x40))
			{
				OBJECT(object)->flags &= (uint8_t)~0xCu;
				stand_still(object);
				g->timer = 4u;
				g->step = 3u;
			}
			break;
		case 3:
			if (--g->timer == 0u)
			{
				replay(object, g, A_FAT_BOUNCE);
				OBJECT(object)->x_speed = (OBJECT(object)->flags & 0x40u) ? 0x100 : -0x100;
				g->timer = 8u;
				g->step = 4u;
			}
			break;
		default:
			move_object_blocked(object);
			if (--g->timer == 0u)
				attack_over(object, g);
			break;
		}
		break;
	case 0x29:      /* ... its bump: belly out, for 64 frames and the rank's number; from where its animation says it backs
	                   into its target, half a pixel a frame; then turns round again and stands 32 frames */
		if (g->step == 0u)
		{
			face(object, dx);
			stand_still(object);
			strike(object, g, A_FAT_BUMP);
			g->timer = (uint8_t)(0x40u + rank());
			g->lying = (uint16_t)strikes_at(A_FAT_BUMP);
			g->step = 1u;
		}
		else if (g->step == 1u)
		{
			if (g->lying != 0u && --g->lying == 0u)
			{
				effect(0x7600u, 0u);
				OBJECT(object)->x_speed = (OBJECT(object)->flags & 0x40u) ? -0x80 : 0x80;
				OBJECT(object)->flags ^= 0x40u;
				OBJECT(object)->attack ^= 0x80u;
			}
			move_object_blocked(object);
			if (--g->timer == 0u)
			{
				stand_still(object);
				OBJECT(object)->flags = (uint8_t)((OBJECT(object)->flags ^ (g->lying == 0u ? 0x40u : 0u)) & ~0xCu);
				replay(object, g, A_FAT_TURNED);
				g->timer = 0x20u;
				g->step = 2u;
			}
		}
		else if (--g->timer == 0u)
			attack_over(object, g);
		break;
	case 0x1B:      /* throws a bomb: winds up, lets it go where its animation says, and its throw to its end */
		if (g->step == 0u)
		{
			face(object, dx);
			replay(object, g, A_THROW_BOMB);
			g->timer = (uint8_t)(1u + hat_leaves_at());
			g->step = 1u;
		}
		else if (g->step == 1u)
		{
			if (--g->timer == 0u)
			{
				throw_bomb(object);
				g->step = 2u;
			}
		}
		else if (OBJECT(object)->frame_time == 0u)
			attack_over(object, g);
		break;
	case 0x27:      /* runs at its target for up to 40 frames; within 64 across and in line, slides into it for 32 frames */
		if (g->step == 0u)
		{
			g->timer = 40u;
			g->step = 1u;
		}
		if (g->step == 1u)
		{
			aim(object, g, dx, dy, 2 * walk_speed(), A_RUN);
			move_object_blocked(object);
			if (abs(dx) < 0x40 || --g->timer == 0u)
			{
				if (abs(dy) >= 8)
				{
					attack_over(object, g);
					break;
				}
				OBJECT(object)->y_speed = 0;
				strike(object, g, A_SLIDE);
				effect(0x4800u, 0u);
				g->timer = 0x20u;
				g->step = 2u;
			}
		}
		else if (g->step == 2u)
		{
			move_object_blocked(object);
			if (--g->timer == 0u)
			{
				stand_still(object);
				OBJECT(object)->flags &= (uint8_t)~0xCu;
				replay(object, g, A_SLIDE_END);
				g->step = 3u;
			}
		}
		else if (OBJECT(object)->frame_time == 0u)
			attack_over(object, g);
		break;
	case 0x06:      /* throws its hat: winds up, lets it go where its animation says, waits 48 frames and catches it */
		if (g->step == 0u)
		{
			face(object, dx);
			replay(object, g, A_THROW_HAT);
			g->timer = (uint8_t)(1u + hat_leaves_at());
			g->step = 1u;
		}
		else if (g->step == 1u)
		{
			if (--g->timer == 0u)
			{
				g->its_hat = throw_hat(object);
				if (g->its_hat == 0u)                   /* (no room for it) */
					attack_over(object, g);
				/* (the Japanese set's keeps no hat: a wait of 16, and the catch's move after it) */
				g->timer = g->japanese_hat ? 0x10u : 0x30u;
				g->step = 2u;
			}
		}
		else if (g->step == 2u)
		{
			if (!g->japanese_hat
				&& (OBJECT(g->its_hat)->flags == 0u || !goon_of(g->its_hat)->hat))     /* (the hat is gone) */
				attack_over(object, g);
			else if (--g->timer == 0u)
			{
				replay(object, g, A_CATCH_HAT);
				g->step = 3u;
			}
		}
		else if (OBJECT(object)->frame_time == 0u)
			attack_over(object, g);
		break;
	case 0x18:      /* stands off facing its target for 40 frames (with fewer than 3 players) */
		if (g->step == 0u)
		{
			g->timer = players() >= 3u ? 1u : 40u;
			g->step = 1u;
			play(object, g, A_STAND);
		}
		face(object, dx);
		if (--g->timer == 0u)
			attack_over(object, g);
		break;
	case 0x04:      /* by the rank's chance jumps at its target and comes down striking; else runs a little the way it faces */
		switch (g->step)
		{
		case 0:
			face(object, dx);
			if (roll(object) <= DATA8(behaviour() + 144u + rank()))
			{
				stand_still(object);
				replay(object, g, A_CROUCH);
				g->step = 1u;
			}
			else
			{
				stand_still(object);
				OBJECT(object)->x_speed = (OBJECT(object)->flags & 0x40u) ? -0x180 : 0x180;
				play(object, g, A_RUN);
				g->timer = 16u;
				g->step = 4u;
			}
			break;
		case 1:         /* crouched: at its end leaps forward */
			if (OBJECT(object)->frame_time != 0u)
				break;
			strike(object, g, A_LEAP);      /* (its strike's box is on the frames from where it strikes) */
			OBJECT(object)->x_speed = (OBJECT(object)->flags & 0x40u) ? -0x200 : 0x200;
			OBJECT(object)->height_speed = 0x400;
			g->step = 2u;
			if (getenv("TMNT_GOONS_LOG"))
				fprintf(stderr, "goon %u frame %llu jumps at player %u\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
					(unsigned long long)tmnt_board.frame, g->target);
			break;
		case 2:         /* in the air (gravity 40); coming down near its floor it lands, its strike over */
			if (OBJECT(object)->height_speed < 0
				&& (int16_t)OBJECT(object)->height - (int16_t)((uint16_t)OBJECT(object)->floor_height << 8) < 0x400)
			{
				OBJECT(object)->flags &= (uint8_t)~0xCu;
				replay(object, g, A_LAND);
				g->step = 3u;
			}
			if (fall(object, 0x40))
			{
				play(object, g, A_LAND);
				attack_over(object, g);
			}
			break;
		case 3:         /* the rest of the way down (gravity 10) */
			if (fall(object, 0x10))
				attack_over(object, g);
			break;
		default:        /* its short run */
			move_object_blocked(object);
			if (--g->timer == 0u)
				attack_over(object, g);
			break;
		}
		break;
	case 0x17:      /* runs at its target for up to 40 frames, and within 20 across, in line, strikes */
		if (g->step == 0u)
		{
			g->timer = 40u;
			g->step = 1u;
		}
		if (g->step == 1u)
		{
			aim(object, g, dx, dy, 2 * walk_speed(), A_RUN);
			move_object_blocked(object);
			if (abs(dx) < 20 && abs(dy) < 8)
			{
				stand_still(object);
				strike(object, g, A_DASH_STRIKE);
				g->step = 2u;
			}
			else if (--g->timer == 0u)
				attack_over(object, g);
		}
		else if (OBJECT(object)->frame_time == 0u)
			attack_over(object, g);
		break;
	}
}

/* ---- hit ---- */

/* The other game's reactions to a hit (its enemy_react_to_hit and the reactions it starts), with its animations,
   speeds and times:
     a flinch          from the front (two, by the blow) or from behind, then it thinks again;
     knocked down      forward when the blow pushes it the way it faces, else back: thrown up a little, down
                       under a gravity of 20; landed, it dies with no life left or lies and gets up;
     sent flying       the same two ways, 2 a frame for 32 frames, then down, and dies or lies and gets up;
     dying             32 frames, blinking for the last 16, and gone.
   There the blow's kind picks one (two kinds flinch, one sends flying, one knocks down); with no life left or hit
   in the air it is knocked down or sent flying by turns. Here the kinds are the turtle game's, a turtle's moves:
   the combo's first two blows are the two flinches, its third and last, the throw and every blow from the air
   knock down (a pairing of this mod's: the turtle game's Foot soldiers only flinch until their life is out). An extra
   character's blow is of the kind it is in its own game (mod_blow), and picks the reaction as there: 11 and 12 the
   two flinches, 13 sends flying, 14 knocks down. */

enum { R_FLINCH, R_KNOCKED, R_FLYING, R_DOWN, R_LYING, R_GETTING_UP, R_DYING, R_HELMET_OFF, R_SUIT_UP, R_SUIT_DROP };

/* A man in a suit's helmet, knocked off: a thing of its own that goes up (4 a frame) and back under a gravity of
   60, and where it lands is a burst that hurts nobody (its block's last two animations). */
static void throw_helmet(uint32_t object)
{
	uint32_t helmet = 0;
	goon *h;

	if (!free_for_thing(object, &helmet))
		return;
	memcpy(OBJECT(helmet), OBJECT(object), 0x50u);
	h = goon_of(helmet);
	memset(h, 0, sizeof(*h));
	h->hat = 6u;
	h->type = (uint8_t)g_type;
	h->block = (uint8_t)g_block;
	h->target = NOBODY;
	h->animation = 0xFFu;
	h->seen = tmnt_board.frame + 1u;
	OBJECT(helmet)->height = (uint16_t)(OBJECT(object)->height + 0x3000u);
	OBJECT(helmet)->x_speed = 0;
	OBJECT(helmet)->y_speed = 0x40;
	OBJECT(helmet)->height_speed = 0x400;
	OBJECT(helmet)->flags = (uint8_t)((OBJECT(object)->flags & 0x40u) | 0x80u);
	OBJECT(helmet)->attack = 0u;
	OBJECT(helmet)->health = 0u;
	OBJECT(helmet)->health_bars = 0u;
	OBJECT(helmet)->colour = 0xFFu;
	OBJECT(helmet)->routine = NOTE_FLYING;
	OBJECT(helmet)->state = 0u;
	set_animation(0u, helmet, animation_address(DATA32(mod_goon_block_of(g_block)) - 2u));
}

static void run_helmet(uint32_t helmet, goon *h)
{
	if (OBJECT(helmet)->routine == NOTE_FLYING)
	{
		if (!fall(helmet, 0x60))
			return;
		stand_still(helmet);
		set_animation(0u, helmet, animation_address(DATA32(mod_goon_block_of(g_block)) - 1u));
		h->lying = (uint16_t)time_of(DATA32(mod_goon_block_of(g_block)) - 1u);
		OBJECT(helmet)->routine = NOTE_BURSTING;
		return;
	}
	if (h->lying == 0u || --h->lying == 0u)
	{
		h->hat = 0u;
		remove_object(helmet);
	}
}

static void lie_or_die(uint32_t object, goon *g, unsigned lying_frames)
{
	stand_still(object);
	if (OBJECT(object)->health == 0u && OBJECT(object)->health_bars == 0u)
	{
		if (g->animation != A_KNOCKED_FORWARD || g->type >= 16u)
			replay(object, g, A_DYING);
		mod_enemy_beaten(object);       /* (it may leave a thing to pick up; its point is the engine's, with the blow) */
		/* (the newer ones as there: its defeat's animation to its end, then the 16 frames it blinks) */
		g->timer = g->type >= 16u && time_of(A_DYING) > 0x10u ? (uint8_t)(time_of(A_DYING) < 239u ? time_of(A_DYING) + 0x10u : 255u) : 0x20u;
		/* (the zombie that takes hold has a sound on its defeat's marked frame: how far in, its block's last number) */
		g->lying = g->type == 16u ? DATA8(behaviour() + 188u + 7u) : 0u;
		g->step = R_DYING;
	}
	else
	{
		g->timer = (uint8_t)lying_frames;
		g->step = R_LYING;
	}
}

/* the engine set it here (a blow landed on it), or the player it held threw it off */

/* ---- the players' blows ---- */

static bool foot_kind(uint32_t object, bool thrown);      /* (a Foot soldier of the turtle game's: Foot soldiers' section) */

/* A player's blow as the other game counts it (what it takes of an enemy's life there, and its kind), by the stage.
   On that game's stages every player's blow is as there: an extra character's its own (mod_blow: its combo's 4, its
   jump kick's 12, a weapon's swing 8), a turtle's that of its move (mod_blow_of_move), of no kind of that game's. On
   the turtle game's every player's takes what a turtle's does: an ordinary blow's 4 (an extra character's is still
   of its own kind). 0: a turtle's on the turtle game's stages (4, of the mod's pairing). */
static unsigned player_blow(unsigned seat, unsigned move)
{
	const unsigned own = (unsigned)mod_blow(seat, move);

	if (mod_springfield())
		return own ? own : (unsigned)mod_blow_of_move(move) & 0xFF00u;
	return own ? 0x400u | (own & 0xFFu) : 0u;
}

/* What a blow takes of an enemy's own count of its life, where the engine's is not what it goes by (the other game's
   helmeted goons and its bosses: hit, wrestler_hit, kb_hit...): 'takes', or with OPTIONS > CHEATS' ONE-HIT KILLS
   (runtime/src/mod_cheats.c) all of it for a player's blow, so that a boss with forms or phases goes on to its next
   at each blow, as it does at the end of its life */
static unsigned blow_takes(bool by_player, unsigned takes)
{
	return by_player && (mod_cheats() & MOD_CHEAT_ONE_HIT) ? 0xFFu : takes;
}

/* The damage a player's blow does to one of the mod's enemies as the engine takes it (src/engine/sprites.c): its own,
   the turtle game's for its move; but on the other game's stages that game's blow (player_blow), as half what it takes
   there of a life there (an enemy of the mod's has half its life there: enter) */
uint32_t mod_player_damage(uint32_t player, uint32_t enemy, uint32_t damage)
{
	unsigned takes;
	const unsigned team = mod_team_blow(player);    /* (a pair teamed up's blow: that game's, src/system/mod_team.c) */

	if (team && enemy >= OBJECT_ADDRESS(0) && (OBJECT(enemy)->kind & 0x7Fu) == GOON_KIND)
	{
		goon_of(enemy)->thrown_blow = team;
		return (damage & 0xFF00u) | ((team >> 8) / 2u ? (team >> 8) / 2u : 1u);
	}

	if (!mod_springfield() || enemy < OBJECT_ADDRESS(0) || !is_seat_object(player))
		return damage;
	if (foot_kind(enemy, false))    /* (a Foot soldier there takes that game's blow too, as much of its life as a plain
	                                   goon there: three quarters of what it takes, so that its 3 bars and 6 go in two
	                                   ordinary blows, as a plain goon's 8) */
	{
		takes = player_blow(seat_of(player), (OBJECT(player)->attack & 0x7Fu) % 12u) >> 8;
		return takes ? (damage & 0xFF00u) | (3u * takes / 4u ? 3u * takes / 4u : 1u) : damage;
	}
	if ((OBJECT(enemy)->kind & 0x7Fu) != GOON_KIND)
		return damage;
	takes = player_blow(seat_of(player), (OBJECT(player)->attack & 0x7Fu) % 12u) >> 8;
	return takes ? (damage & 0xFF00u) | (takes / 2u ? takes / 2u : 1u) : damage;
}

/* What a blow of the other game's enemies takes of a player there, of a life of 40: its hit box record's damage
   (objects/object_setup.c, set_hit_box, from the record each attack's code picks; checked against that game played,
   every blow on a player of its eight stages). The goons' strike (goon_strike_hit_box and its quick, dash and
   approach strikes) 4, their jump attack coming down and their strike on the run 8; the umbrella's push 8
   (umbrella_goon_long_hit_box), its other blows and the shovel's 4; the bomb goon's slide 8; the fat goons' blows 8,
   their heavy strike after a wind-up 12 (fat_goon_heavy_strike_hit_box); the mallet 12; the zombie's swipe 8, its leap
   12; the lumberjack's log 8; the gorilla's punch 4, its leap 12; the rabbit's strike 8; the ninjas' slash and strike
   hopping back 4, their low strike and their dive 8; the robot's punches 8; the donut's roll 8; the men in suits'
   blow, the clown's and the ghost's drop 4. What they throw: the hat 2 on every fourth frame of its flight
   (goon_hat's), the bomb 12, the ninja's star 4, the hose's puff 4, the devil's bolt 8, the saxophone's note 8, the
   robot's spark 8 and the part it sends off 4, the donut's small one 4. 0: none of these (the bosses' and the
   things' own blows are that game's already). */
static unsigned enemy_blow_there(uint32_t enemy, const goon *g)
{
	const unsigned type = g->type, animation = g->animation;
	const unsigned block = g->block ? g->block : g->type;
	const bool last = block < MOD_GOON_TYPES && mod_goon_block_of(block) != 0u
		&& animation == DATA32(mod_goon_block_of(block)) - 1u;        /* (its set's last: a leap's, a run's box) */

	(void)enemy;
	switch (g->hat)
	{
	case 0u:
		break;
	case 1u:
		return g->japanese_hat ? 4u : 2u;               /* (its hat: the Japanese set's kind's 4) */
	case 2u:
		return 12u;             /* (a bomb's burst) */
	case 3u:
		return 4u;              /* (a ninja's star) */
	case 4u:                        /* (a thing of its own: by its thrower) */
		return type == 19u || type == 36u ? 8u : type == 17u || type == 28u ? 4u : 0u;
	case 5u:
		return 8u;              /* (the saxophone's note) */
	case 9u:
		return 4u;              /* (the robot's part) */
	default:
		return 0u;
	}
	switch (type)
	{
	case 0u: case 1u: case 3u: case 4u: case 32u: case 33u: case 34u: case 35u:     /* (the goons) */
		return animation == A_LEAP || animation == A_SLIDE || last ? 8u : 4u;
	case 2u:                        /* (the one with an umbrella) */
		return animation == A_LEAP || animation == A_ARMED_CLOSE || last ? 8u : 4u;
	case 5u: case 6u: case 7u: case 8u:     /* (the fat goons) */
		return animation == A_FAT_STRIKE ? 12u : 8u;
	case 29u:
		return 12u;             /* (the mallet) */
	case 9u: case 18u:              /* (the zombies) */
		return last ? 12u : 8u;
	case 10u: case 12u: case 36u:   /* (the lumberjack, the rabbit, the robot) */
		return 8u;
	case 11u:                       /* (the gorilla) */
		return last ? 12u : 4u;
	case 13u: case 14u: case 15u:   /* (the ninjas) */
		return animation == N_DIVE || animation == N_AIR || animation == N_LOW_STRIKE ? 8u : 4u;
	case 17u:                       /* (the donut) */
		return animation == D_ROLL ? 8u : 4u;
	case 19u: case 20u:             /* (the devil, the saxophone) */
		return 8u;
	case 21u: case 22u: case 23u: case 24u: case 25u: case 26u: case 27u: case 28u: case 30u: case 31u:
		return 4u;              /* (the men in suits, the clown, the hose, the ghost, the swarm) */
	default:
		return 0u;
	}
}

/* The damage an enemy's blow does to a player as the engine takes it (src/engine/sprites.c): its own; but on the other
   game's stages, where a player's 10 bars are that game's life of 40, a bar each 4 of it, the other game's enemies'
   blows take what they take there, on every hit: those bars are taken here, at once, and the engine's count of hits
   takes one, as of a Foot soldier's blow, so that the third ordinary blow knocks a turtle down there as that game's
   third does (an extra character's reaction is its own: objects/mod_moves.c). The hat's 2, half a bar, is a bar every
   other hit. The stages' things (KT_HAT) and Springfield's doors take what they take there in bars, on every hit,
   their count as it was (theirs knock down every other hit) */
uint32_t mod_enemy_blow(uint32_t enemy, uint32_t damage, uint32_t player)
{
	static uint8_t halves[SEATS];   /* (half bars a player has lost) */
	unsigned there, bars, count = 1u;

	if (!mod_springfield() || enemy < OBJECT_ADDRESS(0) || (OBJECT(enemy)->kind & 0x7Fu) != GOON_KIND
		|| !is_seat_object(player))
		return damage;
	if ((goon_of(enemy)->hat == 14u || goon_of(enemy)->hat == 11u) && (damage & 0xFFu) == 2u && (damage & 0xFF00u) != 0u)
	{
		bars = (damage >> 8) & 0xFFu;           /* (the stages' things, KT_HAT, and Springfield's doors, door_strikes) */
		count = 2u;
	}
	else if ((there = enemy_blow_there(enemy, goon_of(enemy))) == 0u)
		return damage;
	else if (there < 4u)
	{
		bars = ++halves[seat_of(player) & 7u] >= 2u ? 1u : 0u;
		if (bars != 0u)
			halves[seat_of(player) & 7u] = 0u;
	}
	else
		bars = there / 4u;
	OBJECT(player)->health_bars = (uint8_t)(OBJECT(player)->health_bars > bars ? OBJECT(player)->health_bars - bars : 0u);
	return (damage & ~0xFFFFu) | count;
}

/* The kind of a blow of the other game's enemies there (its hit box record's: objects.txt's records, the same ones
   enemy_blow_there takes the damage of), for the reaction an extra character has to it as in its own game
   (objects/mod_moves.c): 1 an ordinary blow (a reel; from above a stomp), 2 a heavy one, 4 shocking and 5 dazing (the
   stuns), 6 knocking away, 7 squashing, 9 knocking down, 0x0A knocking up. The goons' strikes 1 (goon_strike_hit_box
   0401 and the like), their jump attack coming down 1 (0801), their strike on the run 0A (goon_strike_and_run 080A);
   the umbrella's push 0A (umbrella_goon_long 080A), its other blows 1; the fat goons' blows 1 (0801), their heavy strike
   after a wind-up 7 (0C07), their bump 0A (fat_goon_bump_move 080A); the zombies' swipe 1, their leap 9 (0C09); the
   lumberjack's axe 9 (0809); the gorilla's and the rabbit's 1; the ninjas' 1; the donut's roll 7 (0807); the clown on
   his ball 0A (040A); the robot's punch 9 (0809); the mallet 7; the men in suits, the hose and the ghost 1. What they
   throw: the hat 2 (0402), the bomb 5 (0C05), the star 1, the devil's bolt and the robot's spark 4 (0804), the
   saxophone's note 7 (0807), the donut's small one, the hose's puff and the robot's part 1. Springfield's doors 2
   (door_kind_12 0402), Krustyland's things 0A (charging_scenery and the boulders: 080A). 0 for an object of none of
   these */
unsigned mod_enemy_kind(uint32_t enemy)
{
	const goon *g;
	bool last;
	unsigned block;

	if (enemy < OBJECT_ADDRESS(0) || (OBJECT(enemy)->kind & 0x7Fu) != GOON_KIND)
		return 0u;
	g = goon_of(enemy);
	block = g->block ? g->block : g->type;
	last = block < MOD_GOON_TYPES && mod_goon_block_of(block) != 0u
		&& g->animation == DATA32(mod_goon_block_of(block)) - 1u;      /* (its set's last: a leap's, a run's box) */
	switch (g->hat)
	{
	case 0u:
		break;
	case 1u:
		return 2u;              /* (its hat) */
	case 2u:
		return 5u;              /* (a bomb's burst) */
	case 3u:
		return 1u;              /* (a ninja's star) */
	case 4u:                        /* (a thing of its own: by its thrower) */
		return g->type == 19u || g->type == 36u ? 4u : 1u;
	case 5u:
		return 7u;              /* (the saxophone's note) */
	case 9u:
		return 1u;              /* (the robot's part) */
	case 11u:
		return 2u;              /* (Springfield's doors and things) */
	case 14u:
		return 0x0Au;           /* (Krustyland's things: KT_HAT) */
	default:
		return 0u;
	}
	switch (g->type)
	{
	case 0u: case 1u: case 3u: case 4u: case 32u: case 33u: case 34u: case 35u:     /* (the goons) */
		return last && g->animation != A_LEAP ? 0x0Au : 1u;
	case 2u:                        /* (the one with an umbrella) */
		return g->animation == A_ARMED_CLOSE ? 0x0Au : 1u;
	case 5u: case 6u: case 7u: case 8u:     /* (the fat goons) */
		return g->animation == A_FAT_STRIKE ? 7u : g->animation == A_FAT_BUMP ? 0x0Au : 1u;
	case 29u:
		return 7u;              /* (the mallet) */
	case 9u: case 18u:              /* (the zombies) */
		return last ? 9u : 1u;
	case 10u: case 36u:             /* (the lumberjack, the robot) */
		return 9u;
	case 17u:                       /* (the donut) */
		return g->animation == D_ROLL ? 7u : 1u;
	case 27u:
		return 0x0Au;           /* (the clown on his ball) */
	case 11u: case 12u: case 13u: case 14u: case 15u: case 19u: case 20u:
	case 21u: case 22u: case 23u: case 24u: case 25u: case 26u: case 28u: case 30u: case 31u:
		return 1u;
	default:
		return 0u;
	}
}

static void hit(uint32_t object, goon *g)
{
	static unsigned knock_turn;
	const uint32_t attacker = 0x60000u | OBJECT(object)->attacker;
	const bool by_player = is_seat_object(attacker);
	const bool faces_left = (OBJECT(object)->flags & 0x40u) != 0u;
	const bool dead = OBJECT(object)->health == 0u && OBJECT(object)->health_bars == 0u;
	const unsigned move = (OBJECT(object)->hit & 0x7Fu) % 12u;      /* (a turtle's blows are 12 kinds, by its move) */
	const unsigned thrown_blow = g->thrown_blow;    /* (a thing thrown at it: its blow there, whoever threw it) */
	const unsigned kind_there = thrown_blow ? thrown_blow & 0xFFu
		: by_player ? (unsigned)mod_blow(seat_of(attacker), move) & 0xFFu : 0u;
	bool pushed_right, behind, knocks, swung, thrown_down, second = move == 1u;
	uint8_t sound = 0xA8u;

	g->thrown_blow = 0u;
	OBJECT(object)->flags &= (uint8_t)~0xEu;
	effect(MOD_SOUND_HIT, sound);   /* (that game's own sound of an enemy hit, or without its sound board this one's) */
	stand_still(object);
	if (JAPANESE(ENEMIES))
		OBJECT(object)->height_speed = 0;       /* (the Japanese set's stops its height speed as it is hit) */
	g->move = NO_MOVE;
	leave_side(g);
	if (g->holding)         /* a blow frees the player it holds (as the game frees one a Foot soldier holds) */
	{
		OBJECT(SEAT_OBJECT(g->holding - 1u))->turtle.escape_presses = 0x10u;
		let_go(g);
	}
	/* which way the blow pushes it: the way its hitter moves, or from the side its hitter stands; the way it faces
	   is a blow from behind */
	pushed_right = OBJECT(attacker)->x_speed != 0 ? OBJECT(attacker)->x_speed > 0 : across(object, attacker) < 0;
	behind = by_player && faces_left != pushed_right;
	knocks = by_player && (move == 2u || move == 4u || move == 5u || move >= 8u);
	/* (a swing of the mop or the hammer a character has picked up: there the kind of blow that sends it flying) */
	swung = by_player && (mod_weapon(seat_of(attacker)) == 6u || mod_weapon(seat_of(attacker)) == 7u);
	if (kind_there)                 /* (an extra character's blow: of its kind there) */
	{
		knocks = kind_there == 0x14u;
		swung = kind_there == 0x13u;
		second = kind_there == 0x12u;
	}
	if (few(g->type))               /* (an enemy with few animations has none of being sent flying: knocked down) */
	{
		knocks = knocks || swung || dead || in_air(object) || g->thrown == 2u;
		swung = false;
	}
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "goon %u frame %llu hit: blow %02x, %s%s%s, type %u, bars %u, health %u\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame, OBJECT(object)->hit, behind ? "from behind" : "from the front",
			in_air(object) ? ", in the air" : "", g->thrown ? ", thrown off" : "", g->type, OBJECT(object)->health_bars, OBJECT(object)->health);
	g->lying = 0u;
	g->hitter = by_player ? (uint8_t)(seat_of(attacker) + 1u) : 0u;
	OBJECT(object)->routine = REACT;
	/* The men in suits take a blow and react as there (the program's enemies/hurt.c and its table of hit
	   animations). An extra character's blow is what it is in that game (mod_blow): it takes what it takes there
	   of the man's life with its helmet (4 of its 12 an ordinary one, 8 a weapon's, all 12 the jump kick), and is of
	   its kind there; a turtle's takes an ordinary one's 4, and is of the kind of this mod's pairing.
	   Its life gone, its helmet flies off, and it stands there, out of the blows' reach, for its animation of that;
	   then it is its other kind, which one blow beats: it drops where it is, shows its defeat to the end and blinks
	   out. A blow that sends flying or knocks down (13, 14), any blow in the air, or an ordinary one of kind 11 from
	   the front sends it up at 4 a frame and 2 a frame the way the blow pushes, under a gravity of 60, to lie 16
	   frames and get up; any other is a flinch. */
	if (as_there(g->type))
	{
		const unsigned blow = thrown_blow ? thrown_blow : by_player ? player_blow(seat_of(attacker), move) : 0u,
			kind = blow & 0xFFu;
		const bool paired = by_player && (move == 2u || move == 4u || move == 5u || move >= 8u);
		const bool down = (kind ? kind >= 0x13u : paired) || in_air(object);
		const bool first = kind ? kind == 0x11u : move == 1u;

		g->thrown = 0u;
		if (helmeted(g->type))
		{
			const unsigned takes = blow_takes(by_player, blow ? blow >> 8 : 4u);

			g->life = (uint8_t)(g->life > takes ? g->life - takes : 0u);
			if (getenv("TMNT_GOONS_LOG"))
				fprintf(stderr, "goon %u frame %llu its blow there: kind %02x, takes %u, leaves %u\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
					(unsigned long long)tmnt_board.frame, kind, takes, g->life);
			if (g->life == 0u || dead)
			{
				OBJECT(object)->health_bars = 0u;
				OBJECT(object)->health = 1u;
				throw_helmet(object);
				replay(object, g, A_DYING);
				g->step = R_HELMET_OFF;
				return;
			}
			OBJECT(object)->health_bars = 0x40u;    /* (the engine's count of its life is not what it goes by) */
			OBJECT(object)->health = 0x10u;
		}
		if (dead)
			g->step = R_SUIT_DROP;
		else if (down || (!behind && first))
		{
			replay(object, g, !down ? A_FLINCH : behind ? A_KNOCKED_BACK : A_KNOCKED_FORWARD);
			OBJECT(object)->x_speed = pushed_right ? 0x200 : -0x200;
			OBJECT(object)->height_speed = 0x400;
			g->step = R_SUIT_UP;
		}
		else
		{
			replay(object, g, behind ? A_FLINCH_BEHIND : A_FLINCH);
			g->step = R_FLINCH;
		}
		return;
	}
	thrown_down = g->thrown == 2u;          /* (the fat goon thrown off: knocked down) */
	if (g->thrown)          /* thrown off by the player it held: flinches going back */
	{
		g->thrown = 0u;
		if (!dead && !thrown_down)
		{
			replay(object, g, A_FLINCH);
			OBJECT(object)->x_speed = faces_left ? 0x100 : -0x100;
			g->step = R_FLINCH;
			return;
		}
	}
	if (swung && JAPANESE(WEAPONS_IN_AIR))
	{
		/* (the Japanese set's swing of a weapon is its far knock, its hit of kind 15: thrown at 400, twice the knock's,
		   and up at 500 or 700 by chance, with the knock's animation and its sound, 63; then down as from a knock) */
		replay(object, g, behind ? A_KNOCKED_FORWARD : A_KNOCKED_BACK);
		OBJECT(object)->x_speed = (behind == faces_left) ? -0x400 : 0x400;
		OBJECT(object)->height_speed = (roll(object) & 2u) ? 0x700 : 0x500;
		effect(0x6300u, 0u);
		g->behind = behind;
		g->step = R_KNOCKED;
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "goon %u frame %llu: a far knock (the Japanese set's)\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
				(unsigned long long)tmnt_board.frame);
		return;
	}
	if (swung ? false : few(g->type) ? knocks : (dead || in_air(object)) ? (knock_turn++ & 1u) == 0u : knocks || thrown_down)
	{
		replay(object, g, behind ? A_KNOCKED_FORWARD : A_KNOCKED_BACK);
		OBJECT(object)->x_speed = (behind == faces_left) ? -0x200 : 0x200;
		if ((int16_t)OBJECT(object)->height - (int16_t)((uint16_t)OBJECT(object)->floor_height << 8) < 0x2000)
			OBJECT(object)->height_speed = 0x200;
		g->behind = behind;
		g->step = R_KNOCKED;
	}
	else if (swung || dead || in_air(object))
	{
		replay(object, g, behind ? A_FLYING : A_SPINNING);
		OBJECT(object)->x_speed = (behind == faces_left) ? -0x200 : 0x200;
		g->behind = behind;
		g->timer = 0x20u;
		g->step = R_FLYING;
	}
	else
	{
		replay(object, g, behind ? A_FLINCH_BEHIND : second ? A_FLINCH_2 : A_FLINCH);
		g->step = R_FLINCH;
	}
}

static void react(uint32_t object, goon *g)
{
	switch (g->step)
	{
	default:
	case R_FLINCH:          /* (thrown off, it goes back as it flinches): to its end, then it can be hit again and thinks */
		move_object_blocked(object);
		if (over(object, g))
		{
			stand_still(object);
			OBJECT(object)->flags |= 2u;
			OBJECT(object)->routine = THINK;
		}
		break;
	case R_KNOCKED:         /* knocked down: in the air until it lands; on its back it lies 4 frames and 16 more */
		if (fall(object, 0x20))
		{
			if (!g->behind)
				replay(object, g, A_ON_BACK);
			lie_or_die(object, g, g->behind ? 0x20u : 0x14u);
		}
		break;
	case R_FLYING:          /* sent flying: its 32 frames, then down */
		fall(object, 0x20);
		if (--g->timer == 0u)
			g->step = R_DOWN;
		break;
	case R_DOWN:
		if (fall(object, 0x20))
			lie_or_die(object, g, 0x20u);
		break;
	case R_LYING:           /* lies its time, then gets up */
		if (--g->timer == 0u)
		{
			replay(object, g, A_GET_UP);
			if (g->type >= 16u)     /* (the newer ones as there: within the blows' reach again as it gets up) */
				OBJECT(object)->flags |= 2u;
			g->step = R_GETTING_UP;
		}
		break;
	case R_GETTING_UP:
		if (over(object, g))
		{
			OBJECT(object)->flags |= 2u;
			OBJECT(object)->routine = THINK;
		}
		break;
	case R_HELMET_OFF:      /* (down to the floor if the blow met it in the air) */
		fall(object, 0x60);
		if (over(object, g))
		{
			g->type++;
			g_type = g->type;
			g_block = g->type;
			replay(object, g, A_STAND);
			OBJECT(object)->flags |= 2u;
			OBJECT(object)->routine = THINK;
		}
		break;
	case R_SUIT_UP:         /* a man in a suit knocked up: down again, it lies 16 frames */
		if (fall(object, 0x60))
		{
			stand_still(object);
			g->timer = 0x10u;
			g->step = R_LYING;
		}
		break;
	case R_SUIT_DROP:       /* ... beaten: to the floor where it is, then its defeat */
		if (fall(object, 0x60))
			lie_or_die(object, g, 0x10u);
		break;
	case R_DYING:           /* blinks for its last 16 frames, and is gone */
		if (g->type == 16u && g->lying != 0u && --g->lying == 0u)
			effect(0x5100u, 0u);
		if (g->timer < 0x10u && as_there(g->type))      /* (shown every other frame, as there) */
			OBJECT(object)->flags ^= 0x80u;
		else if (g->timer < 0x10u)
			OBJECT(object)->flags = (uint8_t)((OBJECT(object)->flags & ~0x80u) | ((g->timer & 2u) ? 0x80u : 0u));
		if (--g->timer == 0u)
			remove_object(object);
		break;
	}
}

/* ---- the two that fly ---- */

/* The other game's sixth stage has two enemies that fly, the devil on a cloud and the saxophone, each with code of
   its own there (simpsons-decomp's src/enemies/cloud_devil.c and flying_saxophone.c) and tables of its own, which
   its block has whole (mod/tools/build_simpsons.py: 'tables'; where in them each table is, here). One flies 64
   above the floor, bobbing, about the player nearest it: its heading, one of sixteen ways round, sweeps to and fro
   through the half that is toward the player, at its own rate; its speeds across and in depth are its heading's,
   but in depth it follows the player while it is not level with it. After a wait the devil stops, calls its
   lightning for 64 frames, lets a bolt down under it and waits 32 more; the saxophone throws three notes, 7 frames
   apart, flying on, which burst where they land, a blow for two frames. A blow stops one for 30 frames, shaking,
   every other frame in its scene's last sprite palette; beaten, it falls. After its stay (600 frames the devil,
   1200 the saxophone) it rises away.
   The saxophone leaps in from the front, drawn small: from the middle of the screen, 90 up and half its size, it
   goes right (3 a frame, less 1/16 each frame), back and up (2 a frame, less 1/16), its zoom a step nearer its own size each frame; once
   it falls its zoom goes two steps a frame to its own size, swings back left (its speed across less its table's slowdown
   each frame) and comes down (a gravity of 20) to its flying height, hovers 32 frames, flies on 18 by its heading
   and joins the fight. */

typedef struct
{
	uint16_t ways, headings, rates, shakes, bob_up, bob_down, waits, slow, fast;
} flyer_tables;

static const flyer_tables k_flyer_tables[2] =
{
	{ 0x2Au, 0x31u, 0x38u, 0x61u, 0x65u, 0x85u, 0xA5u, 0xA9u, 0xE9u },
	{ 0x1Eu, 0x25u, 0x2Cu, 0xA5u, 0xA9u, 0xC9u, 0xE9u, 0xEDu, 0xEDu },      /* (the saxophone has one table of speeds) */
};
#define NOTE_ANIMATIONS 0x17Bu  /* the saxophone's notes: their animations (six), and their four speeds across */
#define NOTE_SPEEDS 0x181u
#define LEAP_SLOWDOWNS 0x33u    /* the saxophone's way in: what its speed across loses a frame coming down, and its */
#define LEAP_DEPTH_SPEEDS 0x41u /* speed in depth then, by its variant (16 bits each) */
#define FLY_HEIGHT 0x40

static const flyer_tables *fly_tables(void)
{
	return &k_flyer_tables[g_type == 20u ? 1u : 0u];
}

static uint32_t fly_table(unsigned offset)
{
	return DATA32(behaviour() + 188u) + offset;
}

/* its height by its bobbing: on its way in the table that goes up, again and again; flying, the one that goes
   down once and the one that goes up seven times */
static void fly_bob(uint32_t object, goon *g, bool coming_in)
{
	int bob;

	if (coming_in)
	{
		bob = DATA8(fly_table(fly_tables()->bob_up) + (g->bob & 0x1Fu));
		g->bob = (uint8_t)((g->bob + 1u) & 0x1Fu);
	}
	else
	{
		bob = (g->bob & 0xE0u) != 0u ? (int)DATA8(fly_table(fly_tables()->bob_up) + (g->bob & 0x1Fu))
			: (int)DATA8S(fly_table(fly_tables()->bob_down) + (g->bob & 0x1Fu));
		g->bob++;
	}
	OBJECT(object)->height = (uint16_t)((OBJECT(object)->floor_height + FLY_HEIGHT + bob) << 8);
}

static unsigned fly_wait(uint32_t object)
{
	const unsigned wait = DATA8(fly_table(fly_tables()->waits) + (roll(object) & 3u));

	return wait ? wait : 1u;
}

/* a frame of its flight: its heading swept, its speeds by it, and its move */
static void fly_steer(uint32_t object, goon *g, bool fast)
{
	uint32_t target, speeds;
	int dx, dy;
	unsigned whole;

	if (g->flying_at > 3u || !in_play(g->flying_at) || (tmnt_board.frame & 0x7Fu) == 0u)
		g->flying_at = (uint8_t)nearest_player(object);
	target = SEAT_OBJECT(g->flying_at & 7u);
	dx = g->flying_at < NOBODY ? across(object, target) : 0;
	dy = g->flying_at < NOBODY ? in_depth(object, target) : 0;
	g->heading = (uint16_t)((g->sweep_way ? g->heading - g->sweep_rate : g->heading + g->sweep_rate) & 0x0FFFu);
	whole = g->heading >> 8;
	if (whole == ((dx > 0) == (g->sweep_way != 0u) ? 0xCu : 4u))
		g->sweep_way = (uint8_t)~g->sweep_way;
	speeds = fly_table(fast ? fly_tables()->fast : fly_tables()->slow) + 4u * whole;
	OBJECT(object)->x_speed = DATA16S(speeds);
	OBJECT(object)->y_speed = (int16_t)-DATA16S(speeds + 2u);      /* (there the depth grows toward the front) */
	if (abs(dy) >= 4)
		OBJECT(object)->y_speed = dy > 0 ? 0x100 : -0x100;
	/* (kept on the screen: 16 inside its sides, as there) */
	if ((int16_t)OBJECT(object)->screen_x < 0x70)
		OBJECT(object)->x_speed = 0x200;
	else if ((int16_t)OBJECT(object)->screen_x >= 0x190)
		OBJECT(object)->x_speed = -0x200;
	move_object_blocked(object);
}

static void fly_take_off(uint32_t object, goon *g)
{
	OBJECT(object)->flags |= 2u;
	g->flying_at = (uint8_t)nearest_player(object);
	g->timer = (uint8_t)fly_wait(object);
	replay(object, g, g_type == 19u ? C_FLY : S_FLY);
	OBJECT(object)->routine = FLY;
}

/* its way in: the devil appears where it is, at its height; the saxophone leaps in from the front (fly) */
static void fly_enter(uint32_t object, goon *g)
{
	static unsigned variants;
	const unsigned variant = variants++ % 7u;       /* (its table's seven ways to sweep, in turn) */

	g->variant = (uint8_t)variant;
	g->sweep_way = DATA8(fly_table(fly_tables()->ways) + variant);
	g->heading = (uint16_t)(DATA8(fly_table(fly_tables()->headings) + variant) << 8);
	g->sweep_rate = DATA8(fly_table(fly_tables()->rates) + variant);
	g->stay = g_type == 19u ? 600u : 1200u;
	g->flying_at = (uint8_t)nearest_player(object);
	OBJECT(object)->flags &= (uint8_t)~2u;
	if (g_type == 19u)
	{
		OBJECT(object)->height = (uint16_t)((OBJECT(object)->floor_height + FLY_HEIGHT) << 8);
		replay(object, g, C_APPEAR);
		effect(0x6C00u, 0u);            /* (its sound of appearing) */
		g->step = 2u;
	}
	else
	{
		OBJECT(object)->flags &= (uint8_t)~0x80u;       /* (not shown until it is put where its leap starts) */
		replay(object, g, S_FLY);
		g->step = 0u;
	}
	OBJECT(object)->routine = FLY_IN;
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "goon %u frame %llu flies in (sweeps %s from %u at %u)\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame, g->sweep_way ? "back" : "on", g->heading >> 8, g->sweep_rate);
}

/* the devil's bolt: a thing of its own under the cloud, its box out for as long as it shows */
static void drop_bolt(uint32_t object)
{
	uint32_t bolt = 0;
	goon *b;
	int height;

	if (!free_for_thing(object, &bolt))
		return;
	memcpy(OBJECT(bolt), OBJECT(object), 0x50u);
	b = goon_of(bolt);
	memset(b, 0, sizeof(*b));
	b->hat = 4u;
	b->type = (uint8_t)g_type;
	b->block = (uint8_t)g_block;
	b->target = NOBODY;
	b->animation = 0xFFu;
	b->seen = tmnt_board.frame + 1u;
	b->timer = (uint8_t)time_of(C_BOLT);
	/* (24 in front of the devil, 48 under it) */
	OBJECT(bolt)->x += (uint32_t)(((OBJECT(object)->flags & 0x40u) ? -0x18 : 0x18) * 256);
	height = (int)OBJECT(object)->height_whole - 0x30;
	OBJECT(bolt)->height = (uint16_t)((height > (int)OBJECT(object)->floor_height ? height : (int)OBJECT(object)->floor_height) << 8);
	OBJECT(bolt)->x_speed = 0;
	OBJECT(bolt)->y_speed = 0;
	OBJECT(bolt)->height_speed = 0;
	OBJECT(bolt)->flags = (uint8_t)((OBJECT(object)->flags & 0x40u) | 0x84u);
	OBJECT(bolt)->attack = (OBJECT(object)->flags & 0x40u) ? 0x80u : 0u;
	OBJECT(bolt)->health = 0u;
	OBJECT(bolt)->health_bars = 0u;
	OBJECT(bolt)->shadow = 0u;
	OBJECT(bolt)->routine = BOLT;
	OBJECT(bolt)->state = 0u;
	set_animation(0u, bolt, animation_address(C_BOLT));
	effect(0x4C00u, 0u);
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "goon %u frame %llu lets a bolt down (object %u)\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame, (unsigned)((bolt - OBJECT_ADDRESS(0)) / 0x50u));
}

static void run_bolt(uint32_t bolt, goon *b)
{
	if (getenv("TMNT_GOONS_LOG") && (OBJECT(bolt)->flags & 8u) != 0u)
		fprintf(stderr, "bolt %u frame %llu strikes a player\n", (unsigned)((bolt - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame);
	if (b->timer == 0u || --b->timer == 0u)
	{
		b->hat = 0u;
		remove_object(bolt);
	}
}

/* the saxophone's note: thrown up (4 a frame) and forward at one of its four speeds, under a gravity of 60 */
static void throw_note(uint32_t object, unsigned which)
{
	uint32_t note = 0;
	goon *n;
	int speed;

	if (!free_for_thing(object, &note))
		return;
	memcpy(OBJECT(note), OBJECT(object), 0x50u);
	n = goon_of(note);
	memset(n, 0, sizeof(*n));
	n->hat = 5u;
	n->type = (uint8_t)g_type;
	n->block = (uint8_t)g_block;
	n->target = NOBODY;
	n->animation = 0xFFu;
	n->seen = tmnt_board.frame + 1u;
	/* (16 in front of it, 16 up) */
	OBJECT(note)->x += (uint32_t)(((OBJECT(object)->flags & 0x40u) ? -0x10 : 0x10) * 256);
	OBJECT(note)->height = (uint16_t)(OBJECT(object)->height + 0x1000u);
	speed = DATA16S(fly_table(NOTE_SPEEDS) + 2u * (roll(object) & 3u));
	OBJECT(note)->x_speed = (int16_t)((OBJECT(object)->flags & 0x40u) ? -speed : speed);
	OBJECT(note)->y_speed = 0;
	OBJECT(note)->height_speed = 0x400;
	OBJECT(note)->flags = (uint8_t)((OBJECT(object)->flags & 0x40u) | 0x80u);
	OBJECT(note)->attack = 0u;
	OBJECT(note)->health = 0u;
	OBJECT(note)->health_bars = 0u;
	OBJECT(note)->routine = NOTE_FLYING;
	OBJECT(note)->state = 0u;
	set_animation(0u, note, animation_address(DATA8(fly_table(NOTE_ANIMATIONS) + which % 6u) & 0x7Fu));
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "goon %u frame %llu throws a note (object %u)\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame, (unsigned)((note - OBJECT_ADDRESS(0)) / 0x50u));
}

static void run_note(uint32_t note, goon *n)
{
	if (OBJECT(note)->routine == NOTE_FLYING)
	{
		if (!fall(note, 0x60))
			return;
		/* landed: its burst (its set's last animation here), a blow for two frames */
		OBJECT(note)->x_speed = 0;
		OBJECT(note)->attack = (OBJECT(note)->flags & 0x40u) ? 0x80u : 0u;
		OBJECT(note)->flags = (uint8_t)((OBJECT(note)->flags & 0x40u) | 0x84u);
		set_animation(0u, note, animation_address(DATA32(mod_goon_block_of(g_block)) - 1u));
		n->timer = 2u;
		n->lying = (uint16_t)time_of(DATA32(mod_goon_block_of(g_block)) - 1u);
		OBJECT(note)->routine = NOTE_BURSTING;
		return;
	}
	if (getenv("TMNT_GOONS_LOG") && (OBJECT(note)->flags & 8u) != 0u && n->timer != 0u)
		fprintf(stderr, "note %u frame %llu its burst strikes a player\n", (unsigned)((note - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame);
	if (n->timer != 0u && --n->timer == 0u)
		OBJECT(note)->flags &= (uint8_t)~0xCu;
	if (n->lying == 0u || --n->lying == 0u)
	{
		n->hat = 0u;
		remove_object(note);
	}
}

/* the engine set it here: a blow landed on it */
static void fly_hit(uint32_t object, goon *g)
{
	const bool beaten = OBJECT(object)->health == 0u && OBJECT(object)->health_bars == 0u;

	OBJECT(object)->flags &= (uint8_t)~0xEu;
	effect(g_type == 19u ? MOD_SOUND_HIT : 0x5300u, 0xA8u);        /* (the saxophone has a sound of its own for it) */
	stand_still(object);
	OBJECT(object)->height_speed = 0;
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "goon %u frame %llu hit: blow %02x, flying at height %u, health %u\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame, OBJECT(object)->hit, OBJECT(object)->height_whole, OBJECT(object)->health);
	if (beaten)
	{
		OBJECT(object)->colour = 0xFFu;
		replay(object, g, g_type == 19u ? C_FALL : S_BEATEN);
		mod_enemy_beaten(object);
		g->step = 0u;
		OBJECT(object)->routine = FLY_BEATEN;
		return;
	}
	g->kept = OBJECT(object)->height_whole;
	g->timer = 0x1Eu;
	replay(object, g, g_type == 19u ? C_HURT : S_HURT);
	OBJECT(object)->routine = FLY_HURT;
}

static void fly(uint32_t object, goon *g)
{
	const uint32_t target = SEAT_OBJECT(g->flying_at & 7u);

	switch (OBJECT(object)->routine)
	{
	case FLY_IN:
		if (g->step == 0u)              /* (the saxophone, put where its leap starts: its place on the screen is known now) */
		{
			OBJECT(object)->x += (uint32_t)((0x100 - (int16_t)OBJECT(object)->screen_x) * 256);
			OBJECT(object)->y += (uint32_t)((0x10 + 36 - (int16_t)OBJECT(object)->screen_y) * 256);        /* (36 up from the screen's foot, as there) */
			enemy_set_floor(object);
			OBJECT(object)->height = (uint16_t)((OBJECT(object)->floor_height + 90) << 8);
			OBJECT(object)->x_speed = 0x300;
			OBJECT(object)->y_speed = 0x80;
			OBJECT(object)->height_speed = 0x200;
			OBJECT(object)->flags = (uint8_t)((OBJECT(object)->flags & ~0x40u) | 0x80u);
			effect(MOD_SOUND_JUMP_IN, 0u);
			g->zoom = 0x80u;
			g->front = 1u;
			g->step = 3u;
		}
		else if (g->step == 3u)         /* (its leap, up and growing) */
		{
			move_object(object);
			OBJECT(object)->height = (uint16_t)(OBJECT(object)->height + OBJECT(object)->height_speed);
			g->zoom--;
			OBJECT(object)->x_speed = (int16_t)(OBJECT(object)->x_speed - 0x10);
			OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed - 0x10);
			if (OBJECT(object)->height_speed < 0)
			{
				OBJECT(object)->y_speed = (int16_t)-DATA16S(fly_table(LEAP_DEPTH_SPEEDS) + 2u * g->variant);
				g->front = 0u;
				g->step = 4u;
			}
		}
		else if (g->step == 4u)         /* (... down to its flying height, to its own size) */
		{
			g->zoom = (uint8_t)(g->zoom > 0x42u ? g->zoom - 2u : 0u);
			if ((int)OBJECT(object)->height_whole > (int)OBJECT(object)->floor_height + FLY_HEIGHT)
			{
				move_object(object);
				OBJECT(object)->height = (uint16_t)(OBJECT(object)->height + OBJECT(object)->height_speed);
				OBJECT(object)->x_speed = (int16_t)(OBJECT(object)->x_speed - DATA16S(fly_table(LEAP_SLOWDOWNS) + 2u * g->variant));
				OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed - 0x20);
			}
			else
			{
				stand_still(object);
				OBJECT(object)->height_speed = 0;
				g->zoom = 0u;
				g->timer = 0x20u;
				g->step = 1u;
			}
		}
		else if (g->step == 1u)         /* (... hovers 32 frames) */
		{
			fly_bob(object, g, true);
			if (--g->timer == 0u)
			{
				g->timer = 0x12u;
				g->step = 5u;
			}
		}
		else if (g->step == 5u)         /* (... and flies on 18 by its heading) */
		{
			fly_steer(object, g, false);
			if (--g->timer == 0u)
				fly_take_off(object, g);
		}
		else                            /* (the devil shows, to its animation's end) */
		{
			fly_bob(object, g, true);
			if (over(object, g))
				fly_take_off(object, g);
		}
		break;
	case FLY:
		if (g->stay == 0u)              /* its stay is over: up and away */
		{
			fly_steer(object, g, true);
			OBJECT(object)->height = (uint16_t)(OBJECT(object)->height + 0x100u);
			if (OBJECT(object)->height_whole >= 0xF0u)
			{
				if (getenv("TMNT_GOONS_LOG"))
					fprintf(stderr, "goon %u frame %llu flies away\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
						(unsigned long long)tmnt_board.frame);
				remove_object(object);
			}
			break;
		}
		g->stay--;
		fly_bob(object, g, false);
		fly_steer(object, g, false);
		if (--g->timer != 0u)
			break;
		if (g->flying_at < NOBODY)
			face(object, across(object, target));
		g->step = 0u;
		if (g_type == 19u)
		{
			stand_still(object);
			replay(object, g, C_LIGHTNING);
			g->timer = 0x40u;
		}
		else                            /* (three times in four its notes are three in a row of the first kinds) */
		{
			g->shots = 4u;
			g->timer = 1u;
			g->step = (++g->swings & 3u) != 0u ? 0u : 1u;
		}
		OBJECT(object)->routine = FLY_ATTACK;
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "goon %u frame %llu starts attack (flying at height %u, its target %d across, %d in depth)\n",
				(unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u), (unsigned long long)tmnt_board.frame, OBJECT(object)->height_whole,
				g->flying_at < NOBODY ? across(object, target) : 0, g->flying_at < NOBODY ? in_depth(object, target) : 0);
		break;
	case FLY_ATTACK:
		if (g_type == 19u)
		{
			if (--g->timer != 0u)
				break;
			if (g->step == 0u)
			{
				drop_bolt(object);
				g->timer = 0x20u;
				g->step = 1u;
				break;
			}
			replay(object, g, C_FLY);
			g->timer = (uint8_t)fly_wait(object);
			OBJECT(object)->routine = FLY;
			break;
		}
		fly_bob(object, g, false);
		fly_steer(object, g, false);
		if (g->flying_at < NOBODY)
			face(object, across(object, target));
		if (--g->timer != 0u)
			break;
		if (g->shots-- == 1u)
		{
			replay(object, g, S_FLY);
			g->timer = (uint8_t)fly_wait(object);
			OBJECT(object)->routine = FLY;
			break;
		}
		if (g->step == 0u && g->shots == 3u)    /* (its three in a row sound at the first) */
			effect(0x0F00u, 0u);
		replay(object, g, g->step ? S_THROW : S_VOLLEY);
		throw_note(object, g->step ? 4u + (g->shots & 1u) : (g->shots & 3u));
		g->timer = 7u;
		break;
	case FLY_HURT:          /* stopped at its height, shaking, for its 30 frames, every other one in its scene's last
	                           sprite palette (15); then on, soon to attack */
		OBJECT(object)->height = (uint16_t)((g->kept + DATA8S(fly_table(fly_tables()->shakes) + (g->timer & 3u))) << 8);
		OBJECT(object)->colour = (g->timer & 1u) == 0u ? 0x0Fu : 0xFFu;        /* (its timer, counted down first there) */
		if (--g->timer == 0u)
		{
			OBJECT(object)->colour = 0xFFu;
			OBJECT(object)->height = (uint16_t)(g->kept << 8);
			OBJECT(object)->flags |= 2u;
			replay(object, g, g_type == 19u ? C_FLY : S_FLY);
			g->timer = 0x10u;
			OBJECT(object)->routine = FLY;
		}
		break;
	default:                /* beaten: down to the floor, and gone at its animation's end (the devil's last one, landed) */
		if (g->step == 0u)
		{
			if (!fall(object, 0x60))
				break;
			if (g_type == 19u)
				replay(object, g, C_LANDED);
			effect(g_type == 19u ? 0x4800u : 0x7700u, 0u);  /* (each lands with its own sound) */
			g->step = 1u;
		}
		if (over(object, g))
			remove_object(object);
		break;
	}
}

/* an object's zoom as the other game's sprite chip has it (0: its own size), for the engine's sprite lists */
uint32_t mod_object_zoom(uint32_t object)
{
	const goon *g;

	if (object < OBJECT_ADDRESS(0) || (OBJECT(object)->kind & 0x7Fu) != GOON_KIND)
		return 0u;
	g = goon_of(object);
	{
		static int forced = -1;         /* (for tests: TMNT_GOONS_ZOOM=20 draws every enemy of the mod's at that zoom) */

		if (forced < 0)
			forced = getenv("TMNT_GOONS_ZOOM") ? (int)strtoul(getenv("TMNT_GOONS_ZOOM"), NULL, 16) & 0xFF : 0;
		if (forced >= 0x10 && g->hat == 0u)
			return forced == 0x40 ? 0u : (uint32_t)forced;
	}
	if ((g->zoom == 0u || g->zoom == 0x40u) && (g->zoom_y == 0u || g->zoom_y == 0x40u))
		return 0u;
	if (g->zoom == 0u)
		return 0x40u;
	return g->zoom < 0x10u ? 0x10u : g->zoom;       /* (that game's program takes it no bigger than four times) */
}

/* ... its zoom up and down, when that is not its zoom across (0: the same) */
uint32_t mod_object_zoom_y(uint32_t object)
{
	const goon *g;

	if (object < OBJECT_ADDRESS(0) || (OBJECT(object)->kind & 0x7Fu) != GOON_KIND)
		return 0u;
	g = goon_of(object);
	if (g->zoom_y == 0u || g->zoom_y == (g->zoom ? g->zoom : 0x40u))
		return 0u;
	return g->zoom_y < 0x10u ? 0x10u : g->zoom_y;
}

/* whether an object is drawn in front of every other, for the engine's list of what it draws */
int mod_object_in_front(uint32_t object)
{
	return object >= OBJECT_ADDRESS(0) && (OBJECT(object)->kind & 0x7Fu) == GOON_KIND && !goon_of(object)->hat
		&& goon_of(object)->front == 1u;
}

/* ... or behind the front layer of a stage of the other game's (it is in a doorway: its 'front' is 2) */
static bool cem_behind(uint32_t object);
static bool mc_behind(uint32_t object);

int mod_object_behind(uint32_t object)
{
	if (cem_behind(object))         /* (a player gone through the cemetery's door: cemetery_closing) */
		return 1;
	if (mc_behind(object))          /* (a player rising on Moe's Tavern's platform: moes_closing) */
		return 1;
	return object >= OBJECT_ADDRESS(0) && (OBJECT(object)->kind & 0x7Fu) == GOON_KIND
		&& (!goon_of(object)->hat || goon_of(object)->hat == 14u || goon_of(object)->hat == 11u) && goon_of(object)->front == 2u;
}

/* ---- the ghost on a rope ---- */

/* The other game's third stage has a ghost hanging on a rope, 128 above the floor (its src/enemies/ghost_on_rope.c).
   Every 4 frames it looks for the nearest player, and with one within 64 of it across and in depth it comes down,
   2 a frame, with a sound; 16 above the floor it stops, its box out, for 8 to 39 frames, then goes up again as
   fast. A blow stops it; it flashes 8 frames and falls, and where it lands, in a puff and with a sound, it is a
   plain goon on its back, which gets up to fight with one blow's worth of life.
   Here it hangs where it came in, on the screen, and when no blow has brought it down in 20 seconds it goes: the
   turtle game waits for its enemies to be beaten. */
static void ghost_hit(uint32_t object, goon *g)
{
	OBJECT(object)->flags &= (uint8_t)~0xEu;
	effect(MOD_SOUND_HIT, 0xA8u);
	stand_still(object);
	OBJECT(object)->height_speed = 0;
	g->timer = 8u;
	g->step = 5u;
	OBJECT(object)->routine = GHOST;
}

static void ghost(uint32_t object, goon *g)
{
	const unsigned nearest = nearest_player(object);
	const uint32_t player = SEAT_OBJECT(nearest & 7u);
	const int floor = OBJECT(object)->floor_height;

	switch (g->step)
	{
	case 0:         /* (put on the screen, as far back as the players stand at most: its place there is known now) */
	{
		int to_x = (int16_t)OBJECT(object)->screen_x, to_y = (int16_t)OBJECT(object)->screen_y;

		to_x = to_x < 0x80 ? 0x80 : to_x > 0x180 ? 0x180 : to_x;
		to_y = to_y < 0x10 ? 0x10 : to_y > floor_back() ? floor_back() : to_y;
		OBJECT(object)->x += (uint32_t)((to_x - (int16_t)OBJECT(object)->screen_x) * 256);
		OBJECT(object)->y += (uint32_t)((to_y - (int16_t)OBJECT(object)->screen_y) * 256);
		enemy_set_floor(object);
		OBJECT(object)->height = (uint16_t)((OBJECT(object)->floor_height + 0x80) << 8);
		stand_still(object);
		OBJECT(object)->flags |= 0x82u;
		g->stay = 1200u;
		g->step = 1u;
		break;
	}
	case 1:         /* (watching) */
		if (g->stay == 0u || --g->stay == 0u)
		{
			remove_object(object);
			break;
		}
		if ((tmnt_board.frame & 3u) != 0u || nearest >= NOBODY)
			break;
		if (abs(across(object, player)) < 0x40 && abs(in_depth(object, player)) < 0x40)
		{
			face(object, across(object, player));
			effect(0x5000u, 0u);
			g->step = 2u;
		}
		break;
	case 2:         /* (coming down) */
		OBJECT(object)->height = (uint16_t)(OBJECT(object)->height - 0x200u);
		if ((int)OBJECT(object)->height_whole < floor + 0x10)
		{
			if (nearest < 4u)
				face(object, across(object, player));
			strike(object, g, H_DOWN);
			g->timer = (uint8_t)((roll(object) & 0x1Fu) + 8u);
			g->step = 3u;
		}
		break;
	case 3:         /* (at the foot of its drop, its box out) */
		if (getenv("TMNT_GOONS_LOG") && (OBJECT(object)->flags & 8u) != 0u)
			fprintf(stderr, "ghost %u frame %llu strikes a player\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
				(unsigned long long)tmnt_board.frame);
		if (--g->timer == 0u)
		{
			OBJECT(object)->flags &= (uint8_t)~0xCu;
			replay(object, g, H_HANGING);
			g->step = 4u;
		}
		break;
	case 4:         /* (going up) */
		OBJECT(object)->height = (uint16_t)(OBJECT(object)->height + 0x200u);
		if ((int)OBJECT(object)->height_whole >= floor + 0x80)
			g->step = 1u;
		break;
	case 5:         /* (hit: flashing, every other frame in its scene's last sprite palette) */
		OBJECT(object)->colour = (g->timer & 1u) != 0u ? 0x0Fu : 0xFFu;
		if (--g->timer == 0u)
		{
			OBJECT(object)->colour = 0xFFu;
			g->step = 6u;
		}
		break;
	default:        /* (falling; landed, a plain goon on its back) */
		if (!fall(object, 0x60))
			break;
		effect(0x6C00u, 0u);
		put_thing(object, DATA32(mod_goon_block_of(g_block)) - 1u, 0, 0);       /* (its puff: the block's last animation) */
		g->type = 0u;
		g->block = 0u;
		g_type = 0u;
		g_block = 0u;
		OBJECT(object)->health = 1u;
		OBJECT(object)->health_bars = 0u;
		stand_still(object);
		replay(object, g, A_ON_BACK);
		g->target = NOBODY;
		g->move = NO_MOVE;
		g->timer = 0x18u;
		g->step = R_LYING;
		OBJECT(object)->routine = REACT;
		break;
	}
}

/* ---- the swarm ---- */

/* That game's swarm that buzzes out of a thing knocked down and chases the players (its src/objects/
   buzzing_chaser.c). No blow reaches it. It rises a quarter of a pixel a frame for 32 frames along a widening
   spiral (its way round turning faster and its speed falling, every other frame), spirals 32 frames more, and then
   its box is out: it flies at the nearest player, 2 a frame, for 64 frames, of which the last 15 round in a circle,
   keeping 48 above where the player is; three times, with its buzz each time; then it circles 32 frames more,
   harmless, and flies off to the left, 4 a frame. */

/* a way round of 256, and a speed in 32nds of a pixel a frame, as the object's speeds across and in depth (there
   the way round 0 is right and 64 is back) */
static void swarm_heading(uint32_t object, unsigned way, unsigned speed)
{
	/* (a sine without the library's: Bhaskara's, good to a part in 600) */
	const float turn = (float)(way & 0x7Fu) * (3.14159265f / 128.0f);
	const float sine = 16.0f * turn * (3.14159265f - turn) / (5.0f * 9.8696044f - 4.0f * turn * (3.14159265f - turn));
	const float quarter = (float)((way + 0x40u) & 0x7Fu) * (3.14159265f / 128.0f);
	const float cosine = 16.0f * quarter * (3.14159265f - quarter) / (5.0f * 9.8696044f - 4.0f * quarter * (3.14159265f - quarter));

	OBJECT(object)->x_speed = (int16_t)(((way + 0x40u) & 0x80u ? -cosine : cosine) * (float)speed * 8.0f);
	OBJECT(object)->y_speed = (int16_t)((way & 0x80u ? -sine : sine) * (float)speed * 8.0f);
}

/* the way round from it to another object, as nearly as the corners of a diamond give it */
static unsigned swarm_way_to(uint32_t object, uint32_t other)
{
	const int dx = across(object, other), dy = in_depth(object, other);
	const int sum = abs(dx) + abs(dy);
	const int part = sum ? 64 * abs(dy) / sum : 0;          /* (0 to 64 within its quarter) */

	return (unsigned)(dx >= 0 ? (dy >= 0 ? part : 256 - part) : (dy >= 0 ? 128 - part : 128 + part)) & 0xFFu;
}

static void swarm(uint32_t object, goon *g)
{
	const uint32_t player = SEAT_OBJECT(g->flying_at & 7u);

	switch (g->step)
	{
	case 0:         /* (it buzzes out where it came in, on the screen) */
	{
		int to_x = (int16_t)OBJECT(object)->screen_x, to_y = (int16_t)OBJECT(object)->screen_y;

		to_x = to_x < 0x80 ? 0x80 : to_x > 0x180 ? 0x180 : to_x;
		to_y = to_y < 0x10 ? 0x10 : to_y > floor_back() ? floor_back() : to_y;
		OBJECT(object)->x += (uint32_t)((to_x - (int16_t)OBJECT(object)->screen_x) * 256);
		OBJECT(object)->y += (uint32_t)((to_y - (int16_t)OBJECT(object)->screen_y) * 256);
		enemy_set_floor(object);
		OBJECT(object)->height = (uint16_t)((uint16_t)OBJECT(object)->floor_height << 8);
		stand_still(object);
		OBJECT(object)->flags = (uint8_t)((OBJECT(object)->flags & 0x40u) | 0x80u);
		OBJECT(object)->shadow = 0u;
		effect(0x7200u, 0u);
		g->timer = 0x20u;
		g->way_round = 1u;      /* (how fast its way round turns) */
		g->kept = 0x40u;        /* (its speed) */
		g->heading = 0u;        /* (its way round) */
		g->shots = 4u;          /* (its chases left) */
		g->flying_at = (uint8_t)nearest_player(object);
		g->step = 1u;
		break;
	}
	case 1:         /* (rising along its spiral, then 32 frames more level) */
	case 2:
		if ((g->timer & 1u) != 0u)
		{
			g->way_round++;
			g->kept--;
			g->heading = (uint16_t)((g->heading + g->way_round) & 0xFFu);
			swarm_heading(object, g->heading, g->kept);
		}
		move_object(object);
		if (g->step == 1u)
			OBJECT(object)->height = (uint16_t)(OBJECT(object)->height + 0x40u);
		if (--g->timer != 0u)
			break;
		if (g->step == 1u)
		{
			replay(object, g, B_FLYING);
			g->timer = 0x20u;
			g->step = 2u;
			break;
		}
		OBJECT(object)->attack = (OBJECT(object)->flags & 0x40u) ? 0x80u : 0u;
		OBJECT(object)->flags |= 4u;
		g->timer = 1u;
		g->step = 3u;
		break;
	case 3:         /* (chasing) */
		if (--g->timer == 0u)
		{
			effect(0x7200u, 0u);
			g->timer = 0x40u;
			g->flying_at = (uint8_t)nearest_player(object);
			if (--g->shots == 0u || g->flying_at > 3u)
			{
				OBJECT(object)->flags &= (uint8_t)~0xCu;
				g->timer = 0x20u;
				g->step = 4u;
				break;
			}
			g->heading = (uint16_t)swarm_way_to(object, SEAT_OBJECT(g->flying_at & 7u));
			swarm_heading(object, g->heading, 0x40u);
		}
		else if (g->flying_at > 3u || OBJECT(player)->routine == 4u || g->timer < 0x0Fu)        /* (round in a circle: its
		                                                                                         player down, or its last frames) */
		{
			g->heading = (uint16_t)((g->heading + 0x10u) & 0xFFu);
			swarm_heading(object, g->heading, 0x40u);
		}
		else
		{
			g->heading = (uint16_t)swarm_way_to(object, player);
			swarm_heading(object, g->heading, 0x40u);
		}
		if (g->flying_at < NOBODY && (g->timer & 0x0Fu) == 0u)      /* (every 16 frames, toward 48 above its player) */
			OBJECT(object)->height_speed = (int)OBJECT(object)->height_whole <= (int)OBJECT(player)->height_whole + 0x30 ? 0x40 : -0x40;
		if (getenv("TMNT_GOONS_LOG") && (OBJECT(object)->flags & 8u) != 0u)
			fprintf(stderr, "swarm %u frame %llu strikes a player\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
				(unsigned long long)tmnt_board.frame);
		OBJECT(object)->flags &= (uint8_t)~8u;          /* (it strikes again as it goes) */
		move_object(object);
		OBJECT(object)->height = (uint16_t)(OBJECT(object)->height + OBJECT(object)->height_speed);
		break;
	case 4:         /* (round 32 frames more, harmless) */
		g->heading = (uint16_t)((g->heading + 0x10u) & 0xFFu);
		swarm_heading(object, g->heading, 0x40u);
		move_object(object);
		if (--g->timer == 0u)
		{
			OBJECT(object)->x_speed = -0x400;
			OBJECT(object)->y_speed = 0;
			g->step = 5u;
		}
		break;
	default:        /* (off to the left) */
		move_object(object);
		if ((int16_t)OBJECT(object)->screen_x < 0x40)
			remove_object(object);
		break;
	}
}

/* ---- the animals ---- */

/* The other game's animals that harm nobody (its objects/running_animal.c): a cat, a squirrel and a dog (types 37 to
   39). One runs in from the screen's side, a pixel a frame for 64 frames, out of the blows' reach; stops and stands
   for its time (64, 96 or 128 frames), where a blow reaches it; runs on 64 frames more, stands again, and then
   runs off for good. Hit, it is knocked away as there: in its knocked look it flies up the screen, 3 a frame and
   rising half a pixel a frame, growing a step of its zoom a frame (to twice its size at most; here for 20 frames,
   there until no floor is ahead); then it stops and comes down, faster by 10/256 a frame, back to its own size;
   landed, it runs off at 2 a frame.
   A player with nothing in hand that presses attack beside one standing picks it up, as there (an extra
   character: objects/mod_pickups.c, where it is the fourth of the things held): it is carried over the player's
   head, in its carried look, as high as that game's table says for the character. The player's next attack is its
   throw: where the throw's animation says, the animal flies the way the player faces, 2 a frame (the dog 4) and
   falling under a gravity of 20, with its yelp; an enemy it touches takes a blow of the player's, twice as hard as
   a bare-handed one, as a weapon thrown away. Landed, it is knocked away as when hit. Jump and attack together
   put it down. */
enum { M_RUN = 0x00, M_STAND = 0x01 };

static bool animal(unsigned type)
{
	return (type >= 37u && type <= 44u) || (type >= 46u && type <= 49u) || type == 53u || type == 54u || type == 56u
		|| type == 62u || (type >= 65u && type <= 67u) || (type >= 69u && type <= 72u) || type == 74u || (type >= 78u && type <= 84u)
		|| type == 95u || type == 96u || type == 108u || type == 109u || type == 114u;
	/* (108 Smithers's bomb to throw back, 109 Channel 6's moon set's prop, 114 the forest's rock; 40 the bluebird, 41 the rabbit that stands about, 42 to 44, 46 to 48, 53, 54 and 56 things, 49 the car's top, 62 a
	   cemetery barrel's body, 65 to 67 Moe's Tavern's things, 69 to 72 and 74 Springfield Butte's, 78 to 84 Dreamland's
	   letters, 95 and 96 Channel 6's telephone and throwing star) */
}

/* a thing of a scene's that is picked up and thrown: a newspaper box, a folded sign, a barrel (its animation lying
   and carried; the next is it flying, and 00 the burst it ends in) */
static bool obstacle(unsigned type)
{
	/* (53 and 54 Krustyland's ball and soda can, 56 the drink its stall hands out; 65 to 67 Moe's Tavern's crate and two things; 69 to 72 Springfield
	   Butte's rock, boulder, tree stump and stone, 74 its beehive; 78 to 84 Dreamland's letters) */
	return (type >= 42u && type <= 44u) || (type >= 46u && type <= 48u) || type == 53u || type == 54u || type == 56u
		|| (type >= 65u && type <= 67u) || (type >= 69u && type <= 72u) || type == 74u || (type >= 78u && type <= 84u)
		|| type == 95u || type == 96u   /* (Channel 6's telephone and throwing star) */
		|| type == 108u                 /* (the power plant's: Smithers's bomb to throw back at him) */
		|| type == 109u                 /* (Channel 6's moon set's prop) */
		|| type == 114u;                /* (the forest's rock) */
}

static unsigned obstacle_look(unsigned type)
{
	return type >= 46u ? 1u : 2u * (type - 41u);   /* (the stage's own: its set's burst, then the thing lying, flying) */
}

/* The tree's three bluebirds (that game's shaking scenery's children, 02DE75: its objects/bluebird.c, launched): they
   wait unseen where they start, by the tree, until the tree comes on the screen (left of 160 there); then each flies
   for 64 frames at its speeds (bluebird_launches, 02FF8B: across, deep and up, in 256ths a frame), the third from
   the screen's front, four times its size and growing to its own in its first 16, and they land on the tree,
   shaking it. There they sit, looking about now and then, until one is hit or the tree has scrolled left of its mark;
   then it shakes the tree again and flies off to the right, rising. */
#define TREE_BIRD_WAY 200u
static const struct { int16_t dx, dy, dz, x_speed, y_speed, z_speed; uint16_t mark; } k_tree_birds[3] = {
	{ -128, -3, 184, 0x200, 0, -0x100, 0xC0 }, { 80, -3, 160, -0x100, 0, -0x100, 0xE0 },
	{ -272, -67, 32, 0x400, 0x100, 0x100, 0xA0 } };
static uint32_t g_bird_tree[64];        /* (a tree's bird's tree, by its slot) */
static uint8_t g_bird_launch[64];
static void shake_tree(uint32_t tree);
static uint32_t g_door_called;       /* (the woman in the apron's restaurant door, hit: it calls her over) */
static uint32_t springfield_put(unsigned type, int screen_x, int depth, unsigned height, unsigned way, unsigned number,
	unsigned flags);

static void tree_birds(uint32_t tree)
{
	for (unsigned which = 0; which < 3u; which++)
	{
		const uint32_t bird = springfield_put(40u, (int16_t)OBJECT(tree)->screen_x + k_tree_birds[which].dx,
			(int16_t)OBJECT(tree)->screen_y + k_tree_birds[which].dy, OBJECT(tree)->height_whole + (unsigned)k_tree_birds[which].dz,
			TREE_BIRD_WAY, which, 0u);

		if (bird)
		{
			g_bird_tree[((bird - OBJECT_ADDRESS(0)) / 0x50u) & 63u] = tree;
			g_bird_launch[((bird - OBJECT_ADDRESS(0)) / 0x50u) & 63u] = (uint8_t)which;
		}
	}
}

/* the bird's tree while it is still the tree */
static uint32_t bird_tree(uint32_t bird)
{
	const uint32_t tree = g_bird_tree[((bird - OBJECT_ADDRESS(0)) / 0x50u) & 63u];

	return tree != 0u && (OBJECT(tree)->kind & 0x7Fu) == GOON_KIND && goon_of(tree)->hat == 11u && goon_of(tree)->variant == 5u
		? tree : 0u;
}

/* off the tree: it shakes the tree, and flies off to the right, rising */
static void bird_off_tree(uint32_t object, goon *g)
{
	shake_tree(bird_tree(object));
	OBJECT(object)->flags &= (uint8_t)~0xEu;
	replay(object, g, 2u);
	OBJECT(object)->x_speed = 0x100;
	face(object, 1);
	g->step = 16u;
}

static void animal_enter(uint32_t object, goon *g)
{
	OBJECT(object)->flags &= (uint8_t)~0x82u;       /* (not shown until it is put where it starts) */
	OBJECT(object)->health_bars = 0x40u;            /* (no blow beats it) */
	OBJECT(object)->health = 0x10u;
	replay(object, g, obstacle(g->type) ? obstacle_look(g->type) : g->type == 40u ? 2u : g->type == 41u ? 1u : M_RUN);
	g->paces = 2u;          /* (the runs it has before it runs off) */
	/* (a thing to throw that its stage's list put in lies where it is put: it does not come down from above) */
	g->step = obstacle(g->type) ? (g->put ? 31u : 32u) : g->type == 40u ? (g->put == TREE_BIRD_WAY + 1u ? 50u : 10u)
		: g->type == 41u ? (g->put ? 24u : 20u) : 0u;
	if (obstacle(g->type) && g->put)
		OBJECT(object)->flags |= 0x80u;
	if (g->type >= 78u && g->type <= 84u && g->put)        /* (Dreamland's letters: thrown in, falling to the right a
	                                                   little, as there, dreamland_obstacle_throw_in, with its sound) */
	{
		OBJECT(object)->x_speed = 0x100;
		effect(0x0301u, 0u);
	}
	g->put = 0u;
	OBJECT(object)->routine = ANIMAL;
}

static void animal_hit(uint32_t object, goon *g)
{
	OBJECT(object)->flags &= (uint8_t)~0xEu;
	OBJECT(object)->health_bars = 0x40u;
	OBJECT(object)->health = 0x10u;
	stand_still(object);
	if (g->type == 40u && g->step == 52u)   /* (a bird on the tree: off it) */
	{
		bird_off_tree(object, g);
		OBJECT(object)->routine = ANIMAL;
		return;
	}
	if (g->type == 40u)             /* (the bluebird: it jumps up, and flies off) */
	{
		replay(object, g, 2u);
		g->timer = 0x10u;
		g->step = 13u;
		OBJECT(object)->routine = ANIMAL;
		return;
	}
	if (g->type == 41u)             /* (the rabbit: it cries out and runs off to the left) */
	{
		effect(0x6300u, 0u);
		replay(object, g, 1u);
		OBJECT(object)->x_speed = -0x200;
		face(object, -1);
		g->step = 22u;
		OBJECT(object)->routine = ANIMAL;
		return;
	}
	replay(object, g, DATA32(mod_goon_block_of(g_block)) - 1u);
	OBJECT(object)->height_speed = 0x80;
	g->zoom = 0x40u;
	g->step = 4u;
	OBJECT(object)->routine = ANIMAL;
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "goon %u frame %llu: the animal is knocked away\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame);
}

static void thrown_hits(uint32_t object, const goon *g);

static void animal_run(uint32_t object, goon *g)
{
	static const uint8_t k_stops[3] = { 0x40, 0x60, 0x80 };
	const bool right = (int16_t)OBJECT(object)->screen_x >= 0x100;

	switch (g->step)
	{
	case 0:         /* (put where it runs in from: its place on the screen is known now) */
		{
			const int to_x = right ? MOD_SCREEN_RIGHT + 16 : MOD_SCREEN_LEFT - 16;
			int to_y = (int16_t)OBJECT(object)->screen_y;

			to_y = to_y < 0x10 ? 0x10 : to_y > floor_back() ? floor_back() : to_y;
			OBJECT(object)->x += (uint32_t)((to_x - (int16_t)OBJECT(object)->screen_x) * 256);
			OBJECT(object)->y += (uint32_t)((to_y - (int16_t)OBJECT(object)->screen_y) * 256);
			enemy_set_floor(object);
			OBJECT(object)->height = (uint16_t)((uint16_t)OBJECT(object)->floor_height << 8);
			stand_still(object);
			OBJECT(object)->x_speed = right ? -0x100 : 0x100;
			face(object, OBJECT(object)->x_speed);
			g->heading = (uint16_t)(right ? 1u : 0u);       /* (the way it runs: left) */
			OBJECT(object)->flags |= 0x80u;
			g->timer = 0x40u;
			g->step = 1u;
		}
		break;
	case 1:         /* (running) */
		move_object(object);
		if (--g->timer == 0u)
		{
			stand_still(object);
			replay(object, g, M_STAND);
			OBJECT(object)->flags |= 2u;
			g->timer = k_stops[(g->type - 37u) % 3u];
			g->step = 2u;
		}
		break;
	case 2:         /* (standing) */
		if (--g->timer == 0u)
		{
			OBJECT(object)->flags &= (uint8_t)~2u;
			replay(object, g, M_RUN);
			OBJECT(object)->x_speed = g->heading ? -0x100 : 0x100;
			face(object, OBJECT(object)->x_speed);
			g->timer = 0x40u;
			g->step = --g->paces != 0u ? 1u : 3u;
		}
		break;
	case 3:         /* (running off) */
		move_object(object);
		if ((int16_t)OBJECT(object)->screen_x < MOD_SCREEN_LEFT - 32 || (int16_t)OBJECT(object)->screen_x > MOD_SCREEN_RIGHT + 32)
		{
			g->zoom = 0u;
			remove_object(object);
		}
		break;
	/* The bluebird, as there (its objects/bluebird.c): it flies in from the screen's side, a pixel a frame and half a
	   pixel down, for 64 frames; comes down under a gravity of 20 and sits, looking round, where a blow reaches it,
	   for 128 frames or until it is hit; then it jumps up, 2 a frame for 16 frames, hangs 32 frames, and flies off
	   to the right, rising, faster each frame up to 2 a frame. */
	case 10:
		{
			const int to_x = right ? MOD_SCREEN_RIGHT + 16 : MOD_SCREEN_LEFT - 16;
			int to_y = (int16_t)OBJECT(object)->screen_y;

			to_y = to_y < 0x10 ? 0x10 : to_y > floor_back() ? floor_back() : to_y;
			OBJECT(object)->x += (uint32_t)((to_x - (int16_t)OBJECT(object)->screen_x) * 256);
			OBJECT(object)->y += (uint32_t)((to_y - (int16_t)OBJECT(object)->screen_y) * 256);
			enemy_set_floor(object);
			OBJECT(object)->height = (uint16_t)((OBJECT(object)->floor_height + 64) << 8);
			stand_still(object);
			OBJECT(object)->x_speed = right ? -0x100 : 0x100;
			OBJECT(object)->height_speed = -0x80;
			face(object, OBJECT(object)->x_speed);
			OBJECT(object)->flags |= 0x80u;
			g->timer = 0x40u;
			g->step = 11u;
		}
		break;
	case 11:
		fall(object, 0);
		if (--g->timer == 0u)
		{
			OBJECT(object)->x_speed = 0;
			g->step = 12u;
		}
		break;
	case 12:
		if (fall(object, 0x20))
		{
			replay(object, g, 1u);
			OBJECT(object)->flags |= 2u;
			g->timer = 0x80u;
			g->step = 14u;
		}
		break;
	case 14:        /* (it sits, looking round) */
		if ((g->timer & 31u) == 0u)
			replay(object, g, g->animation ^ 2u);
		if (--g->timer == 0u)
		{
			OBJECT(object)->flags &= (uint8_t)~2u;
			replay(object, g, 2u);
			g->timer = 0x10u;
			g->step = 13u;
		}
		break;
	case 50:        /* (a tree's bird, unseen, until the tree is on the screen) */
		{
			const uint32_t tree = bird_tree(object);
			const unsigned which = g_bird_launch[((object - OBJECT_ADDRESS(0)) / 0x50u) & 63u] % 3u;

			if (!tree)
			{
				remove_object(object);
				break;
			}
			if ((int16_t)OBJECT(tree)->screen_x >= 0x160)
				break;
			OBJECT(object)->flags |= 0x80u;
			OBJECT(object)->x_speed = k_tree_birds[which].x_speed;
			face(object, OBJECT(object)->x_speed);
			if (which == 2u)
			{
				replay(object, g, 4u);
				g->zoom = 0x10u;
			}
			g->timer = 0x40u;
			g->step = 51u;
		}
		break;
	case 51:        /* (flying to the tree) */
		{
			const unsigned which = g_bird_launch[((object - OBJECT_ADDRESS(0)) / 0x50u) & 63u] % 3u;

			OBJECT(object)->x += (uint32_t)(int32_t)k_tree_birds[which].x_speed;
			OBJECT(object)->y += (uint32_t)(int32_t)k_tree_birds[which].y_speed;
			OBJECT(object)->height = (uint16_t)(OBJECT(object)->height + (uint16_t)k_tree_birds[which].z_speed);
			if (which == 2u && g->zoom != 0u && (g->zoom = (uint8_t)(g->zoom + 3u)) >= 0x40u)
				g->zoom = 0u;           /* (its own size, after 16 frames) */
			if (g->timer == 8u)
				replay(object, g, 2u);
			if (--g->timer == 0u)
			{
				OBJECT(object)->x_speed = 0;
				OBJECT(object)->flags |= 2u;    /* (where a blow reaches it) */
				replay(object, g, which != 0u ? 3u : 1u);
				shake_tree(bird_tree(object));
				g->step = 52u;
			}
		}
		break;
	case 52:        /* (on the tree, looking about) */
		{
			const uint32_t tree = bird_tree(object);
			const unsigned which = g_bird_launch[((object - OBJECT_ADDRESS(0)) / 0x50u) & 63u] % 3u;

			if (((roll(object) + which) & 0x3Fu) == 0u)
			{
				replay(object, g, g->animation ^ 2u);
				OBJECT(object)->flags ^= 0x40u;
			}
			if (!tree || (int16_t)OBJECT(tree)->screen_x <= (int)k_tree_birds[which].mark)
				bird_off_tree(object, g);
		}
		break;
	case 13:        /* (its jump up) */
		OBJECT(object)->height = (uint16_t)(OBJECT(object)->height + 0x200u);
		if (--g->timer == 0u)
		{
			g->timer = 0x20u;
			g->step = 15u;
		}
		break;
	case 15:        /* (it hangs there) */
		if (--g->timer == 0u)
		{
			OBJECT(object)->x_speed = 0x100;
			face(object, 1);
			g->step = 16u;
		}
		break;
	case 16:        /* (... and off) */
		if (OBJECT(object)->x_speed < 0x200)
			OBJECT(object)->x_speed = (int16_t)(OBJECT(object)->x_speed + 8);
		OBJECT(object)->x += (uint32_t)(int32_t)OBJECT(object)->x_speed;
		OBJECT(object)->height = (uint16_t)(OBJECT(object)->height + 0x80u);
		if ((int16_t)OBJECT(object)->screen_x > MOD_SCREEN_RIGHT + 32 || OBJECT(object)->height_whole > 200u)
			remove_object(object);
		break;
	/* The rabbit that stands about (its objects/rabbit.c): there it stands in its scene; here (but where a stage's
	   list puts it) it runs in, 2 a frame for 32 frames, and stands where a blow reaches it. A blow beats it, as there: it cries out and runs off to the
	   left at 2 a frame. Left alone for 8 seconds it runs off too. */
	case 20:
		{
			const int to_x = right ? MOD_SCREEN_RIGHT + 16 : MOD_SCREEN_LEFT - 16;
			int to_y = (int16_t)OBJECT(object)->screen_y;

			to_y = to_y < 0x10 ? 0x10 : to_y > floor_back() ? floor_back() : to_y;
			OBJECT(object)->x += (uint32_t)((to_x - (int16_t)OBJECT(object)->screen_x) * 256);
			OBJECT(object)->y += (uint32_t)((to_y - (int16_t)OBJECT(object)->screen_y) * 256);
			enemy_set_floor(object);
			OBJECT(object)->height = (uint16_t)((uint16_t)OBJECT(object)->floor_height << 8);
			stand_still(object);
			OBJECT(object)->x_speed = right ? -0x200 : 0x200;
			face(object, OBJECT(object)->x_speed);
			OBJECT(object)->flags |= 0x80u;
			g->timer = 0x20u;
			g->step = 21u;
		}
		break;
	case 21:
		move_object(object);
		if (--g->timer == 0u)
		{
			stand_still(object);
			replay(object, g, 0u);
			OBJECT(object)->flags |= 2u;
			g->lying = 480u;
			g->step = 23u;
		}
		break;
	case 23:
		if (--g->lying == 0u)
		{
			OBJECT(object)->flags &= (uint8_t)~2u;
			replay(object, g, 1u);
			OBJECT(object)->x_speed = -0x200;
			face(object, -1);
			g->step = 22u;
		}
		break;
	case 22:
		move_object(object);
		if ((int16_t)OBJECT(object)->screen_x < MOD_SCREEN_LEFT - 32 || (int16_t)OBJECT(object)->screen_x > MOD_SCREEN_RIGHT + 32)
			remove_object(object);
		break;
	/* (... and the one a stage's list puts at its place, Krustyland's, as there: it stands there for good, until a
	   blow beats it or the screen leaves it behind) */
	case 24:
		enemy_set_floor(object);
		OBJECT(object)->height = (uint16_t)((uint16_t)OBJECT(object)->floor_height << 8);
		stand_still(object);
		replay(object, g, 0u);
		OBJECT(object)->flags |= 0x82u;
		g->step = 25u;
		break;
	case 25:
		if ((int16_t)OBJECT(object)->screen_x < MOD_SCREEN_LEFT - 32)
			remove_object(object);
		break;
	/* A thing to pick up and throw (that game's objects/obstacles.c, its throwables): there it stands in its scene;
	   here one comes down from above now and then, with a sound, and lies 20 seconds. Picked up, it is carried as
	   an animal is; thrown, it flies 4 a frame under a gravity of 40, striking the enemies it touches, lands with
	   its sound, bounces once (up at 5 a frame) and bursts. Put down, or the fat goon's sign dropped, it lies
	   again. */
	case 32:
		{
			int to_x = (int16_t)OBJECT(object)->screen_x, to_y = (int16_t)OBJECT(object)->screen_y;

			to_x = to_x < 0x70 ? 0x70 : to_x > 0x190 ? 0x190 : to_x;
			to_y = to_y < 0x10 ? 0x10 : to_y > floor_back() ? floor_back() : to_y;
			OBJECT(object)->x += (uint32_t)((to_x - (int16_t)OBJECT(object)->screen_x) * 256);
			OBJECT(object)->y += (uint32_t)((to_y - (int16_t)OBJECT(object)->screen_y) * 256);
			enemy_set_floor(object);
			OBJECT(object)->height = (uint16_t)((OBJECT(object)->floor_height + 200) << 8);
			stand_still(object);
			OBJECT(object)->height_speed = 0;
			OBJECT(object)->flags |= 0x80u;
			g->step = 31u;
		}
		break;
	case 31:        /* (coming down; then it lies) */
		if (fall(object, 0x40))
		{
			stand_still(object);
			effect(g->type >= 78u && g->type <= 84u ? 0x2000u : 0x6500u, 0u);
			replay(object, g, obstacle_look(g->type));
			if (g->type >= 78u && g->type <= 84u)  /* (Dreamland's letters: their landing first, as there) */
			{
				replay(object, g, 3u);
				g->timer = (uint8_t)(time_of(3u) ? time_of(3u) : 1u);
			}
			OBJECT(object)->flags |= 0x80u;
			g->lying = 1200u;
			g->step = 30u;
		}
		break;
	case 30:        /* (lying: for its time, blinking the last second) */
		if (g->timer != 0u && g->type >= 78u && g->type <= 84u && --g->timer == 0u)
			replay(object, g, obstacle_look(g->type));
		if (g->lying < 60u)
			OBJECT(object)->flags ^= 0x80u;
		if (--g->lying == 0u)
			remove_object(object);
		break;
	case 34:        /* (its bounce; then its burst) */
		if (fall(object, 0x40))
		{
			stand_still(object);
			effect(0x6500u, 0u);
			replay(object, g, 0u);
			g->lying = (uint16_t)time_of(0u);
			g->step = 35u;
		}
		break;
	case 35:
		if (g->lying == 0u || --g->lying == 0u)
			remove_object(object);
		break;
	case 40:        /* (the parked car's top: there while its car is, gone with the stage) */
		if (!mod_springfield() || (int16_t)OBJECT(object)->screen_x < MOD_SCREEN_LEFT - 0xA0)
			remove_object(object);
		break;
	case 6:         /* (carried over a player's head) */
		{
			static const uint8_t k_up[4] = { 41, 53, 58, 61 };      /* (that game's heights for Lisa, Bart, Marge, Homer) */
			const unsigned player = g->flying_at & 7u;
			const uint32_t turtle = SEAT_OBJECT(player);

			if (mod_weapon(player) != (obstacle(g->type) ? MOD_HELD_OBSTACLE : MOD_HELD_ANIMAL) || !in_play(player))
			{
				/* (the player holds it no more: down, and off; a thing lies again) */
				g->zoom = obstacle(g->type) ? 0u : 0x40u;
				OBJECT(object)->height_speed = 0;
				g->step = obstacle(g->type) ? 31u : 5u;
				break;
			}
			/* (where the player is on the screen: a player's x and y are not counted from where an object of the mod's
			   are, so its own x would put the thing 64 across from it) */
			/* (a turtle with its pictures of carrying (mod_turtle_carry_pictures) holds it on its hands: 61 up and 4
			   further the way it faces, and in its throw on the ground, its arms out in front, 34 up and 28 ahead,
			   where it leaves them; without them 52 up, as it walks as it always does) */
			const bool pictured = mod_player_character[player] < 4u && mod_turtle_carry_pictures();
			const bool throwing = pictured && OBJECT(turtle)->routine == 3u
				&& OBJECT(turtle)->height_whole == OBJECT(turtle)->floor_height;
			const int ahead = !pictured ? 0 : (OBJECT(turtle)->flags & 0x40u ? -1 : 1) * (throwing ? 28 : 4);
			const unsigned up = mod_player_character[player] >= 4u ? k_up[mod_player_character[player] & 3u]
				: !pictured ? 52u : throwing ? 34u : 61u;

			OBJECT(object)->x = (uint32_t)((spawn_x & ~0xFFu) + (uint32_t)(((int16_t)OBJECT(turtle)->screen_x + ahead - 0x1A0) * 256));
			OBJECT(object)->y = (uint32_t)((spawn_y & ~0xFFu) + (uint32_t)(((int16_t)OBJECT(turtle)->screen_y - 0x100) * 256));
			OBJECT(object)->height = (uint16_t)(OBJECT(turtle)->height + (uint16_t)(up << 8));
			OBJECT(object)->flags = (uint8_t)((OBJECT(turtle)->flags & 0x40u) | 0x81u);
		}
		break;
	case 7:         /* (thrown: it flies, striking the enemies it touches, until it lands) */
		thrown_hits(object, g);
		if (fall(object, obstacle(g->type) ? 0x40 : 0x20))
		{
			if (obstacle(g->type))
			{
				effect(0x6500u, 0u);
				OBJECT(object)->height_speed = 0x500;
				g->step = 34u;
			}
			else
				animal_hit(object, g);
		}
		else if ((int16_t)OBJECT(object)->screen_x < MOD_SCREEN_LEFT - 64 || (int16_t)OBJECT(object)->screen_x > MOD_SCREEN_RIGHT + 64)
		{
			g->zoom = 0u;
			remove_object(object);
		}
		break;
	case 4:         /* (knocked away: toward the viewer, rising, growing) */
		OBJECT(object)->y -= 0x300u;
		OBJECT(object)->height = (uint16_t)(OBJECT(object)->height + 0x80u);
		if (g->zoom > 0x20u)
			g->zoom--;
		/* (there until no floor is ahead of it: to the floor's front edge here, or for 20 frames) */
		if (g->zoom <= 0x2Cu || (int16_t)OBJECT(object)->screen_y <= 0x13)
		{
			OBJECT(object)->height_speed = -0x80;
			g->step = 5u;
		}
		break;
	default:        /* (... and down, to its own size; landed, it runs off) */
		if (g->zoom < 0x40u)
			g->zoom++;
		OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed - 0x10);
		if (!fall(object, 0) || g->zoom < 0x40u)
			break;
		g->zoom = 0u;
		replay(object, g, M_RUN);
		OBJECT(object)->x_speed = g->heading ? -0x200 : 0x200;
		face(object, OBJECT(object)->x_speed);
		g->step = 3u;
		break;
	}
}

/* the animal a player carries; 0 for none */
static uint32_t carried_by(unsigned player)
{
	for (uint32_t object = OBJECT_ADDRESS(4); object < OBJECT_ADDRESS(60); object += 0x50u)
	{
		const goon *g = goon_of(object);

		if (OBJECT(object)->flags != 0u && (OBJECT(object)->kind & 0x7Fu) == GOON_KIND && g->hat == 0u && animal(g->type)
			&& OBJECT(object)->routine == ANIMAL && g->step == 6u && (g->flying_at & 7u) == (player & 7u))
			return object;
	}
	return 0u;
}

int mod_animal_take(uint32_t turtle)
{
	for (uint32_t object = OBJECT_ADDRESS(4); object < OBJECT_ADDRESS(60); object += 0x50u)
	{
		goon *g = goon_of(object);

		if (OBJECT(object)->flags == 0u || (OBJECT(object)->kind & 0x7Fu) != GOON_KIND || g->hat != 0u || !animal(g->type)
			|| OBJECT(object)->routine != ANIMAL || g->step != (obstacle(g->type) ? 30u : 2u) || g->type == 40u || g->type == 41u
			|| abs(across(object, turtle)) > 24 || abs(in_depth(object, turtle)) > 8)
			continue;
		g_type = g->type;
		g_block = g->type;
		OBJECT(object)->flags = (uint8_t)((OBJECT(object)->flags & ~0xEu) | 0x80u);
		stand_still(object);
		replay(object, g, obstacle(g->type) ? obstacle_look(g->type) : DATA32(mod_goon_block_of(g_block)) - 2u);
		g->flying_at = (uint8_t)(OBJECT(turtle)->kind & 7u);
		g->step = 6u;
		return obstacle(g->type) ? 2 : 1;       /* (which of the two kinds of thing carried) */
	}
	return 0;
}

void mod_animal_let_go(unsigned player)
{
	const uint32_t object = carried_by(player);

	if (object)             /* (down where it is, and off) */
	{
		goon *g = goon_of(object);

		g->zoom = obstacle(g->type) ? 0u : 0x40u;
		OBJECT(object)->height_speed = 0;
		g->step = obstacle(g->type) ? 31u : 5u;
	}
}

void mod_animal_throw(unsigned player)
{
	const uint32_t object = carried_by(player), turtle = SEAT_OBJECT(player & 7u);
	goon *g;

	if (!object)
		return;
	g = goon_of(object);
	g_type = g->type;
	g_block = g->type;
	replay(object, g, obstacle(g->type) ? obstacle_look(g->type) + 1u : DATA32(mod_goon_block_of(g_block)) - 1u);
	OBJECT(object)->flags = (uint8_t)((OBJECT(turtle)->flags & 0x40u) | 0x81u);
	/* (4 a frame there; an animal at half that, but the dog) */
	OBJECT(object)->x_speed = (int16_t)((OBJECT(turtle)->flags & 0x40u) ? -(g->type >= 39u ? 0x400 : 0x200) : (g->type >= 39u ? 0x400 : 0x200));
	OBJECT(object)->y_speed = 0;
	OBJECT(object)->height_speed = 0;
	g->heading = (uint16_t)((OBJECT(turtle)->flags & 0x40u) ? 1u : 0u);
	effect(0x1900u, 0x19u);         /* (the throw's sound there, and the animal's yelp: the C5 has none, as there) */
	if (!obstacle(g->type) && g->type != 39u)
		effect(0x5F00u, 0u);
	g->step = 7u;
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "goon %u frame %llu: the animal is thrown by player %u\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame, player);
}

/* a thrown animal or thing against the enemies: each it touches takes a blow, as the engine lands one
   (check_attacks): an enemy of the other game's the thing's blow there (running_animal_thrown_box: 8 of its life,
   of the kind that sends flying, 13; timed_throwable_throw_box, a thing to throw: 8, of an ordinary one's kind, 11),
   a Foot soldier twice its thrower's bare-handed first */
static void thrown_hits(uint32_t object, const goon *g)
{
	const unsigned player = g->flying_at & 7u;
	const uint32_t turtle = SEAT_OBJECT(player);
	const unsigned attack = turtle_attack_firsts[mod_turtle_of(player) & 3u];
	const unsigned damage = 2u * turtle_attack_damages[attack];

	for (uint32_t enemy = OBJECT_ADDRESS(4); enemy < OBJECT_ADDRESS(40); enemy += 0x50u)
	{
		uint32_t box;
		unsigned health;
		int up;

		if ((OBJECT(enemy)->flags & 2u) == 0u || enemy == object
			|| ((OBJECT(enemy)->kind & 0x7Fu) == GOON_KIND && goon_of(enemy)->hat == 0u && animal(goon_of(enemy)->type)))
			continue;
		box = body_boxes_ADDRESS + (int16_t)ANIMATION_FRAME(OBJECT(enemy)->frame)->body_box;
		up = (int)OBJECT(object)->height_whole + 8 - (int)OBJECT(enemy)->height_whole;
		if (abs((int16_t)OBJECT(object)->screen_x - (int16_t)OBJECT(enemy)->screen_x) > 16 + BODY_BOX(box)->half_width
			|| abs((int16_t)OBJECT(object)->screen_y - (int16_t)OBJECT(enemy)->screen_y) > 16 + OBJECT(enemy)->depth
			|| up < 0 || up > BODY_BOX(box)->height + 8)
			continue;
		OBJECT(enemy)->attacker = (uint16_t)turtle;
		if ((OBJECT(enemy)->kind & 0x7Fu) == GOON_KIND && goon_of(enemy)->hat == 0u)
			goon_of(enemy)->thrown_blow = obstacle(g->type) ? 0x0811u : 0x0813u;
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
			queue_job((uint16_t)(0x400u | TABLE8(attack_hit_jobs, 3u - player)));  /* (its point) */
			mod_goon_japanese_points(enemy, player);
			health = 0u;
		}
		OBJECT(enemy)->health_bars = (uint8_t)(health >> 8);
		OBJECT(enemy)->health = (uint8_t)health;
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "goon %u frame %llu: the thrown animal hits object %u (its blow there %04x)\n",
				(unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u), (unsigned long long)tmnt_board.frame,
				(unsigned)((enemy - OBJECT_ADDRESS(0)) / 0x50u),
				(OBJECT(enemy)->kind & 0x7Fu) == GOON_KIND ? goon_of(enemy)->thrown_blow : 0u);
	}
}

/* ---- the first stage's boss, the wrestler ---- */

/* As there (its bosses/wrestler.c), with its tables (the block's): when the screen has come to the stage's end he
   comes down from above in his suit, under the lighting rig, which stays hanging there; poses; steps down and lands
   with a thud, shaking; gets up, shouts and taunts. Then he walks at his target (a player he keeps 64 frames at a
   time) at his speed, and in reach of it (64 across, 4 deep) does one of three by chance and by the players: a
   punch (after half a second when he was little hurt since), the guard when he is alone with one player or two are
   about him, out of the blows' reach and striking back on its marked frames, or a jump at his target, out of the
   blows' reach, landing with a blow all round him. Hit, he flinches, or every fifth hit or on a blow that sends
   flying he is knocked down, lies a second and gets up; his life is that game's (192), a blow takes what it takes
   there (an extra character's: mod_blow; a turtle's, an ordinary one's 4). Knocked down with his life at or under
   the players' mark (64, 32, 16, 0 for 1 to 4), he is beaten: his tune, the rig goes up, he blinks out, and the
   stage can end (mod_scroll_end). His blows take a turtle's bars as there a player's life: his table's damage, of
   a life of 40, in tenths. As he lands the backdrop shakes. His colours and the arena's are that game's palette
   effects (runtime/src/mod_stage.c, mod_boss_shade): the lights go down as he comes in and up again as he lands and
   as he is beaten, he sparkles posing, flashes red when hit, and as his life goes his colours flicker, pulse and
   flash red (wrestler_shade). */
enum { WR_BEATEN = 0, WR_GAUGE = 4, WR_ANIMATIONS = 8, WR_BOXES = 40, WR_JUMP = 72, WR_QUICK = 88, WR_GUARD = 92, WR_SPEEDS = 96 };
enum { WR_STAND, WR_WALK, WR_WIND_UP, WR_FLINCH, WR_KNOCKED, WR_GET_UP, WR_BEATEN_LOOK, WR_JUMP_START, WR_GUARDING, WR_JUMP_TOP,
	WR_TAUNT, WR_LANDED, WR_JUMP_DOWN, WR_LYING, WR_SUIT, WR_POSE };
enum { WS_DROP, WS_POSE, WS_STEP_DOWN, WS_LANDED, WS_GET_UP, WS_TAUNT, WS_WALK, WS_PUNCH_WAIT, WS_PUNCH, WS_PUNCH_AFTER,
	WS_GUARD, WS_JUMP_UP, WS_JUMP_DOWN, WS_JUMP_LANDED, WS_IDLE, WS_FLINCH, WS_KNOCKED, WS_LYING, WS_RISING, WS_BEATEN,
	WS_BLINK };
static bool g_wrestler_beaten;
static uint64_t g_spring_boss_gone;      /* the frame Springfield's boss was gone (0: not yet) */
static uint32_t g_wrestler_rig;
static unsigned g_spring_closing, g_spring_close_wait;  /* (Springfield's closing scene: its step and wait) */
static uint32_t g_spring_car[3];        /* (the closing scene's balloon, in its three parts) */
static unsigned g_wrestler_shade;       /* (the lowest of his colours' levels so far: 5 as he is) */
static uint32_t springfield_prop(unsigned which, int screen_x, int depth, unsigned height, unsigned gone);
static uint32_t springfield_prop_doing(unsigned which, int screen_x, int depth, unsigned height, unsigned gone, unsigned doing,
	unsigned other);

static uint32_t wrestler_table(unsigned offset)
{
	return DATA32(behaviour() + 188u) + offset;
}

static unsigned wrestler_animation(unsigned number)
{
	return DATA8(wrestler_table(WR_ANIMATIONS + 2u * number + 1u)) & 0x7Fu;
}

/* a blow of his, by his box's number (1 the punch, 2 the guard's, 3 the landing): its damage of a life of 40 as bars */
static uint16_t wrestler_damage(unsigned box)
{
	const unsigned bars = DATA8(wrestler_table(WR_BOXES + 8u * box)) / 4u;

	return (uint16_t)((bars ? bars : 1u) << 8 | 3u);
}

static unsigned wrestler_players(void)
{
	return players() > 0u ? (players() < 4u ? players() : 4u) : 1u;
}

static void wrestler_play(uint32_t object, goon *g, unsigned number)
{
	replay(object, g, wrestler_animation(number));
}

static void wrestler_target(uint32_t object, goon *g)
{
	if (g->target < NOBODY && in_play(g->target) && OBJECT(SEAT_OBJECT(g->target))->routine != 4u && g->aim != 0u)
	{
		g->aim--;
		return;
	}
	g->aim = 0x40u;
	g->target = (uint8_t)nearest_player(object);
}

static void wrestler_walk_on(uint32_t object, goon *g)
{
	OBJECT(object)->flags |= 2u;
	OBJECT(object)->flags &= (uint8_t)~0xCu;
	stand_still(object);
	wrestler_play(object, g, WR_WALK);
	wrestler_target(object, g);
	g->step = WS_WALK;
}

static bool wrestler_in_reach(uint32_t object, uint32_t other)
{
	return abs(across(object, other)) <= 0x40 && abs(in_depth(object, other)) <= 4;
}

/* his place across the stage's map (an object's screen place is its own less the spawns' scroll, plus 1A0) */
static int wrestler_map_x(uint32_t object)
{
	return (int16_t)OBJECT(object)->screen_x - 0x60 + ((int)(LAYER(LAYER_B)->x >> 8) - 32);
}

/* (his arena's edges there, 1344 to 1631 across the stage: he does not go out past them, whatever moves him) */
static void wrestler_keep_in(uint32_t object)
{
	const int next = wrestler_map_x(object) + (OBJECT(object)->x_speed >> 8);

	if ((next <= 0x53F && OBJECT(object)->x_speed < 0) || (next >= 0x65F && OBJECT(object)->x_speed > 0))
		OBJECT(object)->x_speed = 0;
}

static void wrestler_enter(uint32_t object, goon *g)
{
	OBJECT(object)->flags = (uint8_t)((OBJECT(object)->flags & 0x40u) | 0x81u);   /* (shown, out of the blows' reach) */
	OBJECT(object)->health_bars = 0x40u;
	OBJECT(object)->health = 0x10u;
	/* (there he hangs with his feet 142 rows down the screen, the rig 88 above him: here 32 above the floor) */
	OBJECT(object)->height = (uint16_t)(95u << 8);
	OBJECT(object)->height_speed = 0;
	stand_still(object);
	{
		const unsigned life = 0xC0u + 0x10u * (players_all() - players());     /* (16 more a player past four, to 0xFF) */

		g->life = (uint8_t)(life < 0xFFu ? life : 0xFFu);
	}
	g->kept = g->life;              /* (his life when he last decided) */
	g->swings = 0u;                 /* (the hits since he was last knocked down) */
	g->target = NOBODY;
	g_wrestler_beaten = false;
	g_wrestler_shade = 5u;
	mod_boss_reset();
	mod_boss_effect(MOD_BOSS_LIGHTS_DOWN_A);        /* (the arena's lights go down as he comes in) */
	mod_boss_effect(MOD_BOSS_LIGHTS_DOWN_B);
	wrestler_play(object, g, WR_SUIT);
	g_wrestler_rig = 0u;            /* (the rig is put in once his place on the screen is known: WS_DROP) */
	g->paces = 0u;
	mod_music(0xCF00u);             /* (his tune) */
	g->step = WS_DROP;
	OBJECT(object)->routine = WRESTLER;
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "goon %u frame %llu: the wrestler comes down\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame);
}

static void wrestler_decide(uint32_t object, goon *g)
{
	const uint32_t target = SEAT_OBJECT(g->target & 7u);
	const unsigned seat = wrestler_players() - 1u;
	unsigned about = 0;

	stand_still(object);
	face(object, across(object, target));
	/* (the Japanese set's backs off whatever life it lost since, and keeps no count of it: JAPANESE BOSSES) */
	if (roll(object) >= DATA8(wrestler_table(WR_QUICK + seat))
		&& (JAPANESE(BOSSES) || (unsigned)(g->kept - g->life) < 12u))
	{
		wrestler_play(object, g, WR_STAND);
		g->timer = 0x20u;
		g->step = WS_PUNCH_WAIT;
		return;
	}
	if (!JAPANESE(BOSSES))
		g->kept = g->life;
	for (unsigned player = 0; player < SEATS; player++)
		if (in_play(player) && OBJECT(SEAT_OBJECT(player))->routine != 4u && wrestler_in_reach(object, SEAT_OBJECT(player)))
			about++;
	if ((players() <= 1u || about >= 2u) && (JAPANESE(BOSSES) ? (roll(object) + tmnt_board.frame) & 0xFFu : roll(object))
		< DATA8(wrestler_table(WR_GUARD + seat)))
	{
		if (!JAPANESE(BOSSES))          /* (the Japanese set's guard is no shield) */
			OBJECT(object)->flags &= (uint8_t)~2u;
		strike(object, g, wrestler_animation(WR_GUARDING));
		OBJECT(object)->damage = wrestler_damage(2u);        /* (after the strike, which sets a goon's) */
		g->timer = 0x40u;
		g->step = WS_GUARD;
		return;
	}
	/* (the Japanese set's chance of its jump is by the players, the World set's by the rank) */
	if ((JAPANESE(BOSSES) ? mod_japanese_byte("wrestler_jump_chances_by_players", (players() > 4u ? 4u : players()) - 1u,
			DATA8(wrestler_table(WR_JUMP + (rank() >> 1)))) : DATA8(wrestler_table(WR_JUMP + (rank() >> 1))))
		<= (JAPANESE(BOSSES) ? (roll(object) * 2u) & 0xFFu : (roll(object) + tmnt_board.frame) & 0xFFu))
	{
		g->timer = 1u;
		g->step = WS_PUNCH_WAIT;
		return;
	}
	OBJECT(object)->flags &= (uint8_t)~2u;
	wrestler_play(object, g, WR_JUMP_START);
	OBJECT(object)->x_speed = (OBJECT(object)->flags & 0x40u) ? -0x180 : 0x180;
	OBJECT(object)->height_speed = 0x700;
	g->step = WS_JUMP_UP;
}

static void wrestler_knock_down(uint32_t object, goon *g)
{
	const uint32_t target = SEAT_OBJECT(g->target & 7u);

	effect(0x6900u, 0u);
	g->swings = 0u;
	OBJECT(object)->flags &= (uint8_t)~0xEu;
	wrestler_play(object, g, WR_KNOCKED);
	OBJECT(object)->height_speed = 0x400;
	OBJECT(object)->x_speed = g->target < NOBODY && across(object, target) < 0 ? 0x300 : -0x300;
	g->step = WS_KNOCKED;
}

static void wrestler_hit(uint32_t object, goon *g)
{
	const uint32_t attacker = 0x60000u | OBJECT(object)->attacker;
	const bool by_player = is_seat_object(attacker);
	const unsigned move = (OBJECT(object)->hit & 0x7Fu) % 12u;
	const unsigned blow = g->thrown_blow ? g->thrown_blow : by_player ? player_blow(seat_of(attacker), move) : 0u;
	const unsigned takes = blow_takes(by_player, blow ? blow >> 8 : 4u);
	const bool heavy = blow ? (blow & 0xFFu) == 0x13u : by_player && (move == 4u || move >= 8u);

	g->thrown_blow = 0u;
	OBJECT(object)->flags &= (uint8_t)~0xEu;
	OBJECT(object)->health_bars = 0x40u;    /* (the engine's count of his life is not what he goes by) */
	OBJECT(object)->health = 0x10u;
	OBJECT(object)->routine = WRESTLER;
	stand_still(object);
	OBJECT(object)->height_speed = 0;
	effect(0x6600u, 0xA8u);
	mod_boss_effect(MOD_BOSS_HIT);
	g->hitter = by_player ? (uint8_t)(seat_of(attacker) + 1u) : 0u;
	g->life = (uint8_t)(g->life > takes ? g->life - takes : 0u);
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "goon %u frame %llu: the wrestler is hit (takes %u, life %u)\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame, takes, g->life);
	if (g->life != 0u && !heavy && g->swings != 4u)
	{
		g->swings++;
		wrestler_play(object, g, WR_FLINCH);
		g->step = WS_FLINCH;
		return;
	}
	wrestler_knock_down(object, g);
}

/* His colours by his life, as there (boss_shade_by_vitality): his gauge's five pieces of his table's life a piece by
   the players, from the last five of his life at the start; the level the fifths left (1 to 4, 5 unhurt), only ever
   lower; 0 once beaten (his colours as they were). Each level's colours go round (runtime/src/mod_stage.c). */
static void wrestler_shade(goon *g)
{
	const unsigned piece = DATA8(wrestler_table(WR_GAUGE + wrestler_players() - 1u));
	const uint8_t over = (uint8_t)(g->life - (uint8_t)(0xC0u - 5u * piece));
	unsigned level = 1u, threshold = piece;

	if (g_wrestler_beaten || g->life == 0u)
		g_wrestler_shade = 0u;
	else if (piece != 0u)
	{
		while (threshold < over && level < 5u)
		{
			threshold += piece;
			level++;
		}
		if (level < g_wrestler_shade)
		{
			g_wrestler_shade = level;
			if (getenv("TMNT_GOONS_LOG"))
				fprintf(stderr, "frame %llu: the wrestler's colours go to level %u (life %u)\n", (unsigned long long)tmnt_board.frame,
					level, g->life);
		}
	}
	mod_boss_shade(g_wrestler_shade);
}

static void wrestler(uint32_t object, goon *g)
{
	const uint32_t rig = g_wrestler_rig;
	const bool rig_there = rig != 0u && (OBJECT(rig)->kind & 0x7Fu) == GOON_KIND && goon_of(rig)->hat == 11u;

	wrestler_shade(g);

	if (getenv("TMNT_GOONS_LOG") && (OBJECT(object)->flags & 8u) != 0u)     /* (once a blow: its first frame that lands) */
	{
		static uint64_t logged;

		if (tmnt_board.frame > logged + 1u)
			fprintf(stderr, "goon %u frame %llu: the wrestler's blow lands (step %u)\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
				(unsigned long long)tmnt_board.frame, g->step);
		logged = tmnt_board.frame;
	}
	switch (g->step)
	{
	case WS_DROP:           /* (down with the rig, a pixel a frame, until it hangs at the top of the screen) */
		if (g->paces++ < 2u)    /* (his place on the screen is known from his second frame: then the rig above him) */
		{
			if (g->paces == 2u)
				g_wrestler_rig = springfield_prop(19u, (int16_t)OBJECT(object)->screen_x, (int16_t)OBJECT(object)->screen_y - 2,
					OBJECT(object)->height_whole + 88u, 0u);
			break;
		}
		OBJECT(object)->height = (uint16_t)(OBJECT(object)->height - 0x100u);
		if (rig_there)
			OBJECT(rig)->height = (uint16_t)(OBJECT(rig)->height - 0x100u);
		if (OBJECT(object)->height_whole <= 32u)
		{
			g->timer = 0x20u;
			g->step = WS_POSE;
		}
		break;
	case WS_POSE:
		if (g->timer != 0u && --g->timer == 0u)
		{
			effect(0x6700u, 0u);
			mod_boss_effect(MOD_BOSS_POSE);
			wrestler_play(object, g, WR_POSE);
			g->lying = 0x40u;
		}
		if (g->timer == 0u && --g->lying == 0u)
		{
			wrestler_play(object, g, WR_KNOCKED);
			OBJECT(object)->y_speed = 0x100;
			g->step = WS_STEP_DOWN;
		}
		break;
	case WS_STEP_DOWN:
		if (fall(object, 0x40))
		{
			stand_still(object);
			effect(0x6400u, 0u);
			mod_stage_shake(16u);
			mod_boss_effect(MOD_BOSS_LIGHTS_UP_B);  /* (some of the arena's lights come up, and the rig's flicker) */
			mod_boss_effect(MOD_BOSS_RIG);
			wrestler_play(object, g, WR_LANDED);
			g->timer = 0x40u;
			g->step = WS_LANDED;
		}
		break;
	case WS_LANDED:
		if (--g->timer == 0u)
		{
			wrestler_play(object, g, WR_GET_UP);
			g->step = WS_GET_UP;
		}
		break;
	case WS_GET_UP:
		if (over(object, g))
		{
			effect(0x3F2Du, 0u);
			OBJECT(object)->flags |= 2u;
			wrestler_play(object, g, WR_TAUNT);
			g->timer = 0x40u;
			g->step = WS_TAUNT;
		}
		break;
	case WS_TAUNT:
		if (--g->timer == 0u)
			wrestler_walk_on(object, g);
		break;
	case WS_WALK:
		{
			const uint32_t target = SEAT_OBJECT(g->target & 7u);
			const int speed = 8 * DATA8(wrestler_table(WR_SPEEDS + (rank() >> 1)));    /* (in 32nds of a pixel there) */
			int dx, dy, ax, ay, length;

			wrestler_target(object, g);
			if (g->target >= NOBODY)
			{
				effect(0x6800u, 0u);
				stand_still(object);
				wrestler_play(object, g, WR_STAND);
				OBJECT(object)->flags &= (uint8_t)~2u;
				g->step = WS_IDLE;
				break;
			}
			dx = across(object, target);
			dy = in_depth(object, target);
			if (wrestler_in_reach(object, target) && ((dx < 0) == ((OBJECT(object)->flags & 0x40u) != 0u)))
			{
				wrestler_decide(object, g);
				break;
			}
			/* (at the side of his target, then at it) */
			dx += dx > 0 ? -0x30 : 0x30;
			ax = abs(dx);
			ay = abs(dy);
			length = ax > ay ? ax + ay / 2 : ay + ax / 2;
			if (length > 2)
			{
				OBJECT(object)->x_speed = (int16_t)(dx * speed / length);
				OBJECT(object)->y_speed = (int16_t)(dy * speed / length);
			}
			else
				stand_still(object);
			face(object, across(object, target));
			wrestler_keep_in(object);
			move_object_blocked(object);
		}
		break;
	case WS_PUNCH_WAIT:
		if (--g->timer == 0u)
		{
			if (!JAPANESE(BOSSES))  /* (the Japanese set's wind-up is not shielded) */
				OBJECT(object)->flags &= (uint8_t)~2u;
			strike(object, g, wrestler_animation(WR_WIND_UP));
			OBJECT(object)->damage = wrestler_damage(1u);        /* (after the strike, which sets a goon's) */
			g->step = WS_PUNCH;
		}
		break;
	case WS_PUNCH:
		if (over(object, g))
		{
			OBJECT(object)->flags &= (uint8_t)~0xCu;
			OBJECT(object)->flags |= 2u;
			wrestler_play(object, g, WR_STAND);
			g->timer = 0x10u;
			g->step = WS_PUNCH_AFTER;
		}
		break;
	case WS_PUNCH_AFTER:
	case WS_JUMP_LANDED:
		if (g->timer == 0x2Cu && g->step == WS_JUMP_LANDED)     /* (the landing's blow is over) */
		{
			OBJECT(object)->flags &= (uint8_t)~0xCu;
			wrestler_play(object, g, WR_JUMP_DOWN);
		}
		if (--g->timer == 0u)
			wrestler_walk_on(object, g);
		break;
	case WS_GUARD:
		if (--g->timer == 0u)
			wrestler_walk_on(object, g);
		break;
	case WS_JUMP_UP:
		wrestler_keep_in(object);
		fall(object, 0x40);
		if (OBJECT(object)->height_speed < 0x100)
		{
			wrestler_play(object, g, WR_JUMP_TOP);
			g->step = WS_JUMP_DOWN;
		}
		break;
	case WS_JUMP_DOWN:
		wrestler_keep_in(object);
		if (fall(object, 0x40))
		{
			stand_still(object);
			effect(0x6400u, 0u);
			mod_stage_shake(16u);
			strike(object, g, DATA32(mod_goon_block_of(g_block)) - 1u);     /* (the landing: a blow all round him) */
			OBJECT(object)->damage = wrestler_damage(3u);        /* (after the strike, which sets a goon's) */
			g->timer = 0x30u;
			g->step = WS_JUMP_LANDED;
		}
		break;
	case WS_IDLE:           /* (no player about: he waits; one there, he taunts) */
		if (nearest_player(object) < NOBODY)
		{
			OBJECT(object)->flags |= 2u;
			wrestler_play(object, g, WR_TAUNT);
			g->timer = 0x60u;
			g->step = WS_TAUNT;
		}
		break;
	case WS_FLINCH:
		if (over(object, g) && fall(object, 0x40))
		{
			wrestler_walk_on(object, g);
		}
		break;
	case WS_KNOCKED:
		wrestler_keep_in(object);
		if (!fall(object, 0x40))
			break;
		stand_still(object);
		if (g->life <= DATA8(wrestler_table(WR_BEATEN + wrestler_players() - 1u)))
		{
			mod_music(0x9800u);     /* (his defeat's tune) */
			wrestler_play(object, g, WR_BEATEN_LOOK);
			if (g->hitter && g->hitter <= 4u)       /* (his point to whoever beat him; a player 5 to 8's straight to its score) */
				queue_job((uint16_t)(0x400u | TABLE8(attack_hit_jobs, 3u - ((g->hitter - 1u) & 3u))));
			else if (g->hitter)
				add_point_to_score(SEAT_RECORD(g->hitter - 1u) + 6u);
			if (g->hitter)    /* (and the Japanese set's own for it: JAPANESE SCORES) */
				japanese_points(g->hitter - 1u, 6u);
			if (rig_there)
				OBJECT(rig)->height_speed = 0x100;
			g->timer = 0x40u;
			g->step = WS_BEATEN;
			if (getenv("TMNT_GOONS_LOG"))
				fprintf(stderr, "goon %u frame %llu: the wrestler is beaten\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
					(unsigned long long)tmnt_board.frame);
			break;
		}
		wrestler_play(object, g, WR_LYING);
		g->timer = 0x40u;
		g->step = WS_LYING;
		break;
	case WS_LYING:
		if (--g->timer == 0u)
		{
			wrestler_play(object, g, WR_GET_UP);
			g->step = WS_RISING;
		}
		break;
	case WS_RISING:
		if (over(object, g))
			wrestler_walk_on(object, g);
		break;
	case WS_BEATEN:
		if (rig_there)          /* (the rig goes up, faster and faster) */
		{
			OBJECT(rig)->height = (uint16_t)(OBJECT(rig)->height_whole >= 250u ? OBJECT(rig)->height
				: OBJECT(rig)->height + (uint16_t)OBJECT(rig)->height_speed);
			OBJECT(rig)->height_speed = (int16_t)(OBJECT(rig)->height_speed + 4);
		}
		if (--g->timer == 0u)
		{
			effect(0x6700u, 0u);
			mod_boss_effect(MOD_BOSS_LIGHTS_UP_A);  /* (the rest of the arena's lights come up again) */
			g->timer = 0x40u;
			g->step = WS_BLINK;
		}
		break;
	default:                /* (he blinks for 64 frames, and is gone, the rig too: the stage can end) */
		OBJECT(object)->flags ^= 0x80u;
		if (--g->timer == 0u)
		{
			if (rig_there)
			{
				goon_of(rig)->hat = 0u;
				remove_object(rig);
			}
			g_wrestler_rig = 0u;
			g_spring_boss_gone = tmnt_board.frame;
			mod_simpsons_stage_won();       /* (the stage is over: then its closing scene, and its end) */
			mod_music(0u);
			mod_boss_reset();
			remove_object(object);
		}
		break;
	}
}

/* ---- the goon ---- */

static void teacup_enter(uint32_t object, goon *g);
static void kb_enter(uint32_t object, goon *g);
static void gang_enter(uint32_t object, goon *g);
static void fb_enter(uint32_t object, goon *g);
static void fb_hit(uint32_t object, goon *g);
static void football_player(uint32_t object, goon *g);
static void fb_thing_run(uint32_t object, goon *t);
static unsigned mc_stick(unsigned seat);
static void moes_closing_start(void);
static void moes_closing(void);
static void moes_boss_frame(void);
static void butte_boss_frame(void);
static unsigned g_mc_on;               /* (Moe's Tavern's closing scene is on: mc_stick) */
static void cemetery_thing(uint32_t object, goon *t);
static void moes_thing_run(uint32_t object, goon *t);
static void butte_thing_run(uint32_t object, goon *t);
static void bear_enter(uint32_t object, goon *g);
static void bear_hit(uint32_t object, goon *g);
static void bear(uint32_t object, goon *g);
static void mc_enter(uint32_t object, goon *g);
static void mc_hit(uint32_t object, goon *g);
static void mc(uint32_t object, goon *g);
static uint32_t butte_thing(const uint8_t *record, int screen_x, int depth);
static uint32_t dreamland_thing(const uint8_t *record, int screen_x, int depth);
#define MC_TYPE 77u                     /* (Dreamland's Marge cloud) */
#define DT_TYPE 85u                     /* (Dreamland's things: their looks) */
#define DB_TYPE 86u                     /* (Dreamland's boss, and its pieces) */
static void db_enter(uint32_t object, goon *g);
static void db_hit(uint32_t object, goon *g);
static void db(uint32_t object, goon *g);
static void db_piece_run(uint32_t object, goon *t);
#define C6B_TYPE 97u                    /* (Channel 6's boss, and his doors) */
static void c6b_enter(uint32_t object, goon *g);
static void c6b_hit(uint32_t object, goon *g);
static void c6b(uint32_t object, goon *g);
static void c6b_door_run(uint32_t object, goon *t);
static void channel6_boss_frame(void);
enum { MC_HIDDEN, MC_RISEN, MC_COMING, MC_WAIT, MC_LOOK, MC_WIND_UP, MC_SWING, MC_IDLE, MC_NAG, MC_FLINCH, MC_SINK, MC_AWAY,
	MC_PUFF };
static uint32_t moes_thing(const uint8_t *record, int screen_x, int depth);
static uint32_t channel6_thing(const uint8_t *record, int screen_x, int depth);
static void channel6_thing_run(uint32_t object, goon *t);
static uint32_t forest_thing(const uint8_t *record, int screen_x, int depth);
static void forest_thing_run(uint32_t object, goon *t);
#define FT_TYPE 113u                    /* (the forest's things: their looks) */
static void channel6_robot(void);
static void gang_hit(uint32_t object, goon *g);
static void gang(uint32_t object, goon *g);
static void kb_hit(uint32_t object, goon *g);
static void kb(uint32_t object, goon *g);
static void run_kb_shot(uint32_t shot, goon *s);
static void krusty_balloon_put(void);
static void run_krusty_thing(uint32_t object, goon *t);
static void krusty_closing_start(void);
static void krusty_closing(void);
static void krusty_cliff(void);
static void butte_closing_start(void);
static void butte_closing(void);
static void butte_end(void);
static void dreamland_closing_start(void);
static void mod_bonus_frame(void);
static void dreamland_closing(void);
#define C7_TYPE 98u                     /* (Channel 6's closing scenes' looks) */
static void power_plant_frame(void);
static bool power_plant_over(void);
static bool power_plant_fighting(void);
#define SM_TYPE 100u                    /* (the power plant's first boss, Smithers, his bombs and his balloon) */
static void sm_enter(uint32_t object, goon *g);
static void sm_hit(uint32_t object, goon *g);
static void smithers(uint32_t object, goon *g);
static void sm_thing_run(uint32_t object, goon *t);
static void smithers_frame(void);
#define TB_TYPE 110u                    /* (the team-ups' speech balloons) */
static void tb_run(uint32_t object, goon *t);
#define BR_TYPE 101u                    /* (its second boss, Mr. Burns' robot: a type each of its five sets, and Mr. Burns') */
static void br_enter(uint32_t object, goon *g);
static void br_hit(uint32_t object, goon *g);
static void robot_burns(uint32_t object, goon *g);
static void br_thing_run(uint32_t object, goon *t);
static void robot_burns_frame(void);
static void br_start(void);
static unsigned br_stick(unsigned seat);
static void plant_end_start(void);
static bool plant_closing_start(void);
static void plant_end_frame(void);
static unsigned pe_stick(unsigned seat);
static void channel6_closing_start(void);
static void channel6_closing(void);
static void channel6_end(void);
static void krusty_cliff_start(void);

static void enter(uint32_t object, goon *g)
{
	unsigned life;

	let_go(g);
	memset(g, 0, sizeof(*g));
	g->type = (uint8_t)(OBJECT(object)->parameter < TYPES && mod_goon_block_of(OBJECT(object)->parameter) != 0u ? OBJECT(object)->parameter : 0u);
	if (g->type >= 32u && g->type <= 35u)   /* (a goon, or one with a hat, with a block of its own for its behaviour) */
	{
		g->block = g->type;
		g->type = g->type == 35u ? 1u : 0u;
	}
	if (OBJECT(object)->parameter == JAPANESE_STONE_TYPE && mod_goon_block_of(JAPANESE_STONE_TYPE) != 0u)
	{
		g->type = 72u;          /* (Butte's stack's thing: Butte's stone, a thing to throw, in its own pictures) */
		g->block = JAPANESE_STONE_TYPE;
	}
	g_type = g->type;
	g_block = g->block ? g->block : g->type;
	/* (with JAPANESE HAT THROWERS, a hat thrower is of the Japanese set's kind or the World set's by chance, half and
	   half, as it comes in: the two kinds mixed on the stages) */
	if (g->type == 1u && JAPANESE(HAT_THROWERS))
		g->japanese_hat = (uint8_t)(roll(object) & 1u);
	life = DATA8(behaviour() + 93u);        /* (its own type's) */
	g->target = NOBODY;
	g->move = NO_MOVE;
	g->animation = 0xFFu;
	OBJECT(object)->flags = (uint8_t)((OBJECT(object)->flags & 0x40u) | 0x83u);
	OBJECT(object)->contacts = 0u;
	OBJECT(object)->depth = 4u;
	OBJECT(object)->health_bars = 0u;
	OBJECT(object)->health = (uint8_t)(life / 2u ? life / 2u : 1u);    /* (a turtle's blow takes 2: its 8 are 2 blows, as there) */
	if (getenv("TMNT_GOONS_LIFE"))        /* (for tests: its life, to see more of its reactions) */
		OBJECT(object)->health = (uint8_t)atoi(getenv("TMNT_GOONS_LIFE"));
	if (helmeted(g->type))          /* (its life with its helmet is counted as there, in 'life'; the engine's count
	                                   is bars no blow uses up, so that it never counts it beaten, and scores it,
	                                   while it has its helmet) */
	{
		g->life = (uint8_t)(getenv("TMNT_GOONS_LIFE") ? 2 * atoi(getenv("TMNT_GOONS_LIFE"))
			: mod_springfield() ? (int)life : (int)(3u * life / 2u));      /* (half as much again on the turtle game's stages) */
		OBJECT(object)->health = 0x10u;
		OBJECT(object)->health_bars = 0x40u;
	}
	else if (g->type >= 21u && g->type <= 26u)
		OBJECT(object)->health = 1u;
	else if (!mod_springfield() && !getenv("TMNT_GOONS_LIFE"))
	{
		/* (on the turtle game's stages, as much as one of its own enemies: a plain goon is a Foot soldier, 3 bars and
		   6 of health, three of a turtle's ordinary blows; the others half as much again of their life there as
		   it, so many of a turtle's blows more) */
		const unsigned health = 3u * life / 4u;

		OBJECT(object)->health_bars = 3u;
		OBJECT(object)->health = (uint8_t)(health ? health : 1u);
	}
	{
		const unsigned n = ((object - OBJECT_ADDRESS(0)) / 0x50u) & 63u;

		if (g_put_way[n])       /* (put in by a stage's own list: its way in, and one life when the list says so) */
		{
			g->put = g_put_way[n];
			g->put_number = g_put_number[n];
			g->from_back = (g_put_flags[n] & 4u) != 0u;
			if ((g_put_flags[n] & 2u) != 0u)
				OBJECT(object)->health = 1u;
			g_put_way[n] = 0u;
		}
	}
	OBJECT(object)->damage = 0x201u;                                    /* (a Foot soldier's blow's) */
	if (g->type == 36u)             /* (the robot: less life with one player or three, as there; its blows and its
	                                   sparks are twice an ordinary one there, here a bar a time) */
	{
		if (mod_channel6() && g->put)   /* (on its own stage it brings its tune, as there: channel6_frame) */
			channel6_robot();
		OBJECT(object)->health = (players() & 1u) != 0u ? 0x18u : 0x20u;
		if (JAPANESE(ENEMIES))  /* (the Japanese set's less: its setup's, 20 with one player or three; halved here) */
			OBJECT(object)->health = (uint8_t)(((players() & 1u) != 0u ? 0x20u
				: mod_japanese_byte("robot_object_setup", 4u, 0x30u)) / 2u);
		if (!mod_springfield())         /* (half as much again on the turtle game's stages) */
			OBJECT(object)->health = (uint8_t)(3u * OBJECT(object)->health / 2u);
		OBJECT(object)->health_bars = 0u;
		OBJECT(object)->damage = 0x102u;
	}
	if (g->type == 29u)             /* (the man with a mallet's is three times an ordinary one there: here every blow
	                                   of its takes what a Foot soldier's takes every third time, two bars) */
		OBJECT(object)->damage = 0x203u;
	/* (on the turtle game's skateboard ride, area 6, whatever it is, as much as that ride's own Foot soldiers on their
	   rocket skateboards, objects/states.c's enemy_skateboard_soldier_start: 3 bars and 6 of health, three of a
	   turtle's ordinary blows; a man in a suit's helmet two of them, 4 each, and then the one that beats him) */
	if (area == 6u && !mod_springfield() && !getenv("TMNT_GOONS_LIFE") && !animal(g->type))
	{
		if (helmeted(g->type))
			g->life = 8u;
		else
		{
			OBJECT(object)->health_bars = 3u;
			OBJECT(object)->health = 6u;
		}
	}
	OBJECT(object)->attack = 0u;
	OBJECT(object)->hit = 0u;
	OBJECT(object)->hit_sound = 0u;
	OBJECT(object)->throw = 0u;
	OBJECT(object)->shadow = common_shadow_ADDRESS;
	OBJECT(object)->colour = 0xFFu;
	enemy_set_floor(object);        /* (as a Foot soldier's: it comes down to it if it comes in above it) */
	OBJECT(object)->height_speed = 0;
	stand_still(object);
	if (g->type == 49u || g->type == 62u)   /* (the parked car's top, a cemetery barrel's body: a solid thing of the
	                                           turtle game's, to stand on) */
	{
		OBJECT(object)->flags = 0x01u;
		OBJECT(object)->depth = 12u;
		OBJECT(object)->health_bars = 0x40u;
		stand_still(object);
		play(object, g, 0u);
		OBJECT(object)->routine = ANIMAL;
		g->step = 40u;
		return;
	}
	if (animal(g->type))
	{
		animal_enter(object, g);
		return;
	}
	if (g->type == 50u)
	{
		wrestler_enter(object, g);
		return;
	}
	if (g->type == 52u)             /* (Krustyland's boss: the Krusty balloon's section) */
	{
		kb_enter(object, g);
		return;
	}
	if (g->type == 59u || g->type == 60u)   /* (the cemetery's boss, the two gangsters) */
	{
		gang_enter(object, g);
		return;
	}
	if (g->type == 68u)             /* (Moe's Tavern's boss, the football player) */
	{
		fb_enter(object, g);
		return;
	}
	if (g->type == 75u)             /* (Springfield Butte's boss, the bear) */
	{
		bear_enter(object, g);
		return;
	}
	if (g->type == MC_TYPE)         /* (Dreamland's Marge cloud: its section) */
	{
		mc_enter(object, g);
		return;
	}
	if (g->type == DB_TYPE)         /* (Dreamland's boss: its section) */
	{
		db_enter(object, g);
		return;
	}
	if (g->type == C6B_TYPE)        /* (Channel 6's boss: his section) */
	{
		c6b_enter(object, g);
		return;
	}
	if (g->type == SM_TYPE)         /* (the power plant's first boss: his section) */
	{
		sm_enter(object, g);
		return;
	}
	if (g->type == BR_TYPE)         /* (... and its second: its section) */
	{
		br_enter(object, g);
		return;
	}
	if (g->type == 51u)             /* (Krustyland's teacup goon: on its ride: system's teacup section) */
	{
		teacup_enter(object, g);
		return;
	}
	if (flyer(g->type))
	{
		fly_enter(object, g);
		return;
	}
	if (g->type == 30u || g->type == 31u)   /* (the ghost on a rope and the swarm: code of their own) */
	{
		OBJECT(object)->flags &= (uint8_t)~0x82u;       /* (not shown until it is put where it starts) */
		if (g->type == 30u)
			OBJECT(object)->health = 0x7Fu;         /* (any blow brings it down: its life is not counted) */
		replay(object, g, g->type == 30u ? H_HANGING : B_RISING);
		g->step = 0u;
		OBJECT(object)->routine = g->type == 30u ? GHOST : SWARM;
		return;
	}
	/* (the ninjas' ways in, one of that game's seven by chance: ninja_in; the first, appearing in a puff of smoke with
	   its sound, is all here. One a stage's list put in, Channel 6's, the way its record says (mod/tools/build_stage.py,
	   NINJA_WAYS: its 'put' 2 more than the way); with none, 1, it fights at once from where it is, as there) */
	if (g->type >= 13u && g->type <= 15u && g->put != 1u)
	{
		OBJECT(object)->flags &= (uint8_t)~2u;
		g->paces = (uint8_t)((roll(object) * W_WAYS) >> 8);
		g->variant = (uint8_t)roll(object);     /* (and, of a way's places across, one by chance too) */
		if (g->put > 1u)
			g->paces = (uint8_t)(g->put - 2u);
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "goon %u frame %llu takes way in %u\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
				(unsigned long long)tmnt_board.frame, g->paces);
		if (getenv("TMNT_GOONS_WAY"))           /* (for tests: every ninja the way in named) */
			g->paces = (uint8_t)(atoi(getenv("TMNT_GOONS_WAY")) % W_WAYS);
		if (g->paces == W_SMOKE)
		{
			replay(object, g, N_APPEAR);
			effect(0x6C00u, 0u);
			g->step = 1u;
			OBJECT(object)->routine = RISING;
		}
		else
		{
			OBJECT(object)->flags &= (uint8_t)~0x80u;       /* (not shown until it is put where its way in starts) */
			replay(object, g, g->paces == W_DASH ? N_RUN : g->paces == W_SPLIT || g->paces == W_RUN || g->paces == W_HOP ? N_RUN_IN
				: g->paces == W_RISE ? N_CLIMB : N_AIR);
			g->step = 0u;
			OBJECT(object)->routine = NINJA_IN;
		}
		return;
	}
	if (helmeted(g->type))          /* (the men in suits' ways in, as there: one of the program's sixteen, of which
	                                   the first four and the last four are the one with tongs', its jump in from the
	                                   front and its leap in fast across; the next four the one with a rod's, which
	                                   walks in from the right; the next four the bare-handed one's, which jumps
	                                   straight up. Each has a wait of its own before it shows) */
	{
		static unsigned came[3];
		const unsigned which = (g->type - 21u) / 2u, turn = came[which]++;
		const uint32_t ways = DATA32(behaviour() + 188u);
		unsigned step;

		g->variant = (uint8_t)(which == 0u ? ((turn & 1u) ? 12u : 0u) + ((turn >> 1) & 3u) : 4u * which + (turn & 3u));
		if (g->put_number & 0x80u)      /* (Dreamland's list names the way: its record's param, mod/tools/build_stage.py) */
			g->variant = g->put_number & 0x0Fu;
		step = DATA8(ways + WAYS_IN_STEPS + 2u * g->variant);
		g->paces = step == 4u ? J_WALK : step == 7u ? J_STRAIGHT : step == 0x0Au ? J_LEAP : J_JUMP;
		OBJECT(object)->flags &= (uint8_t)~0x82u;
		replay(object, g, A_STAND);
		g->timer = DATA8(ways + 4u * g->variant) ? DATA8(ways + 4u * g->variant) : 1u;
		g->step = 0u;
		OBJECT(object)->routine = JUMP_IN;
		return;
	}
	if (zombie(g->type))            /* (the zombie comes up out of the ground, and cannot be hit until it is out) */
	{
		OBJECT(object)->flags &= (uint8_t)~2u;
		replay(object, g, A_ZOMBIE_RISE);
		effect(0x7B00u, 0u);            /* (its sound of coming up) */
		g->step = 1u;
		OBJECT(object)->routine = RISING;
		return;
	}
	if (g->type == 16u)             /* (... the one that takes hold a hand first, for a wait of its own, then climbs out) */
	{
		OBJECT(object)->flags &= (uint8_t)~2u;
		replay(object, g, G_HAND);
		g->timer = DATA8(behaviour() + 188u + 2u) ? DATA8(behaviour() + 188u + 2u) : 1u;
		g->step = 0u;
		OBJECT(object)->routine = RISING;
		return;
	}
	if (g->type == 17u)             /* (the donut's zoom there is 30: a third bigger than its sprites) */
		g->zoom = 0x30u;
	/* (the ways in of the goons, the fat goons, the gorilla, the donut and the goon with a hose, one of its kind's
	   four by chance: goon_in) */
	if (g->type <= 3u || (g->type >= 5u && g->type <= 8u) || g->type == 11u || g->type == 17u || g->type == 27u || g->type == 28u)
	{
		static const uint8_t k_goons[4][8] = {
			{ E_PLAIN, E_BALLOON, E_RUN, E_BOMB, E_FOOT, E_SLANT, E_WALK, E_STEEP },
			{ E_PLAIN, E_LEAP, E_PLAIN, E_LEAP, E_POSE, E_FOOT, E_LEAP, E_PLAIN },
			{ E_PLAIN, E_RUN, E_FLOAT, E_FLOAT, E_PLAIN, E_RUN, E_FLOAT, E_RUN },
			{ E_PLAIN, E_CHARGE, E_PLAIN, E_CHARGE, E_PLAIN, E_CHARGE, E_PLAIN, E_CHARGE } };
		static const uint8_t k_fat[8] = { E_PLAIN, E_RUN, E_FAT_BALLOON, E_FAT_BALLOON, E_CARRY, E_CARRY, E_RUN, E_STEEP },
			k_gorilla[8] = { E_PLAIN, E_WALK, E_PLAIN, E_WALK, E_PLAIN, E_WALK, E_PLAIN, E_WALK },
			k_donut[8] = { E_PLAIN, E_DROP, E_PLAIN, E_DROP, E_PLAIN, E_DROP, E_PLAIN, E_DROP },
			k_hose[8] = { E_PLAIN, E_SLANT, E_PLAIN, E_SLANT, E_PLAIN, E_SLANT, E_PLAIN, E_SLANT },
			k_clown[8] = { E_PLAIN, E_POSE, E_PLAIN, E_POSE, E_PLAIN, E_POSE, E_PLAIN, E_POSE };
		const uint8_t *k_ways = g->type <= 3u ? k_goons[g->type] : g->type <= 8u ? k_fat : g->type == 11u ? k_gorilla
			: g->type == 17u ? k_donut : g->type == 27u ? k_clown : k_hose;

		g->paces = k_ways[roll(object) >> 5];
		if (getenv("TMNT_GOONS_WAY"))           /* (for tests: every one the way in named, of its eight) */
			g->paces = k_ways[(unsigned)atoi(getenv("TMNT_GOONS_WAY")) & 7u];
		if (g->put)                             /* (its stage's list says which) */
			g->paces = (uint8_t)(g->put - 1u);
		if (g->paces == E_BOMB && mod_goon_block_of(4u) == 0u)
			g->paces = E_RUN;
		g->variant = (uint8_t)roll(object);
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "goon %u frame %llu takes way in %u\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
				(unsigned long long)tmnt_board.frame, g->paces);
		if (g->paces != E_PLAIN)
		{
			OBJECT(object)->flags &= (uint8_t)~0x82u;       /* (not shown until it is put where its way in starts) */
			replay(object, g, g->paces == E_BALLOON ? A_HANGING : g->paces == E_BOMB ? A_BOMB_RUN : g->paces == E_LEAP ? A_POSE
				: g->paces == E_FLOAT ? A_FLOAT : g->paces == E_CHARGE ? DATA32(mod_goon_block_of(g_block)) - 1u
				: g->paces == E_FAT_BALLOON ? A_FAT_HANGING : g->paces == E_WALK ? A_WALK : g->paces == E_DROP || g->paces == E_FALL ? A_UP
				: g->paces == E_SLANT ? (g->type == 28u ? A_WALK_FRONT : A_WALK) : g->paces == E_CARRY ? A_FAT_CARRY
				: g->paces == E_STEEP ? A_WALK_FRONT : g->paces == E_FOOT ? A_WALK_UP : g->paces == E_POSE ? (g->type == 27u ? K_PAUSE : A_POSE) : A_RUN);
			g->step = 0u;
			OBJECT(object)->routine = GOON_IN;
			return;
		}
	}
	play(object, g, A_STAND);
	OBJECT(object)->routine = THINK;
}

/* The ninja's ways in, as there (its places and speeds are that program's, read from it running, as the men in
   suits'; its 'paces' is the way):
   - as two: it runs in toward the screen's middle (2 a frame for 32 frames), jumps up where it is (4 a frame),
     turning over, and as it lands another ninja leaves it: the one goes right and the other left, a pixel a frame
     for 64 frames, both flickering, with a sound; then both fight. (There it runs along a ledge at the back of
     its stage and jumps down from it.)
   - running in: from just past the screen's side, 2 a frame for 48 frames, within the blows' reach all the way;
   - dashing in: the same with its dash's animation, for as long as that takes three times through (36 frames);
   - rising in front: at the screen's foot, in front of everything, it rises a pixel a frame for 128 frames, then
     hops in, 2 a frame back for 10 frames, and comes down under a gravity of 20;
   - leaping in: from further in front, up at 6 a frame and 2 a frame back for 14 frames, under the same gravity,
     to land crouching;
   - falling in: from 192 above the floor, within the blows' reach as it falls.
   Where across the last three start is one of that game's places for them, as far from the screen's middle.
   One that a stage's list puts in (Channel 6's: 'listed') runs or dashes in from where its record has it, at its
   record's height (on its boss's platform, or along its crates' edge, from which it then drops), and has a way of
   that list's alone:
   - the run and jump up (ninja_run_and_jump_in): along the screen's foot, in front of its boss's platform, 2 a
     frame for 32 frames; then up at 4 a frame, turning over, under a gravity of 20, and once 40 up toward the back,
     4 a frame, until it is over a floor lower than it is, onto which it comes down crouching. */
static void ninja_in(uint32_t object, goon *g)
{
	static const int16_t k_rise_x[4] = { -32, 32, 64, 0 }, k_leap_x[3] = { -64, 0, 64 }, k_fall_x[3] = { -96, 0, 96 };
	const int level = floor_back() < 0x34 ? floor_back() : 0x34;   /* (as far back as a man in a suit starts) */
	const bool listed = g->put > 1u;        /* (its stage's list's way: where its record put it, at its height) */

	if (g->step == 0u && g->paces != W_SPLIT)       /* (put where its way in starts: its place on the screen is known now) */
	{
		const bool right = (int16_t)OBJECT(object)->screen_x >= 0x100;
		const uint16_t put_height = OBJECT(object)->height;
		int to_x = (int16_t)OBJECT(object)->screen_x, to_y = (int16_t)OBJECT(object)->screen_y, up = 0;

		if (!listed)
			to_y = to_y < 0x10 ? 0x10 : to_y > floor_back() ? floor_back() : to_y;
		switch (g->paces)
		{
		case W_RUN:
		case W_DASH:
			if (!listed)
				to_x = right ? MOD_SCREEN_RIGHT + 10 : MOD_SCREEN_LEFT - 10;
			break;
		case W_HOP:
		case W_STEP:
			break;
		case W_RISE:            /* (a list's, Channel 6's waves': where its record has it, at its garden wall's foot) */
			if (!listed)
			{
				to_x = 0x100 + k_rise_x[g->variant & 3u];
				to_y = level - 20 > 0 ? level - 20 : 0;
			}
			break;
		case W_LEAP:
			if (!listed)
				to_x = 0x100 + k_leap_x[g->variant % 3u];
			to_y = (listed ? to_y : level) - 28 > 0 ? (listed ? to_y : level) - 28 : 0;
			break;
		default:
			if (!listed)
				to_x = 0x100 + k_fall_x[g->variant % 3u];
			up = 192;
			break;
		}
		OBJECT(object)->x += (uint32_t)((to_x - (int16_t)OBJECT(object)->screen_x) * 256);
		OBJECT(object)->y += (uint32_t)((to_y - (int16_t)OBJECT(object)->screen_y) * 256);
		enemy_set_floor(object);
		if (listed && mod_raised_floors())      /* (its floor the stage's where it is: the boss's platform) */
		{
			const int cell = mod_simpsons_floor_under(object);

			if (cell >= 0 && cell != 0xFF)
				OBJECT(object)->floor_height = (uint8_t)(8 * cell);
		}
		OBJECT(object)->height = listed && (g->paces == W_RUN || g->paces == W_DASH || g->paces == W_HOP || g->paces == W_STEP) ? put_height
			: (uint16_t)((OBJECT(object)->floor_height + up) << 8);
		stand_still(object);
		OBJECT(object)->height_speed = 0;
		OBJECT(object)->flags |= 0x80u;
		switch (g->paces)
		{
		case W_RUN:
		case W_DASH:
			OBJECT(object)->x_speed = right ? -0x200 : 0x200;
			face(object, OBJECT(object)->x_speed);
			OBJECT(object)->flags |= 2u;
			g->timer = g->paces == W_RUN ? 0x30u : 36u;
			g->step = 10u;
			break;
		case W_HOP:     /* (along the screen's foot, out of the blows' reach, for 32 frames) */
			OBJECT(object)->x_speed = right ? -0x200 : 0x200;
			face(object, OBJECT(object)->x_speed);
			g->timer = 0x20u;
			g->step = 30u;
			break;
		case W_STEP:    /* (out of its boss's door: unseen 8 frames) */
			OBJECT(object)->flags &= (uint8_t)~0x80u;
			g->timer = 8u;
			g->step = 40u;
			break;
		case W_RISE:
			g->front = 1u;
			g->timer = 0x80u;
			g->step = 20u;
			break;
		case W_LEAP:
			OBJECT(object)->height_speed = 0x600;
			OBJECT(object)->y_speed = 0x200;
			g->front = 1u;
			g->timer = 14u;
			g->step = 21u;
			break;
		default:
			if (nearest_player(object) < NOBODY)
				face(object, across(object, SEAT_OBJECT(nearest_player(object))));
			OBJECT(object)->flags |= 2u;
			g->timer = 0u;
			g->step = 21u;
			break;
		}
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "goon %u frame %llu starts its way in %u at %d,%d on the screen, %d up\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
				(unsigned long long)tmnt_board.frame, g->paces, to_x, to_y, up);
		return;
	}
	switch (g->step)
	{
	case 10:        /* (running or dashing in) */
		move_object(object);
		if (--g->timer == 0u)
		{
			stand_still(object);
			OBJECT(object)->routine = THINK;
		}
		break;
	case 20:        /* (rising in front) */
		OBJECT(object)->height = (uint16_t)(OBJECT(object)->height + 0x100u);
		if (--g->timer == 0u)
		{
			OBJECT(object)->y_speed = (int16_t)(listed ? 0 : 0x200);
			OBJECT(object)->height_speed = 0x100;
			replay(object, g, N_AIR);
			g->front = 0u;
			g->timer = listed ? 32u : 10u;
			g->step = 21u;
		}
		break;
	case 21:        /* (in the air, going back for its frames; then down) */
		if (listed && g->paces == W_RISE && g->timer != 0u)     /* (a list's, as there, ninja_drop_forward: toward the
		                                                           front, 2 a frame, until over a floor: its floor) */
		{
			const int cell = mod_simpsons_floor_under(object);

			if (cell >= 0 && cell != 0xFF)
			{
				OBJECT(object)->floor_height = (uint8_t)(8 * cell);
				g->timer = 1u;
			}
			else
				OBJECT(object)->y = (uint32_t)(OBJECT(object)->y - 0x200u);
		}
		if (g->timer != 0u && --g->timer == 0u)
		{
			OBJECT(object)->y_speed = 0;
			g->front = 0u;
		}
		if (fall(object, 0x20))
		{
			stand_still(object);
			g->front = 0u;
			if (g->paces == W_LEAP)
				replay(object, g, N_CROUCHED);
			OBJECT(object)->flags |= 2u;
			OBJECT(object)->routine = THINK;
		}
		break;
	case 30:        /* (the run and jump up: its run along the screen's foot; then up, 4 a frame, turning over) */
		move_object(object);
		if (--g->timer == 0u)
		{
			stand_still(object);
			OBJECT(object)->height_speed = 0x400;
			replay(object, g, N_SOMERSAULT);
			g->step = 31u;
		}
		break;
	case 31:        /* (up under a gravity of 20, and once 40 up toward the back, 4 a frame, until it is over a floor
	                   lower than it is: its floor; over none, it comes down where it is, 32 up) */
		{
			int cell;

			OBJECT(object)->y_speed = OBJECT(object)->height_whole >= 0x28u ? 0x400 : 0;
			move_object(object);
			OBJECT(object)->height = (uint16_t)(OBJECT(object)->height + OBJECT(object)->height_speed);
			OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed - 0x20);
			cell = mod_simpsons_floor_under(object);
			if (cell >= 0 && cell != 0xFF && 8 * cell < (int)OBJECT(object)->height_whole)
			{
				OBJECT(object)->floor_height = (uint8_t)(8 * cell);
				OBJECT(object)->y_speed = 0;
				g->step = 32u;
			}
			else if (OBJECT(object)->height_speed < 0 && OBJECT(object)->height_whole <= 0x20u)
			{
				OBJECT(object)->floor_height = 0x20u;
				OBJECT(object)->y_speed = 0;
				g->step = 32u;
			}
		}
		break;
	case 32:        /* (down onto it, to land crouching) */
		OBJECT(object)->height = (uint16_t)(OBJECT(object)->height + OBJECT(object)->height_speed);
		OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed - 0x20);
		if (OBJECT(object)->height_speed < 0 && !in_air(object))
		{
			OBJECT(object)->height = (uint16_t)((uint16_t)OBJECT(object)->floor_height << 8);
			OBJECT(object)->height_speed = 0;
			stand_still(object);
			replay(object, g, N_CROUCHED);
			OBJECT(object)->flags |= 2u;
			OBJECT(object)->routine = THINK;
		}
		break;
	case 40:        /* (out of its boss's door, as there, ninja_step_out: after its wait it walks toward the front, a
	                   pixel a frame, until it is over a floor: its floor, and it fights) */
		if (--g->timer != 0u)
			break;
		OBJECT(object)->flags |= 0x80u;
		OBJECT(object)->y_speed = -0x100;
		replay(object, g, A_WALK);
		g->step = 41u;
		break;
	case 41:
		{
			const int cell = mod_simpsons_floor_under(object);

			if (cell >= 0 && cell != 0xFF)
			{
				OBJECT(object)->floor_height = (uint8_t)(8 * cell);
				OBJECT(object)->height = (uint16_t)((uint16_t)OBJECT(object)->floor_height << 8);
				stand_still(object);
				OBJECT(object)->flags |= 2u;
				OBJECT(object)->routine = THINK;
			}
			else
				move_object(object);
		}
		break;
	case 0:         /* (as two: its place on the screen is known now) */
		OBJECT(object)->flags |= 0x80u;
		OBJECT(object)->x_speed = (int16_t)OBJECT(object)->screen_x >= 0x100 ? -0x200 : 0x200;
		face(object, OBJECT(object)->x_speed);
		g->timer = 0x20u;
		g->step = 1u;
		break;
	case 1:
		move_object(object);
		if (--g->timer != 0u)
			break;
		stand_still(object);
		OBJECT(object)->height_speed = 0x400;
		replay(object, g, N_SOMERSAULT);
		g->step = 2u;
		break;
	case 2:
		if (!fall(object, 0x40))
			break;
		{
			uint32_t copy = 0;

			if (free_for_thing(object, &copy))      /* (the other one: all the first is, going the other way) */
			{
				goon *c = goon_of(copy);

				memcpy(OBJECT(copy), OBJECT(object), 0x50u);
				memset(c, 0, sizeof(*c));
				c->type = g->type;
				c->block = g->block;
				c->target = NOBODY;
				c->move = NO_MOVE;
				c->animation = 0xFFu;
				c->seen = tmnt_board.frame + 1u;
				c->timer = 0x40u;
				c->step = 3u;
				OBJECT(copy)->x_speed = -0x100;
				OBJECT(copy)->routine = NINJA_IN;
				replay(copy, c, N_COPY);
				effect(0x2800u, 0u);
				OBJECT(object)->x_speed = 0x100;
				g->timer = 0x40u;
				g->step = 3u;
				if (getenv("TMNT_GOONS_LOG"))
					fprintf(stderr, "goon %u frame %llu comes in as two (the other is object %u)\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
						(unsigned long long)tmnt_board.frame, (unsigned)((copy - OBJECT_ADDRESS(0)) / 0x50u));
				break;
			}
		}
		OBJECT(object)->flags |= 2u;    /* (no object for another: it fights at once) */
		OBJECT(object)->routine = THINK;
		break;
	default:        /* (parting, flickering) */
		move_object(object);
		OBJECT(object)->flags ^= 0x80u;
		if (--g->timer == 0u)
		{
			stand_still(object);
			OBJECT(object)->flags |= 0x82u;
			OBJECT(object)->routine = THINK;
		}
		break;
	}
}

/* ---- the goons' ways in ---- */

/* The balloon a goon comes down under: a thing of its own (the goon's set's animation 36), 60 above its goon and
   with it; let go (its goon lets go of it, or is hit), it rises, at 1 a frame and 4/256 faster each frame, until it
   is out of sight. */
static void send_balloon(uint32_t object)
{
	uint32_t balloon = 0;
	goon *b;

	if (!free_for_thing(object, &balloon))
		return;
	memcpy(OBJECT(balloon), OBJECT(object), 0x50u);
	b = goon_of(balloon);
	memset(b, 0, sizeof(*b));
	b->hat = 7u;
	b->type = 0u;                   /* (the goon's set has it, whoever it carries) */
	b->block = 0u;
	b->target = NOBODY;
	b->animation = 0xFFu;
	b->seen = tmnt_board.frame + 1u;
	b->its_hat = object;            /* (the goon it carries) */
	OBJECT(balloon)->height = (uint16_t)(OBJECT(object)->height + 0x3C00u);
	OBJECT(balloon)->flags = 0x80u;
	OBJECT(balloon)->attack = 0u;
	OBJECT(balloon)->health = 0u;
	OBJECT(balloon)->health_bars = 0u;
	OBJECT(balloon)->colour = 0xFFu;
	OBJECT(balloon)->routine = 0u;
	OBJECT(balloon)->state = 0u;
	stand_still(balloon);
	OBJECT(balloon)->height_speed = 0;
	{
		const unsigned own = g_block;

		g_block = 0u;
		set_animation(0u, balloon, animation_address(A_BALLOON));
		g_block = own;
	}
}

static void run_balloon(uint32_t balloon, goon *b)
{
	const uint32_t carried = b->its_hat;

	if (OBJECT(balloon)->routine == 0u)
	{
		const goon *c = goon_of(carried);

		if ((OBJECT(carried)->kind & 0x7Fu) == GOON_KIND && c->hat == 0u && OBJECT(carried)->routine == GOON_IN && c->step == 1u
			&& c->seen + 2u > tmnt_board.frame)
		{
			OBJECT(balloon)->x = OBJECT(carried)->x;
			OBJECT(balloon)->y = OBJECT(carried)->y;
			OBJECT(balloon)->height = (uint16_t)(OBJECT(carried)->height + 0x3C00u);
			return;
		}
		OBJECT(balloon)->height_speed = 0x100;
		OBJECT(balloon)->routine = 1u;
	}
	OBJECT(balloon)->height = (uint16_t)(OBJECT(balloon)->height + (uint16_t)OBJECT(balloon)->height_speed);
	OBJECT(balloon)->height_speed = (int16_t)(OBJECT(balloon)->height_speed + 4);
	if ((uint16_t)(OBJECT(balloon)->height - ((uint16_t)OBJECT(balloon)->floor_height << 8)) >= 0xE000u || ++b->lying > 240u)
	{
		b->hat = 0u;
		remove_object(balloon);
	}
}

/* What a fat goon carries in on its head (its block's animations of another set, before its last: carried, flying,
   its burst): 68 above its carrier and with it; thrown, it flies the way its carrier faces, 3.5 a frame and up at 1,
   under a gravity of 40, striking; it lands with a sound, bounces once and ends in a burst. Its carrier hit, it
   drops where it is. */
static uint32_t carried_animation(unsigned which)
{
	return animation_address(DATA32(mod_goon_block_of(g_block)) - 4u + which);
}

static uint32_t send_carried(uint32_t object)
{
	uint32_t thing = 0;
	goon *t;

	if (!free_for_thing(object, &thing))
		return 0u;
	memcpy(OBJECT(thing), OBJECT(object), 0x50u);
	t = goon_of(thing);
	memset(t, 0, sizeof(*t));
	t->hat = 10u;
	t->type = (uint8_t)g_type;
	t->block = (uint8_t)g_block;
	t->target = NOBODY;
	t->animation = 0xFFu;
	t->seen = tmnt_board.frame + 1u;
	t->its_hat = object;            /* (its carrier) */
	OBJECT(thing)->height = (uint16_t)(OBJECT(object)->height + 0x4400u);
	OBJECT(thing)->flags = (uint8_t)((OBJECT(object)->flags & 0x40u) | 0x80u);
	OBJECT(thing)->attack = 0u;
	OBJECT(thing)->health = 0u;
	OBJECT(thing)->health_bars = 0u;
	/* (its box there, carried_obstacle_fly_box: 12 of a player's life of 40, 16 with three players or more; a turtle's
	   bars as the wrestler's blows take them, a tenth of that life a bar: three bars, or four) */
	OBJECT(thing)->damage = players() >= 3u ? 0x403u : 0x303u;
	OBJECT(thing)->colour = 0xFFu;
	OBJECT(thing)->routine = 0u;
	OBJECT(thing)->state = 0u;
	stand_still(thing);
	OBJECT(thing)->height_speed = 0;
	set_animation(0u, thing, carried_animation(0u));
	return thing;
}

static void throw_carried(uint32_t object, uint32_t thing)
{
	goon *t = goon_of(thing);

	if (!thing || (OBJECT(thing)->kind & 0x7Fu) != GOON_KIND || t->hat != 10u || t->its_hat != object || OBJECT(thing)->routine != 0u)
		return;
	OBJECT(thing)->flags = (uint8_t)((OBJECT(object)->flags & 0x40u) | 0x84u);
	OBJECT(thing)->attack = (OBJECT(object)->flags & 0x40u) ? 0x80u : 0u;
	OBJECT(thing)->x_speed = (OBJECT(object)->flags & 0x40u) ? -0x380 : 0x380;
	OBJECT(thing)->height_speed = 0x100;
	OBJECT(thing)->routine = 1u;
	set_animation(0u, thing, carried_animation(1u));
}

static void run_carried(uint32_t thing, goon *t)
{
	const uint32_t carrier = t->its_hat;

	switch (OBJECT(thing)->routine)
	{
	case 0:
		{
			const goon *c = goon_of(carrier);

			if ((OBJECT(carrier)->kind & 0x7Fu) == GOON_KIND && c->hat == 0u && OBJECT(carrier)->routine == GOON_IN && c->paces == E_CARRY
				&& c->seen + 2u > tmnt_board.frame)
			{
				OBJECT(thing)->x = OBJECT(carrier)->x;
				OBJECT(thing)->y = OBJECT(carrier)->y;
				OBJECT(thing)->height = (uint16_t)(OBJECT(carrier)->height + 0x4400u);
				OBJECT(thing)->flags = (uint8_t)((OBJECT(carrier)->flags & 0x40u) | 0x80u);
				break;
			}
		}
		if (mod_goon_block_of(43u) != 0u)       /* (its carrier was hit: down where it is, a thing for a player to pick up) */
		{
			t->hat = 0u;
			t->type = 43u;
			t->block = 0u;
			t->zoom = 0u;
			t->animation = 0xFFu;
			g_type = 43u;
			g_block = 43u;
			replay(thing, t, obstacle_look(43u));
			OBJECT(thing)->flags = 0x81u;
			stand_still(thing);
			OBJECT(thing)->height_speed = 0;
			t->step = 31u;
			OBJECT(thing)->routine = ANIMAL;
			break;
		}
		OBJECT(thing)->routine = 1u;    /* (... or, without those, striking nobody) */
		break;
	case 1:         /* (it lands with its sound and bounces once, up at 5 a frame, striking nobody any more) */
		if (!fall(thing, 0x40))
			break;
		OBJECT(thing)->flags &= (uint8_t)~0xCu;
		OBJECT(thing)->height_speed = 0x500;
		effect(0x6500u, 0u);
		OBJECT(thing)->routine = 3u;
		break;
	case 3:
		if (!fall(thing, 0x40))
			break;
		stand_still(thing);
		set_animation(0u, thing, carried_animation(2u));
		effect(0x6500u, 0u);
		t->lying = (uint16_t)time_of(DATA32(mod_goon_block_of(g_block)) - 2u);
		OBJECT(thing)->routine = 2u;
		break;
	default:
		if (t->lying == 0u || --t->lying == 0u)
		{
			t->hat = 0u;
			remove_object(thing);
		}
		break;
	}
}

/* The goons' ways in, of that game's many (its places and speeds are that program's, read from it running; which
   one, a chance: enter). Its 'paces' is the way:
   - under a balloon (the goon): from 238 above the floor, at one of that game's six places across with its speed
     across, it comes down 2 a frame for 104 frames, within the blows' reach; then it lets go, and falls the last
     30 under a gravity of 20, landing in its jump's landing;
   - running in (the goon, the one with an umbrella): from 32 past the screen's side, 2 a frame for 96 frames, to
     the screen's middle, within the blows' reach all the way;
   - running in with a bomb (the goon): the same carrying one, which it throws where it stops (the bomb is the goon
     with bombs'); then it fights as the goon it is;
   - the charge in (the one with a shovel): the same, swinging: its shovel's box is out one frame in four;
   - floating down (the one with an umbrella): from 240 above the floor, at one of that game's four places across,
     under its open umbrella, a gravity of 10, within the blows' reach;
   - the leap in (the one with a hat): it strikes its pose at the screen's foot, in front of everything, and leaps
     in, up at 9 a frame and 2 a frame back until it is where it was to stand, under a gravity of 40;
   - down from afar (the fat goon): under a balloon too, four times its size (a zoom of 10) and shrinking a step of its zoom a frame, from 208
     above the floor and 104 further back, 2 a frame down, 1 forward and 1 across for 104 frames, out of the blows'
     reach until it lands;
   - the walk in (the gorilla): from 16 past the screen's side, 1 a frame for 64 frames, then its wait's animation
     once, out of the blows' reach until then;
   - the drop in (the donut): from 192 above the floor, 16 past the screen's side, down at 6 a frame, slowing by
     20/256 each frame, and 1.5 a frame toward the middle, for 64 frames (it ends rising a little); then its landing's
     animation, down under a gravity of 60; out of the blows' reach until it lands;
   - the walk in at a slant (the goon with a hose): from the screen's foot, 364/256 a frame back and across, to
     where it was to stand; then it waits 16 frames;
   - with a thing to throw (the fat goon): it runs in from 32 past the screen's side with the thing on its head, 2 a
     frame for 64 frames, lines up with its target in depth for 16 frames at a time, a quarter of a pixel a frame,
     and after three of those, or with its target near, throws it and waits 32 frames;
   - the donut's drop in is after its flight (off its shop's sign, there): from the screen's middle at its foot, two
     thirds of its size (a zoom of 60), it flies across 4 a frame for 48 frames, rising 20/256 faster each frame
     and growing a step of its zoom a frame to the size it fights at (30), with a sound;
   - the pose (the goon and the one with a hat, by the same code there): at the screen's foot it waits 32 frames,
     strikes its pose, and walks up the screen to where it was to stand; (the one with a hat) it stands in its pose where it comes
     in, within the blows' reach, for 64 frames, and steps out of it; (the clown on a ball) it pauses where it
     comes in, out of play, until a player is near;
   - the goon has the walk in from the side too, and the walk in at a slant at its own walk's speed;
   - up the screen (the goon and the fat goon): from the screen's foot, 354/256 a frame back and 147/256 across,
     to where it was to stand; then it waits 16 frames. */
static void goon_in(uint32_t object, goon *g)
{
	static const int16_t k_down_x[6] = { 0, 96, -128, 128, -64, 0 }, k_down_speed[6] = { 0x100, 0x100, 0x200, -0x80, 0, 0 };
	static const int16_t k_float_x[4] = { 128, 64, 0, -64 };

	if (g->step == 0u && g->put && !g->from_back && g->paces != E_RUN)      /* (by its stage's list another way in,
	                                   under a balloon, floating down, charging in...: as any goon takes it) */
		g->put = 0u;
	if (g->step == 0u && g->put)    /* (put in by its stage's list: its way in starts where it is) */
	{
		const bool right = (int16_t)OBJECT(object)->screen_x >= 0x100;

		g->put = 0u;
		stand_still(object);
		OBJECT(object)->height_speed = 0;
		OBJECT(object)->flags |= 0x80u;
		if (g->from_back)       /* (from behind the floor's back, a doorway there: behind the front layer until it is
		                           on the floor, and out of the blows' reach; it comes forward onto it) */
		{
			OBJECT(object)->flags &= (uint8_t)~2u;
			g->front = 2u;
			g->kept = 0x64u;
			face(object, right ? -1 : 1);
			if (g->paces == E_FOOT)
			{
				g->timer = 0x20u;
				g->step = 20u;
			}
			else if (g->paces == E_DOOR)
			{
				replay(object, g, g->type <= 1u ? A_POSE : A_WAIT);
				g->kept = (uint8_t)((int16_t)OBJECT(object)->screen_y - 10);
				g->timer = g->put_number ? g->put_number : 0x60u;
				g->step = 25u;
			}
			else if (g->paces == E_RIDE)
			{
				replay(object, g, A_WAIT);
				OBJECT(object)->floor_height = OBJECT(object)->height_whole;
				g->timer = 0x60u;
				g->step = 40u;
			}
			else
			{
				OBJECT(object)->y_speed = g->paces == E_STEEP ? -354 : -0x16C;
				OBJECT(object)->x_speed = (int16_t)(g->paces == E_STEEP ? (right ? -147 : 147) : (right ? -0x16C : 0x16C));
				g->step = 12u;
			}
		}
		else                    /* (running in from the screen's side, for the frames its list gives) */
		{
			OBJECT(object)->x_speed = right ? -0x200 : 0x200;
			face(object, OBJECT(object)->x_speed);
			OBJECT(object)->flags |= 2u;
			g->timer = g->put_number ? g->put_number : 0x60u;
			g->step = 5u;
		}
		return;
	}
	if (g->step == 0u)      /* (put where its way in starts: its place on the screen is known now) */
	{
		const bool right = (int16_t)OBJECT(object)->screen_x >= 0x100;
		int to_x = (int16_t)OBJECT(object)->screen_x, to_y = (int16_t)OBJECT(object)->screen_y, up = 0;

		to_x = to_x < 0x70 ? 0x70 : to_x > 0x190 ? 0x190 : to_x;
		to_y = to_y < 0x10 ? 0x10 : to_y > floor_back() ? floor_back() : to_y;
		g->kept = (uint8_t)to_y;        /* (how far back it is to stand) */
		switch (g->paces)
		{
		case E_BALLOON:
			to_x = 0x100 + k_down_x[g->variant % 6u];
			up = 238;
			break;
		case E_FLOAT:
			to_x = 0x100 + k_float_x[g->variant & 3u];
			up = 240;
			break;
		case E_LEAP:
			to_y = 0;
			break;
		case E_FAT_BALLOON:
			to_x += right ? 104 : -104;
			up = 208;
			break;
		case E_WALK:
			to_x = right ? MOD_SCREEN_RIGHT + 16 : MOD_SCREEN_LEFT - 16;
			break;
		case E_DROP:
		case E_FALL:
			to_x = right ? MOD_SCREEN_RIGHT + 16 : MOD_SCREEN_LEFT - 16;
			up = 192;
			break;
		case E_SLANT:
			to_x += right ? to_y : -to_y;
			to_y = 0;
			break;
		case E_STEEP:           /* (147 across for 354 back) */
			to_x += (right ? to_y : -to_y) * 147 / 354;
			to_y = 0;
			break;
		case E_FOOT:
			to_y = 0;
			break;
		case E_POSE:
			break;
		case E_RISE:            /* (its place across the list's; under the floor it stands on) */
			to_x = (int16_t)OBJECT(object)->screen_x;
			to_y = g->kept - RISE_UNDER;
			break;
		default:
			to_x = right ? MOD_SCREEN_RIGHT + 32 : MOD_SCREEN_LEFT - 32;
			break;
		}
		if (g->paces == E_DROP)         /* (its flight first, from the screen's middle at its foot) */
		{
			to_x = 0x100;
			to_y = 0x10;
			up = 0;
		}
		OBJECT(object)->x += (uint32_t)((to_x - (int16_t)OBJECT(object)->screen_x) * 256);
		OBJECT(object)->y += (uint32_t)((to_y - (int16_t)OBJECT(object)->screen_y) * 256);
		enemy_set_floor(object);
		/* (a height is no more than 255, and from 224 above its floor a thing is not counted in the air: the two that
		   start higher are within the blows' reach only once they are under that) */
		OBJECT(object)->height = (uint16_t)((OBJECT(object)->floor_height + up > 255 ? 255 : OBJECT(object)->floor_height + up) << 8);
		stand_still(object);
		OBJECT(object)->height_speed = 0;
		OBJECT(object)->flags |= 0x80u;
		if (nearest_player(object) < NOBODY)
			face(object, across(object, SEAT_OBJECT(nearest_player(object))));
		switch (g->paces)
		{
		case E_BALLOON:
			OBJECT(object)->x_speed = k_down_speed[g->variant % 6u];
			if (OBJECT(object)->x_speed != 0)
				face(object, OBJECT(object)->x_speed);
			send_balloon(object);
			g->timer = 0x68u;
			g->step = 1u;
			break;
		case E_FLOAT:
			g->step = 2u;
			break;
		case E_LEAP:
			g->front = 1u;
			g->step = 3u;
			break;
		case E_FAT_BALLOON:     /* (its floor is the one where it lands; it starts nearer the viewer, and goes back) */
			OBJECT(object)->y -= (uint32_t)(104 * 256);
			OBJECT(object)->x_speed = right ? -0x100 : 0x100;
			OBJECT(object)->y_speed = 0x100;
			face(object, OBJECT(object)->x_speed);
			g->zoom = 0x10u;
			send_balloon(object);
			g->timer = 104u;
			g->step = 1u;
			break;
		case E_WALK:
			OBJECT(object)->x_speed = right ? -0x100 : 0x100;
			face(object, OBJECT(object)->x_speed);
			g->timer = 0x40u;
			g->step = 11u;
			break;
		case E_DROP:
			OBJECT(object)->x_speed = right ? 0x400 : -0x400;
			face(object, OBJECT(object)->x_speed);
			replay(object, g, D_SMALL);
			effect(0x2600u, 0u);
			g->zoom = 0x60u;
			g->sweep_way = right;           /* (the side it flies off to, and drops in from) */
			g->timer = 0x30u;
			g->step = 18u;
			break;
		case E_FALL:            /* (as after its flight: dropping toward the middle, slower and slower) */
			OBJECT(object)->x_speed = right ? -0x180 : 0x180;
			OBJECT(object)->height_speed = -0x600;
			face(object, OBJECT(object)->x_speed);
			replay(object, g, A_UP);
			g->zoom = 0x30u;
			g->timer = 0x40u;
			g->step = 9u;
			break;
		case E_CARRY:
			OBJECT(object)->x_speed = right ? -0x200 : 0x200;
			face(object, OBJECT(object)->x_speed);
			OBJECT(object)->flags |= 2u;
			g->its_hat = send_carried(object);
			g->timer = 0x40u;
			g->shots = 3u;
			g->step = 15u;
			break;
		case E_FOOT:
		case E_POSE:
			if (g->paces == E_FOOT)
			{
				g->timer = 0x20u;
				g->step = 20u;
			}
			else if (g->type == 27u)        /* (the clown, out of play until a player comes near) */
			{
				g->timer = 255u;
				g->step = 24u;
			}
			else
			{
				OBJECT(object)->flags |= 2u;
				g->timer = 0x40u;
				g->step = 22u;
			}
			break;
		case E_RISE:
			OBJECT(object)->flags &= (uint8_t)~2u;    /* (out of the blows' reach until it is up) */
			g->front = 2u;                            /* (behind the elevator) */
			replay(object, g, A_RUN);
			if (g->put_number)
				face(object, (int16_t)OBJECT(object)->screen_x < 0x100 ? 1 : -1);
			g->step = 26u;
			break;
		case E_STEEP:
			OBJECT(object)->y_speed = 354;
			OBJECT(object)->x_speed = right ? -147 : 147;
			face(object, OBJECT(object)->x_speed);
			g->step = 12u;
			break;
		case E_SLANT:           /* (the goon at its walk's speed, as much across as back) */
			OBJECT(object)->y_speed = (int16_t)(g->type == 28u ? 0x16C : walk_speed() * 181 / 256);
			OBJECT(object)->x_speed = (int16_t)(right ? -OBJECT(object)->y_speed : OBJECT(object)->y_speed);
			face(object, OBJECT(object)->x_speed);
			g->step = 12u;
			break;
		default:
			OBJECT(object)->x_speed = right ? -0x200 : 0x200;
			face(object, OBJECT(object)->x_speed);
			OBJECT(object)->attack = (OBJECT(object)->flags & 0x40u) ? 0x80u : 0u;
			OBJECT(object)->flags |= 2u;
			g->timer = 0x60u;
			g->step = 5u;
			break;
		}
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "goon %u frame %llu starts its way in %u at %d,%d on the screen, %d up\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
				(unsigned long long)tmnt_board.frame, g->paces, to_x, to_y, up);
		return;
	}
	switch (g->step)
	{
	case 1:         /* (coming down under its balloon; no further across than the screen) */
		if (g->paces == E_FAT_BALLOON)  /* (the fat goon, from afar: its place moved as it is, whatever is under it) */
		{
			OBJECT(object)->x += (uint32_t)(int32_t)(int16_t)OBJECT(object)->x_speed;
			OBJECT(object)->y += (uint32_t)(int32_t)(int16_t)OBJECT(object)->y_speed;
			OBJECT(object)->height = (uint16_t)(OBJECT(object)->height - 0x200u);
			if (g->zoom < 0x40u)
				g->zoom++;
			if (--g->timer == 0u)
			{
				stand_still(object);
				OBJECT(object)->height = (uint16_t)((uint16_t)OBJECT(object)->floor_height << 8);
				g->zoom = 0u;
				replay(object, g, A_STAND);
				g->step = 4u;           /* (its balloon sees it has let go; it is on its floor) */
			}
			break;
		}
		if (((int16_t)OBJECT(object)->screen_x < 0x70 && OBJECT(object)->x_speed < 0) || ((int16_t)OBJECT(object)->screen_x > 0x190 && OBJECT(object)->x_speed > 0))
			OBJECT(object)->x_speed = 0;
		OBJECT(object)->height_speed = -0x200;
		move_object_with_height_blocked(object);
		if (in_air(object))
			OBJECT(object)->flags |= 2u;
		if (--g->timer == 0u || ((OBJECT(object)->flags & 2u) != 0u && !in_air(object)))
		{
			OBJECT(object)->flags |= 2u;
			stand_still(object);
			OBJECT(object)->height_speed = -0x200;
			replay(object, g, A_LAND);
			g->step = 4u;           /* (its balloon sees it has let go) */
		}
		break;
	case 2:         /* (floating down) */
		move_object_with_height_blocked(object);
		OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed - 0x10);
		if (JAPANESE(ENEMIES))  /* (the Japanese set's falls faster: 60 a frame more, at most FC00) */
			OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed - 0x50 < -0x400 ? -0x400
				: OBJECT(object)->height_speed - 0x50);
		if (in_air(object))
			OBJECT(object)->flags |= 2u;
		else if ((OBJECT(object)->flags & 2u) != 0u)
		{
			OBJECT(object)->height = (uint16_t)((uint16_t)OBJECT(object)->floor_height << 8);
			OBJECT(object)->height_speed = 0;
			replay(object, g, A_FLOATED);
			OBJECT(object)->routine = THINK;
		}
		break;
	case 3:         /* (its pose to the end, then the leap) */
		if (over(object, g))
		{
			replay(object, g, A_UP);
			OBJECT(object)->height_speed = 0x900;
			OBJECT(object)->y_speed = 0x200;
			g->step = 7u;
		}
		break;
	case 7:
		if (OBJECT(object)->y_speed != 0 && (int16_t)OBJECT(object)->screen_y >= (int)g->kept)
		{
			OBJECT(object)->y_speed = 0;
			g->front = 0u;
		}
		if (fall(object, 0x40))
		{
			stand_still(object);
			g->front = 0u;
			OBJECT(object)->flags |= 2u;
			OBJECT(object)->routine = THINK;
		}
		break;
	case 4:         /* (let go: down the rest of the way) */
		if (fall(object, 0x20))
		{
			stand_still(object);
			OBJECT(object)->flags |= 2u;
			OBJECT(object)->routine = THINK;
		}
		break;
	case 18:        /* (the donut's flight; then it is put where it drops in from) */
		move_object_with_height_blocked(object);
		OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed + 0x20);
		if (g->zoom > 0x30u)
			g->zoom--;
		if (--g->timer == 0u)
		{
			const int to_x = g->sweep_way ? MOD_SCREEN_RIGHT + 16 : MOD_SCREEN_LEFT - 16;

			OBJECT(object)->x += (uint32_t)((to_x - (int16_t)OBJECT(object)->screen_x) * 256);
			OBJECT(object)->y += (uint32_t)(((int)g->kept - (int16_t)OBJECT(object)->screen_y) * 256);
			enemy_set_floor(object);
			OBJECT(object)->height = (uint16_t)((OBJECT(object)->floor_height + 192) << 8);
			OBJECT(object)->x_speed = g->sweep_way ? -0x180 : 0x180;
			OBJECT(object)->height_speed = -0x600;
			face(object, OBJECT(object)->x_speed);
			replay(object, g, A_UP);
			g->zoom = 0x30u;
			g->timer = 0x40u;
			g->step = 9u;
		}
		break;
	case 15:        /* (the fat goon running in with its thing) */
	case 16:        /* (... lining up with its target) */
		{
			const uint32_t target = SEAT_OBJECT(nearest_player(object) < NOBODY ? nearest_player(object) : 0u);
			/* (as there: its target within 96 across and 16 in depth) */
			const bool near = nearest_player(object) < NOBODY && abs(across(object, target)) < 0x60 && abs(in_depth(object, target)) < 0x10;

			move_object_blocked(object);
			if (--g->timer != 0u && !(near && g->step == 16u))
				break;
			if (g->step == 15u || (!near && --g->shots != 0u))
			{
				stand_still(object);
				if (nearest_player(object) < NOBODY)
				{
					face(object, across(object, target));
					OBJECT(object)->y_speed = in_depth(object, target) < 0 ? -0x40 : 0x40;
				}
				OBJECT(object)->x_speed = (OBJECT(object)->flags & 0x40u) ? -4 : 4;
				g->timer = 0x10u;
				g->step = 16u;
				break;
			}
			stand_still(object);
			replay(object, g, A_FAT_THROW);
			g->lying = (uint16_t)(strikes_at(A_FAT_THROW) + 1u);    /* (the thing leaves on its marked frame) */
			g->timer = 0x20u;
			g->step = 17u;
		}
		break;
	case 17:        /* (the throw, and a wait) */
		if (g->lying != 0u)
		{
			if (--g->lying == 0u)
				throw_carried(object, g->its_hat);
		}
		else if (over(object, g) && --g->timer == 0u)
		{
			g->paces = E_PLAIN;
			OBJECT(object)->routine = THINK;
		}
		break;
	case 20:        /* (the goon at the screen's foot: a wait, its pose, and up the screen) */
		if (--g->timer == 0u)
		{
			replay(object, g, A_STEP_OUT);
			g->step = 21u;
		}
		break;
	case 21:
		if (over(object, g))
		{
			replay(object, g, A_WALK_UP);
			OBJECT(object)->y_speed = g->from_back ? -0x100 : 0x100;
			g->step = 12u;
		}
		break;
	case 26:        /* (riding the shaft's ground up, running toward the middle from a side, until up to the floor) */
	{
		const int speed = mod_simpsons_ride_speed() > 0 ? mod_simpsons_ride_speed() : 0x90;

		OBJECT(object)->y += (uint32_t)speed;
		if (g->put_number && (int16_t)OBJECT(object)->screen_x < 0xE0)
			OBJECT(object)->x += 0x200u;
		else if (g->put_number && (int16_t)OBJECT(object)->screen_x > 0x120)
			OBJECT(object)->x -= 0x200u;
		if ((int16_t)OBJECT(object)->screen_y >= (int)g->kept - 16)
		{
			replay(object, g, A_UP);
			OBJECT(object)->height_speed = RISE_LEAP;
			g->step = 27u;
		}
		break;
	}
	case 27:        /* (its leap onto the floor, and down onto it) */
		if ((int16_t)OBJECT(object)->screen_y < (int)g->kept)
			OBJECT(object)->y += 0x100u;
		OBJECT(object)->height = (uint16_t)(OBJECT(object)->height + (uint16_t)OBJECT(object)->height_speed);
		OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed - 0x40);
		if (OBJECT(object)->height_speed < 0 && (int16_t)OBJECT(object)->height <= (int16_t)((uint16_t)OBJECT(object)->floor_height << 8))
		{
			enemy_set_floor(object);
			OBJECT(object)->height = (uint16_t)((uint16_t)OBJECT(object)->floor_height << 8);
			OBJECT(object)->height_speed = 0;
			OBJECT(object)->flags |= 2u;
			g->front = 0u;
			replay(object, g, A_LAND);
			OBJECT(object)->routine = THINK;
		}
		break;
	case 25:        /* (in the doorway, or crouched behind a thing; then forward onto the floor) */
		if (--g->timer == 0u)
		{
			replay(object, g, A_WALK);
			OBJECT(object)->y_speed = -0x100;
			g->step = 12u;
		}
		break;
	case 40:        /* (Channel 6's lift's rider, E_RIDE: down with the lift, a pixel a frame; its floor where it is) */
	case 44:
		OBJECT(object)->height = (uint16_t)(OBJECT(object)->height - 0x100u);
		OBJECT(object)->floor_height = OBJECT(object)->height_whole;
		if (--g->timer != 0u)
			break;
		replay(object, g, A_WALK);
		if (g->step == 40u && g->put_number != 0u)      /* (the second: to the lift's middle, and on down later) */
		{
			OBJECT(object)->x_speed = 0x80;
			g->timer = 0x20u;
			g->step = 42u;
		}
		else                    /* (off it: forward, the first a little to the left, until on a floor as high as it is) */
		{
			OBJECT(object)->x_speed = (int16_t)(g->step == 40u ? -0x80 : 0);
			OBJECT(object)->y_speed = -0x80;
			g->timer = 0x60u;
			g->step = 41u;
		}
		break;
	case 41:
		{
			const int cell = mod_simpsons_floor_under(object);

			if ((cell >= 0 && cell != 0xFF && 8 * cell == (int)OBJECT(object)->height_whole) || --g->timer == 0u)
			{
				stand_still(object);
				if (cell >= 0 && cell != 0xFF)
					OBJECT(object)->floor_height = (uint8_t)(8 * cell);
				OBJECT(object)->flags |= 2u;
				g->front = 0u;
				play(object, g, A_STAND);
				OBJECT(object)->routine = THINK;
				break;
			}
			move_object(object);
			if (g->timer == 0x60u - 0x20u)  /* (out from behind the wall's front) */
				g->front = 0u;
		}
		break;
	case 42:
		move_object(object);
		if (--g->timer == 0u)
		{
			stand_still(object);
			replay(object, g, A_WAIT);
			g->timer = 0x60u;
			g->step = 43u;
		}
		break;
	case 43:
		if (--g->timer == 0u)
		{
			g->timer = 0x60u;
			g->step = 44u;
		}
		break;
	case 24:        /* (the clown pausing on its ball until a player is within 96 across, as there until the scroll has
	                   brought it to the screen's middle; no longer than 255 frames) */
		if (--g->timer == 0u || (nearest_player(object) < NOBODY && abs(across(object, SEAT_OBJECT(nearest_player(object)))) < 0x60))
		{
			OBJECT(object)->flags |= 2u;
			OBJECT(object)->routine = THINK;
		}
		break;
	case 22:        /* (the one with a hat in its pose, then stepping out of it) */
		if (--g->timer == 0u)
		{
			replay(object, g, A_HAT_STEP);
			g->step = 23u;
		}
		break;
	case 23:
		if (over(object, g))
			OBJECT(object)->routine = THINK;
		break;
	case 9:         /* (the donut dropping in, slower and slower) */
		if (fall(object, -0x20) || --g->timer == 0u)
		{
			replay(object, g, D_LANDING);
			g->step = 10u;
		}
		break;
	case 10:        /* (... and down) */
		if (fall(object, 0x60))
		{
			stand_still(object);
			OBJECT(object)->flags |= 2u;
			OBJECT(object)->routine = THINK;
		}
		break;
	case 11:        /* (the gorilla walking in; the donut, which then fights at once) */
		move_object(object);
		if (--g->timer == 0u && g->type == 17u)
		{
			stand_still(object);
			OBJECT(object)->flags |= 2u;
			OBJECT(object)->routine = THINK;
		}
		else if (g->timer == 0u)
		{
			stand_still(object);
			replay(object, g, A_WAIT);
			g->timer = (uint8_t)time_of(A_WAIT);
			g->step = 14u;
		}
		break;
	case 12:        /* (the goon with a hose walking in at a slant) */
		move_object(object);
		if (g->from_back ? (int16_t)OBJECT(object)->screen_y <= (int)g->kept : (int16_t)OBJECT(object)->screen_y >= (int)g->kept)
		{
			stand_still(object);
			replay(object, g, A_WAIT);
			g->front = 0u;
			g->from_back = 0u;
			g->timer = 0x10u;
			g->step = 14u;
		}
		break;
	case 14:        /* (a wait, and it fights) */
		if (g->timer == 0u || --g->timer == 0u)
		{
			OBJECT(object)->flags |= 2u;
			OBJECT(object)->routine = THINK;
		}
		break;
	case 5:         /* (running in; the one with a shovel swinging) */
		move_object(object);
		if (g->paces == E_CHARGE)
			OBJECT(object)->flags = (uint8_t)((OBJECT(object)->flags & ~0xCu) | ((g->timer & 3u) == 0u ? 4u : 0u));
		if (--g->timer != 0u)
			break;
		OBJECT(object)->flags &= (uint8_t)~0xCu;
		stand_still(object);
		if (g->paces == E_BOMB)
		{
			replay(object, g, A_BOMB_THROW);
			g->lying = (uint16_t)(strikes_at(A_BOMB_THROW) + 1u);   /* (the bomb leaves on its marked frame) */
			g->step = 8u;
		}
		else
			OBJECT(object)->routine = THINK;
		break;
	default:        /* (throws its bomb, and fights) */
		if (g->lying != 0u && --g->lying == 0u)
		{
			const unsigned own = g_block;

			g_block = 4u;           /* (the goon with bombs' block has the bomb) */
			throw_bomb(object);
			g_block = own;
		}
		if (g->lying == 0u && over(object, g))
			OBJECT(object)->routine = THINK;
		break;
	}
}

/* A man in a suit's way in, as there (its places and speeds are that program's, read from it running: its screen
   is 288 across, from 50 on, and a thing at depth y on the floor is y less 32 down it), after its wait, one of
   four (its 'paces'):
   - the jump: from where its way in says across (as far from the screen's middle as there), 36 up from the
     screen's foot and 32 above the floor, half its size (a zoom of 80), up (3 a frame, less 1/16 each frame) and
     half a pixel a frame to the right, its zoom a step nearer its own size each frame; once it falls (a gravity of 20) it goes back half a pixel a
     frame, and is its own size by the time it lands;
   - the same straight up;
   - the leap: from 96 above the floor, fast across (4 a frame, less 1/16 each frame) and up at 2; as it comes down
     its speed across loses its way in's slowdown each frame;
   - the walk: it stands 16 past the screen's right side, 52 up from its foot, until the screen's scroll has
     brought it 16 inside; then a quarter of a pixel a frame left and half a pixel back, for 32 frames. (The turtle
     game's screen stays where it is while its enemies are not beaten, so here it walks in by itself when the
     scroll has not brought it in two seconds.)
   Where the floor is not as deep as there, it starts as much nearer the front as lands it where the players are. */
static void jump_in(uint32_t object, goon *g)
{
	const uint32_t ways = DATA32(behaviour() + 188u);

	if (g->step == 0u)              /* (hidden for its wait; then put where it starts: its place on the screen is known) */
	{
		const int from_x = g->paces == J_WALK ? 0x1B0 : 0x100 + (((int)DATA8(ways + 4u * g->variant + 3u) << 4) - 0xE0);
		/* (how far back it goes on its way: 16 walking, about 22 coming down from its jump) */
		const int goes_back = g->paces == J_WALK ? 16 : 22;
		const int ends_y = (g->paces == J_WALK ? 0x10 + 52 : 0x10 + 36) + goes_back;
		const int nearer = (ends_y < floor_back() ? ends_y : floor_back()) - goes_back;
		const int from_y = nearer > 0x10 ? nearer : 0x10;       /* (and no nearer than the floor's front) */

		if (--g->timer != 0u)
			return;
		OBJECT(object)->x += (uint32_t)((from_x - (int16_t)OBJECT(object)->screen_x) * 256);
		OBJECT(object)->y += (uint32_t)((from_y - (int16_t)OBJECT(object)->screen_y) * 256);
		enemy_set_floor(object);
		OBJECT(object)->height = (uint16_t)((OBJECT(object)->floor_height + (g->paces == J_WALK ? 0 : g->paces == J_LEAP ? 96 : 32)) << 8);
		OBJECT(object)->height_speed = 0;
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "goon %u frame %llu starts its way in %u (%s) at %d,%d on the screen (from %d,%d), floor %u, height %u\n",
				(unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u), (unsigned long long)tmnt_board.frame, g->variant,
				g->paces == J_WALK ? "walks" : g->paces == J_LEAP ? "leaps" : g->paces == J_STRAIGHT ? "jumps straight up" : "jumps",
				from_x, from_y, (int16_t)OBJECT(object)->screen_x, (int16_t)OBJECT(object)->screen_y, OBJECT(object)->floor_height,
				OBJECT(object)->height_whole);
		if (g->paces == J_WALK)
		{
			stand_still(object);
			OBJECT(object)->flags |= 0xC0u;
			g->lying = 120u;
			g->step = 4u;
			return;
		}
		OBJECT(object)->x_speed = g->paces == J_JUMP ? 0x80 : g->paces == J_LEAP ? 0x400 : 0;
		OBJECT(object)->y_speed = 0;
		OBJECT(object)->height_speed = g->paces == J_LEAP ? 0x200 : 0x300;
		OBJECT(object)->flags = (uint8_t)((OBJECT(object)->flags & ~0x40u) | 0x80u);
		effect(MOD_SOUND_JUMP_IN, 0u);
		g->zoom = 0x80u;
		g->front = 1u;          /* (in front of everything as it rises, as there) */
		g->step = 1u;
		return;
	}
	if (g->step == 4u)              /* (waiting for the scroll past the screen's side) */
	{
		if ((int16_t)OBJECT(object)->screen_x < 0x190)
		{
			OBJECT(object)->x_speed = -0x40;
			OBJECT(object)->y_speed = 0x80;
			replay(object, g, A_WALK);
			g->timer = 0x20u;
			g->step = 3u;
		}
		else if (g->lying == 0u || --g->lying == 0u)
		{
			OBJECT(object)->x_speed = (int16_t)-walk_speed();
			play(object, g, A_WALK);
			move_object(object);
		}
		return;
	}
	if (g->step == 3u)              /* (walking in) */
	{
		move_object(object);
		if (--g->timer == 0u)
		{
			stand_still(object);
			OBJECT(object)->flags |= 2u;
			OBJECT(object)->routine = THINK;
		}
		return;
	}
	g->zoom = (uint8_t)(g->zoom > 0x41u ? g->zoom - 1u : 0u);
	if (g->step == 1u)
	{
		if (g->paces == J_LEAP)
			OBJECT(object)->x_speed = (int16_t)(OBJECT(object)->x_speed - 0x10);
		fall(object, 0x10);
		if (OBJECT(object)->height_speed < 0)
		{
			if (g->paces == J_LEAP)         /* (its leap sounds as it turns down, too) */
				effect(MOD_SOUND_LANDING, 0u);
			OBJECT(object)->y_speed = 0x80;
			g->front = 0u;
			g->step = 2u;
		}
		return;
	}
	if (g->paces == J_LEAP)
		OBJECT(object)->x_speed = (int16_t)(OBJECT(object)->x_speed - DATA8(ways + WAYS_IN_STEPS + 2u * g->variant + 1u));
	if (fall(object, 0x20))
	{
		effect(MOD_SOUND_LANDING, 0u);
		stand_still(object);
		g->zoom = 0u;
		OBJECT(object)->flags |= 2u;
		OBJECT(object)->routine = THINK;
	}
}

/* Where the goons come from on the turtle game's stages: the game's own Foot soldiers stay as they are, and with
   the goons asked for (mod_goons_wanted) the other game's enemies come in beside them, on their own timing, from
   the screen's sides: one each 192 pixels the screen moves on (the spawns' scroll, which the stage's moves with),
   or once 8 seconds have gone by without one while it is held; none while as many of them are about as the
   players allow (2, 2, 3, 4), none once the area's own list of its enemies is through (its end, its boss), and
   none where the screen moves on by itself faster than a walker keeps up (the highway).
   Three in four come in from the side the screen moves toward (its right, or by chance where it only rises), the
   rest from behind, at the depth of a player in play and on its floor, each by a way in of its own (enter); those
   that come up out of the ground come up on the screen near that player. Every third is an animal or a thing to
   throw, the eight in turn (animal_enter: they run in from the side, or come down from above). */
enum { ARRIVE_EVERY = 192, ARRIVE_WAIT = 480 };

static unsigned arrivals_about(void)
{
	unsigned count = 0;

	for (uint32_t object = OBJECT_ADDRESS(4); object < OBJECT_ADDRESS(60); object += 0x50u)
	{
		const goon *g = goon_of(object);

		if (OBJECT(object)->flags != 0u && (OBJECT(object)->kind & 0x7Fu) == GOON_KIND && g->hat == 0u && !animal(g->type))
			count++;
	}
	return count;
}

/* the next type: a goon, then one with a hat, an umbrella, a shovel, bombs, the four fat ones, a zombie, a
   lumberjack, a gorilla, a one-eared rabbit, the three ninjas, the zombie that takes hold, a donut, the zombie that
   goes under the ground, the devil on a cloud, the saxophone, the three men in suits (with their helmets), the
   clown, the goon with a hose, the man with a mallet, the ghost, the swarm, the goon's other behaviours, the one
   with a hat's other and the robot, in turn; or, for tests, the type TMNT_GOONS_TYPE names (or those it lists, in
   turn) */
static unsigned next_type(void)
{
	static const uint8_t k_come_in[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 23, 25, 27, 28, 29,
		30, 31, 32, 33, 34, 35, 36 };
	static unsigned goons, turn;
	const char *at = getenv("TMNT_GOONS_TYPE");
	unsigned count = 1;

	if (!at)
		return k_come_in[goons++ % sizeof(k_come_in)];
	for (const char *c = at; *c; c++)
		count += *c == ',';
	for (unsigned skip = turn++ % count; skip != 0u; skip--)
		at = strchr(at, ',') + 1;
	return (unsigned)atoi(at);
}

/* one put in: in a free object of the first group, where the player it comes to is in depth and on its floor, at
   a place across the screen */
static uint32_t arrive(unsigned type, unsigned player, int screen_x)
{
	const uint32_t turtle = SEAT_OBJECT(player & 7u);
	uint32_t object = 0, free = 0;

	if (mod_goon_block_of(type) == 0u)
		return 0u;
	take_free_object_in_group(0u, &object, &free);
	if (!free)
		return 0u;
	memset(OBJECT(object), 0, 0x50u);
	OBJECT(object)->flags = 1u;
	OBJECT(object)->kind = GOON_KIND;
	OBJECT(object)->routine = ENTER;
	OBJECT(object)->parameter = (uint8_t)type;
	/* (its place in the area from the screen's, as the engine works one out from the other for an object that is no
	   player, objects/mod_pickups.c's start: a player's own x and y are its place on the screen, which the area's
	   scroll is not in; taken for the area's, they put it off by the scroll's way from its start, thousands of pixels
	   on the skateboard ride, where it could never catch up) */
	OBJECT(object)->x = (uint32_t)((screen_x - 0x1A0) * 256) + (spawn_x & ~0xFFu);
	OBJECT(object)->y = (uint32_t)(((int16_t)OBJECT(turtle)->screen_y - 0x100) * 256) + (spawn_y & ~0xFFu);
	OBJECT(object)->height = (uint16_t)(OBJECT(turtle)->floor_height << 8);
	goon_of(object)->hat = 0u;
	g_put_way[((object - OBJECT_ADDRESS(0)) / 0x50u) & 63u] = 0u;
	return object;
}

void mod_turtle_arrivals(int list_through)
{
	static uint64_t last_frame, last_arrival;
	static uint32_t moved, x_before, y_before;
	static int heading;             /* (the way the screen last moved across: 1 right, -1 left, 0 not yet) */
	static uint64_t rushing;        /* (the last frame it moved on faster than a walker keeps up with) */
	int x_step, y_step;
	static unsigned arrivals, animals, logged_area = 0x100u;
	unsigned seats[SEATS], playing = 0, limit, type, player;
	bool right;
	int screen_x;
	uint32_t object;

	if (!mod_goons_wanted() || mod_goon_block() == 0u)
		return;
	if (getenv("TMNT_GOONS_LOG") && area != logged_area)
	{
		fprintf(stderr, "goons: area %u from frame %llu\n", (unsigned)area, (unsigned long long)tmnt_board.frame);
		logged_area = area;
	}
	if (tmnt_board.frame > last_frame + 60u)        /* (an area starts) */
	{
		moved = 0u;
		last_arrival = tmnt_board.frame;
		x_before = spawn_x;
		y_before = spawn_y;
		heading = 0;
	}
	last_frame = tmnt_board.frame;
	/* (how far the spawns' scroll has moved since the frame before) */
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
	/* (where the screen moves on by itself faster than 3 a frame, none: they would be left behind; but on the
	   skateboard ride, area 6, they ride on with it, as its own enemies do: mod_goon_run) */
	if (area != 6u && rushing != 0u && tmnt_board.frame < rushing + 120u)
	{
		moved = 0u;
		last_arrival = tmnt_board.frame;
		return;
	}
	/* (none once the area's list is through, its end and its boss; but the last area, Krang's android body and
	   Shredder, is all bosses: there they come while its own enemies are about) */
	if (list_through && !(area == 9u && enemies_on_screen != 0u))
		return;
	for (unsigned seat = 0; seat < SEATS; seat++)
		if (in_play(seat))
			seats[playing++] = seat;
	if (playing == 0u)
		return;
	if (moved < (uint32_t)ARRIVE_EVERY << 8 && tmnt_board.frame < last_arrival + ARRIVE_WAIT)
		return;
	limit = playing <= 2u ? 2u : playing;
	if (arrivals_about() >= limit)
	{
		if (moved > (uint32_t)ARRIVE_EVERY << 8)
			moved = (uint32_t)ARRIVE_EVERY << 8;    /* (it comes once there is room) */
		return;
	}
	player = seats[(tmnt_board.frame * 7u + arrivals) % playing];
	/* (three in four from the side it moves toward, the rest from behind; where it has only risen, by turns) */
	right = heading != 0 ? (arrivals % 4u != 3u) == (heading > 0) : (arrivals & 1u) != 0u;
	screen_x = right ? MOD_SCREEN_RIGHT + 24 : MOD_SCREEN_LEFT - 24;
	if (arrivals++ % 3u == 2u && (!getenv("TMNT_GOONS_TYPE") || getenv("TMNT_GOONS_ANIMALS")) && !getenv("TMNT_GOONS_NO_ANIMALS"))
		type = 37u + animals++ % 8u;
	else
		type = next_type();
	if (zombie(type) || type == 16u)        /* (one that comes up out of the ground: on the screen, near its player) */
	{
		screen_x = (int16_t)OBJECT(SEAT_OBJECT(player))->screen_x + (right ? 72 : -72);
		screen_x = screen_x < 0x70 ? 0x70 : screen_x > 0x190 ? 0x190 : screen_x;
	}
	object = arrive(type, player, screen_x);
	moved = 0u;
	last_arrival = tmnt_board.frame;
	if (object && getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "goon %u frame %llu comes in from the %s (type %u, at player %u's depth, area %u)\n",
			(unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u), (unsigned long long)tmnt_board.frame,
			screen_x >= MOD_SCREEN_RIGHT ? "right" : screen_x < MOD_SCREEN_LEFT ? "left" : "ground", type, player, (unsigned)area);
}

/* ---- the stage's ledges ---- */

/* The turtle game's floors are at heights of their own, with edges between them, and its Foot soldiers hop over an
   edge to the floor their turtle is on (objects/states.c: enemy_check_floor_edge picks the hop by the floor map's
   cells about the soldier, enemy_step_over_edge runs it). The mod's enemies do the same, with the game's own
   pieces of that and their own animations where they have a jump's: a crouch; then up (as high as the area says)
   and 1 a frame across or back, or down (up at 4 first) and 1 a frame across or half a pixel forward, out of the
   blows' reach, their floor's height following the edge's rows, under a gravity of 40; landed, 16 frames still.
   The goons and the fat goons do it as they climb a step in their own game (its enemies/enemy_climbing.c): no
   crouch, their jump's animation (04, or 05 coming forward), and 4 frames still. An enemy that stands on a thing
   of the stage's hops off it toward its target, as a Foot soldier does. */
enum { EDGE_UP = 1, EDGE_UP_RIGHT, EDGE_UP_LEFT, EDGE_DOWN, EDGE_DOWN_RIGHT, EDGE_DOWN_LEFT };

static bool edge_check(uint32_t object, goon *g, uint32_t right, uint32_t left, uint32_t up, uint32_t down)
{
	const uint32_t target = SEAT_OBJECT(g->target & 7u);
	unsigned way;

	if (g->target >= NOBODY || g->holding || !in_play(g->target) || OBJECT(object)->floor_height != OBJECT(object)->height_whole)
		return false;
	if (getenv("TMNT_GOONS_EDGE") && g->stay == 0u && !flyer(g->type))     /* (for tests: every one hops once, the way named, 1 to 6) */
	{
		g->stay = 1u;
		way = (unsigned)atoi(getenv("TMNT_GOONS_EDGE"));
		way = way >= EDGE_UP && way <= EDGE_DOWN_LEFT ? way : EDGE_UP;
	}
	else if ((OBJECT(object)->contacts & 1u) != 0u)         /* (it stands on a thing of the stage's: off it, toward its target) */
		way = abs(across(object, target)) >= abs(in_depth(object, target)) || in_depth(object, target) > 0
			? (across(object, target) > 0 ? EDGE_DOWN_RIGHT : EDGE_DOWN_LEFT) : EDGE_DOWN;
	else if (OBJECT(target)->floor_height == OBJECT(object)->floor_height)
		return false;
	else if (OBJECT(target)->floor_height <= OBJECT(object)->floor_height)
		way = (uint8_t)down == 0xFCu ? EDGE_DOWN : (uint8_t)right == 0xFAu ? EDGE_DOWN_RIGHT : (uint8_t)left == 0xFBu ? EDGE_DOWN_LEFT : 0u;
	else
		way = (uint8_t)right == 0xFBu ? EDGE_UP_RIGHT : (uint8_t)left == 0xFAu ? EDGE_UP_LEFT : (uint8_t)up == 0xFCu ? EDGE_UP : 0u;
	if (!way)
		return false;
	stand_still(object);
	leave_side(g);
	g->move = NO_MOVE;
	g->stuck = 0u;
	g->action = (uint8_t)way;
	g->timer = g->type <= 8u ? 1u : 8u;      /* (the goons and the fat goons jump at once, as there at a step) */
	g->step = 0u;
	OBJECT(object)->flags &= (uint8_t)~0xCu;
	replay(object, g, g->type <= 8u ? A_STAND : g->type >= 13u && g->type <= 15u ? N_JUMP_CROUCH : zombie(g->type) ? A_ZOMBIE_CROUCH : A_STAND);
	OBJECT(object)->routine = EDGE;
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "goon %u frame %llu hops over a ledge's edge (way %u): its floor %u, its target's %u\n",
			(unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u), (unsigned long long)tmnt_board.frame, way, OBJECT(object)->floor_height,
			OBJECT(target)->floor_height);
	return true;
}

static void edge(uint32_t object, goon *g)
{
	const bool rising = g->action <= EDGE_UP_LEFT;

	switch (g->step)
	{
	case 0:         /* (its crouch: to its end where it has one, else 8 frames) */
		if (g->timer != 0u)
			g->timer--;
		if (g->type >= 13u && g->type <= 15u ? !over(object, g) : g->timer != 0u)
			break;
		OBJECT(object)->height_speed = rising ? (int16_t)area_hop_heights[area & 0xFu] : 0x400;
		OBJECT(object)->x_speed = g->action == EDGE_UP_RIGHT || g->action == EDGE_DOWN_RIGHT ? 0x100
			: g->action == EDGE_UP_LEFT || g->action == EDGE_DOWN_LEFT ? -0x100 : 0;
		OBJECT(object)->y_speed = g->action == EDGE_UP ? 0x100 : g->action == EDGE_DOWN ? -0x80 : 0;
		if (OBJECT(object)->x_speed != 0)
			face(object, OBJECT(object)->x_speed);
		OBJECT(object)->contacts |= 0x80u;
		OBJECT(object)->flags &= (uint8_t)~2u;
		/* (the goons' and the fat goons' jump there at a step: animation 04, or 05 going back) */
		replay(object, g, g->type <= 8u ? (g->action == EDGE_UP ? A_UP + 1u : A_UP) : g->type >= 13u && g->type <= 15u ? N_SOMERSAULT
			: zombie(g->type) ? A_ZOMBIE_CROUCH : A_STAND);
		g->step = 1u;
		break;
	case 1:         /* (in the air) */
		if (rising)
			enemy_follow_stairs_up(object);
		else
			enemy_follow_stairs_down(object);
		if (g->action == EDGE_DOWN)
			move_object_with_height(object);
		else
			move_object_with_height_blocked(object);
		OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed - 0x40);
		if (!enemy_landed(object))
			break;
		OBJECT(object)->contacts &= 0x7Fu;
		OBJECT(object)->flags |= 2u;
		stand_still(object);
		OBJECT(object)->height_speed = 0;
		replay(object, g, g->type >= 13u && g->type <= 15u ? N_LAND : A_STAND);
		g->timer = g->type <= 8u ? 4u : 0x10u;         /* (4 frames still there; a Foot soldier's 16 for the others) */
		g->step = 2u;
		break;
	default:        /* (still a moment, then it thinks) */
		if (--g->timer == 0u)
			OBJECT(object)->routine = THINK;
		break;
	}
}

/* how many of the mod's enemies are about (not a thing, an animal or a thing to throw): for the turtle game's
   count of its enemies, which its HURRY arrow goes by (stage/layers.c) */
unsigned mod_enemies_about(void)
{
	unsigned count = 0;

	for (uint32_t object = OBJECT_ADDRESS(4); object < OBJECT_ADDRESS(50); object += 0x50u)
	{
		const goon *g = goon_of(object);

		if (OBJECT(object)->flags != 0u && (OBJECT(object)->kind & 0x7Fu) == GOON_KIND && g->hat == 0u && !animal(g->type))
			count++;
	}
	return count;
}

/* ---- Springfield ---- */

/* The other game's stages, chosen on the select screen (system/mod_select.c): its first, Springfield, then its
   second, Krustyland. Each is played in the turtle game's first area (its players, objects and boxes), on that
   game's own stage engine (system/mod_simpsons_stage.c: its camera, its list, its locks and waves, its end). Here
   is what is each stage's own: its floor (from its file), its things put in (mod_springfield_take), its boss (the
   wrestler), its closing scene and its tune; the backdrop is drawn by runtime/src/mod_stage.c and video.c. After
   them the turtle game's own stages follow from their first. (mod_springfield: one of them is being played.) */
int mod_springfield(void)
{
	return mod_stage_chosen() >= 1u && mod_stage_chosen() <= 9u && area == 0u;
}

/* The other game's second stage, Krustyland, is played the same way, from its own file (mod/tools/build_stage.py:
   stage2.bin): its backdrop, its enemies from its list with its locks, its floor, its tune, its things (Krustyland's
   things), its boss (the Krusty balloon), its closing scene (krusty_closing) and its cliff scene (krusty_cliff). After
   Springfield it comes next, and after it the turtle game's own stages. */
int mod_krustyland(void)
{
	return mod_stage_chosen() == 2u && area == 0u;
}

/* ... as its third stage, the cemetery: its first part, the forest, or its second, the cemetery itself */
int mod_forest(void)
{
	return mod_stage_chosen() == 3u && area == 0u;
}

int mod_cemetery(void)
{
	return mod_stage_chosen() == 4u && area == 0u;
}

/* ... and its fourth stage, Moe's Tavern (stage5.bin) */
int mod_moes(void)
{
	return mod_stage_chosen() == 5u && area == 0u;
}

/* ... and its fifth stage, Springfield Butte (stage6.bin) */
int mod_butte(void)
{
	return mod_stage_chosen() == 6u && area == 0u;
}

/* ... and its sixth, Dreamland (stage7.bin) */
int mod_dreamland(void)
{
	return mod_stage_chosen() == 7u && area == 0u;
}

/* ... and its seventh, Channel 6 (stage8.bin) */
int mod_channel6(void)
{
	return mod_stage_chosen() == 8u && area == 0u;
}

/* ... and its eighth and last, the Springfield Nuclear Power Plant (stage9.bin: so far its backdrop, its floor and
   its camera alone) */
int mod_power_plant(void)
{
	return mod_stage_chosen() == 9u && area == 0u;
}

/* a stage whose floor has raised parts that everything stands on (its floor map's cells' heights): Springfield
   Butte's ledges, Channel 6's stages and boss's platform */
int mod_raised_floors(void)
{
	return mod_butte() || mod_channel6();
}

/* The stage's floor, as that game's (its file's 'FLR1': mod/tools/build_stage.py, from its map's blocks' floor
   patterns): its map's 16 rows of 8 pixels from the line 128 down are the floor map's rows 16 to 31 (the turtle
   game's floor map puts the screen's foot in its last row), and the rows above them walls. A cell of that game's is
   a wall, or floor at a height in eights. The turtle game's floor map has a floor at a height where it is seen: a
   thing standing on it reads the cell as many rows up as its floor is high (stage/floor_map.c). So a raised floor
   (Springfield's restaurant's awning and the arcade's canopy, 80 and 88 up; Krustyland's ticket booths' counters,
   32) is a wall where it stands, which stops a walker, and floor that many rows up, where one that has
   jumped onto it stands (system/mod_simpsons_stage.c, mod_simpsons_floor_rule, lets a player onto it, as that
   game does, only from as high as it is). The floor map is a ring of 64 columns of 8 pixels that goes round with
   the scroll, so it is written again each frame, for the stage's part each column is at (the stage's backdrop
   starts 26 before the layer's own). */
void mod_springfield_floor(void)
{
	const int layer = (int)(LAYER(LAYER_B)->x >> 8);

	if (!mod_springfield())
		return;
	for (int column = 0; column < 64; column++)
	{
		const int place = layer - 96 + (((8 * column - (layer - 96)) % 512) + 512) % 512;

		if (mod_stage_floor((place - 26) / 8, 0) < 0)
			continue;
		for (int row = 0; row < 16; row++)
			FLOOR_MAP_CELL(floor_map_ADDRESS + (uint32_t)row * 64u + (uint32_t)column)->cell = 0xFFu;
		for (int row = 0; row < 16; row++)
			FLOOR_MAP_CELL(floor_map_ADDRESS + (uint32_t)(16 + row) * 64u + (uint32_t)column)->cell =
				mod_stage_floor((place - 26) / 8, row) == 0 ? 0x01u : 0xFFu;
		for (int row = 0; row < 16; row++)          /* (the raised floors, where they are seen) */
		{
			const int floor = mod_stage_floor((place - 26) / 8, row), seen = 16 + row - floor;

			if (floor > 0 && floor != 0xFF && seen >= 0
				&& FLOOR_MAP_CELL(floor_map_ADDRESS + (uint32_t)seen * 64u + (uint32_t)column)->cell == 0xFFu)
				FLOOR_MAP_CELL(floor_map_ADDRESS + (uint32_t)seen * 64u + (uint32_t)column)->cell = 0x01u;
		}
	}
}

/* The raised floors' bases, where they stand on the floor map, for one thing that is 'height' high: open (floor) to
   it where it is as high as they are, so that it moves over them; walls where it is not (and to every other thing:
   'height' 0) (system/mod_simpsons_stage.c, around the turtle game's collision of a player). */
void mod_springfield_bases(unsigned height)
{
	const int layer = (int)(LAYER(LAYER_B)->x >> 8);

	if (!mod_springfield())
		return;
	for (int column = 0; column < 64; column++)
	{
		const int place = layer - 96 + (((8 * column - (layer - 96)) % 512) + 512) % 512;

		for (int row = 0; row < 16; row++)
		{
			const int floor = mod_stage_floor((place - 26) / 8, row);

			if (floor > 0 && floor != 0xFF)
				FLOOR_MAP_CELL(floor_map_ADDRESS + (uint32_t)(16 + row) * 64u + (uint32_t)column)->cell =
					(unsigned)(8 * floor) <= height ? 0x01u : 0xFFu;
		}
	}
}

static unsigned springfield_enemies(void)
{
	unsigned count = 0;

	for (uint32_t object = OBJECT_ADDRESS(4); object < OBJECT_ADDRESS(60); object += 0x50u)
	{
		const goon *g = goon_of(object);

		if (OBJECT(object)->flags != 0u && (OBJECT(object)->kind & 0x7Fu) == GOON_KIND && g->hat == 0u && !animal(g->type)
			&& !(g->type == 51u && g->step < 5u)        /* (a teacup goon still on its ride is not about) */
			&& g->type != MC_TYPE)          /* (nor a Marge cloud: that game counts it in none of them, its class FF) */
			count++;
	}
	return count;
}

/* One of that game's put where its list says: an object of the first group, as a Foot soldier is spawned
   (objects/spawns.c), at a place on the screen (an object's is its own less the spawns' scroll, plus 1A0 across and
   100 in depth) and a height, with its way in, that way's number and its flags for its start (enter) */
static uint32_t springfield_put(unsigned type, int screen_x, int depth, unsigned height, unsigned way, unsigned number, unsigned flags)
{
	uint32_t object = 0, free = 0;
	unsigned n;

	if (mod_goon_block_of(type) == 0u)
		return 0u;
	take_free_object_in_group(0u, &object, &free);
	if (!free)
		return 0u;
	n = ((object - OBJECT_ADDRESS(0)) / 0x50u) & 63u;
	memset(OBJECT(object), 0, 0x50u);
	OBJECT(object)->flags = 1u;
	OBJECT(object)->kind = GOON_KIND;
	OBJECT(object)->routine = ENTER;
	OBJECT(object)->parameter = (uint8_t)type;
	OBJECT(object)->x = (uint32_t)((spawn_x & ~0xFFu) + (uint32_t)((screen_x - 0x1A0) * 256));
	OBJECT(object)->y = (uint32_t)((spawn_y & ~0xFFu) + (uint32_t)((depth - 0x100) * 256));
	OBJECT(object)->height = (uint16_t)(height << 8);
	goon_of(object)->hat = 0u;
	g_put_way[n] = (uint8_t)(way + 1u);
	g_put_number[n] = (uint8_t)number;
	g_put_flags[n] = (uint8_t)flags;
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "goon %u frame %llu comes in on the other game's stage (type %u, way %u, at %d, %d)\n", n,
			(unsigned long long)tmnt_board.frame, type, way, screen_x, depth);
	return object;
}

/* The stage's length: that game's screen scrolls to 1359 across its stage (its camera's record), further than the
   first area's first part goes, so that part's end and its layers' limits are Springfield's here (the area's back
   layer starts 32 across); after it the area has no other part: it is over, as the area's own last part is. */
#define SPRINGFIELD_END ((1359u + 32u) << 8)
/* (Krustyland's screen scrolls to 1871 across its stage: its camera's record, stage_slots[1]) */
#define KRUSTYLAND_END ((1871u + 32u) << 8)

static uint32_t stage_end(void)
{
	/* (where the camera is, at most where its record goes furthest: the third stage's parts and the fourth, whose
	   closing scenes may have pushed it back (Moe's Tavern's walks the players left); and Springfield and Krustyland,
	   at most their ends, whose players may have walked it back from there once the boss was in, before their
	   controls were cut: else the screen never comes to its end, and the stage never ends) */
	const int most = mod_forest() || mod_cemetery() || mod_moes() || mod_butte() || mod_dreamland() || mod_channel6()
		|| mod_power_plant() ? mod_simpsons_camera_most() : (int)((mod_krustyland() ? KRUSTYLAND_END : SPRINGFIELD_END) >> 8) - 32;

	return (uint32_t)((mod_simpsons_camera_x() < most ? mod_simpsons_camera_x() : most) + 32) << 8;
}

uint32_t mod_scroll_end(uint32_t end)
{
	/* (Springfield's ends once its boss is beaten: until then its part goes on, its screen at the stage's end;
	   Krustyland's, which has no boss yet, at its end) */
	return !mod_springfield() ? end : mod_simpsons_stage_done() ? stage_end() : 0xFFFFFFFFu;
}

unsigned mod_scroll_mode(unsigned mode)
{
	return mod_springfield() && scroll_segment != 0u ? 0u : mode;
}

/* A thing of the stage's that is only seen (a door, a lamp post, the parked car, someone standing about): an object
   of the fourth group that shows one animation of the block of them (type 45), where the stage has it, and is
   gone once the screen has scrolled past it, or once the scroll reaches where its door opens ('gone', 0: never). */
static uint32_t springfield_prop(unsigned which, int screen_x, int depth, unsigned height, unsigned gone)
{
	return springfield_prop_doing(which, screen_x, depth, height, gone, 0u, 0u);
}

/* ... and one that does something (mod/tools/build_stage.py: 1 a door that opens, 2 a gate that breaks, 3 one who
   walks in, 4 one who runs off, 5 the tree that drops food, 6 one who walks in and drops its food), with its other
   look's number */
static uint32_t springfield_prop_doing(unsigned which, int screen_x, int depth, unsigned height, unsigned gone, unsigned doing,
	unsigned other)
{
	uint32_t object = 0, free = 0;
	goon *p;

	if (mod_goon_block_of(45u) == 0u || which >= DATA32(mod_goon_block_of(45u)))
		return 0u;
	take_free_object_in_group(3u, &object, &free);
	if (!free)
		take_free_object_in_group(1u, &object, &free);
	if (!free)
		return 0u;
	memset(OBJECT(object), 0, 0x50u);
	p = goon_of(object);
	memset(p, 0, sizeof(*p));
	p->hat = 11u;
	p->type = 45u;
	p->target = NOBODY;
	p->animation = 0xFFu;
	p->seen = tmnt_board.frame + 1u;
	p->lying = (uint16_t)gone;
	p->timer = 4u;
	p->variant = (uint8_t)doing;
	p->paces = (uint8_t)other;
	p->bob = (uint8_t)which;        /* (its own look: a door's shut) */
	p->sweep_way = (uint8_t)which;  /* (its look now) */
	p->life = doing == 5u ? players_all() : 1u;     /* (the foods it has to drop: the tree, one a player, as that game's
	                                                   gives as many in its five blows, a leaf on the others) */
	p->step = 0u;
	OBJECT(object)->flags = 0x81u;
	OBJECT(object)->kind = GOON_KIND;
	OBJECT(object)->colour = 0xFFu;
	OBJECT(object)->depth = 4u;
	OBJECT(object)->x = (uint32_t)((spawn_x & ~0xFFu) + (uint32_t)((screen_x - 0x1A0) * 256));
	OBJECT(object)->y = (uint32_t)((spawn_y & ~0xFFu) + (uint32_t)((depth - 0x100) * 256));
	OBJECT(object)->height = (uint16_t)(height << 8);
	{
		const unsigned own = g_block;

		g_block = 45u;
		set_animation(0u, object, animation_address(which));
		g_block = own;
	}
	return object;
}

static void prop_look(uint32_t object, unsigned which)
{
	const unsigned own = g_block;

	if (which >= DATA32(mod_goon_block_of(45u)))
		return;
	goon_of(object)->sweep_way = (uint8_t)which;    /* (its look now: it goes round, run_prop) */
	g_block = 45u;
	set_animation(0u, object, animation_address(which));
	g_block = own;
}

/* how many enemies a door lets out, by the players in the game */
static unsigned door_let_out(const goon *p)
{
	const unsigned seats = players() > 0u ? (players() < 4u ? players() : 4u) : 1u;

	return (p->kept >> (2u * (seats - 1u))) & 3u;
}

/* the tree shaken from above (a bird landing on it or leaving it) for 12 frames; as there, a leaf falls off it
   (shaking_scenery_drop_bit: from 80 up, its look its record's players) */
static void shake_tree(uint32_t tree)
{
	if (tree == 0u)
		return;
	if (goon_of(tree)->shown == 0u)
		goon_of(tree)->shown = 12u;
	springfield_prop_doing(goon_of(tree)->kept, (int16_t)OBJECT(tree)->screen_x, (int16_t)OBJECT(tree)->screen_y - 2,
		OBJECT(tree)->height_whole + 80u, 0u, 12u, 0u);
}

/* A door striking as it swings open (its look's box: mod/tools/mapping.py, STAGE1_PROP_STRIKES), as that game's do:
   a blow of a bar, which knocks a player down (the turtle's reaction 4) or makes it flinch (0); or no more */
static void door_strikes(uint32_t object, bool on, bool knocks)
{
	if (!on)
	{
		OBJECT(object)->flags &= (uint8_t)~0x0Cu;
		return;
	}
	OBJECT(object)->flags |= 0x04u;
	OBJECT(object)->attack = knocks ? 4u : 0u;
	OBJECT(object)->damage = 0x102u;
}

/* a look's frames once round */
static unsigned prop_time(unsigned which)
{
	const unsigned own = g_block;
	unsigned time;

	if (which >= DATA32(mod_goon_block_of(45u)))
		return 1u;
	g_block = 45u;
	time = time_of(which);
	g_block = own;
	return time != 0u ? time : 1u;
}

/* a look that goes round there: again from its start once it is over */
static void prop_round(uint32_t object, unsigned which)
{
	if (OBJECT(object)->frame_time == 0u)
		prop_look(object, which);
}

static void run_prop(uint32_t object, goon *p)
{
	const int scroll = (int)(LAYER(LAYER_B)->x >> 8) - 32;

	if (p->timer != 0u)             /* (its place on the screen is not known in its first frames) */
	{
		if (--p->timer == 0u)
		{
			if (p->variant == 3u || p->variant == 6u || p->variant == 10u)  /* (one who walks in: from 64 to the right of
			                                                                   where it stops) */
			{
				p->lying = (uint16_t)(OBJECT(object)->x >> 8);  /* (the woman's place, which she keeps near) */
				OBJECT(object)->x += 64u << 8;
				OBJECT(object)->x_speed = -0x100;
				p->stay = 0x40u;
				OBJECT(object)->flags |= 0x40u;
			}
			if (p->variant == 13u)      /* (a man in a hat: from the screen's side, at his speed, for his frames) */
			{
				OBJECT(object)->x_speed = (int16_t)-(int)p->lying;
				p->stay = p->kept;
				OBJECT(object)->flags |= 0x40u;
			}
			if (p->variant == 5u || p->variant == 6u || p->variant == 11u)  /* (one that can be hit) */
			{
				OBJECT(object)->flags |= 2u;
				OBJECT(object)->health_bars = 0x40u;
				OBJECT(object)->health = 0x10u;
			}
		}
		return;
	}
	if (!mod_springfield() || (int16_t)OBJECT(object)->screen_x < MOD_SCREEN_LEFT - 0xA0 || (int16_t)OBJECT(object)->screen_x > MOD_SCREEN_RIGHT + 0xC0)
	{
		p->hat = 0u;
		remove_object(object);
		return;
	}
	if ((OBJECT(object)->flags & 0x0Cu) == 0x0Cu)  /* (a door's blow has landed: it can land on another too) */
	{
		OBJECT(object)->flags &= (uint8_t)~0x08u;
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "frame %llu: a door's swing hits (knocks down %u)\n", (unsigned long long)tmnt_board.frame,
				OBJECT(object)->attack == 4u);
	}
	if (OBJECT(object)->routine == 4u)      /* (hit: the tree shakes and drops a food, the girl drops hers) */
	{
		OBJECT(object)->routine = 0u;
		OBJECT(object)->health_bars = 0x40u;
		OBJECT(object)->health = 0x10u;
		OBJECT(object)->flags &= (uint8_t)~0xEu;
		if (p->variant == 13u)          /* (a man in a hat: he flinches, as there with its sound 6300, then walks off) */
		{
			effect(0x6300u, 0xA8u);
			prop_look(object, p->paces + 2u);
			p->stay = (uint16_t)prop_time(p->paces + 2u);
			OBJECT(object)->x_speed = 0;
			p->step = 3u;
			return;
		}
		effect(MOD_SOUND_HIT, 0xA8u);
		if (p->variant == 11u)          /* (the restaurant's door: it calls its owner over) */
		{
			if (p->step == 0u)
			{
				p->step = 1u;
				g_door_called = object;
				if (getenv("TMNT_GOONS_LOG"))
					fprintf(stderr, "frame %llu: the restaurant door is hit, and calls its owner\n", (unsigned long long)tmnt_board.frame);
			}
			return;
		}
		if (p->life != 0u && p->variant == 5u)  /* (the tree: an apple a blow, as many as the players) */
		{
			p->life--;
			mod_food_jumps_out_as(object, 0u);
		}
		else if (p->life != 0u)
		{
			p->life--;
			mod_food_jumps_out(object);
		}
		p->shown = 12u;                 /* (it shakes for 12 frames, out of the blows' reach) */
		p->front = p->life != 0u;       /* (and can be hit again after, while it has food) */
		return;
	}
	if (p->shown != 0u && p->shown < 255u && (p->variant == 5u || p->variant == 6u))
	{
		OBJECT(object)->x += (p->shown & 2u) ? 0x200u : (uint32_t)-0x200;
		if (--p->shown == 0u && p->front)
			OBJECT(object)->flags |= 2u;
	}
	switch (p->variant)
	{
	case 1:                 /* (a door: it opens at its scroll, and stays open) */
	case 2:                 /* (a gate: it breaks at its scroll, and is gone) */
		if (p->step == 0u && p->lying != 0u && scroll >= (int)p->lying)
		{
			prop_look(object, p->paces);
			p->stay = p->variant == 1u ? 16u : 24u;
			p->step = 1u;
			if (p->variant == 2u)
				effect(0x2200u, 0u);
		}
		else if (p->step == 1u && --p->stay == 0u)
		{
			if (p->variant == 2u)
			{
				p->hat = 0u;
				remove_object(object);
				return;
			}
			prop_look(object, p->paces + 1u);
			p->step = 2u;
		}
		break;
	case 3:                 /* (walking in) */
	case 6:
		if (p->stay != 0u)
		{
			OBJECT(object)->x += (uint32_t)(int32_t)OBJECT(object)->x_speed;
			if (--p->stay == 0u)
				OBJECT(object)->x_speed = 0;
		}
		break;
	/* The boy in sunglasses (that game's kid_in_sunglasses, type 2A): at the scroll 288 he runs right (2 a frame, his
	   look running) for 44 frames; turns away (his own look), 1.25 across and 0.83 to the front a frame (heading E8 at
	   30 there), until he is off the pavement's raised strip; walks right and back 12 (1.25 and 0.5); stops facing left (his look
	   stopped) 64; walks left 16 (2), dashes left 24 (5, his look dashing), stops 64, and walks off to the left. */
	case 4:
		{
			static const struct { int16_t x, y; uint8_t look, frames, left; } k_boy[] = {
				{ 0x200, 0, 0, 44, 0 }, { 0x13F, -0xD5, 0xFF, 64, 0 }, { 0x140, 0x80, 0, 12, 0 }, { 0, 0, 1, 64, 1 },
				{ -0x200, 0, 0, 16, 1 }, { -0x500, 0, 2, 24, 1 }, { 0, 0, 1, 64, 1 }, { -0x200, 0, 0, 0, 1 } };

			if (p->step == 0u)
			{
				if (p->lying == 0u || scroll < (int)p->lying)
					break;
				p->step = 1u;
				p->stay = 1u;
			}
			/* (turned away, he goes on until he is off the pavement's raised strip: at most 64 frames) */
			if (p->step == 3u && p->stay > 1u)
			{
				read_floor_cells_on_screen(object);
				if (floor_cell != 0xFFu)
					p->stay = 1u;
			}
			if (p->stay != 0u && --p->stay == 0u && p->step <= sizeof(k_boy) / sizeof(k_boy[0]))
			{
				const unsigned at = p->step - 1u;

				prop_look(object, k_boy[at].look == 0xFFu ? p->bob : p->paces + k_boy[at].look);
				OBJECT(object)->flags = (uint8_t)((OBJECT(object)->flags & ~0x40u) | (k_boy[at].left ? 0x40u : 0u));
				OBJECT(object)->x_speed = k_boy[at].x;
				OBJECT(object)->y_speed = k_boy[at].y;
				p->stay = k_boy[at].frames;
				p->step++;
			}
			OBJECT(object)->x += (uint32_t)(int32_t)OBJECT(object)->x_speed;
			OBJECT(object)->y += (uint32_t)(int32_t)OBJECT(object)->y_speed;
		}
		break;
	/* A bystander (that game's bystander, type 29): once the police car stops (the scroll 672) it is startled (its
	   look 'other'), and when that is over flees to the left at 2 a frame (its record's other look). */
	case 9:
		if (p->step == 0u && p->lying != 0u && scroll >= (int)p->lying)
		{
			prop_look(object, p->paces);
			p->stay = (uint16_t)prop_time(p->paces);        /* (once round) */
			p->step = 1u;
		}
		else if (p->step == 1u && --p->stay == 0u)
		{
			prop_look(object, p->kept);
			OBJECT(object)->flags |= 0x40u;
			p->step = 2u;
			if (getenv("TMNT_GOONS_LOG"))
				fprintf(stderr, "frame %llu: a bystander flees\n", (unsigned long long)tmnt_board.frame);
		}
		else if (p->step == 2u)
			OBJECT(object)->x -= 0x200u;
		break;
	/* The woman in the apron (that game's woman_in_apron, type 08): she walks in (64 frames), stands (her look
	   'other') 32 frames, and wanders: she walks (her own look) left or right by chance, or back towards her place
	   once she is 48 from it, 1 a frame for 16 to 79 frames, and stands 32 again. Her restaurant's door hit, she runs
	   to it (4 a frame), steps into the doorway as it swings open (8 frames), stands there 32, and steps back out. */
	case 10:
		{
			const uint32_t door = g_door_called;

			if (door != 0u && p->step <= 2u && (OBJECT(door)->kind & 0x7Fu) == GOON_KIND && goon_of(door)->hat == 11u)
			{
				OBJECT(object)->x_speed = OBJECT(door)->x > OBJECT(object)->x ? 0x400 : -0x400;
				face(object, OBJECT(object)->x_speed);
				prop_look(object, p->bob);
				p->its_hat = door;
				g_door_called = 0u;
				p->step = 3u;
			}
			switch (p->step)
			{
			case 0:                 /* (walking in) */
				OBJECT(object)->x += (uint32_t)(int32_t)OBJECT(object)->x_speed;
				if (--p->stay == 0u)
				{
					OBJECT(object)->x_speed = 0;
					prop_look(object, p->paces);
					p->stay = 32u;
					p->step = 1u;
				}
				break;
			case 1:                 /* (standing) */
				if (--p->stay == 0u)
				{
					const int away = (int)(OBJECT(object)->x >> 8) - (int)p->lying;

					p->stay = (uint16_t)((roll(object) & 0x3Fu) + 0x10u);
					OBJECT(object)->x_speed = away > 48 ? -0x100 : away < -48 ? 0x100 : (roll(object) & 0x80u) ? 0x100 : -0x100;
					face(object, OBJECT(object)->x_speed);
					prop_look(object, p->bob);
					p->step = 2u;
				}
				break;
			case 2:                 /* (walking about) */
				OBJECT(object)->x += (uint32_t)(int32_t)OBJECT(object)->x_speed;
				if (--p->stay == 0u)
				{
					OBJECT(object)->x_speed = 0;
					prop_look(object, p->paces);
					p->stay = 32u;
					p->step = 1u;
				}
				break;
			case 3:                 /* (running to her door) */
				{
					const uint32_t at = p->its_hat;
					const int apart = (int)(OBJECT(at)->x >> 8) - (int)(OBJECT(object)->x >> 8);

					OBJECT(object)->x += (uint32_t)(int32_t)OBJECT(object)->x_speed;
					if (apart < 4 && apart > -4)
					{
						OBJECT(object)->x_speed = 0;
						if ((OBJECT(at)->kind & 0x7Fu) == GOON_KIND && goon_of(at)->hat == 11u && goon_of(at)->variant == 11u)
						{
							goon_of(at)->step = 2u;         /* (she works it) */
							if (getenv("TMNT_GOONS_LOG"))
								fprintf(stderr, "frame %llu: the owner opens the restaurant door\n", (unsigned long long)tmnt_board.frame);
						}
						p->stay = 8u;
						p->step = 4u;
					}
				}
				break;
			case 4:                 /* (behind it) */
				OBJECT(object)->y += 0x100u;
				if (--p->stay == 0u)
				{
					prop_look(object, p->paces);
					p->stay = 32u;
					p->step = 5u;
				}
				break;
			case 5:
				if (--p->stay == 0u)
				{
					prop_look(object, p->bob);
					p->stay = 8u;
					p->step = 6u;
				}
				break;
			case 6:                 /* (back out) */
				OBJECT(object)->y -= 0x100u;
				if (--p->stay == 0u)
				{
					prop_look(object, p->paces);
					p->stay = 1u;
					p->step = 1u;
				}
				break;
			}
		}
		break;
	/* Her restaurant's door (that game's woman_in_apron_device, type 26): hit, it calls her over (above); as she comes
	   to it it swings open (its look 'other', with its sound) once, and 32 frames after shuts (the next look, then its
	   own), and 64 frames later can be hit again. Its swing strikes whoever is in front of it, and every other one
	   knocks down (door_strikes). */
	case 11:
		if (p->step == 2u)
		{
			prop_look(object, p->paces);
			effect(0x6000u, 0u);
			door_strikes(object, true, (++p->swings & 1u) != 0u);  /* (every swing hits, every other knocks down) */
			p->stay = (uint16_t)prop_time(p->paces);        /* (once round) */
			p->step = 3u;
		}
		else if (p->step == 3u && --p->stay == 0u)
		{
			door_strikes(object, false, false);
			prop_look(object, p->bob);
			p->stay = 32u;
			p->step = 4u;
		}
		else if (p->step == 4u && --p->stay == 0u)
		{
			prop_look(object, p->paces + 1u);
			p->stay = 64u;
			p->step = 5u;
		}
		else if (p->step == 5u && (--p->stay == 0u || (p->stay < 62u && OBJECT(object)->frame_time == 0u)))
		{
			prop_look(object, p->bob);
			p->stay = 64u;
			p->step = 6u;
		}
		else if (p->step == 6u && --p->stay == 0u)
		{
			OBJECT(object)->flags |= 2u;
			p->step = 0u;
		}
		break;
	/* The arcade's doors (that game's car_doors, type 12, saloon doors): 44 frames after their scroll they rattle
	   (their look 0A, going round, 16 frames, with its sound) and swing shut (0B, then their look shut); 32 frames
	   later they shake 8 and their enemies burst through (their own records); 54 frames after, the doors swing
	   (0C, going round, with its sound) 16 frames an enemy let out, settle (0D) shut, and shake again. */
	case 7:
		switch (p->step)
		{
		case 0:
			if (p->lying != 0u && scroll >= (int)p->lying)
			{
				p->stay = 44u;
				p->step = 1u;
			}
			break;
		case 1:
			if (--p->stay == 0u)
			{
				prop_look(object, p->paces);
				effect(0x6000u, 0u);
				p->stay = 16u;
				p->step = 2u;
			}
			break;
		case 2:
			prop_round(object, p->paces);
			if (--p->stay == 0u)
			{
				prop_look(object, p->paces + 1u);
				p->stay = 64u;  /* (at most, for its animation) */
				p->step = 3u;
			}
			break;
		case 3:
			if (--p->stay == 0u || (p->stay < 62u && OBJECT(object)->frame_time == 0u))
			{
				prop_look(object, p->bob);
				p->stay = 32u;
				p->step = 4u;
			}
			break;
		case 4:
			if (p->stay > 24u)
				OBJECT(object)->height ^= 0x100u;       /* (shaking, a pixel up and down, its first 8) */
			if (--p->stay == 0u)
			{
				p->stay = 54u;
				p->step = 5u;
			}
			break;
		case 5:
			if (--p->stay == 0u)
			{
				prop_look(object, p->paces + 2u);
				effect(0x6000u, 0u);
				p->stay = (uint16_t)(16u * door_let_out(p));
				if (p->stay == 0u)
					p->stay = 1u;
				p->step = 6u;
			}
			break;
		case 6:
			prop_round(object, p->paces + 2u);
			if (--p->stay == 0u)
			{
				prop_look(object, p->paces + 3u);
				p->stay = 64u;
				p->step = 7u;
			}
			break;
		case 7:
			if (--p->stay == 0u || (p->stay < 62u && OBJECT(object)->frame_time == 0u))
			{
				prop_look(object, p->bob);
				p->stay = 8u;
				p->step = 8u;
			}
			break;
		case 8:
			OBJECT(object)->height ^= 0x100u;
			if (--p->stay == 0u)
				p->step = 9u;
			break;
		}
		break;
	/* The shop's door (that game's door_kind_0f, type 0C): at its scroll it swings open (its look 0F, going round,
	   with its sound), knocking down whoever it hits; once its animation has gone round it lets its enemies out
	   (their own records), and 16 frames an enemy let out later, 24 if none, it swings shut (10, then its look
	   shut). */
	case 8:
		if (p->step == 0u && p->lying != 0u && scroll >= (int)p->lying)
		{
			prop_look(object, p->paces);
			effect(0x6000u, 0u);
			door_strikes(object, true, true);               /* (swinging open, it knocks down whom it hits) */
			p->stay = (uint16_t)prop_time(p->paces);        /* (once round) */
			p->step = 1u;
		}
		else if (p->step == 1u && --p->stay == 0u)
		{
			door_strikes(object, false, false);
			p->stay = door_let_out(p) != 0u ? (uint16_t)(16u * door_let_out(p)) : 24u;
			p->step = 2u;
		}
		else if (p->step == 2u)
		{
			prop_round(object, p->paces);
			if (--p->stay == 0u)
			{
				prop_look(object, p->paces + 1u);
				p->stay = 64u;
				p->step = 3u;
			}
		}
		else if (p->step == 3u && (--p->stay == 0u || (p->stay < 62u && OBJECT(object)->frame_time == 0u)))
		{
			prop_look(object, p->bob);
			p->step = 4u;
		}
		break;
	/* One of the two men in hats (that game's police_car_update, type E9, kinds C4 and C3 as its arrivals give them:
	   the cemetery's gangsters' looks): he walks in from the screen's side (his look walking, its 'way'), left at his
	   speed for his frames, as there holding none of the scroll here; arrives (his look 'level', the next taunting,
	   the one after hurt); taunts 128 frames, and walks off to the right at 2 a frame. From his arrival a player's blow
	   makes him flinch (his look hurt), and then he walks off. */
	case 13:
		switch (p->step)
		{
		case 0:                 /* (walking in) */
			if (p->stay != 0u)
			{
				OBJECT(object)->x += (uint32_t)(int32_t)OBJECT(object)->x_speed;
				if (--p->stay != 0u)
					break;
			}
			OBJECT(object)->x_speed = 0;
			prop_look(object, p->paces);
			p->stay = (uint16_t)prop_time(p->paces);
			p->step = 1u;
			OBJECT(object)->flags |= 2u;    /* (from now on he can be hit) */
			OBJECT(object)->health_bars = 0x40u;
			OBJECT(object)->health = 0x10u;
			break;
		case 1:                 /* (arriving) */
			if (--p->stay == 0u)
			{
				prop_look(object, p->paces + 1u);
				p->stay = 128u;
				p->step = 2u;
			}
			break;
		case 2:                 /* (taunting) */
		case 3:                 /* (hurt) */
			if (--p->stay == 0u)
			{
				OBJECT(object)->flags &= (uint8_t)~0x4Eu;   /* (facing right, and no more to be hit) */
				prop_look(object, p->bob);
				OBJECT(object)->x_speed = 0x200;
				p->step = 4u;
				if (getenv("TMNT_GOONS_LOG"))
					fprintf(stderr, "frame %llu: a man in a hat walks off\n", (unsigned long long)tmnt_board.frame);
			}
			break;
		default:                /* (walking off: gone once off the screen) */
			OBJECT(object)->x += (uint32_t)(int32_t)OBJECT(object)->x_speed;
			break;
		}
		break;
	/* A cloud (that game's looping_scenery, type 25): it comes in from that game's x 1A0 on the screen and goes left at
	   its speed ('lying', 256ths of a pixel a frame) as well as with the scroll; 32 left of the screen's side it comes
	   round again 512 further right (that game's x 0000 to 01FF; on a wider screen, as far past its sides). */
	case 14:
		{
			const int low = MOD_SCREEN_LEFT - 0x40, span = MOD_SCREEN_RIGHT - MOD_SCREEN_LEFT + 0xC0;

			if (p->step == 0u)
			{
				OBJECT(object)->x += (uint32_t)((0x1A0 + 0x20 - (int16_t)OBJECT(object)->screen_x) * 256);
				p->step = 1u;
				break;
			}
			OBJECT(object)->x -= p->lying;
			if ((int16_t)OBJECT(object)->screen_x < low)
				OBJECT(object)->x += (uint32_t)(span * 256);
		}
		break;
	/* The shutter (that game's rising_scenery, type 16): once the scroll is at its place ('lying') it rises, 2 a frame
	   with its sound, for 64 frames, behind the scenery's front, and is gone. */
	case 15:
		if (p->step == 0u && p->lying != 0u && scroll >= (int)p->lying)
		{
			effect(0x4600u, 0u);
			p->front = 2u;
			p->stay = 64u;
			p->step = 1u;
		}
		else if (p->step == 1u)
		{
			OBJECT(object)->height = (uint16_t)(OBJECT(object)->height + 0x200u);
			if (--p->stay == 0u)
			{
				if (getenv("TMNT_GOONS_LOG"))
					fprintf(stderr, "frame %llu: the shutter has risen\n", (unsigned long long)tmnt_board.frame);
				p->hat = 0u;
				remove_object(object);
				return;
			}
		}
		break;
	/* A leaf off the tree (that game's shaken_bit): it drifts down, 1 a frame and an eighth across, for 32 frames
	   or until it is 16 above the ground, and is gone. */
	case 12:
		if (p->step == 0u)
		{
			p->stay = 32u;
			p->step = 1u;
		}
		OBJECT(object)->x += 0x20u;
		OBJECT(object)->height = (uint16_t)(OBJECT(object)->height - 0x100u);
		if (--p->stay == 0u || OBJECT(object)->height_whole < 16u)
		{
			p->hat = 0u;
			remove_object(object);
			return;
		}
		break;
	case 5:                 /* (the tree: its three bluebirds, unseen until it is on the screen) */
		if (p->step == 0u)
		{
			p->step = 1u;
			tree_birds(object);
		}
		break;
	default:                /* (only seen: gone once the scroll is past where it is gone, if it is) */
		if (p->lying != 0u && scroll >= (int)p->lying)
		{
			p->hat = 0u;
			remove_object(object);
			return;
		}
		break;
	}
	/* (its look over, it goes round again, as most of them do there: those that go on to another are seen to above) */
	if (OBJECT(object)->frame_time == 0u)
		prop_look(object, p->sweep_way);
}

/* The stage's title, as that game's card says it, in place of the turtle game's first stage's: two lines of the
   fixed layer, taken off again when the title's time is up (mod_goon_frame). */
static uint64_t g_title_until;

/* a line of the other game's stages' text, 20 cells across the middle of the fixed layer's row: in that game's font
   (runtime/src/mod_hud.c, mod_text_line), its cells of the turtle game's blank; without that font's data, in the
   turtle game's letters (which have no apostrophe: left out) */
#define TITLE_COLOUR    0u              /* (the panels' colour row it is drawn in) */

static void springfield_line(unsigned row, const char *text)
{
	const size_t length = strlen(text);
	const bool own_font = mod_hud() && mod_hud()->font;
	uint32_t place = TILE_RAM + 2u * (row * 64u + 13u + (40u - 20u) / 2u);

	for (size_t at = 0; at < 20u; at++, place += 2u)
	{
		const char character = !own_font && at >= (20u - length) / 2u && at < (20u - length) / 2u + length
			? text[at - (20u - length) / 2u] : ' ';

		io_write8(place, 0u);
		io_write8(place + 1u, character == ' ' || character == '\'' ? 0x10u : (uint8_t)(character - 0x30));
	}
	mod_text_line(row, 13u + (40u - 20u) / 2u + (20u - (unsigned)length) / 2u, own_font ? text : "", TITLE_COLOUR);
}

void mod_springfield_title(void)
{
	if (mod_cemetery())
		return;         /* (the third stage's second part: none, as there) */
	springfield_line(13u, mod_power_plant() ? "STAGE 8" : mod_channel6() ? "STAGE 7" : mod_dreamland() ? "STAGE 6" : mod_butte() ? "STAGE 5" : mod_moes() ? "STAGE 4" : mod_forest() ? "STAGE 3" : mod_krustyland()
		? "STAGE 2" : "STAGE 1");
	springfield_line(15u, mod_power_plant() ? "NUCLEAR POWER PLANT" : mod_channel6() ? "CHANNEL 6" : mod_dreamland() ? "DREAMLAND" : mod_butte() ? "SPRINGFIELD BUTTE" : mod_moes() ? "MOE'S TAVERN" : mod_forest() ? "DISCOUNT CEMETERY"
		: mod_krustyland() ? "KRUSTYLAND" : "DOWNTOWN SPRINGFIELD");
	g_title_until = tmnt_board.frame + 0xB4u;
}

/* The stage's closing scene, as there (its scenes/stage_ends.c, stage 1's, which its notes call a police car):
   128 frames after the boss is gone (or once the players stand still, if later: src/system/mod_simpsons_stage.c), its
   tune (9600) and, below the screen's foot, the Krusty balloon that Smithers gets away in with Maggie, in three
   parts (the balloon, its basket 96 above, and its flame; STAGE1_PROPS 20 to 22); 224 frames later a sound (9500)
   and it rises up the screen, a pixel a frame (there by its height, here by its depth: the turtle game draws no
   height under the ground), its sound (4A00) every 16 frames while it is low; 448 frames after, the scene is over
   and the stage ends. */
enum { SPRING_CAR_FRONT = 20, SPRING_CAR_START_DEPTH = -208 };

/* its start, from the stage engine (Springfield's only, for now) */
/* The forest's end (that game's story actor at its end, script 20: at the camera's end its stage_cue, which lights
   the screen white with the lightning's picture for 8 frames, stage_3_forest_play, and its thunder, sound 4C00; then,
   the players there, the stage over): the flash and the thunder, then the stage ends a second and a half later */
#define FOREST_FLASH_FRAMES     8u
#define FOREST_AFTER_FRAMES     90u
static unsigned g_forest_closing;       /* (its frames since it began, plus one; 0 none) */

static void forest_closing(void)
{
	if (g_forest_closing == 0u)
		return;
	if (g_forest_closing++ == FOREST_AFTER_FRAMES)
	{
		g_forest_closing = 0u;
		if (getenv("TMNT_STAGE_LOG"))
			fprintf(stderr, "frame %llu: the forest's lightning is over\n", (unsigned long long)tmnt_board.frame);
		mod_simpsons_stage_closed();
	}
}

/* The cemetery's closing, as there (its story actor on script 58 after its boss, story_stage_3_end; each player on
   script 59): the door open, once the players stand still each of them waits 68 frames (its landing, then 42), walks
   to the place the script puts a mark at (that game's x 140 and y E0, before the doorway) for 128 frames, and then is
   drawn behind the scenery (its attributes 20) and walks off to the right at 2 a frame, through the doorway and out
   of sight behind its wall; 224 frames after it began (the actor's waits, 40 and A0) the scene is over, and there
   that game goes on into Moe's Tavern, its next step: here the stage is over. The players are steered as with their
   sticks (the stage engine, mod_closing_stick), so they walk as they do; behind the scenery as an enemy in a
   doorway is (mod_object_behind). */
#define CEM_TO_MARK     68u             /* (frames before they walk to the mark) */
#define CEM_TO_DOOR     (68u + 128u)    /* (... and before they walk off through the door) */
#define CEM_CLOSING_END 224u
static unsigned g_cem_closing;          /* (its frames since it began, plus one; 0 none) */
static uint8_t g_cem_gone;              /* (the players gone through the door: behind the scenery) */

/* the mark on the screen: across, and in depth (that game's x less 20, its y less 88) */
#define CEM_MARK_X      (0x140 + 0x20)
#define CEM_MARK_DEPTH  (0xE0 - 0x88)

unsigned mod_closing_stick(unsigned seat)
{
	const uint32_t object = SEAT_OBJECT(seat & 7u);
	int dx, dy;
	unsigned stick = 0;

	if (g_mc_on && mod_moes())      /* (Moe's Tavern's: moes_closing) */
		return mc_stick(seat);
	if (mod_power_plant())          /* (the power plant's scene between its bosses, and its closing scene) */
		return br_stick(seat) | pe_stick(seat);
	if (g_cem_closing <= CEM_TO_MARK || !mod_cemetery() || !in_play(seat))
		return 0u;
	if (g_cem_closing > CEM_TO_DOOR)
		return 2u;              /* (off to the right) */
	dx = CEM_MARK_X - (int16_t)OBJECT(object)->screen_x;
	dy = CEM_MARK_DEPTH + mod_simpsons_camera_y() - (int16_t)OBJECT(object)->screen_y;
	if (dx > 2)
		stick |= 2u;
	else if (dx < -2)
		stick |= 1u;
	if (dy > 2)
		stick |= 4u;            /* (up the screen: its depth growing) */
	else if (dy < -2)
		stick |= 8u;
	return stick;
}

/* (a player gone through the door: drawn behind the scenery) */
static bool cem_behind(uint32_t object)
{
	return g_cem_gone != 0u && mod_cemetery() && is_seat_object(object) && (g_cem_gone & (1u << seat_of(object)));
}

static void cemetery_closing(void)
{
	if (g_cem_closing == 0u)        /* (over: out of sight until the next stage) */
	{
		for (unsigned seat = 0; seat < SEATS && g_cem_gone != 0u && mod_cemetery(); seat++)
			if (g_cem_gone & (1u << seat))
				OBJECT(SEAT_OBJECT(seat))->flags &= (uint8_t)~0x80u;
		return;
	}
	if (g_cem_closing++ == CEM_TO_DOOR)
	{
		for (unsigned seat = 0; seat < SEATS; seat++)
			if (in_play(seat))
				g_cem_gone |= (uint8_t)(1u << seat);
		if (getenv("TMNT_STAGE_LOG"))
			fprintf(stderr, "frame %llu: the players go through the cemetery's door\n", (unsigned long long)tmnt_board.frame);
	}
	if (g_cem_closing > CEM_CLOSING_END)
	{
		g_cem_closing = 0u;
		for (unsigned seat = 0; seat < SEATS; seat++)        /* (out of sight until the next stage) */
			if (g_cem_gone & (1u << seat))
				OBJECT(SEAT_OBJECT(seat))->flags &= (uint8_t)~0x80u;
		if (getenv("TMNT_STAGE_LOG"))
			fprintf(stderr, "frame %llu: the cemetery's closing scene is over\n", (unsigned long long)tmnt_board.frame);
		mod_simpsons_stage_closed();
	}
}

bool mod_springfield_closing_start(void)
{
	const uint64_t since = tmnt_board.frame - g_spring_boss_gone;

	if (mod_dreamland())            /* (Dreamland's: the dream whitening, and the family waking, dreamland_closing) */
	{
		if (getenv("TMNT_NO_BOSS"))
			return false;
		dreamland_closing_start();
		return true;
	}
	if (mod_butte())               /* (Springfield Butte's: after Maggie, over the waterfall, butte_closing) */
	{
		if (getenv("TMNT_NO_BOSS"))
			return false;
		butte_closing_start();
		return true;
	}
	if (mod_channel6())             /* (Channel 6's: after Smithers to the helicopter, channel6_closing) */
	{
		if (getenv("TMNT_NO_BOSS"))
			return false;
		channel6_closing_start();
		return true;
	}
	if (mod_power_plant())          /* (the power plant's: Maggie and Mr. Burns, its end scene) */
		return plant_closing_start();
	if (mod_moes())                 /* (Moe's Tavern's: onto the platform, moes_closing) */
	{
		if (getenv("TMNT_NO_BOSS"))
			return false;
		moes_closing_start();
		return true;
	}
	if (mod_cemetery())             /* (the cemetery's: through the door, cemetery_closing) */
	{
		if (getenv("TMNT_NO_BOSS"))
			return false;
		g_cem_closing = 1u;
		g_cem_gone = 0u;
		if (getenv("TMNT_STAGE_LOG"))
			fprintf(stderr, "frame %llu: the cemetery's closing scene: through the door\n", (unsigned long long)tmnt_board.frame);
		return true;
	}

	if (mod_forest())               /* (the forest's: its lightning) */
	{
		g_forest_closing = 1u;
		mod_stage_flash((int)FOREST_FLASH_FRAMES);
		effect(0x4C00u, 0u);
		if (getenv("TMNT_STAGE_LOG"))
			fprintf(stderr, "frame %llu: the forest's lightning\n", (unsigned long long)tmnt_board.frame);
		return true;
	}

	if (mod_krustyland())           /* (Krustyland's: at once, krusty_closing) */
	{
		if (getenv("TMNT_NO_BOSS"))
			return false;
		krusty_closing_start();
		return true;
	}
	if (g_spring_boss_gone == 0u)
		return false;
	g_spring_closing = 1u;
	g_spring_close_wait = since >= 0x7Fu ? 1u : (unsigned)(0x80u - since);
	return true;
}

/* the enemies about cleared at the stage's end (clear_enemy_objects: that game's list of them) */
void mod_springfield_clear_enemies(void)
{
	for (uint32_t object = OBJECT_ADDRESS(4); object < OBJECT_ADDRESS(60); object += 0x50u)
	{
		const goon *g = goon_of(object);

		if (OBJECT(object)->flags != 0u && (((OBJECT(object)->kind & 0x7Fu) == GOON_KIND && g->hat == 0u && !animal(g->type))
			|| foot_kind(object, true)))        /* (and the turtle game's Foot soldiers, and what they throw) */
			remove_object(object);
	}
	enemies_on_screen = 0u;    /* (the game's count of the Foot soldiers of its kinds that keep one, taken off with them
	                              here: one left waiting in WIDE's side kept its area from being cleared) */
}

static void springfield_closing(void)
{
	static const uint8_t k_height[3] = { 0, 96, 0 };

	if (g_spring_closing == 0u || --g_spring_close_wait != 0u)
	{
		if (g_spring_closing == 3u)
			for (unsigned part = 0; part < 3u; part++)
				if (g_spring_car[part] != 0u && (OBJECT(g_spring_car[part])->kind & 0x7Fu) == GOON_KIND)
					OBJECT(g_spring_car[part])->y += 0x100u;
		if (g_spring_closing == 3u && (tmnt_board.frame & 0xFu) == 0u && g_spring_car[0] != 0u
			&& (int16_t)OBJECT(g_spring_car[0])->screen_y <= 0xB0 - 240 + 16)
			effect(0x4A00u, 0u);
		return;
	}
	switch (g_spring_closing)
	{
	case 1:
		mod_music(0x9600u);
		for (unsigned part = 0; part < 3u; part++)
			g_spring_car[part] = springfield_prop(SPRING_CAR_FRONT + part, 0x100, SPRING_CAR_START_DEPTH, k_height[part], 0u);
		g_spring_close_wait = 0xE0u;
		g_spring_closing = 2u;
		break;
	case 2:
		effect(0x9500u, 0u);
		g_spring_close_wait = 0x100u + 0xC0u;
		g_spring_closing = 3u;
		break;
	default:
		g_spring_closing = 0u;
		g_wrestler_beaten = true;
		mod_simpsons_stage_closed();
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "frame %llu: Springfield's closing scene is over\n", (unsigned long long)tmnt_board.frame);
		break;
	}
}

/* The players come into the stage as there (player_run: jumping in from the left): each from off the screen's left
   edge, 32 up, rising and coming down on its own place over 32 frames, with the sound of it (1601); then they are
   the players' (turtles.c: the area's entry, run_area_entry). */
enum { SPRING_JUMP_IN = 32 };
static struct { int32_t x_speed; uint8_t frames; } g_jump_in[SEATS];

void mod_springfield_jump_in_start(uint32_t object)
{
	const unsigned seat = seat_of(object) & 7u;
	const int to = (int16_t)OBJECT(object)->screen_x, from = MOD_SCREEN_LEFT - 24 - 16 * (int)seat;

	if (!mod_springfield())
		return;
	g_jump_in[seat].x_speed = (to - from) * 256 / SPRING_JUMP_IN;
	g_jump_in[seat].frames = SPRING_JUMP_IN;
	OBJECT(object)->x = (uint32_t)(from << 8);
	OBJECT(object)->screen_x = (uint16_t)from;
	OBJECT(object)->height = 32u << 8;
	OBJECT(object)->height_speed = 0x200;
	OBJECT(object)->flags &= (uint8_t)~0x40u;
	OBJECT(object)->routine = 2u;
	OBJECT(object)->state = 3u;
	turtle_set_animation(0u, object);
}

void mod_springfield_jump_in(void)
{
	bool on_the_way = false;

	if (cutscene_step == 0u)
	{
		start_area_layers();
		effect(0x1601u, 0u);
		cutscene_step = 1u;
	}
	for (unsigned seat = 0; seat < SEATS; seat++)
	{
		const uint32_t object = SEAT_OBJECT(seat);

		if ((OBJECT(object)->flags & 1u) == 0u || g_jump_in[seat].frames == 0u)
			continue;
		OBJECT(object)->x += (uint32_t)g_jump_in[seat].x_speed;
		OBJECT(object)->screen_x = (uint16_t)(OBJECT(object)->x >> 8);
		{
			const int height = (int)OBJECT(object)->height + OBJECT(object)->height_speed;

			OBJECT(object)->height = (uint16_t)(height > 0 ? height : 0);
		}
		OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed - 0x30);
		if (--g_jump_in[seat].frames == 0u || (OBJECT(object)->height == 0u && OBJECT(object)->height_speed < 0))
		{
			g_jump_in[seat].frames = 0u;
			OBJECT(object)->height = 0u;
			OBJECT(object)->height_speed = 0;
			OBJECT(object)->routine = 0u;
			OBJECT(object)->state = 0u;
			turtle_set_animation(0u, object);
		}
		else
			on_the_way = true;
	}
	if (!on_the_way)
		area_entry_done = 0xFFu;
}

/* ---- Krustyland's teacup ride and its teacup goons ----

   As there (its objects/teacup_goon_ride.c), the mod's own objects. The ride (the list's record of its type 0F) is a
   hub that is not seen, 64 right of its record, behind the floor's back over the big pond of its backdrop. Once
   fewer than two enemies are about (the camera held meanwhile) it puts in three arms, not seen, a third of a turn
   apart, 128 round it (half that in depth), each with two riders, teacup goons, half a turn apart, 64 round the arm
   (a quarter in depth). The arms go round once the ride waits for the police car's stop (the car of the list's
   records EC), a step a frame, the riders twice as fast round theirs; the riders show sitting in their cups, and
   spinning from 64 frames after the car stops. Then each rider leaps off when its arm comes round to the front (a
   rider's second only once its first has landed, and none while more are out than the players allow: 2, 3, 4, 5 for
   1 to 4), down and toward the players (up at 4 a frame, under a gravity of 0.125, 2 a frame to the front, across at
   up to 2), striking all the way; landed (6B00), it sits 64 frames and fights: it comes level with its target in
   depth, keeping 64 across from it, spins 16 frames, and charges across at 3 a frame, striking one frame in eight,
   until a side of the screen turns it back with a hop. Hit, it is knocked up and away (6300), lands (6B00) and sits
   again; beaten (6C00), its man tumbles out of the cup, lies a moment, blinks and is gone. While the ride is on the
   left of the screen it holds the camera. Once every rider is down and beaten, it puts in a last goon, 160 right of
   it and 96 to the front, and is gone. */
enum { TEACUP_TYPE = 51, TEACUP_PIECE = 12, TC_ARMS = 3, TC_RIDERS = 2 };
/* the teacup goon's animations (its block's): sitting, its walk, spinning, landed, knocked; its man flying out (two
   looks) and lying (two) */
enum { TA_SIT, TA_WALK, TA_SPIN, TA_LANDED, TA_KNOCKED, TA_MAN_FLY, TA_MAN_FLY_2, TA_MAN_LIE, TA_MAN_LIE_2 };
/* a rider's steps */
enum { TS_WAIT = 1, TS_SHOWN, TS_RIDING, TS_LEAVING, TS_LEAP, TS_SIT, TS_APPROACH, TS_PAUSE, TS_CHARGE, TS_HOP, TS_HOP_SIT,
	TS_KNOCKED, TS_KNOCKED_SIT };
/* its tables (the block's 'tables': 02FDA2 on): the riders out at once by the players, the cosines */
enum { TT_OUT = 0x00, TT_COSINES = 0xED };

static struct
{
	bool on, car_stopped;
	int x, y;                       /* the hub, on the stage's map (y the map's line its feet are on) */
	unsigned step, timer, arms, out;
	bool too_many_out;
	struct
	{
		bool on;
		uint8_t angle;
		unsigned step, timer, riders;
		struct { uint32_t object; uint8_t angle, leave_turn; } rider[TC_RIDERS];
	} arm[TC_ARMS];
} g_ride;

static uint32_t teacup_table(unsigned offset)
{
	const uint32_t block = mod_goon_block_of(TEACUP_TYPE);

	return block ? DATA32(block + 4u + 4u * DATA32(block) + 188u) + offset : 0u;
}

/* a point at 'angle' and 'radius' round a centre (orbit_offset): across, and in depth (that game's y, up the screen) */
static void teacup_orbit(uint8_t angle, unsigned radius, int *dx, int *dy)
{
	const unsigned quarter = angle & 0x3Fu;
	int x = (int)((DATA8(teacup_table(TT_COSINES + quarter)) * radius) >> 8);
	int y = (int)((DATA8(teacup_table(TT_COSINES + 0x3Fu - quarter)) * radius) >> 8);

	if (angle & 0x40u)
	{
		const int swap = y;

		y = x;
		x = swap;
	}
	if (angle & 0x80u)
		y = -y;
	if ((angle & 0xC0u) != 0u && (angle & 0xC0u) != 0xC0u)
		x = -x;
	*dx = x;
	*dy = y;
}

/* an object put at a place on the stage's map: its place on the screen, as the stage's list puts its things */
static void teacup_place(uint32_t object, int map_x, int map_y)
{
	const int screen_x = map_x - mod_simpsons_camera_x() + 96, depth = 256 - map_y + (mod_simpsons_camera_y() - 16);

	OBJECT(object)->x = (uint32_t)((spawn_x & ~0xFFu) + (uint32_t)((screen_x - 0x1A0) * 256));
	OBJECT(object)->y = (uint32_t)((spawn_y & ~0xFFu) + (uint32_t)((depth - 0x100) * 256));
}

static bool teacup_rider_of(uint32_t object, unsigned *arm, unsigned *slot)
{
	for (unsigned a = 0; a < TC_ARMS; a++)
		for (unsigned r = 0; r < TC_RIDERS; r++)
			if (g_ride.arm[a].on && g_ride.arm[a].rider[r].object == object)
			{
				*arm = a;
				*slot = r;
				return true;
			}
	return false;
}

static void teacup_log(const char *what)
{
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "frame %llu: the teacup ride %s\n", (unsigned long long)tmnt_board.frame, what);
}

/* the list's record of the ride: its hub at 'map_x' across, its feet on the map's line 'map_y' */
static void teacup_ride_start(int map_x, int map_y)
{
	memset(&g_ride, 0, sizeof(g_ride));
	if (mod_goon_block_of(TEACUP_TYPE) == 0u)
		return;
	g_ride.on = true;
	g_ride.x = map_x;
	g_ride.y = map_y;
	g_ride.step = 1u;
	teacup_log("is put in");
}

static void teacup_put_in_arms(void)
{
	uint8_t angle = 0x40u;

	g_ride.arms = 0u;
	for (unsigned a = 0; a < TC_ARMS; a++, angle = (uint8_t)(angle + 0x55u))
	{
		unsigned riders = 0;

		g_ride.arm[a].on = true;
		g_ride.arm[a].angle = angle;
		g_ride.arm[a].step = 1u;
		g_ride.arm[a].timer = 1u;
		for (unsigned r = 0; r < TC_RIDERS; r++)
		{
			const uint32_t rider = springfield_put(TEACUP_TYPE, 0x100, 0x100, 0u, 0u, 0u, 0u);

			g_ride.arm[a].rider[r].object = rider;
			g_ride.arm[a].rider[r].angle = (uint8_t)(0x40u - 0x80u * r);
			g_ride.arm[a].rider[r].leave_turn = (uint8_t)(TC_RIDERS - r);
			riders += rider != 0u;
		}
		g_ride.arm[a].riders = riders;
		g_ride.arms++;
	}
	teacup_log("puts in its arms and riders");
}

/* where an arm is, and a rider of it */
static void teacup_arm_at(unsigned a, int *x, int *y)
{
	int dx, dy;

	teacup_orbit(g_ride.arm[a].angle, 0x80u, &dx, &dy);
	*x = g_ride.x + dx;
	*y = g_ride.y - dy / 2;
}

static void teacup_rider_at(unsigned a, unsigned r, int *x, int *y)
{
	int dx, dy;

	teacup_arm_at(a, x, y);
	teacup_orbit(g_ride.arm[a].rider[r].angle, 0x40u, &dx, &dy);
	*x += dx;
	*y -= dy / 4;
}

/* each frame of Krustyland (mod_springfield_spawns): the hub's steps, its arms' and its riders' places on it */
static void teacup_ride_frame(void)
{
	const unsigned enemies = springfield_enemies(), players_counted = players() < 4u ? players() : 4u;
	const unsigned more = mod_simpsons_more_about();        /* (players 5 to 8: one more about for each) */

	if (!g_ride.on)
		return;
	switch (g_ride.step)
	{
	case 1:         /* (the camera held until fewer than two enemies are about: the arms in) */
		mod_simpsons_camera_hold(true, false);
		if (enemies < 2u + more)
		{
			teacup_put_in_arms();
			g_ride.step = 2u;
		}
		break;
	case 2:         /* (until the police car stops) */
		if (g_ride.car_stopped)
		{
			g_ride.timer = 0x40u;
			g_ride.step = 3u;
			teacup_log("goes: the police car has stopped");
		}
		break;
	case 3:
		if (--g_ride.timer == 0u)
			g_ride.step = 4u;
		break;
	case 4:
		if (enemies < 2u + more)
			g_ride.step = 5u;
		break;
	default:        /* (every rider down and beaten: a last goon, and the ride is gone) */
		if (g_ride.arms == 0u && g_ride.out == 0u)
		{
			const int screen_x = g_ride.x + 160 - mod_simpsons_camera_x() + 96;
			const int depth = 256 - (g_ride.y + 96) + (mod_simpsons_camera_y() - 16);

			springfield_put(0u, screen_x, depth < 0x10 ? 0x10 : depth, 0u, 0u, 0u, 2u);
			g_ride.on = false;
			teacup_log("is over: its last goon");
			return;
		}
		break;
	}
	/* (while it is on the screen's left the camera is held; more out than the players allow, and no more leave) */
	if (g_ride.x - mod_simpsons_camera_x() < 0xE0 - 0x40)
		mod_simpsons_camera_hold(true, false);
	g_ride.too_many_out = g_ride.out > DATA8(teacup_table(TT_OUT + players_counted)) + more;
	for (unsigned a = 0; a < TC_ARMS; a++)
	{
		if (!g_ride.arm[a].on)
			continue;
		switch (g_ride.arm[a].step)
		{
		case 1:         /* (it waits until the hub waits for the car) */
			if (g_ride.step == 2u)
				g_ride.arm[a].step = 2u;
			break;
		case 2:         /* (round, until 64 frames after the car stops) */
			g_ride.arm[a].angle--;
			if (g_ride.step == 3u)
			{
				g_ride.arm[a].timer = 0x40u;
				g_ride.arm[a].step = 3u;
			}
			break;
		case 3:         /* (round for 64 frames more) */
			g_ride.arm[a].angle--;
			if (--g_ride.arm[a].timer == 0u)
				g_ride.arm[a].step = 4u;
			break;
		default:        /* (round until its riders are off: then gone) */
			g_ride.arm[a].angle--;
			if (g_ride.arm[a].riders == 0u)
			{
				g_ride.arm[a].on = false;
				g_ride.arms--;
			}
			break;
		}
	}
}

static void teacup_enter(uint32_t object, goon *g)
{
	OBJECT(object)->flags = (uint8_t)((OBJECT(object)->flags & 0x40u) | 0x01u);    /* (not seen, out of the blows' reach) */
	stand_still(object);
	OBJECT(object)->height = 0u;
	OBJECT(object)->height_speed = 0;
	OBJECT(object)->damage = 0x301u;        /* (its strike: 12 of a life of 40 there, 3 bars) */
	g->target = NOBODY;
	g->step = TS_WAIT;
	play(object, g, TA_SIT);
	OBJECT(object)->routine = TEACUP;
}

static void teacup_target(uint32_t object, goon *g)
{
	if (g->target >= NOBODY || !in_play(g->target) || (tmnt_board.frame & 0xFu) == 0u)
		g->target = (uint8_t)nearest_player(object);
}

/* (on the screen and on the floor: off a side of the screen it hops back; at the floor's back or front it turns) */
static void teacup_keep_on_screen(uint32_t object, goon *g)
{
	const int screen_x = (int16_t)OBJECT(object)->screen_x, depth = (int16_t)OBJECT(object)->screen_y;
	const int back = mod_krustyland() ? 0x7C : 0x6C;

	if ((depth >= back && OBJECT(object)->y_speed > 0) || (depth <= 0x10 && OBJECT(object)->y_speed < 0))
		OBJECT(object)->y_speed = (int16_t)-OBJECT(object)->y_speed;
	if (screen_x >= MOD_SCREEN_LEFT && screen_x < MOD_SCREEN_RIGHT)
	{
		g->stay = 0u;
		return;
	}
	if (g->stay != 0u)              /* (already hopping back) */
		return;
	g->stay = 1u;
	OBJECT(object)->x_speed = (int16_t)(-(OBJECT(object)->x_speed / 2));
	if (OBJECT(object)->x_speed == 0)
		OBJECT(object)->x_speed = screen_x < 0x100 ? 0x100 : -0x100;
	OBJECT(object)->y_speed = (int16_t)((roll(object) & 0x80u) ? 0x80 : -0x80);
	OBJECT(object)->height_speed = 0x200;
	OBJECT(object)->flags &= (uint8_t)~0xCu;
	play(object, g, TA_WALK);
	g->step = TS_HOP;
}

static void teacup_fight(uint32_t object, goon *g)
{
	const uint32_t target = SEAT_OBJECT(g->target & 7u);
	const int dx = across(object, target), dy = in_depth(object, target);

	teacup_target(object, g);
	switch (g->step)
	{
	case TS_APPROACH:       /* (level with its target in depth, 64 across from it, by its side) */
		play(object, g, TA_WALK);
		OBJECT(object)->x_speed = abs(dx) < 0x40 ? (int16_t)(g->way_round ? -0x100 : 0x100) : 0;
		OBJECT(object)->y_speed = abs(dy) < 3 ? 0 : (int16_t)(dy > 0 ? 0x100 : -0x100);
		if (abs(dy) < 3 && abs(dx) >= 0x40)
		{
			stand_still(object);
			play(object, g, TA_SPIN);
			g->timer = 0x10u;
			g->step = TS_PAUSE;
		}
		break;
	case TS_PAUSE:          /* (it spins a moment, then charges at it) */
		if (--g->timer == 0u)
		{
			OBJECT(object)->x_speed = dx < 0 ? -0x300 : 0x300;
			face(object, dx);
			OBJECT(object)->attack = (OBJECT(object)->flags & 0x40u) ? 0x80u : 0u;
			g->timer = 0u;
			g->step = TS_CHARGE;
		}
		break;
	case TS_CHARGE:         /* (across until a side of the screen turns it, striking one frame in eight) */
		if ((++g->timer & 7u) == 0u)
			OBJECT(object)->flags |= 4u;
		else
			OBJECT(object)->flags &= (uint8_t)~0xCu;
		break;
	}
	move_object(object);
	teacup_keep_on_screen(object, g);
}

static void teacup(uint32_t object, goon *g)
{
	unsigned a = 0, r = 0;
	const bool on_ride = teacup_rider_of(object, &a, &r);

	if (g->step <= TS_LEAVING)
	{
		int x, y;

		if (!on_ride)   /* (its ride is gone: off at once) */
		{
			g->step = TS_LEAVING;
			goto leave;
		}
		g_ride.arm[a].rider[r].angle = (uint8_t)(g_ride.arm[a].rider[r].angle + (g_ride.arm[a].step >= 2u ? 2u : 0u));
		teacup_rider_at(a, r, &x, &y);
		teacup_place(object, x, y);
		stand_still(object);
		if (g->step == TS_WAIT && g_ride.arm[a].step >= 2u)    /* (shown, sitting in its cup) */
		{
			OBJECT(object)->flags |= 0x80u;
			g->step = TS_SHOWN;
		}
		if (g->step == TS_SHOWN && g_ride.arm[a].step >= 3u)   /* (spinning) */
		{
			play(object, g, TA_SPIN);
			g->step = TS_RIDING;
		}
		if (g->step == TS_RIDING && g_ride.arm[a].step >= 4u)
			g->step = TS_LEAVING;
		if (g->step != TS_LEAVING)
			return;
		/* (its turn, and its arm at the front, its cup on its own arm's far side) */
		if (g_ride.arm[a].riders > g_ride.arm[a].rider[r].leave_turn || g_ride.too_many_out
			|| (uint8_t)(g_ride.arm[a].angle + 0x60u) >= 0x40u || (g_ride.arm[a].rider[r].angle & 0x7Fu) < 8u)
			return;
leave:
		g_ride.out++;
		OBJECT(object)->x_speed = (int16_t)(2 * (roll(object) & 0xFFu));
		if (roll(object) & 1u)
			OBJECT(object)->x_speed = (int16_t)-OBJECT(object)->x_speed;
		OBJECT(object)->y_speed = -0x200;
		OBJECT(object)->height_speed = 0x400;
		OBJECT(object)->flags |= 0x86u;         /* (seen, in the blows' reach, striking) */
		OBJECT(object)->attack = 0u;
		play(object, g, TA_SPIN);
		g->step = TS_LEAP;
		return;
	}
	switch (g->step)
	{
	case TS_LEAP:           /* (down off the ride, striking, onto the floor) */
		move_object_with_height(object);
		OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed - 0x20);
		if ((int16_t)OBJECT(object)->height <= 0 && OBJECT(object)->height_speed < 0)
		{
			OBJECT(object)->height = 0u;
			stand_still(object);
			OBJECT(object)->height_speed = 0;
			effect(0x6B00u, 0u);
			if (on_ride && g_ride.arm[a].riders != 0u)
				g_ride.arm[a].riders--;
			if (on_ride)
				g_ride.arm[a].rider[r].object = 0u;
			OBJECT(object)->flags = (uint8_t)((OBJECT(object)->flags & ~0xCu) | 0x82u);
			play(object, g, TA_SIT);
			g->timer = 0x40u;
			g->step = TS_SIT;
		}
		break;
	case TS_SIT:            /* (64 frames, then at the nearest player) */
	case TS_HOP_SIT:
	case TS_KNOCKED_SIT:
		if (--g->timer == 0u)
		{
			g->target = (uint8_t)nearest_player(object);
			g->way_round = (uint8_t)(g->way_round ^ 1u);
			g->step = TS_APPROACH;
		}
		break;
	case TS_APPROACH:
	case TS_PAUSE:
	case TS_CHARGE:
		teacup_fight(object, g);
		break;
	case TS_HOP:            /* (back from a side of the screen, landing as from its leap) */
	case TS_KNOCKED:
		move_object_with_height(object);
		OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed - 0x20);
		if ((int16_t)OBJECT(object)->height <= 0 && OBJECT(object)->height_speed < 0)
		{
			OBJECT(object)->height = 0u;
			stand_still(object);
			OBJECT(object)->height_speed = 0;
			effect(0x6B00u, 0u);
			OBJECT(object)->flags |= 2u;
			play(object, g, g->step == TS_KNOCKED ? TA_LANDED : TA_SIT);
			g->timer = g->step == TS_KNOCKED ? 0x20u : 0x40u;
			g->step = g->step == TS_KNOCKED ? TS_KNOCKED_SIT : TS_HOP_SIT;
		}
		else if (g->step == TS_HOP)
			teacup_keep_on_screen(object, g);
		break;
	}
}

/* its man, out of its cup as it is beaten: up and away (4 a frame, a gravity of 0.09), lying 32 frames, blinking */
static uint32_t teacup_man(uint32_t object)
{
	const bool second = (roll(object) & 1u) != 0u;
	const uint32_t man = put_thing(object, second ? TA_MAN_FLY_2 : TA_MAN_FLY, 0, 16);
	goon *m;

	if (!man)
		return 0u;
	m = goon_of(man);
	m->hat = TEACUP_PIECE;
	m->variant = second;
	m->step = 0u;
	OBJECT(man)->flags = (uint8_t)((OBJECT(man)->flags & 0x40u) | 0x80u);         /* (seen, harming nobody) */
	OBJECT(man)->x_speed = (int16_t)(0x100 | (roll(object) & 0xFFu));
	if ((int16_t)OBJECT(object)->screen_x >= 0x100)
		OBJECT(man)->x_speed = (int16_t)-OBJECT(man)->x_speed;
	face(man, OBJECT(man)->x_speed);
	OBJECT(man)->height_speed = 0x400;
	return man;
}

static void run_teacup_man(uint32_t man, goon *m)
{
	if (m->step == 0u)
	{
		move_object_with_height(man);
		OBJECT(man)->height_speed = (int16_t)(OBJECT(man)->height_speed - 0x18);
		if ((int16_t)OBJECT(man)->height <= 0 && OBJECT(man)->height_speed < 0)
		{
			OBJECT(man)->height = 0u;
			stand_still(man);
			OBJECT(man)->height_speed = 0;
			set_animation(0u, man, animation_address(m->variant ? TA_MAN_LIE_2 : TA_MAN_LIE));
			m->timer = 0x20u;
			m->step = 1u;
		}
		return;
	}
	OBJECT(man)->flags ^= 0x80u;
	if (--m->timer == 0u)
	{
		m->hat = 0u;
		remove_object(man);
	}
}

static void teacup_hit(uint32_t object, goon *g)
{
	const uint32_t attacker = 0x60000u | OBJECT(object)->attacker;
	unsigned a, r;

	if (teacup_rider_of(object, &a, &r))    /* (hit on its way off the ride: off it, as if it had landed) */
	{
		if (g_ride.arm[a].riders != 0u)
			g_ride.arm[a].riders--;
		g_ride.arm[a].rider[r].object = 0u;
	}
	OBJECT(object)->routine = TEACUP;
	OBJECT(object)->flags &= (uint8_t)~0xEu;
	effect(MOD_SOUND_HIT, 0xA8u);
	if (OBJECT(object)->health == 0u && OBJECT(object)->health_bars == 0u)    /* (beaten) */
	{
		effect(0x6C00u, 0u);
		if (g_ride.out != 0u)
			g_ride.out--;
		teacup_man(object);
		mod_enemy_beaten(object);
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "goon %u frame %llu: a teacup goon is beaten\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
				(unsigned long long)tmnt_board.frame);
		remove_object(object);
		return;
	}
	effect(0x6300u, 0u);
	play(object, g, TA_KNOCKED);
	OBJECT(object)->x_speed = across(object, attacker) < 0 ? 0x200 : -0x200;
	OBJECT(object)->y_speed = 0;
	OBJECT(object)->height_speed = 0x200;
	g->step = TS_KNOCKED;
}

/* ---- the second stage's boss, the Krusty balloon ---- */

/* As there (its bosses/krusty_balloon.c), with its tables (the block's): once the camera has stopped at the stage's
   end it rises from behind the scenery (its tune, the backdrop's colours turning to evening), comes forward growing
   and goes back shrinking, drops onto the floor with a thud and bounces up to 32 above it. Then it chases its
   target (a player it keeps 64 frames at a time) at a pixel a frame, toward a place 64 to its own side of it, and
   with it 16 to 64 across and level or up to 16 behind, it claps (at once by the players' chance, or when it lost
   12 of its life since, else after half a second): both its sides strike, out of the blows' reach. Hit, it
   squashes and stretches; every fifth hit it flies up and drops onto the nearest player at 6 a frame (now and then
   it flies back instead, grows, throws eleven little balloons that sway, burst open and drop what they held, and
   then drops). The hit that leaves its life at or under the players' mark (64, 32, 16, 0 for 1 to 4) sends it up
   beaten: it swells to twice its size at the screen's middle, the players are stopped, and once they all stand still
   it falls, and the stage is over. Its colours flash on a
   hit and flicker as its life goes (runtime/src/mod_stage.c, stage2.bin's 'SHD2').
   Its places are that game's, turned: that game's x on the screen is the turtle game's less 20; its y less the
   camera's is the turtle game's depth plus 88 less the camera's y (the stage's list's own turn), larger further
   back in both; its height is the object's (below the floor, as it rises, the object goes lower on the screen). */
enum { KB_BEATEN = 0x00, KB_PIECES = 0x04, KB_ANIMATIONS = 0x08, KB_HIT_LIMITS = 0x52, KB_QUICK = 0x56, KB_FLY_OFF = 0x5A,
	KB_SPEEDS = 0x6A, KB_THROW_Y = 0x7A };
/* (its animations: the entries of its table) */
enum { KA_HOVER = 0, KA_CHASE = 1, KA_CLAP = 2, KA_THROW = 4, KA_HIT = 7, KA_SHOT = 8, KA_SHOT_DRIFT = 9, KA_SHOT_OPEN = 10,
	KA_SPARKS = 11, KA_CRASH = 12 };
/* (its states there: -3 beaten, -2 knocked up, -1 flinching, 0 coming in, 1 chasing, 2 attacking, 3 throwing, 4
   dropping onto a player, 5 waiting for a target; and its shots': -1 bursting, 0 flying, 1 drifting, 2 opening,
   3 falling) */
enum { KS_BEATEN = -3, KS_KNOCKED_UP = -2, KS_FLINCH = -1, KS_COME_IN = 0, KS_CHASE = 1, KS_ATTACK = 2, KS_VOLLEY = 3,
	KS_STOMP = 4, KS_WAIT = 5 };
#define KRUSTY_TYPE 52u
#define KRUSTY_SHOT 13u                 /* (a goon's 'hat' for its shots) */

/* (its own: its state and step there, its squash's step, its full life, its hits toward its limit, its throws and
   their side, its height (signed: below the floor as it rises), the state and step kept while it waits) */
static struct
{
	int state;
	unsigned step, squash, full, hits, throws, side, saved_state, saved_step, shade;
	int z;
	uint32_t object;
	bool beaten_over;
} g_kb;

static uint32_t kb_table(unsigned offset)
{
	return DATA32(behaviour() + 188u) + offset;
}

/* an entry of its table of animations, as the block has it: its own set's by their number, then the three of
   other sets after them (the block's 11 to 13) */
static unsigned kb_animation(unsigned entry)
{
	if (entry >= KA_SHOT_OPEN)
		return entry + 1u;
	return DATA8(kb_table(KB_ANIMATIONS + 2u * entry + 1u)) & 0x7Fu;
}

static void kb_play(uint32_t object, goon *g, unsigned entry)
{
	replay(object, g, kb_animation(entry));
}

static unsigned kb_players(void)
{
	return players() > 0u ? (players() < 4u ? players() : 4u) : 1u;
}

/* its blow by its hit box record's damage (12 of a life of 40) as bars, of the turtle game's kind that knocks down */
static uint16_t kb_damage(unsigned damage, unsigned kind)
{
	return (uint16_t)((damage / 4u ? damage / 4u : 1u) << 8 | kind);
}

/* (that game's x on the screen, and y less the camera's) */
static int kb_x(uint32_t object)
{
	return (int16_t)OBJECT(object)->screen_x - 0x20;
}

static int kb_y(uint32_t object)
{
	return (int16_t)OBJECT(object)->screen_y + 0x88 - mod_simpsons_camera_y();
}

static void kb_log(uint32_t object, const char *what)
{
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "goon %u frame %llu: the Krusty balloon %s (state %d step %u life %u x %d y %d z %d)\n",
			(unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u), (unsigned long long)tmnt_board.frame, what, g_kb.state,
			g_kb.step, goon_of(object)->life, kb_x(object), kb_y(object), g_kb.z);
}

static void kb_set_state(int state)
{
	g_kb.state = state;
	g_kb.step = 0u;
	g_kb.squash = 0u;
}

static void kb_zoom(goon *g, unsigned x, unsigned y)
{
	g->zoom = (uint8_t)x;
	g->zoom_y = (uint8_t)y;
}

/* (its height: the object's, and its own below the floor) */
static void kb_set_z(uint32_t object, int z)
{
	g_kb.z = z;
	OBJECT(object)->height = (uint16_t)((z > 0 ? z : 0) << 8);
}

/* (its height as the object has it: up to 255, or under the floor a little, as it has gone round) */
static int kb_height(uint32_t object)
{
	const int whole = OBJECT(object)->height_whole;

	return whole >= 0xE0 ? whole - 0x100 : whole;
}

/* its target, a seat, when it is in play and not down */
static bool kb_target_up(const goon *g)
{
	return g->target < NOBODY && in_play(g->target) && OBJECT(SEAT_OBJECT(g->target))->routine != 4u;
}

/* a speed of 'speed' (in 256ths of a pixel a frame) toward a place 'dx' across and 'dy' back of it */
static void kb_head(uint32_t object, int dx, int dy, int speed)
{
	const int ax = abs(dx), ay = abs(dy), length = ax > ay ? ax + ay / 2 : ay + ax / 2;

	OBJECT(object)->x_speed = (int16_t)(length ? dx * speed / length : 0);
	OBJECT(object)->y_speed = (int16_t)(length ? dy * speed / length : 0);
}

/* stops and waits for a target (state 5), keeping its state and step */
static void kb_lose_target(uint32_t object, goon *g)
{
	g_kb.saved_state = (unsigned)g_kb.state;
	g_kb.saved_step = g_kb.step;
	stand_still(object);
	kb_set_state(KS_WAIT);
	if (g->animation != kb_animation(KA_HOVER))
		kb_play(object, g, KA_HOVER);
}

/* keeps its target 64 frames, or while it is up; else the nearest; with none, waits */
static bool kb_keep_target(uint32_t object, goon *g)
{
	const unsigned nearest = nearest_player(object);

	if (nearest >= NOBODY)
	{
		kb_lose_target(object, g);
		return false;
	}
	if (kb_target_up(g) && g->aim != 0u)
	{
		g->aim--;
		return true;
	}
	g->aim = 0x40u;
	g->target = (uint8_t)nearest;
	return true;
}

/* back to chasing, as its own size, out of the blows' reach no more */
static void kb_start_chase(uint32_t object, goon *g)
{
	kb_play(object, g, KA_CHASE);
	OBJECT(object)->flags = (uint8_t)((OBJECT(object)->flags | 2u) & ~0x4Cu);
	kb_set_state(KS_CHASE);
	g->timer = 0u;
}

/* drops onto the nearest player: out of the blows' reach, its box below it, at 6 a frame that way and falling fast */
static void kb_stomp(uint32_t object, goon *g)
{
	const unsigned nearest = nearest_player(object);

	OBJECT(object)->flags = (uint8_t)((OBJECT(object)->flags & ~0x4Au) | 4u);
	OBJECT(object)->damage = kb_damage(0x0Cu, 3u);
	OBJECT(object)->attack = 0u;
	if (nearest < NOBODY)
		kb_head(object, across(object, SEAT_OBJECT(nearest)), in_depth(object, SEAT_OBJECT(nearest)), 0x600);
	else
		stand_still(object);
	OBJECT(object)->height_speed = -0x400;
	kb_set_state(KS_STOMP);
	replay(object, g, DATA32(mod_goon_block_of(KRUSTY_TYPE)) - 1u);         /* (its chase's animation, with its box) */
}

/* a frame of a fall under that game's gravity (60, a fall of 8 a frame at most): true when it lands */
static bool kb_fall(uint32_t object)
{
	if (OBJECT(object)->height_speed < -0x800 + 0x60)
		OBJECT(object)->height_speed = -0x800 + 0x60;
	if (!fall(object, 0x60))
	{
		g_kb.z = kb_height(object);
		return false;
	}
	g_kb.z = 0;
	return true;
}

/* its bounce up off the floor (32 up at half a pixel a frame), then chasing */
static void kb_rebound(uint32_t object, goon *g)
{
	if (g_kb.squash == 0u)
	{
		OBJECT(object)->flags &= (uint8_t)~0x46u;
		OBJECT(object)->height_speed = 0x80;
		g_kb.squash = 1u;
		return;
	}
	if (g_kb.z < 0x20)
		return;
	OBJECT(object)->height_speed = 0;
	kb_set_z(object, 0x20);
	kb_keep_target(object, g);
	kb_start_chase(object, g);
}

/* its squash as it flinches (four steps of its zoom across and up and down, 4 a frame); true once over */
static bool kb_wobble(goon *g)
{
	switch (g_kb.squash)
	{
	case 0:         /* (narrower) */
		if (g->zoom >= 0x60u)
			g_kb.squash++;
		else
			g->zoom = (uint8_t)(g->zoom + 4u);
		break;
	case 1:
		if (g->zoom <= 0x40u)
			g_kb.squash++;
		else
			g->zoom = (uint8_t)(g->zoom - 4u);
		break;
	case 2:         /* (twice as wide and two thirds as high) */
		if (g->zoom <= 0x20u)
			g_kb.squash++;
		else
		{
			g->zoom = (uint8_t)(g->zoom - 4u);
			g->zoom_y = (uint8_t)(g->zoom_y + 4u);
		}
		break;
	default:
		if (g->zoom >= 0x40u)
		{
			kb_zoom(g, 0x40u, 0x40u);
			g_kb.squash = 0u;
			return true;
		}
		g->zoom = (uint8_t)(g->zoom + 4u);
		g->zoom_y = (uint8_t)(g->zoom_y - 4u);
		break;
	}
	return false;
}

static void kb_enter(uint32_t object, goon *g)
{
	memset(&g_kb, 0, sizeof(g_kb));
	g_kb.object = object;
	OBJECT(object)->flags = 0x81u;          /* (shown, out of the blows' reach) */
	OBJECT(object)->health_bars = 0x40u;
	OBJECT(object)->health = 0x10u;
	OBJECT(object)->depth = 16u;
	stand_still(object);
	{
		const unsigned life = 0xA0u + 0x10u * (players_all() - players());     /* (16 more a player past four) */

		g->life = (uint8_t)(life < 0xFFu ? life : 0xFFu);
	}
	g_kb.full = g->life;
	g_kb.shade = 5u;                /* (its colours as they are) */
	g->kept = g->life;              /* (its life at its last attack at once) */
	g->target = NOBODY;
	g->front = 2u;                  /* (behind the scenery's front as it rises) */
	kb_zoom(g, 0x60u, 0x60u);
	kb_play(object, g, KA_HOVER);
	/* (below the floor, 64: the object that much lower on the screen; it rises a pixel a frame) */
	OBJECT(object)->y -= 0x40u << 8;
	kb_set_z(object, -0x40);
	kb_set_state(KS_COME_IN);
	g->timer = 0x80u;
	g_kb.step = 1u;
	mod_boss_reset();
	mod_boss_effect(MOD_BALLOON_RISE_A);    /* (the backdrop's colours turn to evening) */
	mod_boss_effect(MOD_BALLOON_RISE_B);
	mod_boss_effect(MOD_BALLOON_RISE_C);
	mod_music(0xCD00u);             /* (the stage's tune's next part: boss_arrived) */
	OBJECT(object)->routine = KRUSTY;
	kb_log(object, "rises");
}

/* in reach to attack its target: 16 to 64 across (the Japanese set's 80) and level with it or up to 16 behind */
static bool kb_over_target(uint32_t object, const goon *g)
{
	const uint32_t target = SEAT_OBJECT(g->target);
	const int behind = -in_depth(object, target), apart = abs(across(object, target));

	return behind >= 0 && behind <= 0x10 && apart >= 0x10 && apart <= (JAPANESE(BOSSES) ? 0x50 : 0x40);
}

static void kb_chase(uint32_t object, goon *g)
{
	uint32_t target;
	int side;

	if (!kb_target_up(g))
	{
		kb_lose_target(object, g);
		return;
	}
	if (kb_over_target(object, g))  /* (its clap: at once, or after half a second) */
	{
		stand_still(object);
		kb_set_state(KS_ATTACK);
		kb_play(object, g, KA_HOVER);
		g->timer = 0x20u;
		/* (the Japanese set's claps at once by its chance alone: not by the life it lost since, and keeps no count) */
		if (roll(object) < DATA8(kb_table(KB_QUICK + kb_players() - 1u))
			|| (!JAPANESE(BOSSES) && (uint8_t)(g->kept - g->life) >= 0x0Cu))
		{
			if (!JAPANESE(BOSSES))
				g->kept = g->life;
			g->timer = 0u;
		}
		return;
	}
	if (!kb_keep_target(object, g))
		return;
	if (g->animation != kb_animation(KA_CHASE))
		kb_play(object, g, KA_CHASE);
	target = SEAT_OBJECT(g->target);
	/* (64 to its own side of its target, level with it; the Japanese set's 80) */
	side = (across(object, target) < 0 ? 1 : -1) * (JAPANESE(BOSSES) ? 0x50 : 0x40);
	kb_head(object, across(object, target) + side, in_depth(object, target), 8 * DATA8(kb_table(KB_SPEEDS + (rank() >> 1))));
}

static void kb_attack(uint32_t object, goon *g)
{
	switch (g_kb.step)
	{
	case 0:
		if (g->timer != 0u)
		{
			g->timer--;
			break;
		}
		strike(object, g, kb_animation(KA_CLAP));       /* (its box out on its marked frame: both its sides) */
		OBJECT(object)->damage = kb_damage(0x0Cu, 3u);
		OBJECT(object)->attack = 0u;
		/* (shielded as it claps; the Japanese set's not) */
		OBJECT(object)->flags &= (uint8_t)~(JAPANESE(BOSSES) ? 0x40u : 0x42u);
		g_kb.step = 1u;
		break;
	case 1:
		if (over(object, g))
		{
			OBJECT(object)->flags &= (uint8_t)~0xCu;
			g->timer = 0x20u;
			g_kb.step = 2u;
		}
		break;
	default:
		if (--g->timer == 0u)
		{
			kb_start_chase(object, g);
			kb_keep_target(object, g);
		}
		break;
	}
}

/* (a shot: a goon of its type that is a thing it threw) */
static void kb_throw(uint32_t object, goon *g, unsigned side, bool *no_room)
{
	uint32_t shot;
	goon *s;
	const unsigned r = roll(object);
	int x_speed;

	if (!free_for_thing(object, &shot))
	{
		*no_room = true;
		return;
	}
	*no_room = false;
	memcpy(OBJECT(shot), OBJECT(object), 0x50u);
	s = goon_of(shot);
	memset(s, 0, sizeof(*s));
	s->hat = KRUSTY_SHOT;
	s->type = (uint8_t)KRUSTY_TYPE;
	s->target = NOBODY;
	s->animation = 0xFFu;
	s->seen = tmnt_board.frame + 1u;
	s->front = 0u;
	OBJECT(shot)->flags = 0x83u;            /* (shown, and a blow pops it) */
	OBJECT(shot)->health_bars = 0x40u;
	OBJECT(shot)->health = 0x10u;
	OBJECT(shot)->depth = 6u;
	OBJECT(shot)->routine = 0u;     /* (its state: flying) */
	/* (right, at random or left, with a random part as there: 2R, or 2R less 300 from R 80 on) */
	x_speed = side == 0u ? 0x280 : side == 2u ? -0x280 : 0;
	x_speed += r < 0x80u ? (int)(2u * r) : (int)(2u * r) - 0x300;
	OBJECT(shot)->x_speed = (int16_t)x_speed;
	OBJECT(shot)->y_speed = (int16_t)-(int)((DATA8(kb_table(KB_THROW_Y + 2u * (r & 7u))) << 8) | r);  /* (forward) */
	OBJECT(shot)->height_speed = 0x280;
	g_type = KRUSTY_TYPE;
	replay(shot, s, kb_animation(KA_SHOT));
	effect(0x2600u, 0u);
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "goon %u frame %llu: the Krusty balloon throws a shot (goon %u)\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame, (unsigned)((shot - OBJECT_ADDRESS(0)) / 0x50u));
	(void)g;
}

static void kb_volley(uint32_t object, goon *g)
{
	switch (g_kb.step)
	{
	case 0:         /* (back to the arena's back, 38 up and smaller; its x speed as there: only near E0) */
		if (abs(kb_x(object) - 0xE0) > 0x10)
			OBJECT(object)->x_speed = 0;
		if (kb_y(object) >= 0x100)
			OBJECT(object)->y_speed = 0;
		if (g_kb.z >= 0x38)
			OBJECT(object)->height_speed = 0;
		if (g->zoom <= 0x60u)
			kb_zoom(g, g->zoom + 1u, g->zoom + 1u);
		if (OBJECT(object)->x_speed == 0 && OBJECT(object)->y_speed == 0 && OBJECT(object)->height_speed == 0 && g->zoom > 0x60u)
		{
			effect(0x7900u, 0u);
			g_kb.throws = 0u;
			g->timer = 4u;
			g_kb.side = 0u;
			g_kb.step = 1u;
		}
		break;
	case 1:         /* (a shot every 4 to 11 frames, right, at random and left in turn: eleven) */
		if (--g->timer != 0u)
			break;
		if (++g_kb.throws != 0x0Cu)
		{
			bool no_room;

			kb_throw(object, g, g_kb.side, &no_room);
			if (!no_room)
			{
				kb_play(object, g, KA_THROW + g_kb.side);
				g_kb.side = (g_kb.side + 1u) % 3u;
				g->timer = (uint8_t)((roll(object) & 7u) + 4u);
				break;
			}
		}
		kb_play(object, g, KA_HOVER);
		g->timer = 1u;
		g_kb.step = 2u;
		break;
	case 2:
		if (--g->timer == 0u)
		{
			g->timer = 0x40u;
			g_kb.step = 3u;
		}
		break;
	case 3:
		if (--g->timer == 0u)
			g_kb.step = 4u;
		break;
	default:        /* (its own size again, a step a frame; then it drops) */
		if (g->zoom - 1u > 0x40u)
		{
			kb_zoom(g, g->zoom - 1u, g->zoom - 1u);
			break;
		}
		OBJECT(object)->y += (uint32_t)((0xFF - 2 * mod_simpsons_camera_y() - kb_y(object)) << 8);
		kb_zoom(g, 0x40u, 0x40u);
		kb_stomp(object, g);
		break;
	}
}

static void kb_beaten_start(uint32_t object, goon *g)
{
	stand_still(object);
	OBJECT(object)->height_speed = 0;
	g->life = 0u;
	OBJECT(object)->flags &= (uint8_t)~0x4Eu;
	kb_set_state(KS_BEATEN);
	kb_log(object, "is beaten");
}

/* the engine set it here: a blow landed on it */
static void kb_hit(uint32_t object, goon *g)
{
	const uint32_t attacker = 0x60000u | OBJECT(object)->attacker;
	const bool by_player = is_seat_object(attacker);
	const unsigned move = (OBJECT(object)->hit & 0x7Fu) % 12u;
	const unsigned blow = g->thrown_blow ? g->thrown_blow : by_player ? player_blow(seat_of(attacker), move) : 0u;
	const unsigned takes = blow_takes(by_player, blow ? blow >> 8 : 4u);
	const unsigned seat = kb_players() - 1u;

	g->thrown_blow = 0u;
	OBJECT(object)->routine = KRUSTY;
	OBJECT(object)->health_bars = 0x40u;    /* (the engine's count of its life is not what it goes by) */
	OBJECT(object)->health = 0x10u;
	g->hitter = by_player ? (uint8_t)(seat_of(attacker) + 1u) : 0u;
	g->life = (uint8_t)(g->life > takes ? g->life - takes : 0u);
	effect(0x6501u, 0xA8u);
	OBJECT(object)->flags &= (uint8_t)~0x46u;
	kb_play(object, g, KA_HIT);
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "goon %u frame %llu: the Krusty balloon is hit (takes %u, life %u)\n",
			(unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u), (unsigned long long)tmnt_board.frame, takes, g->life);
	if (g->life > DATA8(kb_table(KB_BEATEN + seat)))
	{
		mod_boss_effect(MOD_BALLOON_HIT);
		if (++g_kb.hits < DATA8(kb_table(KB_HIT_LIMITS + seat)))
		{
			stand_still(object);
			kb_set_state(KS_FLINCH);
			return;
		}
		g_kb.hits = 0u;
		if (roll(object) <= DATA8(kb_table(KB_FLY_OFF + (rank() >> 1))))       /* (now and then off to throw) */
		{
			kb_play(object, g, KA_HOVER);
			OBJECT(object)->x_speed = kb_x(object) > 0xE0 ? -0x600 : 0x600;
			OBJECT(object)->y_speed = 0x600;
			OBJECT(object)->height_speed = 0x600;
			kb_set_state(KS_VOLLEY);
			kb_log(object, "flies off to throw");
			return;
		}
	}
	/* (knocked up, away from its hitter) */
	OBJECT(object)->height_speed = 0x300;
	OBJECT(object)->x_speed = by_player && across(object, attacker) < 0 ? 0x600 : -0x600;
	kb_set_state(KS_KNOCKED_UP);
}

/* its colours by its life (boss_shade_by_vitality, row 1): as the wrestler's (wrestler_shade) */
static void kb_shade(goon *g)
{
	const unsigned piece = DATA8(kb_table(KB_PIECES + kb_players() - 1u));
	const uint8_t over = (uint8_t)(g->life - (uint8_t)(g_kb.full - 5u * piece));
	unsigned level = 1u, threshold = piece;

	if (g->life == 0u)
		g_kb.shade = 0u;
	else if (piece != 0u && over < 0x80u)
	{
		while (threshold < over && level < 5u)
		{
			threshold += piece;
			level++;
		}
		if (level < g_kb.shade)
			g_kb.shade = level;
	}
	mod_boss_shade(g_kb.shade);
}

/* (its arena there, 76F to 8E0 across and 60 to 100 up the screen: a move further out stopped. There only that game's
   moves out of it are stopped, its moves keeping it in; here its flight up when knocked has come down a little out
   of it, at the screen's side, where stopping every move held it there for good: so a move back in goes on) */
static void kb_keep_in_arena(uint32_t object)
{
	const int next_x = kb_x(object) + mod_simpsons_camera_x() + (OBJECT(object)->x_speed >> 8);

	if ((next_x <= 0x76F && OBJECT(object)->x_speed < 0) || (next_x >= 0x8E0 && OBJECT(object)->x_speed > 0))
		OBJECT(object)->x_speed = 0;
	if (g_kb.state != KS_COME_IN && g_kb.state != KS_VOLLEY)
	{
		const int next_y = kb_y(object) + (OBJECT(object)->y_speed >> 8);

		if ((next_y <= 0x60 && OBJECT(object)->y_speed < 0) || (next_y >= 0x100 && OBJECT(object)->y_speed > 0))
			OBJECT(object)->y_speed = 0;
	}
}

static void kb(uint32_t object, goon *g)
{
	if (getenv("TMNT_GOONS_LOG") && (OBJECT(object)->flags & 8u) != 0u)     /* (once a blow: its first frame that lands) */
	{
		static uint64_t logged;

		if (tmnt_board.frame > logged + 1u)
			kb_log(object, g_kb.state == KS_STOMP ? "drops onto a player" : "claps a player");
		logged = tmnt_board.frame;
	}
	switch (g_kb.state)
	{
	case KS_COME_IN:
		switch (g_kb.step)
		{
		case 1:         /* (rising, 128 frames) */
			kb_set_z(object, g_kb.z + 1);
			if (g_kb.z <= 0)
				OBJECT(object)->y += 0x100u;    /* (still below the floor: the object goes up the screen) */
			if (--g->timer == 0u)
			{
				effect(0x7900u, 0u);
				OBJECT(object)->y_speed = -0x80;        /* (forward, growing) */
				g->timer = 0xC0u;
				g->front = 0u;
				g_kb.step = 2u;
			}
			break;
		case 2:
			move_object(object);
			if (--g->timer == 0u)
			{
				OBJECT(object)->y_speed = 0x80;         /* (back, shrinking) */
				g->timer = 0x50u;
				g_kb.step = 3u;
			}
			else if ((tmnt_board.frame & 3u) == 0u)
				kb_zoom(g, g->zoom - 1u, g->zoom - 1u);
			break;
		case 3:
			move_object(object);
			if (--g->timer != 0u)
			{
				if ((tmnt_board.frame & 3u) == 0u)
					kb_zoom(g, g->zoom + 1u, g->zoom + 1u);
				break;
			}
			kb_zoom(g, 0x40u, 0x40u);
			OBJECT(object)->y_speed = 0;
			g_kb.step = 4u;
			break;
		case 4:         /* (down onto the floor with a thud) */
			if (!kb_fall(object))
				break;
			effect(0x6500u, 0u);
			mod_stage_shake(16u);
			g_kb.step = 5u;
			kb_log(object, "lands");
			break;
		default:
			move_object_with_height(object);
			g_kb.z = kb_height(object);
			kb_rebound(object, g);
			break;
		}
		break;
	case KS_CHASE:
		kb_chase(object, g);
		break;
	case KS_ATTACK:
		kb_attack(object, g);
		break;
	case KS_VOLLEY:
		kb_volley(object, g);
		break;
	case KS_STOMP:
		if (g_kb.step == 0u)
		{
			if (kb_y(object) < 0x90 - mod_simpsons_camera_y())      /* (no further forward than y 90 there) */
				OBJECT(object)->y += (uint32_t)((0x90 - mod_simpsons_camera_y() - kb_y(object)) << 8);
			if (!kb_fall(object))
				break;
			effect(0x6500u, 0u);
			stand_still(object);
			mod_stage_shake(16u);
			OBJECT(object)->flags &= (uint8_t)~0xCu;
			g_kb.step = 1u;
			break;
		}
		move_object_with_height(object);
		g_kb.z = kb_height(object);
		kb_rebound(object, g);
		break;
	case KS_WAIT:           /* (while its target is down it waits; else back to chasing) */
		if (g->target < NOBODY && in_play(g->target) && OBJECT(SEAT_OBJECT(g->target))->routine == 4u)
			break;
		kb_start_chase(object, g);
		kb_keep_target(object, g);
		break;
	case KS_FLINCH:
		if (kb_wobble(g))
			kb_start_chase(object, g);
		break;
	case KS_KNOCKED_UP:
		if (g_kb.step == 0u)
		{
			if (g_kb.z < 0x80)
			{
				if (kb_x(object) < 0x40 || kb_x(object) > 0x17F)
					OBJECT(object)->x_speed = (int16_t)-OBJECT(object)->x_speed;
				break;
			}
			OBJECT(object)->x_speed = 0;
			OBJECT(object)->height_speed = 0;
			if (g->life <= DATA8(kb_table(KB_BEATEN + kb_players() - 1u)))
				kb_beaten_start(object, g);
			else
				g_kb.step = 1u;
			break;
		}
		kb_stomp(object, g);
		break;
	default:        /* (beaten: at the screen's middle, swelling to twice its size, then down) */
		OBJECT(object)->x_speed = kb_x(object) > 0xD0 ? -0x400 : 0x400;
		if (g_kb.step == 0u)
		{
			if (g->zoom >= 0x20u)
				kb_zoom(g, g->zoom - 1u, g->zoom - 1u);
			else
			{
				g->timer = 0x20u;
				g_kb.step = 1u;
			}
		}
		else if (g_kb.step == 1u)       /* (a wait; then the players are stopped) */
		{
			if (--g->timer == 0u)
			{
				mod_simpsons_players_stop();
				g->lying = 0u;
				g_kb.step = 2u;
			}
		}
		else if (g_kb.step == 2u)       /* (until they all stand still: then it falls) */
		{
			if (mod_simpsons_players_idle() || ++g->lying >= 600u)
				g_kb.step = 3u;
		}
		else if (kb_fall(object))
		{
			stand_still(object);
			effect(0u, 0u);
			mod_music(0u);
			effect(0x6C00u, 0u);
			mod_stage_shake(16u);
			if (g->hitter && g->hitter <= 4u)       /* (its point to whoever beat it; a player 5 to 8's straight to its score) */
				queue_job((uint16_t)(0x400u | TABLE8(attack_hit_jobs, 3u - ((g->hitter - 1u) & 3u))));
			else if (g->hitter)
				add_point_to_score(SEAT_RECORD(g->hitter - 1u) + 6u);
			if (g->hitter)    /* (and the Japanese set's own for it: JAPANESE SCORES) */
				japanese_points(g->hitter - 1u, 6u);
			kb_log(object, "lands beaten: the stage is over");
			mod_stage_pit(1);       /* (the stage breaks open where it landed: stage_2_after_boss) */
			effect(0x4F00u, 0u);
			g_kb.beaten_over = true;
			mod_simpsons_stage_won();       /* (its enemies cleared, the players stopped: then the stage's end) */
			mod_boss_reset();
			g_kb.object = 0u;
			remove_object(object);
			return;
		}
		break;
	}
	if (g_kb.state != KS_COME_IN || g_kb.step >= 4u)
	{
		kb_keep_in_arena(object);
		if (g_kb.state != KS_STOMP && !(g_kb.state == KS_COME_IN) && !(g_kb.state == KS_BEATEN && g_kb.step >= 3u))
		{
			move_object_with_height(object);
			g_kb.z = kb_height(object);
		}
	}
	kb_shade(g);
}

/* a shot of its: flying, drifting, opening, falling and bursting (its 'routine' its state) */
static void run_kb_shot(uint32_t shot, goon *s)
{
	g_type = KRUSTY_TYPE;
	g_block = KRUSTY_TYPE;
	if (s->shown < 255u)    /* (its animation's frames shown: a thing's are not counted with the goons', over) */
		s->shown++;
	if (OBJECT(shot)->routine == 4u)        /* (a blow pops it: it stops and bursts) */
	{
		stand_still(shot);
		OBJECT(shot)->height_speed = 0;
		OBJECT(shot)->routine = s->step < 3u ? 2u : 3u;
		s->step = 0xFFu;
	}
	if (s->step == 0xFFu || OBJECT(shot)->routine == 0xFFu)         /* (it bursts) */
	{
		if (s->step == 0xFFu)
		{
			effect(0x6F00u, 0u);
			OBJECT(shot)->flags &= (uint8_t)~0x0Eu;
			replay(shot, s, kb_animation(OBJECT(shot)->routine < 3u ? KA_SPARKS : KA_CRASH));
			s->step = 0xFEu;
			OBJECT(shot)->routine = 0xFFu;
		}
		if (over(shot, s))
		{
			s->hat = 0u;
			remove_object(shot);
		}
		return;
	}
	switch (s->step)
	{
	case 0:         /* (flying, its throw's speeds, as long as its animation) */
		move_object_with_height(shot);
		if (!over(shot, s))
			break;
		replay(shot, s, kb_animation(KA_SHOT_DRIFT));
		stand_still(shot);
		s->timer = 0x20u;
		s->step = 1u;
		/* fall through */
	case 1:         /* (swaying, sinking, 32 frames) */
		OBJECT(shot)->x_speed = (((shot & 0xFFu) + tmnt_board.frame) & 0x20u) == 0u ? -0x80 : 0x80;
		OBJECT(shot)->height_speed = -0x40;
		move_object_with_height(shot);
		if (--s->timer == 0u)
		{
			effect(0x6F00u, 0u);
			replay(shot, s, kb_animation(KA_SPARKS));
			s->step = 2u;
		}
		break;
	case 2:         /* (bursting open: then what it held falls, striking) */
		move_object_with_height(shot);
		if (!over(shot, s))
			break;
		OBJECT(shot)->x_speed = 0;
		OBJECT(shot)->height_speed = 0;
		OBJECT(shot)->damage = kb_damage(0x08u, 1u);
		OBJECT(shot)->attack = 0u;
		OBJECT(shot)->flags = (uint8_t)((OBJECT(shot)->flags & ~0x48u) | 0x06u);
		replay(shot, s, kb_animation(KA_SHOT_OPEN));
		s->step = 3u;
		break;
	default:        /* (falling: on the floor it crashes) */
		if (getenv("TMNT_GOONS_LOG") && (OBJECT(shot)->flags & 8u) != 0u)
			fprintf(stderr, "goon %u frame %llu: a Krusty balloon's shot strikes a player\n", (unsigned)((shot - OBJECT_ADDRESS(0)) / 0x50u),
				(unsigned long long)tmnt_board.frame);
		if (OBJECT(shot)->height_speed < -0x800 + 0x60)
			OBJECT(shot)->height_speed = -0x800 + 0x60;
		if (fall(shot, 0x60))
		{
			OBJECT(shot)->routine = 3u;
			s->step = 0xFFu;
		}
		break;
	}
}

/* Krustyland's boss put in, once its camera has stopped at the stage's end and there is room (that game's list
   puts it in from its record, 2112 across, and it waits there unseen until the camera stops) */
static void krusty_balloon_put(void)
{
	static uint64_t last_frame;
	static bool put;

	if (tmnt_board.frame > last_frame + 60u || last_frame == 0u)
		put = false;
	last_frame = tmnt_board.frame;
	if (put || getenv("TMNT_NO_BOSS") || mod_simpsons_full() || mod_simpsons_camera_x() < 0x74F)
		return;
	/* (at that game's x C0 and y 100 back of the camera's) */
	if (springfield_put(KRUSTY_TYPE, 0xC0 + 0x20, 0x100 - 0x88 + mod_simpsons_camera_y(), 0u, 0u, 0u, 0u))
		put = true;
}

/* ---- Krustyland's things ---- */

/* Krustyland's things of its list 1, as that game has them (its objects/stage_props.c, shaking_scenery.c,
   floor_scenery.c, krustyland_bear.c, items.c, scripted_object.c), each an object of the fourth group (or the second)
   that shows a look of their block (type 55, in the stage's palette: mod/tools/mapping.py, KRUSTYLAND_PROPS) and does
   what it does there. The stage's file has a record of type THING for each (mod/tools/build_stage.py): its 'way'
   which, its number that game's param:
     0  a prop at the entrance: the two little heads, the train's smoke; gone once the screen has passed it
     1  the orange tree: a blow shakes it and an orange jumps out, as many as the players (that game gives as many in
        its five blows, a leaf on the others); then "all gone, beat it!" from a rabbit, on every blow
     2  the ice-cream cart: a thing to stand on until a player is in front of it and to its left (more in front than
        to the side); then it charges down the screen and off it, striking players and enemies by turns, and one or
        two goons with hats rise from behind it and step out to fight
     3  the gorilla in its cage: it calls out once the screen comes to it; touched or hit, it reaches through the bars
        and swipes, once, flinging a player; it calls again and settles
     4  the bear's cage: its bars, with the bear behind them (5). Once the screen is at 1056 the bear wakes, roars and
        comes forward; the bars fly off and crash down, squashing who is under them, lie a moment and blink out; the
        bear runs off to the right, bouncing away whoever it touches
     6  a Show Hall shutter (three, their param 0 to 2): from the screen at 1248 each rolls up now and then by its
        timetable, lets out a one-eared rabbit by the players (or nothing), stays up 96 frames and rolls down; after
        its last it is gone (the doorway stays open)
     7  the drink stall: touched or hit, the man hands a drink out (a thing to throw), and once it is taken he can again,
        three times
     8  the man eating: a player that walks into his food (not striking) eats it
     9  Milhouse with the hammer: walks in, stands, walks off; an extra character with nothing in hand that touches him
        and presses attack takes the hammer, and he walks off without it
     10 the girl with her hot dog (and with three players or more a second): walks in, stands, walks off; a player that
        walks into her food (not striking) eats it, and she walks off without it
     11 the man crawling at the back (that game's script 2), 12 the bluebird swooping past (its script 3)
     13 (the bear: its cage puts it in) 14 (a leaf falling off the tree)
   Their places are that game's, turned as the list's are: x on the screen is that game's less 20 (its object x is
   its pixel plus 40, the turtle game's plus 60), and depth is that game's y less the camera's, less 88, plus the
   camera's y; that game's speeds are the turtle game's (8.8, larger y further back in both). */
#define KT_TYPE 55u
#define BT_TYPE 73u                     /* (Springfield Butte's things: the same looks first, in its palette) */
#define C6_TYPE 94u                     /* (Channel 6's: the same, its cherry trees' in the orange tree's place) */

/* the block of the stage's things: Krustyland's, or Springfield Butte's or Channel 6's */
static unsigned things_type(void)
{
	return mod_channel6() ? C6_TYPE : mod_butte() ? BT_TYPE : KT_TYPE;
}
#define KC_TYPE 57u                     /* (the closing scene's pieces: Krustyland's closing scene) */
#define KT_HAT 14u
enum { KT_PROP, KT_TREE, KT_CART, KT_GORILLA, KT_CAGE, KT_BEAR_UNUSED, KT_DOOR, KT_VENDOR, KT_EATER, KT_CARRIER, KT_GIRL,
	KT_CRAWLER, KT_SWOOPER, KT_BEAR, KT_LEAF, KT_SCENE,
	KT_BARREL, KT_PLAQUE,           /* (the cemetery's: cemetery_thing) */
	BT_ROCK = 24, BT_BOULDER, BT_PEEK, BT_SWOOPER, BT_BOB,          /* (Springfield Butte's own: its section) */
	BT_LOG, BT_FALLING };           /* (its bear's: the logs over its cave, the boulders its stomps bring down) */
/* (their looks: KRUSTYLAND_PROPS's order) */
enum { KL_MOUSE, KL_CAT, KL_SMOKE, KL_TREE, KL_TREE_SHAKE, KL_GONE_1, KL_GONE_2, KL_GONE_3, KL_GONE_4, KL_CART,
	KL_GORILLA_PEEK, KL_GORILLA_PEEK_2, KL_GORILLA_SWIPE, KL_BARS, KL_BARS_FLAT, KL_BEAR, KL_BEAR_ROAR, KL_BEAR_RUN,
	KL_SHUT, KL_ROLL_UP, KL_ROLL_DOWN, KL_VENDOR_DONE, KL_VENDOR, KL_VENDOR_HANDS, KL_EATER, KL_EATER_DONE,
	KL_CARRIER_WALK, KL_CARRIER_STAND, KL_CARRIER_PUT, KL_CARRIER_OFF, KL_GIRL_WALK, KL_GIRL_STAND, KL_GIRL_DROP,
	KL_GIRL_OFF, KL_CRAWL, KL_CRAWL_PAUSE, KL_BIRD, KL_LEAF };
#define KT_DRINK_TYPE 56u               /* (the drink: a thing to throw, as the soda can) */
#define KT_ORANGE 1u                    /* (of the foods that jump out: the orange) */
#define KT_CAKE 7u                      /* (the foods' numbers: the cake, the hot dog; the hammer, a weapon's) */
#define KT_HOT_DOG 1u
#define KT_HAMMER (64u + 1u)
#define BT_SLINGSHOT (64u + 2u)         /* (Springfield Butte's carrier, Nelson: his slingshot) */

static unsigned g_girls_leaving;        /* (the girls who have walked off so far: which way the next goes) */

static void kt_log(uint32_t object, const char *what)
{
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "thing %u frame %llu: %s %s\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame, mod_channel6() ? "Channel 6's" : mod_butte() ? "Springfield Butte's" : "Krustyland's", what);
}

static void kt_look(uint32_t object, unsigned look)
{
	const unsigned own = g_block, block = goon_of(object)->type;       /* (its block: the things', or the closing's) */

	if (look + 1u >= DATA32(mod_goon_block_of(block)))
		return;
	goon_of(object)->sweep_way = (uint8_t)look;
	g_block = block;
	set_animation(0u, object, animation_address(look + 1u));
	g_block = own;
}

/* a look's frames once round */
static unsigned kt_time(unsigned look)
{
	const unsigned own = g_block;
	unsigned time;

	g_block = things_type();
	time = time_of(look + 1u);
	g_block = own;
	return time != 0u ? time : 1u;
}

/* one of them put at a place on the screen, its depth and height (of the block of 'type': the things', or the
   closing scene's pieces) */
static uint32_t kt_make_of(unsigned type, unsigned which, unsigned param, int screen_x, int depth, unsigned height, unsigned look)
{
	uint32_t object = 0, free = 0;
	goon *t;

	if (mod_goon_block_of(type) == 0u)
		return 0u;
	take_free_object_in_group(3u, &object, &free);
	if (!free)
		take_free_object_in_group(1u, &object, &free);
	if (!free && (type == KC_TYPE || type == DB_TYPE || type == C7_TYPE || type == 99u || (type >= 101u && type <= 107u) || (type >= 87u && type <= 93u)))      /* (the closing scene's,
	                                   Dreamland's boss's pieces, the bonus stages': the enemies' group is empty then) */
		take_free_object_in_group(0u, &object, &free);
	if (!free)
		return 0u;
	memset(OBJECT(object), 0, 0x50u);
	t = goon_of(object);
	memset(t, 0, sizeof(*t));
	t->hat = KT_HAT;
	t->type = (uint8_t)type;
	t->variant = (uint8_t)which;
	t->bob = (uint8_t)param;
	t->target = NOBODY;
	t->animation = 0xFFu;
	t->seen = tmnt_board.frame + 1u;
	OBJECT(object)->flags = 0x81u;
	OBJECT(object)->kind = GOON_KIND;
	OBJECT(object)->colour = 0xFFu;
	OBJECT(object)->depth = 4u;
	OBJECT(object)->health_bars = 0x40u;    /* (no blow beats it: those that can be hit go by their own) */
	OBJECT(object)->health = 0x10u;
	OBJECT(object)->x = (uint32_t)((spawn_x & ~0xFFu) + (uint32_t)((screen_x - 0x1A0) * 256));
	OBJECT(object)->y = (uint32_t)((spawn_y & ~0xFFu) + (uint32_t)((depth - 0x100) * 256));
	OBJECT(object)->height = (uint16_t)(height << 8);
	OBJECT(object)->screen_x = (uint16_t)screen_x;  /* (until the engine works it out) */
	OBJECT(object)->screen_y = (uint16_t)depth;
	kt_look(object, look);
	return object;
}

static uint32_t kt_make(unsigned which, unsigned param, int screen_x, int depth, unsigned height, unsigned look)
{
	/* (Springfield Butte's tree and its carrier, and Channel 6's trees, are Krustyland's, in their own block: its
	   palette's) */
	return kt_make_of(things_type(), which, param, screen_x, depth, height, look);
}

/* a player whose body is in a box about it ('dx' across of its place, the way it faces; 'half' a side; 'front' to
   'back' in depth; 'low' to 'high' above its height), striking or not as 'striking' asks (0 not, 1 either way);
   NOBODY when none */
static unsigned kt_toucher(uint32_t object, int dx, int half, int front, int back, int low, int high, int striking)
{
	if (OBJECT(object)->flags & 0x40u)
		dx = -dx;
	for (unsigned player = 0; player < SEATS; player++)
	{
		const uint32_t turtle = SEAT_OBJECT(player);
		int across_it, deep, up;

		if (!in_play(player) || OBJECT(turtle)->routine == 4u)
			continue;
		if (!striking && (OBJECT(turtle)->flags & 4u) != 0u)
			continue;
		across_it = (int16_t)OBJECT(turtle)->screen_x - ((int16_t)OBJECT(object)->screen_x + dx);
		deep = (int16_t)OBJECT(turtle)->screen_y - (int16_t)OBJECT(object)->screen_y;
		up = (int)OBJECT(turtle)->height_whole - (int)OBJECT(object)->height_whole;
		if (abs(across_it) <= half + 12 && deep >= -front - 4 && deep <= back + 4 && up + 48 >= low && up <= high)
			return player;
	}
	return NOBODY;
}

/* enemies in a box about it take a blow, as a thrown thing's (thrown_hits): an enemy of the other game's that game's
   blow (its 'blow': what it takes of its life there, and its kind), a Foot soldier the engine's 'damage' */
static void kt_hit_enemies(uint32_t object, int half, int depth, unsigned blow, unsigned damage)
{
	for (uint32_t enemy = OBJECT_ADDRESS(4); enemy < OBJECT_ADDRESS(40); enemy += 0x50u)
	{
		uint32_t box;
		unsigned health;
		int up;

		if ((OBJECT(enemy)->flags & 2u) == 0u || enemy == object
			|| ((OBJECT(enemy)->kind & 0x7Fu) == GOON_KIND && (goon_of(enemy)->hat != 0u || animal(goon_of(enemy)->type))))
			continue;
		box = body_boxes_ADDRESS + (int16_t)ANIMATION_FRAME(OBJECT(enemy)->frame)->body_box;
		up = (int)OBJECT(object)->height_whole + 8 - (int)OBJECT(enemy)->height_whole;
		if (abs((int16_t)OBJECT(object)->screen_x - (int16_t)OBJECT(enemy)->screen_x) > half + BODY_BOX(box)->half_width
			|| abs((int16_t)OBJECT(object)->screen_y - (int16_t)OBJECT(enemy)->screen_y) > depth + OBJECT(enemy)->depth
			|| up < -48 || up > BODY_BOX(box)->height + 8)
			continue;
		OBJECT(enemy)->attacker = (uint16_t)object;
		if ((OBJECT(enemy)->kind & 0x7Fu) == GOON_KIND)
			goon_of(enemy)->thrown_blow = (uint16_t)blow;
		OBJECT(enemy)->hit_routine = (uint16_t)(((uint32_t)OBJECT(enemy)->routine << 8) | OBJECT(enemy)->state);
		OBJECT(enemy)->routine = 4u;
		OBJECT(enemy)->state = 0u;
		OBJECT(enemy)->flags &= (uint8_t)~2u;
		OBJECT(enemy)->hit = (uint8_t)((OBJECT(object)->screen_x < OBJECT(enemy)->screen_x) ? 0x00u : 0x80u);
		health = ((unsigned)OBJECT(enemy)->health_bars << 8) | OBJECT(enemy)->health;
		if ((health & 0xFFu) > (damage & 0xFFu))
			health -= damage & 0xFFu;
		else if (((health & 0xFF00u) | (damage & 0xFFu)) > damage)
			health = ((health & 0xFF00u) | (damage & 0xFFu)) - damage;
		else
			health = 0u;
		OBJECT(enemy)->health_bars = (uint8_t)(health >> 8);
		OBJECT(enemy)->health = (uint8_t)health;
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "thing %u frame %llu: Krustyland's thing strikes enemy %u\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
				(unsigned long long)tmnt_board.frame, (unsigned)((enemy - OBJECT_ADDRESS(0)) / 0x50u));
	}
}

/* its blow on players, on (a bar's worth or more, of the kind that knocks down) or off */
static void kt_strikes(uint32_t object, bool on, unsigned bars)
{
	if (!on)
	{
		OBJECT(object)->flags &= (uint8_t)~0x0Cu;
		return;
	}
	OBJECT(object)->flags |= 0x04u;
	OBJECT(object)->attack = 4u;
	OBJECT(object)->damage = (uint16_t)(bars << 8 | 2u);
}

/* hit by a blow (the engine sets its routine 4): out of the blows' reach until it is ready again */
static bool kt_hit(uint32_t object)
{
	if (OBJECT(object)->routine != 4u)
		return false;
	OBJECT(object)->routine = 0u;
	OBJECT(object)->flags &= (uint8_t)~0x0Eu;
	OBJECT(object)->health_bars = 0x40u;
	OBJECT(object)->health = 0x10u;
	return true;
}

/* a solid thing to stand on, the police car's top's kind (the turtle game's box 120: 56 a side, 32 high), 'lift' off
   the floor */
static uint32_t kt_solid_of(unsigned type, int screen_x, int depth, unsigned lift)
{
	uint32_t object = 0, free = 0;

	take_free_object_in_group(2u, &object, &free);
	if (!free)
		return 0u;
	memset(OBJECT(object), 0, 0x50u);
	OBJECT(object)->flags = 1u;
	OBJECT(object)->kind = GOON_KIND;
	OBJECT(object)->routine = ENTER;
	OBJECT(object)->parameter = (uint8_t)type;
	OBJECT(object)->x = (uint32_t)((spawn_x & ~0xFFu) + (uint32_t)((screen_x - 0x1A0) * 256));
	OBJECT(object)->y = (uint32_t)((spawn_y & ~0xFFu) + (uint32_t)((depth - 0x100) * 256));
	OBJECT(object)->height = (uint16_t)(lift << 8);
	memset(goon_of(object), 0, sizeof(goon));
	g_put_way[((object - OBJECT_ADDRESS(0)) / 0x50u) & 63u] = 0u;
	return object;
}

static uint32_t kt_solid(int screen_x, int depth, unsigned lift)
{
	return kt_solid_of(49u, screen_x, depth, lift);
}

#define BT_HIVE_TYPE 74u                /* (Springfield Butte's beehive: a thing to throw, once it lies) */


/* a Show Hall shutter's timetable there (02BDC2): its first wait, then each opening's players needed (more players
   than that: a rabbit; 0F: none) and its wait after, to FF */
static const uint8_t k_doors[3][9] = {
	{ 0x30, 0x00, 0x10, 0x03, 0x20, 0xFF },
	{ 0x10, 0x01, 0x40, 0x0F, 0x40, 0x02, 0x20, 0xFF },
	{ 0xC0, 0x00, 0x80, 0x0F, 0xE0, 0xFF }
};

/* the crawling man's moves there (its script, 03D972): his speed across, his look, his frames */
static const struct { int16_t speed; uint8_t look; uint8_t frames; } k_crawl[5] = {
	{ 0x100, KL_CRAWL, 0x40 }, { 0, KL_CRAWL_PAUSE, 0x3C }, { 0xD0, KL_CRAWL, 0xDF }, { 0, KL_CRAWL_PAUSE, 0x3C },
	{ -0x80, KL_CRAWL, 0x40 }
};

static void kt_gone(uint32_t object, goon *t)
{
	t->hat = 0u;
	remove_object(object);
}

/* gone once the screen has passed it ('margin' past the screen's left side), or gone far off its right */
static bool kt_passed(uint32_t object, goon *t, int margin)
{
	if ((int16_t)OBJECT(object)->screen_x < MOD_SCREEN_LEFT - margin || (int16_t)OBJECT(object)->screen_x > MOD_SCREEN_RIGHT + 0xC0)
	{
		kt_gone(object, t);
		return true;
	}
	return false;
}

/* ---- the HURRY UP (that game's objects/hurry_up.c, and stages/rank.c's hurry_up_timer) ----

   As there: while the stage still scrolls on (its camera record's entry says so; never at a boss's part), with no
   enemy in play and the camera neither held nor moving, a frame counts (mod_simpsons_camera_idle); after 256 of them
   it comes, the white glove with its balloon, HURRY UP, at the screen's right: its look 0 for 512 frames, 1 and 2 for
   320 each, its sound (1F00) each time round. Then (look 3) it flies to each player in play in turn, from one at
   random, at 8 a frame, its point to the player's feet, and in reach (24 across, 16 in depth) slaps (look 4): 20 of a
   player's life of 40, a blow that knocks down; 200 frames to reach one, else on to the next. Once it has been to them
   all, or as soon as the camera moves, it goes in a puff (the set 04's first animation), and the count starts again.
   Its pictures: the mod's type 111 (mod/tools/mapping.py, MORE_GOONS: the set AE's five, then the puff). */
#define HU_TYPE 111u
enum { HU_LOOK_FLY = 3, HU_LOOK_SLAP = 4, HU_LOOK_PUFF = 5 };
static unsigned hu_time(unsigned look);

/* ---- the Japanese set's things of its stage lists (JAPANESE ITEM BOXES, ATOMIC BOMBS, STRONGBOX) ----

   The things that set's lists have and the World set's have not (mod/tools/simpjapan.py: japanese.bin), each when the
   camera comes to it, with its feature on for the stage. Its item boxes (type D9) but one are hidden: nothing is seen
   where one is, often up in the air, until a player's blow lands there (the engine's test of a blow, check_attacks,
   against a box 32 across and 32 high); then a puff, its sound (1C), and what it holds thrown up out of it (that set's
   dropped pickup: up at 600, then lying), a food or a weapon of the mod's, as that set's tables say. */
#define JAPANESE_ITEM_HAT 21u   /* (a goon's 'hat' no other has: the puff of a box broken) */
#define JT_THINGS 64u

#define JAPANESE_BOX_TYPE 201u     /* (the visible box's pictures: mod/tools/mapping.py, JAPANESE_BLOCKS) */
#define JAPANESE_STRONGBOX_TYPE 203u
#define STRONGBOX_WORK 8u           /* (blows it takes to open: Homer's count twice, as that set's lift's presses)*/

static struct
{
	unsigned latch;                 /* (the stage's start it is of: runtime/src/mod_japanese.c) */
	uint8_t state[JT_THINGS];       /* (each thing of the list: 0 not yet due, 1 waiting where it is, 2 done) */
	uint32_t object[JT_THINGS];     /* (a visible box's object) */
} g_jt;

static unsigned japanese_look_time(unsigned type, unsigned look);

static void run_japanese_item(uint32_t object, goon *g)
{
	if (g->step == 0u)              /* (a visible box standing: the things' frame tests the blows on it) */
	{
		if ((int16_t)OBJECT(object)->screen_x < MOD_SCREEN_LEFT - 0x40)
		{
			g->hat = 0u;
			remove_object(object);
		}
		return;
	}
	if (g->timer != 0u && --g->timer == 0u)
	{
		if (g->step == 2u)      /* (the strongbox open: its burst, its sound, its food left) */
		{
			kt_look(object, 2u);
			effect(0x6C00u, 0u);
			/* (that set's food 0B, its own: a heap of apples and oranges, 16 of a life of 40; without its pictures the burger) */
			mod_drop_thing(object, mod_goon_block_of(MOD_JAPANESE_FOOD_TYPE) != 0u ? MOD_JAPANESE_FOOD : 0u);
			g->step = 3u;
			g->timer = (uint8_t)japanese_look_time(JAPANESE_STRONGBOX_TYPE, 2u);
			return;
		}
		g->hat = 0u;
		remove_object(object);
	}
}

/* a look's time once round in a block other than the object's own */
static unsigned japanese_look_time(unsigned type, unsigned look)
{
	const unsigned own = g_block;
	unsigned time;

	g_block = type;
	time = time_of(look + 1u);
	g_block = own;
	return time < 255u ? (time ? time : 1u) : 255u;
}

/* whether a player's blow lands on a hidden box this frame: the engine's test of a blow (src/engine/sprites.c,
   check_attacks) against a body 16 either side and 32 high, 6 deep, at the box's place on the screen */
static int japanese_box_hit(int screen_x, int screen_y, int height)
{
	for (unsigned seat = 0; seat < SEATS; seat++)
	{
		const uint32_t turtle = SEAT_OBJECT(seat);
		uint32_t attack;
		int attack_x, up;

		if (!in_play(seat) || (OBJECT(turtle)->flags & 4u) == 0u || (OBJECT(turtle)->flags & 8u) != 0u)
			continue;       /* (no blow out, or one that has landed already) */
		attack = OBJECT(turtle)->frame;
		if (ATTACK_FRAME(attack)->attack_depth < 0)
			continue;
		if (abs((int16_t)OBJECT(turtle)->screen_y - screen_y) > ATTACK_FRAME(attack)->attack_depth + 6)
			continue;
		attack_x = ATTACK_FRAME(attack)->attack_x;
		if ((OBJECT(turtle)->flags & 0x40u) != 0u)
			attack_x = -attack_x;
		if (abs(attack_x + (int16_t)OBJECT(turtle)->screen_x - screen_x) > ATTACK_FRAME(attack)->attack_width + 0x10)
			continue;
		up = (int)OBJECT(turtle)->height_whole + ATTACK_FRAME(attack)->attack_y - height;
		if (up < 0 || up > ATTACK_FRAME(attack)->attack_height + 0x20)
			continue;
		OBJECT(turtle)->flags |= 8u;    /* (its blow landed) */
		return (int)seat;
	}
	return -1;
}

static void japanese_box_break(unsigned number, const uint8_t *record, int screen_x, int screen_y, unsigned seat)
{
	const unsigned what = record[9], count = 1u + ((record[10] >> 1) & 7u);
	const uint32_t puff = kt_make_of(HU_TYPE, 0u, 0u, screen_x, screen_y, record[7], HU_LOOK_PUFF);

	effect(0x1C00u, 0u);
	if (what == 0xFEu)              /* (Butte's stack: its thing to throw, lying) */
		springfield_put(JAPANESE_STONE_TYPE, screen_x, screen_y, 0u, 0u, 0u, 0u);
	if (puff != 0u)
	{
		goon_of(puff)->hat = JAPANESE_ITEM_HAT;
		goon_of(puff)->step = 1u;
		goon_of(puff)->timer = (uint8_t)(hu_time(HU_LOOK_PUFF) < 255u ? hu_time(HU_LOOK_PUFF) : 255u);
		for (unsigned each = 0; what < 0x80u && each < count; each++)   /* (a stack's two: 24 to either side) */
		{
			const uint32_t made = mod_drop_thing(puff, what);

			if (made != 0u && count > 1u)
				OBJECT(made)->x += (uint32_t)((each ? 24 : -24) * 256);
		}
	}
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "frame %llu: the Japanese set's hidden box %u broken by player %u, what it holds %02x\n",
			(unsigned long long)tmnt_board.frame, number, seat + 1u, what);
}

/* each frame on the other game's stages, after its list (system/mod_simpsons_stage.c) */
void mod_japanese_things_frame(void)
{
	const uint8_t *records;
	const size_t count = mod_japanese_things(&records);
	const unsigned chosen = mod_stage_chosen();      /* (its stage: 1 to 9) */
	const int scroll = mod_simpsons_camera_x(), camera_y = mod_simpsons_camera_y();

	if (g_jt.latch != mod_japanese_latches())
	{
		g_jt.latch = mod_japanese_latches();
		memset(g_jt.state, 0, sizeof(g_jt.state));
		memset(g_jt.object, 0, sizeof(g_jt.object));
	}
	for (size_t number = 0; number < count && number < JT_THINGS; number++)
	{
		const uint8_t *record = records + MOD_JAPANESE_THING * number;
		const int across = record[3] << 8 | record[4];
		const int map_line = (int16_t)(record[5] << 8 | record[6]);
		/* (within the floor's depth, as the list's things that come in are, some of these being further back than
		   it reaches: Dreamland's by the moon) */
		const int depth = 256 - map_line + (camera_y - 16), deepest = mod_krustyland() ? 0x7C : 0x6C;
		const int screen_x = across - scroll + 96, screen_y = depth < 0x10 ? 0x10 : depth > deepest ? deepest : depth;
		int seat;

		if (record[0] != chosen || !mod_japanese(1u << record[11]) || g_jt.state[number] == 2u
			|| (record[8] == 0xD5u && record[9] >= 0x80u && record[9] != 0xFEu))     /* (a stack with nothing of the mod's) */
			continue;
		if (g_jt.state[number] == 0u)
		{
			if ((record[1] << 8 | record[2]) > scroll)
				continue;
			g_jt.state[number] = 1u;
			if (getenv("TMNT_GOONS_LOG"))
				fprintf(stderr, "frame %llu: the Japanese set's thing %u comes (type %02x at %d, %u up%s)\n",
					(unsigned long long)tmnt_board.frame, (unsigned)number, record[8], across, record[7],
					record[10] ? ", hidden" : "");
		}
		if ((record[8] == 0xD9u || record[8] == 0xD5u) && (record[10] & 1u)
			&& (seat = japanese_box_hit(screen_x, screen_y, record[7])) >= 0)
		{
			japanese_box_break((unsigned)number, record, screen_x, screen_y, (unsigned)seat);
			g_jt.state[number] = 2u;
		}
		else if (record[8] == 0xD7u)
		{
			/* (the strongbox: standing in its pictures where it is, worked at by the players' blows) */
			uint32_t box = g_jt.object[number];

			if (box == 0u && mod_goon_block_of(JAPANESE_STRONGBOX_TYPE) != 0u
				&& (box = kt_make_of(JAPANESE_STRONGBOX_TYPE, 0u, 0u, screen_x, screen_y, record[7], 0u)) != 0u)
			{
				goon_of(box)->hat = JAPANESE_ITEM_HAT;
				goon_of(box)->step = 0u;
				goon_of(box)->kept = 0u;
				g_jt.object[number] = box;
			}
			if (box == 0u)
				continue;
			if ((OBJECT(box)->kind & 0x7Fu) != GOON_KIND || goon_of(box)->hat != JAPANESE_ITEM_HAT)
			{
				g_jt.state[number] = 2u;
				continue;
			}
			if ((seat = japanese_box_hit((int16_t)OBJECT(box)->screen_x, (int16_t)OBJECT(box)->screen_y,
				OBJECT(box)->height_whole)) < 0)
				continue;
			goon_of(box)->kept = (uint8_t)(goon_of(box)->kept + (mod_player_character[seat & 7] == 7u ? 2u : 1u));
			effect(0x6500u, 0u);
			if (goon_of(box)->kept < STRONGBOX_WORK)
				continue;
			kt_look(box, 1u);
			goon_of(box)->step = 2u;
			goon_of(box)->timer = (uint8_t)japanese_look_time(JAPANESE_STRONGBOX_TYPE, 1u);
			g_jt.state[number] = 2u;
			if (getenv("TMNT_GOONS_LOG"))
				fprintf(stderr, "frame %llu: the Japanese set's strongbox opened by player %u\n",
					(unsigned long long)tmnt_board.frame, (unsigned)seat + 1u);
		}
		else if (record[8] == 0xD9u && !(record[10] & 1u))
		{
			/* (the visible box: standing in its pictures where it is; a blow breaks it, what it holds left there) */
			uint32_t box = g_jt.object[number];

			if (box == 0u && mod_goon_block_of(JAPANESE_BOX_TYPE) != 0u
				&& (box = kt_make_of(JAPANESE_BOX_TYPE, 0u, 0u, screen_x, screen_y, record[7], 0u)) != 0u)
			{
				goon_of(box)->hat = JAPANESE_ITEM_HAT;
				goon_of(box)->step = 0u;
				g_jt.object[number] = box;
				if (getenv("TMNT_GOONS_LOG"))
					fprintf(stderr, "goon %u frame %llu: the Japanese set's box %u stands at %d, %d\n",
						(unsigned)((box - OBJECT_ADDRESS(0)) / 0x50u), (unsigned long long)tmnt_board.frame,
						(unsigned)number, screen_x, screen_y);
			}
			if (box == 0u)
				continue;
			if ((OBJECT(box)->kind & 0x7Fu) != GOON_KIND || goon_of(box)->hat != JAPANESE_ITEM_HAT)
			{
				g_jt.state[number] = 2u;        /* (gone off the screen) */
				continue;
			}
			if ((seat = japanese_box_hit((int16_t)OBJECT(box)->screen_x, (int16_t)OBJECT(box)->screen_y,
				OBJECT(box)->height_whole)) < 0)
				continue;
			effect(0x1C00u, 0u);
			kt_look(box, 1u);
			goon_of(box)->step = 1u;
			goon_of(box)->timer = (uint8_t)japanese_look_time(JAPANESE_BOX_TYPE, 1u);
			if (record[9] == 0xDAu)         /* (Dreamland's holds a bomb) */
				springfield_put(108u, (int16_t)OBJECT(box)->screen_x, (int16_t)OBJECT(box)->screen_y, 0u, 0u, 0u, 0u);
			else if (record[9] < 0x80u)
				mod_drop_thing(box, record[9]);
			g_jt.state[number] = 2u;
			if (getenv("TMNT_GOONS_LOG"))
				fprintf(stderr, "frame %llu: the Japanese set's box %u broken by player %u, what it holds %02x\n",
					(unsigned long long)tmnt_board.frame, (unsigned)number, (unsigned)seat + 1u, record[9]);
		}
		else if (record[8] == 0xE1u || record[8] == 0xDAu)
		{
			/* (a bomb lying, to pick up and throw: Smithers' of the power plant, type 108, for both that set's own and
			   his; it bursts where it lands) */
			springfield_put(108u, screen_x, screen_y, record[7], 0u, 0u, 0u);
			g_jt.state[number] = 2u;
		}
	}
}

#define HU_SPEED 0x800                  /* (8 a frame: that game's speed 80 on its table of sines) */
enum { HU_IN, HU_TO_PLAYER, HU_SLAP, HU_PUFF };
static struct
{
	unsigned frames;                /* the frames counted toward it */
	uint32_t object;                /* it, while it is out */
	unsigned step, look, time, sound, seat, visits;
	int32_t x, line;                /* its place on the screen, across and its point's line (256ths) */
	int camera_x;                   /* the camera where it came: it goes once that moves */
} g_hu;

/* its look's frames once round (kt_time's, of its own block) */
static unsigned hu_time(unsigned look)
{
	const unsigned own = g_block;
	unsigned time;

	g_block = HU_TYPE;
	time = time_of(look + 1u);
	g_block = own;
	return time != 0u ? time : 1u;
}

static uint32_t hu_root(uint64_t value)
{
	uint64_t root = 0, bit = (uint64_t)1 << 62;

	while (bit > value)
		bit >>= 2;
	for (; bit != 0u; bit >>= 2)
		if (value >= root + bit)
		{
			value -= root + bit;
			root = (root >> 1) + bit;
		}
		else
			root >>= 1;
	return (uint32_t)root;
}

/* the line its feet are seen on: its depth and its height (here a depth goes up the screen, as that game's y) */
static int hu_line(uint32_t object)
{
	return (int)(int16_t)OBJECT(object)->screen_y + (int)OBJECT(object)->height_whole;
}

/* it at its place: 'depth' and 'height' as given, or (depth -1) on its line at its own height, 128 */
static void hu_place(uint32_t object, int depth, int height)
{
	const int x = g_hu.x >> 8;

	if (depth < 0)
	{
		height = 0x80;
		depth = (g_hu.line >> 8) - height;
	}
	OBJECT(object)->x = (uint32_t)((spawn_x & ~0xFFu) + (uint32_t)((x - 0x1A0) * 256));
	OBJECT(object)->y = (uint32_t)((spawn_y & ~0xFFu) + (uint32_t)((depth - 0x100) * 256));
	OBJECT(object)->height = (uint16_t)((height < 0 ? 0 : height > 255 ? 255 : height) << 8);
	OBJECT(object)->screen_x = (uint16_t)x;
	OBJECT(object)->screen_y = (uint16_t)depth;
}

static void hu_look(uint32_t object, unsigned look)
{
	g_hu.look = look;
	g_hu.sound = 0u;
	kt_look(object, look);
}

static void hu_puff(uint32_t object)
{
	OBJECT(object)->flags &= (uint8_t)~0x0Cu;
	g_hu.step = HU_PUFF;
	g_hu.time = hu_time(HU_LOOK_PUFF);
	hu_look(object, HU_LOOK_PUFF);
}

/* the next player in play to go to, after the one it went to last: false once it has been to them all */
static bool hu_next_player(void)
{
	for (unsigned tries = 0; tries < SEATS; tries++)
	{
		g_hu.seat = (g_hu.seat + 1u) % SEATS;
		if (in_play(g_hu.seat))
			break;
	}
	if (!in_play(g_hu.seat) || g_hu.visits++ >= players_all())
		return false;
	g_hu.time = 200u;
	g_hu.step = HU_TO_PLAYER;
	return true;
}

static void hu_run(uint32_t object, goon *t)
{
	(void)t;
	if (object != g_hu.object)              /* (one left from before: the stage's start) */
	{
		kt_gone(object, t);
		return;
	}
	if (g_hu.step != HU_PUFF && mod_simpsons_camera_x() != g_hu.camera_x)
		hu_puff(object);
	switch (g_hu.step)
	{
	case HU_IN:                     /* (its looks 0 to 2, its sound each time round) */
		if (g_hu.sound == 0u)
		{
			effect(0x1F00u, 0u);
			g_hu.sound = hu_time(g_hu.look);
		}
		g_hu.sound--;
		if (--g_hu.time == 0u)
		{
			if (g_hu.look < 2u)
			{
				hu_look(object, g_hu.look + 1u);
				g_hu.time = 320u;
			}
			else
			{
				hu_look(object, HU_LOOK_FLY);
				g_hu.seat = (g_hu.seat + SEATS - 1u) % SEATS;   /* (the one chosen at random first) */
				if (!hu_next_player())
					hu_puff(object);
			}
		}
		hu_place(object, -1, 0);
		break;
	case HU_TO_PLAYER:
	{
		const uint32_t player = SEAT_OBJECT(g_hu.seat);
		int dx, dy;

		if (!in_play(g_hu.seat) || --g_hu.time == 0u)
		{
			if (!hu_next_player())
				hu_puff(object);
			hu_place(object, -1, 0);
			break;
		}
		dx = ((int)(int16_t)OBJECT(player)->screen_x << 8) - g_hu.x;
		dy = (hu_line(player) << 8) - g_hu.line;
		if (JAPANESE(ENEMIES) ? abs(dx) < 0x20 << 8 && abs(dy) < 0x15 << 8 : abs(dx) < 0x18 << 8 && abs(dy) < 0x10 << 8)
		{
			/* (in reach: it slaps, at the player's depth and height; the Japanese set's reach a third more, its box
			   30 for 24) */
			g_hu.step = HU_SLAP;
			g_hu.time = hu_time(HU_LOOK_SLAP);
			hu_look(object, HU_LOOK_SLAP);
			OBJECT(object)->flags = (uint8_t)((OBJECT(object)->flags & ~0x08u) | 0x04u);
			OBJECT(object)->attack = 4u;            /* (knocks down: that game's blow 6) */
			OBJECT(object)->damage = 0x503u;        /* (20 of a life of 40, on every hit) */
			hu_place(object, (int)(int16_t)OBJECT(player)->screen_y, (int)OBJECT(player)->height_whole);
			break;
		}
		{
			const int64_t length = hu_root((uint64_t)((int64_t)dx * dx + (int64_t)dy * dy));
			const int64_t step = length > HU_SPEED ? HU_SPEED : length;

			if (length > 0)
			{
				g_hu.x += (int32_t)((int64_t)dx * step / length);
				g_hu.line += (int32_t)((int64_t)dy * step / length);
			}
		}
		hu_place(object, -1, 0);
		break;
	}
	case HU_SLAP:
		if (--g_hu.time == 0u)
		{
			OBJECT(object)->flags &= (uint8_t)~0x0Cu;
			hu_look(object, HU_LOOK_FLY);
			if (!hu_next_player())
				hu_puff(object);
			hu_place(object, -1, 0);
		}
		break;
	default:                        /* (its puff, then gone, and the count starts again) */
		if (--g_hu.time == 0u)
		{
			kt_gone(object, t);
			g_hu.object = 0u;
			g_hu.frames = 0u;
		}
		break;
	}
}

/* each frame of the other game's stages, after its list's walk */
static void hurry_up_frame(void)
{
	unsigned foot = 0;

	if (g_hu.object != 0u && (OBJECT(g_hu.object)->flags == 0u || goon_of(g_hu.object)->hat != KT_HAT
		|| goon_of(g_hu.object)->type != HU_TYPE))
		g_hu.object = 0u;       /* (cleared with the stage's objects) */
	if (g_hu.object != 0u || getenv("TMNT_NO_HURRY_UP") || mod_springfield_opening_left())    /* (none in Springfield's
		                                                                                         opening) */
	{
		g_hu.frames = 0u;
		return;
	}
	for (uint32_t object = OBJECT_ADDRESS(4); object < OBJECT_ADDRESS(60); object += 0x50u)
		foot += OBJECT(object)->flags != 0u && foot_kind(object, false);
	if (!mod_simpsons_camera_idle() || springfield_enemies() != 0u || foot != 0u)
	{
		g_hu.frames = 0u;
		return;
	}
	if (++g_hu.frames < 0x100u)
		return;
	g_hu.frames = 0u;
	/* (that game's 148 across, 80 up and 80 high on its screen: here 169 across and its line 59 above the camera's
	   height, the place it shows at there, measured on both games' pictures) */
	g_hu.x = 0x169 << 8;
	g_hu.line = (0x59 + mod_simpsons_camera_y()) << 8;                   /* (its depth and its height) */
	g_hu.object = kt_make_of(HU_TYPE, 0u, 0u, 0x169, (g_hu.line >> 8) - 0x80, 0x80u, 0u);
	if (g_hu.object == 0u)
		return;
	g_hu.step = HU_IN;
	g_hu.look = 0u;
	g_hu.time = 512u;
	g_hu.sound = 0u;
	g_hu.visits = 0u;
	g_hu.seat = random_below(SEATS, g_hu.object) % SEATS;
	g_hu.camera_x = mod_simpsons_camera_x();
	OBJECT(g_hu.object)->flags = 0x81u;
	hu_place(g_hu.object, -1, 0);
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "frame %llu: the HURRY UP comes\n", (unsigned long long)tmnt_board.frame);
}

static void run_krusty_thing(uint32_t object, goon *t)
{
	if (t->type == HU_TYPE)         /* (the HURRY UP: its section) */
	{
		hu_run(object, t);
		return;
	}
	g_type = t->type;
	g_block = t->type;
	if (t->type == 76u)             /* (Springfield Butte's closing scene's: what has its frames counts them, then gone) */
	{
		if (t->stay != 0u && --t->stay == 0u)
			kt_gone(object, t);
		return;
	}
	if (t->type == C6B_TYPE)        /* (one of Channel 6's boss's doors: his section) */
	{
		c6b_door_run(object, t);
		return;
	}
	if (t->type == SM_TYPE)         /* (one of Smithers's bombs, or his balloon: his section) */
	{
		sm_thing_run(object, t);
		return;
	}
	if (t->type == TB_TYPE)         /* (a team-up's speech balloon) */
	{
		tb_run(object, t);
		return;
	}
	if (t->type >= BR_TYPE && t->type <= BR_TYPE + 5u)      /* (one of Mr. Burns' robot's things: its section) */
	{
		br_thing_run(object, t);
		return;
	}
	if (t->variant == KT_SCENE)     /* (a piece of the closing scene: it moves it, krusty_closing) */
		return;
	if (t->variant == KT_BARREL || t->variant == KT_PLAQUE)
	{
		cemetery_thing(object, t);
		return;
	}
	if (t->type == 64u)             /* (one of Moe's Tavern's things: its section) */
	{
		moes_thing_run(object, t);
		return;
	}
	if (t->type == DB_TYPE)         /* (one of Dreamland's boss's pieces: its section) */
	{
		db_piece_run(object, t);
		return;
	}
	if (t->type == 75u)             /* (the bear's puff: its frames, then gone) */
	{
		if (t->stay == 0u || --t->stay == 0u)
			kt_gone(object, t);
		return;
	}
	if (t->type == BT_TYPE && t->variant >= BT_ROCK)        /* (one of Springfield Butte's own: its section) */
	{
		butte_thing_run(object, t);
		return;
	}
	if (t->type == FT_TYPE)         /* (one of the forest's: its section) */
	{
		forest_thing_run(object, t);
		return;
	}
	if (t->type == 68u)             /* (the football player's football, a piece of his line) */
	{
		fb_thing_run(object, t);
		return;
	}
	if (t->timer != 0u && t->step == 0u)    /* (its place on the screen is known from its second frame) */
	{
		if (--t->timer != 0u)
			return;
	}
	if (t->type == C6_TYPE && t->variant >= 40u)    /* (one of Channel 6's own: its section) */
	{
		channel6_thing_run(object, t);
		return;
	}
	switch (t->variant)
	{
	case KT_PROP:           /* (only seen; its look goes round) */
		if (OBJECT(object)->frame_time == 0u)
			kt_look(object, t->sweep_way);
		kt_passed(object, t, 0);
		break;
	case KT_TREE:
		switch (t->step)
		{
		case 0:
			t->life = (uint8_t)players_all();       /* (its foods: one a player, as that game's gives as many in its
			                                           five blows, a leaf on the others) */
			if (mod_channel6() && t->bob == 5u)     /* (Channel 6's second cherry tree: one more, as there) */
				t->life++;
			OBJECT(object)->flags |= 0x83u;
			t->step = 1u;
			break;
		case 1:                 /* (standing: a blow shakes it) */
			if (!kt_hit(object))
				break;
			if (t->life == 0u)      /* ("all gone, beat it!") */
			{
				effect(0x4800u, 0u);
				kt_look(object, KL_GONE_1);
				t->paces = 0u;
				t->stay = 0u;
				t->step = 3u;
				break;
			}
			effect(0x1C00u, 0u);
			t->life--;
			if (mod_butte() && t->its_hat == 0u && t->kept == 0u)  /* (Springfield Butte's: its beehive falls off) */
			{
				t->its_hat = springfield_put(BT_HIVE_TYPE, (int16_t)OBJECT(object)->screen_x + 16,
					(int16_t)OBJECT(object)->screen_y + 1, OBJECT(object)->height_whole + 0x28u, 0u, 0u, 8u);
				t->kept = 1u;
				kt_log(object, "tree's beehive falls");
			}
			mod_food_jumps_out_as(object, mod_channel6() ? 0u : KT_ORANGE);  /* (Channel 6's cherry trees': apples) */
			kt_look(object, KL_TREE_SHAKE);
			t->stay = 0x20u;
			t->step = 2u;
			break;
		case 2:                 /* (shaking 32 frames, then ready again) */
			if (OBJECT(object)->frame_time == 0u)
				kt_look(object, KL_TREE_SHAKE);
			if (--t->stay == 0u)
			{
				kt_look(object, KL_TREE);
				OBJECT(object)->flags |= 2u;
				t->step = 1u;
			}
			break;
		default:                /* (the rabbit's sign, four looks in turn, the last sound on the first's mark) */
			if (++t->stay == 20u && t->paces == 0u)
				effect(0x0C01u, 0u);
			if (t->stay >= kt_time(KL_GONE_1 + t->paces))
			{
				t->stay = 0u;
				if (++t->paces == 4u)
				{
					kt_look(object, KL_TREE);
					OBJECT(object)->flags |= 2u;
					t->step = 1u;
				}
				else
					kt_look(object, KL_GONE_1 + t->paces);
			}
			break;
		}
		if (t->its_hat != 0u && ((OBJECT(t->its_hat)->flags & 1u) == 0u || OBJECT(t->its_hat)->parameter != BT_HIVE_TYPE))
			t->its_hat = 0u;
		else if (t->its_hat != 0u && goon_of(t->its_hat)->step == 30u)  /* (the beehive lies: its swarm buzzes out) */
		{
			springfield_put(31u, (int16_t)OBJECT(t->its_hat)->screen_x, (int16_t)OBJECT(t->its_hat)->screen_y, 0u, 0u, 0u, 8u);
			kt_log(object, "beehive's swarm buzzes out");
			t->its_hat = 0u;
		}
		if (t->step != 0u && kt_passed(object, t, 0))
			return;
		break;
	case KT_CART:
		switch (t->step)
		{
		case 0:                 /* (parked: a thing to stand on, 40 up) */
			t->its_hat = kt_solid((int16_t)OBJECT(object)->screen_x, (int16_t)OBJECT(object)->screen_y, 8u);
			t->step = 1u;
			break;
		case 1:                 /* (a player in front of it and to its left, more in front than to the side: it charges) */
			if ((int16_t)OBJECT(object)->screen_x < 0x128 + 0x20)
			{
				unsigned seat = (unsigned)(tmnt_board.frame & 3u);
				uint32_t player;
				int dx, dy;

				if (!in_play(seat))
					seat = 1u;
				player = SEAT_OBJECT(seat);
				dx = (int16_t)OBJECT(player)->screen_x - (int16_t)OBJECT(object)->screen_x;
				dy = (int16_t)OBJECT(player)->screen_y - (int16_t)OBJECT(object)->screen_y;
				if (in_play(seat) && dx < 0 && dy < 0 && abs(dx) < abs(dy))
				{
					if (t->its_hat != 0u && OBJECT(t->its_hat)->parameter == 49u)
						remove_object(t->its_hat);
					t->its_hat = 0u;
					OBJECT(object)->x_speed = -0x200;
					OBJECT(object)->y_speed = -0x400;
					springfield_put(1u, (int16_t)OBJECT(object)->screen_x - 16, (int16_t)OBJECT(object)->screen_y + 8, 0u, E_DOOR,
						0x1Fu, 4u);
					if (players() > 2u)
						springfield_put(1u, (int16_t)OBJECT(object)->screen_x + 16, (int16_t)OBJECT(object)->screen_y + 8, 0u,
							E_DOOR, 0x1Fu, 4u);
					kt_log(object, "ice-cream cart charges");
					t->step = 2u;
				}
			}
			kt_passed(object, t, 0);
			break;
		default:                /* (charging: players and enemies by turns, and off the screen's foot) */
			move_object(object);
			if ((tmnt_board.frame & 1u) != 0u)
				kt_strikes(object, true, 2u);
			else
			{
				kt_strikes(object, false, 0u);
				kt_hit_enemies(object, 16, 8, 0x0814u, 0x0402u);
			}
			if ((int16_t)OBJECT(object)->screen_y < -0x40)
				kt_gone(object, t);
			break;
		}
		break;
	case KT_GORILLA:
		switch (t->step)
		{
		case 0:
			kt_look(object, KL_GORILLA_PEEK_2);
			OBJECT(object)->flags |= 0x83u;
			t->paces = 1u;          /* (it has not called yet) */
			t->step = 1u;
			break;
		case 1:                 /* (peeking: it calls once the screen is at it; touched or hit, it swipes) */
			if (t->paces != 0u && (int16_t)OBJECT(object)->screen_x < 0x130 + 0x20)
			{
				t->paces = 0u;
				effect(0x6800u, 0u);
			}
			if (kt_hit(object) || kt_toucher(object, 0, 8, 40, 24, 16, 48, 1) < NOBODY)
			{
				OBJECT(object)->flags &= (uint8_t)~2u;
				kt_look(object, KL_GORILLA_SWIPE);
				t->stay = 2u;
				t->step = 2u;
				kt_log(object, "gorilla swipes");
				break;
			}
			if (t->paces == 0u && (++t->lying & 0x7Fu) == 0u)
				kt_look(object, ++t->swings & 1u ? KL_GORILLA_PEEK_2 : KL_GORILLA_PEEK);
			break;
		case 2:                 /* (its swipe: a blow for one frame, two frames after) */
			if (--t->stay == 0u)
			{
				kt_strikes(object, true, 1u);
				t->stay = 0x80u;
				t->step = 3u;
			}
			break;
		case 3:
			kt_strikes(object, false, 0u);
			if (--t->stay == 0u)
			{
				effect(0x6800u, 0u);
				kt_look(object, KL_GORILLA_PEEK_2);
				t->stay = 0x60u;
				t->step = 4u;
			}
			break;
		default:
			if (--t->stay == 0u)
			{
				kt_look(object, KL_GORILLA_PEEK);
				t->swings = 0u;
				t->lying = 1u;
				OBJECT(object)->flags |= 2u;
				t->step = 1u;
			}
			break;
		}
		kt_passed(object, t, 0);
		break;
	case KT_CAGE:
		switch (t->step)
		{
		case 0:                 /* (the bear behind its bars) */
			t->its_hat = kt_make(KT_BEAR, 0u, (int16_t)OBJECT(object)->screen_x - 16, (int16_t)OBJECT(object)->screen_y + 8,
				OBJECT(object)->height_whole, KL_BEAR);
			t->step = t->its_hat ? 1u : 9u;
			break;
		case 1:                 /* (until the bear comes forward: then the bars fly off) */
			if (t->its_hat == 0u || goon_of(t->its_hat)->step < 4u || goon_of(t->its_hat)->hat != KT_HAT)
				break;
			effect(0x5C00u, 0u);
			OBJECT(object)->x_speed = 0x80;
			OBJECT(object)->y_speed = -0x100;
			OBJECT(object)->height_speed = 0x600;
			OBJECT(object)->floor_height = 0u;
			t->stay = 0x10u;
			t->step = 2u;
			break;
		case 2:                 /* (up and down, lying flat from 16 frames on; landing, they squash who is under them) */
			if (t->stay != 0u && --t->stay == 0u)
				kt_look(object, KL_BARS_FLAT);
			if (!fall(object, 0x60))
				break;
			effect(0x5D00u, 0u);
			stand_still(object);
			kt_strikes(object, true, 1u);
			kt_hit_enemies(object, 32, 32, 0x0614u, 0x0302u);
			t->stay = 0x20u;
			t->step = 3u;
			kt_log(object, "bear's cage bars crash down");
			break;
		case 3:
			kt_strikes(object, false, 0u);
			if (--t->stay == 0u)
			{
				t->stay = 0x10u;
				t->step = 4u;
			}
			break;
		case 4:                 /* (blinking 16 frames; gone) */
			OBJECT(object)->flags ^= 0x80u;
			if (--t->stay == 0u)
				kt_gone(object, t);
			return;
		default:
			break;
		}
		kt_passed(object, t, 0);
		break;
	case KT_BEAR:
		switch (t->step)
		{
		case 0:                 /* (until the screen is at 1056) */
			if (mod_simpsons_camera_x() >= 0x420)
			{
				t->stay = 0x20u;
				t->step = 1u;
			}
			break;
		case 1:
			if (--t->stay == 0u)    /* (it wakes and roars) */
			{
				effect(0x7400u, 0u);
				kt_look(object, KL_BEAR_ROAR);
				t->stay = 0x40u;
				t->step = 2u;
				kt_log(object, "bear wakes");
			}
			break;
		case 2:
			if (OBJECT(object)->frame_time == 0u && t->sweep_way == KL_BEAR_ROAR)
				kt_look(object, KL_BEAR);
			if (--t->stay == 0u)    /* (it comes forward) */
			{
				effect(0x7300u, 0u);
				kt_look(object, KL_BEAR);
				OBJECT(object)->y_speed = -0x100;
				t->stay = 0x20u;
				t->step = 4u;
			}
			break;
		case 4:
			move_object(object);
			if (--t->stay == 0u)    /* (down onto the ground and off to the right, bouncing away who it touches) */
			{
				OBJECT(object)->y_speed = 0;
				OBJECT(object)->x_speed = 0x200;
				OBJECT(object)->height = 0u;
				kt_look(object, KL_BEAR_RUN);
				kt_strikes(object, true, 1u);
				t->step = 5u;
			}
			break;
		default:
			move_object(object);
			if (OBJECT(object)->frame_time == 0u)
				kt_look(object, KL_BEAR_RUN);
			if ((int16_t)OBJECT(object)->screen_x > MOD_SCREEN_RIGHT + 0x60)
				kt_gone(object, t);
			return;
		}
		kt_passed(object, t, 0);
		break;
	case KT_DOOR:
		{
			const uint8_t *door = k_doors[t->bob % 3u];

			switch (t->step)
			{
			case 0:
				kt_look(object, KL_SHUT);
				t->paces = 1u;          /* (its next opening's place in its timetable) */
				t->step = 1u;
				break;
			case 1:                 /* (until the screen is at 1248) */
				if (mod_simpsons_camera_x() >= 0x4E0)
				{
					t->stay = door[0];
					t->step = 2u;
				}
				break;
			case 2:                 /* (its wait; then it rolls up, unless more than 4 enemies are about) */
				if (t->stay > 1u)
				{
					t->stay--;
					break;
				}
				if (springfield_enemies() > 4u)
					break;
				effect(0x1400u, 0u);
				kt_look(object, KL_ROLL_UP);
				if (door[t->paces] >= 0x80u)
				{
					t->stay = (uint16_t)kt_time(KL_ROLL_UP);
					t->step = 6u;
					break;
				}
				if (door[t->paces] < players())         /* (a rabbit, standing in the doorway, then out onto the floor) */
					springfield_put(12u, (int16_t)OBJECT(object)->screen_x, (int16_t)OBJECT(object)->screen_y + 2, 0u, E_DOOR,
						0x60u, 4u);
				t->kept = door[t->paces + 1u];
				t->paces = (uint8_t)(t->paces + 2u);
				t->stay = (uint16_t)(kt_time(KL_ROLL_UP) + 0x60u);
				t->step = 3u;
				kt_log(object, "Show Hall shutter rolls up");
				break;
			case 3:                 /* (up 96 frames; then down, and shut) */
				if (--t->stay == 0u)
				{
					kt_look(object, KL_ROLL_DOWN);
					t->stay = (uint16_t)(kt_time(KL_ROLL_DOWN) + 0xFFu);
					t->step = 4u;
				}
				break;
			case 4:
				if (OBJECT(object)->frame_time == 0u && t->sweep_way == KL_ROLL_DOWN)
					kt_look(object, KL_SHUT);
				if (--t->stay == 0u)
				{
					t->stay = t->kept ? t->kept : 0x100u;
					t->step = 2u;
				}
				break;
			default:                /* (its last: once up, gone, the doorway open) */
				if (--t->stay == 0u)
				{
					kt_gone(object, t);
					return;
				}
				break;
			}
			kt_passed(object, t, 0);
		}
		break;
	case KT_VENDOR:
		switch (t->step)
		{
		case 0:
			kt_look(object, KL_VENDOR);
			t->life = 3u;           /* (his drinks) */
			OBJECT(object)->flags |= 0x83u;
			t->step = 1u;
			break;
		case 1:                 /* (touched or hit: he hands a drink out) */
			if (kt_hit(object) || kt_toucher(object, 0, 16, 32, 32, -8, 8, 1) < NOBODY)
			{
				OBJECT(object)->flags &= (uint8_t)~2u;
				kt_look(object, KL_VENDOR_HANDS);
				t->stay = (uint16_t)kt_time(KL_VENDOR_HANDS);
				t->step = 2u;
			}
			break;
		case 2:
			if (--t->stay != 0u)
				break;
			t->its_hat = springfield_put(KT_DRINK_TYPE, (int16_t)OBJECT(object)->screen_x - 20, (int16_t)OBJECT(object)->screen_y - 20,
				OBJECT(object)->height_whole, 0u, 0u, 8u);
			kt_look(object, --t->life ? KL_VENDOR : KL_VENDOR_DONE);
			t->stay = 0x40u;
			t->step = t->life ? 3u : 5u;
			kt_log(object, "drink stall hands a drink out");
			break;
		case 3:                 /* (until his drink is taken; then a rest, and again) */
			if (t->its_hat != 0u && OBJECT(t->its_hat)->flags != 0u && (OBJECT(t->its_hat)->kind & 0x7Fu) == GOON_KIND
				&& goon_of(t->its_hat)->type == KT_DRINK_TYPE && goon_of(t->its_hat)->step >= 30u && goon_of(t->its_hat)->step <= 32u)
				break;
			t->step = 4u;
			break;
		case 4:
			if (--t->stay == 0u)
			{
				OBJECT(object)->flags |= 2u;
				t->step = 1u;
			}
			break;
		default:
			break;
		}
		kt_passed(object, t, 0);
		break;
	case KT_EATER:
		if (t->step == 0u)
		{
			kt_look(object, KL_EATER);
			t->step = 1u;
		}
		else if (t->step == 1u)         /* (his food, 24 to his left and 16 up: a player walking into it eats it) */
		{
			const unsigned player = kt_toucher(object, -24, 8, 16, 16, 0, 32, 0);

			if (player < NOBODY && mod_give_thing(object, KT_CAKE, player, 16u))
			{
				kt_look(object, KL_EATER_DONE);
				t->step = 2u;
				kt_log(object, "man's food is eaten");
			}
		}
		kt_passed(object, t, 0);
		break;
	case KT_CARRIER:
	case KT_GIRL:
		{
			const bool girl = t->variant == KT_GIRL;

			switch (t->step)
			{
			case 0:                 /* (walking in: 64 frames, a pixel a frame) */
				kt_look(object, girl ? KL_GIRL_WALK : KL_CARRIER_WALK);
				OBJECT(object)->x_speed = -0x100;
				face(object, -1);
				t->stay = 0x40u;
				t->step = 1u;
				break;
			case 1:
			case 2:                 /* (... then standing 256 frames) */
			case 3:                 /* (... then walking off, still with it) */
				if (t->step != 2u)
					move_object(object);
				if (OBJECT(object)->frame_time == 0u)
					kt_look(object, t->sweep_way);
				if (t->step == 1u && (--t->stay == 0u || (girl && g_girls_leaving >= 0x80u)))
				{
					stand_still(object);
					kt_look(object, girl ? KL_GIRL_STAND : KL_CARRIER_STAND);
					t->stay = 0x100u;
					t->step = 2u;
				}
				else if (t->step == 2u && --t->stay == 0u)
				{
					kt_look(object, girl ? KL_GIRL_WALK : KL_CARRIER_WALK);
					OBJECT(object)->x_speed = girl ? -0x180 : -0x100;
					if (girl && ((g_girls_leaving++ & 0x7Fu) == 0u) == (t->bob >= 0x80u))
						OBJECT(object)->x_speed = 0x180;
					face(object, OBJECT(object)->x_speed);
					t->step = 3u;
				}
				/* (what she holds out, 20 in front of her: a player walking into it eats it; his hammer, to an extra
				   character with nothing in hand that touches him and presses attack) */
				if (girl)
				{
					const unsigned player = kt_toucher(object, 20, 4, 4, 4, 0, 16, 0);

					if (player < NOBODY && mod_give_thing(object, KT_HOT_DOG, player, 32u))
					{
						g_girls_leaving |= 0x80u;       /* (the other, still walking in, stops at once) */
						stand_still(object);
						kt_look(object, KL_GIRL_DROP);
						t->stay = (uint16_t)kt_time(KL_GIRL_DROP);
						t->step = 4u;
						kt_log(object, "girl's hot dog is eaten");
					}
				}
				else
				{
					for (unsigned player = 0; player < SEATS; player++)
					{
						const uint8_t pressed = player_inputs(player) & (uint8_t)~player_inputs_last_frame(player);

						if (in_play(player) && mod_player_character[player] >= 4u && mod_weapon(player) == 0u && (pressed & 0x20u) != 0u
							&& kt_toucher(object, 0, 8, 8, 8, 0, 48, 1) == player && mod_give_thing(object, mod_butte() ? BT_SLINGSHOT : KT_HAMMER, player, 32u))
						{
							stand_still(object);
							kt_look(object, KL_CARRIER_PUT);
							t->stay = (uint16_t)kt_time(KL_CARRIER_PUT);
							t->step = 4u;
							kt_log(object, mod_butte() ? "Nelson hands the slingshot over" : "Milhouse hands the hammer over");
							break;
						}
					}
				}
				break;
			case 4:                 /* (put down, dropped: then off without it) */
				if (--t->stay == 0u)
				{
					kt_look(object, girl ? KL_GIRL_OFF : KL_CARRIER_OFF);
					OBJECT(object)->x_speed = -0x180;
					if (girl && ((g_girls_leaving++ & 0x7Fu) == 0u) == (t->bob >= 0x80u))
						OBJECT(object)->x_speed = 0x180;
					face(object, OBJECT(object)->x_speed);
					t->step = 5u;
				}
				break;
			default:
				move_object(object);
				if (OBJECT(object)->frame_time == 0u)
					kt_look(object, t->sweep_way);
				break;
			}
			kt_passed(object, t, 32);
		}
		break;
	case KT_CRAWLER:        /* (his moves in turn; then gone) */
		if (t->stay == 0u)
		{
			if (t->paces >= 5u)
			{
				kt_gone(object, t);
				return;
			}
			OBJECT(object)->x_speed = k_crawl[t->paces].speed;
			kt_look(object, k_crawl[t->paces].look);
			t->stay = k_crawl[t->paces].frames;
			t->paces++;
		}
		move_object(object);
		if (OBJECT(object)->frame_time == 0u)
			kt_look(object, t->sweep_way);
		t->stay--;
		if ((int16_t)OBJECT(object)->screen_x > 0x1C0 || (int16_t)OBJECT(object)->screen_x < 0x40)
			kt_gone(object, t);
		break;
	case KT_SWOOPER:        /* (down at a slant, slower and slower, 64 frames; then up and away, faster and faster) */
		if (t->step == 0u)
		{
			OBJECT(object)->x_speed = 0x20;
			OBJECT(object)->y_speed = 0x80;
			OBJECT(object)->height_speed = -0x300;
			t->stay = 0x40u;
			t->step = 1u;
		}
		OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed + (t->step == 1u ? 0x0C : 0x08));
		move_object_with_height(object);
		if (OBJECT(object)->frame_time == 0u)
			kt_look(object, KL_BIRD);
		if (--t->stay == 0u)
		{
			if (t->step == 2u)
			{
				kt_gone(object, t);
				return;
			}
			OBJECT(object)->x_speed = 0x100;
			OBJECT(object)->height_speed = 0;
			t->stay = 0x60u;
			t->step = 2u;
		}
		if ((int16_t)OBJECT(object)->screen_x > 0x1C0)
			kt_gone(object, t);
		break;
	default:                /* (a leaf, drifting down to the ground) */
		OBJECT(object)->x += 0x20u;
		if (OBJECT(object)->height_whole <= 1u)
			kt_gone(object, t);
		else
			OBJECT(object)->height = (uint16_t)(OBJECT(object)->height - 0x100u);
		if (OBJECT(object)->frame_time == 0u)
			kt_look(object, KL_LEAF);
		break;
	}
}

/* the list's record of one of them: where it is on the screen (its place across the map, as the list's things) */
static uint32_t krusty_thing(const uint8_t *record, int screen_x, int depth)
{
	const unsigned which = record[7], param = record[8];
	static const uint8_t k_prop_looks[3] = { KL_SMOKE, KL_MOUSE, KL_CAT };     /* (that game's props 08, 0A, 0B) */
	uint32_t object;
	unsigned look;

	if (mod_butte() && which >= 16u)        /* (Springfield Butte's own: its section) */
		return butte_thing(record, screen_x, depth);
	if (mod_dreamland())                    /* (Dreamland's: its section) */
		return dreamland_thing(record, screen_x, depth);
	if (mod_channel6() && which >= 40u)     /* (Channel 6's own: its section; its trees are Krustyland's) */
		return channel6_thing(record, screen_x, depth);
	if (mod_forest())                       /* (the forest's: its section) */
		return forest_thing(record, screen_x, depth);
	if (which == 9u)
		g_girls_leaving = 0u;
	if (which == 10u && param == 2u)        /* (that game's scripts: 2 the crawling man, from the screen's left side
	                                           at the back, behind the scenery's front) */
	{
		object = kt_make(KT_CRAWLER, 0u, 0x44 + 0x20, 0x116 - 0x88 + mod_simpsons_camera_y(), 0u, KL_CRAWL);
		if (object)
			goon_of(object)->front = 2u;
		return object;
	}
	if (which == 10u)                       /* (3 the bluebird, from 160 up near the screen's right side) */
		return kt_make(KT_SWOOPER, 0u, 0x140 + 0x20, 0x80 - 0x88 + mod_simpsons_camera_y(), 0xA0u, KL_BIRD);
	look = which == KT_PROP ? (param >= 0x08u && param <= 0x0Bu && param != 0x09u ? k_prop_looks[param == 0x08u ? 0 : param - 0x09u]
		: KL_SMOKE)
		: which == KT_TREE ? KL_TREE : which == KT_CART ? KL_CART : which == KT_GORILLA ? KL_GORILLA_PEEK_2
		: which == KT_CAGE ? KL_BARS : which == 5u ? KL_SHUT : which == 6u ? KL_VENDOR : which == 7u ? KL_EATER
		: which == 8u ? KL_CARRIER_WALK : KL_GIRL_WALK;
	/* (the record's 'which' from mod/tools/build_stage.py, 0 to 9, as KT_ has them, the bear's place skipped) */
	object = kt_make(which >= 5u ? which + 1u : which, param, screen_x, depth, record[5], look);
	if (object == 0u)
		return 0u;
	goon_of(object)->timer = 2u;    /* (its place on the screen is known from its second frame) */
	if (which == KT_GIRL - 1u && param < 0x80u && players() > 2u)   /* (her friend, 48 to her right) */
	{
		const uint32_t friend = kt_make(KT_GIRL, 0x81u, screen_x + 48, depth, record[5], KL_GIRL_WALK);

		if (friend)
			goon_of(friend)->timer = 2u;
	}
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "thing %u frame %llu: %s thing %u (param %02x) comes\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame, mod_channel6() ? "Channel 6's" : mod_butte() ? "Springfield Butte's" : "Krustyland's",
			goon_of(object)->variant, param);
	return object;
}

/* ---- Springfield Butte's things ----

   Springfield Butte's things of its list 1 that Krustyland has not (that game's objects/boulder.c, stage_props.c,
   scripted_object.c, items.c), objects of the fourth group (or the second) that show a look of their block (type
   BT_TYPE, in the stage's palette: mod/tools/mapping.py, BUTTE_LOOKS, its own from BL_ROCK on) and do what they do
   there. Its tree, its carrier (Nelson, with his slingshot) and its running animal are Krustyland's, on its block.
   The stage's file has a record of type THING for each, its 'way' which from 16 on (mod/tools/build_stage.py,
   BUTTE_OWN_THINGS), its number that game's param, its height its z:
     16 a gorge rock (gorge_rock_update), lying on the strip across the river: walked into or hit, it breaks; an
        extra character that walks into it trips (objects/mod_pickups.c, mod_stumble)
     17 the boulder (boulder_update, its param 0): unseen at 240 up, it shows after 16 frames and drops at 32, under
        a gravity of 3/16, onto the floor (its sound, 6500); then it bounces off toward the front, 3 a frame and up
        at 4, growing as it comes (its zoom a step a frame, to twice its size), a bounce on each floor it comes down on (its
        sound; 1 toward the front, up at 2); over the gorge it falls to the foot (no further down the screen than that
        game's y 40), 96 frames, and is gone. Falling
        and bouncing over a floor it knocks players up (two bars) and strikes enemies (8 of their life)
     18 a prop (prop_update, its 9): the bear peeking out of the bushes, behind them; gone once the screen has passed it
     19 that game's script 1 (scripted_object): the bluebird out of the distance, from 0E0 across and 80 up the
        screen, a pixel a frame to the right and down the screen at a half, turning up, an eighth more each frame,
        going from four times its size to its own in 48 frames, flying off; gone 96 frames later
     20 Sideshow Bob with his cart (sideshow_bob_update): he walks in, a pixel a frame, 64 frames, stands 256 and walks
        off to the left; a player that walks into his roast (not striking) eats it, and he walks off without it,
        faster
   Their places are turned as Krustyland's things' are. */
enum { BL_ROCK = 38, BL_ROCK_BREAK, BL_BOULDER, BL_PEEK, BL_BIRD, BL_HIVE, BL_BOB_WALK, BL_BOB_STAND, BL_BOB_DROP, BL_BOB_OFF,
	BL_LOG, BL_DEBRIS };
#define BT_ROAST 4u                     /* (the foods' numbers: the roast) */

static uint32_t bt_make(unsigned which, unsigned param, int screen_x, int depth, unsigned height, unsigned look)
{
	const uint32_t object = kt_make_of(BT_TYPE, which, param, screen_x, depth, height, look);

	if (object != 0u)
		goon_of(object)->timer = 2u;    /* (its place on the screen is known from its second frame) */
	return object;
}

/* one of them put in from its record (mod_springfield_take) */
static uint32_t butte_thing(const uint8_t *record, int screen_x, int depth)
{
	const unsigned which = record[7], param = record[8], height = record[5];
	uint32_t object = 0u;

	switch (which)
	{
	case 16u:
		object = bt_make(BT_ROCK, param, screen_x, depth, height, BL_ROCK);
		if (object)
			OBJECT(object)->flags |= 0x02u;
		break;
	case 17u:
		object = bt_make(BT_BOULDER, param, screen_x, depth, height, BL_BOULDER);
		if (object)
			OBJECT(object)->flags &= (uint8_t)~0x80u;       /* (unseen until it is about to drop) */
		break;
	case 18u:
		object = bt_make(BT_PEEK, param, screen_x, depth, height, BL_PEEK);
		if (object)
			goon_of(object)->front = 2u;    /* (behind the bushes, the scenery's front) */
		break;
	case 19u:               /* (its script's own place) */
		object = bt_make(BT_SWOOPER, param, 0xE0 + 0x20, 0x80 - 0x88 + mod_simpsons_camera_y(), 0u, BL_BIRD);
		if (object)
			goon_of(object)->zoom = 0x10u;
		break;
	default:
		object = bt_make(BT_BOB, param, screen_x, depth, height, BL_BOB_WALK);
		break;
	}
	if (object && getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "thing %u frame %llu: Springfield Butte's thing %u (param %02x) comes\n",
			(unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u), (unsigned long long)tmnt_board.frame, which, param);
	return object;
}

/* the boulder's floor where it is, in pixels (-1 over the gorge: no floor) */
static int bt_floor(uint32_t object)
{
	const int cell = mod_simpsons_floor_under(object);

	return cell < 0 || cell == 0xFF ? -1 : 8 * cell;
}

static void butte_boulder(uint32_t object, goon *t)
{
	const int floor = bt_floor(object);
	const bool striking = t->step == 1u || (t->step == 2u && floor >= 0);

	switch (t->step)
	{
	case 0:                 /* (unseen 16 frames, seen 16, then it drops) */
		if (t->stay == 0u)
			t->stay = 0x20u;
		if (t->stay == 0x10u)
			OBJECT(object)->flags |= 0x80u;
		if (--t->stay == 0u)
		{
			OBJECT(object)->height_speed = 0;
			t->step = 1u;
		}
		break;
	case 1:                 /* (falling onto the floor under it) */
		OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed - 0x30);
		move_object_with_height(object);
		if ((int)OBJECT(object)->height_whole <= (floor >= 0 ? floor : 0x50) && OBJECT(object)->height_speed < 0)
		{
			OBJECT(object)->height = (uint16_t)((floor >= 0 ? floor : 0x50) << 8);
			effect(0x6500u, 0u);
			OBJECT(object)->y_speed = -0x300;
			OBJECT(object)->height_speed = 0x400;
			t->zoom = 0x40u;
			t->stay = 0x60u;
			t->step = 2u;
			kt_log(object, "boulder lands");
		}
		break;
	default:                /* (bouncing off toward the front, smaller and smaller; over the gorge, falling out of sight) */
		if (t->zoom > 0x20u)
			t->zoom--;
		OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed - 0x20);
		if (OBJECT(object)->height_speed < -0x400)
			OBJECT(object)->height_speed = -0x400;
		if (floor >= 0)
		{
			move_object_with_height(object);
			if ((int)OBJECT(object)->height_whole <= floor && OBJECT(object)->height_speed < 0)
			{
				OBJECT(object)->height = (uint16_t)(floor << 8);
				effect(0x6500u, 0u);
				OBJECT(object)->y_speed = -0x100;
				OBJECT(object)->height_speed = 0x200;
			}
		}
		else
		{
			/* (no floor under it: it falls to the foot, no further down the screen than that game's y 40) */
			const int drop = OBJECT(object)->height_speed;

			if ((int16_t)OBJECT(object)->screen_y < 0x40 - 0x88 + mod_simpsons_camera_y())
				OBJECT(object)->y_speed = 0;
			move_object(object);
			OBJECT(object)->height = (uint16_t)((int)OBJECT(object)->height + drop > 0 ? (int)OBJECT(object)->height + drop : 0);
			if (--t->stay == 0u)
			{
				effect(0x6500u, 0u);
				kt_log(object, "boulder is gone into the gorge");
				kt_gone(object, t);
				return;
			}
		}
		break;
	}
	if (striking && (tmnt_board.frame & 1u) == 0u)
		kt_strikes(object, true, 2u);
	else
		kt_strikes(object, false, 0u);
	if (striking && (tmnt_board.frame & 1u) != 0u)
		kt_hit_enemies(object, 16, 8, 0x0814u, 0x0402u);
	if (OBJECT(object)->frame_time == 0u)
		kt_look(object, BL_BOULDER);
	kt_passed(object, t, 32);
}

static void butte_bob(uint32_t object, goon *t)
{
	switch (t->step)
	{
	case 0:                 /* (walking in: 64 frames, a pixel a frame) */
		OBJECT(object)->x_speed = -0x100;
		face(object, -1);
		t->stay = 0x40u;
		t->step = 1u;
		break;
	case 1:
	case 2:                 /* (... then standing 256 frames) */
	case 3:                 /* (... then walking off, still with it) */
		if (t->step != 2u)
			move_object(object);
		if (OBJECT(object)->frame_time == 0u)
			kt_look(object, t->sweep_way);
		if (t->step == 1u && --t->stay == 0u)
		{
			stand_still(object);
			kt_look(object, BL_BOB_STAND);
			t->stay = 0x100u;
			t->step = 2u;
		}
		else if (t->step == 2u && --t->stay == 0u)
		{
			kt_look(object, BL_BOB_WALK);
			OBJECT(object)->x_speed = -0x100;
			t->step = 3u;
		}
		/* (his roast on the cart, 48 in front of him: a player walking into it eats it) */
		{
			const unsigned player = kt_toucher(object, 48, 8, 8, 8, 0, 48, 0);

			if (player < NOBODY && mod_give_thing(object, BT_ROAST, player, 32u))
			{
				stand_still(object);
				kt_look(object, BL_BOB_DROP);
				t->stay = (uint16_t)kt_time(BL_BOB_DROP);
				t->step = 4u;
				kt_log(object, "Sideshow Bob's roast is eaten");
			}
		}
		break;
	case 4:                 /* (handed over: then off without it) */
		if (--t->stay == 0u)
		{
			kt_look(object, BL_BOB_OFF);
			OBJECT(object)->x_speed = -0x200;
			t->step = 5u;
		}
		break;
	default:
		move_object(object);
		if (OBJECT(object)->frame_time == 0u)
			kt_look(object, t->sweep_way);
		break;
	}
	kt_passed(object, t, 32);
}

/* ---- Springfield Butte's boss, the bear ----

   As there (its bosses/bear.c, with its tables), his places that game's turned as the list's are. Once the screen has
   come to 1752 he is put in at his place in his cave (2152 across, that game's y E0 on the screen), unseen, behind
   the logs piled over its mouth (eleven, stage parts of his: object_1e_part_offsets). Once the screen has stopped at
   the stage's end, the stage's tune fades (FD00); 60 frames on he stirs; 30 more and his tune (8E00, the stage's
   part 9); the logs shake (2 up every other 4 frames, 16 frames of 32) until, 220 frames later, he breaks out: seen,
   his sound (7000), the logs flying off each its way (bear_part_flights, under a gravity of 3/8, bouncing at half
   their speed, gone past the screen's foot). He steps out down to the left, 40 frames (his voice, 3F37), roars
   (7400) and stands 60 frames. Then, as there: every so often (150 frames less 16 a player) he winds up and charges
   across the arena (3.75 to 4.2 a frame by the rank), striking, and gets up again at its side; else he picks a
   player (now and then at random) and walks at a point 38 in front of it (1.25 to 1.7 a frame by the rank), each of
   his steps a stomp that shakes the screen (7500) and now and then brings a boulder down; in reach (48 across, 8
   deep: 6A00) he rears up for a pause by the players (at once once hurt 16 since, or with a player in the air) and
   swipes, a blow that knocks down, out of the blows' reach but on its stroke. A player down, he taunts. Hit (6600,
   his flash), he flinches; once he has lost more than 12 since, he is knocked away and lands, bringing boulders
   down by the rank, half the time bouncing again, and gets up slowly. His life 224 (16 more a player past four); the
   blow that leaves it at or under the players' mark (64, 32, 16, 0 for 1 to 4) knocks him away beaten (0000, his
   defeat's tune 9800): he lies, puffs into smoke (6C00) and turns into the man in the bear suit, who lies 120
   frames and blinks out; then the stage is over (its closing scene). */
#define BEAR_TYPE       75u
#define BEAR_X          2152    /* (his place across the stage there; his y E0 on the screen) */
#define BEAR_ARENA_LEFT  (0x70 + 0x20)
#define BEAR_ARENA_RIGHT (0x140 + 0x20)
enum { BA_WALK, BA_SWIPE, BA_FLINCH, BA_FLINCH_BEHIND, BA_LONG_GET_UP, BA_KNOCKED, BA_BEATEN, BA_PEEK, BA_GET_UP, BA_ROAR,
	BA_REAR, BA_WIND_UP, BA_CHARGE, BA_MAN, BA_PUFF };
enum { BS_WAIT, BS_STIR, BS_BREAK, BS_STEP_OUT, BS_ROAR, BS_CHOOSE, BS_WALK, BS_SWIPE, BS_WIND_UP, BS_CHARGE, BS_FLINCH,
	BS_KNOCKED, BS_LYING, BS_GET_UP, BS_GOT_UP, BS_REAR, BS_BEATEN, BS_CHANGE, BS_MAN, BS_GONE };
static const uint8_t k_bear_walk_speeds[16] = { 0x28, 0x29, 0x2A, 0x2B, 0x2C, 0x2D, 0x2E, 0x2F, 0x30, 0x32, 0x32, 0x33, 0x34,
	0x35, 0x36, 0x37 };   /* (03DE70) */
static const uint16_t k_bear_charge_speeds[8] = { 0x3C0, 0x3D0, 0x3E0, 0x3F0, 0x400, 0x410, 0x420, 0x430 };  /* (03DE80) */
static const uint8_t k_bear_delays[4] = { 0x28, 0x28, 0x1E, 0x1C };       /* (03DE64: his swipe's pause by the players) */
static const uint8_t k_bear_beaten[4] = { 0x40, 0x20, 0x10, 0x00 };       /* (03DE68) */
static const uint8_t k_bear_pieces[4] = { 0x20, 0x26, 0x29, 0x2C };       /* (03DE6C: his gauge's piece by the players) */
/* (his logs: their places from his (object_1e_part_offsets, 03DE2C: across, up the screen, up), and their flights
   (bear_part_flights, 03DE9C: across, up the screen and up, in 256ths)) */
static const int8_t k_bear_logs[11][3] = { { 16, 16, 0 }, { 8, 8, 0 }, { 0, 0, 0 }, { 16, 16, 16 }, { 8, 8, 16 }, { 0, 0, 16 },
	{ 16, 16, 32 }, { 8, 8, 32 }, { 16, 16, 48 }, { 8, 8, 48 }, { 16, 16, 64 } };
static const int16_t k_bear_flights[11][3] = { { 0x080, -0x100, 0x500 }, { -0x380, -0x200, 0x600 }, { 0x280, -0x400, 0x600 },
	{ -0x400, -0x200, 0x400 }, { 0x180, -0x400, 0x500 }, { -0x100, -0x100, 0x500 }, { -0x080, -0x200, 0x400 },
	{ 0x200, -0x400, 0x600 }, { -0x080, -0x200, 0x300 }, { -0x200, -0x400, 0x400 }, { 0x280, -0x100, 0x400 } };

static struct
{
	uint32_t object;
	bool put, beaten, broken, taunted;
	uint8_t flinch_life, attack_life, full, bounced, stomp;
	unsigned shade, charge_timer, walk_frame;
	int shake;                      /* (the logs' shake: up 2 on its every other 4 frames) */
} g_bear;

static void bear_log_line(uint32_t object, const char *what)
{
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "goon %u frame %llu: the bear %s (life %u)\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame, what, goon_of(object)->life);
}

static void bear_state(uint32_t object, goon *g, unsigned state, unsigned wait, int animation)
{
	stand_still(object);
	if (animation >= 0)
		replay(object, g, (unsigned)animation);
	g->step = (uint8_t)state;
	g->timer = (uint8_t)wait;
	g->lying = (uint16_t)(animation >= 0 ? time_of((unsigned)animation) : 0u);
}

/* a boulder his stomps or his landings bring down: from 128 up at the back of the scene, somewhere across */
static void bear_drop_boulder(uint32_t object)
{
	const uint32_t boulder = kt_make_of(BT_TYPE, BT_FALLING, 0u, (int)((roll(object) & 0x1Fu) * 8u) + 0x60 + 0x20,
		0xF0 - 0x88 + mod_simpsons_camera_y(), 0x80u, BL_BOULDER);

	if (boulder)
	{
		goon_of(boulder)->timer = 0u;
		OBJECT(boulder)->height_speed = 0;
	}
}

static void bear_enter(uint32_t object, goon *g)
{
	const unsigned life = 0xE0u + 0x10u * (players_all() - players());

	memset(&g_bear, 0, sizeof(g_bear));
	g_bear.object = object;
	g_bear.put = true;
	OBJECT(object)->flags = 0x01u;          /* (unseen, out of the blows' reach) */
	OBJECT(object)->health_bars = 0x40u;
	OBJECT(object)->health = 0x10u;
	OBJECT(object)->depth = 12u;
	face(object, -1);
	g->life = (uint8_t)(life < 0xFFu ? life : 0xFFu);
	g_bear.flinch_life = g_bear.attack_life = g_bear.full = g->life;
	g_bear.shade = 5u;
	mod_boss_reset();
	g->target = NOBODY;
	for (unsigned log = 0; log < 11u; log++)        /* (the logs over his cave's mouth) */
	{
		const uint32_t piece = kt_make_of(BT_TYPE, BT_LOG, log, BEAR_X - mod_simpsons_camera_x() + 96 + k_bear_logs[log][0],
			0xE0 - 0x88 + mod_simpsons_camera_y() + k_bear_logs[log][1], (unsigned)k_bear_logs[log][2], BL_LOG);

		if (piece)
			goon_of(piece)->timer = 0u;
	}
	bear_state(object, g, BS_WAIT, 0u, BA_REAR);
	OBJECT(object)->routine = BEAR;
	bear_log_line(object, "waits in his cave");
}

/* the knock that sends him away: up 5, 3.5 across away from his hitter (or from the side he is near) */
static void bear_knock(uint32_t object, int from_x, int across_speed, int up)
{
	const int x = (int16_t)OBJECT(object)->screen_x;
	int speed = from_x > x ? -across_speed : across_speed;

	if (x > BEAR_ARENA_RIGHT - 0x10)
		speed = -across_speed;
	else if (x < BEAR_ARENA_LEFT + 0x10)
		speed = across_speed;
	OBJECT(object)->x_speed = (int16_t)speed;
	OBJECT(object)->y_speed = 0;
	OBJECT(object)->height_speed = (int16_t)up;
}

static void bear_hit(uint32_t object, goon *g)
{
	const uint32_t attacker = 0x60000u | OBJECT(object)->attacker;
	const bool by_player = is_seat_object(attacker);
	const unsigned move = (OBJECT(object)->hit & 0x7Fu) % 12u;
	const unsigned blow = g->thrown_blow ? g->thrown_blow : by_player ? player_blow(seat_of(attacker), move) : 0u;
	const unsigned takes = blow_takes(by_player, blow ? blow >> 8 : 4u);
	const int from_x = by_player ? (int16_t)OBJECT(attacker)->screen_x : (int16_t)OBJECT(object)->screen_x;
	const bool charging = g->step == BS_CHARGE;

	g->thrown_blow = 0u;
	OBJECT(object)->routine = BEAR;
	OBJECT(object)->health_bars = 0x40u;
	OBJECT(object)->health = 0x10u;
	OBJECT(object)->flags &= (uint8_t)~0x0Eu;
	g->hitter = by_player ? (uint8_t)(seat_of(attacker) + 1u) : 0u;
	g->life = (uint8_t)(g->life > takes ? g->life - takes : 0u);
	effect(0x6600u, 0xA8u);
	mod_boss_effect(MOD_BUTTE_HIT);         /* (his flash) */
	if (g->life <= k_bear_beaten[players() - 1u])
	{
		g->life = 0u;
		mod_music(0u);
		mod_music(0x9800u);             /* (his defeat's tune) */
		if (g->hitter && g->hitter <= 4u)
			queue_job((uint16_t)(0x400u | TABLE8(attack_hit_jobs, 3u - ((g->hitter - 1u) & 3u))));
		else if (g->hitter)
			add_point_to_score(SEAT_RECORD(g->hitter - 1u) + 6u);
		if (g->hitter)    /* (and the Japanese set's own for it: JAPANESE SCORES) */
			japanese_points(g->hitter - 1u, 7u);
		bear_state(object, g, BS_BEATEN, 0u, BA_KNOCKED);
		bear_knock(object, from_x, 0x380, 0x500);
		bear_log_line(object, "is beaten");
		return;
	}
	bear_log_line(object, "is hit");
	if (charging)                   /* (hit charging: his flash, and on) */
	{
		OBJECT(object)->flags |= 0x02u;
		return;
	}
	if ((uint8_t)(g_bear.flinch_life - g->life) <= 0x0Cu)
	{
		/* (from behind: the hitter facing the way he faces) */
		const bool behind = by_player && ((OBJECT(attacker)->flags ^ OBJECT(object)->flags) & 0x40u) == 0u;

		bear_state(object, g, BS_FLINCH, 0u, behind ? BA_FLINCH_BEHIND : BA_FLINCH);
		return;
	}
	g_bear.flinch_life = g->life;
	g_bear.bounced = 0u;
	mod_stage_shake(8u);
	bear_state(object, g, BS_KNOCKED, 0u, BA_KNOCKED);
	bear_knock(object, from_x, 0x380, 0x500);
}

/* his colours by his life, as there (boss_shade_by_vitality, row 3), from his gauge's five pieces by the players */
static void bear_shade(goon *g)
{
	const unsigned piece = k_bear_pieces[players() - 1u];
	const uint8_t over = (uint8_t)(g->life - (uint8_t)(g_bear.full - 5u * piece));
	unsigned level = 1u, threshold = piece;

	if (g->life == 0u)
		g_bear.shade = 0u;
	else if (over < 0x80u)
	{
		while (threshold < over && level < 5u)
		{
			threshold += piece;
			level++;
		}
		if (level < g_bear.shade)
			g_bear.shade = level;
	}
	mod_boss_shade(g_bear.shade);
}

static bool bear_over(goon *g)
{
	return g->lying == 0u || --g->lying == 0u;
}

static void bear_choose(uint32_t object, goon *g, unsigned wait)
{
	OBJECT(object)->flags |= 0x02u;
	OBJECT(object)->flags &= (uint8_t)~0x0Cu;
	bear_state(object, g, BS_CHOOSE, wait, -1);
}

/* (his bounds: the arena's) */
static bool bear_keep_in(uint32_t object)
{
	const int next = (int16_t)OBJECT(object)->screen_x + (OBJECT(object)->x_speed >> 8);

	if ((next <= BEAR_ARENA_LEFT && OBJECT(object)->x_speed < 0) || (next >= BEAR_ARENA_RIGHT && OBJECT(object)->x_speed > 0))
	{
		OBJECT(object)->x_speed = 0;
		return true;
	}
	return false;
}

/* each frame he thinks (standing, choosing, walking, rearing): his charge's count, and a charge when it is up */
static bool bear_charge_check(uint32_t object, goon *g)
{
	const unsigned count = players() > 4u ? 4u : players();
	bool down = false;

	for (unsigned player = 0; player < SEATS; player++)
		down = down || (in_play(player) && OBJECT(SEAT_OBJECT(player))->routine == 4u);
	if (++g_bear.charge_timer < 0x96u - 16u * count || (count == 1u && down))
		return false;
	g_bear.charge_timer = 0u;
	effect(0x7400u, 0u);
	if ((int16_t)OBJECT(object)->screen_x < 0x58 + 0x20)
		face(object, 1);
	else if ((int16_t)OBJECT(object)->screen_x > 0x162 + 0x20)
		face(object, -1);
	bear_state(object, g, BS_WIND_UP, 0u, BA_WIND_UP);
	bear_log_line(object, "charges");
	return true;
}

static void bear(uint32_t object, goon *g)
{
	const uint8_t state = g->step;

	bear_shade(g);
	switch (state)
	{
	case BS_WAIT:           /* (until the screen has stopped at the stage's end: the stage's tune fades) */
		if (mod_simpsons_camera_x() < mod_simpsons_camera_most() - 1)
			break;
		mod_music(0u);
		effect(0xFD00u, 0u);
		bear_state(object, g, BS_STIR, 0x3Cu, BA_REAR);
		break;
	case BS_STIR:
		if (--g->timer == 0u)
			bear_state(object, g, BS_BREAK, 0xFAu, BA_REAR);
		break;
	case BS_BREAK:          /* (his tune; the logs shaking; then he breaks out; rearing all the while) */
		if (bear_over(g))
		{
			replay(object, g, BA_REAR);
			g->lying = (uint16_t)time_of(BA_REAR);
		}
		if (g->timer == 0xDCu)
		{
			mod_music(0x8E00u);
			bear_log_line(object, "stirs: his tune");
		}
		if (g->timer > 0x4Bu)
			g_bear.shake = ((g->timer & 0x10u) == 0u) && ((g->timer & 4u) != 0u) ? 2 : 0;
		else if (g->timer == 0x4Bu)
		{
			g_bear.shake = 0;
			g_bear.broken = true;
			OBJECT(object)->flags |= 0x80u;
			replay(object, g, BA_REAR);     /* (seen from its start: its seventh and ninth frames' sprite list, 06D770,
			                                   is placed 62 across and 125 down of the others', which the taunt and the
			                                   pause before a swipe never come to) */
			g->lying = (uint16_t)time_of(BA_REAR);
			OBJECT(object)->y += 0x10u << 8;
			effect(0x7000u, 0u);
			bear_log_line(object, "breaks out of his cave");
		}
		if (--g->timer == 0u)
		{
			bear_state(object, g, BS_STEP_OUT, 0x28u, BA_WALK);
			OBJECT(object)->x_speed = -0x100;
			OBJECT(object)->y_speed = -0x100;
		}
		break;
	case BS_STEP_OUT:
		move_object(object);
		if (g->timer == 0x26u)
			effect(0x3F37u, 0u);
		if (--g->timer == 0u)
		{
			effect(0x7400u, 0u);
			OBJECT(object)->flags |= 0x02u;
			bear_state(object, g, BS_ROAR, 0x3Cu, BA_ROAR);
		}
		break;
	case BS_ROAR:
	case BS_REAR:           /* (his roar, his taunt, or his pause before a swipe) */
		if (state == BS_ROAR && bear_charge_check(object, g))
			break;
		if (--g->timer != 0u)
			break;
		if (state == BS_REAR)
		{
			strike(object, g, BA_SWIPE);
			OBJECT(object)->damage = 0x203u;
			OBJECT(object)->attack |= 4u;   /* (it knocks down) */
			g->step = BS_SWIPE;
			g->lying = (uint16_t)time_of(BA_SWIPE);
			g_bear.attack_life = g->life;
			break;
		}
		bear_choose(object, g, 0x10u);
		break;
	case BS_CHOOSE:
		if (bear_charge_check(object, g))
			break;
		if (g->timer != 0u && --g->timer != 0u)
			break;
		{
			const unsigned slot = roll(object);

			g->target = (uint8_t)((slot & 8u) == 0u && in_play(slot & 3u) ? slot & 3u : nearest_player(object));
		}
		bear_state(object, g, BS_WALK, 0u, BA_WALK);
		g_bear.walk_frame = 0u;
		g_bear.taunted = false;
		break;
	case BS_WALK:
		{
			uint32_t target;
			int dx, dy;

			if (bear_charge_check(object, g))
				break;
			if (g->target >= NOBODY || !in_play(g->target))
				g->target = (uint8_t)nearest_player(object);
			if (g->target >= NOBODY)
			{
				stand_still(object);
				break;
			}
			target = SEAT_OBJECT(g->target);
			/* (his steps: a stomp on each, now and then a boulder down) */
			if (g_bear.walk_frame == 16u || g_bear.walk_frame == 49u)
			{
				mod_stage_shake(4u);
				effect(0x7500u, 0u);
				/* (the Japanese set's boulder rarer: from 8000, not 3000) */
				if ((unsigned)(uint8_t)(rank() * 8u) * roll(object) >= (JAPANESE(BOSSES) ? 0x8000u : 0x3000u))
					bear_drop_boulder(object);
			}
			g_bear.walk_frame = (g_bear.walk_frame + 1u) % 65u;
			if ((tmnt_board.frame & 7u) == 0u)     /* (every 8th frame, his aim: 38 in front of it) */
			{
				const unsigned speed = 8u * k_bear_walk_speeds[(rank() >> 1) & 15u];

				dx = across(object, target);
				dy = in_depth(object, target);
				dx += dx > 0 ? -0x26 : 0x26;
				{
					const int ax = abs(dx), ay = abs(dy), length = ax > ay ? ax + ay / 2 : ay + ax / 2;

					if (length > 2)
					{
						OBJECT(object)->x_speed = (int16_t)(dx * (int)speed / length);
						OBJECT(object)->y_speed = (int16_t)(dy * (int)speed / length);
					}
					else
						stand_still(object);
				}
				face(object, across(object, target));
			}
			bear_keep_in(object);
			move_object(object);
			for (unsigned player = 0; player < SEATS; player++)     /* (a player down: a taunt) */
				if (!g_bear.taunted && in_play(player) && OBJECT(SEAT_OBJECT(player))->routine == 4u)
				{
					g_bear.taunted = true;
					effect(0x7400u, 0u);
					bear_state(object, g, BS_ROAR, 0x3Cu, BA_REAR);
					break;
				}
			if (g->step != BS_WALK)
				break;
			dx = across(object, target);
			dy = in_depth(object, target);
			if (abs(dx) < 0x30 && abs(dy) < 8)     /* (in reach: a pause rearing up, then the swipe) */
			{
				bool airborne = false;

				for (unsigned player = 0; player < SEATS; player++)
					airborne = airborne || (in_play(player) && OBJECT(SEAT_OBJECT(player))->height_whole
						> OBJECT(SEAT_OBJECT(player))->floor_height);
				effect(0x6A00u, 0u);
				face(object, dx);
				bear_state(object, g, BS_REAR, players() > 1u && airborne ? 1u
					: (uint8_t)(g_bear.attack_life - g->life) > 0x10u ? 1u : JAPANESE(BOSSES)
					? mod_japanese_byte("bear_attack_delays_by_players", (players() > 4u ? 4u : players()) - 1u,
						k_bear_delays[(players() > 4u ? 4u : players()) - 1u])
					: k_bear_delays[(players() > 4u ? 4u : players()) - 1u],
					BA_REAR);
			}
		}
		break;
	case BS_SWIPE:          /* (out of the blows' reach but on its stroke; the Japanese set's in reach all through) */
		if (JAPANESE(BOSSES) || (g->lying + 6u <= (uint16_t)time_of(BA_SWIPE) && g->lying + 16u > (uint16_t)time_of(BA_SWIPE)))
			OBJECT(object)->flags |= 0x02u;
		else
			OBJECT(object)->flags &= (uint8_t)~0x02u;
		if (bear_over(g))
			bear_choose(object, g, 0x10u);
		break;
	case BS_WIND_UP:
		OBJECT(object)->flags &= (uint8_t)~0x02u;
		if (!bear_over(g))
			break;
		bear_state(object, g, BS_CHARGE, 0u, BA_CHARGE);
		strike(object, g, BA_CHARGE);
		OBJECT(object)->damage = 0x203u;
		OBJECT(object)->attack |= 4u;
		OBJECT(object)->flags |= 0x02u;
		OBJECT(object)->x_speed = (int16_t)((OBJECT(object)->flags & 0x40u) ? -(int)k_bear_charge_speeds[(rank() >> 2) & 7u]
			: (int)k_bear_charge_speeds[(rank() >> 2) & 7u]);
		break;
	case BS_CHARGE:         /* (across, striking, until the arena's side) */
		if (bear_keep_in(object))
		{
			OBJECT(object)->flags &= (uint8_t)~0x0Eu;
			bear_state(object, g, BS_GOT_UP, 0u, BA_GET_UP);
			break;
		}
		move_object(object);
		if (OBJECT(object)->frame_time == 0u && g->lying <= 1u)
		{
			replay(object, g, BA_CHARGE);
			g->lying = (uint16_t)time_of(BA_CHARGE);
		}
		else
			g->lying = g->lying ? g->lying - 1u : 0u;
		break;
	case BS_FLINCH:
		if (bear_over(g))
			bear_choose(object, g, 1u);
		break;
	case BS_KNOCKED:        /* (away, down; boulders by the rank; half the time a bounce again) */
		bear_keep_in(object);
		if (!fall(object, 0x60))
			break;
		mod_stage_shake(8u);
		{
			const unsigned r = rank(), first = g_bear.bounced == 0u;
			/* (boulders down by the rank; the Japanese set's from a rank or two later) */
			const bool japanese = JAPANESE(BOSSES);
			const unsigned boulders = first ? (r > (japanese ? 0x15u : 0x14u) ? 2u : r > (japanese ? 0x0Du : 0x0Cu) ? 1u : 0u)
				: (r > (japanese ? 0x11u : 0x0Fu) ? 2u : r > 8u ? 1u : 0u);

			for (unsigned each = 0; each < boulders; each++)
				bear_drop_boulder(object);
			if (first && (roll(object) & 1u))
			{
				g_bear.bounced = 1u;
				OBJECT(object)->height_speed = 0x400;
				OBJECT(object)->x_speed = (int16_t)(OBJECT(object)->x_speed < 0 ? -0x280 : 0x280);
				break;
			}
		}
		stand_still(object);
		bear_state(object, g, BS_GET_UP, 0x28u, BA_LONG_GET_UP);
		break;
	case BS_GET_UP:
		if (--g->timer == 0u)
			bear_state(object, g, BS_GOT_UP, 0u, BA_GET_UP);
		break;
	case BS_GOT_UP:
		if (bear_over(g))
			bear_choose(object, g, 3u);
		break;
	case BS_BEATEN:         /* (knocked away beaten; down, he lies) */
		bear_keep_in(object);
		if (!fall(object, 0x60))
			break;
		stand_still(object);
		bear_state(object, g, BS_CHANGE, 0xFFu, BA_BEATEN);
		break;
	case BS_CHANGE:         /* (lying; the puff, then the man in the bear suit) */
		if (g->timer == 0x11u)
		{
			const uint32_t puff = kt_make_of(BEAR_TYPE, 0u, 0u, (int16_t)OBJECT(object)->screen_x - 8,
				(int16_t)OBJECT(object)->screen_y - 16, OBJECT(object)->height_whole + 2u, BA_PUFF - 1u);

			if (puff)
			{
				goon_of(puff)->timer = 0u;
				goon_of(puff)->stay = (uint16_t)time_of(BA_PUFF);
			}
			effect(0x6C00u, 0u);
		}
		if (g->timer <= 0x28u)
			g->zoom = (uint8_t)(g->zoom == 0u ? 0x41u : g->zoom + 1u);
		if (--g->timer == 0u)
		{
			g->zoom = 0u;
			bear_state(object, g, BS_MAN, 0x78u, BA_MAN);
			bear_log_line(object, "is the man in the bear suit");
		}
		break;
	case BS_MAN:
		if (--g->timer == 0u)
		{
			g->step = BS_GONE;
			g->timer = 0x5Au;
		}
		break;
	default:                /* (he blinks out, and the stage is over) */
		OBJECT(object)->flags ^= 0x80u;
		if (--g->timer != 0u)
			break;
		g_bear.beaten = true;
		mod_boss_reset();
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "frame %llu: the bear is gone\n", (unsigned long long)tmnt_board.frame);
		mod_simpsons_stage_won();
		remove_object(object);
		break;
	}
}

/* his logs: shaking with him, then off each its way at his breaking out */
static void bear_log(uint32_t object, goon *t)
{
	const unsigned log = t->bob % 11u;

	if (!g_bear.broken)
	{
		OBJECT(object)->height = (uint16_t)((k_bear_logs[log][2] + g_bear.shake) << 8);
		if (!g_bear.put || (OBJECT(g_bear.object)->flags & 1u) == 0u)
			kt_gone(object, t);
		return;
	}
	if (t->step == 0u)
	{
		t->step = 1u;
		OBJECT(object)->x_speed = k_bear_flights[log][0];
		OBJECT(object)->y_speed = k_bear_flights[log][1];
		OBJECT(object)->height_speed = k_bear_flights[log][2];
	}
	move_object(object);
	OBJECT(object)->height = (uint16_t)((int)OBJECT(object)->height + OBJECT(object)->height_speed > 0
		? (int)OBJECT(object)->height + OBJECT(object)->height_speed : 0);
	OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed - 0x60);
	if (OBJECT(object)->height == 0u && OBJECT(object)->height_speed < 0)  /* (a bounce at half its speed up) */
		OBJECT(object)->height_speed = (int16_t)(-OBJECT(object)->height_speed / 2);
	if ((int16_t)OBJECT(object)->screen_x < MOD_SCREEN_LEFT - 64 || (int16_t)OBJECT(object)->screen_x > MOD_SCREEN_RIGHT + 64)
	{
		kt_gone(object, t);
		return;
	}
	if ((int16_t)OBJECT(object)->screen_y <= 0x76 - 0x88 + mod_simpsons_camera_y())
		kt_gone(object, t);
}

/* a boulder he brings down: it falls (a gravity of 3/8), bounces (3/4 of its speed; a hard landing, its sound and a
   roll toward the front) and, down at the screen's front, breaks to its debris; striking players (a bar) and, while
   he has more than 72 of his life, him and the other enemies too (1) */
static void bear_boulder(uint32_t object, goon *t)
{
	if (t->step == 0u)
	{
		OBJECT(object)->flags |= 0x80u;
		OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed - 0x60);
		move_object(object);
		if ((int)OBJECT(object)->height + OBJECT(object)->height_speed <= 0 && OBJECT(object)->height_speed < 0)
		{
			const int impact = OBJECT(object)->height_speed;

			OBJECT(object)->height = 0u;
			if ((int16_t)OBJECT(object)->screen_y <= 0x98 - 0x88 + mod_simpsons_camera_y())
			{
				stand_still(object);
				kt_strikes(object, false, 0u);
				kt_look(object, BL_DEBRIS);
				t->stay = (uint16_t)kt_time(BL_DEBRIS);
				t->step = 1u;
				return;
			}
			if (impact < -0x110)
			{
				effect(0x6500u, 0u);
				OBJECT(object)->y_speed = -0x180;
			}
			OBJECT(object)->height_speed = (int16_t)(-impact * 3 / 4);
		}
		else
			OBJECT(object)->height = (uint16_t)((int)OBJECT(object)->height + OBJECT(object)->height_speed);
		if ((tmnt_board.frame & 1u) == 0u || !g_bear.put || goon_of(g_bear.object)->life <= 0x48u)
			kt_strikes(object, true, 1u);
		else
		{
			kt_strikes(object, false, 0u);
			kt_hit_enemies(object, 8, 4, 0x0111u, 0x0101u);
		}
		if (OBJECT(object)->frame_time == 0u)
			kt_look(object, BL_BOULDER);
		return;
	}
	if (--t->stay == 0u)
		kt_gone(object, t);
}

/* the bear put in once the screen has come to 1752, at his place in his cave */
static void butte_boss_frame(void)
{
	if (!mod_butte() || g_bear.put || getenv("TMNT_NO_BOSS") || mod_simpsons_camera_x() < 0x6D8)
		return;
	g_bear.put = springfield_put(BEAR_TYPE, BEAR_X - mod_simpsons_camera_x() + 96, 0xE0 - 0x88 + mod_simpsons_camera_y(), 0u,
		0u, 0u, 0u) != 0u;
}

static void butte_thing_run(uint32_t object, goon *t)
{
	if (t->timer != 0u && --t->timer != 0u)     /* (its place on the screen is known from its second frame) */
		return;
	switch (t->variant)
	{
	case BT_ROCK:           /* (lying; walked into or hit, it breaks) */
		if (t->step == 0u)
		{
			const unsigned walker = kt_toucher(object, 0, 4, 4, 4, 0, 16, 0);

			if (walker < NOBODY)    /* (walked into: that game's pose blow, the player tripping over it) */
				mod_stumble(walker);
			if (kt_hit(object) || walker < NOBODY || kt_toucher(object, 0, 4, 4, 4, 0, 16, 1) < NOBODY)
			{
				OBJECT(object)->flags &= (uint8_t)~0x0Eu;
				kt_look(object, BL_ROCK_BREAK);
				t->stay = (uint16_t)kt_time(BL_ROCK_BREAK);
				t->step = 1u;
				kt_log(object, "gorge rock breaks");
			}
		}
		else if (--t->stay == 0u)
		{
			kt_gone(object, t);
			return;
		}
		kt_passed(object, t, 0);
		break;
	case BT_BOULDER:
		butte_boulder(object, t);
		break;
	case BT_PEEK:
		if (OBJECT(object)->frame_time == 0u)
			kt_look(object, BL_PEEK);
		kt_passed(object, t, 0);
		break;
	case BT_LOG:
		bear_log(object, t);
		break;
	case BT_FALLING:
		bear_boulder(object, t);
		break;
	case BT_SWOOPER:        /* (out of the distance: right and down the screen, turning up; then gone) */
		if (t->step == 0u)
		{
			OBJECT(object)->x_speed = 0x100;
			OBJECT(object)->y_speed = -0x80;
			t->stay = 0x30u + 0x60u;
			t->step = 1u;
			kt_log(object, "bluebird comes out of the distance");
		}
		OBJECT(object)->y_speed = (int16_t)(OBJECT(object)->y_speed + 8);
		move_object(object);
		if (t->zoom != 0u && ++t->zoom >= 0x40u)
			t->zoom = 0u;
		if (OBJECT(object)->frame_time == 0u)
			kt_look(object, BL_BIRD);
		if (--t->stay == 0u || (int16_t)OBJECT(object)->screen_x > 0x1C0 || (int16_t)OBJECT(object)->screen_x < 0x40)
			kt_gone(object, t);
		break;
	default:
		butte_bob(object, t);
		break;
	}
}

/* Krustyland's closing scene, as there (its stage_2_closing_scene: story scripts 2C to 2F, 44 to 4B and 68 to 6A,
   bank 1F), 161 frames from just after its boss lands beaten and the stage breaks open (mod_stage_pit): Smithers
   with Maggie leaps up from the middle of the pit, opens his umbrella and drops into it, a sound (4A00) every 16
   frames while he is about; six puffs of dust rise where the floor gave way; eight broken planks fly up and fall
   into it (two lie a while first); three little bits tumble down; and the family hops after him, walking at him
   half a pixel a frame, and drops in. No tune, no words. Then the stage is over. Its pieces are the block of type
   57 (mod/tools/mapping.py, KRUSTYLAND_CLOSING); its places are that game's, turned as the boss's are (its camera
   at 74F, 1F), and below the floor its height is taken off its depth, as the turtle game draws none there. */
enum { KC_LEAP, KC_UMBRELLA, KC_PUFF, KC_PLANK, KC_BOLTS = 10, KC_CHIPS, KC_CHIP, KC_SCRAP, KC_CHUNK };
enum { KC_ACTORS = 18, KC_FRAMES = 160 };
typedef struct
{
	uint32_t object;
	int32_t x, y, z;        /* (that game's, 8 bits of fraction) */
	int32_t xs, ys, zs, ax, ay, az;
	bool on;
} kc_actor;
static struct
{
	bool on;
	unsigned s;             /* (the scene's frame) */
	kc_actor a[KC_ACTORS];  /* (0 Smithers, 1 to 8 his planks, 9 to 14 the puffs, 15 to 17 the bits) */
	kc_actor player[SEATS];
} g_kc;
/* the planks there (scripts 44 to 4B): look, place, speeds, and the frame from which they fall (0: at once) */
static const struct { uint8_t look; int16_t x, y, z, xs, ys, zs; uint8_t falls; } k_planks[8] = {
	{ KC_PLANK + 1, 0x80, 0xA0, 0, 0xD0, -0x80, 0x800, 0 }, { KC_PLANK + 2, 0x70, 0xC0, 0, 0x100, 0, 0x430, 0 },
	{ KC_PLANK + 4, 0x80, 0xE0, 0, 0xC0, 0x80, 0x670, 0 }, { KC_PLANK + 5, 0xC0, 0x100, 0, 0, 0, 0, 32 },
	{ KC_PLANK + 0, 0x100, 0x100, -0x10, 0, 0, 0, 128 }, { KC_PLANK + 6, 0x140, 0xE0, 0, -0xD0, 0x80, 0x800, 0 },
	{ KC_PLANK + 2, 0x150, 0xC0, 0, -0xC0, 0x10, 0x300, 0 }, { KC_PLANK + 3, 0x140, 0xA0, 0, -0x40, -0x40, 0x900, 0 }
};
static const int16_t k_puffs[6][2] = { { 0x50, 0xA0 }, { 0x118, 0xC0 }, { 0xC0, 0xE0 }, { 0x140, 0x100 }, { 0xA0, 0x88 }, { 0x130, 0x80 } };

/* (that game's place as the turtle game's: across, depth, height) */
static void kc_place(uint32_t object, const kc_actor *a)
{
	const int z = a->z >> 8;
	const int screen_x = (a->x >> 8) + 0x20;
	const int depth = (a->y >> 8) - 0xA7 + mod_simpsons_camera_y() + (z < 0 ? z : 0);

	if (is_seat_object(object))
	{
		OBJECT(object)->x = (uint32_t)(screen_x << 8);
		OBJECT(object)->screen_x = (uint16_t)screen_x;
		OBJECT(object)->y = (uint32_t)(depth << 8);
		OBJECT(object)->screen_y = (uint16_t)depth;
		OBJECT(object)->x_speed = 0;
		OBJECT(object)->y_speed = 0;
		OBJECT(object)->height_speed = 0;
	}
	else
	{
		OBJECT(object)->x = (uint32_t)((spawn_x & ~0xFFu) + (uint32_t)((screen_x - 0x1A0) * 256));
		OBJECT(object)->y = (uint32_t)((spawn_y & ~0xFFu) + (uint32_t)((depth - 0x100) * 256));
	}
	OBJECT(object)->height = (uint16_t)((z > 0 ? z : 0) << 8);
}

static void kc_start(kc_actor *a, unsigned look, int x, int y, int z)
{
	memset(a, 0, sizeof(*a));
	a->x = x << 8;
	a->y = y << 8;
	a->z = z << 8;
	a->object = kt_make_of(KC_TYPE, KT_SCENE, 0u, x + 0x20, y - 0xA7 + mod_simpsons_camera_y(), z > 0 ? (unsigned)z : 0u, look);
	a->on = a->object != 0u;
}

static void kc_end(kc_actor *a)
{
	if (a->on && a->object != 0u && (OBJECT(a->object)->kind & 0x7Fu) == GOON_KIND && goon_of(a->object)->hat == KT_HAT)
		kt_gone(a->object, goon_of(a->object));
	a->on = false;
}

/* its start: the stage engine's, once the players stand still (src/system/mod_simpsons_stage.c) */
static void krusty_closing_start(void)
{
	memset(&g_kc, 0, sizeof(g_kc));
	g_kc.on = true;
	kc_start(&g_kc.a[0], KC_LEAP, 0xE0, 0xE0, 0x20);
	g_kc.a[0].zs = 0x300;
	g_kc.a[0].az = -0x18;
	for (unsigned plank = 0; plank < 8u; plank++)
	{
		kc_actor *a = &g_kc.a[1 + plank];

		kc_start(a, k_planks[plank].look, k_planks[plank].x, k_planks[plank].y, k_planks[plank].z);
		a->xs = k_planks[plank].xs;
		a->ys = k_planks[plank].ys;
		a->zs = k_planks[plank].zs;
		a->az = k_planks[plank].falls ? 0 : -0x60;
	}
	for (unsigned puff = 0; puff < 6u; puff++)
		kc_start(&g_kc.a[9 + puff], KC_PUFF, k_puffs[puff][0], k_puffs[puff][1], 0);
	kc_start(&g_kc.a[15], KC_BOLTS, 0x130, 0xB0, 0x50);
	kc_start(&g_kc.a[16], KC_CHIPS, 0x70, 0xD0, 0x70);
	kc_start(&g_kc.a[17], KC_CHUNK, 0xE8, 0xC0, 0x90);
	for (unsigned bit = 15; bit < 18u; bit++)
		g_kc.a[bit].az = -0x20;
	/* (the family: each hops, and walks at Smithers) */
	for (unsigned seat = 0; seat < SEATS; seat++)
	{
		const uint32_t object = SEAT_OBJECT(seat);
		kc_actor *p = &g_kc.player[seat];

		memset(p, 0, sizeof(*p));
		if (!in_play(seat))
			continue;
		p->object = object;
		p->x = ((int16_t)OBJECT(object)->screen_x - 0x20) << 8;
		p->y = ((int16_t)OBJECT(object)->screen_y + 0xA7 - mod_simpsons_camera_y()) << 8;
		p->z = OBJECT(object)->height_whole << 8;
		p->zs = 0x300;
		p->az = -0x18;
		p->on = true;
		OBJECT(object)->routine = 2u;
		OBJECT(object)->state = 3u;
		turtle_set_animation(0u, object);
	}
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "frame %llu: Krustyland's closing scene starts\n", (unsigned long long)tmnt_board.frame);
}

/* a frame of an actor: its speeds by its accelerations (not on its first frame), its move, and where it is drawn;
   gone once it has fallen far into the pit or left the screen's sides */
static void kc_move(kc_actor *a, bool first)
{
	if (!a->on)
		return;
	if (!first)
	{
		a->xs += a->ax;
		a->ys += a->ay;
		a->zs += a->az;
	}
	a->x += a->xs;
	a->y += a->ys;
	a->z += a->zs;
	if ((a->z >> 8) <= -0x200 || (a->x >> 8) < 0 || (a->x >> 8) >= 0x190)
	{
		if (is_seat_object(a->object))
		{
			OBJECT(a->object)->screen_y = (uint16_t)-0x100;     /* (far down in the pit, out of sight) */
			OBJECT(a->object)->y = (uint32_t)(-0x100 << 8);
			a->on = false;
		}
		else
			kc_end(a);
		return;
	}
	if (a->object != 0u && (is_seat_object(a->object) || (OBJECT(a->object)->kind & 0x7Fu) == GOON_KIND))
		kc_place(a->object, a);
}

static void krusty_closing(void)
{
	const bool first = g_kc.s == 0u;
	kc_actor *smithers = &g_kc.a[0];

	if (!g_kc.on)
		return;
	switch (g_kc.s)
	{
	case 20:                /* (Smithers opens his umbrella) */
		if (smithers->on)
			kt_look(smithers->object, KC_UMBRELLA);
		break;
	case 32:                /* (the dust has settled; a plank that lay goes) */
		for (unsigned puff = 9; puff < 15u; puff++)
			kc_end(&g_kc.a[puff]);
		g_kc.a[4].az = -0x60;
		break;
	case 52:                /* (the bolts stop a while) */
		g_kc.a[15].xs = g_kc.a[15].ys = g_kc.a[15].zs = g_kc.a[15].az = 0;
		break;
	case 64:                /* (two bits drop from above) */
		if (g_kc.a[16].on)
		{
			g_kc.a[16].x = 0x120 << 8, g_kc.a[16].y = 0xC0 << 8, g_kc.a[16].z = 0x90 << 8, g_kc.a[16].zs = -0x800;
			kt_look(g_kc.a[16].object, KC_SCRAP);
		}
		if (g_kc.a[17].on)
		{
			g_kc.a[17].x = 0xA0 << 8, g_kc.a[17].y = 0xC0 << 8, g_kc.a[17].z = 0xB0 << 8, g_kc.a[17].zs = -0x800;
			kt_look(g_kc.a[17].object, KC_SCRAP);
		}
		break;
	case 84:                /* (and the bolts, as a chip) */
		if (g_kc.a[15].on)
		{
			g_kc.a[15].x = 0x100 << 8, g_kc.a[15].y = 0xC0 << 8, g_kc.a[15].z = 0xB0 << 8, g_kc.a[15].zs = -0x800;
			kt_look(g_kc.a[15].object, KC_CHIP);
		}
		break;
	case 128:               /* (the long plank goes last) */
		g_kc.a[5].az = -0x60;
		break;
	default:
		break;
	}
	if (smithers->on && (tmnt_board.frame & 0xFu) == 0u)
		effect(0x4A00u, 0u);
	for (unsigned number = 0; number < KC_ACTORS; number++)
	{
		if (number >= 1u && number <= 8u && !smithers->on)     /* (his planks fall no faster once he is gone) */
			g_kc.a[number].az = 0;
		kc_move(&g_kc.a[number], first);
	}
	for (unsigned seat = 0; seat < SEATS; seat++)
	{
		kc_actor *p = &g_kc.player[seat];

		if (!p->on)
			continue;
		if (smithers->on)       /* (at Smithers, half a pixel a frame) */
		{
			const int dx = (smithers->x - p->x) >> 8, dy = (smithers->y - p->y) >> 8;
			const int ax = abs(dx), ay = abs(dy), length = ax > ay ? ax + ay / 2 : ay + ax / 2;

			p->xs = length ? dx * 0x80 / length : 0;
			p->ys = length ? dy * 0x80 / length : 0;
			if (p->xs != 0)
				OBJECT(p->object)->flags = (uint8_t)((OBJECT(p->object)->flags & ~0x40u) | (p->xs < 0 ? 0x40u : 0u));
		}
		kc_move(p, first);
	}
	if (++g_kc.s > KC_FRAMES)
	{
		for (unsigned number = 0; number < KC_ACTORS; number++)
			kc_end(&g_kc.a[number]);
		g_kc.on = false;
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "frame %llu: Krustyland's closing scene is over\n", (unsigned long long)tmnt_board.frame);
		krusty_cliff_start();           /* (then the cliff scene) */
	}
}

/* Krustyland's cliff scene after its closing scene, as there (its stage_2_end, bank 12), 566 frames: the screen
   shows the stage on its rock at the cliff's top (its map's area 2), to its tune (9E00); Smithers drops off it, then
   each player's family member in turn, 32 frames apart (Marge, Homer, Bart, Lisa by the seat, or the extra character
   the player is), each with their scream, drifting right and falling into the distance (its zoom two steps smaller
   each frame, then its far-off look). Then the cliff's face (area 3) scrolls up past them, 16 pixels a frame, the
   family big and swaying, all screaming; after 128 frames everything grows dark over 224, and after 256 more the
   scene is over and the stage ends. From its frame 241 on, attack or jump skips it. No panels meanwhile. Its places
   are that game's (y 80 for all), turned as the closing scene's; its figures the block of type 58
   (mod/tools/mapping.py, KRUSTYLAND_CLIFF). */
#define KF_TYPE 58u
enum { KF_BIG = 0, KF_FAR = 4, KF_SMITHERS = 8, KF_SMITHERS_FAR = 9 };
enum { KF_FIGURES = 5, KF_FRAMES = 565 };
typedef struct
{
	kc_actor a;
	unsigned who;           /* (0 Marge, 1 Homer, 2 Bart, 3 Lisa, 4 Smithers) */
	unsigned wait;          /* (frames until it jumps; 0: it has) */
	uint8_t zoom, phase;
} kf_figure;
static struct
{
	bool on;
	unsigned e;
	kf_figure f[KF_FIGURES];
	int scroll;
} g_kf;
/* the family's places on the cliff's face there (records 4 to 7 of object_12_placements): x, height */
static const int16_t k_face[4][2] = { { 0x100, 0x20 }, { 0xA0, 0xA0 }, { 0x140, 0x70 }, { 0xA0, 0x50 } };
static const uint8_t k_phase[4] = { 0x60, 0x00, 0xA0, 0x40 };   /* (their objects' addresses there: their sway) */
static const int16_t k_jumpers[4] = { 0xC0, 0x80, 0xA0, 0xB0 };  /* (where they jump from: records 0 to 3) */

static void kf_clear(void)
{
	for (unsigned figure = 0; figure < KF_FIGURES; figure++)
		if (g_kf.f[figure].a.on && g_kf.f[figure].a.object != 0u && goon_of(g_kf.f[figure].a.object)->hat == KT_HAT)
			kt_gone(g_kf.f[figure].a.object, goon_of(g_kf.f[figure].a.object));
	memset(g_kf.f, 0, sizeof(g_kf.f));
}

/* (who a player is in the scene: its family member, by its extra character or by its seat) */
static unsigned kf_who(unsigned seat)
{
	return mod_player_character[seat] >= 4u ? (mod_player_character[seat] - 4u) & 3u : seat & 3u;
}

/* the family not played (bits by that game's sets, 1 Marge, 2 Homer, 4 Bart, 8 Lisa: of the players in play, each by
   its character, a turtle by its seat as kf_who has them) */
static int family_absent(void)
{
	static const uint8_t k_set[4] = { 3, 2, 0, 1 };        /* (Lisa, Bart, Marge, Homer: their sets there) */
	int present = 0;

	for (unsigned seat = 0; seat < SEATS; seat++)
		if (in_play(seat))
			present |= 1 << k_set[kf_who(seat)];
	return 0x0F & ~present;
}

static void kf_put(kf_figure *f, unsigned who, int x, int z, unsigned look)
{
	memset(f, 0, sizeof(*f));
	f->who = who;
	f->a.x = x << 8;
	f->a.y = 0x80 << 8;
	f->a.z = z << 8;
	f->a.object = kt_make_of(KF_TYPE, KT_SCENE, 0u, x + 0x20, 0x80 - 0xA7 + 0x1F + mod_simpsons_camera_y() - 0x1F, (unsigned)z, look);
	f->a.on = f->a.object != 0u;
}

/* (its place: as the closing scene's, with that game's camera at 0, 0 now) */
static void kf_place(const kf_figure *f)
{
	const int depth = (f->a.y >> 8) - 0x88 + mod_simpsons_camera_y();
	const int screen_x = (f->a.x >> 8) + 0x20;

	OBJECT(f->a.object)->x = (uint32_t)((spawn_x & ~0xFFu) + (uint32_t)((screen_x - 0x1A0) * 256));
	OBJECT(f->a.object)->y = (uint32_t)((spawn_y & ~0xFFu) + (uint32_t)((depth - 0x100) * 256));
	OBJECT(f->a.object)->height = (uint16_t)(((f->a.z >> 8) > 0 ? (f->a.z >> 8) : 0) << 8);
	goon_of(f->a.object)->zoom = f->zoom;
}

/* its start: once the closing scene is over */
static void krusty_cliff_start(void)
{
	memset(&g_kf, 0, sizeof(g_kf));
	g_kf.on = true;
	/* (everything else gone: the things left, what lies about) */
	for (uint32_t object = OBJECT_ADDRESS(4); object < OBJECT_ADDRESS(60); object += 0x50u)
		if (OBJECT(object)->flags != 0u && ((OBJECT(object)->kind & 0x7Fu) == GOON_KIND || (OBJECT(object)->kind & 0x7Fu) == 0x7Du))
		{
			goon_of(object)->hat = 0u;
			remove_object(object);
		}
	mod_stage_picture(1, 0);
	mod_music(0x9E00u);
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "frame %llu: Krustyland's cliff scene starts\n", (unsigned long long)tmnt_board.frame);
}

static void krusty_cliff_over(void)
{
	kf_clear();
	g_kf.on = false;
	mod_music(0u);
	mod_stage_picture(0, 0);
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "frame %llu: Krustyland's cliff scene is over\n", (unsigned long long)tmnt_board.frame);
	mod_simpsons_stage_closed();
}

static void krusty_cliff(void)
{
	const unsigned e = g_kf.e;

	if (!g_kf.on)
		return;
	/* (the players are not in it: out of sight, down in the pit) */
	for (unsigned seat = 0; seat < SEATS; seat++)
		if (in_play(seat))
		{
			OBJECT(SEAT_OBJECT(seat))->screen_y = (uint16_t)-0x100;
			OBJECT(SEAT_OBJECT(seat))->y = (uint32_t)(-0x100 << 8);
		}
	if (e >= 241u)          /* (attack or jump skips it from here) */
		for (unsigned seat = 0; seat < SEATS; seat++)
			if (in_play(seat) && ((player_inputs(seat) & (uint8_t)~player_inputs_last_frame(seat)) & 0x30u) != 0u)
			{
				krusty_cliff_over();
				return;
			}
	if (e == 2u)            /* (the jumpers, above the screen's top: Smithers first, then the players in turn) */
	{
		unsigned order = 0;

		kf_put(&g_kf.f[4], 4u, 0xE0, 0x100, KF_SMITHERS);
		g_kf.f[4].wait = 1u;
		if (g_kf.f[4].a.on)     /* (above the screen's top until it jumps: out of sight, its height past the object's) */
			OBJECT(g_kf.f[4].a.object)->flags &= (uint8_t)~0x80u;
		for (unsigned seat = 0; seat < SEATS && order < 4u; seat++)
			if (in_play(seat))
			{
				kf_put(&g_kf.f[order], kf_who(seat), k_jumpers[kf_who(seat)], 0x100, KF_BIG + kf_who(seat));
				g_kf.f[order].wait = 32u * (order + 1u);
				if (g_kf.f[order].a.on)
					OBJECT(g_kf.f[order].a.object)->flags &= (uint8_t)~0x80u;
				order++;
			}
	}
	else if (e > 2u && e < 178u)    /* (each jumps when its wait is over, and falls away into the distance) */
		for (unsigned figure = 0; figure < KF_FIGURES; figure++)
		{
			kf_figure *f = &g_kf.f[figure];

			if (!f->a.on)
				continue;
			if (f->wait != 0u)
			{
				if (--f->wait == 0u)
				{
					if (f->who < 4u)
						effect(0x3F28u + f->who, 0u);
					f->a.xs = 0x200;
					f->a.zs = -0x600;
					f->zoom = 0x30u;
				}
				continue;
			}
			if (f->zoom + 2u > 0xFFu)       /* (far off: its small look, its own size again) */
			{
				kt_look(f->a.object, f->who < 4u ? KF_FAR + f->who : KF_SMITHERS_FAR);
				f->zoom = 0x40u;
			}
			else
				f->zoom = (uint8_t)(f->zoom + 2u);
			if (f->a.xs >= 8)
				f->a.xs -= 8;
			f->a.zs += 0x16;
			if (f->a.zs >= -0x10)
				f->a.zs = -0x10;
			f->a.x += f->a.xs;
			f->a.z += f->a.zs;
			if ((f->a.z >> 8) < 0x100)
				OBJECT(f->a.object)->flags |= 0x80u;
			kf_place(f);
		}
	else if (e == 178u)     /* (the cliff's face, the family on it) */
	{
		kf_clear();
		mod_stage_picture(2, 0);
		g_kf.scroll = 0;
	}
	else if (e == 179u)
	{
		unsigned order = 0;

		for (unsigned seat = 0; seat < SEATS && order < 4u; seat++)
			if (in_play(seat))
			{
				const unsigned who = kf_who(seat);

				kf_put(&g_kf.f[order], who, k_face[who][0], k_face[who][1], KF_BIG + who);
				g_kf.f[order].phase = k_phase[who];
				effect(0x3F28u + who, 0u);
				order++;
			}
	}
	else if (e > 179u)      /* (it scrolls up past them, swaying; then it all grows dark) */
	{
		if (e != 307u)
			mod_stage_picture(2, g_kf.scroll += 16);
		if (e >= 307u)
			mod_stage_fade((int)((e - 307u) / 8u) < 28 ? (int)((e - 307u) / 8u) : 28);
		for (unsigned figure = 0; figure < 4u; figure++)
		{
			kf_figure *f = &g_kf.f[figure];

			if (!f->a.on)
				continue;
			f->a.xs = ((f->phase + (unsigned)tmnt_board.frame) & 0x40u) == 0u ? -0x80 : 0x80;
			f->a.x += f->a.xs;
			OBJECT(f->a.object)->flags = (uint8_t)((OBJECT(f->a.object)->flags & ~0x40u));
			kf_place(f);
		}
	}
	if (++g_kf.e > KF_FRAMES)
		krusty_cliff_over();
}


/* The turtle game's Foot soldiers on the other game's stages, as that game's enemies come on the turtle game's
   (mod_turtle_arrivals): beside the stage's own, in turn bare-handed, with a sword, a hammer, knives, a spear, an
   axe, a gun, a boomerang and stars (its kinds 00, 01, 02, 03, 05, 07, 09, 0B and 0D), one each 192 pixels the
   screen moves on or after 8 seconds while it is held, three in four from the side it moves toward and the rest from
   behind, at the depth of a player in play; none while as many are about as the players allow (2 for one or two,
   then one a player), none once the camera is at the boss's part or the stage is over; on the power plant, all
   scenes and bosses, while a boss fights (power_plant_fighting). TMNT_NO_FOOT=1 leaves them out. */
static const uint8_t k_foot_kinds[9] = { 0x00, 0x01, 0x02, 0x03, 0x05, 0x07, 0x09, 0x0B, 0x0D };

/* one of them, or (with 'thrown') a thing one throws: its knife, spear, axe, shot, boomerang or star */
static bool foot_kind(uint32_t object, bool thrown)
{
	const unsigned kind = OBJECT(object)->kind & 0x7Fu;

	return kind <= 0x0Du && (kind <= 0x03u || (kind & 1u) != 0u || (thrown && kind >= 0x04u));
}

static unsigned foot_about(void)
{
	unsigned count = 0;

	for (uint32_t object = OBJECT_ADDRESS(4); object < OBJECT_ADDRESS(60); object += 0x50u)
		count += OBJECT(object)->flags != 0u && foot_kind(object, false);
	return count;
}

static void foot_arrivals(void)
{
	static uint64_t last_frame, last_arrival;
	static uint32_t moved, x_before;
	static int heading;
	static unsigned arrivals;
	static bool boss_part;          /* (the camera has come to the boss's part: none from then on, though it goes back) */
	static bool plant_foot;         /* (some came on the power plant, to go when its boss stops fighting) */
	unsigned seats[SEATS], playing = 0, limit, player;
	uint32_t object = 0, free = 0;
	int x_step, screen_x;
	bool right;

	if (!mod_foot_wanted() || getenv("TMNT_STAGE_EMPTY")    /* (none: OPTIONS > MOD, TMNT_NO_FOOT; or a stage played empty) */
		|| mod_springfield_opening_left())                 /* (... nor in Springfield's opening) */
		return;
	/* (the power plant is all scenes and its two bosses: they come while a boss fights, and those about go when it
	   stops, as at a stage's end, so that the scenes between have none) */
	if (mod_power_plant() && !power_plant_fighting())
	{
		if (plant_foot)
		{
			for (uint32_t about = OBJECT_ADDRESS(4); about < OBJECT_ADDRESS(60); about += 0x50u)
				if (OBJECT(about)->flags != 0u && foot_kind(about, true))
					remove_object(about);
			enemies_on_screen = 0u;         /* (the game's count of them, as mod_springfield_clear_enemies leaves it) */
			plant_foot = false;
		}
		last_arrival = tmnt_board.frame;
		return;
	}
	if (tmnt_board.frame > last_frame + 60u)        /* (a stage starts) */
	{
		moved = 0u;
		last_arrival = tmnt_board.frame;
		x_before = spawn_x;
		heading = 0;
		arrivals = 0u;
		boss_part = false;
		plant_foot = false;
	}
	last_frame = tmnt_board.frame;
	x_step = (int)(int32_t)(spawn_x - x_before);
	x_before = spawn_x;
	if (abs(x_step) < 0x2000)
	{
		moved += (uint32_t)abs(x_step);
		if (x_step != 0)
			heading = x_step > 0 ? 1 : -1;
	}
	if (mod_simpsons_camera_x() >= (mod_forest() || mod_cemetery() || mod_moes() || mod_butte() || mod_dreamland() || mod_channel6()
		|| mod_power_plant()
		? mod_simpsons_camera_most()
		: mod_krustyland() ? 0x74F : 1359) - 8)
		boss_part = true;
	if (mod_simpsons_controls_cut() || (boss_part && !mod_power_plant()))
		return;
	for (unsigned seat = 0; seat < SEATS; seat++)
		if (in_play(seat))
			seats[playing++] = seat;
	if (playing == 0u)
		return;
	if (moved < (uint32_t)ARRIVE_EVERY << 8 && tmnt_board.frame < last_arrival + ARRIVE_WAIT)
		return;
	limit = playing <= 2u ? 2u : playing;
	if (foot_about() >= limit)
	{
		if (moved > (uint32_t)ARRIVE_EVERY << 8)
			moved = (uint32_t)ARRIVE_EVERY << 8;    /* (it comes once there is room) */
		return;
	}
	take_free_object_in_group(0u, &object, &free);
	if (!free)
		return;
	player = seats[(tmnt_board.frame * 7u + arrivals) % playing];
	right = heading != 0 ? (arrivals % 4u != 3u) == (heading > 0) : (arrivals & 1u) != 0u;
	screen_x = right ? MOD_SCREEN_RIGHT + 24 : MOD_SCREEN_LEFT - 24;
	memset(OBJECT(object), 0, 0x50u);
	memset(goon_of(object), 0, sizeof(goon));
	OBJECT(object)->flags = 1u;
	OBJECT(object)->kind = k_foot_kinds[arrivals % 9u];
	OBJECT(object)->colour = 0xFFu;
	OBJECT(object)->x = (uint32_t)((spawn_x & ~0xFFu) + (uint32_t)((screen_x - 0x1A0) * 256));
	OBJECT(object)->y = (uint32_t)((spawn_y & ~0xFFu) + (uint32_t)(((int16_t)OBJECT(SEAT_OBJECT(player))->screen_y - 0x100) * 256));
	if (mod_raised_floors())        /* (as high as the player's floor: Springfield Butte's strip across its river,
	                                   Channel 6's platform) */
		OBJECT(object)->height = (uint16_t)(OBJECT(SEAT_OBJECT(player))->floor_height << 8);
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "foot %u frame %llu: a Foot soldier of kind %02x arrives beside the stage's own (stage %u)\n",
			(unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u), (unsigned long long)tmnt_board.frame, OBJECT(object)->kind,
			mod_stage_chosen());
	arrivals++;
	moved = 0u;
	last_arrival = tmnt_board.frame;
	plant_foot = plant_foot || mod_power_plant();
}

/* That game's things of the stage, as its own list has them (the stage's file: mod/tools/build_stage.py from its
   program's list), when its stage engine takes them (src/system/mod_simpsons_stage.c, which walks the list as that
   game's does): each comes in at the screen's side it is on, or behind the floor's back where a door or a car lets it
   out there, or at its place on the map, at its depth, by its way in. */
static bool g_spring_boss;              /* the boss is in */

unsigned mod_springfield_enemies(void)
{
	return springfield_enemies();
}

/* one of that game's enemies put at a place on the screen, its depth and height, by its way in (and none: 0) */
uint32_t mod_springfield_put(unsigned type, int screen_x, int depth, unsigned height, unsigned way)
{
	return springfield_put(type, screen_x, depth, height, way, 0u, 0u);
}

/* the list's record 'number' put in: what it made, 0 none */
uint32_t mod_springfield_take(unsigned number)
{
	const mod_stage_view *view = mod_stage();
	const int scroll = mod_simpsons_camera_x();
	const uint8_t *record;
	int across, flags, depth;
	bool behind;

	if (!view || number >= (unsigned)view->spawn_count)
		return 0u;
	record = view->spawns + MOD_STAGE_RECORD * number;
	across = record[2] << 8 | record[3];
	flags = record[11];
	behind = (flags & (4 | 8)) != 0;        /* (behind the floor's back, or at its place on the map) */
	/* (a thing's feet on the map's pixel 'map_y' are 256 less that above the screen's foot, with the camera's y at
	   16; behind the floor's back, it is where its door is across) */
	depth = 256 - record[4] + (mod_simpsons_camera_y() - 16);
	if (record[6] == 0xFEu)         /* (a thing that is only seen, or that does a little) */
	{
		const uint32_t prop = springfield_prop_doing(record[7], across - scroll + 96, depth, record[5], 8u * record[8],
			(unsigned)flags >> 4, record[9]);

		if (prop)
			goon_of(prop)->kept = record[10];       /* (a door's enemies by the players: mod/tools/build_stage.py) */
		return prop;
	}
	if (record[6] == 0xFCu)         /* (Krustyland's teacup ride: its hub here) */
	{
		teacup_ride_start(across, record[4]);
		return 0u;
	}
	if (record[6] == 0xFAu)         /* (one of Krustyland's things: its section) */
		return krusty_thing(record, across - scroll + 96, depth);
	if (record[6] == 0xF9u)         /* (one of Moe's Tavern's things: its section) */
		return moes_thing(record, across - scroll + 96, depth);
	if (record[6] == 0xFBu)         /* (the police car stops: the ride goes) */
	{
		g_ride.car_stopped = true;
		return 0u;
	}
	if (record[6] == 49u)           /* (the car's top: a solid thing of the turtle game's, of its group of them) */
	{
		uint32_t object = 0, free = 0;

		take_free_object_in_group(2u, &object, &free);
		if (!free)
			return 0u;
		memset(OBJECT(object), 0, 0x50u);
		OBJECT(object)->flags = 1u;
		OBJECT(object)->kind = GOON_KIND;
		OBJECT(object)->routine = ENTER;
		OBJECT(object)->parameter = 49u;
		OBJECT(object)->x = (uint32_t)((spawn_x & ~0xFFu) + (uint32_t)((across - scroll + 96 - 0x1A0) * 256));
		OBJECT(object)->y = (uint32_t)((spawn_y & ~0xFFu) + (uint32_t)((depth - 0x100) * 256));
		OBJECT(object)->height = (uint16_t)(record[5] << 8);
		memset(goon_of(object), 0, sizeof(goon));
		g_put_way[((object - OBJECT_ADDRESS(0)) / 0x50u) & 63u] = 0u;
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "goon %u frame %llu: the parked car's top, to stand on\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
				(unsigned long long)tmnt_board.frame);
		return object;
	}
	/* (as deep as its floor goes: Krustyland's is two rows deeper) */
	return springfield_put(record[6], behind ? across - scroll + 96 : (flags & 1) ? MOD_SCREEN_LEFT - 16 : MOD_SCREEN_RIGHT + 16,
		behind ? depth : depth < 0x10 ? 0x10 : depth > (mod_krustyland() ? 0x7C : 0x6C) ? (mod_krustyland() ? 0x7C : 0x6C) : depth,
		record[5], record[7], record[8], (unsigned)flags);
}

/* ---- Moe's Tavern's things ----

   Moe's Tavern's things of its lists, as that game has them (its objects/doors.c, stage_4_figures.c, stage_props.c,
   floor_scenery.c, scripted_object.c), each an object of the fourth group (or the second) that shows a look of their
   block (type 64, in the stage's palette: mod/tools/mapping.py, MOES_LOOKS) and does what it does there. The stage's
   file has a record of type MOES_THING for each (mod/tools/build_stage.py): its 'way' which, its number that game's
   param, its height its z:
     0  the toilets' door (door_kind_0f): it opens once the screen brings it under its place (by its number), striking
        as it swings (a player is knocked down), and lets out its goons (by the players), each standing in the doorway
        and stepping out; 16 frames a goon later (24 if none) it closes
     1  a shop's front at the street's end (door_kind_10): once the screen brings it under its place it waits (1, 24
        or 48 frames, by its number), swings open, striking, lets out a goon, a fat goon, or a goon with a hat (and
        with three players or more one with a shovel), and is gone
     2  the man walking past (walking_kind_87): once the screen comes to him he waits, steps down, does his business,
        and walks off to the right
     3  a belly dancer's watcher (belly_dancer_watcher): standing; the first can be hit once the curtain is up
     4  the belly dancer on her script (scripted_object's fifth): out of sight a while, then on her stage she dances
        to and fro, steps down off it and walks off to the left
     5  Bleeding Gums Murphy (kind CB): a blow sets him wailing, three times
     6  Moe (moe_spawner, moe_update): once the screen is at 400 he comes out behind his bar, puts a glass down and
        goes back; at 568 he comes out again and walks about it; at 832 he walks off
     7  the curtain of the belly dancer's stage (rising_scenery): at 1072 it rises, 64 frames, holding the screen
     8  the booths' scenery at the street's end (moes_street_scenery_dropper): once the screen has stopped there it
        comes down from 32, and the first lays the floor under them (mod_stage_moes_floor)
     9  the scenery there that rises once the boss is beaten (moes_street_scenery_riser)
     10 a prop (prop_update: the set AA's, by its number)
     11 Barney (barney_bystander): posing, a new pose every 128 frames; hit, or once the screen is at 624, he walks
        off to the left
     12 the woman in green (woman_in_green_carrier): she walks in from the right with a barrel on her back, tosses it
        rolling at the players, and runs off; hit, she drops it and runs
   Their places are that game's, turned as the list's are (x on the screen that game's plus 20; depth its y less 88
   plus the camera's y). */
#define MT_TYPE         64u
#define MOES_THING      0xF9u
enum { MT_DOOR, MT_FRONT, MT_WALKER, MT_WATCHER, MT_DANCER, MT_MURPHY, MT_MOE, MT_CURTAIN, MT_DROPPER, MT_RISER, MT_PROP,
	MT_BARNEY, MT_WOMAN, MT_LAID_FOOD, MT_LAID_ITEM, MT_MOE_OUT, MT_BARREL };
/* (their looks: MOES_LOOKS's order) */
enum { ML_DOOR_SHUT, ML_DOOR_OPEN, ML_DOOR_CLOSE, ML_FRONT, ML_FRONT_OPEN, ML_WALKER, ML_WALKER_ACT, ML_WATCHER_A,
	ML_WATCHER_B, ML_DANCER_WALK, ML_DANCER_TURN, ML_MURPHY, ML_MURPHY_HIT, ML_MOE_DOOR, ML_MOE_0, ML_MOE_1, ML_MOE_2,
	ML_MOE_3, ML_MOE_4, ML_CURTAIN, ML_DROP_0, ML_DROP_1, ML_RISE_0, ML_RISE_1, ML_PROP_0, ML_PROP_1, ML_PROP_2,
	ML_BARNEY_POSE_0, ML_BARNEY_POSE_1, ML_BARNEY_POSE_2, ML_BARNEY_POSE_3, ML_BARNEY_HIT, ML_BARNEY_WALK, ML_WOMAN_WALK,
	ML_WOMAN_RUN, ML_WOMAN_AFTER, ML_WOMAN_TOSS, ML_BARREL, ML_BARREL_TOSS, ML_PLATFORM };

static struct
{
	bool cue;                       /* (the curtain is half up: rising_scenery_cue) */
	bool booths_down;               /* (the booths' scenery has come down: its boss's cue) */
	bool boss_beaten;               /* (its boss is beaten: the riser rises) */
	uint32_t moe_door;              /* (Moe at his door, hidden while he is out) */
} g_moes;

static void mt_log(uint32_t object, const char *what)
{
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "thing %u frame %llu: Moe's Tavern's %s\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame, what);
}

/* a look's frames once round */
static unsigned mt_time(unsigned look)
{
	const unsigned own = g_block;
	unsigned time;

	g_block = MT_TYPE;
	time = time_of(look + 1u);
	g_block = own;
	return time != 0u ? time : 1u;
}

/* a look, and its frames left in 'stay' */
static void mt_look(uint32_t object, goon *t, unsigned look)
{
	kt_look(object, look);
	t->stay = (uint16_t)mt_time(look);
}

/* moved across and in depth, in 256ths of a pixel (up the screen, its depth growing) */
static void mt_move(uint32_t object, int across_it, int deep)
{
	OBJECT(object)->x += (uint32_t)across_it;
	OBJECT(object)->y += (uint32_t)deep;
}

static void mt_face(uint32_t object, bool left)
{
	if (left)
		OBJECT(object)->flags |= 0x40u;
	else
		OBJECT(object)->flags &= (uint8_t)~0x40u;
}

/* one of that game's goons let out of a doorway at a door's foot, by the mod's type: it stands in the doorway for
   'wait' frames, then steps out onto the floor */
static void mt_let_out(uint32_t door, unsigned type, unsigned wait)
{
	springfield_put(type, (int16_t)OBJECT(door)->screen_x, (int16_t)OBJECT(door)->screen_y + 2, 0u, E_DOOR, wait, 4u);
}

static uint32_t mt_make(unsigned which, unsigned param, int screen_x, int depth, unsigned height, unsigned look)
{
	const uint32_t object = kt_make_of(MT_TYPE, which, param, screen_x, depth, height, look);

	if (object != 0u)
	{
		goon_of(object)->stay = (uint16_t)mt_time(look);
		goon_of(object)->timer = 2u;    /* (its place on the screen is known from its second frame) */
	}
	return object;
}

/* one of them put in from its record (mod_springfield_take) */
static uint32_t moes_thing(const uint8_t *record, int screen_x, int depth)
{
	static const uint8_t k_prop_looks[5] = { ML_PROP_0, ML_PROP_0, ML_PROP_1, ML_PROP_2, ML_PROP_0 };
	const unsigned which = record[7], param = record[8], height = record[5];
	uint32_t object;

	switch (which)
	{
	case MT_DOOR:
		return mt_make(which, param, screen_x, depth, height, ML_DOOR_SHUT);
	case MT_FRONT:
		return mt_make(which, param, screen_x, depth, height, ML_FRONT);
	case MT_WALKER:
		return mt_make(which, param, screen_x, depth, height, ML_WALKER);
	case MT_WATCHER:
		object = mt_make(which, param, screen_x, depth, height, param == 0u ? ML_WATCHER_A : ML_WATCHER_B);
		if (object)
			mt_face(object, param == 1u);
		return object;
	case MT_DANCER:         /* (her script's own place: that game's x 300 on the screen, y 256, height 16) */
		object = mt_make(which, param, 300 + 0x20, 0x100 - 0x88 + mod_simpsons_camera_y(), 16u, ML_DANCER_WALK);
		if (object)
			OBJECT(object)->flags &= (uint8_t)~0x80u;       /* (out of sight: that game's still placeholder) */
		return object;
	case MT_MURPHY:
		object = mt_make(which, param, screen_x, depth, height, ML_MURPHY);
		if (object)
		{
			mt_face(object, true);
			OBJECT(object)->flags |= 0x02u;
			goon_of(object)->life = 3u;
		}
		return object;
	case MT_MOE:
		object = mt_make(which, param, screen_x, depth, height, ML_MOE_DOOR);
		if (object)
			mt_face(object, true);
		g_moes.moe_door = object;
		return object;
	case MT_CURTAIN:        /* (8 right and 2 nearer than its record) */
		g_moes.cue = false;
		return mt_make(which, param, screen_x + 8, depth - 2, height, ML_CURTAIN);
	case MT_DROPPER:
		object = mt_make(which, param, screen_x + 16, depth, height, param == 0u ? ML_DROP_0 : ML_DROP_1);
		if (object)
			goon_of(object)->heading = record[4];   /* (its feet's row in the map, for the floor it lays) */
		return object;
	case MT_RISER:
		return mt_make(which, param, screen_x + 16, depth, height, param == 0u ? ML_RISE_0 : ML_RISE_1);
	case MT_PROP:
		return mt_make(which, param, screen_x, depth, height, k_prop_looks[param % 5u]);
	case MT_BARNEY:
		object = mt_make(which, param, screen_x, depth, height, ML_BARNEY_POSE_0);
		if (object)
		{
			mt_face(object, true);
			OBJECT(object)->flags |= 0x02u;
		}
		return object;
	case MT_LAID_FOOD:      /* (a food, or the slingshot, lying where its record is: a pickup's, mod_pickups.c) */
	case MT_LAID_ITEM:
		object = mt_make(which, param, screen_x, depth, 0u, ML_PROP_0);
		if (object)
		{
			mod_lay_thing(object, param, height);
			kt_gone(object, goon_of(object));
		}
		return 0u;
	case MT_WOMAN:
		object = mt_make(which, param, screen_x, depth, height, ML_WOMAN_WALK);
		if (object)
		{
			mt_face(object, true);
			OBJECT(object)->flags |= 0x02u;
			goon_of(object)->life = 4u;
		}
		return object;
	}
	return 0u;
}

/* (the toilets' doors' and the shops' fronts' places on the screen there, where they open, and their goons) */
static const int16_t k_door_opens[4] = { 320, 224, 256, 288 };
static const int16_t k_front_opens[3] = { 256, 304, 352 };
static const uint8_t k_front_waits[3] = { 1, 24, 48 };

static void moes_door(uint32_t object, goon *t)
{
	switch (t->step)
	{
	case 0:                 /* (until the screen brings it under its place) */
		if ((int16_t)OBJECT(object)->screen_x >= k_door_opens[t->bob & 3u] + 0x20)
			break;
		effect(0x6000u, 0u);
		mt_look(object, t, ML_DOOR_OPEN);
		kt_strikes(object, true, 1u);
		{
			/* (its list: the first two always, the third with two players or more, the fourth with three; the
			   first's and the third's two, the second's always, the last's none) */
			unsigned out = 0;

			if ((t->bob & 3u) == 1u)
				out = 2u + (players() >= 2u) + (players() >= 3u);
			else if ((t->bob & 3u) != 3u)
				out = 1u + (players() >= 2u);
			for (unsigned goon_out = 0; goon_out < out; goon_out++)
				mt_let_out(object, 0u, 0x10u + 0x10u * goon_out);
			t->kept = (uint8_t)(out ? 16u * out : 24u);
		}
		mt_log(object, "toilet door opens");
		t->step = 1u;
		break;
	case 1:                 /* (its swing: then no more blow) */
		if (t->stay == 0u || --t->stay == 0u)
		{
			kt_strikes(object, false, 0u);
			t->step = 2u;
		}
		break;
	case 2:
		if (t->kept == 0u || --t->kept == 0u)
		{
			mt_look(object, t, ML_DOOR_CLOSE);
			t->step = 3u;
		}
		break;
	case 3:
		if (t->stay == 0u || --t->stay == 0u)
		{
			kt_look(object, ML_DOOR_SHUT);
			t->step = 4u;
		}
		break;
	}
	kt_passed(object, t, 0x20);
}

static void moes_front(uint32_t object, goon *t)
{
	const unsigned which = t->bob % 3u;

	switch (t->step)
	{
	case 0:
		if ((int16_t)OBJECT(object)->screen_x >= k_front_opens[which] + 0x20)
			break;
		t->kept = k_front_waits[which];
		t->step = 1u;
		break;
	case 1:                 /* (its wait; then it swings open and lets its goons out) */
		if (t->kept != 0u && --t->kept != 0u)
			break;
		effect(0x6000u, 0u);
		mt_look(object, t, ML_FRONT_OPEN);
		kt_strikes(object, true, 1u);
		if (which == 0u)
			mt_let_out(object, 0u, 0x10u);
		else if (which == 1u)
			mt_let_out(object, 5u, 0x10u);
		else
		{
			mt_let_out(object, 1u, 0x10u);
			if (players() >= 3u)
				mt_let_out(object, 3u, 0x30u);
		}
		mt_log(object, "shop front swings open");
		t->step = 2u;
		break;
	default:                /* (its swing, and gone: the doorway open) */
		if (t->stay == 0u || --t->stay == 0u)
		{
			kt_gone(object, t);
			return;
		}
		break;
	}
	kt_passed(object, t, 0x20);
}

static void moes_walker(uint32_t object, goon *t)
{
	switch (t->step)
	{
	case 0:
		if ((int16_t)OBJECT(object)->screen_x < 0x120 + 0x20)
		{
			t->kept = 32u;
			t->step = 1u;
		}
		break;
	case 1:
		if (--t->kept == 0u)
		{
			t->kept = 16u;
			t->step = 2u;
		}
		break;
	case 2:                 /* (a step down the screen) */
		mt_move(object, 0, -0x100);
		if (--t->kept == 0u)
		{
			mt_look(object, t, ML_WALKER_ACT);
			t->step = 3u;
		}
		break;
	case 3:
		if (t->stay == 0u || --t->stay == 0u)
		{
			mt_look(object, t, ML_WALKER);
			t->kept = 64u;
			t->step = 4u;
		}
		break;
	case 4:
		mt_move(object, 0x100, -0x100);
		if (OBJECT(object)->frame_time == 0u)
			kt_look(object, ML_WALKER);
		if (--t->kept == 0u)
			t->step = 5u;
		break;
	default:
		mt_move(object, 0x200, 0);
		if (OBJECT(object)->frame_time == 0u)
			kt_look(object, ML_WALKER);
		break;
	}
	kt_passed(object, t, 0x20);
}

/* the belly dancer's script there (scripted_object_scripts' fifth, 03D9F8): its moves, each its look (or none: as
   it was), its speeds across and in depth (in 256ths, depth up the screen), its facing (1 left), its frames */
static const struct { int8_t look; int16_t across_it, deep; uint8_t left, frames; } k_dancer[] = {
	{ -1, 0, 0, 0, 255 },                                   /* (out of sight: the 0A A0 that waits none, 256 frames) */
	{ ML_DANCER_WALK, -0x100, 0, 1, 96 },
	{ ML_DANCER_TURN, 0, 0, 1, 80 },
	{ ML_DANCER_WALK, 0x100, 0, 0, 48 },
	{ ML_DANCER_TURN, 0, 0, 0, 80 },
	{ ML_DANCER_WALK, -0x100, -0x100, 1, 12 },
	{ ML_DANCER_WALK, 0, 0, 1, 0 },                         /* (off her stage: down to the floor) */
	{ ML_DANCER_WALK, -0x100, 0, 1, 128 },
	{ ML_DANCER_WALK, -0x100, -0x100, 1, 64 } };

static void moes_dancer(uint32_t object, goon *t)
{
	const unsigned move = t->step;

	if (move >= sizeof(k_dancer) / sizeof(k_dancer[0]))
	{
		kt_gone(object, t);
		return;
	}
	if (move == 1u && t->paces == 0u && !g_moes.cue)   /* (out of sight until her curtain is up: there it always is by
	                                                  then, the screen going on faster than the players here may) */
		return;
	if (t->paces == 0u)     /* (the move begins) */
	{
		t->paces = 1u;
		t->kept = k_dancer[move].frames;
		if (k_dancer[move].look >= 0)
		{
			OBJECT(object)->flags |= 0x80u;
			kt_look(object, (unsigned)k_dancer[move].look);
			mt_face(object, k_dancer[move].left != 0u);
			if (move == 1u)
				mt_log(object, "belly dancer dances");
		}
	}
	mt_move(object, k_dancer[move].across_it, k_dancer[move].deep);
	if (OBJECT(object)->frame_time == 0u && k_dancer[move].look == ML_DANCER_WALK)
		kt_look(object, ML_DANCER_WALK);
	if (k_dancer[move].frames == 0u)        /* (her drop: down from 16 under a gravity of 60) */
	{
		OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed - 0x60);
		if ((int)OBJECT(object)->height + OBJECT(object)->height_speed <= 0)
		{
			OBJECT(object)->height = 0u;
			OBJECT(object)->height_speed = 0;
			t->paces = 0u;
			t->step++;
		}
		else
			OBJECT(object)->height = (uint16_t)(OBJECT(object)->height + OBJECT(object)->height_speed);
		return;
	}
	if (--t->kept == 0u)
	{
		t->paces = 0u;
		t->step++;
	}
	if ((int16_t)OBJECT(object)->screen_x < 0x20 + 0x20 || (int16_t)OBJECT(object)->screen_x > 0x1A0 + 0x20)
		kt_gone(object, t);
}

static void moes_murphy(uint32_t object, goon *t)
{
	switch (t->step)
	{
	case 0:                 /* (a blow sets him wailing) */
		if (!kt_hit(object))
			break;
		effect(0x6600u, 0u);
		mt_look(object, t, ML_MURPHY_HIT);
		mt_log(object, "Bleeding Gums Murphy wails");
		t->step = 1u;
		break;
	case 1:
		if (t->stay == 0u || --t->stay == 0u)
		{
			kt_look(object, ML_MURPHY);
			t->life--;
			t->stay = 128u;
			t->step = t->life ? 2u : 3u;
		}
		break;
	case 2:                 /* (128 frames, then a blow reaches him again) */
		if (--t->stay == 0u)
		{
			OBJECT(object)->flags |= 0x02u;
			t->step = 0u;
		}
		break;
	}
	kt_passed(object, t, 0x20);
}

static void moes_moe_door(uint32_t object, goon *t)
{
	if (t->step == 0u && mod_simpsons_camera_x() >= 400)       /* (Moe comes out, 102 to its right) */
	{
		const uint32_t moe = mt_make(MT_MOE_OUT, 0u, (int16_t)OBJECT(object)->screen_x + 102, (int16_t)OBJECT(object)->screen_y,
			16u, ML_MOE_1);

		if (moe)
		{
			goon_of(moe)->kept = 72u;
			mt_face(moe, true);
		}
		mt_log(object, "Moe comes out");
		t->step = 1u;
	}
	kt_passed(object, t, 0x40);
}

static void moes_moe(uint32_t object, goon *t)
{
	const bool leaving = mod_simpsons_camera_x() >= 0x340;

	if (leaving && t->step >= 5u && t->step < 8u)   /* (at 832: he stands a while, and walks off to the left) */
	{
		kt_look(object, ML_MOE_0);
		t->kept = 128u;
		t->step = 8u;
	}
	switch (t->step)
	{
	case 0:                 /* (in from the right, 72 frames) */
		mt_move(object, -0x100, 0);
		if (OBJECT(object)->frame_time == 0u)
			kt_look(object, ML_MOE_1);
		if (--t->kept == 0u)
		{
			if (g_moes.moe_door)
				OBJECT(g_moes.moe_door)->flags &= (uint8_t)~0x80u;
			mt_look(object, t, ML_MOE_2);
			t->step = 1u;
		}
		break;
	case 1:
		if (t->stay == 0u || --t->stay == 0u)
		{
			kt_look(object, ML_MOE_3);
			t->step = 2u;
		}
		break;
	case 2:                 /* (until the screen is at 568) */
		if (mod_simpsons_camera_x() >= 0x238)
		{
			mt_look(object, t, ML_MOE_4);
			t->step = 3u;
		}
		break;
	case 3:
		if (t->stay == 0u || --t->stay == 0u)
		{
			if (g_moes.moe_door)
				OBJECT(g_moes.moe_door)->flags |= 0x80u;
			kt_look(object, ML_MOE_1);
			mt_face(object, false);
			t->step = 4u;
		}
		break;
	case 4:                 /* (to the right, to his place) */
		mt_move(object, 0x100, 0);
		if (OBJECT(object)->frame_time == 0u)
			kt_look(object, ML_MOE_1);
		if ((int16_t)OBJECT(object)->screen_x >= 0x100 + 0x20)
		{
			mt_look(object, t, ML_MOE_0);
			t->step = 5u;
		}
		break;
	case 5:                 /* (standing; then 32 frames walking one way or the other, about his place) */
		if (t->stay == 0u || --t->stay == 0u)
		{
			const bool left = (roll(object) & 1u) != 0u;

			kt_look(object, ML_MOE_1);
			mt_face(object, left);
			t->kept = 32u;
			t->step = 6u;
		}
		break;
	case 6:
		{
			const bool left = (OBJECT(object)->flags & 0x40u) != 0u;
			const int x = (int16_t)OBJECT(object)->screen_x;

			if ((left && x > 0xE0 + 0x20) || (!left && x < 0x100 + 0x20))
				mt_move(object, left ? -0x100 : 0x100, 0);
			if (OBJECT(object)->frame_time == 0u)
				kt_look(object, ML_MOE_1);
			if (--t->kept == 0u)
				mt_look(object, t, ML_MOE_0), t->step = 5u;
		}
		break;
	case 8:
		if (--t->kept == 0u)
		{
			kt_look(object, ML_MOE_1);
			mt_face(object, true);
			t->step = 9u;
		}
		break;
	case 9:                 /* (off to the left) */
		mt_move(object, -0x100, 0);
		if (OBJECT(object)->frame_time == 0u)
			kt_look(object, ML_MOE_1);
		if ((int16_t)OBJECT(object)->screen_x < 0x30 + 0x20)
		{
			kt_gone(object, t);
			return;
		}
		break;
	}
	kt_passed(object, t, 0x40);
}

static void moes_curtain(uint32_t object, goon *t)
{
	switch (t->step)
	{
	case 0:                 /* (until the screen is at 1072) */
		if (mod_simpsons_camera_x() >= 1072)
		{
			t->kept = 64u;
			mt_log(object, "curtain rises");
			t->step = 1u;
		}
		break;
	case 1:                 /* (up 2 a frame, 64 frames, holding the screen; half way up the watcher can be hit) */
		OBJECT(object)->height = (uint16_t)(OBJECT(object)->height + 0x200u);
		mod_simpsons_camera_hold(true, false);
		if (--t->kept == 32u)
			g_moes.cue = true;
		if (t->kept == 0u)
		{
			kt_gone(object, t);
			return;
		}
		break;
	}
	kt_passed(object, t, 0x40);
}

static void moes_dropper(uint32_t object, goon *t)
{
	switch (t->step)
	{
	case 0:                 /* (once the screen has stopped at the street's end: 32 frames, then down) */
		if (mod_simpsons_camera_x() < mod_simpsons_camera_most())
			break;
		t->kept = 32u;
		t->step = 1u;
		break;
	case 1:
		if (--t->kept == 0u)
		{
			if (t->bob == 0u)
				effect(0x1300u, 0u);
			t->kept = 64u;
			t->step = 2u;
		}
		break;
	case 2:                 /* (down half a pixel a frame, from 32) */
		OBJECT(object)->height = (uint16_t)(OBJECT(object)->height > 0x80u ? OBJECT(object)->height - 0x80u : 0u);
		if (--t->kept == 0u)
		{
			if (t->bob == 0u)       /* (the floor under them laid: from 5 columns left of it, 6 cells from its own row;
			                           its column as the stage engine finds a place's, cell_at) */
			{
				const int place = ((int16_t)OBJECT(object)->screen_x - 0x60 + (int)(LAYER(LAYER_B)->x >> 8)) & ~7;

				mod_stage_moes_floor(1, (place - 26) / 8 - 5, t->heading / 8 - 16);
				g_moes.booths_down = true;
			}
			mt_log(object, "booths' scenery comes down");
			t->step = 3u;
		}
		break;
	}
}

static void moes_riser(uint32_t object, goon *t)
{
	switch (t->step)
	{
	case 0:
		if (!g_moes.boss_beaten)
			break;
		if (t->bob != 0u)
			effect(0x1500u, 0u);
		t->kept = 32u;
		OBJECT(object)->height_speed = 0x40;
		t->step = 1u;
		break;
	case 1:                 /* (up a quarter of a pixel a frame, 32 frames; then faster and faster to 128) */
		if (t->kept)
			t->kept--;
		else
			OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed + 4);
		OBJECT(object)->height = (uint16_t)(OBJECT(object)->height + (uint16_t)OBJECT(object)->height_speed);
		if (OBJECT(object)->height_whole >= 0x80u)
			t->step = 2u;
		break;
	}
}

static void moes_barney(uint32_t object, goon *t)
{
	static const uint8_t k_poses[4] = { ML_BARNEY_POSE_0, ML_BARNEY_POSE_1, ML_BARNEY_POSE_2, ML_BARNEY_POSE_3 };

	switch (t->step)
	{
	case 0:                 /* (posing, a new pose every 128 frames; hit, or the screen at 624, off) */
		if (kt_hit(object))
		{
			effect(0x6300u, 0u);
			mt_look(object, t, ML_BARNEY_HIT);
			mt_log(object, "Barney is hit");
			t->step = 1u;
			break;
		}
		if ((tmnt_board.frame & 0x7Fu) == 0u)
			kt_look(object, k_poses[++t->paces & 3u]);
		if (mod_simpsons_camera_x() >= 0x270)
		{
			OBJECT(object)->flags &= (uint8_t)~0x02u;
			mt_look(object, t, ML_BARNEY_POSE_2);
			t->step = 1u;
		}
		break;
	case 1:
		if (t->stay == 0u || --t->stay == 0u)
		{
			OBJECT(object)->flags &= (uint8_t)~0x02u;
			kt_look(object, ML_BARNEY_WALK);
			mt_face(object, true);
			t->step = 2u;
		}
		break;
	default:                /* (off to the left) */
		mt_move(object, -0x180, 0);
		if (OBJECT(object)->frame_time == 0u)
			kt_look(object, ML_BARNEY_WALK);
		break;
	}
	kt_passed(object, t, 0x20);
}

static void moes_woman(uint32_t object, goon *t)
{
	const uint32_t barrel = t->its_hat;
	const bool carrying = barrel != 0u && (OBJECT(barrel)->kind & 0x7Fu) == GOON_KIND && goon_of(barrel)->variant == MT_BARREL
		&& goon_of(barrel)->step == 0u;

	if (t->step < 4u && kt_hit(object))     /* (hit: she drops it, and runs) */
	{
		if (carrying)
		{
			goon_of(barrel)->step = 1u;
			OBJECT(barrel)->height_speed = 0;
		}
		OBJECT(object)->flags &= (uint8_t)~0x02u;
		kt_look(object, ML_WOMAN_RUN);
		mt_face(object, false);
		mt_log(object, "woman in green is hit");
		t->step = 4u;
	}
	switch (t->step)
	{
	case 0:                 /* (her barrel on her back; in from the right, 64 frames) */
		t->its_hat = mt_make(MT_BARREL, 0u, (int16_t)OBJECT(object)->screen_x, (int16_t)OBJECT(object)->screen_y,
			OBJECT(object)->height_whole + 0x40u, ML_BARREL);
		t->kept = 64u;
		mt_log(object, "woman in green walks in");
		t->step = 1u;
		break;
	case 1:
		mt_move(object, -0x100, 0);
		if (OBJECT(object)->frame_time == 0u)
			kt_look(object, ML_WOMAN_WALK);
		if (--t->kept == 0u)
		{
			mt_look(object, t, ML_WOMAN_TOSS);
			t->kept = 8u;
			t->step = 2u;
		}
		break;
	case 2:                 /* (8 frames, and the barrel tossed at the players) */
		if (--t->kept == 0u && carrying)
		{
			goon_of(barrel)->step = 2u;
			OBJECT(barrel)->height_speed = 0x300;
			mt_look(barrel, goon_of(barrel), ML_BARREL_TOSS);
			kt_strikes(barrel, true, 1u);
			mt_log(object, "woman in green tosses her barrel");
		}
		if (t->stay == 0u || --t->stay == 0u)
		{
			mt_look(object, t, ML_WOMAN_AFTER);
			t->step = 3u;
		}
		break;
	case 3:
		if (t->stay == 0u || --t->stay == 0u)
		{
			OBJECT(object)->flags &= (uint8_t)~0x02u;
			kt_look(object, ML_WOMAN_RUN);
			mt_face(object, false);
			t->step = 4u;
		}
		break;
	default:                /* (off to the right) */
		mt_move(object, 0x200, 0);
		if (OBJECT(object)->frame_time == 0u)
			kt_look(object, ML_WOMAN_RUN);
		break;
	}
	if (carrying && t->step <= 2u)          /* (the barrel where she carries it) */
	{
		OBJECT(barrel)->x = OBJECT(object)->x;
		OBJECT(barrel)->y = OBJECT(object)->y - 0x400u;
		OBJECT(barrel)->height = (uint16_t)(OBJECT(object)->height + 0x4000u);
		OBJECT(barrel)->flags = (uint8_t)((OBJECT(barrel)->flags & ~0x40u) | (OBJECT(object)->flags & 0x40u));
	}
	kt_passed(object, t, 0x20);
}

/* her barrel: carried (step 0), dropped (1), tossed rolling at the players, striking them (2), bouncing (3), then
   sliding to a stop and bursting */
static void moes_barrel(uint32_t object, goon *t)
{
	switch (t->step)
	{
	case 0:
		break;
	case 1:
	case 2:
	case 3:
		if (t->step != 1u)
			mt_move(object, (OBJECT(object)->flags & 0x40u) ? -0x300 : 0x300, 0);
		OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed - 0x40);
		if ((int)OBJECT(object)->height + OBJECT(object)->height_speed <= 0)
		{
			OBJECT(object)->height = 0u;
			effect(0x6500u, 0u);
			if (t->step == 1u && JAPANESE(OBSTACLES))
			{
				/* (the Japanese set's, dropped as she is hit: it breaks open where it lands, its hot dog left) */
				effect(0x6C00u, 0u);
				mod_lay_thing(object, 1u, 0u);
				kt_gone(object, t);
				return;
			}
			if (t->step == 2u)
			{
				OBJECT(object)->height_speed = 0x200;   /* (a bounce) */
				t->step = 3u;
			}
			else
			{
				OBJECT(object)->height_speed = 0;
				t->kept = 24u;
				t->step = 4u;
			}
		}
		else
			OBJECT(object)->height = (uint16_t)(OBJECT(object)->height + OBJECT(object)->height_speed);
		break;
	default:                /* (its slide, then gone in a burst of its sound) */
		mt_move(object, (OBJECT(object)->flags & 0x40u) ? -0x100 : 0x100, 0);
		if (--t->kept == 0u)
		{
			effect(0x6C00u, 0u);
			kt_gone(object, t);
			return;
		}
		break;
	}
	kt_passed(object, t, 0x20);
}

static void moes_thing_run(uint32_t object, goon *t)
{
	if (t->timer != 0u && --t->timer != 0u)     /* (its place on the screen is known from its second frame) */
		return;
	switch (t->variant)
	{
	case MT_DOOR:
		moes_door(object, t);
		break;
	case MT_FRONT:
		moes_front(object, t);
		break;
	case MT_WALKER:
		moes_walker(object, t);
		break;
	case MT_WATCHER:        /* (standing; the first can be hit once the curtain is half up, once) */
		if (t->bob == 0u && t->step == 0u && g_moes.cue)
		{
			OBJECT(object)->flags |= 0x02u;
			t->step = 1u;
		}
		else if (t->step == 1u && kt_hit(object))
		{
			mt_log(object, "watcher is hit");
			t->step = 2u;
		}
		if (OBJECT(object)->frame_time == 0u)
			kt_look(object, t->sweep_way);
		kt_passed(object, t, 0x20);
		break;
	case MT_DANCER:
		moes_dancer(object, t);
		break;
	case MT_MURPHY:
		moes_murphy(object, t);
		break;
	case MT_MOE:
		moes_moe_door(object, t);
		break;
	case MT_MOE_OUT:
		moes_moe(object, t);
		break;
	case MT_CURTAIN:
		moes_curtain(object, t);
		break;
	case MT_DROPPER:
		moes_dropper(object, t);
		break;
	case MT_RISER:
		moes_riser(object, t);
		break;
	case MT_PROP:           /* (its look goes round; gone once the screen has passed it) */
		if (OBJECT(object)->frame_time == 0u)
			kt_look(object, t->sweep_way);
		kt_passed(object, t, 0);
		break;
	case MT_BARNEY:
		moes_barney(object, t);
		break;
	case MT_WOMAN:
		moes_woman(object, t);
		break;
	case MT_BARREL:
		moes_barrel(object, t);
		break;
	}
}

/* ---- the forest's things ----

   The forest's things of its list 1, as that game has them (its objects/scripted_object.c and floor_scenery.c,
   items.c), each an object that shows a look of their block (FT_TYPE, in the forest's palette: mod/tools/mapping.py)
   and does what it does there. The stage's file has a record of type THING for each (mod/tools/build_stage.py,
   FOREST_THINGS): its 'way' which, its number that game's param, its height its z:
     48  one on that game's scripts (scripted_object, type E9; the program's scripted_object_scripts, 03D8B5, by the
         param): 0 the frog on the cemetery's sign, which waits until the screen has brought it to 0A0 across, hops
         down onto the sign's foot and onto the ground, and hops off into the distance, smaller each frame; 6 (and
         86) a small frog at its place, which waits the same and hops five times to the right, the last smaller each
         frame, and is gone; 7 to 9 the birds that fly off far back at the forest's end, small, rising and turning
         away. The scripts' commands are theirs (FT_ below): the frames a wait, a look, a place (on its screen: as
         Springfield Butte's bluebird is turned), speeds and their accelerations (8.8, the turtle game's: larger y
         further back), a landing at a height (once falling to it), a sound, a zoom (40 its own size) and its step,
         a wait for the screen to bring it to a place across. As there it is gone 32 left of the screen's side or 33
         past its right
     49  a piece of the moon (looping_scenery_leaving, type E8, kind 0F: its param 4 the animation 18, 7 the 1B), which
         comes in from that game's x 1A0 on the screen, left at its speed (looping_scenery_moves: 24 and 30 256ths a
         frame) as well as with the scroll, round again 512 further right while the scroll is short of 06B0, and
         after that gone once it is off the screen
     50  the slingshot lying where its record is (a pickup's, mod_pickups.c), as Moe's Tavern's
   Its rocks to throw are a goon's type of their own (114), lying. */
enum { FT_SCRIPT = 48, FT_MOON, FT_LAID_ITEM };
enum { FL_SIT, FL_HOP, FL_BIRD, FL_MOON_4, FL_MOON_7 };
/* (the scripts' commands, and their operands) */
enum { FT_END, FT_WAIT, FT_LOOK, FT_HIDE, FT_PLACE, FT_SPEEDS, FT_ACCEL, FT_LAND, FT_SOUND, FT_ZOOM, FT_ZOOM_STEP,
	FT_WAIT_X };
typedef struct { uint8_t op; int16_t a, b, c; } ft_command;

/* the hops of the frog on the sign (script 0) and of the small frogs (6) */
#define FT_HOP(x, y, z, land) { FT_LOOK, FL_HOP, 0, 0 }, { FT_SOUND, 0x2F00, 0, 0 }, { FT_SPEEDS, x, y, z }, \
	{ FT_ACCEL, 0, 0, -96 }, { FT_LAND, land, 0, 0 }
static const ft_command k_ft_sign_frog[] = {
	{ FT_PLACE, 0x174, 0xC8, 0x3A }, { FT_LOOK, FL_SIT, 0, 0 }, { FT_WAIT_X, 0xA0, 0, 0 },
	FT_HOP(512, 0, 512, 0x24), { FT_LOOK, FL_SIT, 0, 0 }, { FT_WAIT, 0x30, 0, 0 },
	FT_HOP(512, 0, 512, 0), { FT_LOOK, FL_SIT, 0, 0 }, { FT_WAIT, 0x50, 0, 0 },
	{ FT_ZOOM, 0x40, 0, 0 }, { FT_ZOOM_STEP, 2, 0, 0 },
	FT_HOP(512, 128, 1024, 0), { FT_SOUND, 0x2F00, 0, 0 }, { FT_SPEEDS, 384, 96, 1024 }, { FT_ACCEL, 0, 0, -96 },
	{ FT_LAND, 0, 0, 0 }, { FT_SOUND, 0x2F00, 0, 0 }, { FT_SPEEDS, 256, 48, 1024 }, { FT_ACCEL, 0, 0, -96 },
	{ FT_LAND, 8, 0, 0 }, { FT_SOUND, 0x4800, 0, 0 }, { FT_END, 0, 0, 0 } };
static const ft_command k_ft_small_frog[] = {
	{ FT_ZOOM, 0x80, 0, 0 }, { FT_LOOK, FL_SIT, 0, 0 }, { FT_WAIT_X, 0xA0, 0, 0 },
	FT_HOP(576, 0, 576, 0), { FT_LOOK, FL_SIT, 0, 0 }, { FT_WAIT, 0x38, 0, 0 },
	FT_HOP(576, 0, 576, 0), { FT_LOOK, FL_SIT, 0, 0 }, { FT_WAIT, 0x30, 0, 0 },
	FT_HOP(640, 0, 576, 0), { FT_LOOK, FL_SIT, 0, 0 }, { FT_WAIT, 0x3C, 0, 0 },
	FT_HOP(576, 0, 576, 0), { FT_LOOK, FL_SIT, 0, 0 }, { FT_WAIT, 0x34, 0, 0 },
	{ FT_ZOOM_STEP, 9, 0, 0 }, FT_HOP(576, 0, 576, 0), { FT_END, 0, 0, 0 } };
static const ft_command k_ft_bird_7[] = {
	{ FT_HIDE, 0, 0, 0 }, { FT_PLACE, 0xB0, 0xF0, 0x18 }, { FT_ZOOM, 0xFF, 0, 0 }, { FT_WAIT, 1, 0, 0 },
	{ FT_SPEEDS, 0, 0, 240 }, { FT_ACCEL, 12, 0, -1 }, { FT_LOOK, FL_BIRD, 0, 0 }, { FT_WAIT, 0x40, 0, 0 },
	{ FT_ACCEL, 0, 0, 1 }, { FT_WAIT, 0xC0, 0, 0 }, { FT_END, 0, 0, 0 } };
static const ft_command k_ft_bird_8[] = {
	{ FT_HIDE, 0, 0, 0 }, { FT_PLACE, 0xC2, 0xF0, 0x05 }, { FT_ZOOM, 0xFF, 0, 0 }, { FT_WAIT, 1, 0, 0 },
	{ FT_LOOK, FL_BIRD, 0, 0 }, { FT_WAIT, 0x10, 0, 0 }, { FT_SPEEDS, 128, 0, 480 }, { FT_ACCEL, 16, 0, -2 },
	{ FT_WAIT, 0x40, 0, 0 }, { FT_ACCEL, 0, 0, 0 }, { FT_WAIT, 0xC0, 0, 0 }, { FT_END, 0, 0, 0 } };
static const ft_command k_ft_bird_9[] = {
	{ FT_HIDE, 0, 0, 0 }, { FT_PLACE, 0x101, 0xF0, 0x05 }, { FT_ZOOM, 0xFF, 0, 0 }, { FT_WAIT, 0x28, 0, 0 },
	{ FT_LOOK, FL_BIRD, 0, 0 }, { FT_SPEEDS, -256, 0, 384 }, { FT_ACCEL, 24, 0, -1 }, { FT_WAIT, 0x40, 0, 0 },
	{ FT_ACCEL, 0, 0, 0 }, { FT_WAIT, 0xC0, 0, 0 }, { FT_END, 0, 0, 0 } };
#undef FT_HOP

/* (each one's accelerations and its zoom's step, by its object's slot) */
static int16_t g_ft_accel[64][3];
static uint8_t g_ft_zoom_step[64];

static const ft_command *ft_script(unsigned param)
{
	switch (param & 0x7Fu)
	{
	case 0: return k_ft_sign_frog;
	case 6: return k_ft_small_frog;
	case 7: return k_ft_bird_7;
	case 8: return k_ft_bird_8;
	case 9: return k_ft_bird_9;
	default: return NULL;
	}
}

static unsigned ft_slot(uint32_t object)
{
	return (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u) & 63u;
}

static void ft_log(uint32_t object, const char *what)
{
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "thing %u frame %llu: the forest's %s\n", ft_slot(object), (unsigned long long)tmnt_board.frame, what);
}

/* one of them put in from its record (krusty_thing) */
static uint32_t forest_thing(const uint8_t *record, int screen_x, int depth)
{
	const unsigned which = record[7], param = record[8], height = record[5];
	uint32_t object = 0u;

	switch (which)
	{
	case FT_SCRIPT:
		{
			const ft_command *script = ft_script(param);
			int x = screen_x, at = depth, up = (int)height;

			if (script == NULL)
				return 0u;
			/* (a place its script puts it at before its first wait: that game's on its screen) */
			for (const ft_command *command = script; command->op != FT_END && command->op != FT_WAIT
				&& command->op != FT_WAIT_X; command++)
				if (command->op == FT_PLACE)
				{
					x = command->a + 0x20;
					at = command->b - 0x88 + mod_simpsons_camera_y();
					up = command->c;
				}
			object = kt_make_of(FT_TYPE, which, param, x, at, (unsigned)up, FL_SIT);
			if (!object)
				return 0u;
			goon_of(object)->paces = 0u;            /* (its script's next command) */
			goon_of(object)->kept = 0xFFu;          /* (no landing to wait for) */
			goon_of(object)->step = 0u;
			g_ft_accel[ft_slot(object)][0] = g_ft_accel[ft_slot(object)][1] = g_ft_accel[ft_slot(object)][2] = 0;
			g_ft_zoom_step[ft_slot(object)] = 0u;
		}
		break;
	case FT_MOON:
		object = kt_make_of(FT_TYPE, which, param, screen_x, depth, height, param == 7u ? FL_MOON_7 : FL_MOON_4);
		if (object)
			goon_of(object)->lying = param == 7u ? 0x30u : 0x24u;   /* (its speed: looping_scenery_moves) */
		break;
	case FT_LAID_ITEM:
		object = kt_make_of(FT_TYPE, which, param, screen_x, depth, 0u, FL_SIT);
		if (object)
		{
			mod_lay_thing(object, param, height);
			kt_gone(object, goon_of(object));
		}
		return 0u;
	default:
		return 0u;
	}
	if (object && getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "thing %u frame %llu: the forest's thing %u (param %02x) comes\n", ft_slot(object),
			(unsigned long long)tmnt_board.frame, which, param);
	return object;
}

/* its script's commands from the next, until one waits (false: it is over, and gone) */
static bool ft_commands(uint32_t object, goon *t)
{
	const ft_command *script = ft_script(t->bob);
	const unsigned slot = ft_slot(object);

	if (script == NULL)
		return false;
	for (;;)
	{
		const ft_command *command = &script[t->paces++];

		switch (command->op)
		{
		case FT_END:
			return false;
		case FT_WAIT:
			t->stay = (uint16_t)command->a;
			return true;
		case FT_WAIT_X:
			t->lying = (uint16_t)command->a;
			return true;
		case FT_LAND:
			t->kept = (uint8_t)command->a;
			return true;
		case FT_LOOK:
			OBJECT(object)->flags |= 0x80u;
			kt_look(object, (unsigned)command->a);
			break;
		case FT_HIDE:
			OBJECT(object)->flags &= (uint8_t)~0x80u;
			break;
		case FT_PLACE:          /* (put there when it was made: forest_thing) */
			break;
		case FT_SPEEDS:
			OBJECT(object)->x_speed = command->a;
			OBJECT(object)->y_speed = command->b;
			OBJECT(object)->height_speed = command->c;
			break;
		case FT_ACCEL:
			g_ft_accel[slot][0] = command->a;
			g_ft_accel[slot][1] = command->b;
			g_ft_accel[slot][2] = command->c;
			break;
		case FT_SOUND:
			effect((uint16_t)command->a, 0u);
			break;
		case FT_ZOOM:
			t->zoom = (uint8_t)command->a;
			break;
		case FT_ZOOM_STEP:
			g_ft_zoom_step[slot] = (uint8_t)command->a;
			break;
		}
	}
}

/* one on that game's scripts: its speeds, its zoom and its place go on, until what it waits for comes */
static void forest_scripted(uint32_t object, goon *t)
{
	const unsigned slot = ft_slot(object);

	if (t->step == 0u)              /* (its first frame: its commands up to its first wait) */
	{
		t->step = 1u;
		if (!ft_commands(object, t))
			kt_gone(object, t);
		return;
	}
	if ((int16_t)OBJECT(object)->screen_x < MOD_SCREEN_LEFT - 0x20 || (int16_t)OBJECT(object)->screen_x > MOD_SCREEN_RIGHT + 0x21)
	{
		kt_gone(object, t);
		return;
	}
	OBJECT(object)->x_speed = (int16_t)(OBJECT(object)->x_speed + g_ft_accel[slot][0]);
	OBJECT(object)->y_speed = (int16_t)(OBJECT(object)->y_speed + g_ft_accel[slot][1]);
	OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed + g_ft_accel[slot][2]);
	if (t->zoom != 0u && g_ft_zoom_step[slot] != 0u)
		t->zoom = (uint8_t)(t->zoom + g_ft_zoom_step[slot] > 0xFFu ? 0xFFu : t->zoom + g_ft_zoom_step[slot]);
	OBJECT(object)->x += (uint32_t)(int32_t)OBJECT(object)->x_speed;
	OBJECT(object)->y += (uint32_t)(int32_t)OBJECT(object)->y_speed;
	{
		const int height = (int)OBJECT(object)->height + OBJECT(object)->height_speed;

		OBJECT(object)->height = (uint16_t)(height > 0 ? height : 0);
	}
	if (t->lying != 0u)             /* (waiting for the screen to bring it to its place across) */
	{
		if ((int16_t)OBJECT(object)->screen_x - 0x20 > (int)t->lying)
			return;
		t->lying = 0u;
	}
	else if (t->kept != 0xFFu)      /* (waiting to land at its height) */
	{
		if (OBJECT(object)->height_speed > 0 || (int)OBJECT(object)->height_whole > (int)t->kept)
			return;
		OBJECT(object)->height = (uint16_t)(t->kept << 8);
		t->kept = 0xFFu;
		OBJECT(object)->x_speed = OBJECT(object)->y_speed = OBJECT(object)->height_speed = 0;
		g_ft_accel[slot][0] = g_ft_accel[slot][1] = g_ft_accel[slot][2] = 0;
	}
	else if (t->stay > 1u)
	{
		t->stay--;
		return;
	}
	if (!ft_commands(object, t))
	{
		ft_log(object, "scripted thing is over");
		kt_gone(object, t);
	}
}

/* a piece of the moon: in from the screen's right, round again until the scroll is at 06B0, then gone off the screen */
static void forest_moon(uint32_t object, goon *t)
{
	if (t->step == 0u)
	{
		OBJECT(object)->x += (uint32_t)((0x1A0 + 0x20 - (int16_t)OBJECT(object)->screen_x) * 256);
		t->front = 2u;
		t->step = 1u;
		return;
	}
	OBJECT(object)->x -= t->lying;
	if (t->step == 1u)
	{
		const int low = MOD_SCREEN_LEFT - 0x40, span = MOD_SCREEN_RIGHT - MOD_SCREEN_LEFT + 0xC0;

		if ((int16_t)OBJECT(object)->screen_x < low)
			OBJECT(object)->x += (uint32_t)(span * 256);
		if (mod_simpsons_camera_x() >= 0x6B0)
			t->step = 2u;
	}
	else if ((int16_t)OBJECT(object)->screen_x < MOD_SCREEN_LEFT - 0x40 || (int16_t)OBJECT(object)->screen_x > MOD_SCREEN_RIGHT + 0x40)
	{
		ft_log(object, "moon's piece is gone");
		kt_gone(object, t);
		return;
	}
	if (OBJECT(object)->frame_time == 0u)
		kt_look(object, t->sweep_way);
}

static void forest_thing_run(uint32_t object, goon *t)
{
	if (t->variant == FT_MOON)
		forest_moon(object, t);
	else
		forest_scripted(object, t);
}

/* ---- Channel 6's things ----

   Channel 6's things of its list 1, as that game has them (its objects/doors.c, goon_lift.c, kent_brockman.c,
   stage_props.c, shaking_scenery.c, items.c), each an object that shows a look of their block (C6_TYPE, in the
   stage's palette: mod/tools/mapping.py, CHANNEL6_LOOKS) and does what it does there. The stage's file has a record of
   type THING for each (mod/tools/build_stage.py): its 'way' which, its number that game's param, its height its z:
     1   a cherry tree (shaking_scenery, two): Krustyland's orange tree with its own looks: a blow shakes it and an
         apple jumps out, one a player (the second tree's: one more); then "all gone, beat it!" from a rabbit
     40  a studio door (door_kind_12: two on the floor, two on the balcony): it swings open once the screen brings it
         under its place (036488, by its number), striking as it swings (a player is knocked down), and lets out its
         list's enemies, one, and with three players or more two (a goon with a hat, a goon, a fat goon or a goon with
         a hat, by its number), each standing in the doorway and stepping out; 16 frames an enemy later it closes
     41  the goons' lift: unseen until the screen brings it on (left of 140 there); then it comes down from 192 with two
         fat goons on it (E_RIDE), a pixel a frame: 96 frames to the balcony, where it stops 128 (its upper gate opens,
         and the first fat goon gets off), 96 more to the floor, where its lower gate opens and the other walks out;
         32 frames later it can be hit, for 96, and then it rises away. Its two gates (46) are put in with it, each
         opening at the lift's step its table names (033D96) and swinging wide after its wait
     42  Kent Brockman at his desk (kent_brockman): reading; a blow makes him look up, the next four startle him (32
         frames out of the blows' reach, 64 reading, then he can be hit again), and the sixth knocks his papers over,
         for good
     43  the big screen's pictures (poster_pair: MISSING and Mr. Burns by turns), and with it the monitors' (47), 120
         to its right and 16 nearer; gone once the screen has passed them
     44  a food and 45 a weapon lying where its record is (a pickup's, mod_pickups.c), as Moe's Tavern's
   Its things to throw (the soda can, the telephone, the throwing stars) are goons' types of their own, lying. */
enum { C6_DOOR = 40, C6_LIFT, C6_KENT, C6_POSTER, C6_LAID_FOOD, C6_LAID_ITEM, C6_GATE, C6_MONITORS };
/* (their looks past Krustyland's: CHANNEL6_OWN_LOOKS's order) */
enum { CL_DOOR_SHUT = 38, CL_DOOR_OPEN, CL_DOOR_CLOSE, CL_LIFT, CL_GATE, CL_GATE_OPENING, CL_GATE_OPEN, CL_KENT,
	CL_KENT_LOOKS_UP, CL_KENT_STARTLED, CL_KENT_UPSET, CL_POSTER, CL_MONITORS };
/* (the lift's steps: unseen, coming down, at the balcony, down again, at the floor, open to blows, rising) */
enum { LS_UNSEEN, LS_DOWN, LS_BALCONY, LS_DOWN_AGAIN, LS_FLOOR, LS_OPEN, LS_RISING };

/* a look, and its frames left in 'stay' */
static void c6_look(uint32_t object, goon *t, unsigned look)
{
	kt_look(object, look);
	t->stay = (uint16_t)kt_time(look);
}

/* one of them put in from its record (krusty_thing) */
static uint32_t channel6_thing(const uint8_t *record, int screen_x, int depth)
{
	const unsigned which = record[7], param = record[8], height = record[5];
	uint32_t object = 0u, other;

	switch (which)
	{
	case C6_DOOR:
		object = kt_make(which, param, screen_x, depth, height, CL_DOOR_SHUT);
		break;
	case C6_LIFT:           /* (and its two gates, 2 and 16 nearer: the upper 99 up, the lower on the floor) */
		object = kt_make(which, param, screen_x, depth, height, CL_LIFT);
		if (!object)
			break;
		OBJECT(object)->flags &= (uint8_t)~0x80u;
		goon_of(object)->front = 2u;
		for (unsigned gate = 0; gate < 2u; gate++)
			if ((other = kt_make(C6_GATE, gate, screen_x, depth - (gate ? 16 : 2), gate ? 0u : 99u, CL_GATE)) != 0u)
			{
				goon_of(other)->its_hat = object;
				goon_of(other)->front = 2u;
				goon_of(other)->timer = 2u;
			}
		break;
	case C6_KENT:
		object = kt_make(which, param, screen_x, depth, height, CL_KENT);
		break;
	case C6_POSTER:
		object = kt_make(which, param, screen_x, depth, height, CL_POSTER);
		if ((other = kt_make(C6_MONITORS, 1u, screen_x + 120, depth - 16, 0u, CL_MONITORS)) != 0u)
			goon_of(other)->timer = 2u;
		break;
	case C6_LAID_FOOD:
	case C6_LAID_ITEM:
		object = kt_make(which, param, screen_x, depth, 0u, KL_LEAF);
		if (object)
		{
			mod_lay_thing(object, param, height);
			kt_gone(object, goon_of(object));
		}
		return 0u;
	default:
		break;
	}
	if (object)
		goon_of(object)->timer = 2u;    /* (its place on the screen is known from its second frame) */
	return object;
}

static void channel6_door(uint32_t object, goon *t)
{
	/* (where each opens on the screen there, by its number, and its list's enemy: door_kind_12_enemy_lists, a goon
	   with a hat stepping out, a goon walking up, a fat goon; the first always, a second with three players or more) */
	static const int16_t k_opens[4] = { 0x140, 0xE0, 0x100, 0x120 };
	static const uint8_t k_types[4] = { 1, 0, 5, 1 };
	const unsigned which = t->bob & 3u;

	switch (t->step)
	{
	case 0:                 /* (until the screen brings it under its place) */
		if ((int16_t)OBJECT(object)->screen_x >= k_opens[which] + 0x20)
			break;
		effect(0x6000u, 0u);
		c6_look(object, t, CL_DOOR_OPEN);
		kt_strikes(object, true, 1u);
		{
			const unsigned out = 1u + (players() >= 3u);

			for (unsigned enemy = 0; enemy < out; enemy++)
				springfield_put(k_types[which], (int16_t)OBJECT(object)->screen_x, (int16_t)OBJECT(object)->screen_y + 2,
					OBJECT(object)->height_whole ? OBJECT(object)->height_whole - 1u : 0u, E_DOOR, 0x10u + 0x10u * enemy, 4u);
			t->kept = (uint8_t)(16u * out);
		}
		kt_log(object, "door opens");
		t->step = 1u;
		break;
	case 1:                 /* (its swing: then no more blow) */
		if (t->stay == 0u || --t->stay == 0u)
		{
			kt_strikes(object, false, 0u);
			t->step = 2u;
		}
		break;
	case 2:
		if (t->kept == 0u || --t->kept == 0u)
		{
			c6_look(object, t, CL_DOOR_CLOSE);
			t->step = 3u;
		}
		break;
	case 3:
		if (t->stay == 0u || --t->stay == 0u)
		{
			kt_look(object, CL_DOOR_SHUT);
			t->step = 4u;
		}
		break;
	default:
		break;
	}
	kt_passed(object, t, 0x10);
}

static void channel6_lift(uint32_t object, goon *t)
{
	switch (t->step)
	{
	case LS_UNSEEN:         /* (until the screen brings it on: then down, with its two fat goons on it) */
		if ((int16_t)OBJECT(object)->screen_x >= 0x140 + 0x20)
			break;
		OBJECT(object)->flags |= 0x80u;
		for (unsigned rider = 0; rider < 2u; rider++)
			springfield_put(5u, (int16_t)OBJECT(object)->screen_x + (rider ? -16 : 16), (int16_t)OBJECT(object)->screen_y,
				OBJECT(object)->height_whole, E_RIDE, rider, 4u);
		kt_log(object, "lift comes down with its two fat goons");
		t->stay = 0x60u;
		t->step = LS_DOWN;
		break;
	case LS_DOWN:
	case LS_DOWN_AGAIN:
		OBJECT(object)->height = (uint16_t)(OBJECT(object)->height - 0x100u);
		if (--t->stay == 0u)
		{
			t->stay = t->step == LS_DOWN ? 0x80u : 0x20u;
			t->step++;
		}
		break;
	case LS_BALCONY:
		if (--t->stay == 0u)
		{
			t->stay = 0x60u;
			t->step = LS_DOWN_AGAIN;
		}
		break;
	case LS_FLOOR:
		if (--t->stay == 0u)
		{
			OBJECT(object)->flags |= 2u;
			t->stay = 0x60u;
			t->step = LS_OPEN;
		}
		break;
	case LS_OPEN:
		kt_hit(object);         /* (a blow does it nothing) */
		OBJECT(object)->flags |= 2u;
		if (--t->stay == 0u)
		{
			OBJECT(object)->flags &= (uint8_t)~0x0Eu;
			t->stay = 0xFFu;
			t->step = LS_RISING;
			kt_log(object, "lift rises away");
		}
		break;
	default:
		OBJECT(object)->height = (uint16_t)(OBJECT(object)->height + 0x100u);
		if (--t->stay == 0u)
		{
			kt_gone(object, t);
			return;
		}
		break;
	}
	kt_passed(object, t, 0x40);
}

/* the lift's gate: it opens when the lift is at its level (its upper one at the balcony, its lower at the floor), and
   swings wide after its wait (20 and 60 frames) */
static void channel6_gate(uint32_t object, goon *t)
{
	const uint32_t lift = t->its_hat;
	const unsigned which = t->bob & 1u;

	if (t->step == 0u)
	{
		if (lift != 0u && (OBJECT(lift)->flags & 1u) != 0u && goon_of(lift)->hat == KT_HAT && goon_of(lift)->type == C6_TYPE
			&& goon_of(lift)->variant == C6_LIFT && goon_of(lift)->step == (which ? LS_FLOOR : LS_BALCONY))
		{
			kt_look(object, CL_GATE_OPENING);
			t->stay = which ? 0x60u : 0x20u;
			t->step = 1u;
		}
	}
	else if (t->step == 1u && --t->stay == 0u)
	{
		kt_look(object, CL_GATE_OPEN);
		t->step = 2u;
	}
	kt_passed(object, t, 0x40);
}

static void channel6_kent(uint32_t object, goon *t)
{
	/* (his look by the blows he has left, 02F4D3: looking up after the first, startled after the next four, his papers
	   knocked over at the last) */
	static const uint8_t k_looks[6] = { CL_KENT_UPSET, CL_KENT_STARTLED, CL_KENT_STARTLED, CL_KENT_STARTLED, CL_KENT_STARTLED,
		CL_KENT_LOOKS_UP };

	switch (t->step)
	{
	case 0:
		OBJECT(object)->flags |= 2u;
		t->life = 6u;
		t->step = 1u;
		break;
	case 1:
		if (!kt_hit(object))
		{
			if (OBJECT(object)->frame_time == 0u)
				kt_look(object, CL_KENT);
			break;
		}
		t->life--;
		kt_look(object, k_looks[t->life < 6u ? t->life : 5u]);
		if (t->life == 0u)
		{
			kt_log(object, "Kent Brockman's papers are knocked over");
			t->step = 4u;
			break;
		}
		kt_log(object, "Kent Brockman is hit");
		t->stay = 0x20u;
		t->step = 2u;
		break;
	case 2:
		if (--t->stay == 0u)
		{
			kt_look(object, CL_KENT);
			t->stay = 0x40u;
			t->step = 3u;
		}
		break;
	case 3:
		if (OBJECT(object)->frame_time == 0u)
			kt_look(object, CL_KENT);
		if (--t->stay == 0u)
		{
			OBJECT(object)->flags |= 2u;
			t->step = 1u;
		}
		break;
	default:
		break;
	}
	kt_passed(object, t, 0x20);
}

/* The depth a player's blow reaches an object by (engine/sprites.c, check_attacks): its own, but Kent Brockman's
   that game's box's, 64 deep (02FC87): he sits behind his desk, further back than a player can walk, and there a
   blow from in front of the desk reaches him. His depth stays 4 for the rest (drawn in front of the big screen's
   pictures behind him, and the players' bodies not stopped by him). */
int mod_blow_depth(uint32_t object)
{
	if (object >= OBJECT_ADDRESS(0) && (OBJECT(object)->kind & 0x7Fu) == GOON_KIND && goon_of(object)->hat == KT_HAT
		&& goon_of(object)->type == C6_TYPE && goon_of(object)->variant == C6_KENT)
		return 64;
	return OBJECT(object)->depth;
}

/* For a CPU player (system/mod_cpu.c), what an object that can be hit is to it: 0 nothing to go for (a player, a
   thing to pick up, an animal or a thing carried or thrown), 2 a stage's thing (a tree, a door, Kent Brockman: after
   the enemies), 1 an enemy */
int mod_cpu_target(uint32_t object)
{
	if (object < OBJECT_ADDRESS(4) || (OBJECT(object)->kind & 0x7Fu) == 0x7Du)
		return 0;
	if ((OBJECT(object)->kind & 0x7Fu) == GOON_KIND)
	{
		const goon *g = goon_of(object);

		if (g->hat == KT_HAT)
			return 2;
		if (g->hat == JAPANESE_ITEM_HAT || animal(g->type) || obstacle(g->type))
			return 0;
	}
	return 1;
}

/* For a CPU player (system/mod_cpu.c): whether an enemy of the other game's is a stage's boss (or a part of one: the
   Krusty balloon, the gangsters, the wrestler, the football player, the bear, Dreamland's boss, Channel 6's, Smithers
   and Mr. Burns' robot), where its special attack is kept for */
bool mod_goon_boss(uint32_t object)
{
	unsigned type;

	if (object < OBJECT_ADDRESS(4) || (OBJECT(object)->kind & 0x7Fu) != GOON_KIND || goon_of(object)->hat == KT_HAT)
		return false;
	type = goon_of(object)->type;
	return type == 50u || type == 52u || type == 59u || type == 60u || type == 68u || type == 75u || type == DB_TYPE
		|| type == C6B_TYPE || type == SM_TYPE || type == BR_TYPE;
}

static void channel6_thing_run(uint32_t object, goon *t)
{
	switch (t->variant)
	{
	case C6_DOOR:
		channel6_door(object, t);
		break;
	case C6_LIFT:
		channel6_lift(object, t);
		break;
	case C6_GATE:
		channel6_gate(object, t);
		break;
	case C6_KENT:
		channel6_kent(object, t);
		break;
	default:                /* (the big screen's pictures and the monitors': their look goes round) */
		if (OBJECT(object)->frame_time == 0u)
			kt_look(object, t->sweep_way);
		kt_passed(object, t, 0x20);
		break;
	}
}

/* ---- Moe's Tavern's boss, the football player ----

   As there (its bosses/football_player.c, with its tables), his places that game's turned as the list's are. Once the
   screen comes to the street's end (1824) he is put in at his place, 2160 across, standing behind the booths'
   scenery (48 further back, behind the stage's front layer); when the first of that scenery has come down he steps
   forward, and 20 frames later his tune (that game's CC) and his entrance (43 frames). Then he stands, runs at the
   nearest player (a point 24 in front of it, his speed by his life lost and the rank, now and then wandering
   aside), rests every while, and in reach (60 across, 12 deep) tackles after a pause by the players (at once once
   hurt 12 since), a blow that knocks down; every while he throws a football (it flies 21 frames in front of him) and
   he charges, sending a line of pieces along the floor (every fifth frame the next, eight, three of them striking).
   A player down, he taunts. Hit, he flinches, or once he has lost more than 8 since, he is knocked back and gets up;
   once his life is down to 96 he poses hurt a while. The blow that leaves his life at or under the players' mark (48,
   32, 16, 0 for 1 to 4; his life 160, 16 more a player past four) knocks him away beaten: his defeat's tune, he lies
   120 frames, blinks out 120, and the stage is over: the riser scenery rises, then its closing scene. */
#define FB_TYPE         68u
#define FB_X            2160    /* (his place across the stage there; his y D0 on the screen, behind it 30 further) */
enum { FA_STANCE, FA_RUN, FA_IDLE, FA_ENTRANCE, FA_TACKLE, FA_REST, FA_THROW_UP, FA_THROW, FA_BALL, FA_CHARGE_UP, FA_CHARGE,
	FA_PIECE_0, FA_HURT, FA_FLINCH, FA_KNOCKED, FA_BEATEN, FA_TAUNT, FA_PIECE_1, FA_PIECE_N };
enum { FS_WAIT_CUE, FS_APPEAR, FS_READY, FS_STAND, FS_RUN, FS_WANDER, FS_REST, FS_START_TACKLE, FS_TACKLE, FS_THROW_UP,
	FS_THROW, FS_CHARGE_UP, FS_CHARGE, FS_HURT_POSE, FS_HURT_WAIT, FS_FLINCH, FS_KNOCKED, FS_BEATEN, FS_DEFEATED, FS_TAUNT };
enum { FB_BALL, FB_PIECE };     /* (his things: kt_make_of's 'which') */
static const uint8_t k_fb_delays[4] = { 0x1C, 0x14, 0x10, 0x0E };        /* (03DDA6: his tackle's pause by the players) */
static const int8_t k_fb_speeds[16] = { -42, -36, -30, -24, -18, -12, -6, 0, 6, 12, 18, 24, 30, 36, 42, 48 };
static const uint8_t k_fb_beaten[4] = { 0x30, 0x20, 0x10, 0x00 };         /* (03DDB9, by the players) */
static const uint8_t k_fb_pieces[4] = { 0x16, 0x19, 0x1C, 0x20 };         /* (03DDBD: his gauge's piece by the players) */
/* (his charge's line, 03DDD6: each piece's animation and how far past the last) */
static const struct { uint8_t animation, dx; } k_fb_line[8] = {
	{ FA_PIECE_0, 0x00 }, { FA_PIECE_1, 0x18 }, { FA_PIECE_N, 0x10 }, { FA_PIECE_N, 0x18 }, { FA_PIECE_N, 0x18 },
	{ FA_PIECE_N, 0x18 }, { FA_PIECE_N, 0x18 }, { FA_PIECE_N, 0x18 } };

static struct
{
	uint32_t object;
	bool put, beaten;
	uint8_t flinch_life, attack_life, rest_wait, charge_wait, throw_wait, hurt_pose, wrong_way, speed;
	uint8_t full;                   /* (his life at the start) */
	unsigned shade;                 /* (his colours' level: 5 as he is, lower as his life goes, 0 beaten) */
	int direction;                  /* (his heading, 256 a turn) */
	int turn;                       /* (his wander's turn a frame) */
	unsigned line;                  /* (his line's count: which piece comes next; his charge sets it back each frame) */
	unsigned pieces;                /* (its pieces about: no more than 6, that game's list 2's room) */
	unsigned piece_wait;
	int line_x, line_depth, line_height;
	bool line_left;
} g_fb;

static void fb_log(uint32_t object, const char *what)
{
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "goon %u frame %llu: the football player %s (life %u)\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame, what, goon_of(object)->life);
}

static void fb_state(uint32_t object, goon *g, unsigned state, unsigned wait, int animation)
{
	stand_still(object);
	if (animation >= 0)
		replay(object, g, (unsigned)animation);
	g->step = (uint8_t)state;
	g->timer = (uint8_t)wait;
	g->lying = (uint16_t)(animation >= 0 ? time_of((unsigned)animation) : 0u);     /* (its animation's frames left) */
}

/* the animation's frames are over (lying counted down a frame at a time) */
static bool fb_over(goon *g)
{
	return g->lying == 0u || --g->lying == 0u;
}

/* in reach: a tackle after the players' pause, or at once when hurt 12 or more since the last */
static void fb_tackle_check(uint32_t object, goon *g)
{
	const unsigned player = nearest_player(object);

	if (player >= NOBODY)
		return;
	if (abs(across(object, SEAT_OBJECT(player))) >= 0x3C || abs(in_depth(object, SEAT_OBJECT(player))) >= 0x0C)
		return;
	/* (after its pause by the players, or at once with 12 of its life lost since; the Japanese set's own pauses, at
	   once after 8) */
	if ((uint8_t)(g_fb.attack_life - g->life) < (JAPANESE(BOSSES) ? 8u : 0x0Cu))
		fb_state(object, g, FS_START_TACKLE, JAPANESE(BOSSES) ? mod_japanese_byte("football_player_attack_delays_by_players",
			players() - 1u, k_fb_delays[players() - 1u]) : k_fb_delays[players() - 1u], -1);
	else
	{
		g_fb.attack_life = g->life;
		fb_state(object, g, FS_START_TACKLE, 1u, -1);
	}
}

static void fb_stance(uint32_t object, goon *g, unsigned wait)
{
	OBJECT(object)->flags |= 0x02u;
	OBJECT(object)->flags &= (uint8_t)~0x0Cu;
	fb_state(object, g, FS_STAND, wait, FA_STANCE);
	fb_tackle_check(object, g);
}

static void fb_run(uint32_t object, goon *g)
{
	fb_state(object, g, FS_RUN, 0u, FA_RUN);
	g->target = (uint8_t)nearest_player(object);
	g_fb.speed = 0x10u;
}

static void fb_rest(uint32_t object, goon *g)
{
	fb_state(object, g, FS_REST, 0u, FA_REST);
}

static void fb_charge(uint32_t object, goon *g)
{
	g_fb.charge_wait = (uint8_t)(0x86u - 2u * (players() >> 1));
	fb_state(object, g, FS_CHARGE_UP, 0x12u, FA_CHARGE_UP);
	if (players() > 2u)
		OBJECT(object)->flags &= (uint8_t)~0x02u;
}

/* his heading toward a place (dx, dy from him) and his speed: as speeds across and in depth, in 256ths */
static void fb_head(uint32_t object, int dx, int dy, unsigned speed)
{
	const int ax = abs(dx), ay = abs(dy), length = ax > ay ? ax + ay / 2 : ay + ax / 2;
	const int each = 8 * (int)speed;

	if (length > 2)
	{
		OBJECT(object)->x_speed = (int16_t)(dx * each / length);
		OBJECT(object)->y_speed = (int16_t)(dy * each / length);
	}
	else
		stand_still(object);
}

/* (his bounds: the screen's, less 48 at the sides) */
static void fb_keep_in(uint32_t object)
{
	const int next = (int16_t)OBJECT(object)->screen_x + (OBJECT(object)->x_speed >> 8);

	if ((next <= MOD_SCREEN_LEFT + 0x30 && OBJECT(object)->x_speed < 0) || (next >= MOD_SCREEN_RIGHT - 0x30 && OBJECT(object)->x_speed > 0))
		OBJECT(object)->x_speed = 0;
}

static void fb_put_thing(uint32_t object, unsigned which, int dx, int deep, unsigned height, unsigned animation)
{
	const bool left = (OBJECT(object)->flags & 0x40u) != 0u;
	const uint32_t thing = kt_make_of(FB_TYPE, which, 0u, (int16_t)OBJECT(object)->screen_x + (left ? -dx : dx),
		(int16_t)OBJECT(object)->screen_y + deep, height, animation - 1u);

	if (thing == 0u)
		return;
	goon_of(thing)->timer = 0u;
	if (left)
		OBJECT(thing)->flags |= 0x40u;
	if (which == FB_BALL)
	{
		goon_of(thing)->stay = 0x15u;
		kt_strikes(thing, true, 2u);
	}
	else
	{
		goon_of(thing)->stay = 0x13u;
		if (g_fb.line == 0u || g_fb.line == 3u || g_fb.line == 6u)      /* (the three that strike) */
			kt_strikes(thing, true, 3u);
		g_fb.pieces++;
	}
}

/* his things: the football flying its 21 frames, a piece of his line its 19 (on its fifth, the line's count on one and,
   while it is under 7 and there is room, its next piece put in past it: as there, football_line_piece) */
static void fb_thing_run(uint32_t object, goon *t)
{
	if (t->variant == FB_PIECE && t->paces++ == 4u && ++g_fb.line < 7u && g_fb.pieces < 6u)
	{
		const bool left = (OBJECT(object)->flags & 0x40u) != 0u;
		const unsigned next = g_fb.line;
		const uint32_t piece = kt_make_of(FB_TYPE, FB_PIECE, 0u, (int16_t)OBJECT(object)->screen_x
			+ (left ? -(int)k_fb_line[next].dx : (int)k_fb_line[next].dx), (int16_t)OBJECT(object)->screen_y - 2,
			OBJECT(object)->height_whole + 2u, k_fb_line[next].animation - 1u);

		if (piece != 0u)
		{
			goon_of(piece)->timer = 0u;
			goon_of(piece)->stay = 0x13u;
			if (left)
				OBJECT(piece)->flags |= 0x40u;
			if (next == 3u || next == 6u)
				kt_strikes(piece, true, 3u);
			g_fb.pieces++;
		}
	}
	if (t->stay == 0u || --t->stay == 0u)
	{
		if (t->variant == FB_PIECE && g_fb.pieces)
			g_fb.pieces--;
		kt_gone(object, t);
	}
}

static void fb_enter(uint32_t object, goon *g)
{
	const unsigned life = 0xA0u + 0x10u * (players_all() - players());

	memset(&g_fb, 0, sizeof(g_fb));
	g_fb.object = object;
	g_fb.put = true;
	OBJECT(object)->flags = 0x81u;          /* (shown, out of the blows' reach) */
	OBJECT(object)->health_bars = 0x40u;
	OBJECT(object)->health = 0x10u;
	OBJECT(object)->depth = 12u;
	g->life = (uint8_t)(life < 0xFFu ? life : 0xFFu);
	g_fb.flinch_life = g_fb.attack_life = g_fb.full = g->life;
	g_fb.shade = 5u;
	mod_boss_reset();
	g_fb.hurt_pose = 1u;
	g_fb.rest_wait = 0xFFu;
	g->front = 2u;                          /* (behind the booths' scenery) */
	g->target = NOBODY;
	fb_state(object, g, FS_WAIT_CUE, 0u, FA_IDLE);
	OBJECT(object)->routine = FOOTBALL;
	fb_log(object, "waits behind the booths");
}

/* the knock that sends him back or away beaten: up 6, 4 across away from his hitter (or from the side he is near) */
static void fb_knock(uint32_t object, int from_x)
{
	const int x = (int16_t)OBJECT(object)->screen_x;
	int speed = from_x > x ? -0x400 : 0x400;

	if (x > MOD_SCREEN_RIGHT - 0x40)
		speed = -0x400;
	else if (x < MOD_SCREEN_LEFT + 0x40)
		speed = 0x400;
	OBJECT(object)->x_speed = (int16_t)speed;
	OBJECT(object)->y_speed = 0;
	OBJECT(object)->height_speed = 0x600;
}

static void fb_hit(uint32_t object, goon *g)
{
	const uint32_t attacker = 0x60000u | OBJECT(object)->attacker;
	const bool by_player = is_seat_object(attacker);
	const unsigned move = (OBJECT(object)->hit & 0x7Fu) % 12u;
	const unsigned blow = g->thrown_blow ? g->thrown_blow : by_player ? player_blow(seat_of(attacker), move) : 0u;
	const unsigned takes = blow_takes(by_player, blow ? blow >> 8 : 4u);
	const int from_x = by_player ? (int16_t)OBJECT(attacker)->screen_x : (int16_t)OBJECT(object)->screen_x;

	g->thrown_blow = 0u;
	OBJECT(object)->routine = FOOTBALL;
	OBJECT(object)->health_bars = 0x40u;
	OBJECT(object)->health = 0x10u;
	OBJECT(object)->flags &= (uint8_t)~0x0Eu;
	g->hitter = by_player ? (uint8_t)(seat_of(attacker) + 1u) : 0u;
	g->life = (uint8_t)(g->life > takes ? g->life - takes : 0u);
	effect(0x6600u, 0xA8u);
	mod_boss_effect(MOD_FOOTBALL_HIT);      /* (his flash) */
	if (g->life <= (JAPANESE(BOSSES) ? mod_japanese_byte("football_player_beaten_vitality", players() - 1u,
			k_fb_beaten[players() - 1u]) : k_fb_beaten[players() - 1u]))
	{
		g->life = 0u;
		mod_music(0u);
		mod_music(0x9800u);             /* (his defeat's tune) */
		if (g->hitter && g->hitter <= 4u)
			queue_job((uint16_t)(0x400u | TABLE8(attack_hit_jobs, 3u - ((g->hitter - 1u) & 3u))));
		else if (g->hitter)
			add_point_to_score(SEAT_RECORD(g->hitter - 1u) + 6u);
		if (g->hitter)    /* (and the Japanese set's own for it: JAPANESE SCORES) */
			japanese_points(g->hitter - 1u, 7u);
		fb_state(object, g, FS_BEATEN, 0x78u, FA_BEATEN);
		fb_knock(object, from_x);
		fb_log(object, "is beaten");
		return;
	}
	fb_log(object, "is hit");
	if ((uint8_t)(g_fb.flinch_life - g->life) <= 8u)
	{
		fb_state(object, g, FS_FLINCH, 0u, FA_FLINCH);
		return;
	}
	g_fb.flinch_life = g->life;
	fb_state(object, g, FS_KNOCKED, 0u, FA_KNOCKED);
	fb_knock(object, from_x);
}

/* his colours by his life, as there (boss_shade_by_vitality, row 2): as the Krusty balloon's (kb_shade), from his
   gauge's five pieces of his table's life a piece by the players */
static void fb_shade(goon *g)
{
	const unsigned piece = k_fb_pieces[players() - 1u];
	const uint8_t over = (uint8_t)(g->life - (uint8_t)(g_fb.full - 5u * piece));
	unsigned level = 1u, threshold = piece;

	if (g->life == 0u)
		g_fb.shade = 0u;
	else if (over < 0x80u)
	{
		while (threshold < over && level < 5u)
		{
			threshold += piece;
			level++;
		}
		if (level < g_fb.shade)
			g_fb.shade = level;
	}
	mod_boss_shade(g_fb.shade);
}

static void football_player(uint32_t object, goon *g)
{
	const uint8_t state = g->step;

	fb_shade(g);

	if (state == FS_RUN || state == FS_WANDER || state == FS_STAND)        /* (his counts) */
	{
		if (g_fb.rest_wait)
			g_fb.rest_wait--;
	}
	switch (state)
	{
	case FS_WAIT_CUE:       /* (until the booths' scenery has come down: then forward, out of the scenery) */
		if (!g_moes.booths_down)
			break;
		OBJECT(object)->y -= 0x30u << 8;
		g->front = 0u;
		fb_state(object, g, FS_APPEAR, 0x14u, FA_IDLE);
		break;
	case FS_APPEAR:
		if (--g->timer != 0u)
			break;
		mod_music(0xCC00u);             /* (the stage's tune's next part: boss_arrived) */
		g_fb.charge_wait = (uint8_t)(0x86u - 2u * rank());
		fb_state(object, g, FS_READY, 0u, FA_ENTRANCE);
		fb_log(object, "comes out");
		break;
	case FS_READY:          /* (his entrance or his getting up, then his stance) */
		if (fb_over(g))
			fb_stance(object, g, 0x14u);
		break;
	case FS_STAND:
	case FS_TAUNT:
		if (g->timer != 0u && --g->timer != 0u)
			break;
		if (g_fb.rest_wait == 0u)
		{
			g_fb.rest_wait = 0xFFu;
			fb_rest(object, g);
		}
		else if (--g_fb.charge_wait == 0u)
			fb_charge(object, g);
		else
			fb_run(object, g);
		break;
	case FS_RUN:
	case FS_WANDER:
		{
			uint32_t target;
			int dx, dy;

			if (state == FS_RUN && --g_fb.charge_wait == 0u)
			{
				fb_charge(object, g);
				break;
			}
			if (g_fb.rest_wait == 0u)
			{
				g_fb.rest_wait = 0xFFu;
				fb_rest(object, g);
				break;
			}
			if (g->target >= NOBODY || !in_play(g->target))
				g->target = (uint8_t)nearest_player(object);
			if (g->target >= NOBODY)
			{
				stand_still(object);
				break;
			}
			target = SEAT_OBJECT(g->target);
			dx = across(object, target);
			dy = in_depth(object, target);
			dx += dx > 0 ? -0x18 : 0x18;            /* (a point 24 in front of it) */
			if (state == FS_WANDER)                 /* (aside a while, its heading turning) */
			{
				if (roll(object) < 0x10u)
					g_fb.turn = -g_fb.turn;
				g_fb.direction = (g_fb.direction + g_fb.turn) & 0xFF;
				dx = g_fb.direction < 0x80 ? 0x40 : -0x40;
				dy = (g_fb.direction & 0x40) ? 0x10 : -0x10;
				if (--g->timer == 0u)
				{
					g->step = FS_RUN;
					g->target = (uint8_t)nearest_player(object);
				}
			}
			else if ((roll(object) & 0x7Fu) == 0u)
			{
				g->step = FS_WANDER;
				g->timer = 0x78u;
				g_fb.turn = 5;
				g_fb.direction = roll(object);
			}
			/* (his speed now and then again: from 16, more as his life goes, by the rank) */
			if (((OBJECT(object)->x + OBJECT(object)->y) & 0x3C00u) == 0u)
			{
				const int range = (((0xFF - g->life) >> 1) + k_fb_speeds[(rank() >> 1) & 15]) & 0xFF;

				g_fb.speed = (uint8_t)((range * (int)roll(object) >> 8) + 0x10);
			}
			fb_head(object, dx, dy, g_fb.speed);
			face(object, OBJECT(object)->x_speed);
			fb_keep_in(object);
			move_object_blocked(object);
			if (g->life < 0x60u && g_fb.hurt_pose)          /* (once, his life low: a pose hurt) */
			{
				g_fb.hurt_pose = 0u;
				fb_state(object, g, FS_HURT_POSE, 0u, FA_HURT);
				break;
			}
			if (--g_fb.throw_wait == 0u)            /* (every while, a football thrown) */
			{
				g_fb.throw_wait = (uint8_t)(0xC6u - 6u * players());
				face(object, across(object, target));
				fb_state(object, g, FS_THROW_UP, 0x18u, FA_THROW_UP);
				break;
			}
			for (unsigned player = 0; player < SEATS; player++)     /* (a player down: a taunt) */
				if (in_play(player) && OBJECT(SEAT_OBJECT(player))->routine == 4u)
				{
					fb_state(object, g, FS_TAUNT, players() > 1u ? ((roll(object) & 3u) == 0u ? 0x64u : 0x50u) : 0xFEu, FA_TAUNT);
					break;
				}
			if (g->step == FS_RUN || g->step == FS_WANDER)
				fb_tackle_check(object, g);
		}
		break;
	case FS_REST:
		if (fb_over(g))
			fb_run(object, g);
		break;
	case FS_START_TACKLE:
		if (g->timer != 0u && --g->timer != 0u)
			break;
		face(object, across(object, SEAT_OBJECT(nearest_player(object) & 7u)));
		strike(object, g, FA_TACKLE);
		OBJECT(object)->damage = 0x303u;
		OBJECT(object)->attack |= 4u;   /* (it knocks down) */
		g->step = FS_TACKLE;
		g->timer = 0x28u;
		break;
	case FS_TACKLE:
		if (--g->timer == 0u)
			fb_stance(object, g, 0x14u);
		break;
	case FS_THROW_UP:
		if (players() >= 3u)
			OBJECT(object)->flags &= (uint8_t)~0x02u;
		if (--g->timer != 0u)
			break;
		strike(object, g, FA_THROW);
		OBJECT(object)->damage = 0x103u;
		g->step = FS_THROW;
		g->lying = (uint16_t)time_of(FA_THROW);
		fb_put_thing(object, FB_BALL, 0x30, 0, 0x10u, FA_BALL);
		effect(0x6D00u, 0u);
		fb_log(object, "throws a football");
		break;
	case FS_THROW:
		if (fb_over(g))
			fb_stance(object, g, 0x14u);
		break;
	case FS_CHARGE_UP:
		if (players() >= 3u)
			OBJECT(object)->flags &= (uint8_t)~0x02u;
		if ((g->timer != 0u && --g->timer != 0u) && !fb_over(g))
			break;
		OBJECT(object)->flags |= 0x02u;
		fb_state(object, g, FS_CHARGE, 0u, FA_CHARGE);
		g->kept = 0u;
		break;
	case FS_CHARGE:         /* (on its marked frame, his flame's first piece, each putting in the next: it goes out
		                   from him, as there it is seen to) */
		if (g->kept == 0u && g->lying <= (uint16_t)(time_of(FA_CHARGE) - 11u))
		{
			g->kept = 1u;
			g_fb.line = 0u;
			if (g_fb.pieces < 6u)
				fb_put_thing(object, FB_PIECE, 0x30, 0, 0x35u, FA_PIECE_0);
			effect(0x6200u, 0u);
			fb_log(object, "charges");
		}
		if (fb_over(g))
			fb_stance(object, g, 0x14u);
		break;
	case FS_HURT_POSE:
		if (fb_over(g))
			fb_state(object, g, FS_HURT_WAIT, 0x78u, FA_IDLE);
		break;
	case FS_HURT_WAIT:
		if (--g->timer == 0u)
		{
			g_fb.charge_wait = (uint8_t)(0x86u - 2u * rank());
			fb_state(object, g, FS_READY, 0u, FA_ENTRANCE);
		}
		break;
	case FS_FLINCH:
		if (fb_over(g))
			fb_stance(object, g, 6u);
		break;
	case FS_KNOCKED:
		fb_keep_in(object);
		if (fall(object, 0x40))
		{
			stand_still(object);
			fb_state(object, g, FS_READY, 0u, FA_ENTRANCE);
		}
		break;
	case FS_BEATEN:         /* (down; 120 frames; then he blinks out, and the stage is over) */
		fb_keep_in(object);
		if (!fall(object, 0x40))
			break;
		stand_still(object);
		if (--g->timer == 0u)
		{
			effect(0x3F3Au, 0u);
			g->step = FS_DEFEATED;
			g->timer = 0x78u;
		}
		break;
	case FS_DEFEATED:
		OBJECT(object)->flags ^= 0x80u;
		if (--g->timer != 0u)
			break;
		g_fb.beaten = true;
		g_moes.boss_beaten = true;
		mod_boss_reset();
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "frame %llu: the football player is gone\n", (unsigned long long)tmnt_board.frame);
		mod_simpsons_stage_won();
		remove_object(object);
		break;
	}
}

/* Moe's Tavern's boss put in once the screen has come to 1824, at his place, waiting behind the booths */
static void moes_boss_frame(void)
{
	if (!mod_moes() || g_fb.put || getenv("TMNT_NO_BOSS") || mod_simpsons_camera_x() < 1824)
		return;
	g_fb.put = springfield_put(FB_TYPE, FB_X - mod_simpsons_camera_x() + 96, 0xD0 + 0x30 - 0x88 + mod_simpsons_camera_y(), 0u, 0u,
		0u, 0u) != 0u;
}

/* Springfield Butte's closing scene, as there (story scripts 24 to 2B, after its boss: the actor on 24, the family each
   on 25), 772 frames from once the players stand still: the screen drifts down to the river (y 3/8 a frame, 96
   frames) as the family walks to the middle and cheers; Maggie floats in down the river on her swim ring from the
   left (1.5 a frame, a sound every 16 frames); one of them calls "MAGGIE!" (their voice, its balloon); the screen
   goes on to the right (1.5 a frame) to the waterfall, as far as its record lets it (94F); the family jumps into the
   river (a splash each), swims after her (2.25 a frame) and tumbles over the waterfall. Meanwhile Krusty's toy
   helicopter swoops down to her (its sound 7A00, the scene's tune 95) and carries her off, her ring left empty, a
   bluebird on it, sinking. Then its end scene. The family is the players' characters (by their seat for a turtle,
   as the cliff scenes have it: kf_who), drawn by their own animations (mod/tools/mapping.py, BUTTE_CLOSING); the
   players themselves are out of sight meanwhile. Its places are that game's (on the screen: x as the list's, y up it, 88
   the turtle game's depth 0), put in where the screen is then and staying where they are on the stage as it moves. */
#define BC_TYPE         76u
enum { BC_WALK, BC_STAND, BC_CHEER, BC_SPEAK, BC_JUMP, BC_SWIM, BC_TUMBLE, BC_LOOKS_EACH };
enum { BC_RING = 4 * BC_LOOKS_EACH, BC_RING_EMPTY, BC_HELICOPTER, BC_HELICOPTER_MAGGIE, BC_BIRD, BC_SPLASH, BC_LINE };
enum { BC_FRAMES = 772 };
typedef struct
{
	uint32_t object;
	int32_t z, xs, ys, zs, ax, az;          /* (256ths: its height, speeds and accelerations) */
	unsigned who;                           /* (0 Marge, 1 Homer, 2 Bart, 3 Lisa) */
	int dropped;                            /* (its height under the floor, drawn as a drop down the screen) */
	bool on;
} bc_actor;
static struct
{
	bool on;
	unsigned t;
	bc_actor family[SEATS], maggie, helicopter, bird, line;
	bc_actor mark;                          /* (the mark they walk to, unseen: script 29's, where it is on the stage) */
	bool camera_down, camera_on, tumbling[SEATS];
} g_bc;

static void bc_log(const char *what)
{
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "frame %llu: Springfield Butte's closing scene: %s\n", (unsigned long long)tmnt_board.frame, what);
}

/* (one put in, at that game's place on the screen now: x, y up the screen, height) */
static void bc_put(bc_actor *a, unsigned look, int x, int y, int z)
{
	memset(a, 0, sizeof(*a));
	a->object = kt_make_of(BC_TYPE, KT_SCENE, 0u, x + 0x20, y - 0x88, z > 0 ? (unsigned)z : 0u, look);
	a->z = z << 8;
	a->on = a->object != 0u;
	if (a->on)
		goon_of(a->object)->timer = 0u;
}

static void bc_look(bc_actor *a, unsigned look)
{
	if (a->on)
		kt_look(a->object, look);
}

static void bc_end(bc_actor *a)
{
	if (a->on && a->object != 0u && (OBJECT(a->object)->kind & 0x7Fu) == GOON_KIND && goon_of(a->object)->hat == KT_HAT)
		kt_gone(a->object, goon_of(a->object));
	a->on = false;
}

/* a frame of one: its speeds by its accelerations, its move (below its floor, down the screen) */
static void bc_move(bc_actor *a)
{
	int drop;

	if (!a->on)
		return;
	a->xs += a->ax;
	a->zs += a->az;
	a->z += a->zs;
	OBJECT(a->object)->x += (uint32_t)a->xs;
	OBJECT(a->object)->y += (uint32_t)a->ys;
	drop = a->z < 0 ? a->z : 0;
	OBJECT(a->object)->y += (uint32_t)(drop - a->dropped);
	a->dropped = drop;
	OBJECT(a->object)->height = (uint16_t)(a->z > 0 ? a->z : 0);
	if ((int16_t)OBJECT(a->object)->screen_x < MOD_SCREEN_LEFT - 96 || (int16_t)OBJECT(a->object)->screen_x > MOD_SCREEN_RIGHT + 128
		|| (a->z >> 8) < -0x140)
		bc_end(a);
}

static void bc_face(bc_actor *a, int toward)
{
	if (a->on && toward != 0)
		OBJECT(a->object)->flags = (uint8_t)((OBJECT(a->object)->flags & ~0x40u) | (toward < 0 ? 0x40u : 0u));
}

static void bc_family_look(unsigned seat, unsigned look)
{
	bc_look(&g_bc.family[seat], BC_LOOKS_EACH * g_bc.family[seat].who + look);
}

static void butte_end_start(void);

/* its start: the stage engine's, once the players stand still (src/system/mod_simpsons_stage.c) */
static void butte_closing_start(void)
{
	memset(&g_bc, 0, sizeof(g_bc));
	g_bc.on = true;
	bc_put(&g_bc.mark, BC_STAND, 0xE0, 0xB8, 0);
	if (g_bc.mark.on)
		OBJECT(g_bc.mark.object)->flags &= (uint8_t)~0x80u;
	for (unsigned seat = 0; seat < SEATS; seat++)
	{
		const uint32_t object = SEAT_OBJECT(seat);
		bc_actor *a = &g_bc.family[seat];

		if (!in_play(seat))
			continue;
		bc_put(a, BC_WALK, (int16_t)OBJECT(object)->screen_x - 0x20, (int16_t)OBJECT(object)->screen_y + 0x88,
			OBJECT(object)->height_whole);
		a->who = kf_who(seat);
		bc_family_look(seat, BC_WALK);
		if (g_bc.mark.on)
			bc_face(a, (int16_t)OBJECT(g_bc.mark.object)->screen_x - (int16_t)OBJECT(object)->screen_x);
	}
	mod_simpsons_camera_drive(true, 0, 0x60);       /* (down to the river, 3/8 a frame: the camera's y grows down the
	                                                   screen, as far as its map goes) */
	g_bc.camera_down = true;
	bc_log("starts");
}

static void butte_closing(void)
{
	const unsigned t = g_bc.t;

	if (!g_bc.on)
		return;
	for (unsigned seat = 0; seat < SEATS; seat++)  /* (the players are not in it: out of sight) */
		if (in_play(seat))
		{
			OBJECT(SEAT_OBJECT(seat))->screen_y = (uint16_t)-0x100;
			OBJECT(SEAT_OBJECT(seat))->y = (uint32_t)(-0x100 << 8);
		}
	if (g_bc.camera_down && mod_simpsons_camera_y() >= 32)
		mod_simpsons_camera_drive(true, 0, 0);
	if (t == 96u)           /* (the screen stops going down; Maggie floats in, the family cheers) */
	{
		mod_simpsons_camera_drive(true, 0, 0);  /* (held there: its own camera would take it back to its stops) */
		g_bc.camera_down = false;
		bc_put(&g_bc.maggie, BC_RING, 0x20, 0xA0, 0);
		g_bc.maggie.xs = 0x180;
		effect(0x7C00u, 0u);
		for (unsigned seat = 0; seat < SEATS; seat++)
		{
			g_bc.family[seat].xs = g_bc.family[seat].ys = 0;
			bc_family_look(seat, BC_CHEER);
		}
		bc_log("Maggie floats in");
	}
	if (t >= 96u && t < 320u && ((t - 96u) & 15u) == 0u && g_bc.maggie.on)     /* (her sound) */
		effect(0x4A00u, 0u);
	if (t == 192u)
		for (unsigned seat = 0; seat < SEATS; seat++)
			bc_family_look(seat, BC_STAND);
	if (t == 240u)          /* ("MAGGIE!": one of them, at random) */
	{
		unsigned count = 0, seat = 0;

		for (unsigned each = 0; each < SEATS; each++)
			count += g_bc.family[each].on;
		if (count)
		{
			unsigned pick = (unsigned)random_below((uint16_t)count, OBJECT_ADDRESS(0));

			for (seat = 0; seat < SEATS; seat++)
				if (g_bc.family[seat].on && pick-- == 0u)
					break;
			bc_family_look(seat, BC_SPEAK);
			effect(0x3F08u + g_bc.family[seat].who, 0u);
			bc_put(&g_bc.line, BC_LINE, (int16_t)OBJECT(g_bc.family[seat].object)->screen_x - 0x20,
				(int16_t)OBJECT(g_bc.family[seat].object)->screen_y + 0x88 - 2,
				OBJECT(g_bc.family[seat].object)->height_whole + 0x42);
			bc_log("one of the family calls Maggie");
		}
	}
	if (t == 300u)
		bc_end(&g_bc.line);
	if (t == 260u)          /* (the screen goes on to the waterfall, as far as its record goes) */
	{
		mod_simpsons_camera_drive(true, 0x180, 0);
		g_bc.camera_on = true;
	}
	if (g_bc.camera_on && mod_simpsons_camera_x() >= 0x94F)
	{
		mod_simpsons_camera_drive(true, 0, 0);
		g_bc.camera_on = false;
	}
	if (t == 264u)
		for (unsigned seat = 0; seat < SEATS; seat++)
		{
			bc_family_look(seat, BC_STAND);
			if (g_bc.family[seat].on && g_bc.maggie.on)
				bc_face(&g_bc.family[seat], (int16_t)OBJECT(g_bc.maggie.object)->screen_x - (int16_t)OBJECT(g_bc.family[seat].object)->screen_x);
		}
	if (t == 288u)          /* (into the river) */
	{
		for (unsigned seat = 0; seat < SEATS; seat++)
		{
			bc_actor *a = &g_bc.family[seat];

			bc_family_look(seat, BC_JUMP);
			bc_face(a, 1);
			a->ys = -0x120;
			a->zs = 0x600;
			a->az = -0x60;
		}
		bc_log("the family jumps into the river");
	}
	if (t == 320u)          /* (the helicopter swoops down to Maggie) */
	{
		bc_put(&g_bc.helicopter, BC_HELICOPTER, 0x18F, 0xC0, 0x60);
		g_bc.helicopter.xs = 0x0E;
		g_bc.helicopter.ax = 2;
		effect(0x7A00u, 0u);
		mod_music(0x9500u);
		g_bc.maggie.ys = 0x40;
		bc_log("the helicopter swoops down");
	}
	if (t == 320u)          /* (in: a splash each, and they swim after her) */
	{
		effect(0x4E00u, 0u);
		for (unsigned seat = 0; seat < SEATS; seat++)
		{
			bc_actor *a = &g_bc.family[seat], splash;

			if (!a->on)
				continue;
			a->ys = a->zs = a->az = 0;
			OBJECT(a->object)->height = 0u;
			a->z = 0;
			bc_put(&splash, BC_SPLASH, (int16_t)OBJECT(a->object)->screen_x - 0x20,
				(int16_t)OBJECT(a->object)->screen_y + 0x88 - 2, 0);
			if (splash.on)
				goon_of(splash.object)->stay = 80u;
			bc_family_look(seat, BC_SWIM);
			a->xs = 0x240;          /* (as there they are seen to go: 3/4 a frame across the screen as it goes on) */
		}
	}
	if (t == 416u)          /* (the helicopter takes her) */
	{
		bc_look(&g_bc.helicopter, BC_HELICOPTER_MAGGIE);
		g_bc.helicopter.ax = 8;
		g_bc.helicopter.az = 3;
	}
	if (t == 432u)
	{
		g_bc.helicopter.ax = g_bc.helicopter.az = 0;
		bc_look(&g_bc.maggie, BC_RING_EMPTY);
		bc_log("the helicopter carries Maggie off");
	}
	if (t == 442u && g_bc.maggie.on)        /* (a bluebird on the empty ring) */
	{
		bc_put(&g_bc.bird, BC_BIRD, (int16_t)OBJECT(g_bc.maggie.object)->screen_x - 0x20,
			(int16_t)OBJECT(g_bc.maggie.object)->screen_y + 0x88 - 1, 0x10);
		g_bc.bird.xs = g_bc.maggie.xs;
		g_bc.bird.ys = g_bc.maggie.ys;
	}
	if (t == 490u)
	{
		g_bc.helicopter.xs = 0x40;
		g_bc.helicopter.zs = 0x20;
	}
	if (t == 496u)
		g_bc.maggie.az = g_bc.bird.az = -0x30;
	if (t == 570u)
		g_bc.helicopter.az = 0x10;
	for (unsigned seat = 0; seat < SEATS; seat++)  /* (past the waterfall's edge: over it) */
	{
		bc_actor *a = &g_bc.family[seat];

		if (t >= 448u && a->on && !g_bc.tumbling[seat] && mod_simpsons_camera_x() >= 0x930
			&& (int16_t)OBJECT(a->object)->screen_x - 0x20 + mod_simpsons_camera_x() - 0x40 >= 0xA17 - 0x22)  /* (its x A17
			   there; here 34 short of it, where the water meets the rock as there it is seen to) */
		{
			g_bc.tumbling[seat] = true;
			bc_family_look(seat, BC_TUMBLE);
			a->xs = 0x60;
			a->az = -1;
		}
	}
	/* (each frame: the walk to the mark, the screen's middle (at first, and again as the screen goes on, 3 a frame),
	   then everyone's moves) */
	if (t < 96u || (t >= 272u && t < 288u))
		for (unsigned seat = 0; seat < SEATS; seat++)
		{
			bc_actor *a = &g_bc.family[seat];

			if (!a->on || !g_bc.mark.on)
				continue;
			{
				const int dx = (int16_t)OBJECT(g_bc.mark.object)->screen_x - (int16_t)OBJECT(a->object)->screen_x;
				const int dy = (int16_t)OBJECT(g_bc.mark.object)->screen_y - (int16_t)OBJECT(a->object)->screen_y;
				const int ax = abs(dx), ay = abs(dy), length = ax > ay ? ax + ay / 2 : ay + ax / 2;

				const int speed = t < 96u ? 0x180 : 0x300;

				a->xs = length > 3 ? dx * speed / length : 0;
				a->ys = length > 3 ? dy * speed / length : 0;
				if (t < 96u && length <= 3)
					bc_family_look(seat, BC_STAND);
				else if (t >= 272u)
				{
					bc_family_look(seat, length > 16 ? BC_WALK : BC_STAND);
					if (length <= 16)
						a->xs = a->ys = 0;
				}
			}
		}
	for (unsigned seat = 0; seat < SEATS; seat++)
		bc_move(&g_bc.family[seat]);
	bc_move(&g_bc.maggie);
	bc_move(&g_bc.helicopter);
	bc_move(&g_bc.bird);
	if (++g_bc.t > BC_FRAMES)
	{
		for (unsigned seat = 0; seat < SEATS; seat++)
			bc_end(&g_bc.family[seat]);
		bc_end(&g_bc.maggie);
		bc_end(&g_bc.helicopter);
		bc_end(&g_bc.bird);
		bc_end(&g_bc.line);
		bc_end(&g_bc.mark);
		g_bc.on = false;
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "frame %llu: Springfield Butte's closing scene is over\n", (unsigned long long)tmnt_board.frame);
		butte_end_start();
	}
}

/* Springfield Butte's end scene after its closing scene, as there (its stage_5_end, bank 12): its waterfall from above
   (its map's area 1: the cliffs on layer A, the falling water and the lake on B; stage6.bin's 'CLF2'), the spray at
   its top, to its tune (9A00, with 7E00); each player's family member in turn (by the seat, or the extra character
   the player is), 32 frames apart, with their scream, drifting right and falling into the distance (its zoom two
   steps smaller each frame; then its far-off look), and splashing into the lake (4E00); 320 frames; then the family
   afloat on the lake's bank (area 3), 64 frames; then everything grows dark over 224, and the stage ends. From its
   frame 240 on, attack or jump skips it. Its figures are the cliff scene's (KF_TYPE). */
enum { BE_SPLASH = 10, BE_SPRAY = 11 };
static struct
{
	bool on;
	unsigned e;
	kf_figure f[4];
	kc_actor spray;
	uint32_t splash[4];
} g_be;

static void butte_end_clear(void)
{
	for (unsigned figure = 0; figure < 4u; figure++)
	{
		if (g_be.f[figure].a.on && g_be.f[figure].a.object != 0u && goon_of(g_be.f[figure].a.object)->hat == KT_HAT)
			kt_gone(g_be.f[figure].a.object, goon_of(g_be.f[figure].a.object));
		g_be.f[figure].a.on = false;
		if (g_be.splash[figure] != 0u && goon_of(g_be.splash[figure])->hat == KT_HAT)
			kt_gone(g_be.splash[figure], goon_of(g_be.splash[figure]));
		g_be.splash[figure] = 0u;
	}
	if (g_be.spray.on && g_be.spray.object != 0u && goon_of(g_be.spray.object)->hat == KT_HAT)
		kt_gone(g_be.spray.object, goon_of(g_be.spray.object));
	g_be.spray.on = false;
}

/* (a figure's place: that game's on the screen, its camera at 0, 0, and its zoom) */
static void be_place(const kf_figure *f)
{
	const int depth = (f->a.y >> 8) - 0x88 + mod_simpsons_camera_y();
	const int screen_x = (f->a.x >> 8) + 0x20;

	OBJECT(f->a.object)->x = (uint32_t)((spawn_x & ~0xFFu) + (uint32_t)((screen_x - 0x1A0) * 256));
	OBJECT(f->a.object)->y = (uint32_t)((spawn_y & ~0xFFu) + (uint32_t)((depth - 0x100) * 256));
	OBJECT(f->a.object)->height = (uint16_t)(((f->a.z >> 8) > 0 ? (f->a.z >> 8) : 0) << 8);
	goon_of(f->a.object)->zoom = f->zoom;
}

static void butte_end_start(void)
{
	unsigned order = 0;

	memset(&g_be, 0, sizeof(g_be));
	g_be.on = true;
	for (uint32_t object = OBJECT_ADDRESS(4); object < OBJECT_ADDRESS(60); object += 0x50u)
		if (OBJECT(object)->flags != 0u && ((OBJECT(object)->kind & 0x7Fu) == GOON_KIND || (OBJECT(object)->kind & 0x7Fu) == 0x7Du))
		{
			goon_of(object)->hat = 0u;
			remove_object(object);
		}
	mod_stage_pictures(1, 2);
	mod_boss_effect(MOD_BUTTE_FALLS_A);     /* (its falling water's colours going round: palette effects 10, 11) */
	mod_boss_effect(MOD_BUTTE_FALLS_B);
	mod_music(0u);
	effect(0x7E00u, 0u);
	mod_music(0x9A00u);
	for (unsigned seat = 0; seat < SEATS && order < 4u; seat++)    /* (the jumpers, above the screen's top) */
		if (in_play(seat))
		{
			kf_figure *f = &g_be.f[order];

			memset(f, 0, sizeof(*f));
			f->who = kf_who(seat);
			f->a.x = k_jumpers[f->who] << 8;
			f->a.y = 0x80 << 8;
			f->a.z = 0x100 << 8;
			f->a.object = kt_make_of(KF_TYPE, KT_SCENE, 0u, k_jumpers[f->who] + 0x20, 0x80 - 0x88 + mod_simpsons_camera_y(), 0x100u,
				KF_BIG + f->who);
			f->a.on = f->a.object != 0u;
			f->wait = 32u * (order + 1u);
			if (f->a.on)
				OBJECT(f->a.object)->flags &= (uint8_t)~0x80u;
			order++;
		}
	g_be.spray.object = kt_make_of(KF_TYPE, KT_SCENE, 0u, 0xE8 + 0x20, 0x80 - 0x88 + mod_simpsons_camera_y(), 0x38u, BE_SPRAY);
	g_be.spray.on = g_be.spray.object != 0u;
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "frame %llu: Springfield Butte's end scene starts\n", (unsigned long long)tmnt_board.frame);
}

static void butte_end_over(void)
{
	butte_end_clear();
	g_be.on = false;
	mod_simpsons_camera_drive(false, 0, 0);
	mod_music(0u);
	mod_stage_fade(0);
	mod_stage_picture(0, 0);
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "frame %llu: Springfield Butte's end scene is over\n", (unsigned long long)tmnt_board.frame);
	mod_simpsons_stage_closed();
}

static void butte_end(void)
{
	const unsigned e = g_be.e;

	if (!g_be.on)
		return;
	for (unsigned seat = 0; seat < SEATS; seat++)
		if (in_play(seat))
		{
			OBJECT(SEAT_OBJECT(seat))->screen_y = (uint16_t)-0x100;
			OBJECT(SEAT_OBJECT(seat))->y = (uint32_t)(-0x100 << 8);
		}
	if (e >= 240u)          /* (attack or jump skips it from here) */
		for (unsigned seat = 0; seat < SEATS; seat++)
			if (in_play(seat) && ((player_inputs(seat) & (uint8_t)~player_inputs_last_frame(seat)) & 0x30u) != 0u)
			{
				butte_end_over();
				return;
			}
	if (e < 320u)           /* (each jumps when its wait is over, falls into the distance and splashes into the lake) */
	{
		for (unsigned figure = 0; figure < 4u; figure++)
		{
			kf_figure *f = &g_be.f[figure];

			if (g_be.splash[figure] != 0u && goon_of(g_be.splash[figure])->stay != 0u && --goon_of(g_be.splash[figure])->stay == 0u)
			{
				kt_gone(g_be.splash[figure], goon_of(g_be.splash[figure]));
				g_be.splash[figure] = 0u;
			}
			if (!f->a.on)
				continue;
			if (f->wait != 0u)
			{
				if (--f->wait == 0u)
				{
					effect(0x3F28u + f->who, 0u);
					f->a.xs = 0x200;
					f->a.zs = -0x600;
					f->zoom = 0x30u;
				}
				continue;
			}
			if (f->phase == 0u && f->zoom + 2u > 0xFFu)     /* (far off: its small look, its own size again) */
			{
				kt_look(f->a.object, KF_FAR + f->who);
				f->zoom = 0x40u;
				f->phase = 1u;
			}
			else
				f->zoom = (uint8_t)(f->zoom + 2u);
			if (f->phase == 1u && f->zoom >= 0x80u)         /* (into the lake) */
			{
				effect(0x4E00u, 0u);
				g_be.splash[figure] = kt_make_of(KF_TYPE, KT_SCENE, 0u, (int16_t)OBJECT(f->a.object)->screen_x,
					(int16_t)OBJECT(f->a.object)->screen_y, OBJECT(f->a.object)->height_whole, BE_SPLASH);
				if (g_be.splash[figure] != 0u)
					goon_of(g_be.splash[figure])->stay = (uint16_t)kt_time(BE_SPLASH);
				kt_gone(f->a.object, goon_of(f->a.object));
				f->a.on = false;
				continue;
			}
			if (f->a.xs >= 8)
				f->a.xs -= 8;
			f->a.zs += 0x16;
			if (f->a.zs >= -0x10)
				f->a.zs = -0x10;
			f->a.x += f->a.xs;
			f->a.z += f->a.zs;
			if ((f->a.z >> 8) < 0x100)
				OBJECT(f->a.object)->flags |= 0x80u;
			be_place(f);
		}
		if (g_be.spray.on && OBJECT(g_be.spray.object)->frame_time == 0u)
			kt_look(g_be.spray.object, BE_SPRAY);
	}
	else if (e == 320u)     /* (the family afloat on the lake's bank, its water's colours going round: effects 12 and
	                           13, as there, stage_end_show_players) */
	{
		butte_end_clear();
		mod_stage_pictures(3, 4);
		mod_stage_blank(family_absent());
		mod_boss_effect(MOD_BUTTE_BANK_A);
		mod_boss_effect(MOD_BUTTE_BANK_B);
	}
	else if (e >= 384u)     /* (everything grows dark) */
	{
		mod_stage_fade((int)((e - 384u) * 32u / 224u));
		if (e >= 384u + 224u)
		{
			butte_end_over();
			return;
		}
	}
	g_be.e++;
}

/* Moe's Tavern's closing (its story actor on script 0C, the players each on 0E, after the boss: story_stage_4_end): the
   players stand still; then each walks to the mark the script puts (that game's x D8, y C0), stands, and walks onto
   the platform the boss's place leaves behind the booths (the set 10's 0C there, spaced 20 apart); it rises with
   them, faster and faster, behind the scenery, to its sound (1400) and the stage's tune's last part (97); 616 frames
   after it began the scene is over (there that game goes on to its fifth stage), and here the stage is over. */
#define MC_TO_MARK      36u
#define MC_STAND        216u
#define MC_TO_PLATFORM  344u
#define MC_RISE         470u
#define MC_END          616u
static struct
{
	unsigned frame;                 /* (its frames since it began, plus one; 0 none) */
	uint32_t platform;
	int rise, rise_speed;           /* (the platform's height and speed, in 256ths) */
	uint8_t riding;                 /* (the players on it) */
	kc_actor rider[SEATS];
} g_mc;

static int mc_platform_x(void)
{
	return FB_X - mod_simpsons_camera_x() + 96;
}

static int mc_platform_depth(void)
{
	return 0xD0 + 0x30 + 0x17 - 0x88 + mod_simpsons_camera_y();
}

/* a player's spot on the platform: 20 apart, by its place among those playing */
static int mc_spot_x(unsigned seat)
{
	unsigned place = 0;

	for (unsigned other = 0; other < seat; other++)
		if (in_play(other))
			place++;
	return mc_platform_x() + 20 * (int)place - 0x1E;
}

static unsigned mc_stick(unsigned seat)
{
	const uint32_t object = SEAT_OBJECT(seat & 7u);
	int to_x, to_depth, dx, dy;
	unsigned stick = 0;

	if (g_mc.frame <= MC_TO_MARK || (g_mc.frame > MC_STAND && g_mc.frame <= MC_TO_PLATFORM) || g_mc.frame > MC_RISE
		|| !in_play(seat))
		return 0u;
	to_x = g_mc.frame <= MC_STAND ? 0xD8 + 0x20 : mc_spot_x(seat);
	to_depth = g_mc.frame <= MC_STAND ? 0xC0 - 0x88 + mod_simpsons_camera_y() : mc_platform_depth();
	dx = to_x - (int16_t)OBJECT(object)->screen_x;
	dy = to_depth - (int16_t)OBJECT(object)->screen_y;
	if (dx > 2)
		stick |= 2u;
	else if (dx < -2)
		stick |= 1u;
	if (dy > 2)
		stick |= 4u;
	else if (dy < -2)
		stick |= 8u;
	return stick;
}

static bool mc_behind(uint32_t object)
{
	return g_mc.riding != 0u && mod_moes() && is_seat_object(object) && (g_mc.riding & (1u << seat_of(object)));
}

static void moes_closing_start(void)
{
	memset(&g_mc, 0, sizeof(g_mc));
	g_mc.frame = 1u;
	g_mc_on = 1u;
	g_mc.platform = mt_make(MT_PROP, 0u, mc_platform_x(), mc_platform_depth(), 0u, ML_PLATFORM);
	if (g_mc.platform)
		goon_of(g_mc.platform)->front = 2u;
	if (getenv("TMNT_STAGE_LOG"))
		fprintf(stderr, "frame %llu: Moe's Tavern's closing scene\n", (unsigned long long)tmnt_board.frame);
}

static void moes_closing(void)
{
	if (g_mc.frame == 0u)
	{
		for (unsigned seat = 0; seat < SEATS && g_mc.riding && mod_moes(); seat++)   /* (over: out of sight) */
			if (g_mc.riding & (1u << seat))
				OBJECT(SEAT_OBJECT(seat))->flags &= (uint8_t)~0x80u;
		return;
	}
	if (g_mc.frame++ == MC_RISE)            /* (onto the platform, and up) */
	{
		effect(0x1400u, 0u);
		mod_music(0x9700u);
		for (unsigned seat = 0; seat < SEATS; seat++)
		{
			const uint32_t object = SEAT_OBJECT(seat);
			kc_actor *r = &g_mc.rider[seat];

			memset(r, 0, sizeof(*r));
			if (!in_play(seat))
				continue;
			g_mc.riding |= (uint8_t)(1u << seat);
			r->object = object;
			r->x = (mc_spot_x(seat) - 0x20) << 8;
			r->y = (mc_platform_depth() + 0xA7 - mod_simpsons_camera_y()) << 8;
			r->on = true;
			OBJECT(object)->routine = 2u;
			OBJECT(object)->state = 3u;
			turtle_set_animation(0u, object);
		}
		if (getenv("TMNT_STAGE_LOG"))
			fprintf(stderr, "frame %llu: Moe's Tavern's family rises on the platform\n", (unsigned long long)tmnt_board.frame);
	}
	if (g_mc.frame > MC_RISE)               /* (up, faster and faster) */
	{
		g_mc.rise_speed += 6;
		g_mc.rise += g_mc.rise_speed;
		if (g_mc.platform && (OBJECT(g_mc.platform)->kind & 0x7Fu) == GOON_KIND)
			OBJECT(g_mc.platform)->height = (uint16_t)(g_mc.rise < 0xF000 ? g_mc.rise : 0xF000);
		for (unsigned seat = 0; seat < SEATS; seat++)
			if (g_mc.rider[seat].on)
			{
				g_mc.rider[seat].z = g_mc.rise < 0xF000 ? g_mc.rise : 0xF000;
				kc_place(g_mc.rider[seat].object, &g_mc.rider[seat]);
			}
	}
	if (g_mc.frame > MC_END)
	{
		g_mc.frame = 0u;
		g_mc_on = 0u;
		for (unsigned seat = 0; seat < SEATS; seat++)    /* (out of sight, and down: as Krustyland's cliff scene leaves
		                                                    them, so that the game goes on) */
			if (g_mc.riding & (1u << seat))
			{
				const uint32_t object = SEAT_OBJECT(seat);

				OBJECT(object)->height = 0u;
				OBJECT(object)->height_speed = 0;
				OBJECT(object)->screen_y = (uint16_t)-0x100;
				OBJECT(object)->y = (uint32_t)(-0x100 << 8);
				OBJECT(object)->flags &= (uint8_t)~0x80u;
			}
		if (getenv("TMNT_STAGE_LOG"))
			fprintf(stderr, "frame %llu: Moe's Tavern's closing scene is over\n", (unsigned long long)tmnt_board.frame);
		mod_simpsons_stage_closed();
	}
}

/* ---- the cemetery's boss, two gangsters ---- */

/* As there (its bosses/stage_3_boss.c), with its tables (the block's): once the elevator has stopped, the corridor's
   enemies are gone and the screen is at its end, their door at the right opens (its sound), the two come out of it,
   the second faster, and it shuts behind them (its tune, E8); they stop, the first cries out, and after a while they
   walk at a target each, the first at the nearest player, the second at one by chance. In reach of it (58 across, 10
   in depth) each faces it and, by the players' chance, strikes at once or after a pause, out of the blows' reach until
   its blow is out: against a player down the first strikes further, the second leaps off across the screen; after a
   strike the first may strike further too; walking 256 frames without one, a push that knocks down. A player down,
   they taunt. Every while, the first walks to the second, the second to him, and it jumps onto his shoulders: then he
   walks carrying it, and strikes with both. Hit, they flinch, or on a blow that sends flying they are knocked away; a
   hit while carrying knocks both away apart. The blow that leaves one's life at or under the players' mark (64, 24,
   4, 0 for 1 to 4; their lives 128 and 192, 16 more a player past four) knocks it away beaten: it lies, blinks out,
   and once both are down their defeat's tune plays; once both are gone the door opens and the stage is over. Their
   places are that game's turned (as the Krusty balloon's): x on the screen that game's plus 20, depth its y less 88
   plus the camera's y. Their door: the set 13's, a piece of two that the stage moves with its scroll. */
#define GANG_FIRST      59u     /* (C4: the one who carries the other) */
#define GANG_SECOND     60u     /* (C3) */
#define GANG_DOOR       61u     /* (their door's looks) */
/* (their tables: the body boxes, the blows' boxes, the chances of a slow strike and of a further strike, their lives'
   marks by the players, their speeds by the rank, the first's then the second's) */
enum { GT_SLOW = 0x20, GT_FOLLOW = 0x24, GT_BEATEN = 0x28, GT_SPEEDS = 0x2C };
enum { GA_TAUNT = 0, GA_WALK = 1, GA_LEAP = 2, GA_STRIKE = 3, GA_FAR = 4, GA_HURT = 5, GA_LYING = 6, GA_TOGETHER = 7,
	GA_TOGETHER_STRIKE = 8, GA_ARRIVE = 9, GA_TOGETHER_TAUNT = 0x0B };
/* (their phases, numbered as there) */
enum { GP_ARRIVE = 2, GP_WAIT, GP_WALK, GP_LEAP, GP_ATTACK, GP_STRIKE, GP_FAR, GP_REACH, GP_FOLLOW, GP_JOIN, GP_JUMP_ON,
	GP_TOGETHER, GP_TOGETHER_STRIKE, GP_PAUSE = 0x10, GP_FLINCH, GP_KNOCKED, GP_DOWN, GP_DEFEATED, GP_PUSH };
enum { GD_SHUT = 0, GD_OPEN = 1, GD_HALF = 2 };        /* (the door's looks) */
#define GANG_DOOR_X     0x2E0   /* (the door's place across the stage there, its other half 8 further) */

static struct
{
	uint32_t object[2];             /* (the first, the second; 0 gone) */
	unsigned phase[2], wait[2];
	uint8_t walk_time[2], join_wait[2];
	unsigned apart_time;
	bool together, put, door_put, arrived, due;
	uint32_t door, half;
	unsigned plaques;               /* (the shaft's plaques put in so far) */
	bool barrels;                   /* (the corridor's barrels put in) */
	int32_t plaque_z[64];           /* (each plaque's height there, in 256ths, by its object) */
} g_gang;

static unsigned gang_which(const goon *g)
{
	return g->type == GANG_SECOND ? 1u : 0u;
}

static uint32_t gang_table(unsigned offset)
{
	return DATA32(behaviour() + 188u) + offset;
}

static void gang_log(uint32_t object, const char *what)
{
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "goon %u frame %llu: the %s gangster %s (life %u)\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame, gang_which(goon_of(object)) ? "second" : "first", what, goon_of(object)->life);
}

/* an animation of its set (of either's, whichever's turn it is) */
static void gang_play(uint32_t object, unsigned number)
{
	const unsigned own = g_block;

	g_block = goon_of(object)->type;
	replay(object, goon_of(object), number);
	g_block = own;
}

static void gang_phase(uint32_t object, unsigned phase, unsigned wait)
{
	const unsigned which = gang_which(goon_of(object));

	g_gang.phase[which] = phase;
	g_gang.wait[which] = wait;
}

/* the other one, while it is about */
static uint32_t gang_partner(unsigned which)
{
	const uint32_t partner = g_gang.object[which ^ 1u];

	return partner != 0u && OBJECT(partner)->flags != 0u && (OBJECT(partner)->kind & 0x7Fu) == GOON_KIND ? partner : 0u;
}

/* in reach of the players' blows, or not */
static void gang_reach(uint32_t object, bool on)
{
	if (on)
		OBJECT(object)->flags |= 2u;
	else
		OBJECT(object)->flags &= (uint8_t)~2u;
}

static bool gang_player_down(void)
{
	for (unsigned player = 0; player < SEATS; player++)
		if (in_play(player) && OBJECT(SEAT_OBJECT(player))->routine == 4u)
			return true;
	return false;
}

/* a player down: it taunts a while (stage_3_boss_taunt) */
static bool gang_taunt(uint32_t object)
{
	if (!gang_player_down())
		return false;
	stand_still(object);
	gang_play(object, g_gang.together ? GA_TOGETHER_TAUNT : GA_TAUNT);
	gang_phase(object, GP_PAUSE, 0x28u);
	return true;
}

static void gang_pick_target(uint32_t object, goon *g)
{
	if (gang_which(g))                      /* (the second: one by chance) */
	{
		unsigned playing[SEATS], count = 0;

		for (unsigned player = 0; player < SEATS; player++)
			if (in_play(player))
				playing[count++] = player;
		g->target = (uint8_t)(count ? playing[roll(object) % count] : NOBODY);
	}
	else
		g->target = (uint8_t)nearest_player(object);
}

static void gang_start_walk(uint32_t object, goon *g)
{
	stand_still(object);
	gang_play(object, GA_WALK);
	gang_phase(object, GP_WALK, 0u);
	gang_reach(object, true);
	gang_pick_target(object, g);
	gang_taunt(object);
}

static void gang_start_together(uint32_t object, goon *g)
{
	stand_still(object);
	gang_play(object, GA_TOGETHER);
	gang_phase(object, GP_TOGETHER, 0u);
	gang_reach(object, true);
	gang_pick_target(object, g);
	gang_taunt(object);
}

/* (its edges: the screen's) */
static void gang_keep_in(uint32_t object)
{
	const int next = (int16_t)OBJECT(object)->screen_x + (OBJECT(object)->x_speed >> 8);

	if ((next <= MOD_SCREEN_LEFT + 0x18 && OBJECT(object)->x_speed < 0) || (next >= MOD_SCREEN_RIGHT - 0x18 && OBJECT(object)->x_speed > 0))
		OBJECT(object)->x_speed = 0;
}

/* toward a place (dx, dy from it) at its speed by the rank, twice as fast across as there (stage_3_boss_move) */
static void gang_head(uint32_t object, const goon *g, int dx, int dy, bool twice_across)
{
	const int speed = 8 * DATA8(gang_table(GT_SPEEDS + 16u * gang_which(g) + (rank() >> 1)));      /* (32nds of a pixel) */
	const int ax = abs(dx), ay = abs(dy), length = ax > ay ? ax + ay / 2 : ay + ax / 2;

	if (length > 2)
	{
		OBJECT(object)->x_speed = (int16_t)(dx * speed / length * (twice_across ? 2 : 1));
		OBJECT(object)->y_speed = (int16_t)(dy * speed / length);
	}
	else
		stand_still(object);
	face(object, dx);
	gang_keep_in(object);
	move_object_blocked(object);
}

static bool gang_target_up(const goon *g)
{
	return g->target < NOBODY && in_play(g->target);
}

/* in reach: it faces its target, and strikes at once or after a pause by the players' chance */
static void gang_attack_or_wait(uint32_t object, goon *g, uint32_t target)
{
	const unsigned chance = (roll(object) ^ gang_which(g)) & 0x0Fu;

	stand_still(object);
	face(object, across(object, target));
	gang_phase(object, GP_ATTACK, chance <= DATA8(gang_table(GT_SLOW + players() - 1u)) ? 0x0Eu : 1u);
}

/* a blow of its: its animation (its box out on its marked frames) and what it takes, knocking down or not */
static void gang_strike(uint32_t object, goon *g, unsigned number, unsigned phase, uint16_t damage, bool knocks)
{
	strike(object, g, number);
	OBJECT(object)->damage = damage;
	if (knocks)
		OBJECT(object)->attack |= 4u;
	gang_reach(object, false);      /* (out of the blows' reach until its blow is out) */
	gang_phase(object, phase, 0u);
}

static void gang_attack(uint32_t object, goon *g)
{
	const unsigned which = gang_which(g);
	uint32_t target;

	if (g_gang.wait[which] != 0u && --g_gang.wait[which] != 0u)
		return;
	if (g_gang.together)
	{
		gang_strike(object, g, GA_TOGETHER_STRIKE, GP_TOGETHER_STRIKE, 0x203u, true);
		return;
	}
	if (!gang_target_up(g))
	{
		gang_start_walk(object, g);
		return;
	}
	target = SEAT_OBJECT(g->target);
	if (OBJECT(target)->routine != 4u)
	{
		face(object, across(object, SEAT_OBJECT(nearest_player(object) & 7u)));
		gang_strike(object, g, GA_STRIKE, GP_STRIKE, 0x203u, false);
		return;
	}
	if (which == 0u)                /* (its target down: the first strikes further) */
	{
		gang_strike(object, g, GA_FAR, GP_FAR, 0x103u, false);
		return;
	}
	gang_play(object, GA_LEAP);     /* (... the second leaps off across the screen) */
	gang_reach(object, false);
	OBJECT(object)->height_speed = 0x580;
	OBJECT(object)->x_speed = (int16_t)OBJECT(object)->screen_x > 0x100 ? -0x400 : 0x400;
	gang_phase(object, GP_LEAP, 0u);
}

/* a blow's frames: in reach again once its box is out; at its end walking on, or (the first) a further strike */
static void gang_strike_frames(uint32_t object, goon *g)
{
	const unsigned which = gang_which(g);

	if ((OBJECT(object)->flags & 4u) != 0u && (DATA8(OBJECT(object)->frame + 8u) & 0x80u) == 0u)
		gang_reach(object, true);
	if (!over(object, g))
		return;
	OBJECT(object)->flags &= (uint8_t)~0xCu;
	if (g_gang.together)
	{
		gang_start_together(object, g);
		return;
	}
	if (which == 0u && g_gang.phase[which] != GP_FAR && roll(object) <= DATA8(gang_table(GT_FOLLOW + players() - 1u)))
	{
		gang_strike(object, g, GA_FAR, GP_FAR, 0x103u, false);
		return;
	}
	gang_start_walk(object, g);
}

/* knocked up and away from its hitter (or from the screen's side it is near) */
static void gang_knock(uint32_t object, int up, int away, int from_x)
{
	const int x = (int16_t)OBJECT(object)->screen_x;
	int speed = from_x > x ? -away : away;

	if (x > MOD_SCREEN_RIGHT - 0x30)
		speed = -away;
	else if (x < MOD_SCREEN_LEFT + 0x30)
		speed = away;
	OBJECT(object)->x_speed = (int16_t)speed;
	OBJECT(object)->y_speed = 0;
	OBJECT(object)->height_speed = (int16_t)up;
	OBJECT(object)->flags &= (uint8_t)~0xEu;
	gang_play(object, GA_HURT);
	gang_phase(object, GP_KNOCKED, 0u);
}

/* the first's, every frame it is in reach of being hit: when it is time, the two join (stage_3_boss_update) */
static void gang_join_time(uint32_t object)
{
	const uint32_t partner = gang_partner(0u);

	if (g_gang.apart_time < 0xFFu)
		g_gang.apart_time++;
	if (--g_gang.join_wait[0] != 0u || g_gang.together || partner == 0u || g_gang.phase[1] >= GP_DOWN || in_air(partner)
		|| g_gang.phase[1] == GP_ARRIVE || g_gang.phase[1] == GP_WAIT || g_gang.apart_time < 100u - 2u * rank())
		return;
	g_gang.apart_time = 0u;
	stand_still(object);
	gang_play(object, GA_WALK);
	gang_phase(object, GP_REACH, 0u);
	gang_reach(object, false);
	stand_still(partner);
	OBJECT(partner)->flags &= (uint8_t)~0xEu;
	gang_play(partner, GA_WALK);
	g_gang.phase[1] = GP_FOLLOW;
	gang_log(object, "goes to the other to carry it");
}

/* one walks to the other (the first's speed or the second's) */
static void gang_to_partner(uint32_t object, const goon *g, uint32_t partner)
{
	gang_head(object, g, across(object, partner), in_depth(object, partner), false);
	if (OBJECT(object)->x_speed != 0)
		face(object, OBJECT(object)->x_speed);
}

static void gang_door(bool open);

static void gang_enter(uint32_t object, goon *g)
{
	const unsigned which = gang_which(g);
	const unsigned life = (which ? 0xC0u : 0x80u) + 0x10u * (players_all() - players());

	g_gang.object[which] = object;
	OBJECT(object)->flags = (uint8_t)(0x81u | 0x40u);      /* (shown, facing left, out of the blows' reach) */
	OBJECT(object)->health_bars = 0x40u;
	OBJECT(object)->health = 0x10u;
	OBJECT(object)->depth = 8u;
	g->life = (uint8_t)(life < 0xFFu ? life : 0xFFu);
	g->target = NOBODY;
	g_gang.walk_time[which] = 0u;
	g_gang.join_wait[which] = 0u;
	gang_play(object, GA_WALK);
	OBJECT(object)->x_speed = which ? -0x120 : -0xC0;
	OBJECT(object)->y_speed = -0x20;
	gang_phase(object, GP_ARRIVE, 0xE0u);
	OBJECT(object)->routine = GANGSTER;
	if (which == 0u)
	{
		g_gang.apart_time = 0u;
		g_gang.together = false;
		g_gang.arrived = true;
		gang_door(true);
		mod_music(0xE800u);             /* (the stage's tune's next part: boss_arrived) */
	}
	gang_log(object, "comes out of the door");
}

static void gang_hit(uint32_t object, goon *g)
{
	const unsigned which = gang_which(g);
	const uint32_t attacker = 0x60000u | OBJECT(object)->attacker;
	const bool by_player = is_seat_object(attacker);
	const unsigned move = (OBJECT(object)->hit & 0x7Fu) % 12u;
	const unsigned blow = g->thrown_blow ? g->thrown_blow : by_player ? player_blow(seat_of(attacker), move) : 0u;
	const unsigned takes = blow_takes(by_player, blow ? blow >> 8 : 4u);
	const bool heavy = blow ? (blow & 0xFFu) >= 0x12u : by_player && (move == 4u || move >= 8u);
	const int from_x = by_player ? (int16_t)OBJECT(attacker)->screen_x : (int16_t)OBJECT(object)->screen_x;

	g->thrown_blow = 0u;
	OBJECT(object)->routine = GANGSTER;
	OBJECT(object)->health_bars = 0x40u;    /* (the engine's count of its life is not what it goes by) */
	OBJECT(object)->health = 0x10u;
	OBJECT(object)->flags &= (uint8_t)~0xEu;
	g->hitter = by_player ? (uint8_t)(seat_of(attacker) + 1u) : 0u;
	g->life = (uint8_t)(g->life > takes ? g->life - takes : 0u);
	if (g->life <= DATA8(gang_table(GT_BEATEN + players() - 1u)))
		g->life = 0u;           /* (beaten: knocked away, and down) */
	effect(0x6600u, 0xA8u);
	g_gang.join_wait[which] = 0x10u;
	gang_log(object, g->life ? "is hit" : "is hit, beaten");
	if (g_gang.together)    /* (carrying the other: both knocked away, apart) */
	{
		const uint32_t partner = gang_partner(which);

		g_gang.together = false;
		if (partner != 0u)
		{
			OBJECT(partner)->x = OBJECT(object)->x;
			OBJECT(partner)->y = OBJECT(object)->y;
			OBJECT(partner)->height = (uint16_t)(OBJECT(object)->height + (0x24u << 8));
			gang_knock(partner, 0x700, 0x200, from_x);
		}
		gang_knock(object, 0x500, 0x380, from_x);
		return;
	}
	if (g->life == 0u || heavy)
	{
		gang_knock(object, 0x500, 0x380, from_x);
		return;
	}
	stand_still(object);
	gang_play(object, GA_HURT);
	gang_phase(object, GP_FLINCH, 0u);
}

/* (the door: open, or shut with its other half hidden) */
static void gang_door(bool open)
{
	if (g_gang.door == 0u)
		return;
	effect(0x6000u, 0u);
	kt_look(g_gang.door, open ? GD_OPEN : GD_SHUT);
	if (g_gang.half != 0u)
	{
		if (open)
			OBJECT(g_gang.half)->flags |= 0x80u;
		else
			OBJECT(g_gang.half)->flags &= (uint8_t)~0x80u;
	}
}

static void gang(uint32_t object, goon *g)
{
	const unsigned which = gang_which(g);
	const uint32_t partner = gang_partner(which);

	if (getenv("TMNT_GOONS_LOG") && (OBJECT(object)->flags & 8u) != 0u)     /* (once a blow: its first frame that lands) */
	{
		static uint64_t logged[2];

		if (tmnt_board.frame > logged[which] + 1u)
			gang_log(object, "lands a blow");
		logged[which] = tmnt_board.frame;
	}
	if (which == 0u && (OBJECT(object)->flags & 2u) != 0u)
		gang_join_time(object);
	switch (g_gang.phase[which])
	{
	case GP_ARRIVE:         /* (out of the door, the second faster: it shuts behind them) */
		OBJECT(object)->x += (uint32_t)(int32_t)OBJECT(object)->x_speed;
		OBJECT(object)->y += (uint32_t)(int32_t)OBJECT(object)->y_speed;
		if (--g_gang.wait[which] == 0x14u && which == 0u)
			gang_door(false);
		if (g_gang.wait[which] == 0u)
		{
			stand_still(object);
			gang_play(object, GA_ARRIVE);
			gang_phase(object, GP_WAIT, 0xC0u);
			if (which == 0u)
				effect(0x3F35u, 0u);    /* (the first's cry) */
		}
		break;
	case GP_WAIT:
	case GP_PAUSE:
		if (--g_gang.wait[which] == 0u)
		{
			if (g_gang.together && which == 0u)
				gang_start_together(object, g);
			else
				gang_start_walk(object, g);
		}
		break;
	case GP_WALK:
		if (--g_gang.walk_time[which] == 0u)    /* (256 frames walking without a blow: a push) */
		{
			gang_strike(object, g, GA_STRIKE, GP_PUSH, 0x103u, true);
			break;
		}
		if (!gang_target_up(g))
			gang_pick_target(object, g);
		if (!gang_target_up(g))
		{
			stand_still(object);
			break;
		}
		{
			const uint32_t target = SEAT_OBJECT(g->target);
			const int dx = across(object, target), dy = in_depth(object, target);

			if (abs(dx) < 0x3A && abs(dy) < 0x0A && ((roll(object) + which) & 0x30u) != 0u)
			{
				gang_attack_or_wait(object, g, target);
				break;
			}
			gang_head(object, g, dx, dy, true);
			gang_taunt(object);
		}
		break;
	case GP_TOGETHER:
		if (which == 1u)        /* (carried: the first moves it) */
			break;
		if (!gang_target_up(g))
			gang_pick_target(object, g);
		if (gang_target_up(g))
		{
			const uint32_t target = SEAT_OBJECT(g->target);
			const int dx = across(object, target), dy = in_depth(object, target);

			if (abs(dx) < 0x4A && abs(dy) < 0x12 && (roll(object) & 0x30u) != 0u)
				gang_attack_or_wait(object, g, target);
			else
			{
				gang_head(object, g, dx, dy, true);
				gang_taunt(object);
			}
		}
		else
			stand_still(object);
		break;
	case GP_ATTACK:
		gang_attack(object, g);
		break;
	case GP_STRIKE:
	case GP_FAR:
	case GP_PUSH:
	case GP_TOGETHER_STRIKE:
		gang_strike_frames(object, g);
		break;
	case GP_LEAP:
		gang_keep_in(object);
		if (fall(object, 0x40))
			gang_start_walk(object, g);
		break;
	case GP_FLINCH:
		if (over(object, g) && fall(object, 0x40))
			gang_start_walk(object, g);
		break;
	case GP_KNOCKED:
		gang_keep_in(object);
		if (!fall(object, 0x40))
			break;
		stand_still(object);
		if (g->life != 0u)
		{
			gang_start_walk(object, g);
			break;
		}
		if (partner == 0u || g_gang.phase[which ^ 1u] >= GP_DOWN)       /* (both down: their defeat's tune) */
		{
			mod_music(0u);
			mod_music(0x9800u);
		}
		if (g->hitter && g->hitter <= 4u)       /* (its point to whoever beat it; a player 5 to 8's straight to its score) */
			queue_job((uint16_t)(0x400u | TABLE8(attack_hit_jobs, 3u - ((g->hitter - 1u) & 3u))));
		else if (g->hitter)
			add_point_to_score(SEAT_RECORD(g->hitter - 1u) + 6u);
		if (g->hitter)    /* (and the Japanese set's own for it: JAPANESE SCORES) */
			japanese_points(g->hitter - 1u, 5u);
		gang_play(object, GA_LYING);
		gang_phase(object, GP_DOWN, 0x3Cu);
		gang_log(object, "is down");
		break;
	case GP_DOWN:
		if (--g_gang.wait[which] == 0u)
			gang_phase(object, GP_DEFEATED, 0x3Cu);
		break;
	case GP_DEFEATED:       /* (it blinks out; once both are gone the door opens, and the stage is over) */
		OBJECT(object)->flags ^= 0x80u;
		if (--g_gang.wait[which] != 0u)
			break;
		g_gang.object[which] = 0u;
		remove_object(object);
		if (partner != 0u)
			break;
		gang_door(true);
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "frame %llu: the gangsters are beaten\n", (unsigned long long)tmnt_board.frame);
		mod_simpsons_stage_won();
		break;
	case GP_REACH:          /* (the first to the second: at it, it jumps onto his shoulders) */
		if (partner == 0u || g_gang.phase[1] != GP_FOLLOW)
		{
			gang_start_walk(object, g);
			break;
		}
		gang_to_partner(object, g, partner);
		if (abs(across(object, partner)) < 0x0A && abs(in_depth(object, partner)) < 0x0A)
		{
			stand_still(object);
			gang_play(object, GA_TAUNT);
			gang_phase(object, GP_JOIN, 0x1Cu);
			stand_still(partner);
			OBJECT(partner)->height_speed = 0x700;
			gang_play(partner, GA_LEAP);
			g_gang.phase[1] = GP_JUMP_ON;
		}
		break;
	case GP_FOLLOW:         /* (the second to the first) */
		if (partner == 0u || g_gang.phase[0] != GP_REACH)
		{
			gang_start_walk(object, g);
			break;
		}
		gang_to_partner(object, g, partner);
		break;
	case GP_JUMP_ON:
		if (partner != 0u)      /* (onto him) */
		{
			OBJECT(object)->x = OBJECT(partner)->x;
			OBJECT(object)->y = OBJECT(partner)->y;
		}
		OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed - 0x40);
		OBJECT(object)->height = (uint16_t)(OBJECT(object)->height + (uint16_t)OBJECT(object)->height_speed);
		if ((int16_t)OBJECT(object)->height < 0)
			OBJECT(object)->height = 0u;
		break;
	case GP_JOIN:           /* (after his wait the two are one: the other carried) */
		if (--g_gang.wait[which] != 0u)
			break;
		if (partner == 0u || g_gang.phase[1] != GP_JUMP_ON)
		{
			gang_start_walk(object, g);
			break;
		}
		g_gang.together = true;
		stand_still(partner);
		OBJECT(partner)->height_speed = 0;
		OBJECT(partner)->flags &= (uint8_t)~0xEu;
		gang_play(partner, GA_TOGETHER);
		g_gang.phase[1] = GP_TOGETHER;
		gang_start_together(object, g);
		gang_log(object, "carries the other");
		break;
	}
	if (g_gang.together && which == 0u && partner != 0u)   /* (the carried one where he is, as he faces) */
	{
		OBJECT(partner)->x = OBJECT(object)->x;
		OBJECT(partner)->y = OBJECT(object)->y;
		OBJECT(partner)->height = OBJECT(object)->height;
		OBJECT(partner)->flags = (uint8_t)((OBJECT(partner)->flags & ~0x40u) | (OBJECT(object)->flags & 0x40u));
	}
}

/* ---- the cemetery's things ----

   The plaques of the shaft's floors (that game's list 1 type F0: stage_props.c, cemetery_piece), each due by the ride
   as its list has them: one picture of the set C6 at x 9A, at that game's y F0 and its height there (cemetery_pieces,
   02BEA5), going up with the shaft at the ride's speed, behind the elevator, gone once out of -80 to A0. The barrels
   of the corridor (its list 1 type DF, all due at the ride's end: obstacles.c, cemetery_obstacle), each at its place
   there (cemetery_obstacle_xs, 02DB58, as the screen was then; its list's y less 2): a barrel standing on the floor
   with a body of its size to stand on (that game's floor raised two steps under it); a blow breaks it (its sound
   6C00), and by the players' scores (the sum of their last BCD bytes, its lowest three bits: cemetery_obstacle_food,
   02DB68) an apple or an orange jumps out of it (its number's lowest bit), or nothing. */
#define CEM_BARREL      62u
#define CEM_PLAQUE      63u
static const struct { int16_t due, z; } k_plaques[6] = {
	{ 0, 0x40 }, { 64, -0x40 }, { 320, -0x80 }, { 576, -0x80 }, { 832, -0x80 }, { 1088, -0x80 } };
static const struct { int16_t x, y; } k_barrels[7] = {
	{ 0x190, 232 }, { 0x180, 200 }, { 0x1A0, 168 }, { 0x1E0, 232 }, { 0x260, 232 }, { 0x200, 128 }, { 0x2A0, 128 } };
/* (which barrels hold food, by the players' scores: a row of seven a byte, bit n the barrel n) */
static const uint8_t k_barrel_food[8] = { 0x09, 0x0A, 0x14, 0x12, 0x21, 0x22, 0x44, 0x42 };

static void cemetery_thing(uint32_t object, goon *t)
{
	const unsigned n = ((object - OBJECT_ADDRESS(0)) / 0x50u) & 63u;

	if (t->variant == KT_PLAQUE)    /* (up with the shaft; gone out of its range) */
	{
		const int speed = mod_simpsons_ride_speed();

		g_gang.plaque_z[n] += speed;
		OBJECT(object)->y += (uint32_t)speed;
		if (g_gang.plaque_z[n] < -0x8000 || g_gang.plaque_z[n] >= 0xA000 || !mod_cemetery())
			kt_gone(object, t);
		return;
	}
	switch (t->step)
	{
	case 0:                 /* (standing, to stand on; a blow breaks it) */
		if ((int16_t)OBJECT(object)->screen_x < MOD_SCREEN_LEFT - 0x40 || !mod_cemetery())
		{
			if (t->its_hat != 0u && (OBJECT(t->its_hat)->kind & 0x7Fu) == GOON_KIND)
				remove_object(t->its_hat);
			kt_gone(object, t);
			break;
		}
		if (!kt_hit(object))
			break;
		effect(0x6C00u, 0u);
		if (t->its_hat != 0u && (OBJECT(t->its_hat)->kind & 0x7Fu) == GOON_KIND)
			remove_object(t->its_hat);
		t->its_hat = 0u;
		{
			unsigned scores = 0;

			for (unsigned seat = 0; seat < 4u; seat++)
				scores += PLAYER(SEAT_RECORD(seat))->score & 0xFFu;
			if (k_barrel_food[scores & 7u] & (1u << t->bob))
				mod_food_jumps_out_as(object, t->bob & 1u);     /* (0 the apple, 1 the orange) */
			/* (the Japanese set's table has a bomb of Smithers' (F0) where the World's has nothing, for some:
			   JAPANESE ATOMIC BOMBS) */
			else if (JAPANESE(ATOMIC_BOMBS)
				&& mod_japanese_byte("cemetery_obstacle_food", 8u * (scores & 7u) + t->bob, 0u) == 0xF0u)
			{
				springfield_put(108u, (int16_t)OBJECT(object)->screen_x, (int16_t)OBJECT(object)->screen_y, 0u, 0u, 0u, 0u);
				if (getenv("TMNT_GOONS_LOG"))
					fprintf(stderr, "frame %llu: a cemetery barrel leaves a bomb of Smithers' (the Japanese set's)\n",
						(unsigned long long)tmnt_board.frame);
			}
		}
		{
			const unsigned own = g_block;

			g_block = CEM_BARREL;
			replay(object, t, 0u);          /* (its burst) */
			t->lying = (uint16_t)time_of(0u);
			g_block = own;
		}
		OBJECT(object)->flags &= (uint8_t)~0x0Fu;
		OBJECT(object)->flags |= 0x80u;
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "thing %u frame %llu: the cemetery's barrel %u breaks\n", n, (unsigned long long)tmnt_board.frame, t->bob);
		t->step = 1u;
		break;
	default:                /* (its burst, and gone) */
		if (t->lying == 0u || --t->lying == 0u)
			kt_gone(object, t);
		break;
	}
}

/* each frame of the cemetery: its plaques as the ride comes to them, its barrels once it is over */
static void cemetery_things_frame(void)
{
	if (!mod_cemetery() || mod_goon_block_of(CEM_PLAQUE) == 0u)
		return;
	while (g_gang.plaques < 6u && mod_simpsons_ride() >= k_plaques[g_gang.plaques].due && mod_simpsons_riding())
	{
		const unsigned which = g_gang.plaques++;
		const uint32_t plaque = kt_make_of(CEM_PLAQUE, KT_PLAQUE, which, 0x9A + 0x20,
			0xF0 - 0x88 + mod_simpsons_camera_y() + k_plaques[which].z, 0u, 2u * which - 1u);

		if (plaque != 0u)
		{
			goon_of(plaque)->front = 2u;            /* (behind the elevator) */
			g_gang.plaque_z[((plaque - OBJECT_ADDRESS(0)) / 0x50u) & 63u] = k_plaques[which].z << 8;
			kt_look(plaque, 2u * which - 1u);       /* (its animation 2n: the block's 2n; look l is l + 1) */
			if (getenv("TMNT_GOONS_LOG"))
				fprintf(stderr, "thing %u frame %llu: the cemetery's plaque %u comes\n", (unsigned)((plaque - OBJECT_ADDRESS(0)) / 0x50u),
					(unsigned long long)tmnt_board.frame, which);
		}
	}
	if (g_gang.barrels || mod_simpsons_riding() || mod_goon_block_of(CEM_BARREL) == 0u)
		return;
	g_gang.barrels = true;
	for (unsigned which = 0; which < 7u; which++)
	{
		/* (there at its x on the screen as the camera was at the ride's end, 16) */
		const int x = k_barrels[which].x + 0x20 - (mod_simpsons_camera_x() - 16);
		const int depth = k_barrels[which].y - 2 - 0x88 + mod_simpsons_camera_y();
		const uint32_t barrel = kt_make_of(CEM_BARREL, KT_BARREL, which, x, depth, 0u, 5u);

		if (barrel == 0u)
			continue;
		OBJECT(barrel)->flags |= 0x83u;
		OBJECT(barrel)->depth = 8u;
		goon_of(barrel)->its_hat = kt_solid_of(CEM_BARREL, x, depth, 0u);
	}
}

/* The cemetery's door and its boss, as there (scroll.c, cemetery_put_in_boss and cemetery_follow_camera; its boss's
   stage_3_boss_enter): after the ride the camera stays where it is until two of its enemies or fewer are about (the
   turtle game's Foot soldiers beside them not counted), and then its boss and its door are due and it follows the
   players again; the door is put in once the screen is near it, and the two gangsters come out once the screen has
   stopped at the stage's end */
static void cemetery_boss_frame(void)
{
	const int door_x = GANG_DOOR_X + 0x20 - mod_simpsons_camera_x();

	if (!mod_cemetery() || mod_simpsons_riding())
		return;
	if (!g_gang.due)
	{
		if (springfield_enemies() > 2u)
		{
			mod_simpsons_camera_hold(true, true);
			return;
		}
		g_gang.due = true;
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "frame %llu: the cemetery's boss is due (%u enemies about)\n", (unsigned long long)tmnt_board.frame,
				springfield_enemies());
	}
	if (!g_gang.door_put && door_x <= MOD_SCREEN_RIGHT + 0x40 && mod_goon_block_of(GANG_DOOR) != 0u)
	{
		/* (there the door is at y 108 and its other half at C8, each drawn its height off, both at E8, flipped:
		   here both are drawn there, the door behind everyone on the floor (its depth for the draw's order), the half
		   behind the stage's front layer, as there it is behind the door's wall) */
		g_gang.door = kt_make_of(GANG_DOOR, KT_SCENE, 0u, door_x, 0xE8 - 0x88 + mod_simpsons_camera_y(), 0u, GD_SHUT);
		g_gang.half = kt_make_of(GANG_DOOR, KT_SCENE, 0u, door_x + 8, 0xE8 - 0x88 + mod_simpsons_camera_y(), 0u, GD_HALF);
		if (g_gang.door != 0u)
		{
			OBJECT(g_gang.door)->flags |= 0x40u;
			OBJECT(g_gang.door)->depth = 0x60u;
		}
		if (g_gang.half != 0u)
		{
			OBJECT(g_gang.half)->flags = (uint8_t)((OBJECT(g_gang.half)->flags | 0x40u) & ~0x80u);
			goon_of(g_gang.half)->front = 2u;
		}
		g_gang.door_put = g_gang.door != 0u;
	}
	if (g_gang.put || !g_gang.door_put || getenv("TMNT_NO_BOSS") || mod_simpsons_camera_x() < mod_simpsons_camera_most())
		return;
	/* (there they come in at x 1A0 on the screen with its camera at 1BF, 7F past the door: here as far past it) */
	g_gang.object[0] = springfield_put(GANG_FIRST, door_x + 0x7F, 0xE8 - 0x88 + mod_simpsons_camera_y(), 0u, 0u, 0u, 0u);
	g_gang.object[1] = springfield_put(GANG_SECOND, door_x + 0x7F, 0xE8 - 0x88 + mod_simpsons_camera_y(), 0u, 0u, 0u, 0u);
	g_gang.put = g_gang.object[0] != 0u && g_gang.object[1] != 0u;
	if (!g_gang.put)        /* (no room for both: again later) */
		for (unsigned which = 0; which < 2u; which++)
			if (g_gang.object[which] != 0u)
			{
				remove_object(g_gang.object[which]);
				g_gang.object[which] = 0u;
			}
}

/* Springfield Butte's tune goes on to its next part at each of eight places the screen comes to (that game's
   stage_5_scroll, stage_5_scroll_parts 027948: the camera's x, and the sound command for the part, 7F01 to 7F07, then
   7F00) */
/* Springfield Butte's river's colours going round (its start's palette effect 0F, stage6.bin's 'SHD2'), its colours
   as they are meanwhile (level 5); started with the stage */
/* Springfield Butte's enemies on its floor (its strip across the river is a raised floor they fight on:
   system/mod_simpsons_stage.c, mod_simpsons_lift) */
/* ---- Dreamland's Marge cloud and things ----

   The Marge cloud (that game's objects/marge_cloud.c, type F9, kind B9; mapping.py's B9), put at its place on the
   map by the list: it waits there unseen until a player comes within 48 across and 16 deep; then it rises as a
   little cloud (80) for 20 frames and comes up as Marge's hair (81, its sound 0E00), and can be hit. Then, as there:
   it looks for a player for 64 frames (82); one within 64 across and 16 deep, it winds up 20 frames (a time in four,
   at once) and swings at the nearest (84, its sound 1C00), a blow on its swing's marked frames, and looks again 8
   frames later. Found nobody, it waits for its turn (its x against the frame count) and nags (83, its sound 2A01).
   With a player down it waits so; after more than three swings and nags it sinks (87, its sound 1900, out of the
   blows' reach) and drifts unseen toward a player chosen at random (0.375 a frame) for 36 frames, to come up again
   there. Hit it flinches (85, 6600); its life 8, beaten (1000) it puffs away (86) and is gone, its score to its
   beater. It is gone once the screen has passed it (its x left of the screen's). */
static void mc_log(uint32_t object, const char *what)
{
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "goon %u frame %llu: Dreamland's Marge cloud %s (life %u)\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame, what, goon_of(object)->life);
}

static void mc_state(uint32_t object, goon *g, unsigned state, unsigned wait, int animation)
{
	stand_still(object);
	if (animation >= 0)
		replay(object, g, (unsigned)animation);
	g->step = (uint8_t)state;
	g->timer = (uint8_t)wait;
	g->lying = (uint16_t)(animation >= 0 ? time_of((unsigned)animation) : 0u);
}

static bool mc_over(goon *g)
{
	return g->lying == 0u || --g->lying == 0u;
}

/* a player in play, standing, within 'reach' across and 16 deep of it */
static bool mc_near(uint32_t object, int reach)
{
	for (unsigned player = 0; player < SEATS; player++)
	{
		const uint32_t turtle = SEAT_OBJECT(player);

		if (in_play(player) && OBJECT(turtle)->routine != 4u && abs(across(object, turtle)) < reach
			&& abs(in_depth(object, turtle)) < 0x10)
			return true;
	}
	return false;
}

static bool mc_player_down(void)
{
	for (unsigned player = 0; player < SEATS; player++)
		if (in_play(player) && OBJECT(SEAT_OBJECT(player))->routine == 4u)
			return true;
	return false;
}

static void mc_enter(uint32_t object, goon *g)
{
	OBJECT(object)->flags = 0x01u;          /* (unseen, out of the blows' reach) */
	OBJECT(object)->health_bars = 0x40u;
	OBJECT(object)->health = 0x10u;
	g->life = 8u;
	g->target = NOBODY;
	g->put = 0u;
	g->shots = 0u;                          /* (its swings and nags) */
	face(object, -1);
	mc_state(object, g, MC_HIDDEN, 0u, 0);
	OBJECT(object)->routine = MARGE;
}

/* looking for a player (and sinking away after more than three swings and nags; waiting with a player down) */
static void mc_look(uint32_t object, goon *g)
{
	OBJECT(object)->flags |= 0x02u;
	if (mc_player_down())
	{
		mc_state(object, g, MC_IDLE, 0u, 2);
		return;
	}
	if (g->shots > 3u)
	{
		effect(0x1900u, 0u);
		OBJECT(object)->flags &= (uint8_t)~0x0Eu;
		mc_state(object, g, MC_SINK, 0u, 7);
		mc_log(object, "sinks away");
		return;
	}
	mc_state(object, g, MC_LOOK, 0x40u, 2);
}

static void mc_hit(uint32_t object, goon *g)
{
	const uint32_t attacker = 0x60000u | OBJECT(object)->attacker;
	const bool by_player = is_seat_object(attacker);
	const unsigned move = (OBJECT(object)->hit & 0x7Fu) % 12u;
	const unsigned blow = g->thrown_blow ? g->thrown_blow : by_player ? player_blow(seat_of(attacker), move) : 0u;
	const unsigned takes = blow_takes(by_player, blow ? blow >> 8 : 4u);

	g->thrown_blow = 0u;
	OBJECT(object)->routine = MARGE;
	OBJECT(object)->health_bars = 0x40u;
	OBJECT(object)->health = 0x10u;
	OBJECT(object)->flags &= (uint8_t)~0x0Eu;
	g->hitter = by_player ? (uint8_t)(seat_of(attacker) + 1u) : 0u;
	g->life = (uint8_t)(g->life > takes ? g->life - takes : 0u);
	effect(0x6600u, 0xA8u);
	if (g->life == 0u)
	{
		effect(0x1000u, 0u);
		if (g->hitter && g->hitter <= 4u)
			queue_job((uint16_t)(0x400u | TABLE8(attack_hit_jobs, 3u - ((g->hitter - 1u) & 3u))));
		else if (g->hitter)
			add_point_to_score(SEAT_RECORD(g->hitter - 1u) + 6u);
		if (g->hitter)    /* (and the Japanese set's own for it: JAPANESE SCORES) */
			japanese_points(g->hitter - 1u, 3u);
		mc_state(object, g, MC_PUFF, 0u, 6);
		mc_log(object, "is beaten");
		return;
	}
	mc_state(object, g, MC_FLINCH, 0u, 5);
	mc_log(object, "is hit");
}

static void mc(uint32_t object, goon *g)
{
	if ((int16_t)OBJECT(object)->screen_x < MOD_SCREEN_LEFT && g->step != MC_PUFF)   /* (the screen gone past it) */
	{
		remove_object(object);
		return;
	}
	switch (g->step)
	{
	case MC_HIDDEN:         /* (unseen until a player comes near) */
		if (!mc_near(object, 0x30))
			break;
		OBJECT(object)->flags |= 0x80u;
		mc_state(object, g, MC_RISEN, 0x14u, 0);
		mc_log(object, "rises");
		break;
	case MC_RISEN:
	case MC_AWAY:           /* (a little cloud, or drifting unseen toward a player: stopped at a wall of the floor
	                           ahead, as there, marge_cloud_wander) */
		{
			const uint32_t x = OBJECT(object)->x, y = OBJECT(object)->y;

			OBJECT(object)->x += (uint32_t)(int32_t)OBJECT(object)->x_speed;
			OBJECT(object)->y += (uint32_t)(int32_t)OBJECT(object)->y_speed;
			if (mod_simpsons_floor_under(object) == 0xFF)
				stand_still(object);
			OBJECT(object)->x = x;
			OBJECT(object)->y = y;
		}
		move_object(object);
		if (--g->timer != 0u)
			break;
		OBJECT(object)->flags |= 0x80u;
		effect(0x0E00u, 0u);
		g->shots = 0u;
		mc_state(object, g, MC_COMING, 0u, 1);
		break;
	case MC_COMING:
		if (mc_over(g))
		{
			OBJECT(object)->flags |= 0x02u;
			mc_state(object, g, MC_WAIT, 1u, 2);
		}
		break;
	case MC_WAIT:
		if (--g->timer == 0u)
			mc_look(object, g);
		break;
	case MC_LOOK:
		if (mc_near(object, 0x40))
		{
			mc_state(object, g, MC_WIND_UP, (roll(object) & 3u) == 0u ? 1u : 0x14u, 2);
			break;
		}
		if (--g->timer == 0u)
			mc_state(object, g, MC_IDLE, 0u, 2);
		break;
	case MC_WIND_UP:
		if (--g->timer != 0u)
			break;
		effect(0x1C00u, 0u);
		if (nearest_player(object) < NOBODY)
			face(object, across(object, SEAT_OBJECT(nearest_player(object))));
		strike(object, g, 4u);
		g->lying = (uint16_t)time_of(4u);
		g->shots++;
		g->step = MC_SWING;
		break;
	case MC_SWING:
		if (mc_over(g))
		{
			OBJECT(object)->flags &= (uint8_t)~0x0Cu;
			OBJECT(object)->flags |= 0x02u;
			mc_state(object, g, MC_WAIT, 8u, 2);
		}
		break;
	case MC_IDLE:           /* (its turn by its place across and the frame count, as there) */
		if ((((int16_t)OBJECT(object)->screen_x - 0x60) & 0x78) != (int)((tmnt_board.frame << 3) & 0x78u))
			break;
		effect(0x2A01u, 0u);
		g->shots++;
		mc_state(object, g, MC_NAG, 0u, 3);
		break;
	case MC_NAG:
	case MC_FLINCH:
		if (mc_over(g))
			mc_look(object, g);
		break;
	case MC_SINK:           /* (then unseen, toward a player chosen at random) */
		if (!mc_over(g))
			break;
		{
			unsigned chosen = NOBODY, count = 0u;

			for (unsigned player = 0; player < SEATS; player++)
				if (in_play(player) && (roll(object) % ++count) == 0u)
					chosen = player;
			OBJECT(object)->flags &= (uint8_t)~0x80u;
			mc_state(object, g, MC_AWAY, 0x24u, 0);
			if (chosen < NOBODY)
			{
				const int dx = across(object, SEAT_OBJECT(chosen)), dy = in_depth(object, SEAT_OBJECT(chosen));
				const int length = abs(dx) > abs(dy) ? abs(dx) + abs(dy) / 2 : abs(dy) + abs(dx) / 2;

				if (length)
				{
					OBJECT(object)->x_speed = (int16_t)(dx * 0x60 / length);
					OBJECT(object)->y_speed = (int16_t)(dy * 0x60 / length);
				}
			}
		}
		break;
	case MC_PUFF:
		if (mc_over(g))
			remove_object(object);
		break;
	default:
		break;
	}
}

/* Dreamland's things of its list (mod/tools/build_stage.py): the flag on its school's pole (that game's prop 7: 12's
   12, waving), only seen, there until the screen has passed it */
enum { DL_FLAG };
static uint32_t dreamland_thing(const uint8_t *record, int screen_x, int depth)
{
	const uint32_t object = kt_make_of(DT_TYPE, KT_PROP, 0u, screen_x, depth, record[5], DL_FLAG);

	if (object)
		goon_of(object)->timer = 2u;
	if (object && getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "thing %u frame %llu: Dreamland's flag on its school's pole comes\n",
			(unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u), (unsigned long long)tmnt_board.frame);
	return object;
}

/* ---- Dreamland's boss ----

   That game's bosses/dreamland_boss.c and its pieces (dreamland_boss_objects.c), its list's F8 put at its place on
   the map (mod/tools/build_stage.py), its looks and its tables in its block (mapping.py's BA). Its places are this
   game's (its x on the screen that game's plus 20; its depth and its speeds this game's), its speeds as there.

   Unseen until the screen has stopped at the stage's end (the stage's tune fades, FD00); then it drops in from high
   up four times its size (64 00 its landing, a slam), bounces, sits 64 frames, shrinks to its own size over 128, and
   its tune begins (A5); it poses and taunts (256 frames, blows only make it flinch), and fights, in four forms,
   each with a life of 255 that ends at the players' mark (its levels by the players, 035754):
   - its first (BA): it chases the nearest player in eight legs of 1.5 a frame, shorter and shorter (0357FE), rests,
     and again; level in depth with its target it winds up 64 frames and charges across at 8 a frame for 48, a blow
     that knocks down. Hit (6600) it flashes and charges; every eighth blow knocks it high, falling as a blow, to
     bounce (88 to 8B) and get up.
   - its second (BB, after 192 frames flickering, 2000): it poses (035832, its times; 03583A, its looks) and leaps at
     the nearest player, by how far it is (03584E its speeds, 03585E its heights; 3800), landing as a blow (6400) and
     hopping; its shadow (D1's 00, this game's shadow sprite) follows it at its feet. Only while it poses and crouches can it be hit; it reels now and then.
   - its third (D0): it walks across, turning, 64 frames, and spits a ball (on its spit's marked frame, 1D00) that flies
     out (035926: its speed and time by chance), climbing, turns to home in on its target and bursts where it lands or
     when its time is up (6C00): blows of 2 bars. Every eighth blow makes it reel.
   - its last (BA again, after flickering and pulsing): it puts out its chain (a base, 21 links and a head: 03598E,
     0359A6), which sways along its paths, and creeps at the nearest player (0358C8 its times), then (6700) lashes it
     along one of three paths (0359DC, 0359E4: its wait and how long it strikes; 6700, 6A00): its head and its even
     links strike while it does, glowing. Blows make it flinch.
   Beaten (FD00) it walks to the middle, its chain pops piece by piece from its head (6C00), it bursts (98 00, 71 00)
   and flings three pieces, bounces twice (2000) and blinks out (96 00); and the stage is over. */
#define DB_TABLES 0x35754u              /* (its tables' first byte's place in that game's program) */
#define DB_BB(n) (12u + ((unsigned)(n) & 0x7Fu) - 4u)
#define DB_D0(n) (20u + ((unsigned)(n) & 0x7Fu))
enum { DB_SHADOW = 31, DB_REMAINS, DB_BALL, DB_TRAIL, DB_POP, DB_FLUNG, DB_BURST, DB_LINK_3, DB_LINK_2, DB_LINK_1, DB_SPARK };
enum { DS_HIDDEN, DS_DROP, DS_BOUNCE_IN, DS_SETTLE, DS_GROW, DS_POSE_A, DS_POSE_B, DS_TAUNT,
	DS_CHASE, DS_CHASE_RUN, DS_CHASE_REST, DS_CHASE_REST_END, DS_WIND_UP, DS_DASH,
	DS_KNOCK_RISE, DS_KNOCK_FALL, DS_KNOCK_LAND, DS_KNOCK_GET_UP,
	DS_TO2_FLASH, DS_TO2_START, DS_POSE, DS_CROUCH, DS_RISE, DS_FALL, DS_HOP, DS_REEL2,
	DS_TO3_LAND, DS_TO3_FLASH, DS_TO3_KIND, DS_TO3_START,
	DS_WALK, DS_CLOSE_IN, DS_SPIT, DS_REEL3_A, DS_REEL3_B, DS_REEL3_C,
	DS_TO4_POSE, DS_TO4_KIND, DS_TO4_START, DS_WOBBLE, DS_WOBBLE_WAIT, DS_CHAIN_OUT, DS_CHAIN_WAIT, DS_CREEP, DS_LASH,
	DS_DEFEAT_WALK, DS_DEFEAT_MIDDLE, DS_POP_CHAIN, DS_BURST, DS_RELEASE, DS_DEFEAT_BOUNCE, DS_DEFEAT_LAND, DS_VANISH };
enum { DP_CHAIN, DP_BALL, DP_TRAIL, DP_SHADOW, DP_FLUNG };     /* (its pieces, things of its block) */
#define DB_PIECES 23u                   /* (its chain's: the base, 21 links and the head) */
#define DB_HEAD 22u

static struct
{
	uint32_t object;
	bool put;
	uint8_t phase, hit_count, retarget, legs, side_flip, lash_index, flash, ba, bd, amplitude, rounds, released;
	bool keeps, charging, flicker, high;
	int16_t keep_x, keep_y;         /* (its speeds kept across a flinch) */
	unsigned walk_timer;
	uint32_t shadow;
	int32_t z, zs;                  /* (its height above its floor and its speed up, in 256ths: higher than this game's
	                                   heights go, its leaps out of the screen's top, unseen up there) */
	struct
	{
		bool on, popping, glow;
		uint32_t piece[DB_PIECES];
		int off_x[DB_PIECES], off_z[DB_PIECES];
		unsigned path, loops, state, timer, lash_time, sound_time, pop, pop_timer;
		int holder;
	} chain;
} g_db;

static void db_log(uint32_t object, const char *what)
{
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "goon %u frame %llu: Dreamland's boss %s (phase %u, life %u)\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame, what, g_db.phase, goon_of(object)->life);
}

/* a byte of its tables, by its place in that game's program */
static unsigned db_byte(uint32_t at)
{
	const unsigned own = g_block;
	unsigned value;

	g_block = DB_TYPE;
	value = DATA8(DATA32(behaviour() + 188u) + (at - DB_TABLES));
	g_block = own;
	return value;
}

/* (... of its own bank's, 0x2E000 on, by its address there) */
static unsigned db_bank(unsigned address)
{
	return 0x2E000u + address;
}

/* cosine and sine of a direction (256ths of a turn, 0 across to the right, 40 in depth further back), 128 the
   whole: that game's table of 64 (035FA3) */
static int db_cos(unsigned d)
{
	const unsigned q = d & 0x3Fu;

	switch ((d >> 6) & 3u)
	{
	case 0: return (int)db_byte(0x35FA3u + q);
	case 1: return -(int)db_byte(0x35FA3u + 0x3Fu - q);
	case 2: return -(int)db_byte(0x35FA3u + q);
	default: return (int)db_byte(0x35FA3u + 0x3Fu - q);
	}
}

static int db_sin(unsigned d)
{
	return db_cos(d - 0x40u);
}

/* the direction from one place to another (the nearest of the 256) */
static unsigned db_direction(int dx, int dy)
{
	unsigned best = 0u;
	long most = 0;

	for (unsigned d = 0; d < 256u; d++)
	{
		const long score = (long)dx * db_cos(d) + (long)dy * db_sin(d);

		if (d == 0u || score > most)
		{
			most = score;
			best = d;
		}
	}
	return best;
}

/* its speeds that way, 'speed' 32ths of a pixel a frame (that game's set_speed_by_direction) */
static void db_speed(uint32_t object, unsigned d, int speed)
{
	OBJECT(object)->x_speed = (int16_t)(db_cos(d) * speed / 16);
	OBJECT(object)->y_speed = (int16_t)(db_sin(d) * speed / 16);
}

static uint32_t db_target(uint32_t object)
{
	const unsigned seat = nearest_player(object);

	return seat < NOBODY ? SEAT_OBJECT(seat) : 0u;
}

static void db_toward(uint32_t object, int speed)
{
	const uint32_t target = db_target(object);

	if (target)
		db_speed(object, db_direction(across(object, target), in_depth(object, target)), speed);
}

static void db_face_target(uint32_t object)
{
	const uint32_t target = db_target(object);

	if (target)
		face(object, across(object, target));
}

static void db_state(uint32_t object, goon *g, unsigned state, unsigned timer, int look)
{
	if (look >= 0)
		replay(object, g, (unsigned)look);
	g->step = (uint8_t)state;
	g->timer = (uint8_t)timer;
	g->lying = (uint16_t)(look >= 0 ? time_of((unsigned)look) : 0u);
}

static bool db_over(goon *g)
{
	return g->lying == 0u || --g->lying == 0u;
}

/* its flash (that game's colour override: drawn all in the sprite palette's first row) */
static void db_flash(uint32_t object, bool on)
{
	OBJECT(object)->colour = on ? 0x00u : 0xFFu;
}

/* its blow (a slam, its charge, its knocked fall), out or in */
static void db_strike(uint32_t object, bool on)
{
	if (!on)
	{
		OBJECT(object)->flags &= (uint8_t)~0x0Cu;
		return;
	}
	OBJECT(object)->damage = 0x303u;
	OBJECT(object)->attack = (OBJECT(object)->flags & 0x40u) ? 0x80u : 0u;
	OBJECT(object)->flags &= (uint8_t)~8u;
	OBJECT(object)->flags |= 4u;
}

static void db_hittable(uint32_t object, bool on)
{
	if (on)
		OBJECT(object)->flags |= 0x02u;
	else
		OBJECT(object)->flags &= (uint8_t)~0x02u;
}

/* its height put: drawn at most 223 above its floor, unseen higher up */
static void db_height(uint32_t object)
{
	const int32_t top = 0xDF00;

	OBJECT(object)->height = (uint16_t)(((uint32_t)OBJECT(object)->floor_height << 8) + (uint32_t)(g_db.z > top ? top : g_db.z));
	OBJECT(object)->height_speed = 0;
	if (g_db.z > top)
		OBJECT(object)->flags &= (uint8_t)~0x80u;
	else if (g_db.high)
		OBJECT(object)->flags |= 0x80u;
	g_db.high = g_db.z > top;
}

/* in the air (moving as its speeds take it): that game's gravity (60 a frame, falling at most 8 a frame), or its heavy
   fall (C0, at most 16); landed or not */
static bool db_air(uint32_t object, bool heavy)
{
	bool landed = false;

	move_object_blocked(object);
	g_db.z += g_db.zs;
	g_db.zs -= heavy ? 0xC0 : 0x60;
	if (g_db.zs < (heavy ? -0x1000 : -0x800))
		g_db.zs = heavy ? -0x1000 : -0x800;
	if (g_db.z <= 0 && g_db.zs < 0)
	{
		g_db.z = 0;
		g_db.zs = 0;
		landed = true;
	}
	db_height(object);
	return landed;
}

/* a wall of the stage's floor where its speeds take it (across, in depth, or both) */
static bool db_wall(uint32_t object, bool across_too, bool deep_too)
{
	const uint32_t x = OBJECT(object)->x, y = OBJECT(object)->y;
	int cell;

	if (across_too)
		OBJECT(object)->x += (uint32_t)(int32_t)OBJECT(object)->x_speed;
	if (deep_too)
		OBJECT(object)->y += (uint32_t)(int32_t)OBJECT(object)->y_speed;
	cell = mod_simpsons_floor_under(object);
	OBJECT(object)->x = x;
	OBJECT(object)->y = y;
	return cell == 0xFF;
}

/* turned back at the stage's walls, as there (bounce_off_edges): its speeds only, never put out of a wall */
static void db_bounce(uint32_t object)
{
	if (!db_wall(object, true, true))
	{
		g_db.ba = g_db.bd = 0u;
		return;
	}
	if (g_db.bd == 0u && db_wall(object, false, true))
	{
		g_db.side_flip ^= 0x80u;
		g_db.bd++;
		OBJECT(object)->y_speed = (int16_t)-OBJECT(object)->y_speed;
	}
	if (g_db.ba != 0u)
		return;
	if (!db_wall(object, true, false))
	{
		if (g_db.bd == 0u)
		{
			OBJECT(object)->x_speed = (int16_t)-OBJECT(object)->x_speed;
			OBJECT(object)->y_speed = (int16_t)-OBJECT(object)->y_speed;
		}
		return;
	}
	g_db.side_flip ^= 0x80u;
	g_db.ba++;
	OBJECT(object)->x_speed = (int16_t)-OBJECT(object)->x_speed;
}

/* a piece of it (a thing of its block) at a place on the screen, its depth and height */
static void db_place(uint32_t object, int screen_x, int depth, int height)
{
	OBJECT(object)->x = (uint32_t)((spawn_x & ~0xFFu) + (uint32_t)((screen_x - 0x1A0) * 256));
	OBJECT(object)->y = (uint32_t)((spawn_y & ~0xFFu) + (uint32_t)((depth - 0x100) * 256));
	OBJECT(object)->height = (uint16_t)((height < 0 ? 0 : height > 255 ? 255 : height) << 8);
}

static uint32_t db_piece(unsigned which, unsigned param, int screen_x, int depth, int height, unsigned look)
{
	const uint32_t object = kt_make_of(DB_TYPE, which, param, screen_x, depth, (unsigned)(height < 0 ? 0 : height > 255 ? 255 : height),
		look - 1u);

	if (object)
		OBJECT(object)->flags = 0x81u;
	return object;
}

/* ---- its chain ---- */

/* the next step of its head's path (a direction from straight up toward the way the boss faces, and a length in
   half pixels; FF FF its end: round again as many times as it says, then the next path) */
static void db_path_step(uint32_t boss, int *dx, int *dz)
{
	unsigned d = db_byte(g_db.chain.path), length = db_byte(g_db.chain.path + 1u);

	if (d == 0xFFu && length == 0xFFu)
	{
		const uint32_t after = g_db.chain.path + 2u;
		unsigned next;

		if (g_db.chain.loops-- != 1u)
			next = db_byte(after) << 8 | db_byte(after + 1u);
		else
		{
			g_db.chain.loops = db_byte(after + 4u);
			next = db_byte(after + 2u) << 8 | db_byte(after + 3u);
		}
		g_db.chain.path = db_bank(next);
		d = db_byte(g_db.chain.path);
		length = db_byte(g_db.chain.path + 1u);
	}
	g_db.chain.path += 2u;
	d = (OBJECT(boss)->flags & 0x40u) ? 0x40u + d : 0x40u - d;
	*dx = db_cos(d) * (int)length / 256;
	*dz = db_sin(d) * (int)length / 256;
}

/* its link's look and whether it strikes with the head (that game's parameters: even ones do) */
static unsigned db_link_look(unsigned index)
{
	const unsigned param = db_byte(0x3598Eu + index) & 0x7Fu;
	const unsigned look = db_byte(0x359A6u + 2u * param);

	return index == DB_HEAD ? DB_LINK_1 : look == 0x89u ? DB_LINK_3 : look == 0x8Bu ? DB_LINK_2 : DB_LINK_1;
}

static bool db_link_strikes(unsigned index)
{
	return (db_byte(0x3598Eu + index) & 0x80u) == 0u;
}

static void db_chain_out(uint32_t boss)
{
	memset(&g_db.chain, 0, sizeof(g_db.chain));
	g_db.chain.on = true;
	g_db.chain.path = db_bank(0x79F3u);
	g_db.chain.loops = 2u;
	for (unsigned index = 1; index < DB_PIECES; index++)
		g_db.chain.piece[index] = db_piece(DP_CHAIN, index, (int16_t)OBJECT(boss)->screen_x, (int16_t)OBJECT(boss)->screen_y,
			OBJECT(boss)->height_whole + 0x30, db_link_look(index));
	db_log(boss, "puts out its chain");
}

/* a lash: one of its three paths by turns (0359DC), its wait before it strikes and how long (0359E4) */
static void db_lash(void)
{
	const unsigned n = db_byte(0x359DCu + ((--g_db.lash_index) & 7u)), start = 0x359E4u + 4u * n;

	g_db.chain.loops = 1u;
	g_db.chain.path = db_bank(db_byte(start) << 8 | db_byte(start + 1u));
	g_db.chain.timer = db_byte(start + 2u);
	g_db.chain.lash_time = db_byte(start + 3u);
	g_db.chain.sound_time = db_byte(0x359F0u + n);
	g_db.chain.state = 1u;
}

/* each frame: its head's path, each link where the one before it was put (the base's offsets going down the chain a
   piece a frame, as a whip), the base at the boss's side, the lash's blow and glow; or popping, from the head back */
static void db_chain(uint32_t boss)
{
	int x, depth, z, dx = 0, dz = 0;

	if (!g_db.chain.on)
		return;
	if (g_db.chain.popping)
	{
		if (g_db.chain.pop_timer == 0u || --g_db.chain.pop_timer == 0u)
		{
			if (g_db.chain.pop == 0u)
			{
				g_db.chain.on = false;
				return;
			}
			if (g_db.chain.pop < DB_PIECES && g_db.chain.piece[g_db.chain.pop])
				remove_object(g_db.chain.piece[g_db.chain.pop]);
			g_db.chain.piece[g_db.chain.pop] = 0u;
			g_db.chain.pop--;
			if (g_db.chain.pop > 0u && g_db.chain.piece[g_db.chain.pop])
			{
				effect(0x6C00u, 0u);
				kt_strikes(g_db.chain.piece[g_db.chain.pop], false, 0u);
				kt_look(g_db.chain.piece[g_db.chain.pop], DB_POP - 1u);
			}
			g_db.chain.pop_timer = 4u;
		}
		return;
	}
	switch (g_db.chain.state)
	{
	case 1:         /* (its lash's wait) */
		if (--g_db.chain.timer == 0u)
		{
			g_db.chain.glow = true;
			effect(0x6700u, 0u);
			g_db.chain.state = 2u;
		}
		break;
	case 2:         /* (striking) */
		if (g_db.chain.lash_time == g_db.chain.sound_time)
			effect(0x6A00u, 0u);
		if (--g_db.chain.lash_time == 0u)
		{
			g_db.chain.glow = false;
			g_db.chain.state = 0u;
		}
		break;
	default:
		break;
	}
	db_path_step(boss, &dx, &dz);
	for (unsigned index = DB_PIECES - 1u; index > 0u; index--)
	{
		g_db.chain.off_x[index] = g_db.chain.off_x[index - 1u];
		g_db.chain.off_z[index] = g_db.chain.off_z[index - 1u];
	}
	g_db.chain.off_x[0] = dx;
	g_db.chain.off_z[0] = dz;
	if ((OBJECT(boss)->flags & 0x40u) == 0u ? g_db.chain.holder > -16 : g_db.chain.holder < 15)
		g_db.chain.holder += (OBJECT(boss)->flags & 0x40u) == 0u ? -1 : 1;
	x = (int16_t)OBJECT(boss)->screen_x + g_db.chain.holder;
	depth = (int16_t)OBJECT(boss)->screen_y;
	z = OBJECT(boss)->height_whole + 0x30;
	for (unsigned index = 1; index < DB_PIECES; index++)
	{
		const uint32_t piece = g_db.chain.piece[index];

		x += g_db.chain.off_x[index - 1u];
		z += g_db.chain.off_z[index - 1u];
		depth += 2;
		if (!piece)
			continue;
		db_place(piece, x, depth, z);
		kt_strikes(piece, g_db.chain.glow && db_link_strikes(index), 1u);
		OBJECT(piece)->colour = g_db.chain.glow || OBJECT(boss)->colour == 0x00u ? 0x00u : 0xFFu;   /* (its glow and
		                                   its flash: that game's colour 3, which there shows the links' own pens in
		                                   the first row's light blue) */
	}
}

static void db_chain_pop(void)
{
	g_db.chain.popping = true;
	g_db.chain.pop = DB_PIECES;
	g_db.chain.pop_timer = 1u;
	g_db.chain.glow = false;
}

/* ---- the boss ---- */

static void db_enter(uint32_t object, goon *g)
{
	if (getenv("TMNT_NO_BOSS"))     /* (for tests: none) */
	{
		remove_object(object);
		return;
	}
	memset(&g_db, 0, sizeof(g_db));
	g_db.object = object;
	g_db.put = true;
	g_db.ba = g_db.bd = 4u;
	OBJECT(object)->flags = 0x01u;          /* (unseen, out of the blows' reach) */
	OBJECT(object)->health_bars = 0x40u;
	OBJECT(object)->health = 0x10u;
	g->life = 0xFFu;
	g->target = NOBODY;
	g->put = 0u;
	face(object, -1);
	mod_boss_reset();
	effect(0x6700u, 0u);
	db_state(object, g, DS_HIDDEN, 0u, -1);
	OBJECT(object)->routine = DREAM;
	db_log(object, "waits");
}

/* a form's start: its life whole again */
static void db_form(uint32_t object, goon *g, unsigned phase, unsigned state, int look)
{
	g_db.phase = (uint8_t)phase;
	g->life = 0xFFu;
	g_db.flicker = false;
	db_flash(object, false);
	db_hittable(object, true);
	db_strike(object, false);
	stand_still(object);
	db_state(object, g, state, 0u, look);
	db_log(object, "takes its next form");
}

/* the players' mark for its form, by the players (its levels, 035754: rows of 5, by the players 1 to 4) */
static unsigned db_level(void)
{
	static const uint32_t k_rows[5] = { 0x35754u, 0x35754u, 0x35759u, 0x3575Eu, 0x35763u };
	const unsigned count = players() > 4u ? 4u : players();

	return db_byte(k_rows[g_db.phase < 5u ? g_db.phase : 0u] + count);
}

static void db_change(uint32_t object, goon *g, unsigned state, unsigned timer, int look)
{
	g_db.phase = 0u;
	stand_still(object);
	db_strike(object, false);
	db_hittable(object, true);
	g_db.flicker = true;
	db_state(object, g, state, timer, look);
}

static void db_chase(uint32_t object, goon *g)
{
	db_flash(object, false);
	db_hittable(object, true);
	replay(object, g, 6u);
	g_db.legs = 8u;
	g->step = DS_CHASE;
	g->timer = 1u;
}

static void db_charge(uint32_t object, goon *g)
{
	db_hittable(object, true);
	stand_still(object);
	g_db.charging = true;
	db_state(object, g, DS_WIND_UP, 0x40u, 6);
}

static void db_walk(uint32_t object, goon *g)
{
	db_flash(object, false);
	db_hittable(object, true);
	replay(object, g, DB_D0(0x86));
	g->lying = (uint16_t)time_of(DB_D0(0x86));
	g_db.side_flip ^= 0x80u;
	g_db.walk_timer = 0xFFu;
	g->step = DS_WALK;
}

static void db_spit(uint32_t object, goon *g)
{
	db_flash(object, false);
	db_hittable(object, true);
	stand_still(object);
	db_face_target(object);
	db_state(object, g, DS_SPIT, 0u, DB_D0(0x87));
	g->timer = 27u;         /* (its ball on its spit's marked frame) */
}

static void db_next_pose(uint32_t object, goon *g)
{
	unsigned i, time;

	db_flash(object, false);
	db_hittable(object, true);
	g_db.keeps = (--g_db.hit_count & 3u) != 0u;
	i = (--g_db.retarget) & 7u;
	time = db_byte(0x35832u + i);
	if (time == 0xFFu)
	{
		stand_still(object);
		db_face_target(object);
		db_state(object, g, DS_CROUCH, 0u, DB_BB(0x8B));
		return;
	}
	db_state(object, g, DS_POSE, time, DB_BB(db_byte(0x3583Au + i)));
}

static void db_creep(uint32_t object, goon *g)
{
	db_flash(object, false);
	db_hittable(object, true);
	db_toward(object, 0x20);
	g->step = DS_CREEP;
	g->lying = db_byte(0x358C8u + ((--g_db.hit_count) & 0x0Fu));
}

static void db_defeat(uint32_t object, goon *g)
{
	g->life = 0u;
	db_flash(object, false);
	db_hittable(object, false);
	db_strike(object, false);
	mod_music(0u);
	effect(0xFD00u, 0u);
	if (g_db.chain.on && !g_db.chain.popping)
	{
		g_db.chain.path = db_bank(0x7D72u);
		g_db.chain.loops = 0xFFu;
		g_db.chain.state = 0u;
		g_db.chain.glow = false;
	}
	if (g->hitter && g->hitter <= 4u)
		queue_job((uint16_t)(0x400u | TABLE8(attack_hit_jobs, 3u - ((g->hitter - 1u) & 3u))));
	else if (g->hitter)
		add_point_to_score(SEAT_RECORD(g->hitter - 1u) + 6u);
	stand_still(object);
	g_db.zs = 0;
	OBJECT(object)->x_speed = (int16_t)OBJECT(object)->screen_x >= 0xE0 + 0x20 ? -0x100 : 0x100;
	g->step = DS_DEFEAT_WALK;
	db_log(object, "is beaten");
}

static void db_hit(uint32_t object, goon *g)
{
	const uint32_t attacker = 0x60000u | OBJECT(object)->attacker;
	const bool by_player = is_seat_object(attacker);
	const unsigned move = (OBJECT(object)->hit & 0x7Fu) % 12u;
	const unsigned blow = g->thrown_blow ? g->thrown_blow : by_player ? player_blow(seat_of(attacker), move) : 0u;
	const unsigned takes = blow_takes(by_player, blow ? blow >> 8 : 4u);

	g->thrown_blow = 0u;
	OBJECT(object)->routine = DREAM;
	OBJECT(object)->health_bars = 0x40u;
	OBJECT(object)->health = 0x10u;
	OBJECT(object)->flags &= (uint8_t)~0x0Eu;
	g->hitter = by_player ? (uint8_t)(seat_of(attacker) + 1u) : 0u;
	g->life = (uint8_t)(g->life > takes ? g->life - takes : 0u);
	effect(0x6600u, 0xA8u);
	db_flash(object, true);
	if (g_db.phase != 0u && g->life <= db_level())
	{
		db_flash(object, false);
		switch (g_db.phase)
		{
		case 1:         /* (to its second form) */
			db_change(object, g, DS_TO2_FLASH, 0x80u, 1);
			break;
		case 2:         /* (to its third: down to its floor first) */
			effect(0x6600u, 0u);
			db_change(object, g, DS_TO3_LAND, 0u, -1);
			break;
		case 3:         /* (to its last) */
			db_change(object, g, DS_TO4_POSE, 0x80u, DB_D0(0x83));
			break;
		default:
			db_defeat(object, g);
			break;
		}
		db_log(object, "is worn down");
		return;
	}
	db_log(object, "is hit");
	switch (g_db.phase)
	{
	case 1:
		if (g->step >= DS_KNOCK_RISE && g->step <= DS_KNOCK_GET_UP)
			break;
		/* (knocked high, falling as a blow: every eighth hit, the Japanese set's every fourth) */
		if ((--g_db.hit_count & (JAPANESE(BOSSES) ? 3u : 7u)) == 0u)
		{
			db_flash(object, false);
			OBJECT(object)->x_speed = (int16_t)(db_target(object) && across(object, db_target(object)) < 0 ? -0x100 : 0x100);
			OBJECT(object)->y_speed = 0;
			g_db.zs = 0x0D00;
			db_state(object, g, DS_KNOCK_RISE, 0u, 5);
			return;
		}
		g_db.flash = 8u;
		if (!g_db.charging)     /* (then it charges) */
			db_charge(object, g);
		db_hittable(object, false);
		return;
	case 2:
		stand_still(object);
		if (!g_db.keeps)
		{
			db_flash(object, false);
			db_state(object, g, DS_REEL2, 0u, DB_BB(0x89));
			return;
		}
		g_db.flash = 8u;
		return;
	case 3:
		if (g->step >= DS_REEL3_A && g->step <= DS_REEL3_C)
			break;
		stand_still(object);
		if ((--g_db.hit_count & 7u) == 0u)
		{
			db_state(object, g, DS_REEL3_A, 0u, DB_D0(0x83));
			return;
		}
		g_db.flash = 8u;
		if (g->step != DS_SPIT)
			db_spit(object, g);
		db_hittable(object, false);
		return;
	default:        /* (its entrance, its changes and its last form: a flinch, and on) */
		g_db.flash = 8u;
		return;
	}
	g_db.flash = 8u;
}

static void db_spit_ball(uint32_t object)
{
	const bool left = (OBJECT(object)->flags & 0x40u) != 0u;
	const unsigned launch = roll(object) & 3u;
	const uint32_t ball = db_piece(DP_BALL, 0u, (int16_t)OBJECT(object)->screen_x + (left ? -0x2C : 0x2C),
		(int16_t)OBJECT(object)->screen_y + 2, OBJECT(object)->height_whole + 0x50, DB_BALL);
	goon *b;

	if (!ball)
		return;
	b = goon_of(ball);
	OBJECT(ball)->flags = 0x83u;
	OBJECT(ball)->x_speed = (int16_t)(db_byte(0x35926u + 2u * launch) << 8);
	if (left)
		OBJECT(ball)->x_speed = (int16_t)-OBJECT(ball)->x_speed;
	face(ball, OBJECT(ball)->x_speed);
	b->timer = (uint8_t)db_byte(0x35927u + 2u * launch);
	b->sweep_way = left ? 0x80u : 0u;      /* (its heading) */
	b->step = 0u;
	kt_strikes(ball, true, 2u);
	effect(0x1D00u, 0u);
}

static void db(uint32_t object, goon *g)
{
	const uint32_t target = db_target(object);

	if (g_db.flash != 0u && --g_db.flash == 0u)
	{
		db_flash(object, false);
		if (g->step != DS_HIDDEN && g->step < DS_DEFEAT_WALK && g->step != DS_REEL2
			&& !(g->step >= DS_REEL3_A && g->step <= DS_REEL3_C) && !(g->step >= DS_RISE && g->step <= DS_HOP))
			db_hittable(object, true);
	}
	if (g_db.flicker)
		db_flash(object, (tmnt_board.frame & 1u) != 0u);
	if (g_db.shadow)                /* (its second form's shadow at its feet, a frame behind it, as there; gone as its
	                                   third form comes) */
	{
		if (g->step == DS_TO3_LAND || g->step >= DS_DEFEAT_WALK)
		{
			remove_object(g_db.shadow);
			g_db.shadow = 0u;
		}
		else
			db_place(g_db.shadow, (int16_t)OBJECT(object)->screen_x, (int16_t)OBJECT(object)->screen_y + 1, OBJECT(object)->floor_height);
	}
	switch (g->step)
	{
	/* its entrance */
	case DS_HIDDEN:         /* (until the screen has stopped at the stage's end) */
		if (mod_simpsons_camera_x() < mod_simpsons_camera_most() - 1)
			break;
		mod_music(0u);
		effect(0xFD00u, 0u);
		OBJECT(object)->flags |= 0x80u;
		OBJECT(object)->x += (uint32_t)((0x140 - (int16_t)OBJECT(object)->screen_x) * 256);
		g_db.z = 0x16000;
		g_db.zs = 0;
		g_db.high = false;
		db_height(object);
		g->zoom = 0x10u;
		face(object, -1);
		db_state(object, g, DS_DROP, 0u, 0);
		db_log(object, "drops in");
		break;
	case DS_DROP:
		db_strike(object, false);
		if (db_air(object, true))
		{
			db_strike(object, true);        /* (its landing a slam) */
			g_db.zs = 0x200;
			effect(0x6400u, 0u);
			g->step = DS_BOUNCE_IN;
		}
		break;
	case DS_BOUNCE_IN:
		db_strike(object, false);
		if (db_air(object, false))
			db_state(object, g, DS_SETTLE, 0x40u, -1);
		break;
	case DS_SETTLE:
		if (--g->timer == 0u)
		{
			g->step = DS_GROW;
			g->lying = 0x80u;
		}
		break;
	case DS_GROW:           /* (to its own size; then its tune) */
		if (g->zoom < 0x3Fu)
			g->zoom++;
		if (--g->lying == 0u)
		{
			g->zoom = 0u;
			db_hittable(object, true);
			mod_music(0xA500u);
			db_state(object, g, DS_POSE_A, 0u, 1);
			db_log(object, "is at its size");
		}
		break;
	case DS_POSE_A:
		if (db_over(g))
			db_state(object, g, DS_POSE_B, 0x40u, 2);
		break;
	case DS_POSE_B:
		if (--g->timer == 0u)
			db_state(object, g, DS_TAUNT, 0x80u, 3);
		break;
	case DS_TAUNT:
		if (--g->timer == 0u)
		{
			db_form(object, g, 1u, DS_CHASE, 6);
			db_chase(object, g);
		}
		break;
	/* its first form */
	case DS_CHASE:          /* (a leg toward the nearest player) */
		if (target && abs(in_depth(object, target)) >= 4)
			db_toward(object, 0x30);
		else
			stand_still(object);
		if (target)
			face(object, across(object, target));
		if (--g_db.legs == 0u)
		{
			g->step = DS_CHASE_REST;
			break;
		}
		g->timer = (uint8_t)db_byte(0x357FEu + g_db.legs);
		g->step = DS_CHASE_RUN;
		move_object(object);
		db_bounce(object);
		break;
	case DS_CHASE_RUN:
		move_object(object);
		db_bounce(object);
		if (--g->timer == 0u)
			g->step = DS_CHASE;
		if (target && abs(in_depth(object, target)) < 4)
			db_charge(object, g);
		break;
	case DS_CHASE_REST:     /* (at its run's end, it stops) */
		move_object(object);
		db_bounce(object);
		if (over(object, g))
		{
			stand_still(object);
			db_state(object, g, DS_CHASE_REST_END, 0x40u, 2);
		}
		if (target && abs(in_depth(object, target)) < 4)
			db_charge(object, g);
		break;
	case DS_CHASE_REST_END:
		if (--g->timer == 0u)
			db_chase(object, g);
		else if (target && abs(in_depth(object, target)) < 4)
			db_charge(object, g);
		break;
	case DS_WIND_UP:
		if (--g->timer != 0u)
			break;
		OBJECT(object)->x_speed = (int16_t)(target && across(object, target) < 0 ? -0x800 : 0x800);
		face(object, OBJECT(object)->x_speed);
		db_strike(object, true);
		g->timer = 0x30u;
		g->step = DS_DASH;
		break;
	case DS_DASH:
		move_object(object);
		db_bounce(object);
		face(object, OBJECT(object)->x_speed);
		if (--g->timer == 0u)
		{
			db_strike(object, false);
			stand_still(object);
			g_db.charging = false;
			db_chase(object, g);
		}
		break;
	case DS_KNOCK_RISE:
		db_bounce(object);
		db_air(object, false);
		if (g_db.zs < 0)
		{
			db_hittable(object, false);
			db_strike(object, true);
			g->step = DS_KNOCK_FALL;
		}
		break;
	case DS_KNOCK_FALL:
		db_bounce(object);
		if (db_air(object, true))
		{
			db_strike(object, false);
			stand_still(object);
			g_db.zs = 0x400;
			effect(0x6400u, 0u);
			db_state(object, g, DS_KNOCK_LAND, 0u, 8 + (int)((--g_db.retarget) & 3u));
		}
		break;
	case DS_KNOCK_LAND:
		if (db_air(object, true))
		{
			effect(0x6400u, 0u);
			g->timer = 0x20u;
			g->step = DS_KNOCK_GET_UP;
		}
		break;
	case DS_KNOCK_GET_UP:
		if (--g->timer == 0u)
		{
			g_db.charging = false;
			db_chase(object, g);
		}
		break;
	/* to its second form */
	case DS_TO2_FLASH:
		if (--g->timer != 0u)
			break;
		effect(0x2000u, 0u);
		replay(object, g, DB_BB(0x84));
		db_hittable(object, false);
		g_db.shadow = db_piece(DP_SHADOW, 0u, (int16_t)OBJECT(object)->screen_x, (int16_t)OBJECT(object)->screen_y + 1,
			OBJECT(object)->floor_height, DB_SHADOW);
		g->timer = 0x40u;
		g->step = DS_TO2_START;
		break;
	case DS_TO2_START:
		if (--g->timer == 0u)
		{
			db_form(object, g, 2u, DS_POSE, -1);
			db_next_pose(object, g);
		}
		break;
	/* its second form */
	case DS_POSE:
		if (target)
			face(object, across(object, target));
		if (--g->timer == 0u)
		{
			stand_still(object);
			db_face_target(object);
			db_state(object, g, DS_CROUCH, 0u, DB_BB(0x8B));
		}
		break;
	case DS_CROUCH:         /* (then its leap, by how far its target is) */
		if (!db_over(g))
			break;
		{
			const unsigned d = target ? ((unsigned)abs(across(object, target)) >> 4) & 0x0Fu : 0u;

			effect(0x3800u, 0u);
			if (target)
				db_speed(object, db_direction(across(object, target), in_depth(object, target)), (int)db_byte(0x3584Eu + d));
			g_db.zs = (int32_t)(db_byte(0x3585Eu + d) << 8);
			db_face_target(object);
			db_hittable(object, false);
			g->step = DS_RISE;
		}
		break;
	case DS_RISE:
	case DS_FALL:
		db_bounce(object);
		if (db_air(object, g->step == DS_FALL))
		{
			db_strike(object, true);        /* (its landing a slam, and a hop) */
			effect(0x6400u, 0u);
			replay(object, g, DB_BB(0x84));
			g_db.zs = 0x400;
			g->step = DS_HOP;
			g->timer = 1u;
			break;
		}
		if (g->step == DS_RISE && g_db.zs < 0)
			g->step = DS_FALL;
		break;
	case DS_HOP:
		if (g->timer != 0u && --g->timer == 0u)
			db_strike(object, false);
		db_bounce(object);
		if (db_air(object, false))
		{
			db_strike(object, false);
			stand_still(object);
			db_next_pose(object, g);
		}
		break;
	case DS_REEL2:
		if (db_over(g))
			db_next_pose(object, g);
		break;
	/* to its third form */
	case DS_TO3_LAND:
		if (db_air(object, false))
		{
			stand_still(object);
			db_state(object, g, DS_TO3_FLASH, 0x80u, DB_BB(0x85));
		}
		break;
	case DS_TO3_FLASH:
		if (--g->timer == 0u)
			db_state(object, g, DS_TO3_KIND, 0x40u, 1);
		break;
	case DS_TO3_KIND:
		if (--g->timer == 0u)
			db_state(object, g, DS_TO3_START, 0x40u, DB_D0(0x85));
		break;
	case DS_TO3_START:
		if (--g->timer == 0u)
		{
			db_form(object, g, 3u, DS_WALK, -1);
			db_walk(object, g);
		}
		break;
	/* its third form */
	case DS_WALK:           /* (across, the way it is turned; then level with its target in depth, closing in) */
	case DS_CLOSE_IN:
		if (target)
		{
			const int dx = across(object, target), dy = in_depth(object, target);

			if (g->step == DS_WALK)
			{
				OBJECT(object)->y_speed = 0;
				OBJECT(object)->x_speed = (int16_t)(g_db.side_flip ? -0x100 : 0x100);
				if (abs(dx) >= 0x100 && ((g_db.side_flip != 0u) != (dx < 0)))
				{
					OBJECT(object)->x_speed = 0;
					OBJECT(object)->y_speed = (int16_t)(dy < 0 ? -0x100 : 0x100);
				}
				if (abs(dy) < 3)
					g->step = DS_CLOSE_IN;
			}
			else
			{
				OBJECT(object)->y_speed = 0;
				OBJECT(object)->x_speed = (int16_t)(abs(dx) >= 0xE0 ? (dx < 0 ? -0x100 : 0x100) : 0);
				if (abs(dy) >= 3)
					g->step = DS_WALK;
			}
			face(object, dx);
		}
		if (--g_db.walk_timer == 0u)
		{
			g_db.side_flip ^= 0x80u;
			g_db.walk_timer = 0xFFu;
		}
		move_object(object);
		db_bounce(object);
		if (db_over(g))
			db_spit(object, g);
		break;
	case DS_SPIT:
		if (g->timer != 0u && --g->timer == 0u)
			db_spit_ball(object);
		if (db_over(g))
			db_walk(object, g);
		break;
	case DS_REEL3_A:
		if (db_over(g))
			db_state(object, g, DS_REEL3_B, 0u, DB_D0(0x84));
		break;
	case DS_REEL3_B:
		if (db_over(g))
			db_state(object, g, DS_REEL3_C, 0u, DB_D0(db_byte(0x358A0u + ((--g_db.retarget) & 3u))));
		break;
	case DS_REEL3_C:
		if (db_over(g))
			db_walk(object, g);
		break;
	/* to its last form */
	case DS_TO4_POSE:
		if (--g->timer == 0u)
			db_state(object, g, DS_TO4_KIND, 0x40u, DB_D0(0x8A));
		break;
	case DS_TO4_KIND:
		if (--g->timer == 0u)
			db_state(object, g, DS_TO4_START, 0x40u, 1);
		break;
	case DS_TO4_START:
		if (--g->timer == 0u)
		{
			g_db.flicker = false;
			db_flash(object, false);
			replay(object, g, 2u);
			g_db.amplitude = 4u;
			g_db.rounds = 4u;
			g->timer = 8u;
			g->step = DS_WOBBLE;
		}
		break;
	case DS_WOBBLE:         /* (pulsing, as there: its zoom up and down more by its amount 2 frames, less 2, then
	                           across the same; 4 rounds of its amounts 4, 3, 2 and 1) */
		{
			const unsigned sub = (8u - g->timer) / 2u;

			if (g->zoom == 0u)
				g->zoom = 0x40u;
			if (g->zoom_y == 0u)
				g->zoom_y = 0x40u;
			if (sub == 0u)
				g->zoom_y = (uint8_t)(g->zoom_y + g_db.amplitude);
			else if (sub == 1u)
				g->zoom_y = (uint8_t)(g->zoom_y - g_db.amplitude);
			else if (sub == 2u)
				g->zoom = (uint8_t)(g->zoom + g_db.amplitude);
			else
				g->zoom = (uint8_t)(g->zoom - g_db.amplitude);
		}
		if (--g->timer != 0u)
			break;
		g->timer = 8u;
		if (--g_db.amplitude != 0u)
			break;
		g_db.amplitude = 4u;
		if (--g_db.rounds == 0u)
		{
			g->zoom = 0u;
			g->zoom_y = 0u;
			g->lying = 0x80u;
			g->step = DS_WOBBLE_WAIT;
		}
		break;
	case DS_WOBBLE_WAIT:
		if (--g->lying == 0u)
		{
			db_chain_out(object);
			g->lying = 0x80u;
			g->step = DS_CHAIN_WAIT;
		}
		break;
	case DS_CHAIN_WAIT:
		if (--g->lying == 0u)
		{
			db_form(object, g, 4u, DS_CREEP, 2);
			db_creep(object, g);
		}
		break;
	/* its last form */
	case DS_CREEP:
		move_object(object);
		db_bounce(object);
		if (db_over(g))
		{
			effect(0x6700u, 0u);
			stand_still(object);
			db_face_target(object);
			db_lash();
			g->lying = 0x80u;
			g->step = DS_LASH;
		}
		break;
	case DS_LASH:
		if (db_over(g))
			db_creep(object, g);
		break;
	/* beaten */
	case DS_DEFEAT_WALK:
		move_object(object);
		db_bounce(object);
		if ((int16_t)OBJECT(object)->screen_x >= 0xC0 + 0x20 && (int16_t)OBJECT(object)->screen_x <= 0xFF + 0x20)
		{
			stand_still(object);
			db_state(object, g, DS_DEFEAT_MIDDLE, 0x40u, 1);
		}
		break;
	case DS_DEFEAT_MIDDLE:
		if (--g->timer == 0u)
		{
			if (g_db.chain.on)
				db_chain_pop();
			g->lying = 0x80u;
			g->step = DS_POP_CHAIN;
		}
		break;
	case DS_POP_CHAIN:
		if (--g->lying != 0u)
			break;
		mod_music(0x9800u);
		effect(0x7100u, 0u);
		g_db.z = 0x4000;
		g_db.zs = 0;
		db_height(object);
		replay(object, g, DB_BURST);
		g_db.released = 0u;
		g->lying = 0x80u;
		g->step = DS_RELEASE;
		break;
	case DS_RELEASE:        /* (three pieces flung, 32 frames apart) */
		if (g->lying == 0x80u || g->lying == 0x60u || g->lying == 0x40u)
		{
			static const int16_t k_flings[4][2] = { { 0x100, 0x40 }, { -0x100, 0x100 }, { 0x80, -0x80 }, { -0x80, 0x40 } };
			const unsigned which = 3u - g_db.released++;
			const uint32_t piece = db_piece(DP_FLUNG, which, (int16_t)OBJECT(object)->screen_x, (int16_t)OBJECT(object)->screen_y,
				OBJECT(object)->height_whole + 0x40, DB_FLUNG);

			if (piece)
			{
				OBJECT(piece)->x_speed = k_flings[which][0];
				OBJECT(piece)->height_speed = k_flings[which][1];
				goon_of(piece)->zoom = 0x60u;
				goon_of(piece)->timer = 0x40u;
			}
		}
		if (--g->lying != 0u)
			break;
		replay(object, g, DB_REMAINS);
		g_db.zs = 0x400;
		g->step = DS_DEFEAT_BOUNCE;
		break;
	case DS_DEFEAT_BOUNCE:
		if (db_air(object, false))
		{
			effect(0x2000u, 0u);
			g_db.zs = 0x400;
			g->step = DS_DEFEAT_LAND;
		}
		break;
	case DS_DEFEAT_LAND:
		if (db_air(object, false))
		{
			effect(0x2000u, 0u);
			g->lying = 0x80u;
			g->step = DS_VANISH;
		}
		break;
	case DS_VANISH:         /* (blinking out; then the stage is over) */
		if (g->lying < 0x40u)
			OBJECT(object)->flags ^= 0x80u;
		if (g->lying == 0x41u)
			mod_music(0x9600u);
		if (--g->lying != 0u)
			break;
		db_log(object, "is gone");
		mod_simpsons_stage_won();
		remove_object(object);
		g_db.object = 0u;
		break;
	default:
		break;
	}
	db_chain(object);
}

/* its pieces of their own: the ball it spits (flying out, climbing; then turning to home in on its target; then
   down, rolling, and bursting at its time's end, on a wall below it, or touching a player or hit), its trail, the
   pieces flung at its burst (growing as they come at the viewer, 64 frames) */
static void db_piece_run(uint32_t object, goon *t)
{
	switch (t->variant)
	{
	case DP_BALL:
		{
			const unsigned seat = nearest_player(object);
			const uint32_t target = seat < NOBODY ? SEAT_OBJECT(seat) : 0u;

			if (t->step >= 4u)              /* (bursting: its spark's frames, its blow out one frame) */
			{
				if (t->step == 4u)
				{
					kt_strikes(object, false, 0u);
					t->step = 5u;
				}
				if (t->stay == 0u || --t->stay == 0u)
					kt_gone(object, t);
				break;
			}
			if (kt_hit(object) || kt_toucher(object, 0, 10, 6, 6, -8, 8, 1) < NOBODY || (t->step == 3u && t->timer == 0u)
				|| (t->step == 3u && !in_air(object) && mod_simpsons_floor_under(object) == 0xFF))
			{
				stand_still(object);
				OBJECT(object)->height_speed = 0;
				effect(0x6C00u, 0u);
				kt_look(object, DB_SPARK - 1u);
				kt_strikes(object, true, 2u);
				t->stay = (uint16_t)time_of(DB_SPARK);
				t->step = 4u;
				break;
			}
			if ((t->timer & 1u) == 0u)      /* (its trail, every other frame) */
				db_piece(DP_TRAIL, 0u, (int16_t)OBJECT(object)->screen_x + ((OBJECT(object)->flags & 0x40u) ? 16 : -16),
					(int16_t)OBJECT(object)->screen_y, OBJECT(object)->height_whole, DB_TRAIL);
			switch (t->step)
			{
			case 0:         /* (out, climbing while its target is far) */
				if ((t->timer & 1u) == 0u && target && abs(across(object, target)) >= 0x20)    /* (40; the Japanese set's
				                                                                                   by chance, to 3F) */
					OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed
						+ (JAPANESE(BOSSES) ? (int)(roll(object) & 0x3Fu) : 0x40));
				move_object_with_height_blocked(object);
				if (--t->timer == 0u)
				{
					const unsigned to = target ? db_direction(across(object, target), in_depth(object, target)) : t->sweep_way;
					const int turn = (int8_t)(uint8_t)(to - t->sweep_way) >> 3;

					t->bob = (uint8_t)turn;
					t->kept = (uint8_t)to;
					t->timer = (uint8_t)((unsigned)(turn < 0 ? -turn : turn) >= 2u ? 10u : 1u);
					t->step = 1u;
				}
				break;
			case 1:         /* (turning to its target) */
				OBJECT(object)->height_speed = (int16_t)(OBJECT(object)->height_speed - 0x80);
				t->sweep_way = (uint8_t)(t->sweep_way + (int8_t)t->bob);
				db_speed(object, t->sweep_way, 0x40);
				if (fall(object, 0))
				{
					t->timer = 0x20u;
					t->step = 3u;
					break;
				}
				if (--t->timer == 0u)
				{
					db_speed(object, t->kept, 0x80);
					t->timer = 0x40u;
					t->step = 3u;
				}
				break;
			default:        /* (down, and rolling on) */
				fall(object, 0x20);
				if (t->timer != 0u)
					t->timer--;
				break;
			}
			face(object, OBJECT(object)->x_speed);
		}
		break;
	case DP_TRAIL:
		if (t->stay == 0u)
			t->stay = (uint16_t)(time_of(DB_TRAIL) ? time_of(DB_TRAIL) : 5u) + 1u;
		if (--t->stay == 0u)
			kt_gone(object, t);
		break;
	case DP_FLUNG:
		move_object_with_height_blocked(object);
		if (t->zoom > 0x20u)
			t->zoom--;
		if (--t->timer == 0u)
		{
			effect(0x2000u, 0u);
			kt_gone(object, t);
		}
		break;
	default:                /* (its chain's links and its shadow: put where they are by the boss) */
		break;
	}
}

/* ---- the bonus stages ----

   That game's two bonus stages (its src/stages/bonus_1.c, bonus_2.c, src/bonus/): the first after Springfield, the
   second after Dreamland, before the next stage (mod_simpsons_stage_closed asks: mod_bonus_after_stage). Their
   pictures and their fixed layer are their own files' (mod/tools/build_stage.py: bonus1.bin, bonus2.bin; the
   runtime's mod_stage_bonus), their sprites the blocks 87 (its pieces, kind 0E), 88 to 91 (the family's bonus looks,
   0A to 0D) and 92 (the computer's flyer falling and lying, a balloon's pop), in their palette (page 10). For up to
   eight players: the four seats of that game's in front (a seat nobody plays, the computer's), players 5 to 8 in a
   second row. TMNT_NO_BONUS=1 leaves them out, for tests.

   Its title card, as there (balloon.c, bonus_pan, bonus_title, bonus_blink_hints; 1.3 of the notes): its tune
   (8700); the TV set, its black screen's BONUS STAGE board rising behind it 3 a frame from 208 below; then its two
   buttons being hit, HIT BUTTONS blinking 32 frames in 64, and 192 frames on its title in a speech balloon, spoken
   (3F30, 3F31); attack or jump skips it from its 210th frame; at its 384th it is over (0000). Then its contest's
   backdrop, READY (3F32) and the tags of the players over their places for 255 frames (a seat nobody plays: CPU);
   GO (3F33) and the contest; its results (8800, results.c): the best result's boxes first, each 14 frames after the
   last, its sign (WINNER, 2ND, 3RD, 4TH: places as competitions count them) hopping onto its box, its box's text
   typed a letter every 4 frames (PLAYER, C P U or NO POINTS); 60 frames; the points counted up together a point
   every 4 frames (0801; 0A01 a box done); and each first place played has 20 more life of 40. */
#define BN_PIECES       87u             /* (its blocks: that game's kind 0E, the family's 0A to 0D, and the rest) */
#define BN_FAMILY       88u
#define BN_MISC         92u
#define BN_TURTLES      93u             /* (the turtles' own frames held: mapping.py's TURTLE_POSES, 8 a turtle) */
#define BN_SEATS        8u
#define BN_DEMO         BN_SEATS        /* (the title card's player showing how: a seat of its own) */
enum { TP_ASLEEP, TP_UP_1, TP_UP_2, TP_UP_3, TP_UP_4, TP_DAZED, TP_STAND, TP_HANG, TP_POSES };
#define TP_PICTURES     (1u + 4u * TP_POSES)    /* (then each turtle's head: its balloon) */
#define TP_PUMP_FRAMES  4u              /* (then each turtle at the pump: standing, its stroke's three; build_simpsons.py's
                                           TURTLE_PUMP) */
#define TP_PUMPING      (TP_PICTURES + 4u)
#define TP_PUMPS        (TP_PUMPING + 4u * TP_PUMP_FRAMES)       /* (then the pump at each of those frames) */
enum { B2_WAIT, B2_LEVEL, B2_END_POSE = 6, B2_FULL, B2_SHAKE, B2_SQUASH, B2_JUMPS, B2_BOUNCE };    /* (bonus 2's seats' states) */
#define BN_TITLE_WAIT   192u
#define BN_SKIP         210u
#define BN_INTRO        384u
#define BN_TIME         491u            /* (its timer's: 10 'seconds' of 49 ticks, the last the 491st: bonus_timer_tick) */
enum { BN_OFF, BN_TITLE_CARD, BN_READY, BN_CONTEST, BN_RESULTS, BN_END, BN_POSES, BN_CAR, BN_FLY };
/* (its tables: mod_stage_bonus_tables, that game's 021D28 on: bonus 2's gloves' places across by the seat, its shake,
   its squash across and up, its eyes' jumps by the seat, its heads' places, its eyes' places by the kind; the
   signs' hop, the texts, the boxes' tiles) */
enum { BR_GLOVES = 0x00, BR_SHAKE = 0x1C, BR_SQUASH_X = 0x25, BR_SQUASH_Y = 0x2D, BR_JUMPS = 0x35, BR_HEADS = 0x55,
	BR_EYES = 0x5D, BR_HOP = 0x74, BR_CPU = 0x94, BR_PLAYER = 0xA7, BR_NONE = 0xBB, BR_TILES = 0xC9 };

static struct
{
	unsigned which, state, e, after;        /* (which bonus, its state, its frames in it; the stage it followed) */
	bool done;
	bool one_row;                           /* (WIDE with room, more than four: the eight in one row, bn_layout) */
	int pitch, zoom;                        /* (... a seat's width there, and their zoom) */
	int slot[BN_SEATS], slots;              /* (... each seat shown its place in it, from the left; how many) */
	int board_y;                            /* (the title card's board, scrolled: from -208 up to 0) */
	uint32_t buttons, hints, rays, title, sign;     /* (the title card's sprites; READY and GO) */
	unsigned ready_count;                   /* (GO's frames left) */
	struct
	{
		bool shown, played;             /* (a seat shown: the four always, 5 to 8 played; played: not the computer's) */
		uint32_t tag, result_sign, result_rays;
		unsigned presses, wait, result;         /* (the stand-in contest's) */
		int hop, sign_z, text_delay, text_wait;
		unsigned cursor, shown_points, place;
		const uint8_t *text;
		bool placed, no_points, counted;
		/* (bonus 2's: its figure, its character's: that game's family member, or a turtle in its own frames) */
		bool turtle;
		unsigned member, turtle_number, colour;
		uint32_t head, eyes, glove;
		int x, y, z, zoom;              /* (its head's place, that game's, and its zoom: 40, or the second row's) */
		int head_x, head_y, meter, zoom_x, zoom_y;
		unsigned level, quiet, st, timer, glove_look;
		int glove_x, glove_y, glove_z;
		/* (bonus 1's: its balloon's zooms across and up, its height and its flyer's, and their speeds, in 256ths) */
		uint16_t width, height;
		bool high;                      /* (its balloon higher: the second row's, crowded) */
		int32_t bz, fz, bzs, fzs;
		unsigned growing, pumping, flight, ftimer, fwait, rate, cwait;
		uint32_t hose, pump;
		int fx;
	} s[BN_SEATS + 1u];
	unsigned last_result, place, placed, results_state, results_timer, tag_time;
	int car_back, car_front, car_sign;      /* (the car scene's scrolls and its helicopter's place, in 256ths) */
	bool flying, pumped;                    /* (bonus 1's: its flights begun; a pump this frame, for its puff) */
	unsigned pump_count;
	unsigned posed, car_timer;
	unsigned time_left;                     /* (the play's frames left at its end: the Japanese set's points for them) */
} g_bn;

static void bn_log(const char *what)
{
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "frame %llu: bonus stage %u: %s\n", (unsigned long long)tmnt_board.frame, g_bn.which, what);
}

/* a sprite of one of its blocks: that game's animation 'look' (80 on) of 'type''s set, at that game's place (x on
   the screen, y up the screen, z up, as its bonus objects have them), put or moved (0: made) */
static uint32_t bn_put(uint32_t object, unsigned type, unsigned look, int x, int y, int z, bool restart)
{
	const int high = z > 255 ? z - 255 : 0;         /* (higher than this game's heights: the rest in its depth) */
	const int screen_x = x + 0x20, depth = y + high - 0x88 + mod_simpsons_camera_y();
	const unsigned number = type == BN_MISC || type == BN_TURTLES ? look : (look & 0x7Fu);

	if (!object)
	{
		object = kt_make_of(type, KT_SCENE, 0u, screen_x, depth, (unsigned)(z < 0 ? 0 : z > 255 ? 255 : z), number - 1u);
		if (!object)
			return 0u;
		OBJECT(object)->flags = 0x81u;
		goon_of(object)->bob = (uint8_t)number;
		return object;
	}
	OBJECT(object)->x = (uint32_t)((spawn_x & ~0xFFu) + (uint32_t)((screen_x - 0x1A0) * 256));
	OBJECT(object)->y = (uint32_t)((spawn_y & ~0xFFu) + (uint32_t)((depth - 0x100) * 256));
	OBJECT(object)->height = (uint16_t)((z < 0 ? 0 : z > 255 ? 255 : z) << 8);
	OBJECT(object)->flags |= 0x80u;
	if (restart || goon_of(object)->bob != number)
	{
		kt_look(object, number - 1u);
		goon_of(object)->bob = (uint8_t)number;
	}
	return object;
}

static void bn_off(uint32_t *object)
{
	if (*object && (OBJECT(*object)->kind & 0x7Fu) == GOON_KIND && goon_of(*object)->hat == KT_HAT)
		kt_gone(*object, goon_of(*object));
	*object = 0u;
}

/* its seats' places: x across (that game's), and the second row's under the first's; or, in one row (WIDE: bn_layout),
   the eight a seat's width ('g_bn.pitch') apart about the middle of that game's four */
static int bn_seat_x(unsigned seat, int first, int pitch)
{
	if (g_bn.one_row && seat < BN_SEATS)
		return first + 3 * pitch / 2 + g_bn.pitch * (2 * g_bn.slot[seat] - (g_bn.slots - 1)) / 2;
	return first + pitch * (int)(seat & 3u);
}

/* whether a seat is the second row's (its box and sign lower): players 5 to 8's; in one row every other one shown */
static bool bn_low(unsigned seat)
{
	return seat != BN_DEMO && (g_bn.one_row ? (g_bn.slot[seat] & 1) != 0 : seat >= 4u);
}

/* the seats' layout for the contest: with more than four shown and WIDE wide enough (a seat 48 across at least: 16:9
   and 20:9), one row of those shown, in the middle, smaller as they are closer (three quarters with 60 across); else
   two rows */
static unsigned bn_shown_count(void);
static void bn_layout(void)
{
	g_bn.pitch = (320 + mod_wide_left() + mod_wide_right() - 16) / 8;
	g_bn.one_row = bn_shown_count() > 4u && g_bn.pitch >= 48;
	g_bn.slots = 0;         /* (the seats shown side by side, those not shown leaving no gap) */
	for (unsigned seat = 0; seat < BN_SEATS; seat++)
		g_bn.slot[seat] = g_bn.s[seat].shown ? g_bn.slots++ : 0;
	g_bn.zoom = !g_bn.one_row ? 0x55 : g_bn.pitch >= 60 ? 0x55 : 0x55 * 60 / g_bn.pitch;
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "frame %llu: bonus stage %u: %s, %d across a seat\n", (unsigned long long)tmnt_board.frame, g_bn.which,
			g_bn.one_row ? "one row" : "two rows", g_bn.pitch);
}

static void bn_clear_sprites(void)
{
	for (uint32_t object = OBJECT_ADDRESS(4); object < OBJECT_ADDRESS(60); object += 0x50u)
		if (OBJECT(object)->flags != 0u && (OBJECT(object)->kind & 0x7Fu) == GOON_KIND && goon_of(object)->hat == KT_HAT
			&& goon_of(object)->type >= BN_PIECES && goon_of(object)->type <= BN_TURTLES)
			kt_gone(object, goon_of(object));
	g_bn.buttons = g_bn.hints = g_bn.rays = g_bn.title = g_bn.sign = 0u;
	for (unsigned seat = 0; seat <= BN_SEATS; seat++)
		g_bn.s[seat].tag = g_bn.s[seat].result_sign = g_bn.s[seat].result_rays = g_bn.s[seat].head = g_bn.s[seat].eyes
			= g_bn.s[seat].glove = g_bn.s[seat].hose = g_bn.s[seat].pump = 0u;
}

static bool bn_pressed(unsigned seat)
{
	return in_play(seat) && ((player_inputs(seat) & (uint8_t)~player_inputs_last_frame(seat)) & 0x30u) != 0u;
}

static unsigned bn_shown_count(void);

/* the second row's place from the first's: bonus 2's further back and 10 to the left; bonus 1's further back still and
   half a place to the right, its balloons rising between the first's */
static void bn_row_offset(int *dx, int *dy)
{
	if (g_bn.one_row)
	{
		*dx = *dy = 0;
		return;
	}
	*dx = g_bn.which == 1u ? 0x08 : -0x10;
	*dy = g_bn.which == 1u ? 0x20 : 0x40;  /* (the first's on the road still, just behind: their balloons over
	                                           the first row's, as they may be) */
}

/* the bonus stage after the stage just closed, if it has one: begun (and the stage not done until it is over) */
int mod_bonus_after_stage(void)
{
	const unsigned chosen = mod_stage_chosen(), which = chosen == 1u ? 1u : chosen == 7u ? 2u : 0u;

	if (!which || getenv("TMNT_NO_BONUS") || (g_bn.done && g_bn.after == chosen && g_bn.which == which))
		return false;
	memset(&g_bn, 0, sizeof(g_bn));
	g_bn.which = which;
	g_bn.after = chosen;
	if (mod_stage_bonus((int)which) != (int)which)
	{
		g_bn.done = true;
		return false;
	}
	for (uint32_t object = OBJECT_ADDRESS(4); object < OBJECT_ADDRESS(60); object += 0x50u)
		if (OBJECT(object)->flags != 0u && ((OBJECT(object)->kind & 0x7Fu) == GOON_KIND || (OBJECT(object)->kind & 0x7Fu) == 0x7Du))
		{
			goon_of(object)->hat = 0u;
			remove_object(object);
		}
	for (unsigned seat = 0; seat < BN_SEATS; seat++)
	{
		g_bn.s[seat].played = in_play(seat);
		g_bn.s[seat].shown = seat < 4u || g_bn.s[seat].played;
	}
	mod_stage_pictures(1, 2);
	g_bn.board_y = -0xD0;
	mod_stage_picture_y(g_bn.board_y, 0);
	mod_stage_fix_clear();
	mod_music(0u);
	mod_music(0x8700u);
	g_bn.state = BN_TITLE_CARD;
	bn_log("its title card");
	return true;
}

static void bn_over(void)
{
	bn_clear_sprites();
	mod_stage_fix_clear();
	mod_stage_picture(0, 0);
	mod_stage_bonus(0);
	mod_stage_black(1);     /* (nothing of the stage it followed shown again: black until the next stage) */
	mod_music(0u);
	g_bn.state = BN_OFF;
	g_bn.done = true;
	bn_log("is over");
	mod_simpsons_stage_closed();
}

/* the contest's start: its backdrop, READY and the tags */
static void bn2_set_up_seats(void);
static void b1_set_up_seats(void);

static void bn_contest_start(void)
{
	bn_clear_sprites();
	mod_music(0u);
	mod_stage_pictures(3, 0);
	g_bn.sign = bn_put(0u, BN_PIECES, 0x86u, 0xE8, 0x11C, 0, true);
	effect(0x3F32u, 0u);
	g_bn.tag_time = 0xFFu;
	bn_layout();
	if (g_bn.which == 2u)
		bn2_set_up_seats();
	else
		b1_set_up_seats();
	for (unsigned seat = 0; seat < BN_SEATS; seat++)        /* (the tags: nP in its colours, or CPU; 5P to 8P over the
	                                                           second row, made: mapping.py) */
	{
		const bool back = seat >= 4u;
		int dx = 0, dy = 0;

		if (back)
			bn_row_offset(&dx, &dy);
		const int x = bn_seat_x(seat, g_bn.which == 1u ? 0x7C : 0x78, 0x48) + dx;
		const int y = (g_bn.which == 1u ? 0x98 : 0xA8) + dy;

		if (!g_bn.s[seat].shown)
			continue;
		g_bn.s[seat].tag = g_bn.s[seat].played ? bn_put(0u, BN_FAMILY + (seat & 3u), back ? 0x98u : 0x90u, x, y, 0, true)
			: bn_put(0u, BN_PIECES, 0xAEu, x, y, 0, true);
	}
	g_bn.state = BN_READY;
	g_bn.e = 0u;
	bn_log("READY");
}

/* the results' cells: a box's text typed and its points, at that game's fixed layer's places (a seat's box 9 columns
   from the last; the second row's 10 rows under the first's) */
static int bn_box_column(unsigned seat)
{
	if (g_bn.one_row)       /* (under its sign, past the board's columns in WIDE: mod_stage_fix) */
	{
		const int from = bn_seat_x(seat, 0x78, 0x48) - 0x78;

		return 3 + (from >= 0 ? from / 8 : -((-from + 7) / 8));
	}
	return 15 + 9 * (int)(seat & 3u) - 12;
}

static int bn_box_row(unsigned seat)
{
	return 11 - 2 + (bn_low(seat) ? 10 : 0);
}

static void bn_number(unsigned seat, unsigned number)
{
	const int column = bn_box_column(seat) + 3, row = bn_box_row(seat) + 5;
	char digits[4];
	const int length = snprintf(digits, sizeof(digits), "%u", number > 999u ? 999u : number);

	for (int at = 0; at < length; at++)
		mod_stage_fix(column + at, row, digits[at] - '0', g_bn.s[seat].played ? 0 : 1);
}

/* a seat's box placed, with its sign (that game's sign for the place as a competition counts it) */
static void bn_place(unsigned seat, unsigned state)
{
	/* (WINNER, 2ND, 3RD, 4TH; then 5TH to 8TH, made from that game's 4TH and its digits: mapping.py, its pieces' CB on) */
	static const uint8_t k_signs[8] = { 0x8Bu, 0x8Cu, 0x8Du, 0x8Eu, 0xCBu, 0xCCu, 0xCDu, 0xCEu };
	const uint8_t *tables = mod_stage_bonus_tables();
	const unsigned sign = k_signs[(state > 8u ? 8u : state) - 1u];
	const int x = bn_seat_x(seat, 0x78, 0x48), z = bn_low(seat) ? 0xD0 - 0x50 : 0xD0;
	const bool played = g_bn.s[seat].played;
	const int rows = g_bn.s[seat].result ? 7 : 4;

	g_bn.s[seat].result_sign = bn_put(0u, BN_PIECES, sign, x, 0x60, z, true);
	g_bn.s[seat].result_rays = bn_put(0u, BN_PIECES, sign <= 0x8Eu ? sign + 5u : 0x93u, x, 0x60, z, true);
	g_bn.s[seat].sign_z = z;
	g_bn.s[seat].hop = 0x1F;
	g_bn.s[seat].text_delay = 10;
	g_bn.s[seat].text_wait = -1;
	g_bn.s[seat].cursor = (unsigned)(bn_box_row(seat) + 1) * 64u + (unsigned)(bn_box_column(seat) + MOD_FIX_LEFT + 1);
	g_bn.s[seat].placed = true;
	g_bn.s[seat].place = g_bn.place;
	if (played && g_bn.s[seat].result == 0u)
	{
		g_bn.s[seat].text = tables ? tables + BR_NONE : NULL;
		g_bn.s[seat].no_points = true;
		g_bn.s[seat].place = 4u;
	}
	else
		g_bn.s[seat].text = tables ? tables + (played ? BR_PLAYER : BR_CPU) : NULL;
	for (int row = 0; tables && row < rows; row++)  /* (its box: that game's tiles, in its colour row) */
		for (int column = 0; column < 8; column++)
			mod_stage_fix(bn_box_column(seat) + column, bn_box_row(seat) + row, tables[BR_TILES + 8 * row + column], played ? 0 : 1);
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "frame %llu: bonus stage %u: seat %u's result %u, its sign %02X, its place %u\n", (unsigned long long)tmnt_board.frame,
			g_bn.which, seat + 1u, g_bn.s[seat].result, sign, g_bn.s[seat].place);
	g_bn.s[seat].result++;
	g_bn.placed++;
}

/* the next group: the best result not placed yet, each seat that has it */
static void bn_place_next(void)
{
	unsigned best = 0u;
	bool found = false;

	for (unsigned seat = 0; seat < BN_SEATS; seat++)
		if (g_bn.s[seat].shown && !g_bn.s[seat].placed && g_bn.s[seat].result < g_bn.last_result
			&& (!found || g_bn.s[seat].result > best))
		{
			best = g_bn.s[seat].result;
			found = true;
		}
	if (!found)
		return;
	g_bn.last_result = best;
	{
		const unsigned state = g_bn.placed + 1u;

		for (unsigned seat = 0; seat < BN_SEATS; seat++)
			if (g_bn.s[seat].shown && !g_bn.s[seat].placed && g_bn.s[seat].result == best)
				bn_place(seat, state);
	}
	g_bn.place++;
	g_bn.results_timer = 0x0Eu;
}

static unsigned bn_shown_count(void)
{
	unsigned count = 0u;

	for (unsigned seat = 0; seat < BN_SEATS; seat++)
		count += g_bn.s[seat].shown ? 1u : 0u;
	return count;
}

/* each frame of the results: the signs hopping, the texts typed; then the count */
static bool bn_results(void)
{
	const uint8_t *tables = mod_stage_bonus_tables();

	if (g_bn.results_state == 0u)
	{
		g_bn.last_result = 0xFFFFu;
		g_bn.place = 1u;
		g_bn.placed = 0u;
		bn_place_next();
		g_bn.results_state = 1u;
		return false;
	}
	if (g_bn.results_state <= 3u)           /* (its boxes' animation: the signs hopping, the texts typed, until the
	                                           count) */
	{
		for (unsigned seat = 0; seat < BN_SEATS; seat++)
		{
			if (!g_bn.s[seat].placed)
				continue;
			if (g_bn.s[seat].hop > 0 && tables)
			{
				g_bn.s[seat].sign_z += (int8_t)tables[BR_HOP + g_bn.s[seat].hop];
				g_bn.s[seat].hop--;
				bn_put(g_bn.s[seat].result_sign, BN_PIECES, goon_of(g_bn.s[seat].result_sign)->bob | 0x80u,
					bn_seat_x(seat, 0x78, 0x48), 0x60, g_bn.s[seat].sign_z, false);
				bn_put(g_bn.s[seat].result_rays, BN_PIECES, goon_of(g_bn.s[seat].result_rays)->bob | 0x80u,
					bn_seat_x(seat, 0x78, 0x48), 0x60, g_bn.s[seat].sign_z, false);
			}
			if (g_bn.s[seat].text_delay > 0 && --g_bn.s[seat].text_delay == 0)
				g_bn.s[seat].text_wait = 1;
			if (g_bn.s[seat].text_wait > 0 && --g_bn.s[seat].text_wait == 0 && g_bn.s[seat].text)
			{
				const uint8_t *at = g_bn.s[seat].text;

				while (*at == '$')      /* (the cursor moved) */
				{
					g_bn.s[seat].cursor += (unsigned)(at[1] << 8 | at[2]);
					at += 3;
				}
				if (*at == 0u)
					g_bn.s[seat].text = NULL;
				else
				{
					const int column = (int)(g_bn.s[seat].cursor & 63u) - MOD_FIX_LEFT, row = (int)(g_bn.s[seat].cursor >> 6);

					if (*at == '%')
						mod_stage_fix(column + 1, row, 0, g_bn.s[seat].played ? 0 : 1);
					else
						mod_stage_fix(column, row, *at - 0x30, g_bn.s[seat].played ? 0 : 1);
					g_bn.s[seat].cursor++;
					g_bn.s[seat].text = at + 1;
					g_bn.s[seat].text_wait = 4;
				}
			}
		}
	}
	if (g_bn.results_state <= 2u)           /* (placing: each group 14 frames after the last) */
	{
		if (g_bn.results_timer && --g_bn.results_timer == 0u)
		{
			if (g_bn.placed >= bn_shown_count())
			{
				g_bn.results_state = 3u;
				g_bn.results_timer = 0x3Cu;
			}
			else
				bn_place_next();
		}
		return false;
	}
	if (g_bn.results_state == 3u)           /* (60 frames) */
	{
		if (--g_bn.results_timer == 0u)
		{
			g_bn.results_state = 4u;
			g_bn.results_timer = 4u;
		}
		return false;
	}
	if (--g_bn.results_timer != 0u)         /* (the count: a point every 4 frames, all boxes together) */
		return false;
	g_bn.results_timer = 4u;
	{
		bool all = true;

		for (unsigned seat = 0; seat < BN_SEATS; seat++)
		{
			if (!g_bn.s[seat].placed || g_bn.s[seat].no_points)
				continue;
			if (g_bn.s[seat].shown_points + 1u >= g_bn.s[seat].result)
			{
				if (!g_bn.s[seat].counted)
					effect(0x0A01u, 0u);
				g_bn.s[seat].counted = true;
				continue;
			}
			all = false;
			g_bn.s[seat].shown_points++;
			bn_number(seat, g_bn.s[seat].shown_points);
			if (JAPANESE(BONUS_GAMES) && g_bn.s[seat].played && in_play(seat))
				mod_add_points(seat, 1u);       /* (the Japanese set's: each point counted into its player's score) */
		}
		effect(0x0801u, 0u);
		return all;
	}
}

/* each first place played: 20 more life of 40. The Japanese set's gives none, but the time left to its score: its
   seconds and its frames' first digit, as that set's counts them (in BCD: 3 seconds 27 frames are 32 points) */
static void bn_reward(void)
{
	for (unsigned seat = 0; seat < BN_SEATS; seat++)
		if (g_bn.s[seat].played && g_bn.s[seat].place == 1u && !g_bn.s[seat].no_points && in_play(seat))
		{
			const uint32_t turtle = SEAT_OBJECT(seat);
			const unsigned bars = OBJECT(turtle)->health_bars + 5u;

			if (JAPANESE(BONUS_GAMES))
				mod_add_points(seat, 10u * (g_bn.time_left / 49u) + (g_bn.time_left % 49u) / 10u);
			else
			{
				OBJECT(turtle)->health_bars = (uint8_t)(bars > 10u ? 10u : bars);
				turtle_save_health(0u, turtle);
			}
			if (getenv("TMNT_GOONS_LOG"))
				fprintf(stderr, "frame %llu: bonus stage %u: player %u wins, %s\n",
					(unsigned long long)tmnt_board.frame, g_bn.which, seat + 1u,
					JAPANESE(BONUS_GAMES) ? "the time left to its score" : "20 more life");
		}
}

/* ---- the second bonus stage's contest (that game's src/bonus/wake_up.c) ----

   Each seat's figure lies asleep: that game's family member its player plays (its head, 0A to 0D's 88, its eyes
   over it, 91 to 96 as its level goes, and a glove, 0E's 88, or the computer's grey one, C5, for a seat nobody
   plays: kind_of_seat), or a turtle its player plays, in its own frames (lying down, getting up in four steps as
   its level goes, up and dazed, standing: mapping.py's TURTLE_POSES), slapped by the glove all the same. Its places
   that game's (heads at 78, C0, 108, 150 across, C0 up; the eyes and the glove by its tables) for the four seats;
   players 5 to 8's in a second row, further back: 40 higher, 10 to the left, three quarters their size. Each press
   of attack or jump (the computer's: by chance, as there, one frame in eight) raises its level 180 (of 5400 full);
   it falls 8 a frame, and B0 more a frame after 15 frames with none. A press while it lies still slaps it, and it
   reacts for 16 frames (one of four by chance: shaking, squashed and stretched, its eyes jumping aside, bouncing;
   each from a level on). The first level full, or the time up (491 frames), ends it; the results by the levels.
   Then the winners' heads beam and their gloves make a V (a turtle stands up), the others' eyes open wide. */
static unsigned bn2_random(void)
{
	return (unsigned)random_below(0x100u, 0u) & 0xFFu;
}

static int bn2_scale(const typeof(g_bn.s[0]) *s, int value)
{
	return value * 0x40 / s->zoom;
}

/* a seat's figure: whom it plays, and its place (the second row's further back and smaller) */
static void bn2_seat_set_up(unsigned seat, unsigned cpu_character, unsigned player)
{
	static const uint8_t k_member[4] = { 3, 2, 0, 1 };      /* (Lisa, Bart, Marge, Homer: their sets there) */
	typeof(g_bn.s[0]) *s = &g_bn.s[seat];
	const uint8_t *tables = mod_stage_bonus_tables();
	const unsigned column = seat == BN_DEMO ? 0u : seat & 3u;

	s->turtle = false;
	if (s->played)
	{
		const unsigned character = mod_player_character[player];

		s->turtle = character < 4u;
		s->turtle_number = character & 3u;
		s->member = character >= 4u ? k_member[(character - 4u) & 3u] : 0u;
		s->colour = OBJECT(SEAT_OBJECT(player))->colour;
	}
	else                    /* (the computer's: a character nobody plays, bn_cpu_characters) */
	{
		s->turtle = cpu_character < 4u;
		s->turtle_number = cpu_character & 3u;
		s->member = cpu_character >= 4u ? k_member[(cpu_character - 4u) & 3u] : 0u;
		s->colour = 0xFFu;
	}
	s->x = tables ? (int)(tables[BR_HEADS + 2u * column] << 8 | tables[BR_HEADS + 2u * column + 1u]) : 0x78 + 0x48 * (int)column;
	s->y = 0xC0;
	s->z = 0;
	s->zoom = 0x40;
	if (g_bn.one_row && seat != BN_DEMO)    /* (one row: each a seat's width on from the first's place) */
	{
		s->x = bn_seat_x(seat, tables ? (int)(tables[BR_HEADS] << 8 | tables[BR_HEADS + 1u]) : 0x78, 0x48);
		s->zoom = g_bn.zoom;
	}
	else if (seat >= 4u && seat != BN_DEMO)
	{
		s->x -= 0x10;
		s->y += 0x40;
		s->zoom = 0x55;
	}
	s->head_x = s->x;
	s->head_y = s->y;
	s->zoom_x = s->zoom_y = s->zoom;
	s->level = 0u;
	s->quiet = 0u;
	s->meter = 0;
	s->st = B2_WAIT;
	s->timer = 0u;
}

/* its figure drawn as it is: the head (or the turtle) where its reaction has it, the eyes by its level, the glove */
static void bn2_draw(unsigned seat)
{
	typeof(g_bn.s[0]) *s = &g_bn.s[seat];
	const uint8_t *tables = mod_stage_bonus_tables();
	const unsigned step = (s->level >> 8) >> 4 > 5u ? 5u : (s->level >> 8) >> 4;

	if (!tables)
		return;
	if (s->turtle)
	{
		const unsigned pose = s->st == B2_FULL || (s->st == B2_END_POSE && g_bn.s[seat].place == 1u) ? TP_STAND
			: s->st == B2_END_POSE ? TP_DAZED : step;

		s->head = bn_put(s->head, BN_TURTLES, 1u + s->turtle_number * TP_POSES + pose, s->head_x, s->head_y, s->z, false);
		if (s->head)
		{
			OBJECT(s->head)->colour = (uint8_t)s->colour;
			goon_of(s->head)->zoom = (uint8_t)s->zoom_x;
			goon_of(s->head)->zoom_y = (uint8_t)s->zoom_y;
		}
	}
	else
	{
		/* (the eyes' place on the head as big as the head is drawn, across and up: so that, squashed, they stay on
		   its face) */
		const int eyes_x = s->head_x + (int8_t)tables[BR_EYES + 2u * s->member] * 0x40 / s->zoom_x + s->meter;
		const int eyes_z = s->z + (int8_t)tables[BR_EYES + 2u * s->member + 1u] * 0x40 / s->zoom_y;
		const unsigned eyes = s->st == B2_END_POSE ? 0x96u : 0x91u + step;

		s->head = bn_put(s->head, BN_FAMILY + s->member, s->head ? goon_of(s->head)->bob | 0x80u : 0x88u, s->head_x, s->head_y, s->z, false);
		s->eyes = bn_put(s->eyes, BN_FAMILY + s->member, eyes, eyes_x, s->head_y - 2, eyes_z, false);
		if (s->head && s->eyes)
		{
			goon_of(s->head)->zoom = goon_of(s->eyes)->zoom = (uint8_t)s->zoom_x;
			goon_of(s->head)->zoom_y = goon_of(s->eyes)->zoom_y = (uint8_t)s->zoom_y;
		}
	}
}

static void bn2_put(unsigned seat)
{
	typeof(g_bn.s[0]) *s = &g_bn.s[seat];
	const uint8_t *tables = mod_stage_bonus_tables();
	const int eyes_x = tables && !s->turtle ? s->x + bn2_scale(s, (int8_t)tables[BR_EYES + 2u * s->member]) : s->x - bn2_scale(s, 8);

	s->glove_look = s->played ? 0x88u : 0xC5u;
	bn2_draw(seat);
	s->glove_x = eyes_x + bn2_scale(s, tables ? tables[BR_GLOVES + (s->member & 3u)] : 8);
	s->glove_y = s->y - 0x30;
	s->glove_z = bn2_scale(s, 0x30);
	s->glove = bn_put(s->glove, BN_PIECES, s->glove_look, s->glove_x, s->glove_y, s->glove_z, true);
	if (s->glove)
		goon_of(s->glove)->zoom = (uint8_t)s->zoom;
}

/* its level, a frame of it (when the contest runs: 'active'); whether it is full */
static bool bn2_level(unsigned seat, bool pressed, bool active)
{
	typeof(g_bn.s[0]) *s = &g_bn.s[seat];

	if ((s->level >> 8) >> 2 > 0x14u)       /* (full) */
	{
		if (s->st < B2_SHAKE && s->st != B2_END_POSE)
			s->st = B2_FULL;
		bn2_draw(seat);
		return true;
	}
	if (active)
	{
		s->level = s->level > 8u ? s->level - 8u : 0u;
		if (pressed)
		{
			s->level += 0x180u;
			s->quiet = 0u;
			if (s->st == B2_LEVEL)          /* (a slap, and a reaction) */
			{
				s->st = B2_SHAKE + (bn2_random() >> 6);
				s->timer = 0x10u;
				s->head_y = s->y;
				if (s->head && !s->turtle)
					bn_put(s->head, BN_FAMILY + s->member, 0x88u, s->head_x, s->head_y, s->z, true);
				if (s->glove)
				{
					bn_put(s->glove, BN_PIECES, s->glove_look + 1u, s->glove_x, s->glove_y, s->glove_z, true);
					effect(0x4900u, 0u);
				}
			}
		}
		else if (s->quiet == 0x0Fu)
		{
			s->level = s->level > 0xB0u ? s->level - 0xB0u : 0u;
			if (s->level == 0u)
				s->quiet = 0u;
		}
		else
			s->quiet++;
	}
	bn2_draw(seat);
	return false;
}

/* a seat's frame: its press (the computer's by chance), its reaction, its level */
static bool bn2_seat(unsigned seat, bool active, unsigned random)
{
	typeof(g_bn.s[0]) *s = &g_bn.s[seat];
	const uint8_t *tables = mod_stage_bonus_tables();
	const bool pressed = s->played && seat != BN_DEMO ? bn_pressed(seat) : ((s->member ^ random) & 0x0Fu) < 2u;

	s->meter = 0;
	if (s->st == B2_WAIT || s->st == B2_END_POSE || s->st == B2_FULL)
	{
		bn2_draw(seat);
		return s->st == B2_FULL;
	}
	if (s->st >= B2_SHAKE)
	{
		if (--s->timer == 0u)
		{
			s->st = B2_LEVEL;
			s->head_x = s->x;
			/* (its squash over: drawn its size again, as there, where its zoom is kept but drawn only while its
			   squash asks for it each frame) */
			s->zoom_x = s->zoom_y = s->zoom;
			if (s->glove)
				bn_put(s->glove, BN_PIECES, s->glove_look, s->glove_x, s->glove_y, s->glove_z, true);
			return bn2_level(seat, pressed, active);
		}
		{
			const unsigned k = s->timer >> 1, hi = s->level >> 8;

			switch (s->st)
			{
			case B2_SHAKE:
				s->head_x = s->x + bn2_scale(s, (int8_t)tables[BR_SHAKE + k]);
				break;
			case B2_SQUASH:
				if ((int8_t)hi > 0x30)
				{
					s->zoom_x = tables[BR_SQUASH_X + k] * s->zoom / 0x40;
					s->zoom_y = tables[BR_SQUASH_Y + k] * s->zoom / 0x40;
				}
				break;
			case B2_JUMPS:
				if (hi > 0x48u && !s->turtle)
				{
					s->meter = (int8_t)tables[BR_JUMPS + 8u * (s->member & 3u) + k];
					if (k == 7u && s->head)
						bn_put(s->head, BN_FAMILY + s->member, 0x89u, s->head_x, s->head_y, s->z, true);
				}
				break;
			default:
				if (hi > 0x18u)
					s->head_y = s->y + ((s->timer & 2u) ? 4 : -4);
				break;
			}
		}
	}
	return bn2_level(seat, pressed, active);
}

/* its end pose: the eyes wide open; a winner's head beaming and its glove a V (a turtle standing up) */
static void bn2_end_pose(unsigned seat)
{
	typeof(g_bn.s[0]) *s = &g_bn.s[seat];

	s->st = B2_END_POSE;
	s->level = 0x5C00u;
	if (s->place == 1u)
	{
		if (s->head && !s->turtle)
			bn_put(s->head, BN_FAMILY + s->member, 0x8Au, s->head_x, s->head_y, s->z, true);
		if (s->glove)
			bn_put(s->glove, BN_PIECES, s->glove_look + 2u, s->glove_x, s->glove_y, s->glove_z, true);
	}
	bn2_draw(seat);
}

/* the computer's seats' characters: each one nobody plays, never one shown twice: of the family first (the seat's
   own there, Marge, Homer, Bart or Lisa, if it can), then a turtle */
static void bn_cpu_characters(unsigned characters[BN_SEATS])
{
	static const uint8_t k_own[4] = { 6, 7, 5, 4 };         /* (the seats' own family member there, as a character here) */
	bool taken[8] = { false, false, false, false, false, false, false, false };

	for (unsigned seat = 0; seat < BN_SEATS; seat++)
		if (g_bn.s[seat].shown && g_bn.s[seat].played)
			taken[mod_player_character[seat] & 7u] = true;
	for (unsigned seat = 0; seat < BN_SEATS; seat++)
	{
		unsigned character = k_own[seat & 3u];

		if (!g_bn.s[seat].shown || g_bn.s[seat].played)
			continue;
		for (unsigned other = 4u; taken[character] && other < 8u; other++)
			if (!taken[other])
				character = other;
		for (unsigned other = 0u; taken[character] && other < 4u; other++)
			if (!taken[other])
				character = other;
		taken[character] = true;
		characters[seat] = character;
	}
}

static void bn2_set_up_seats(void)
{
	unsigned characters[BN_SEATS] = { 0 };

	bn_cpu_characters(characters);
	for (unsigned seat = 0; seat < BN_SEATS; seat++)
	{
		if (!g_bn.s[seat].shown)
			continue;
		bn2_seat_set_up(seat, characters[seat], seat);
		bn2_put(seat);
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "frame %llu: bonus stage 2: seat %u is %s %u%s\n", (unsigned long long)tmnt_board.frame, seat + 1u,
				g_bn.s[seat].turtle ? "turtle" : "family member", g_bn.s[seat].turtle ? g_bn.s[seat].turtle_number : g_bn.s[seat].member,
				g_bn.s[seat].played ? "" : " (the computer's)");
	}
}

/* ---- the first bonus stage's contest (that game's src/bonus/balloon.c) ----

   Each seat's character stands at a pump with a hose to its balloon: one of the family at its own pump (0A to 0D's 81
   idle, 82 pumping), its balloon its own head (85 empty, 86 blown up, drawn as big as its zooms say); a turtle at the
   pump as the family are, facing out, in frames of its own (b1_pump: mod/art/turtle_pump, each with its own weapons),
   its balloon its own head in the cartoon's look (mapping.py's
   TURTLE_POSES' block's last four: mod/art/turtle_heads), three quarters as big as its zooms say (round, so that
   full it is as wide as a seat's room).
   Its places that game's (balloons at 7C, BC, FC, 13C across, 28 up; the pumps and hoses at 92, D0, 110, 14E); players
   5 to 8's in a second row just behind, on the road still: 20 back, 8 to the right, their balloons on longer hoses
   above the first row's (B1_HIGH), every balloon no taller full than B1_BAND (b1_fit), all three quarters their size
   (their balloons as much lower and nearer their pumps, on their hoses' tops). Each press of attack
   or jump (the computer's every so many frames, as there: bonus_1_set_absent_rates) pumps, and for 16 frames the
   balloon grows (1C00 in its step's terms) on an axis by chance (up three times in four), the other when that one is
   at its most; then, with no press, it shrinks (1800). Its size from A0 to 1A0: full ends the contest, or the time up
   (491 frames); its result (its size less A0) / 4. Then the results; then each balloon still too small (160 or less)
   is pumped up by itself, and (AD00) each flies off with its character hanging from it, after 15 frames a place:
   the balloon rising first, its character 32 frames later, faster and faster, gone above the screen. */
#define B1_FULL         0x1A0u
#define B1_SMALL        0x160u
#define B1_BAND         76u             /* (crowded: a balloon's most height, full; the second row's over the first's) */
#define B1_LOW          0x28            /* (a balloon's height over its character's place: the first row's) */
#define B1_HIGH         0x56            /* (... the second row's, crowded: its balloons all over the first row's) */
enum { BF_WAIT, BF_TAKE_OFF, BF_LIFT, BF_RISE, BF_GONE };

static unsigned b1_size(const typeof(g_bn.s[0]) *s)
{
	return (0x100u - (s->width >> 8)) + (0x100u - (s->height >> 8));
}

/* a zoom of that game's for this seat's row (the second row's three quarters as big) */
static unsigned b1_zoom(const typeof(g_bn.s[0]) *s, unsigned zoom)
{
	const unsigned scaled = zoom * (unsigned)s->zoom / 0x40u;

	return scaled > 0xFFu ? 0xFFu : scaled;
}

/* crowded (more than four, the second row's balloons over the first's): how much less tall (40 as it is) a seat's
   balloon is drawn, so that full (as tall as that game's zoom 20 makes it, its head twice its height) it is at most
   B1_BAND high; the heads' own heights (0A to 0D's 86: Marge's hair, Homer, Bart, Lisa) and a turtle's head's to
   its balloon's knot as it is drawn (mod/art/turtle_heads, the tallest: three quarters of 103) */
static unsigned b1_fit(const typeof(g_bn.s[0]) *s)
{
	static const uint8_t k_tall[4] = { 127, 96, 96, 96 };
	const unsigned tall = s->turtle ? 78u : k_tall[s->member & 3u], full = 0x20u * (unsigned)s->zoom / 0x40u;
	const unsigned fit = (tall * 0x40u * 0x40u + full * B1_BAND - 1u) / (full * B1_BAND);

	return s->zoom == 0x40 || g_bn.one_row || fit < 0x40u ? 0x40u : fit;      /* (in one row as there) */
}

static uint8_t b1_byte(unsigned zoom)
{
	return (uint8_t)(zoom > 0xFFu ? 0xFFu : zoom);
}

static void b1_draw(unsigned seat)
{
	typeof(g_bn.s[0]) *s = &g_bn.s[seat];
	const bool empty = (s->width >> 8) == 0xB0u && (s->height >> 8) == 0xB0u;
	const int bz = s->bz >> 8;
	/* (its balloon across from its pump as there, as much nearer as it is smaller: over its hose's top) */
	const int x = s->glove_x - bn2_scale(s, s->glove_x - s->x);

	if (s->flight != BF_GONE)
	{
		/* (the balloon: the family's own head, the empty head at its own size; a turtle's its own head three quarters
		   as big as its zooms say, small while it is empty: round, as wide full as a seat's room; crowded, less wide
		   as much as less tall, so that its face keeps its shape) */
		if (s->turtle)
			s->head = bn_put(s->head, BN_TURTLES, TP_PICTURES + s->turtle_number, x, s->y, bz, false);
		else
			s->head = bn_put(s->head, BN_FAMILY + s->member, empty ? 0x85u : 0x86u, x, s->y, bz, false);
		if (s->head && s->turtle)
		{
			goon_of(s->head)->zoom = b1_byte(b1_zoom(s, s->width >> 8) * 4u / 3u * b1_fit(s) / 0x40u);
			goon_of(s->head)->zoom_y = b1_byte((s->height >> 8) * (unsigned)s->zoom / 0x40u * 4u / 3u * b1_fit(s) / 0x40u);
			OBJECT(s->head)->colour = (uint8_t)s->turtle_number;
		}
		else if (s->head)
		{
			goon_of(s->head)->zoom = (uint8_t)b1_zoom(s, empty ? 0x40u : s->width >> 8);
			goon_of(s->head)->zoom_y = empty ? (uint8_t)b1_zoom(s, 0x40u)
				: b1_byte((s->height >> 8) * (unsigned)s->zoom / 0x40u * b1_fit(s) / 0x40u);
		}
	}
	else
		bn_off(&s->head);
	if (s->flight >= BF_TAKE_OFF && s->flight != BF_GONE)  /* (its character hanging from it) */
	{
		s->eyes = s->turtle ? bn_put(s->eyes, BN_TURTLES, 1u + s->turtle_number * TP_POSES + TP_HANG, s->fx, s->y, s->fz >> 8, false)
			: bn_put(s->eyes, BN_FAMILY + s->member, 0x83u, s->fx, s->y, s->fz >> 8, false);
		if (s->eyes)
			goon_of(s->eyes)->zoom = (uint8_t)(s->zoom == 0x40 ? 0u : s->zoom);
	}
	else
		bn_off(&s->eyes);
}

/* its pump and hose: pumping, idle (stopped at its stroke's end), or the pump alone and the hose lying, flown */
static void b1_pump(unsigned seat, unsigned how)
{
	typeof(g_bn.s[0]) *s = &g_bn.s[seat];

	if (s->turtle)          /* (a turtle at the pump as the family are, facing out: standing, or its stroke's three
				   frames 4 ticks each, crouching lower, the pump's handle down with its fists; the pump in
				   front of it; flown, the pump alone) */
	{
		const unsigned frame = how == 1u ? 1u + (unsigned)(tmnt_board.frame / 4u) % (TP_PUMP_FRAMES - 1u) : 0u;

		s->pump = bn_put(s->pump, BN_TURTLES, TP_PUMPS + frame, s->glove_x, s->y, 0, false);
		if (how == 2u)
			bn_off(&s->glove);
		else
			s->glove = bn_put(s->glove, BN_TURTLES, TP_PUMPING + s->turtle_number * TP_PUMP_FRAMES + frame, s->glove_x, s->y + 1, 0, false);
	}
	else                    /* (one of the family at its pump; flown, the pump alone) */
		s->glove = bn_put(s->glove, BN_FAMILY + (how == 2u ? 0u : s->member), how == 2u ? 0x8Fu : how == 1u ? 0x82u : 0x81u,
			s->glove_x, s->y, 0, false);
	s->hose = bn_put(s->hose, BN_PIECES, how == 2u ? 0x83u : how == 1u ? 0x82u : 0x81u, s->glove_x, s->y, 0, false);
	if (s->glove)
		goon_of(s->glove)->zoom = (uint8_t)(s->zoom == 0x40 ? 0u : s->zoom);
	if (s->pump)
		goon_of(s->pump)->zoom = (uint8_t)(s->zoom == 0x40 ? 0u : s->zoom);
	if (s->hose)
	{
		goon_of(s->hose)->zoom = (uint8_t)(s->zoom == 0x40 ? 0u : s->zoom);
		/* (the second row's, crowded, up to its balloon's height: its 48 pixels as much longer, up and down) */
		goon_of(s->hose)->zoom_y = how != 2u && s->high
			? (uint8_t)(48u * 0x40u / (48u * 0x40u / (unsigned)s->zoom + (unsigned)(B1_HIGH - B1_LOW))) : 0u;
	}
	if (s->turtle && s->glove)
		OBJECT(s->glove)->colour = (uint8_t)s->colour;
}

static void b1_seat_set_up(unsigned seat, unsigned cpu_character, unsigned player)
{
	typeof(g_bn.s[0]) *s = &g_bn.s[seat];
	const unsigned column = seat & 3u;

	bn2_seat_set_up(seat, cpu_character, player);   /* (whom it plays) */
	static const int16_t k_pumps[4] = { 0x92, 0xD0, 0x110, 0x14E };

	s->x = 0x7C + 0x40 * (int)column;
	s->fx = 0x92 + 0x40 * (int)column;
	s->glove_x = k_pumps[column];
	s->y = 0xB0;
	s->zoom = 0x40;
	if (seat != BN_DEMO && bn_shown_count() > 4u)   /* (more than four: all three quarters their size, the second
	                                                   row further back and half a place across, its balloons
	                                                   between the first's; or in one row, WIDE's: bn_layout) */
		s->zoom = g_bn.zoom;
	if (g_bn.one_row && seat != BN_DEMO)    /* (one row: each a seat's width on, its pump as the first's beside it) */
	{
		s->x = bn_seat_x(seat, 0x7C, 0x40);
		s->fx = s->x + 0x16;
		s->glove_x = s->x + 0x16;
	}
	if (seat >= 4u && seat != BN_DEMO)
	{
		int dx, dy;

		bn_row_offset(&dx, &dy);
		s->x += dx;
		s->fx += dx;
		s->glove_x += dx;
		s->y += dy;
	}
	s->width = s->height = 0xB000u;
	s->high = !g_bn.one_row && seat >= 4u && seat != BN_DEMO && s->zoom != 0x40;
	/* (its balloon's height as much less as its hose is shorter, smaller: the hose up to its knot) */
	s->bz = (B1_LOW * 0x40 / (int)s->zoom + (s->high ? B1_HIGH - B1_LOW : 0)) << 8;
	s->fz = 2 << 8;
	s->bzs = s->fzs = 0;
	s->growing = 0u;
	s->pumping = 0u;
	s->flight = BF_WAIT;
	s->head = s->eyes = s->glove = s->hose = s->pump = 0u;
	b1_draw(seat);
	b1_pump(seat, 0u);
}

/* a frame of its blowing (READY: nothing yet) */
static void b1_blow(unsigned seat, bool pressed, unsigned random)
{
	typeof(g_bn.s[0]) *s = &g_bn.s[seat];
	int growth = 0;
	bool shrink = false;

	if (pressed)
	{
		s->pumping = 1u;
		growth = 0x1C00;
		s->growing = 16u;
		g_bn.pumped = true;
	}
	else if (s->growing)
		s->growing--;
	else
	{
		s->pumping = 0u;
		growth = -0x1800;
	}
	if (growth < 0)
	{
		growth = -growth;
		shrink = true;
	}
	if (growth)             /* (up first three times in four, else across; the other when that one is at its limit) */
	{
		uint16_t *axis[2] = { (random & 3u) ? &s->height : &s->width, (random & 3u) ? &s->width : &s->height };

		for (unsigned turn = 0; turn < 2u; turn++)
		{
			uint16_t *zoom = axis[turn];
			const uint32_t z = *zoom, delta = (((z * z) >> 16) * (uint32_t)growth) >> 16;
			const uint32_t least = zoom == &s->width ? 0x4000u : 0x2000u;
			uint32_t now = shrink ? z + delta : (z > delta ? z - delta : 0u);
			bool limit = false;

			if (now < least)
			{
				now = least;
				limit = true;
			}
			if (now > 0xB000u)
			{
				now = 0xB000u;
				limit = true;
			}
			*zoom = (uint16_t)now;
			if (!limit)
				break;
		}
	}
	b1_pump(seat, s->pumping);
	b1_draw(seat);
}

/* the computer's: how often each presses, as there (by chance where its turn starts: the first every 6 frames, the
   others more slowly) */
static void b1_rates(void)
{
	const unsigned start = bn2_random() & 3u;
	bool first = true;

	for (unsigned turn = 0; turn < 4u; turn++)
	{
		const unsigned seat = (start + turn) & 3u;

		if (!g_bn.s[seat].shown || g_bn.s[seat].played)
			continue;
		g_bn.s[seat].rate = first ? 5u : turn + seat + 5u;
		g_bn.s[seat].cwait = 0u;
		first = false;
	}
}

static bool b1_pressed(unsigned seat)
{
	typeof(g_bn.s[0]) *s = &g_bn.s[seat];

	if (s->played && seat != BN_DEMO)
		return bn_pressed(seat);
	if (s->cwait == 0u)
	{
		s->cwait = s->rate;
		return true;
	}
	s->cwait--;
	return false;
}

static void b1_set_up_seats(void)
{
	unsigned characters[BN_SEATS] = { 0 };

	bn_cpu_characters(characters);
	for (unsigned seat = 0; seat < BN_SEATS; seat++)
		if (g_bn.s[seat].shown)
			b1_seat_set_up(seat, characters[seat], seat);
	b1_rates();
}

/* a frame of all of them blowing; whether a balloon is full */
static bool b1_blow_all(bool active)
{
	const unsigned random = bn2_random();

	for (unsigned seat = 0; seat < BN_SEATS; seat++)
	{
		typeof(g_bn.s[0]) *s = &g_bn.s[seat];

		if (!s->shown)
			continue;
		b1_blow(seat, active && b1_pressed(seat), random);
	}
	if (g_bn.pump_count < 0x80u)            /* (a puff, at most every 33 frames: bonus_1_press_sound) */
		g_bn.pump_count++;
	if (g_bn.pumped && g_bn.pump_count > 0x20u)
	{
		g_bn.pump_count = 0u;
		effect(0x2900u, 0u);
	}
	g_bn.pumped = false;
	for (unsigned seat = 0; seat < BN_SEATS; seat++)
		if (g_bn.s[seat].shown && b1_size(&g_bn.s[seat]) >= B1_FULL)
			return true;
	return false;
}

/* each frame after the results: the balloons still too small pumped up by themselves, a press every 2 frames; then
   each one's flight, after its wait (15 frames a place); whether all are gone */
static bool b1_finish(void)
{
	bool small = false, all_gone = true;
	const unsigned random = bn2_random();

	for (unsigned seat = 0; seat < BN_SEATS; seat++)
	{
		typeof(g_bn.s[0]) *s = &g_bn.s[seat];

		if (!s->shown || g_bn.flying || b1_size(s) > B1_SMALL)
			continue;
		small = true;
		b1_blow(seat, (tmnt_board.frame & 1u) == 0u, random);
	}
	if (small && !g_bn.flying)
		return false;
	if (!g_bn.flying)
	{
		g_bn.flying = true;
		mod_music(0xAD00u);
		for (unsigned seat = 0; seat < BN_SEATS; seat++)
		{
			g_bn.s[seat].fwait = 15u * (g_bn.s[seat].place ? g_bn.s[seat].place : 4u);
			b1_pump(seat, 0u);
		}
	}
	for (unsigned seat = 0; seat < BN_SEATS; seat++)
	{
		typeof(g_bn.s[0]) *s = &g_bn.s[seat];

		if (!s->shown)
			continue;
		switch (s->flight)
		{
		case BF_WAIT:
			if (s->fwait && --s->fwait)
				break;
			s->flight = BF_TAKE_OFF;
			b1_pump(seat, 2u);
			s->ftimer = 0x20u;
			break;
		case BF_TAKE_OFF:       /* (the balloon lifting off; its character 32 frames later) */
			s->bzs = 0xA0;
			if (--s->ftimer == 0u)
			{
				s->fzs = 0xA0;
				s->flight = BF_RISE;
			}
			break;
		case BF_RISE:           /* (faster and faster, gone above the screen) */
			s->bzs += 8;
			s->fzs += 8;
			if ((s->bz >> 8) > 0x180)
				s->flight = BF_GONE;
			break;
		default:
			break;
		}
		s->bz += s->bzs;
		s->fz += s->fzs;
		b1_draw(seat);
		all_gone = all_gone && s->flight == BF_GONE;
	}
	return all_gone;
}

static void mod_bonus_frame(void)
{
	const unsigned e = g_bn.e;

	if (g_bn.state == BN_OFF)
		return;
	for (unsigned seat = 0; seat < SEATS; seat++)          /* (the players out of sight) */
		if (in_play(seat))
		{
			OBJECT(SEAT_OBJECT(seat))->screen_y = (uint16_t)-0x100;
			OBJECT(SEAT_OBJECT(seat))->y = (uint32_t)(-0x100 << 8);
		}
	switch (g_bn.state)
	{
	case BN_TITLE_CARD:
		if (g_bn.board_y < 0)           /* (the board rising: 3 a frame, until its scroll goes round) */
		{
			g_bn.board_y += 3;
			if (g_bn.board_y >= 0)
			{
				g_bn.board_y = 0;
				g_bn.buttons = bn_put(0u, BN_PIECES, 0xC8u, 0x100, 0xB0, 0x40, true);
				if (g_bn.which == 1u)   /* (the first player's character showing how, in the TV, a press every 4
				                           frames: its balloon at 9C, its pump at AE, E8 up) */
					for (unsigned seat = 0; seat < SEATS && seat < BN_SEATS; seat++)
						if (in_play(seat))
						{
							typeof(g_bn.s[0]) *d = &g_bn.s[BN_DEMO];

							d->played = true;
							b1_seat_set_up(BN_DEMO, 0u, seat);
							bn_off(&d->head);
							bn_off(&d->glove);
							bn_off(&d->hose);
							bn_off(&d->pump);
							d->x = 0x9C;
							d->glove_x = 0xAE;
							d->y = 0xE8;
							b1_draw(BN_DEMO);
							b1_pump(BN_DEMO, 0u);
							break;
						}
				if (g_bn.which == 2u)   /* (the first player's figure showing how, in the TV, as the computer
				                           would play it) */
					for (unsigned seat = 0; seat < SEATS && seat < BN_SEATS; seat++)
						if (in_play(seat))
						{
							g_bn.s[BN_DEMO].played = true;
							bn2_seat_set_up(BN_DEMO, 0u, seat);
							g_bn.s[BN_DEMO].x = g_bn.s[BN_DEMO].head_x = 0xA8;
							g_bn.s[BN_DEMO].z = 0x28;
							g_bn.s[BN_DEMO].st = B2_LEVEL;
							bn2_put(BN_DEMO);
							break;
						}
			}
			mod_stage_picture_y(g_bn.board_y, 0);
		}
		else            /* (HIT BUTTONS blinking: 32 frames in 64, as the frame count goes) */
		{
			const unsigned phase = (unsigned)((tmnt_board.frame & 0x60u) >> 5);

			if (phase & 1u)
			{
				g_bn.hints = bn_put(g_bn.hints, BN_PIECES, 0xBBu, 0x100, 0xB0, 0x20, true);
				g_bn.rays = bn_put(g_bn.rays, BN_PIECES, 0xBCu, 0x100, 0xB0, 0x20, true);
			}
			else
			{
				bn_off(&g_bn.hints);
				bn_off(&g_bn.rays);
			}
			if (g_bn.s[BN_DEMO].head && g_bn.which == 2u)
				bn2_seat(BN_DEMO, true, bn2_random());
			else if (g_bn.s[BN_DEMO].head)
			{
				b1_blow(BN_DEMO, (tmnt_board.frame & 3u) == 0u, bn2_random());
				if (g_bn.pump_count < 0x80u)
					g_bn.pump_count++;
				if (g_bn.pumped && g_bn.pump_count > 0x20u)
				{
					g_bn.pump_count = 0u;
					effect(0x2900u, 0u);
				}
				g_bn.pumped = false;
			}
		}
		if (e == BN_TITLE_WAIT + 1u)    /* (its title, spoken) */
		{
			g_bn.title = bn_put(0u, BN_PIECES, g_bn.which == 1u ? 0xC1u : 0xC0u, g_bn.which == 1u ? 0x100 : 0x110, 0xB0, 0x68, true);
			effect(g_bn.which == 1u ? 0x3F30u : 0x3F31u, 0u);
		}
		{
			bool skip = false;

			for (unsigned seat = 0; seat < SEATS && e >= BN_SKIP; seat++)
				skip = skip || bn_pressed(seat);
			if (skip || e + 1u >= BN_INTRO)
			{
				bn_log(skip ? "its title card skipped" : "its title card over");
				bn_contest_start();
				return;
			}
		}
		break;
	case BN_READY:
		for (unsigned seat = 0; g_bn.which == 2u && seat < BN_SEATS; seat++)
			if (g_bn.s[seat].shown)
				bn2_seat(seat, false, 0u);
		if (e + 1u >= (g_bn.which == 1u ? 0x60u : 0x64u))
		{
			for (unsigned seat = 0; seat < BN_SEATS; seat++)
				g_bn.s[seat].st = B2_LEVEL;
			mod_music(g_bn.which == 1u ? 0x8900u : 0x8A00u);
			g_bn.ready_count = 0xA0u;
			for (unsigned seat = 0; seat < BN_SEATS; seat++)
			{
				g_bn.s[seat].presses = 0u;
				g_bn.s[seat].wait = 0u;
			}
			g_bn.state = BN_CONTEST;
			g_bn.e = 0u;
			bn_log("GO");
			return;
		}
		break;
	case BN_CONTEST:        /* (for now: presses counted, the computer's every 6 frames, until its time is up) */
		if (g_bn.ready_count)
		{
			if (g_bn.ready_count == 0xA0u)
				effect(0x3F33u, 0u);
			if (--g_bn.ready_count)
				g_bn.sign = bn_put(g_bn.sign, BN_PIECES, 0x87u, 0xE8, 0x11C, 0, false);
			else
				bn_off(&g_bn.sign);
		}
		{
			bool full = false;

			if (g_bn.which == 2u)   /* (each seat in turn, the first full ending it) */
			{
				const unsigned random = bn2_random();

				for (unsigned seat = 0; seat < BN_SEATS && !full; seat++)
					if (g_bn.s[seat].shown)
						full = bn2_seat(seat, true, random);
			}
			else            /* (bonus 1: all blowing, a full balloon ending it) */
				full = b1_blow_all(true);
			if (!full && e + 1u < BN_TIME)
				break;
		}
		{
			bn_off(&g_bn.sign);
			for (unsigned seat = 0; seat < BN_SEATS; seat++)
			{
				g_bn.s[seat].result = g_bn.which == 2u ? g_bn.s[seat].level >> 8 : (b1_size(&g_bn.s[seat]) - 0xA0u) >> 2;
				if (g_bn.which == 1u && g_bn.s[seat].shown)
					b1_pump(seat, 0u);
			}
			mod_music(0x8800u);
			g_bn.time_left = e + 1u < BN_TIME ? BN_TIME - (e + 1u) : 0u;
			g_bn.state = BN_RESULTS;
			g_bn.results_state = 0u;
			g_bn.e = 0u;
			bn_log("its results");
			return;
		}
		break;
	case BN_RESULTS:
		for (unsigned seat = 0; g_bn.which == 2u && seat < BN_SEATS; seat++)    /* (their reactions ending) */
			if (g_bn.s[seat].shown)
				bn2_seat(seat, false, 0u);
		if (bn_results())
		{
			g_bn.state = g_bn.which == 2u ? BN_POSES : BN_FLY;
			g_bn.posed = 0u;
			g_bn.e = 0u;
			return;
		}
		break;
	case BN_FLY:            /* (bonus 1's balloons topped up, then flying off; its reward, and on) */
		if (b1_finish())
		{
			bn_reward();
			bn_over();
			return;
		}
		break;
	case BN_POSES:          /* (bonus 2's end poses, a seat a frame; 10 frames; its reward; 64 frames) */
		if (g_bn.posed < BN_SEATS)
		{
			while (g_bn.posed < BN_SEATS && !g_bn.s[g_bn.posed].shown)
				g_bn.posed++;
			if (g_bn.posed < BN_SEATS)
				bn2_end_pose(g_bn.posed++);
			g_bn.e = 0u;
			return;
		}
		if (e == 10u)
			bn_reward();
		if (e >= 10u + 64u)
		{
			g_bn.state = BN_CAR;
			g_bn.e = 0u;
			return;
		}
		break;
	case BN_CAR:            /* (the scene after it: the family in their car on the road to Channel 6, as there,
		                       post_bonus_2_scene: its tune (A0), 128 frames, the road going by, 96 frames; attack or
		                       jump skips it) */
		if (e == 0u)
		{
			/* (the family not played left out of the car, a strip each, as that game's second blank) */
			static const int k_strips[4][4] = { { 0, 0, 9, 32 }, { 27, 0, 9, 32 }, { 9, 0, 9, 32 }, { 18, 0, 9, 32 } };

			bn_clear_sprites();
			mod_stage_fix_clear();
			mod_stage_pictures(4, 5);
			mod_stage_picture_x(32, 0);
			mod_stage_picture_wide(0);      /* (the family cut at its edges, as there: no wider) */
			g_bn.car_back = 0x120 << 8;
			g_bn.car_front = 0;
			g_bn.car_sign = 0x80 << 8;
			mod_stage_picture_y(g_bn.car_back >> 8, 0);
			mod_stage_blank(family_absent());
			mod_stage_blank_rects(k_strips);
			mod_music(0u);
			mod_music(0xA000u);
			g_bn.sign = bn_put(0u, BN_MISC, 4u, 0xE0, 0x80, 0x110, true);
			g_bn.car_timer = 0u;
			bn_log("the road to Channel 6");
		}
		else
		{
			bool skip = false;

			for (unsigned seat = 0; seat < SEATS; seat++)
				skip = skip || bn_pressed(seat);
			if (skip || g_bn.car_timer >= 96u)
			{
				bn_over();
				return;
			}
			if (e >= 128u && g_bn.car_front < (0x20 << 8))
			{
				g_bn.car_back -= 0x80;
				g_bn.car_front += 0x40;
				g_bn.car_sign -= 0x80;
				mod_stage_picture_y(g_bn.car_back >> 8, g_bn.car_front >> 8);
				g_bn.sign = bn_put(g_bn.sign, BN_MISC, 4u, 0xE0, g_bn.car_sign >> 8, 0x110, false);
			}
			else if (e >= 128u)
				g_bn.car_timer++;
		}
		break;
	default:                /* (a moment, and the next stage) */
		if (e >= 64u)
		{
			bn_over();
			return;
		}
		break;
	}
	if (g_bn.tag_time && --g_bn.tag_time == 0u)     /* (the tags gone 255 frames on) */
		for (unsigned seat = 0; seat < BN_SEATS; seat++)
			bn_off(&g_bn.s[seat].tag);
	g_bn.e++;
}

/* Dreamland's closing scene, as there (its scenes/stage_ends.c, stage_6_end and stage_6_wake): 128 frames after the
   players stand still the stage's tune gives way to its end's (AB) and everything but the players' panels is lit
   whiter and whiter (a step every 8 frames: that game's palette job of kind 5, 0EFF), 512 frames in all; then, the
   dream over, the family lies waking on the lake's bank (Springfield Butte's map scene's area 3, in Dreamland's file:
   the bank and the family over it, its water's colours going round, effects 12 and 13), the bank waving under them
   (its dream's wave, dream_wave_fade_out: each line of it put across by a sine of its line and the wave's phase,
   which goes on 2 a frame, at C0 for 64 frames, then 2 less a frame to nothing), 192 frames; attack or jump skips it
   after 96. (There its second bonus stage follows: here the turtle game's stages.) */
#define DW_WHITEN       128u
#define DW_WAKE         (128u + 512u)
#define DW_HOLD         64u
#define DW_SKIP         96u
#define DW_LENGTH       192u
static struct
{
	bool on;
	unsigned e, size;
	uint8_t phase;
} g_dw;

static void dreamland_closing_start(void)
{
	memset(&g_dw, 0, sizeof(g_dw));
	g_dw.on = true;
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "frame %llu: Dreamland's closing scene starts\n", (unsigned long long)tmnt_board.frame);
}

static void dreamland_closing_over(void)
{
	g_dw.on = false;
	mod_stage_wave(NULL);
	mod_stage_whiten(0);
	mod_stage_picture(0, 0);
	mod_boss_reset();
	mod_music(0u);
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "frame %llu: Dreamland's closing scene is over\n", (unsigned long long)tmnt_board.frame);
	mod_simpsons_stage_closed();
}

/* the wave's sine of an angle (256 to a turn) times its size, as there (wave_sine: its table of cosines, the same
   as its boss's chain's) */
static int dw_sine(unsigned angle, unsigned size)
{
	const unsigned q = angle & 0x3Fu;
	const int value = (int)((db_byte(0x35FA3u + ((angle & 0x40u) ? q : 0x3Fu - q)) * size) >> 8);

	return (angle & 0x80u) ? -value : value;
}

static void dreamland_closing(void)
{
	const unsigned e = g_dw.e;

	if (!g_dw.on)
		return;
	if (e == DW_WHITEN)
	{
		mod_music(0u);
		mod_music(0xAB00u);
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "frame %llu: Dreamland's closing scene: the dream grows white\n", (unsigned long long)tmnt_board.frame);
	}
	if (e >= DW_WHITEN && e < DW_WAKE)
		mod_stage_whiten((int)((e - DW_WHITEN) / 8u));
	if (e >= DW_WAKE)
	{
		int16_t lines[256];

		for (unsigned seat = 0; seat < SEATS; seat++)   /* (the players out of sight) */
			if (in_play(seat))
			{
				OBJECT(SEAT_OBJECT(seat))->screen_y = (uint16_t)-0x100;
				OBJECT(SEAT_OBJECT(seat))->y = (uint32_t)(-0x100 << 8);
			}
		if (e == DW_WAKE)
		{
			for (uint32_t object = OBJECT_ADDRESS(4); object < OBJECT_ADDRESS(60); object += 0x50u)
				if (OBJECT(object)->flags != 0u && ((OBJECT(object)->kind & 0x7Fu) == GOON_KIND || (OBJECT(object)->kind & 0x7Fu) == 0x7Du))
				{
					goon_of(object)->hat = 0u;
					remove_object(object);
				}
			mod_stage_whiten(0);
			mod_stage_pictures(1, 2);
			mod_stage_blank(family_absent());
			mod_boss_effect(MOD_DREAM_BANK_A);
			mod_boss_effect(MOD_DREAM_BANK_B);
			g_dw.size = 0xC0u;
			g_dw.phase = 0u;
			if (getenv("TMNT_GOONS_LOG"))
				fprintf(stderr, "frame %llu: Dreamland's closing scene: the family wakes\n", (unsigned long long)tmnt_board.frame);
		}
		if (e >= DW_WAKE + DW_SKIP)     /* (attack or jump skips it from here) */
			for (unsigned seat = 0; seat < SEATS; seat++)
				if (in_play(seat) && ((player_inputs(seat) & (uint8_t)~player_inputs_last_frame(seat)) & 0x30u) != 0u)
				{
					dreamland_closing_over();
					return;
				}
		for (unsigned line = 0; line < 256u; line++)
			lines[line] = (int16_t)dw_sine(((unsigned)g_dw.phase - line) * 2u & 0xFFu, g_dw.size);
		mod_stage_wave(g_dw.size ? lines : NULL);
		g_dw.phase = (uint8_t)(g_dw.phase - 2u);
		if (e >= DW_WAKE + DW_HOLD && g_dw.size != 0u)
			g_dw.size -= 2u;
		if (e + 1u >= DW_WAKE + DW_LENGTH)
		{
			dreamland_closing_over();
			return;
		}
	}
	g_dw.e++;
}

/* Dreamland's backdrop and sprites, as there (its dreamland_scroll): its sky (layer A) scrolls up a line a frame
   without end, going round in its height, and its clouds (layer B) and the sprites with them bob a pixel every 8
   frames, 4 up over 32 frames and 4 down over the next */
static void dreamland_scroll(void)
{
	static unsigned step;
	unsigned bob;

	if (!mod_dreamland())
		return;
	bob = (step & 0x20u) ? 3u - ((step & 31u) >> 3) : ((step & 31u) >> 3) + 1u;
	mod_stage_layer_wrap(0, 1);
	mod_stage_layer_offset(0, 0, (int)(step & 0xFFu));
	mod_stage_layer_offset(1, 0, (int)bob);
	mod_stage_sprite_offset((int)bob);
	step++;
}

/* everything on a stage of raised floors (mod_raised_floors) put on the floor under it each frame: as its players are
   (src/system/mod_simpsons_stage.c, mod_simpsons_lift) */
static void butte_floor(void)
{
	if (!mod_raised_floors())
		return;
	for (uint32_t object = OBJECT_ADDRESS(4); object < OBJECT_ADDRESS(40); object += 0x50u)
		mod_simpsons_lift(object, (OBJECT(object)->flags & 1u) != 0u && OBJECT(object)->routine != 0u
			&& ((OBJECT(object)->kind & 0x7Fu) == GOON_KIND ? goon_of(object)->hat == 0u && goon_of(object)->type != 75u  /* (its
				                                                                   bear goes about its arena by its own code) */
				&& goon_of(object)->type != C6B_TYPE    /* (as Channel 6's boss) */
				&& (!animal(goon_of(object)->type) || obstacle(goon_of(object)->type))         /* (and its things to throw) */
				/* (nor a ninja on its run and jump up, which finds its own floor: ninja_in; nor the lift's riders) */
				&& !(OBJECT(object)->routine == NINJA_IN && goon_of(object)->paces == W_HOP)
				&& !(OBJECT(object)->routine == GOON_IN && goon_of(object)->paces == E_RIDE && goon_of(object)->step >= 40u)
				: foot_kind(object, false)));
}

static void butte_colours(void)
{
	if (!mod_butte())
		return;
	if (!mod_boss_effect_on(MOD_BUTTE_WATER))
		mod_boss_effect(MOD_BUTTE_WATER);       /* (the river's: its stage_5_begin's palette request 0F; again after
		                                           the stage's load puts the colours back) */
	mod_boss_shade(5u);
}

/* Channel 6's (that game's stage_7_begin and stage_7_next_part): its studio's lights going round all through it
   (its palette request 29: again after the stage's load puts the colours back), and its tune's second part (9B) once
   the camera is at 610. Before that the second part comes with its robot (robot.c's set-up plays it), at its moon set;
   there, once the robots are beaten and nobody is about (its list's cleared_wave event, here a lock of none: the screen
   at 3A0 or past it), the stage's tune again, and two goons come in, one that keeps away from the right and a goon
   from the left, of one life each, 48 nearer than the event (its children 3 and 4). */
static struct
{
	bool robots, cleared, props;
	unsigned part;
	/* (its moon set's props: each one's object, its fall in (its height and its speed up, 256ths; 0 landed), its
	   creep's speeds, and its frames of leaving) */
	struct { uint32_t object; int32_t z, zs, xs, ys; unsigned zoom, leaving; } prop[2];
} g_c6;

/* its tune's parts (that game's stage_music_lists, its scene 9's): the stage's, the robot's, the stage's again, its
   second half's, its boss's */
static void channel6_tune(unsigned part)
{
	static const uint16_t k_parts[5] = { 0x9300, 0x9B00, 0x9300, 0xDD00, 0xDC00 };

	g_c6.part = part < 4u ? part : 4u;
	if (!getenv("TMNT_GOONS_NO_TUNE"))
		mod_music(k_parts[g_c6.part]);
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "frame %llu: Channel 6's tune goes on to its part %u\n", (unsigned long long)tmnt_board.frame, g_c6.part);
}

static void channel6_tune_next(void)
{
	channel6_tune(g_c6.part + 1u);
}

static void channel6_robot(void)
{
	if (g_c6.robots || g_c6.cleared)
		return;
	g_c6.robots = true;
	channel6_tune(1u);
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "frame %llu: Channel 6's robot brings its tune\n", (unsigned long long)tmnt_board.frame);
}

/* ---- the team-ups' speech balloons ----

   When two of the other game's characters team up (src/system/mod_team.c) that game shows a balloon over the pair,
   the line of the one who says it, 80 frames (its speech_balloons_2, the set B1's 10 to 13), 128 over the pair's feet;
   on its first stage, for Marge and Homer or Bart and Lisa, the hint how to use the pair (B1's 00) in its place at
   the pair's first press, blinking 48 frames on and 16 off, 256 frames. It goes with the pair's leader, whose object is the pair's. */
static struct { uint32_t object; uint16_t left; bool hint; } g_tb[SEATS];

void mod_team_balloon(unsigned leader, unsigned speaker, int hint)
{
	const uint32_t player = SEAT_OBJECT(leader & 7u);

	leader &= 7u;
	if (g_tb[leader].object != 0u && (OBJECT(g_tb[leader].object)->kind & 0x7Fu) == GOON_KIND
		&& goon_of(g_tb[leader].object)->hat == KT_HAT && goon_of(g_tb[leader].object)->type == TB_TYPE)
		kt_gone(g_tb[leader].object, goon_of(g_tb[leader].object));
	g_tb[leader].object = kt_make_of(TB_TYPE, 0u, leader, (int16_t)OBJECT(player)->screen_x, (int16_t)OBJECT(player)->screen_y - 1,
		OBJECT(player)->height_whole + 0x50u, hint ? 0u : 1u + (speaker & 3u));
	g_tb[leader].left = hint ? 0x100u : 0x50u;
	g_tb[leader].hint = hint != 0;
	if (g_tb[leader].object)
		goon_of(g_tb[leader].object)->timer = 0u;
}

static void tb_run(uint32_t object, goon *t)
{
	const unsigned leader = t->bob & 7u;
	const uint32_t player = SEAT_OBJECT(leader);

	if (g_tb[leader].object != object || g_tb[leader].left == 0u || --g_tb[leader].left == 0u || !in_play(leader))
	{
		if (g_tb[leader].object == object)
			g_tb[leader].object = 0u;
		kt_gone(object, t);
		return;
	}
	OBJECT(object)->x += (uint32_t)(((int16_t)OBJECT(player)->screen_x - (int16_t)OBJECT(object)->screen_x) * 256);
	OBJECT(object)->y += (uint32_t)(((int16_t)OBJECT(player)->screen_y - 1 - (int16_t)OBJECT(object)->screen_y) * 256);
	OBJECT(object)->height = (uint16_t)((OBJECT(player)->height_whole + 0x50u) << 8);
	if (g_tb[leader].hint)
		OBJECT(object)->flags = (uint8_t)((OBJECT(object)->flags & ~0x80u) | ((0x100u - g_tb[leader].left) % 0x40u < 0x30u ? 0x80u : 0u));
}

#define C6_PROP_TYPE 109u
static int c7_depth(int y);
static bool sm_wall(uint32_t object, int xs, int ys);
static unsigned db_direction(int dx, int dy);
static int db_cos(unsigned d);
static int db_sin(unsigned d);
static void channel6_frame(void)
{
	static bool second;

	if (!mod_channel6())
	{
		second = false;
		memset(&g_c6, 0, sizeof(g_c6));
		return;
	}
	if (!mod_boss_effect_on(MOD_CHANNEL6_LIGHTS))
		mod_boss_effect(MOD_CHANNEL6_LIGHTS);
	if (mod_simpsons_camera_x() < 0x100)
	{
		second = false;
		memset(&g_c6, 0, sizeof(g_c6));
	}
	/* (its moon set's props, that game's bouncing_prop, its list's stage event's children: one, or two with three
	   players or more, things to pick up and throw at the robots, 96 and 32 left of the screen's middle there) */
	if (g_c6.robots && !g_c6.props && mod_simpsons_camera_x() >= 0x3A0)
	{
		g_c6.props = true;
		for (unsigned each = 0; each < (players() >= 3u ? 2u : 1u); each++)
		{
			g_c6.prop[each].object = springfield_put(C6_PROP_TYPE, (each ? 0xE0 : 0xA0) + 0x20, c7_depth(0xC0), 0x40u, 0u, 0u, 0u);
			g_c6.prop[each].z = 0x40 << 8;          /* (it falls in from 64 up, small, rising first: 2 a frame up, its
			                                           own gravity 16) */
			g_c6.prop[each].zs = 0x200;
			g_c6.prop[each].zoom = 0xFFu;
		}
	}
	for (unsigned each = 0; each < 2u; each++)
	{
		const uint32_t object = g_c6.prop[each].object;
		goon *g;

		if (object == 0u)
			continue;
		g = goon_of(object);
		if (OBJECT(object)->flags == 0u || (OBJECT(object)->kind & 0x7Fu) != GOON_KIND || g->type != C6_PROP_TYPE || g->hat != 0u)
		{
			g_c6.prop[each].object = 0u;    /* (thrown and gone) */
			continue;
		}
		if (g_c6.prop[each].zs != 0 || g_c6.prop[each].z != 0)  /* (falling in: nearer as it comes, growing) */
		{
			g_c6.prop[each].zs -= 0x10;
			g_c6.prop[each].z += g_c6.prop[each].zs;
			OBJECT(object)->y -= 0x80u;
			if (g_c6.prop[each].zoom > 0x47u)
				g_c6.prop[each].zoom -= 8u;
			if (g_c6.prop[each].z <= 0)
			{
				g_c6.prop[each].z = g_c6.prop[each].zs = 0;
				g_c6.prop[each].zoom = 0x40u;
			}
			g->zoom = (uint8_t)(g_c6.prop[each].zoom == 0x40u ? 0u : g_c6.prop[each].zoom);
			OBJECT(object)->height = (uint16_t)(((uint16_t)OBJECT(object)->floor_height << 8) + (uint32_t)g_c6.prop[each].z);
			continue;
		}
		if (g->step != 30u)             /* (carried or thrown: the players') */
			continue;
		if (g_c6.cleared)               /* (the robots beaten: it rises and shrinks away, 64 frames) */
		{
			g->zoom = (uint8_t)(0x40u + 2u * g_c6.prop[each].leaving);
			OBJECT(object)->height = (uint16_t)(OBJECT(object)->height + 0x100u);
			if (++g_c6.prop[each].leaving >= 0x40u)
			{
				g->zoom = 0u;
				remove_object(object);
				g_c6.prop[each].object = 0u;
			}
			continue;
		}
		if ((tmnt_board.frame & 0x3Fu) == 0u)   /* (every 64 frames it heads for a place 64 beside the nearest player,
		                                           half a pixel a frame; none within 64 of one) */
		{
			const unsigned nearest = nearest_player(object);

			g_c6.prop[each].xs = g_c6.prop[each].ys = 0;
			if (nearest < NOBODY)
			{
				const int dx = across(object, SEAT_OBJECT(nearest)) + (each ? -0x40 : 0x40), dy = in_depth(object, SEAT_OBJECT(nearest));

				if (abs(across(object, SEAT_OBJECT(nearest))) >= 0x40 || abs(dy) >= 0x40)
				{
					const unsigned direction = db_direction(dx, dy);

					g_c6.prop[each].xs = db_cos(direction) * 0x10 / 16;
					g_c6.prop[each].ys = db_sin(direction) * 0x10 / 16;
				}
			}
		}
		if (!sm_wall(object, g_c6.prop[each].xs, g_c6.prop[each].ys))
		{
			OBJECT(object)->x += (uint32_t)g_c6.prop[each].xs;
			OBJECT(object)->y += (uint32_t)g_c6.prop[each].ys;
		}
	}
	if (g_c6.robots && !g_c6.cleared && mod_simpsons_camera_x() >= 0x3A0 && springfield_enemies() == 0u)
	{
		const int depth = 256 - (184 + 48) + (mod_simpsons_camera_y() - 16);

		g_c6.cleared = true;
		if (!second)
			channel6_tune(2u);
		springfield_put(34u, MOD_SCREEN_RIGHT + 16, depth < 0x10 ? 0x10 : depth, 0u, E_PLAIN, 0u, 2u);
		springfield_put(0u, MOD_SCREEN_LEFT - 16, depth < 0x10 ? 0x10 : depth, 0u, E_PLAIN, 0u, 2u | 1u);
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "frame %llu: Channel 6's moon set is cleared: its tune again, and two goons\n",
				(unsigned long long)tmnt_board.frame);
	}
	if (!second && mod_simpsons_camera_x() >= 0x610)
	{
		second = true;
		channel6_tune_next();
	}
}

/* ---- Channel 6's boss ----

   That game's seventh stage's boss, the kabuki actor with his spear (its bosses/stage_7_boss.c, type 37), and his four
   helpers (stage_7_boss_helper.c): the sliding doors along the stage's back, 64 apart from 91F across it, behind
   the stage's front layer as he is until he is out. Once the screen has stopped at the stage's end its tune goes on
   to its last part (DC) and the two middle doors slide apart, then all four, a pixel a frame; he comes forward from
   72 behind their line, a quarter of a pixel a frame, poses there as the doors slide shut (60 frames, then 64), and
   fights.
   He walks at his target (kept 64 frames, then the nearest standing player; a point 32 to his side of it, 1.5 a
   frame). Facing it, further than 64 across from it, once he has walked his wait by the players (256, 224, 192, 160
   frames) he charges: spinning his spear, 2 a frame for 160 frames, his heading turning toward the nearest player a
   256th of a turn a frame, striking all the while (a sound every 64 frames), then 32 frames still. Within 64 across
   and 8 in depth of it he swings his spear (its sound 6A; on its marked frame it strikes, a blow that knocks down),
   at once by a chance by the players (16, 32, 64, 96 in 256) or when he has lost 20 or more since his last, else
   after 32 frames; then 16 frames to recover. With his target down he stands on guard until one is up.
   Hit, he flashes (his palette effect 28, the sound 66) and flinches; the third hit, or a blow of that game's kind
   13, sends him jumping away to the screen's other half (3 a frame, 9 up) or, by a chance by the players (64, 128,
   192, 192 in 256 that he jumps), knocks him down (3 a frame away from his target, 4 up): he lies 64 frames and gets
   up. A knock that lands him with his life at or under the players' mark (64, 32, 16, 0; his life 224, 16 more a
   player past four) is his last: his defeat's tune (98), every ninja about gone in its smoke, he lies 192 frames,
   cries (3F3B), blinks out 192 more, and the stage is over. His colours go by his life as the other bosses'
   (boss_shade_by_vitality, row 4).
   Every 512 frames a door turns over (its sound 60) and a ninja steps out of it (ninja_in's W_STEP): from a door
   by chance and the next ones on, as many as there may be about (one, two with three players or more, one more
   every two players past that) less the enemies there are. */
#define C6B_X           0x96F           /* (his place across the stage; his doors' from 91F on, 40 apart) */
#define C6B_DOORS_X     0x91F
#define C6B_BACK        C6B_LINE        /* (his arena in depth: C8 to 78 up the screen there) */
#define C6B_FRONT       (C6B_LINE - 0x50)
#define C6B_LEFT        0x8B0           /* (and across the stage) */
#define C6B_RIGHT       0xA0F
#define C6B_LINE        (0xC8 - 0x88 + mod_simpsons_camera_y())         /* (the doors' line: C8 up the screen there) */
enum { CA_WALK, CA_SWING, CA_SPIN, CA_FLINCH, CA_KNOCKED, CA_GET_UP, CA_BEATEN, CA_GUARD, CA_JUMP, CA_AIR, CA_LYING, CA_POSE,
	CA_DOOR, CA_DOOR_2, CA_DOOR_TURN, CA_DOOR_2_TURN };
enum { CS_WAIT, CS_OPEN, CS_OPEN_WIDE, CS_FORWARD, CS_POSE, CS_POSE_WAIT, CS_WALK, CS_WIND_UP, CS_SWING, CS_RECOVER, CS_CHARGE,
	CS_CHARGE_END, CS_JUMP, CS_JUMP_FALL, CS_JUMP_LAND, CS_IDLE, CS_FLINCH, CS_KNOCKED, CS_LIE, CS_GET_UP, CS_BEATEN, CS_BLINK };
static const uint8_t k_c6b_beaten[4] = { 0x40, 0x20, 0x10, 0x00 };       /* (stage_7_boss_beaten_health_by_players) */
static const uint8_t k_c6b_pieces[4] = { 0x20, 0x26, 0x29, 0x2C };       /* (his gauge's piece by the players) */
static const uint16_t k_c6b_charge_waits[4] = { 0x100, 0xE0, 0xC0, 0xA0 };
static const uint8_t k_c6b_quick[4] = { 0x10, 0x20, 0x40, 0x60 };
static const uint8_t k_c6b_jumps[4] = { 0x40, 0x80, 0xC0, 0xC0 };

static struct
{
	uint32_t object;
	bool put, beaten;
	uint8_t full, last_life, hits, target_wait;
	unsigned shade;
	unsigned walk_time, throw_wait, charge_time;
	unsigned heading;               /* (his charge's, 256 a turn) */
} g_c6b;
/* (his doors, from the left: each one's slide, a pixel a frame its way for the frames left, and its turn's frames left) */
static struct
{
	bool put;
	uint32_t object[4];
	int8_t way[4];
	uint8_t left[4], turn[4];
} g_c6d;

static void c6b_log(uint32_t object, const char *what)
{
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "goon %u frame %llu: Channel 6's boss %s (life %u)\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame, what, goon_of(object)->life);
}

static void c6b_state(uint32_t object, goon *g, unsigned state, unsigned wait, int animation)
{
	stand_still(object);
	if (animation >= 0)
		replay(object, g, (unsigned)animation);
	g->step = (uint8_t)state;
	g->timer = (uint8_t)wait;
	g->lying = (uint16_t)(animation >= 0 ? time_of((unsigned)animation) : 0u);     /* (its animation's frames left) */
}

static bool c6b_over(goon *g)
{
	return g->lying == 0u || --g->lying == 0u;
}

/* a door's slide started; whether it is sliding or turning */
static void c6b_slide(unsigned door, int way, unsigned distance)
{
	g_c6d.way[door] = (int8_t)way;
	g_c6d.left[door] = (uint8_t)distance;
}

static bool c6b_door_busy(unsigned door)
{
	return g_c6d.left[door] != 0u || g_c6d.turn[door] != 0u;
}

/* one of his doors: its slide, and its turn over (then shut again) */
static void c6b_door_run(uint32_t object, goon *t)
{
	const unsigned door = t->variant & 3u;

	if (g_c6d.left[door] != 0u)
	{
		OBJECT(object)->x = (uint32_t)((int32_t)OBJECT(object)->x + g_c6d.way[door] * 256);
		g_c6d.left[door]--;
	}
	if (g_c6d.turn[door] != 0u && --g_c6d.turn[door] == 0u)
		kt_look(object, (door < 2u ? CA_DOOR : CA_DOOR_2) - 1u);
}

/* a ninja out of a door, which turns over: none while it slides or turns, or with no room for one */
static void c6b_throw(unsigned door)
{
	const uint32_t at = g_c6d.object[door];
	const unsigned own = g_block;
	unsigned look;

	if (!g_c6d.put || at == 0u || c6b_door_busy(door))
		return;
	if (!springfield_put(14u, (int16_t)OBJECT(at)->screen_x, C6B_LINE, 0x20u, 1u + W_STEP, 0u, 0u))
		return;
	look = (door < 2u ? CA_DOOR_TURN : CA_DOOR_2_TURN) - 1u;
	kt_look(at, look);
	g_block = C6B_TYPE;
	g_c6d.turn[door] = (uint8_t)time_of(look + 1u);
	g_block = own;
	effect(0x6000u, 0u);
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "frame %llu: Channel 6's boss's door %u turns over: a ninja steps out\n", (unsigned long long)tmnt_board.frame, door);
}

/* every 512 frames, his doors' ninjas: as many as there may be about less the enemies there are (himself apart) */
static void c6b_order_throws(uint32_t object)
{
	const unsigned about_now = springfield_enemies(), others = about_now ? about_now - 1u : 0u, allowed = ((players_all() - 1u) >> 1) + 1u;
	unsigned door = roll(object) & 3u;

	if (++g_c6b.throw_wait < 0x200u)
		return;
	g_c6b.throw_wait = 0u;
	for (unsigned about = others; about < allowed && about < others + 4u; about++, door++)
		c6b_throw(door & 3u);
}

/* every ninja about gone in its smoke (that game's ninjas_dismissed) */
static void c6b_dismiss(void)
{
	const unsigned own = g_block;

	for (uint32_t object = OBJECT_ADDRESS(4); object < OBJECT_ADDRESS(60); object += 0x50u)
	{
		goon *g = goon_of(object);

		if (OBJECT(object)->flags == 0u || (OBJECT(object)->kind & 0x7Fu) != GOON_KIND || g->hat != 0u || g->type < 13u || g->type > 15u
			|| OBJECT(object)->routine == LEAVE)
			continue;
		g_block = g->block ? g->block : g->type;
		stand_still(object);
		OBJECT(object)->height_speed = 0;
		OBJECT(object)->flags = (uint8_t)((OBJECT(object)->flags & 0x40u) | 0x81u);
		replay(object, g, N_VANISH);
		g->timer = (uint8_t)time_of(N_VANISH);
		OBJECT(object)->routine = LEAVE;
	}
	g_block = own;
}

/* the nearest player standing (not down); NOBODY with none */
static unsigned c6b_nearest(uint32_t object)
{
	unsigned nearest = NOBODY;
	int least = 0;

	for (unsigned player = 0; player < SEATS; player++)
	{
		int distance;

		if (!in_play(player) || OBJECT(SEAT_OBJECT(player))->routine == 4u)
			continue;
		distance = abs(across(object, SEAT_OBJECT(player))) + abs(in_depth(object, SEAT_OBJECT(player)));
		if (nearest == NOBODY || distance < least)
		{
			nearest = player;
			least = distance;
		}
	}
	return nearest;
}

/* his target kept its 64 frames while it stands, then the nearest; false with nobody standing */
static bool c6b_pick_target(uint32_t object, goon *g)
{
	const unsigned nearest = c6b_nearest(object);

	if (nearest >= NOBODY)
		return false;
	if (g->target < NOBODY && in_play(g->target) && OBJECT(SEAT_OBJECT(g->target))->routine != 4u && g_c6b.target_wait != 0u)
	{
		g_c6b.target_wait--;
		return true;
	}
	g_c6b.target_wait = 0x40u;
	g->target = (uint8_t)nearest;
	return true;
}

/* on guard, out of the blows' reach, until a player stands */
static void c6b_idle(uint32_t object, goon *g)
{
	OBJECT(object)->flags &= (uint8_t)~0x0Eu;
	c6b_state(object, g, CS_IDLE, 0u, CA_GUARD);
}

/* he stands, open to the blows, and walks on */
static void c6b_stand(uint32_t object, goon *g)
{
	OBJECT(object)->flags |= 0x02u;
	OBJECT(object)->flags &= (uint8_t)~0x0Cu;
	c6b_state(object, g, CS_WALK, 0u, CA_WALK);
	if (!c6b_pick_target(object, g))
		c6b_idle(object, g);
}

/* his blow, out: his swing's (on its marked frame) or his charge's (all the while); it knocks down */
static void c6b_strike(uint32_t object)
{
	OBJECT(object)->damage = 0x303u;
	OBJECT(object)->attack = (uint8_t)(((OBJECT(object)->flags & 0x40u) ? 0x80u : 0u) | 4u);
	OBJECT(object)->flags &= (uint8_t)~8u;
	OBJECT(object)->flags |= 4u;
}

/* (his arena's sides, across the stage and in depth: a speed that takes him out of it is stopped) */
static void c6b_keep_in(uint32_t object)
{
	const int x = (int16_t)OBJECT(object)->screen_x - 0x20 + mod_simpsons_camera_x() + (OBJECT(object)->x_speed >> 8);
	const int y = (int16_t)OBJECT(object)->screen_y + (OBJECT(object)->y_speed >> 8);

	if ((x <= C6B_LEFT && OBJECT(object)->x_speed < 0) || (x >= C6B_RIGHT && OBJECT(object)->x_speed > 0))
		OBJECT(object)->x_speed = 0;
	if ((y <= C6B_FRONT && OBJECT(object)->y_speed < 0) || (y >= C6B_BACK && OBJECT(object)->y_speed > 0))
		OBJECT(object)->y_speed = 0;
}

/* his floor: the stage's where he is (its platform, 32 up) */
static void c6b_floor(uint32_t object, bool grounded)
{
	const int cell = mod_simpsons_floor_under(object);

	if (cell >= 0 && cell != 0xFF)
		OBJECT(object)->floor_height = (uint8_t)(8 * cell);
	if (grounded)
	{
		OBJECT(object)->height = (uint16_t)((uint16_t)OBJECT(object)->floor_height << 8);
		OBJECT(object)->height_speed = 0;
	}
}

static void c6b_enter(uint32_t object, goon *g)
{
	const unsigned life = 0xE0u + 0x10u * (players_all() - players());

	memset(&g_c6b, 0, sizeof(g_c6b));
	g_c6b.object = object;
	g_c6b.put = true;
	OBJECT(object)->flags = 0x81u;          /* (shown, out of the blows' reach) */
	OBJECT(object)->health_bars = 0x40u;
	OBJECT(object)->health = 0x10u;
	OBJECT(object)->depth = 8u;
	OBJECT(object)->floor_height = 0x20u;
	OBJECT(object)->height = 0x20u << 8;
	g->life = (uint8_t)(life < 0xFFu ? life : 0xFFu);
	g_c6b.full = g_c6b.last_life = g->life;
	g_c6b.shade = 5u;
	mod_boss_reset();
	g->front = 2u;                          /* (behind the stage's front layer, as his doors) */
	g->target = NOBODY;
	c6b_state(object, g, CS_WAIT, 0u, CA_WALK);
	OBJECT(object)->routine = KABUKI;
	c6b_log(object, "waits behind his doors");
}

/* knocked down: away from his target (or from his hitter), 3 a frame, 4 up */
static void c6b_knock(uint32_t object, goon *g, int from_x)
{
	const int x = (int16_t)OBJECT(object)->screen_x;

	if (g->target < NOBODY && in_play(g->target))
		from_x = (int16_t)OBJECT(SEAT_OBJECT(g->target))->screen_x;
	c6b_state(object, g, CS_KNOCKED, 0u, CA_KNOCKED);
	OBJECT(object)->x_speed = (int16_t)(from_x >= x ? -0x300 : 0x300);
	OBJECT(object)->height_speed = 0x400;
}

static void c6b_hit(uint32_t object, goon *g)
{
	const uint32_t attacker = 0x60000u | OBJECT(object)->attacker;
	const bool by_player = is_seat_object(attacker);
	const unsigned move = (OBJECT(object)->hit & 0x7Fu) % 12u;
	const unsigned blow = g->thrown_blow ? g->thrown_blow : by_player ? player_blow(seat_of(attacker), move) : 0u;
	const unsigned takes = blow_takes(by_player, blow ? blow >> 8 : 4u);
	const int from_x = by_player ? (int16_t)OBJECT(attacker)->screen_x : (int16_t)OBJECT(object)->screen_x;

	g->thrown_blow = 0u;
	OBJECT(object)->routine = KABUKI;
	OBJECT(object)->health_bars = 0x40u;
	OBJECT(object)->health = 0x10u;
	OBJECT(object)->flags &= (uint8_t)~0x0Eu;
	OBJECT(object)->height_speed = 0;
	g->hitter = by_player ? (uint8_t)(seat_of(attacker) + 1u) : 0u;
	g->life = (uint8_t)(g->life > takes ? g->life - takes : 0u);
	effect(0x6600u, 0xA8u);
	mod_boss_effect(MOD_CHANNEL6_HIT);      /* (his flash) */
	c6b_log(object, "is hit");
	if (g->life == 0u)
	{
		c6b_knock(object, g, from_x);
		return;
	}
	if ((blow & 0xFFu) != 0x13u && g_c6b.hits != 2u)
	{
		g_c6b.hits++;
		c6b_state(object, g, CS_FLINCH, 0u, CA_FLINCH);
		return;
	}
	g_c6b.hits = 0u;
	if (k_c6b_jumps[players() - 1u] < roll(object))
	{
		c6b_knock(object, g, from_x);
		return;
	}
	/* (his jump away, to the screen's other half: facing the side he leaves) */
	c6b_state(object, g, CS_JUMP, 0u, CA_JUMP);
	if ((int16_t)OBJECT(object)->screen_x <= 0x100)
	{
		OBJECT(object)->flags |= 0x40u;
		OBJECT(object)->x_speed = 0x300;
	}
	else
	{
		OBJECT(object)->flags &= (uint8_t)~0x40u;
		OBJECT(object)->x_speed = -0x300;
	}
	OBJECT(object)->height_speed = 0x900;
	c6b_log(object, "jumps away");
}

/* his colours by his life, as the other bosses' (boss_shade_by_vitality, row 4) */
static void c6b_shade(goon *g)
{
	const unsigned piece = k_c6b_pieces[players() - 1u];
	const uint8_t over = (uint8_t)(g->life - (uint8_t)(g_c6b.full - 5u * piece));
	unsigned level = 1u, threshold = piece;

	if (g->life == 0u)
		g_c6b.shade = 0u;
	else if (over < 0x80u)
	{
		while (threshold < over && level < 5u)
		{
			threshold += piece;
			level++;
		}
		if (level < g_c6b.shade)
			g_c6b.shade = level;
	}
	mod_boss_shade(g_c6b.shade);
}

/* a frame of his walk: a charge, a swing, his guard, or on at his target */
static void c6b_walk(uint32_t object, goon *g)
{
	const bool left = (OBJECT(object)->flags & 0x40u) != 0u;
	uint32_t target;
	int dx, dy;

	if ((g->target >= NOBODY || !in_play(g->target)) && !c6b_pick_target(object, g))
	{
		c6b_idle(object, g);
		return;
	}
	target = SEAT_OBJECT(g->target);
	dx = across(object, target);
	dy = in_depth(object, target);
	if ((dx > 0) == left)                   /* (turned away from it: he turns) */
		g_c6b.walk_time++;
	else if (abs(dx) > 0x40)
	{
		if (g_c6b.walk_time >= k_c6b_charge_waits[players() - 1u])
		{
			const unsigned nearest = c6b_nearest(object);
			const uint32_t at = nearest < NOBODY ? SEAT_OBJECT(nearest) : target;

			g_c6b.walk_time = 0u;
			c6b_state(object, g, CS_CHARGE, 0u, CA_SPIN);
			c6b_strike(object);
			g_c6b.heading = db_direction(across(object, at), in_depth(object, at));
			db_speed(object, g_c6b.heading, 0x40);
			g_c6b.charge_time = 0xA0u;
			c6b_log(object, "charges");
			return;
		}
		g_c6b.walk_time++;
	}
	else if (abs(dy) > 8)
		g_c6b.walk_time++;
	else if (OBJECT(target)->routine == 4u)
	{
		c6b_idle(object, g);
		return;
	}
	else                                    /* (in reach: his swing, at once or after 32 frames) */
	{
		c6b_state(object, g, CS_WIND_UP, 0u, CA_WALK);
		face(object, dx);
		if (k_c6b_quick[players() - 1u] <= roll(object) && (uint8_t)(g_c6b.last_life - g->life) < 0x14u)
			g->timer = 0x20u;
		else
			g_c6b.last_life = g->life;
		return;
	}
	if (!c6b_pick_target(object, g))
	{
		c6b_idle(object, g);
		return;
	}
	target = SEAT_OBJECT(g->target);
	dx = across(object, target);
	dy = in_depth(object, target);
	play(object, g, CA_WALK);
	db_speed(object, db_direction(dx + (dx < 0 ? 0x20 : -0x20), dy), 0x30);
	face(object, dx);
	c6b_keep_in(object);
	move_object(object);
}

static void c6b(uint32_t object, goon *g)
{
	const uint8_t state = g->step;

	c6b_shade(g);
	if (state >= CS_WALK && state < CS_BEATEN && g->life != 0u)
		c6b_order_throws(object);
	if (state >= CS_WALK)
		c6b_floor(object, state != CS_JUMP && state != CS_JUMP_FALL && state != CS_KNOCKED);
	/* (in his jump away the shadow that game leaves on the floor under him, its sprites' in-air one: here the turtle
	   game's own, which an object in the air has; his knocks have none there either, nor his coming in) */
	if (state == CS_JUMP || state == CS_JUMP_FALL)
		OBJECT(object)->contacts |= 0x80u;
	else
		OBJECT(object)->contacts &= 0x7Fu;
	switch (state)
	{
	case CS_WAIT:           /* (until the screen has stopped at the stage's end: its tune's last part, the middle doors apart) */
		if (mod_simpsons_camera_x() < mod_simpsons_camera_most() - 1 || !g_c6d.put)
			break;
		channel6_tune_next();
		c6b_slide(1u, -1, 0x40u);
		c6b_slide(2u, 1, 0x40u);
		g->step = CS_OPEN;
		c6b_log(object, "has his doors opened");
		break;
	case CS_OPEN:           /* (then all four) */
		if (c6b_door_busy(1u))
			break;
		c6b_slide(0u, -1, 0x40u);
		c6b_slide(1u, -1, 0x40u);
		c6b_slide(2u, 1, 0x40u);
		c6b_slide(3u, 1, 0x40u);
		g->step = CS_OPEN_WIDE;
		break;
	case CS_OPEN_WIDE:      /* (open: he comes forward) */
		if (c6b_door_busy(1u))
			break;
		OBJECT(object)->y_speed = -0x40;
		g->step = CS_FORWARD;
		break;
	case CS_FORWARD:        /* (at their line: out in front of the stage's layers, his pose; the doors shut) */
		move_object(object);
		if ((int16_t)OBJECT(object)->screen_y > C6B_LINE)
			break;
		g->front = 0u;
		c6b_slide(0u, 1, 0x40u);
		c6b_slide(1u, 1, 0x80u);
		c6b_slide(2u, -1, 0x80u);
		c6b_slide(3u, -1, 0x40u);
		c6b_state(object, g, CS_POSE, 0u, CA_POSE);
		c6b_log(object, "comes out");
		break;
	case CS_POSE:
		if (c6b_over(g))
			c6b_state(object, g, CS_POSE_WAIT, 0x40u, -1);
		break;
	case CS_POSE_WAIT:
		if (--g->timer == 0u)
			c6b_stand(object, g);
		break;
	case CS_WALK:
		c6b_walk(object, g);
		break;
	case CS_WIND_UP:        /* (his wait, then his swing) */
		if (g->timer != 0u)
		{
			g->timer--;
			break;
		}
		effect(0x6A00u, 0u);
		c6b_state(object, g, CS_SWING, 0u, CA_SWING);
		c6b_strike(object);
		c6b_log(object, "swings his spear");
		break;
	case CS_SWING:
		if (!c6b_over(g))
			break;
		OBJECT(object)->flags &= (uint8_t)~0x0Cu;
		c6b_state(object, g, CS_RECOVER, 0x10u, CA_WALK);
		break;
	case CS_RECOVER:
	case CS_CHARGE_END:
		if (--g->timer == 0u)
			c6b_stand(object, g);
		break;
	case CS_CHARGE:
		{
			const unsigned nearest = c6b_nearest(object);

			if ((tmnt_board.frame & 0x3Fu) == 0u)
				effect(0x7600u, 0u);
			if (--g_c6b.charge_time == 0u || nearest >= NOBODY)
			{
				stand_still(object);
				OBJECT(object)->flags &= (uint8_t)~0x0Cu;
				g->timer = 0x20u;
				g->step = CS_CHARGE_END;
				break;
			}
			{
				const uint32_t at = SEAT_OBJECT(nearest);
				const unsigned toward = db_direction(across(object, at), in_depth(object, at));

				if (toward != g_c6b.heading)
					g_c6b.heading = (g_c6b.heading + (((toward - g_c6b.heading) & 0x80u) ? 0xFFu : 1u)) & 0xFFu;
			}
			db_speed(object, g_c6b.heading, 0x40);
			if (((g_c6b.heading + 0x40u) & 0x80u) != 0u)
				OBJECT(object)->flags |= 0x40u;
			else
				OBJECT(object)->flags &= (uint8_t)~0x40u;
			OBJECT(object)->attack = (uint8_t)(((OBJECT(object)->flags & 0x40u) ? 0x80u : 0u) | 4u);
			if ((g_c6b.charge_time & 0x1Fu) == 0u)  /* (his blow out again: it strikes all the while there) */
				OBJECT(object)->flags &= (uint8_t)~8u;
			c6b_keep_in(object);
			move_object(object);
		}
		break;
	case CS_JUMP:           /* (up; his animation over, in the air) */
		c6b_keep_in(object);
		if (fall(object, 0x60))
		{
			c6b_state(object, g, CS_JUMP_LAND, 0u, CA_GUARD);
			break;
		}
		if (c6b_over(g))
		{
			replay(object, g, CA_AIR);
			g->step = CS_JUMP_FALL;
		}
		break;
	case CS_JUMP_FALL:
		c6b_keep_in(object);
		if (fall(object, 0x60))
			c6b_state(object, g, CS_JUMP_LAND, 0u, CA_GUARD);
		break;
	case CS_JUMP_LAND:
	case CS_GET_UP:
	case CS_FLINCH:
		if (c6b_over(g))
			c6b_stand(object, g);
		break;
	case CS_IDLE:
		if (c6b_nearest(object) < NOBODY)
			c6b_stand(object, g);
		break;
	case CS_KNOCKED:        /* (down: beaten with his life at the players' mark or under it; else he lies 64 frames) */
		c6b_keep_in(object);
		if (!fall(object, 0x60))
			break;
		stand_still(object);
		if (g->life > k_c6b_beaten[players() - 1u])
		{
			c6b_state(object, g, CS_LIE, 0x40u, CA_LYING);
			break;
		}
		g->life = 0u;
		c6b_state(object, g, CS_BEATEN, 0xC0u, CA_BEATEN);
		c6b_dismiss();
		mod_music(0u);
		mod_music(0x9800u);             /* (his defeat's tune) */
		if (g->hitter && g->hitter <= 4u)
			queue_job((uint16_t)(0x400u | TABLE8(attack_hit_jobs, 3u - ((g->hitter - 1u) & 3u))));
		else if (g->hitter)
			add_point_to_score(SEAT_RECORD(g->hitter - 1u) + 6u);
		if (g->hitter)    /* (and the Japanese set's own for it: JAPANESE SCORES) */
			japanese_points(g->hitter - 1u, 8u);
		c6b_log(object, "is beaten");
		break;
	case CS_LIE:
		if (--g->timer == 0u)
			c6b_state(object, g, CS_GET_UP, 0u, CA_GET_UP);
		break;
	case CS_BEATEN:         /* (he lies 192 frames, cries, and blinks out 192 more) */
		if (--g->timer != 0u)
			break;
		effect(0x3F3Bu, 0u);
		g->step = CS_BLINK;
		g->timer = 0xC0u;
		break;
	case CS_BLINK:
		OBJECT(object)->flags ^= 0x80u;
		if (--g->timer != 0u)
			break;
		mod_music(0x9600u);
		g_c6b.beaten = true;
		mod_boss_reset();
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "frame %llu: Channel 6's boss is gone\n", (unsigned long long)tmnt_board.frame);
		mod_simpsons_stage_won();
		remove_object(object);
		break;
	}
}

/* His doors put in before the screen comes to them (shut: the two on the left the set's 07, the others its 08; 32 up,
   on the floor's back edge), and he himself once it is 64 from the stage's end, 72 behind their line */
static void channel6_boss_frame(void)
{
	if (!mod_channel6() || mod_simpsons_camera_x() < 0x100)
	{
		memset(&g_c6b, 0, sizeof(g_c6b));
		memset(&g_c6d, 0, sizeof(g_c6d));
		return;
	}
	if (!g_c6d.put && C6B_DOORS_X - mod_simpsons_camera_x() + 0x20 < MOD_SCREEN_RIGHT + 0x60)
	{
		g_c6d.put = true;
		for (unsigned door = 0; door < 4u; door++)
		{
			const uint32_t object = kt_make_of(C6B_TYPE, door, 0u, C6B_DOORS_X + 0x40 * (int)door - mod_simpsons_camera_x() + 0x20,
				C6B_LINE, 0x20u, (door < 2u ? CA_DOOR : CA_DOOR_2) - 1u);

			g_c6d.object[door] = object;
			if (object == 0u)
			{
				g_c6d.put = false;
				continue;
			}
			goon_of(object)->front = 2u;
			goon_of(object)->timer = 0u;
		}
		if (!g_c6d.put)                 /* (no room for all four: again next frame) */
			for (unsigned door = 0; door < 4u; door++)
				if (g_c6d.object[door] != 0u)
				{
					kt_gone(g_c6d.object[door], goon_of(g_c6d.object[door]));
					g_c6d.object[door] = 0u;
				}
		if (g_c6d.put && getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "frame %llu: Channel 6's boss's doors are put in\n", (unsigned long long)tmnt_board.frame);
	}
	if (!g_c6b.put && !g_c6b.beaten && !getenv("TMNT_NO_BOSS") && mod_simpsons_camera_x() >= mod_simpsons_camera_most() - 0x40)
		g_c6b.put = springfield_put(C6B_TYPE, C6B_X - mod_simpsons_camera_x() + 0x20, C6B_LINE + 72, 0x20u, 0u, 0u, 0u) != 0u;
}

/* ---- Channel 6's closing scenes ----

   After its boss, as there (its stage_7_closing_scene: story scripts 33 to 37 and the two tracks of
   scenes/stage_7_scenes.c), from once the players stand still, its frames counted from there:
   - the family cheers 192 frames, the screen's height going up to 31 (a quarter of a pixel a frame); then each walks
     to its mark at the platform's front (2 a frame) and stands;
   - from 192 the curtain is drawn across the stage (its sound 83): six panels of two halves from 848 across the
     stage, 2 a frame, the first to A28, each next one starting 48 frames later and stopping 96 short of the last;
   - at 320 Smithers runs by in front of the platform with Maggie, 3 a frame (his steps' sound every 16 frames),
     to the helicopter, where the two of them are at its window from then on;
   - from 417 the screen goes right, 2 a frame, to its stop (A4F), the family walking with it; off the platform's end
     each hops down and walks on; past 9B0 the helicopter's sound (7A), which is in the stage's map there with its
     rotors, its window and the face on its side over it;
   - two frames after the screen has passed 9E8 the helicopter starts to rise, its speed 2/256 a frame more each
     frame; past A00 (T) the family stops, startled; the line "MAGGIE!" 30 frames and those of the family there
     call (3F08, 3F0A, 3F09, 3F0B, 4 frames apart); at T + 34 each runs to its place under the helicopter; at T + 98
     (or there sooner) it jumps, and from T + 110 hangs on and rises with it; at T + 334 the scene is over.
   Then its end scene (stage_7_end): the power plant from afar (its map's area 1, stage8.bin's 'CLF2'), the small
   helicopter with the family under it flying right, 2 a frame, climbing and shrinking once past the middle; after
   240 frames it comes back in far off from the right, half a pixel a frame, slowing its climb, and from 130 across
   sinks toward the plant for 256 frames. From its frame 128 on attack or jump skips it. Then the stage is closed.
   The family is the players' characters (a turtle by its seat, kf_who), drawn by their own animations
   (mod/tools/mapping.py, CHANNEL6_CLOSING); the players themselves are out of sight meanwhile. Places are that
   game's: across, its object x and its camera's, 20 more on this screen; in depth, its y up the screen less 88, and
   the camera's height. */
#define C7_HELICOPTER_X 2600            /* (the stage's map from here on is the helicopter alone: what rises) */
enum { C7_CHEER, C7_WALK, C7_STAND, C7_HOP, C7_STARTLED, C7_RUN, C7_HANG, C7_SMALL, C7_LOOKS_EACH };
enum { C7_WINDOW = 4 * C7_LOOKS_EACH, C7_TAIL_ROTOR, C7_ROTOR, C7_FACE, C7_FAR, C7_CURTAIN, C7_CURTAIN_LOW, C7_SMITHERS, C7_LINE };
enum { C7S_CHEER, C7S_TO_MARK, C7S_STAND, C7S_ALONG, C7S_HOP, C7S_ON, C7S_STARTLED, C7S_TO_PLACE, C7S_JUMP, C7S_HANG };
/* (that game's sets by who a player is, kf_who: Lisa, Bart, Marge, Homer) */
static const uint8_t k_c7_set[4] = { 3, 2, 0, 1 };
/* (by the set: Marge, Homer, Bart, Lisa: the marks at the platform's front, the places under the helicopter and how
   each hangs there, its y up the screen and its height; the riders' places under the small helicopter, near and far) */
static const int16_t k_c7_marks[4][2] = { { 0x100, 0x7C }, { 0xE0, 0x78 }, { 0xC0, 0x7C }, { 0xA0, 0x78 } };
static const int16_t k_c7_places[4] = { 0x12C, 0x110, 0xF4, 0xD8 };
static const uint8_t k_c7_hang[4][2] = { { 0xA6, 5 }, { 0xA4, 2 }, { 0xA6, 4 }, { 0xA6, 0x14 } };
static const int16_t k_c7_riders[4][2] = { { 0x30, 0x178 }, { 0x20, 0x17C }, { 0x15, 0x180 }, { 0x07, 0x184 } };
static const struct { int16_t x, z; } k_c7_parts[4] = { { 0x269, -9 }, { 0x2F8, 0x30 }, { 0x2A8, 0x50 }, { 0x2B8, 0x10 } };

static struct
{
	bool on, end, done;             /* (the scene on the stage; its end scene; both over, until the stage is left) */
	unsigned t, e;
	bc_actor family[SEATS], part[4], curtain[12], smithers, line;
	uint8_t step[SEATS], set[SEATS];
	uint16_t wait[SEATS];
	unsigned cue, T;                /* (the frames the screen passed 9E8 and A00; 0 not yet) */
	int32_t lift, lift_speed;       /* (the helicopter's rise, 256ths) */
	bool sounded, stopped;
	/* (the end scene: the helicopter's place there, its speeds and its zoom, 256ths; its leg, 0 near, 1 far, 2 sinking) */
	bc_actor far, rider[4];
	int32_t x, z, xs, zs;
	unsigned zoom, leg, leg_wait;
} g_c7;

static void c7_log(const char *what)
{
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "frame %llu: Channel 6's closing scene: %s\n", (unsigned long long)tmnt_board.frame, what);
}

/* (one put in at a place on this screen, its depth and its height) */
static void c7_put(bc_actor *a, unsigned look, int screen_x, int depth, int z)
{
	memset(a, 0, sizeof(*a));
	a->object = kt_make_of(C7_TYPE, KT_SCENE, 0u, screen_x, depth, z > 0 ? (unsigned)z : 0u, look);
	a->z = z << 8;
	a->on = a->object != 0u;
	if (a->on)
		goon_of(a->object)->timer = 0u;
}

static void c7_family_look(unsigned seat, unsigned look)
{
	bc_look(&g_c7.family[seat], C7_LOOKS_EACH * g_c7.set[seat] + look);
}

/* (a place of that game's on the screen, now: across the stage, and in depth) */
static int c7_across(int stage_x)
{
	return stage_x - mod_simpsons_camera_x() + 0x20;
}

static int c7_depth(int y)
{
	return y - 0x88 + mod_simpsons_camera_y();
}

/* one of the family toward a place on the screen, 2 a frame; true once it is within 6 of it */
static bool c7_walk_to(bc_actor *a, int screen_x, int depth)
{
	const int dx = screen_x - (int16_t)OBJECT(a->object)->screen_x, dy = depth - (int16_t)OBJECT(a->object)->screen_y;
	const int ax = abs(dx), ay = abs(dy), length = ax > ay ? ax + ay / 2 : ay + ax / 2;

	if ((ax < 6 && ay < 6) || length == 0)
	{
		a->xs = a->ys = 0;
		return true;
	}
	a->xs = dx * 0x200 / length;
	a->ys = dy * 0x200 / length;
	bc_face(a, dx);
	return false;
}

static void channel6_end_start(void);

/* its start: the stage engine's, once the players stand still (src/system/mod_simpsons_stage.c) */
static void channel6_closing_start(void)
{
	memset(&g_c7, 0, sizeof(g_c7));
	g_c7.on = true;
	for (unsigned seat = 0; seat < SEATS; seat++)
	{
		const uint32_t object = SEAT_OBJECT(seat);

		if (!in_play(seat))
			continue;
		g_c7.set[seat] = k_c7_set[kf_who(seat)];
		/* (on its floor: a player still in the air when the scene starts does not stay up there) */
		c7_put(&g_c7.family[seat], C7_LOOKS_EACH * g_c7.set[seat] + C7_CHEER, (int16_t)OBJECT(object)->screen_x,
			(int16_t)OBJECT(object)->screen_y, OBJECT(object)->floor_height);
		g_c7.step[seat] = C7S_CHEER;
	}
	/* (the helicopter's window, tail rotor, rotor and face, over the one in the stage's map) */
	for (unsigned part = 0; part < 4u; part++)
		c7_put(&g_c7.part[part], C7_WINDOW + part, c7_across(k_c7_parts[part].x + 0x8CF),
			c7_depth(0xD8) + (k_c7_parts[part].z < 0 ? k_c7_parts[part].z : 0), k_c7_parts[part].z);
	if (g_c7.part[0].on)            /* (nobody at its window until Smithers is there) */
		OBJECT(g_c7.part[0].object)->flags &= (uint8_t)~0x80u;
	mod_simpsons_camera_drive(true, 0, mod_simpsons_camera_y() < 31 ? 0x40 : 0);
	c7_log("starts");
}

/* a frame of one of the family, by its step (that game's story script 35) */
static void c7_member(unsigned seat)
{
	bc_actor *a = &g_c7.family[seat];
	const unsigned set = g_c7.set[seat], t = g_c7.t, T = g_c7.T;
	/* (two players of one character: the later ones a little aside) */
	const int aside = 10 * (int)(seat >= 4u ? 1u + (seat & 1u) : 0u);

	if (!a->on)
		return;
	switch (g_c7.step[seat])
	{
	case C7S_CHEER:
		if (t < 0xC0u)
			break;
		c7_family_look(seat, C7_WALK);
		g_c7.wait[seat] = 0x60u;
		g_c7.step[seat] = C7S_TO_MARK;
		break;
	case C7S_TO_MARK:
		if (c7_walk_to(a, k_c7_marks[set][0] + 0x20 - aside, c7_depth(k_c7_marks[set][1]) + aside / 2) || --g_c7.wait[seat] == 0u)
		{
			a->xs = a->ys = 0;
			c7_family_look(seat, C7_STAND);
			bc_face(a, 1);
			g_c7.step[seat] = C7S_STAND;
		}
		break;
	case C7S_STAND:         /* (until the screen sets off: along with it, to the platform's end) */
		if (t < 0x19Fu)
			break;
		c7_family_look(seat, C7_WALK);
		bc_face(a, 1);
		a->xs = 0x200;
		g_c7.step[seat] = C7S_ALONG;
		break;
	case C7S_ALONG:
		{
			const int cell = mod_simpsons_floor_under(a->object);

			if (cell > 0 && cell != 0xFF && T == 0u)
				break;
			c7_family_look(seat, C7_HOP);
			a->zs = 0x200;
			a->az = -0x60;
			g_c7.step[seat] = C7S_HOP;
		}
		break;
	case C7S_HOP:
		if (a->z > 0x100)
			break;
		a->z = 0;
		a->zs = a->az = 0;
		c7_family_look(seat, C7_WALK);
		g_c7.step[seat] = C7S_ON;
		break;
	case C7S_ON:
		if (T == 0u || t < T + 2u)
			break;
		a->xs = 0;
		c7_family_look(seat, C7_STARTLED);
		g_c7.step[seat] = C7S_STARTLED;
		break;
	case C7S_STARTLED:
		if (t < T + 0x22u)
			break;
		c7_family_look(seat, C7_RUN);
		g_c7.wait[seat] = (uint16_t)(0x40u + (unsigned)mod_wide_right() / 2u);
		g_c7.step[seat] = C7S_TO_PLACE;
		break;
	case C7S_TO_PLACE:
		if (c7_walk_to(a, c7_across(k_c7_places[set] + 0xA45) - aside, c7_depth(0xA8)) || --g_c7.wait[seat] == 0u)
		{
			a->xs = a->ys = 0;
			c7_family_look(seat, C7_HANG);
			a->zs = 0x400;
			a->az = -0x60;
			g_c7.step[seat] = C7S_JUMP;
		}
		break;
	case C7S_JUMP:          /* (up; at T + 110 it has hold of the helicopter's skid, and rises with it) */
		if (a->z <= 0 && a->zs < 0)
		{
			a->z = 0;
			a->zs = a->az = 0;
		}
		if (t < T + 0x6Eu)
			break;
		OBJECT(a->object)->y += (uint32_t)((c7_depth(k_c7_hang[set][0]) - (int16_t)OBJECT(a->object)->screen_y) * 256);
		a->z = k_c7_hang[set][1] << 8;
		a->zs = 0xF0;
		a->az = 2;
		g_c7.step[seat] = C7S_HANG;
		break;
	default:
		break;
	}
	if (a->z > (0xF0 << 8))         /* (past the screen's top) */
	{
		bc_end(a);
		return;
	}
	bc_move(a);
}

static void channel6_closing(void)
{
	const unsigned t = g_c7.t;
	/* (WIDE shows so much more at the right: what goes by where the screen is comes that much sooner, and it stops
	   that much short, the map's end at its side) */
	const int camera = mod_simpsons_camera_x() + mod_wide_right();

	if (!mod_channel6())            /* (the stage left: nothing of it stays) */
	{
		if (g_c7.on || g_c7.end || g_c7.done)
		{
			memset(&g_c7, 0, sizeof(g_c7));
			mod_stage_lift(0, 0);
		}
		return;
	}
	if (g_c7.done)                  /* (over: the players stay out of sight on the black screen until the next stage) */
		for (unsigned seat = 0; seat < SEATS; seat++)
			if (in_play(seat))
			{
				OBJECT(SEAT_OBJECT(seat))->screen_y = (uint16_t)-0x100;
				OBJECT(SEAT_OBJECT(seat))->y = (uint32_t)(-0x100 << 8);
			}
	if (!g_c7.on)
		return;
	for (unsigned seat = 0; seat < SEATS; seat++)  /* (the players are not in it: out of sight) */
		if (in_play(seat))
		{
			OBJECT(SEAT_OBJECT(seat))->screen_y = (uint16_t)-0x100;
			OBJECT(SEAT_OBJECT(seat))->y = (uint32_t)(-0x100 << 8);
		}
	/* (the screen: up to its height, then from 417 right to its stop) */
	if (!g_c7.stopped)
	{
		if (t >= 0x1A1u && camera >= 0xA4F)
		{
			g_c7.stopped = true;
			mod_simpsons_camera_drive(true, 0, 0);
		}
		else
			mod_simpsons_camera_drive(true, t >= 0x1A1u ? 0x200 : 0, mod_simpsons_camera_y() < 31 ? 0x40 : 0);
	}
	if (t == 0xC0u)         /* (the curtain's panels, each at the first's start) */
	{
		for (unsigned panel = 0; panel < 12u; panel++)
			c7_put(&g_c7.curtain[panel], (panel & 1u) ? C7_CURTAIN_LOW : C7_CURTAIN, c7_across(0x848), c7_depth(0x90),
				(panel & 1u) ? 0x20 : 0x50);
		effect(0x8300u, 0u);
		c7_log("its curtain is drawn");
	}
	if (t >= 0xC0u && t < 0xC0u + 0xF0u)
		for (unsigned panel = 0; panel < 12u; panel++)
			if (g_c7.curtain[panel].on && t - 0xC0u >= 0x30u * (panel / 2u) && panel / 2u < 5u)
				OBJECT(g_c7.curtain[panel].object)->x += 0x200u;
	if (t == 0x140u)        /* (Smithers, from past the screen's left side) */
	{
		c7_put(&g_c7.smithers, C7_SMITHERS, (0x21 < MOD_SCREEN_LEFT - 0x20 ? 0x21 : MOD_SCREEN_LEFT - 0x20), c7_depth(0x70), 0);
		g_c7.smithers.xs = 0x300;
		c7_log("Smithers runs by with Maggie");
	}
	if (g_c7.smithers.on && (tmnt_board.frame & 0x0Fu) == 0u)
		effect(0x4A00u, 0u);
	bc_move(&g_c7.smithers);
	/* (there he is off the screen's right side before the helicopter is in sight; here, WIDE showing more, he is
	   gone once he is at it, and from then on he and Maggie are at its window) */
	if (g_c7.smithers.on && (int16_t)OBJECT(g_c7.smithers.object)->screen_x >= c7_across(k_c7_parts[0].x + 0x8CF) - 8 && t > 0x142u)
		bc_end(&g_c7.smithers);
	if (!g_c7.smithers.on && t > 0x142u && g_c7.part[0].on)
		OBJECT(g_c7.part[0].object)->flags |= 0x80u;
	if (!g_c7.sounded && camera >= 0x9B0)
	{
		g_c7.sounded = true;
		effect(0x7A00u, 0u);
	}
	if (g_c7.cue == 0u && camera > 0x9E8)
		g_c7.cue = t;
	if (g_c7.T == 0u && camera > 0xA00)
	{
		g_c7.T = t;
		c7_log("the family sees the helicopter");
	}
	if (g_c7.cue != 0u && t >= g_c7.cue + 2u)       /* (the helicopter rises, what is over it with it) */
	{
		if (g_c7.lift == 0)
			c7_log("the helicopter takes off");
		g_c7.lift_speed += 2;
		g_c7.lift += g_c7.lift_speed;
		mod_stage_lift(C7_HELICOPTER_X, g_c7.lift >> 8);
		for (unsigned part = 0; part < 4u; part++)
			if (g_c7.part[part].on)
			{
				const int z = (k_c7_parts[part].z > 0 ? k_c7_parts[part].z : 0) + (g_c7.lift >> 8);

				if (z > 0xF0)           /* (past the screen's top) */
					bc_end(&g_c7.part[part]);
				else
					OBJECT(g_c7.part[part].object)->height = (uint16_t)(((uint32_t)z << 8) | ((uint32_t)g_c7.lift & 0xFFu));
			}
	}
	if (g_c7.T != 0u)
	{
		const unsigned since = t - g_c7.T;

		if (since == 2u)
		{
			c7_put(&g_c7.line, C7_LINE, 0xD0 + 0x20, c7_depth(0x90), 0x50);
			c7_log("MAGGIE!");
		}
		if (since == 2u + 0x1Eu)
			bc_end(&g_c7.line);
		if (since == 4u || since == 8u || since == 12u || since == 16u)        /* (Marge, Bart, Homer, Lisa, those there) */
		{
			static const uint8_t k_order[4] = { 0, 2, 1, 3 };
			const unsigned set = k_order[(since - 4u) / 4u];

			for (unsigned seat = 0; seat < SEATS; seat++)
				if (g_c7.family[seat].on && g_c7.set[seat] == set)
				{
					effect(0x3F08u + set, 0u);
					break;
				}
		}
		if (since == 0x6Eu)
			c7_log("the family hangs on");
		if (since >= 0x14Eu)
		{
			for (unsigned seat = 0; seat < SEATS; seat++)
				bc_end(&g_c7.family[seat]);
			for (unsigned part = 0; part < 4u; part++)
				bc_end(&g_c7.part[part]);
			for (unsigned panel = 0; panel < 12u; panel++)
				bc_end(&g_c7.curtain[panel]);
			bc_end(&g_c7.smithers);
			bc_end(&g_c7.line);
			g_c7.on = false;
			if (getenv("TMNT_GOONS_LOG") || getenv("TMNT_STAGE_LOG"))
				fprintf(stderr, "frame %llu: Channel 6's closing scene is over\n", (unsigned long long)tmnt_board.frame);
			channel6_end_start();
			return;
		}
	}
	for (unsigned seat = 0; seat < SEATS; seat++)
		c7_member(seat);
	g_c7.t++;
}

/* (the end scene's helicopter and its riders put where they are: that game's place on the screen, its camera at 0
   there, whatever this one's height; a height past 240 up as depth) */
static void c7_end_place(bc_actor *a, int x, int z)
{
	const int height = z < 0 ? 0 : z > 0xF0 ? 0xF0 : z;

	if (!a->on)
		return;
	OBJECT(a->object)->x = (uint32_t)((spawn_x & ~0xFFu) + (uint32_t)((x + 0x20 - 0x1A0) * 256));
	OBJECT(a->object)->y = (uint32_t)((spawn_y & ~0xFFu) + (uint32_t)((0x80 - 0x88 + (z - height) - 0x100) * 256));
	OBJECT(a->object)->height = (uint16_t)(height << 8);
	goon_of(a->object)->zoom = (uint8_t)(g_c7.zoom < 0xFFu ? g_c7.zoom : 0xFFu);
	if (x < -0x80 || x > 0x1A0 + 0x80 + mod_wide_right() || z > 0x1C0)
		OBJECT(a->object)->flags &= (uint8_t)~0x80u;
	else
		OBJECT(a->object)->flags |= 0x80u;
}

static void channel6_end_start(void)
{
	unsigned present = 0u;

	for (unsigned seat = 0; seat < SEATS; seat++)
		if (in_play(seat))
			present |= 1u << k_c7_set[kf_who(seat)];
	for (uint32_t object = OBJECT_ADDRESS(4); object < OBJECT_ADDRESS(60); object += 0x50u)
		if (OBJECT(object)->flags != 0u && ((OBJECT(object)->kind & 0x7Fu) == GOON_KIND || (OBJECT(object)->kind & 0x7Fu) == 0x7Du))
		{
			goon_of(object)->hat = 0u;
			remove_object(object);
		}
	memset(&g_c6d, 0, sizeof(g_c6d));
	g_c6d.put = true;               /* (its boss's doors are gone with the rest: not put in again) */
	g_c7.end = true;
	g_c7.e = 0u;
	mod_stage_lift(0, 0);
	mod_stage_pictures(1, 0);
	mod_stage_picture_bars(1);
	mod_music(0u);
	effect(0x7A00u, 0u);
	/* (near: from past the screen's left side, 2 a frame; its riders under it) */
	g_c7.leg = 0u;
	g_c7.x = (0x10 - mod_wide_left()) << 8;
	g_c7.z = 0x80 << 8;
	g_c7.xs = 0x200;
	g_c7.zs = 0;
	g_c7.zoom = 0x40u;
	g_c7.leg_wait = 0xF0u + (unsigned)mod_wide_left() / 2u;
	c7_put(&g_c7.far, C7_FAR, 0, 0x80 - 0x88, 0x80);
	bc_face(&g_c7.far, -1);
	for (unsigned set = 0; set < 4u; set++)
		if (present & (1u << set))
		{
			c7_put(&g_c7.rider[set], C7_LOOKS_EACH * set + C7_SMALL, 0, 0x80 - 0x88, 0x83);
			bc_face(&g_c7.rider[set], -1);
		}
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "frame %llu: Channel 6's end scene starts\n", (unsigned long long)tmnt_board.frame);
}

static void channel6_end_over(void)
{
	bc_end(&g_c7.far);
	for (unsigned set = 0; set < 4u; set++)
		bc_end(&g_c7.rider[set]);
	g_c7.end = false;
	g_c7.done = true;
	mod_simpsons_camera_drive(false, 0, 0);
	mod_stage_picture(0, 0);
	mod_stage_picture_bars(0);
	mod_stage_black(1);             /* (nothing of the stage again: black until the next one starts) */
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "frame %llu: Channel 6's end scene is over\n", (unsigned long long)tmnt_board.frame);
	mod_simpsons_stage_closed();
}

static void channel6_end(void)
{
	if (!g_c7.end)
		return;
	for (unsigned seat = 0; seat < SEATS; seat++)
		if (in_play(seat))
		{
			OBJECT(SEAT_OBJECT(seat))->screen_y = (uint16_t)-0x100;
			OBJECT(SEAT_OBJECT(seat))->y = (uint32_t)(-0x100 << 8);
		}
	if (g_c7.e >= 0x80u)    /* (attack or jump skips it from here) */
		for (unsigned seat = 0; seat < SEATS; seat++)
			if (bn_pressed(seat))
			{
				channel6_end_over();
				return;
			}
	switch (g_c7.leg)
	{
	case 0:         /* (near: past E0 across it climbs, and shrinks a step every fourth frame; then far off, from the right) */
		if ((g_c7.x >> 8) >= 0xE0)
		{
			g_c7.zs += 4;
			if ((g_c7.e & 3u) == 0u)
				g_c7.zoom++;
		}
		if (--g_c7.leg_wait == 0u)
		{
			g_c7.leg = 1u;
			g_c7.x = (0x180 + mod_wide_right()) << 8;
			g_c7.z = 0xC0 << 8;
			g_c7.xs = -0x80;
			g_c7.zs = 0x80;
			g_c7.zoom = 0xC0u;
			bc_face(&g_c7.far, 1);
			for (unsigned set = 0; set < 4u; set++)
				bc_face(&g_c7.rider[set], 1);
		}
		break;
	case 1:         /* (its climb slowing; from 130 across, 256 frames more) */
		g_c7.zs = g_c7.zs > 0 ? g_c7.zs - 1 : 0;
		if ((g_c7.x >> 8) > 0x130)
		{
			if ((g_c7.e & 3u) == 0u)
				g_c7.zoom++;
			break;
		}
		g_c7.leg = 2u;
		g_c7.leg_wait = 0x100u;
		/* fall through */
	default:        /* (sinking toward the plant) */
		g_c7.zs--;
		if ((g_c7.e & 3u) == 0u)
			g_c7.zoom++;
		if (--g_c7.leg_wait == 0u)
		{
			channel6_end_over();
			return;
		}
		break;
	}
	g_c7.x += g_c7.xs;
	g_c7.z += g_c7.zs;
	c7_end_place(&g_c7.far, g_c7.x >> 8, g_c7.z >> 8);
	for (unsigned set = 0; set < 4u; set++)
		c7_end_place(&g_c7.rider[set], (g_c7.x >> 8) + (g_c7.leg != 0u ? k_c7_riders[set][1] - 0x180 : k_c7_riders[set][0] - 0x10),
			(g_c7.z >> 8) + (g_c7.leg != 0u ? 0 : 3));
	g_c7.e++;
}

/* ---- the Springfield Nuclear Power Plant ----

   That game's eighth and last stage (its stages/stage_8.c): so far its backdrop, its floor and its camera
   (stage9.bin), its entrance scene (pp_yard), and after it its opening, as there (its story scripts 5C and 5D, and
   its boss_door_stage_8), its frames counted from its start:
   - the family walks in from past the screen's left side, 2 a frame, behind the stage's front layer; from 97 the
     screen goes right with them, 2 a frame, along the plant's corridor and on past the wall at its end, which is of
     that layer: they go behind it;
   - at 312 the door into Mr. Burns' office opens (its sounds 60 and FD), the family in single file behind it by
     then (Marge, Homer, Bart, Lisa, 32 apart), and at 424 it shuts behind them;
   - once the screen is past 320 (frame 498) it stops, the players have their characters again where the family
     stands, the stage's tune stops, and the glints on the office's windows are put in (its list's type EF).
   The family is the players' characters (a turtle by its seat), drawn by their own walk (Channel 6's closing
   scenes' looks), the players themselves out of sight meanwhile. Its first boss follows (his section, below);
   the scene after him and its second are not here yet. */
#define PP_TYPE         99u
enum { PP_LET_GO, PP_LANDED, PP_LOOK, PP_TURN, PP_LOOKS_EACH };
enum { PP_SMITHERS = 4 * PP_LOOKS_EACH, PP_DOOR, PP_DOOR_OPEN, PP_DOOR_FRONT, PP_YARD_DOOR, PP_BURNS, PP_BURNS_2, PP_POSTER };
/* (by the set, Marge, Homer, Bart, Lisa: where each starts, from 20 across and A8 up the screen) */
static const int8_t k_pp_start[4][2] = { { 8, -0x10 }, { -0x18, -8 }, { 0x18, 8 }, { -8, 0x10 } };
static struct
{
	bool on, done;
	unsigned f;
	uint64_t done_frame;
	bc_actor family[SEATS], door, door_front, poster, portrait;
	unsigned portrait_f;
	uint8_t set[SEATS];
	/* (its entrance scene before it: the helicopter's way down, 256ths, the picture's rows and its speed; its riders, by
	   their set, each one's step, its count, its place there and its fall; the helicopter's four parts; Smithers; the
	   yard's door) */
	bool yard, yard_done, down;
	unsigned e;
	int32_t by, speed;
	bc_actor rider[4], part[4], smithers, yard_door;
	uint8_t rider_step[4], smithers_step;
	uint16_t rider_wait[4], smithers_wait;
	int32_t rider_x[4], rider_z[4], rider_zs[4], part_z[4], smithers_x, smithers_z, smithers_zs;
} g_pp;
/* (the riders' places under the helicopter, across and up, by their set; its parts', as Channel 6's closing scene's
   looks have them: its window, its tail rotor, its rotor, the face on its side) */
static const int16_t k_pp_riders[4][2] = { { 0xC8, 0xF0 }, { 0xA0, 0xF0 }, { 0x88, 0xF0 }, { 0x68, 0x100 } };
static const int16_t k_pp_parts[4][2] = { { 0x98, 0x150 }, { 0x140, 0x180 }, { 0xD8, 0x1B0 }, { 0xE8, 0x168 } };
static void pp_put(bc_actor *a, unsigned type, unsigned look, int screen_x, int depth, int z);

/* (one of the scene's put where it is: that game's place on the screen, 80 up it, its camera at 0; a height past 240
   as depth, and out of sight past the screen's top) */
static void pp_place(bc_actor *a, int x, int z)
{
	const int height = z < 0 ? 0 : z > 0xF0 ? 0xF0 : z;

	if (!a->on)
		return;
	OBJECT(a->object)->x = (uint32_t)((spawn_x & ~0xFFu) + (uint32_t)((x + 0x20 - 0x1A0) * 256));
	OBJECT(a->object)->y = (uint32_t)((spawn_y & ~0xFFu) + (uint32_t)((0x80 - 0x88 + (z - height) - 0x100) * 256));
	OBJECT(a->object)->height = (uint16_t)(height << 8);
	if (z > 0x150)
		OBJECT(a->object)->flags &= (uint8_t)~0x80u;
	else
		OBJECT(a->object)->flags |= 0x80u;
}

/* (a look of another block's for one of them, and its frames once through) */
static unsigned pp_look(bc_actor *a, unsigned type, unsigned look)
{
	const unsigned own = g_block;
	unsigned time;

	if (!a->on)
		return 1u;
	goon_of(a->object)->type = (uint8_t)type;
	kt_look(a->object, look);
	g_block = type;
	time = time_of(look + 1u);
	g_block = own;
	return time ? time : 1u;
}

static void pp_yard_over(void)
{
	for (unsigned each = 0; each < 4u; each++)
	{
		bc_end(&g_pp.rider[each]);
		bc_end(&g_pp.part[each]);
	}
	bc_end(&g_pp.smithers);
	bc_end(&g_pp.yard_door);
	mod_stage_picture(0, 0);
	mod_stage_picture_bars(0);
	mod_music(0u);
	g_pp.yard = false;
	g_pp.yard_done = true;
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "frame %llu: the power plant's entrance scene is over\n", (unsigned long long)tmnt_board.frame);
}

/* Its entrance scene, as there (its stage_8_start): the plant's yard (its map's area 0, stage9.bin's 'CLF2'), the
   Krusty Toys helicopter coming down into it (the picture over the yard's, 4 a frame at first, slower each frame, 224
   rows in 102 frames), its rotors, its window and the face on its side with it, the family hanging under it. Each
   lets go 49 down and drops to the yard (its voice as it lands), looks about 96 frames, turns, and runs off to the
   right, 3 a frame. Once the helicopter is down Smithers jumps out of it with Maggie, the yard's door opens as he
   lands (60), and he runs in; 128 frames after he is gone the scene is over. From its frame 64 attack or jump skips
   it. Then the opening. */
static void pp_yard(void)
{
	if (!g_pp.yard)         /* (its start) */
	{
		unsigned present = 0u;

		for (unsigned seat = 0; seat < SEATS; seat++)
			if (in_play(seat))
				present |= 1u << k_c7_set[kf_who(seat)];
		g_pp.yard = true;
		g_pp.down = true;
		g_pp.e = 0u;
		g_pp.by = 0x100 << 8;
		g_pp.speed = 0x400;
		mod_stage_pictures(1, 2);
		mod_stage_picture_y(0, 0x100);
		mod_stage_picture_bars(1);
		mod_music(0x9600u);
		for (unsigned set = 0; set < 4u; set++)
		{
			if (present & (1u << set))
			{
				pp_put(&g_pp.rider[set], C7_TYPE, C7_LOOKS_EACH * set + C7_HANG, 0, -8, 0);
				g_pp.rider_x[set] = k_pp_riders[set][0] << 8;
				g_pp.rider_z[set] = k_pp_riders[set][1] << 8;
			}
			pp_put(&g_pp.part[set], C7_TYPE, C7_WINDOW + set, 0, -8, 0);
			g_pp.part_z[set] = k_pp_parts[set][1] << 8;
		}
		pp_put(&g_pp.yard_door, PP_TYPE, PP_YARD_DOOR, 0, -8, 0);
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "frame %llu: the power plant's entrance scene starts\n", (unsigned long long)tmnt_board.frame);
	}
	if (g_pp.e >= 0x40u)    /* (attack or jump skips it from here) */
		for (unsigned seat = 0; seat < SEATS; seat++)
			if (bn_pressed(seat))
			{
				pp_yard_over();
				return;
			}
	if (g_pp.down)          /* (the helicopter comes down, what is over it with it) */
	{
		g_pp.speed = g_pp.speed - 9 > 9 ? g_pp.speed - 9 : 9;
		g_pp.by -= g_pp.speed;
		for (unsigned part = 0; part < 4u; part++)
			g_pp.part_z[part] -= g_pp.speed;
		if (g_pp.by <= 0x20 << 8)       /* (down: Smithers out of its window) */
		{
			g_pp.by = 0x20 << 8;
			g_pp.down = false;
			bc_end(&g_pp.part[0]);
			pp_put(&g_pp.smithers, PP_TYPE, PP_SMITHERS, 0, -8, 0);
			g_pp.smithers_x = k_pp_parts[0][0] << 8;
			g_pp.smithers_z = g_pp.part_z[0];
			g_pp.smithers_zs = -g_pp.speed;
			g_pp.smithers_step = 1u;
			if (getenv("TMNT_GOONS_LOG"))
				fprintf(stderr, "frame %llu: the power plant's helicopter is down: Smithers jumps out\n", (unsigned long long)tmnt_board.frame);
		}
	}
	mod_stage_picture_y(0, g_pp.by >> 8);
	switch (g_pp.smithers_step)
	{
	case 1:         /* (down to the yard; there the door opens, and he runs) */
		g_pp.smithers_x += 0x300;
		g_pp.smithers_zs -= 0x60;
		g_pp.smithers_z += g_pp.smithers_zs;
		if (g_pp.smithers_z > 0x38 << 8)
			break;
		g_pp.smithers_z = 0x38 << 8;
		pp_look(&g_pp.smithers, C7_TYPE, C7_SMITHERS);
		effect(0x6000u, 0u);
		bc_end(&g_pp.yard_door);
		g_pp.smithers_step = 2u;
		break;
	case 2:
		g_pp.smithers_x += 0x300;
		if (g_pp.smithers_x >> 8 < 0x150)
			break;
		bc_end(&g_pp.smithers);
		g_pp.smithers_wait = 0x80u;
		g_pp.smithers_step = 3u;
		break;
	case 3:
		if (--g_pp.smithers_wait == 0u)
		{
			pp_yard_over();
			return;
		}
		break;
	default:
		break;
	}
	for (unsigned set = 0; set < 4u; set++)
	{
		bc_actor *a = &g_pp.rider[set];

		if (!a->on)
			continue;
		switch (g_pp.rider_step[set])
		{
		case 0:         /* (under the helicopter, down with it; 49 down it lets go) */
			if (g_pp.rider_z[set] > 0xBF << 8)
			{
				g_pp.rider_z[set] -= g_pp.speed;
				break;
			}
			pp_look(a, PP_TYPE, PP_LOOKS_EACH * set + PP_LET_GO);
			g_pp.rider_zs[set] = -g_pp.speed;
			g_pp.rider_step[set] = 1u;
			break;
		case 1:         /* (its drop; landed, its voice) */
			g_pp.rider_zs[set] = g_pp.rider_zs[set] - 0x60 > -0x800 ? g_pp.rider_zs[set] - 0x60 : -0x800;
			g_pp.rider_z[set] += g_pp.rider_zs[set];
			if (g_pp.rider_z[set] > 0x38 << 8)
				break;
			g_pp.rider_z[set] = 0x38 << 8;
			g_pp.rider_wait[set] = (uint16_t)pp_look(a, PP_TYPE, PP_LOOKS_EACH * set + PP_LANDED);
			effect(0x3F24u + set, 0u);
			g_pp.rider_step[set] = 2u;
			break;
		case 2:         /* (it looks about, turns, and runs off) */
			if (--g_pp.rider_wait[set] != 0u)
				break;
			pp_look(a, PP_TYPE, PP_LOOKS_EACH * set + PP_LOOK);
			g_pp.rider_wait[set] = 0x60u;
			g_pp.rider_step[set] = 3u;
			break;
		case 3:
			if (--g_pp.rider_wait[set] != 0u)
				break;
			g_pp.rider_wait[set] = (uint16_t)pp_look(a, PP_TYPE, PP_LOOKS_EACH * set + PP_TURN);
			g_pp.rider_step[set] = 4u;
			break;
		case 4:
			if (--g_pp.rider_wait[set] != 0u)
				break;
			pp_look(a, C7_TYPE, C7_LOOKS_EACH * set + C7_WALK);
			g_pp.rider_step[set] = 5u;
			break;
		default:
			g_pp.rider_x[set] += 0x300;
			if (g_pp.rider_x[set] >> 8 >= 0x150)
				bc_end(a);
			break;
		}
		pp_place(a, g_pp.rider_x[set] >> 8, g_pp.rider_z[set] >> 8);
	}
	for (unsigned part = 0; part < 4u; part++)
		pp_place(&g_pp.part[part], k_pp_parts[part][0], g_pp.part_z[part] >> 8);
	pp_place(&g_pp.smithers, g_pp.smithers_x >> 8, g_pp.smithers_z >> 8);
	pp_place(&g_pp.yard_door, 0x130, 0x48);
	g_pp.e++;
}

/* ---- the power plant's first boss: Smithers ----

   That game's eighth stage's first boss (its bosses/stage_8_boss.c, type F6, his set 9C), put in once the opening is
   over. He walks in from the right (80 frames, 2 a frame, the screen held), speaks ("Welcome to my world": his
   balloon 96 frames, his voice 3F34), poses 76 frames (the stage's tune E8 from there), and throws his first bombs,
   two a player. Then he fights, in three phases: his life is 128, and twice, once it is down to 72, it is 128 again
   and the next phase begins; in the third he is beaten once it is at the players' mark or under it (68, 32, 16, 0).
   - First: he walks about (toward the nearest player or any way, by chance), and every 86 frames throws bombs (4,
     6, 8 or 10 by the players), standing or as he goes, now and then several throws on end; with a player down he
     laughs (79).
   - Second: he runs to and fro across the office (2 to 5 a frame by the players), turning at its walls, bombs flying
     as he runs; then walks at a player 60 frames dropping bombs that bounce along the floor, and runs again. Reeling
     a few times makes him untouchable a while.
   - Third: he keeps away from a player, now and then dashes at one, and when he is cornered, or every fifth time,
     jumps across the office dropping bombs as he flies.
   With a player within 48 across and 16 in depth he kicks (after 20 frames, or at once when he has lost more than 16
   since his last): two kicks, each striking on its marked frame, a blow that knocks down; he cannot be hit as they
   start. A bomb flies at a player by chance (its sound 0301), under a gravity of 18, and bursts where it lands (6F;
   its blast strikes 21 frames) or, in the second phase, may bounce on. Six at most are about. Hit, he flashes and
   reels, or falls and gets up after a heavy blow or in the air (66); a light touch takes its life's worth and no
   more. Beaten (66, 79) he staggers 120 frames (47 at their end), then 80 more, bursts go off about him (6F), he
   lies 60 frames (FD) and blinks away 60 more.
   With all of a throw's bombs out he leaves one more lying where he stands, a thing to pick up and throw back at
   him (the mod's type 108), which bursts of itself after 256 frames (6C). In his third phase his colours are his
   angrier ones (the row after his flash's). The scene after him and Mr. Burns' robot follow (its section). */
enum { SA_THROW = 0x0D, SA_WALK = 0x10, SA_DASH = 0x11, SA_RUN = 0x12, SA_JUMP = 0x13, SA_POSE = 0x14, SA_KICK_2 = 0x16,
	SA_KICK = 0x17, SA_LAUGH = 0x18, SA_REEL = 0x19, SA_BEATEN = 0x1A, SA_BEATEN_2 = 0x1B, SA_BLASTS = 0x1C, SA_LIE = 0x1D,
	SA_FALL = 0x1E, SA_GET_UP = 0x20, SA_STAND = 0x21, SA_BLASTS_2 = 0x23, SA_BOMB = 37, SA_BLAST, SA_BALLOON };
enum { SS_START, SS_WAIT, SS_WALK_IN, SS_SPEAK, SS_SPEAK_2, SS_POSE, SS_PAUSE, SS_FIRST_THROW, SS_PAUSE_2, SS_FIGHT, SS_IDLE,
	SS_THROW, SS_THROW_WALK, SS_RUN, SS_WALK_BOMB, SS_KEEP_AWAY, SS_JUMP, SS_KICK, SS_KICK_2, SS_LAUGH, SS_DASH, SS_REEL,
	SS_FALL, SS_BEATEN, SS_BEATEN_2, SS_BLASTS, SS_BLASTS_2, SS_LIE, SS_VANISH, SS_WIND_UP, SS_GET_UP };
enum { SB_FLY = 1, SB_BLAST, SB_BOUNCE };
#define SM_BOMBS 6u
#define SM_PICK_TYPE 108u
static const uint8_t k_sm_stop[4] = { 0x60, 0x70, 0x80, 0x90 }, k_sm_bombs[4] = { 4, 6, 8, 10 }, k_sm_run[4] = { 2, 3, 4, 5 };
static const uint8_t k_sm_untouched[4] = { 0x14, 0x1C, 0x1E, 0x26 }, k_sm_run_skip[4] = { 0xE0, 0xF0, 0xF8, 0xFF };

/* (the two by the players read from the byte after their tables' starts, as there: the fourth of the first the second's
   first. The Japanese set's own, with BOSSES: shorter, and its runs as the World's) */
static unsigned sm_untouched(unsigned p)
{
	if (!JAPANESE(BOSSES))
		return k_sm_untouched[p];
	return p < 3u ? mod_japanese_byte("stage_8_boss_invulnerable_times_by_players", p + 1u, k_sm_untouched[p])
		: mod_japanese_byte("stage_8_boss_run_skip_attack_chances_by_players", 0u, k_sm_untouched[p]);
}

static unsigned sm_run_skip(unsigned p)
{
	return JAPANESE(BOSSES) ? mod_japanese_byte("stage_8_boss_run_skip_attack_chances_by_players", p + 1u, k_sm_run_skip[p])
		: k_sm_run_skip[p];
}
static const uint8_t k_sm_beaten[4] = { 0x44, 0x20, 0x10, 0x00 }, k_sm_retreat[4] = { 0x28, 0x38, 0x48, 0x58 };
static const uint8_t k_sm_walk[4] = { 0x28, 0x30, 0x38, 0x40 }, k_sm_jump[4] = { 0x40, 0x50, 0x60, 0x70 };
static const uint8_t k_sm_dash[4] = { 0x50, 0x60, 0x70, 0x80 }, k_sm_reels[4] = { 0x0A, 0x05, 0x03, 0x01 };

static struct
{
	uint32_t object;
	bool put, beaten;
	uint8_t phases_left, health_mark, count, laugh, steps, steps_left, marked;
	uint16_t rng, bomb_rng, count_down, ticks;
	int run;                        /* (his run's speed, pixels a frame, its sign his way) */
	unsigned flash;
	struct { uint32_t object; int32_t xs, ys, z, zs; uint8_t state; uint16_t timer; } bomb[SM_BOMBS];
	uint32_t balloon;
	uint16_t balloon_left;
	uint32_t pick;                  /* (his bomb left lying for the players, and its frames left before it bursts) */
	uint16_t pick_left;
} g_sm;

static void sm_log(uint32_t object, const char *what)
{
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "goon %u frame %llu: Smithers %s (life %u, %u phases left)\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame, what, goon_of(object)->life, g_sm.phases_left);
}

static void sm_state(uint32_t object, goon *g, unsigned state, unsigned timer, int animation)
{
	if (animation >= 0)
		replay(object, g, (unsigned)animation);
	g->step = (uint8_t)state;
	g->timer = (uint8_t)timer;
	g->lying = (uint16_t)(animation >= 0 ? time_of((unsigned)animation) : 0u);
	g_sm.ticks = 0u;
}

static bool sm_over(goon *g)
{
	return g->lying == 0u || --g->lying == 0u;
}

static void sm_hittable(uint32_t object, bool on)
{
	if (on)
		OBJECT(object)->flags |= 0x02u;
	else
		OBJECT(object)->flags &= (uint8_t)~0x02u;
}

static bool sm_player_down(void)
{
	for (unsigned player = 0; player < SEATS; player++)
		if (in_play(player) && OBJECT(SEAT_OBJECT(player))->routine == 4u)
			return true;
	return false;
}

/* (a player by chance: from a seat by chance on, the next one in play) */
static unsigned sm_any_player(uint32_t object)
{
	const unsigned from = roll(object) % SEATS;

	for (unsigned next = 0; next < SEATS; next++)
		if (in_play((from + next) % SEATS))
			return (from + next) % SEATS;
	return NOBODY;
}

/* no floor where a thing's speeds take it (across, in depth, or both) */
static bool sm_wall(uint32_t object, int xs, int ys)
{
	const uint32_t x = OBJECT(object)->x, y = OBJECT(object)->y;
	int cell;

	OBJECT(object)->x += (uint32_t)(int32_t)xs;
	OBJECT(object)->y += (uint32_t)(int32_t)ys;
	cell = mod_simpsons_floor_under(object);
	OBJECT(object)->x = x;
	OBJECT(object)->y = y;
	return cell == 0xFF;
}

/* his move: stopped across, in depth or both where the office has no floor */
static void sm_step(uint32_t object)
{
	if (sm_wall(object, OBJECT(object)->x_speed, OBJECT(object)->y_speed))
	{
		if (!sm_wall(object, OBJECT(object)->x_speed, 0))
			OBJECT(object)->y_speed = 0;
		else if (!sm_wall(object, 0, OBJECT(object)->y_speed))
			OBJECT(object)->x_speed = 0;
		else
			stand_still(object);
	}
	move_object(object);
}

/* his speeds a way (256ths of a turn) at one of his tables' speeds, twice it across, as there */
static void sm_head(uint32_t object, unsigned direction, unsigned speed)
{
	db_speed(object, direction & 0xFFu, (int)speed);
	OBJECT(object)->x_speed = (int16_t)(2 * OBJECT(object)->x_speed);
	face(object, OBJECT(object)->x_speed);
}

static void sm_resume(uint32_t object, goon *g)
{
	stand_still(object);
	OBJECT(object)->flags &= (uint8_t)~0x0Cu;
	sm_state(object, g, SS_FIGHT, 0u, SA_STAND);
}

/* a bomb's burst where it is */
static void sm_bomb_burst(unsigned which)
{
	const uint32_t bomb = g_sm.bomb[which].object;

	g_sm.bomb[which].xs = g_sm.bomb[which].ys = g_sm.bomb[which].zs = 0;
	g_sm.bomb[which].z = 0;
	OBJECT(bomb)->height = (uint16_t)((uint16_t)OBJECT(bomb)->floor_height << 8);
	kt_look(bomb, SA_BLAST - 1u);
	kt_strikes(bomb, true, 1u);
	effect(0x6F00u, 0u);
	g_sm.bomb[which].state = SB_BLAST;
	g_sm.bomb[which].timer = 0u;
}

/* one bomb thrown, at a player by chance; false with six about or no room */
static bool sm_bomb(uint32_t object, goon *g)
{
	const unsigned at = sm_any_player(object);
	unsigned which = 0;
	uint32_t bomb;
	int dx = 0, dy = 0;
	unsigned direction, speed;

	while (which < SM_BOMBS && g_sm.bomb[which].object != 0u)
		which++;
	if (which >= SM_BOMBS)
		return false;
	bomb = kt_make_of(SM_TYPE, 0u, 0u, (int16_t)OBJECT(object)->screen_x, (int16_t)OBJECT(object)->screen_y,
		OBJECT(object)->height_whole + 0x20u, SA_BOMB - 1u);
	if (bomb == 0u)
		return false;
	goon_of(bomb)->timer = 0u;
	memset(&g_sm.bomb[which], 0, sizeof(g_sm.bomb[which]));
	g_sm.bomb[which].object = bomb;
	g_sm.bomb[which].z = (int32_t)(OBJECT(object)->height_whole + 0x20u) << 8;
	if (at < NOBODY)
	{
		dx = across(object, SEAT_OBJECT(at));
		dy = in_depth(object, SEAT_OBJECT(at));
	}
	direction = at < NOBODY && OBJECT(SEAT_OBJECT(at))->routine != 4u ? db_direction(dx, dy) : roll(object);
	direction = (direction + ((g_sm.bomb_rng >> 8) & 7u) - 3u) & 0xFFu;
	speed = (((g_sm.bomb_rng >> 8) & 0x78u) >> 2) + 0x1Au;
	g_sm.bomb[which].xs = 2 * (db_cos(direction) * (int)speed / 16);
	g_sm.bomb[which].ys = db_sin(direction) * (int)speed / 16;
	if (g->step == SS_WALK_BOMB)    /* (dropped as he walks: it bounces along the floor) */
	{
		g_sm.bomb[which].state = SB_BOUNCE;
		g_sm.bomb[which].timer = 0xA0u;
	}
	else
	{
		g_sm.bomb[which].zs = 4 * abs(dx) + 2 * abs(dy);
		g_sm.bomb[which].state = SB_FLY;
		effect(0x0301u, 0u);
		g_sm.bomb_rng = (uint16_t)(g_sm.bomb_rng * 5u + 0x3711u);
	}
	return true;
}

static void sm_bombs(uint32_t object, goon *g, unsigned count)
{
	unsigned thrown = 0;

	while (thrown < count && sm_bomb(object, g))
		thrown++;
	/* (all of them out, he on the floor and well on the screen: one more left lying where he stands, which a player
	   can pick up and throw back at him, and which bursts of itself after a while: that game's kind 04's 26) */
	if (thrown == count && g_sm.pick == 0u && !in_air(object) && (int16_t)OBJECT(object)->screen_x > 0x50
		&& (int16_t)OBJECT(object)->screen_x < 0x1C0 && (int16_t)OBJECT(object)->screen_y > c7_depth(0x90))
	{
		g_sm.pick = springfield_put(SM_PICK_TYPE, (int16_t)OBJECT(object)->screen_x, (int16_t)OBJECT(object)->screen_y, 0u, 0u, 0u, 0u);
		g_sm.pick_left = 0x100u;
	}
	if (thrown && getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "goon %u frame %llu: Smithers throws %u bombs\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame, thrown);
}

/* his things: a bomb in the air, bouncing or bursting; his speech balloon */
static void sm_thing_run(uint32_t object, goon *t)
{
	unsigned which = 0;
	const goon *boss = g_sm.put && !g_sm.beaten ? goon_of(g_sm.object) : NULL;

	if (object == g_sm.balloon)
	{
		if (g_sm.balloon_left == 0u || --g_sm.balloon_left == 0u)
		{
			g_sm.balloon = 0u;
			kt_gone(object, t);
		}
		return;
	}
	while (which < SM_BOMBS && g_sm.bomb[which].object != object)
		which++;
	if (which >= SM_BOMBS)
	{
		kt_gone(object, t);
		return;
	}
	if (g_sm.bomb[which].state == SB_BLAST)        /* (its blast strikes its first 21 frames; gone after 55) */
	{
		if (++g_sm.bomb[which].timer == 21u)
			kt_strikes(object, false, 0u);
		if (g_sm.bomb[which].timer >= 55u)
		{
			g_sm.bomb[which].object = 0u;
			kt_gone(object, t);
		}
		return;
	}
	if (sm_wall(object, g_sm.bomb[which].xs, g_sm.bomb[which].ys))
		g_sm.bomb[which].xs = g_sm.bomb[which].ys = 0;
	OBJECT(object)->x += (uint32_t)g_sm.bomb[which].xs;
	OBJECT(object)->y += (uint32_t)g_sm.bomb[which].ys;
	g_sm.bomb[which].z += g_sm.bomb[which].zs;
	g_sm.bomb[which].zs -= 0x18;
	if (g_sm.bomb[which].state == SB_BOUNCE && --g_sm.bomb[which].timer == 0u)
	{
		sm_bomb_burst(which);
		return;
	}
	if (g_sm.bomb[which].z < 0)     /* (down: it bursts, or in his second phase may bounce on) */
	{
		bool bounce = boss && boss->step == SS_WALK_BOMB;

		if (!bounce && boss && boss->life != 0u && !sm_player_down() && g_sm.phases_left == 1u)
		{
			g_sm.bomb_rng = (uint16_t)(g_sm.bomb_rng * 5u + 0x3711u);
			bounce = (g_sm.bomb_rng & 0x8000u) != 0u;
		}
		if (!boss || boss->life == 0u || sm_player_down() || !bounce)
		{
			sm_bomb_burst(which);
			return;
		}
		g_sm.bomb[which].xs = g_sm.bomb[which].xs * 3 / 4;
		g_sm.bomb[which].ys = g_sm.bomb[which].ys * 3 / 4;
		g_sm.bomb[which].zs = -(g_sm.bomb[which].zs >> 1);
		g_sm.bomb[which].z = 0;
	}
	OBJECT(object)->height = (uint16_t)((uint32_t)g_sm.bomb[which].z + ((uint32_t)OBJECT(object)->floor_height << 8));
}

static void sm_enter(uint32_t object, goon *g)
{
	memset(&g_sm, 0, sizeof(g_sm));
	g_sm.object = object;
	g_sm.put = true;
	g_sm.phases_left = 2u;
	g_sm.rng = (uint16_t)(0x100u * roll(object) + roll(object));
	g_sm.bomb_rng = (uint16_t)(0x100u * roll(object) + roll(object));
	OBJECT(object)->flags = 0xC1u;          /* (shown, facing left, out of the blows' reach) */
	OBJECT(object)->health_bars = 0x40u;
	OBJECT(object)->health = 0x10u;
	OBJECT(object)->depth = 8u;
	g->life = 0x80u;
	g_sm.health_mark = g->life;
	g->target = NOBODY;
	OBJECT(object)->routine = SMITHERS;
	sm_state(object, g, SS_WALK_IN, 0u, SA_WALK);
	OBJECT(object)->x_speed = -0x200;
	OBJECT(object)->y_speed = 0;
	sm_log(object, "walks in");
}

/* a player in his reach: his kicks, after their wait; true when he starts them */
static bool sm_close(uint32_t object, goon *g)
{
	for (unsigned player = 0; player < SEATS; player++)
		if (in_play(player) && abs(across(object, SEAT_OBJECT(player))) < 0x30 && abs(in_depth(object, SEAT_OBJECT(player))) < 0x10)
		{
			unsigned wait = 0x14u;

			if ((uint8_t)(g_sm.health_mark - g->life) > 0x10u)
			{
				g_sm.health_mark = g->life;
				wait = 1u;
			}
			stand_still(object);
			sm_hittable(object, true);
			sm_state(object, g, SS_WIND_UP, wait, SA_STAND);
			return true;
		}
	return false;
}

static void sm_hit(uint32_t object, goon *g)
{
	const uint32_t attacker = 0x60000u | OBJECT(object)->attacker;
	const bool by_player = is_seat_object(attacker);
	const unsigned move = (OBJECT(object)->hit & 0x7Fu) % 12u;
	const unsigned blow = g->thrown_blow ? g->thrown_blow : by_player ? player_blow(seat_of(attacker), move) : 0u;
	const unsigned takes = blow_takes(by_player, blow ? blow >> 8 : 4u);
	const unsigned kind = (blow & 0xFFu) ? blow & 0xFFu : 0x11u;    /* (a turtle's blow: an ordinary one) */

	g->thrown_blow = 0u;
	OBJECT(object)->routine = SMITHERS;
	OBJECT(object)->health_bars = 0x40u;
	OBJECT(object)->health = 0x10u;
	g->hitter = by_player ? (uint8_t)(seat_of(attacker) + 1u) : 0u;
	g->life = (uint8_t)(g->life > takes ? g->life - takes : 0u);
	if (g_sm.phases_left == 0u && g->life <= k_sm_beaten[players() - 1u])
	{
		g->life = 0u;
		OBJECT(object)->flags &= (uint8_t)~0x0Eu;
		OBJECT(object)->height_speed = 0;
		stand_still(object);
		effect(0x6600u, 0xA8u);
		effect(0x7900u, 0u);
		if (g->hitter && g->hitter <= 4u)
			queue_job((uint16_t)(0x400u | TABLE8(attack_hit_jobs, 3u - ((g->hitter - 1u) & 3u))));
		else if (g->hitter)
			add_point_to_score(SEAT_RECORD(g->hitter - 1u) + 6u);
		if (g->hitter)    /* (and the Japanese set's own for it: JAPANESE SCORES) */
			japanese_points(g->hitter - 1u, 9u);
		sm_state(object, g, SS_BEATEN, 0x78u, SA_BEATEN);
		sm_log(object, "is beaten");
		return;
	}
	if (kind < 0x11u)               /* (a light touch: its life's worth, and he goes on) */
		return;
	OBJECT(object)->flags &= (uint8_t)~0x0Eu;
	effect(0x6600u, 0xA8u);
	g_sm.flash = 21u;
	stand_still(object);
	if (by_player)
		face(object, across(object, attacker));
	if (kind >= 0x13u || in_air(object))
	{
		if (OBJECT(object)->height_speed > 0x400)
			OBJECT(object)->height_speed = 0x400;
		sm_state(object, g, SS_FALL, 0u, SA_FALL);
	}
	else
		sm_state(object, g, SS_REEL, 0u, SA_REEL);
	sm_log(object, "is hit");
}

/* his reel or his getting up is over: on; in his second phase, after a few, untouchable a while */
static void sm_recovered(uint32_t object, goon *g)
{
	sm_resume(object, g);
	sm_hittable(object, true);
	if (g_sm.phases_left == 1u && ++g_sm.count > k_sm_reels[players() - 1u])
	{
		g_sm.count = 0u;
		g_sm.count_down = sm_untouched(players() - 1u);
		sm_hittable(object, false);
	}
}

static void smithers(uint32_t object, goon *g)
{
	const unsigned state = g->step, p = players() - 1u;
	const unsigned nearest = nearest_player(object);
	const int speed = abs(OBJECT(object)->x_speed) + abs(OBJECT(object)->y_speed);

	g_sm.rng = (uint16_t)(g_sm.rng * 5u + 0x3711u);
	/* (his flash, as that game's palette effect 40: his lighter colours 3 frames, three times, 3 frames apart: his
	   row's neighbour, the extra palette's page 12's row 10) */
	if (g_sm.flash != 0u)
		g_sm.flash--;
	OBJECT(object)->colour = (g_sm.flash / 3u) & 1u ? 0x0Au : g_sm.phases_left == 0u && state < SS_BEATEN ? 0x0Bu : 0xFFu;   /* (his
	                                   third phase: his angrier colours, the row after) */
	if (g_sm.phases_left != 0u && g->life <= 0x48u && state < SS_BEATEN)
	{
		g_sm.phases_left--;
		g->life = 0x80u;
		g_sm.health_mark = g->life;
		sm_log(object, "goes on to his next phase");
	}
	if (state >= SS_WALK_IN && state <= SS_PAUSE_2)
		mod_simpsons_camera_hold(true, true);
	switch (state)
	{
	case SS_WALK_IN:
		move_object(object);    /* (to 100 across that game's screen: its 80 frames, from a wide screen's edge more) */
		if ((int16_t)OBJECT(object)->screen_x <= 0x120)
		{
			stand_still(object);
			sm_state(object, g, SS_SPEAK, 1u, SA_STAND);
		}
		break;
	case SS_SPEAK:
		sm_state(object, g, SS_SPEAK_2, 1u, -1);
		break;
	case SS_SPEAK_2:        /* (his balloon, 80 over him, and his voice) */
		g_sm.balloon = kt_make_of(SM_TYPE, 1u, 0u, (int16_t)OBJECT(object)->screen_x, (int16_t)OBJECT(object)->screen_y,
			OBJECT(object)->height_whole + 0x50u, SA_BALLOON - 1u);
		if (g_sm.balloon)
			goon_of(g_sm.balloon)->timer = 0u;
		g_sm.balloon_left = 0x60u;
		effect(0x3F34u, 0u);
		sm_state(object, g, SS_POSE, 0x4Cu, SA_POSE);
		sm_log(object, "speaks");
		break;
	case SS_POSE:
		if (--g->timer != 0u)
			break;
		if (!getenv("TMNT_GOONS_NO_TUNE"))
			mod_music(0xE800u);     /* (the stage's tune's next part: boss_arrived) */
		sm_state(object, g, SS_PAUSE, 0x10u, SA_STAND);
		break;
	case SS_PAUSE:
		if (--g->timer == 0u)
			sm_state(object, g, SS_FIRST_THROW, 0u, SA_THROW);
		break;
	case SS_FIRST_THROW:
		if (g_sm.ticks == 50u)
			sm_bombs(object, g, 2u * players());
		if (sm_over(g))
		{
			sm_hittable(object, true);
			g_sm.count_down = 0x56u;
			sm_state(object, g, SS_PAUSE_2, 1u, SA_STAND);
		}
		break;
	case SS_PAUSE_2:
		sm_resume(object, g);
		break;
	case SS_FIGHT:
		if (g_sm.phases_left == 1u)     /* (his second phase: a run across the office) */
		{
			g_sm.run = (roll(object) & 0x80u) ? -(int)k_sm_run[p] : (int)k_sm_run[p];
			g_sm.steps_left = 0x80u;
			sm_state(object, g, SS_RUN, 0u, SA_RUN);
			OBJECT(object)->y_speed = 0;
			OBJECT(object)->x_speed = (int16_t)(g_sm.run * 256);
			face(object, g_sm.run);
			break;
		}
		if (g_sm.phases_left == 0u)     /* (his third: away from a player) */
		{
			g_sm.marked = (uint8_t)sm_any_player(object);
			g_sm.count++;
			g_sm.steps_left = 1u;
			sm_state(object, g, SS_KEEP_AWAY, 0u, SA_WALK);
			OBJECT(object)->x_speed = 1;
			break;
		}
		if (g_sm.count_down != 0u && --g_sm.count_down == 0u)   /* (his bombs: standing, or as he goes) */
		{
			if (roll(object) > 0xC0u || speed <= 0xC0)
			{
				stand_still(object);
				if (nearest < NOBODY)
					face(object, across(object, SEAT_OBJECT(nearest)));
				sm_state(object, g, SS_THROW, 0u, SA_THROW);
			}
			else
				sm_state(object, g, SS_THROW_WALK, 0u, SA_RUN);
			g_sm.count_down = 0x56u;
			if ((int8_t)roll(object) <= (int8_t)k_sm_stop[p])
				sm_close(object, g);
			else if (++g_sm.count > 3u)
				g_sm.count = 0u;
			else
				g_sm.count_down = 1u;
			break;
		}
		if (OBJECT(object)->x_speed == 0 || speed <= 0xC0 || (roll(object) & 0x3Fu) == 0u)
		{
			play(object, g, SA_WALK);
			sm_head(object, ((g_sm.rng >> 8) & 1u) && nearest < NOBODY
				? db_direction(across(object, SEAT_OBJECT(nearest)), in_depth(object, SEAT_OBJECT(nearest))) : (g_sm.rng >> 8) & 0xFCu,
				k_sm_walk[p]);
		}
		if (++g_sm.laugh > 0x78u)
		{
			g_sm.laugh = 0u;
			if (sm_player_down())
			{
				stand_still(object);
				effect(0x7900u, 0u);
				sm_state(object, g, SS_LAUGH, 0x28u, SA_LAUGH);
				break;
			}
		}
		sm_step(object);
		break;
	case SS_THROW:
	case SS_THROW_WALK:
		if (g_sm.ticks == (state == SS_THROW ? 50u : 28u))
			sm_bombs(object, g, k_sm_bombs[p]);
		if (state == SS_THROW_WALK)
			sm_step(object);
		if (sm_over(g))
			sm_resume(object, g);
		break;
	case SS_RUN:
		if (g_sm.count_down != 0u && --g_sm.count_down == 0u)
			sm_hittable(object, true);
		if (sm_wall(object, g_sm.run * 256, 0))
			g_sm.run = -g_sm.run;
		OBJECT(object)->x_speed = (int16_t)(g_sm.run * 256);
		face(object, g_sm.run);
		move_object(object);
		if (g_sm.ticks % 32u == 28u && (++g_sm.steps & 6u) != 0u)
			sm_bombs(object, g, (JAPANESE(BOSSES) ? 1u : 2u) * players());     /* (the Japanese set's a bomb a player) */
		if (--g_sm.steps_left == 0u)    /* (then at a player, his bombs bouncing along) */
		{
			const unsigned at = sm_any_player(object);

			sm_state(object, g, SS_WALK_BOMB, 0x3Cu, SA_WALK);
			if (at < NOBODY)
				sm_head(object, db_direction(across(object, SEAT_OBJECT(at)) + (across(object, SEAT_OBJECT(at)) < 0 ? 0x14 : -0x14),
					in_depth(object, SEAT_OBJECT(at))), k_sm_walk[p]);
			break;
		}
		if (roll(object) >= sm_run_skip(p))
			sm_close(object, g);
		break;
	case SS_WALK_BOMB:
		if ((g_sm.steps & 3u) == 0u && (tmnt_board.frame & 3u) == 0u)
			sm_bombs(object, g, 1u);
		sm_step(object);
		if (--g->timer == 0u)
			sm_resume(object, g);
		break;
	case SS_KEEP_AWAY:
		if ((tmnt_board.frame & 0x3Fu) == 0u)
		{
			if (--g_sm.steps_left == 0u)    /* (his dash at a player) */
			{
				const unsigned at = sm_any_player(object);

				g_sm.steps_left = 3u;
				sm_state(object, g, SS_DASH, 0x64u, SA_DASH);
				if (at < NOBODY)
					sm_head(object, db_direction(across(object, SEAT_OBJECT(at)) + (across(object, SEAT_OBJECT(at)) < 0 ? 0x14 : -0x14),
						in_depth(object, SEAT_OBJECT(at))), k_sm_dash[p]);
				sm_log(object, "dashes");
				break;
			}
			g_sm.marked = (uint8_t)sm_any_player(object);
		}
		if (speed == 0 || g_sm.count > 5u)      /* (cornered, or every fifth time: his jump across) */
		{
			const unsigned at = sm_any_player(object);

			g_sm.count = 0u;
			g_sm.count_down = 0u;
			sm_state(object, g, SS_JUMP, 0u, SA_JUMP);
			if (at < NOBODY)
				sm_head(object, db_direction(across(object, SEAT_OBJECT(at)), in_depth(object, SEAT_OBJECT(at))), k_sm_jump[p]);
			OBJECT(object)->height_speed = 0x900;
			sm_log(object, "jumps");
			break;
		}
		if (g_sm.marked < NOBODY && in_play(g_sm.marked))
			sm_head(object, db_direction(across(object, SEAT_OBJECT(g_sm.marked)), in_depth(object, SEAT_OBJECT(g_sm.marked))) + 0x80u,
				k_sm_retreat[p]);
		play(object, g, SA_WALK);
		sm_step(object);
		break;
	case SS_JUMP:           /* (in the air, his bombs: each frame, with one player every sixth) */
		if (sm_wall(object, OBJECT(object)->x_speed, OBJECT(object)->y_speed))
			stand_still(object);
		if (fall(object, 0x60))
		{
			sm_resume(object, g);
			break;
		}
		if (players() > 1u || ++g_sm.count_down >= 6u)
		{
			g_sm.count_down = 0u;
			sm_bombs(object, g, 1u);
		}
		break;
	case SS_DASH:
		sm_step(object);
		if (abs(OBJECT(object)->x_speed) + abs(OBJECT(object)->y_speed) > 0xC0 && --g->timer != 0u)
			sm_close(object, g);
		else
			sm_resume(object, g);
		break;
	case SS_LAUGH:
		if (--g->timer == 0u)
			sm_resume(object, g);
		break;
	case SS_WIND_UP:        /* (his wait; then his first kick, out of the blows' reach until it strikes) */
		if (--g->timer != 0u)
			break;
		if (nearest < NOBODY)
			face(object, across(object, SEAT_OBJECT(nearest)));
		sm_hittable(object, false);
		sm_state(object, g, SS_KICK, 0u, SA_KICK);
		break;
	case SS_KICK:
	case SS_KICK_2:
		if (g_sm.ticks == (state == SS_KICK ? 7u : 4u))        /* (its marked frame: the blow, 4 frames) */
		{
			sm_hittable(object, true);
			OBJECT(object)->damage = 0x103u;
			OBJECT(object)->attack = (uint8_t)(((OBJECT(object)->flags & 0x40u) ? 0x80u : 0u) | 4u);
			OBJECT(object)->flags = (uint8_t)((OBJECT(object)->flags & ~8u) | 4u);
		}
		else if (g_sm.ticks == (state == SS_KICK ? 11u : 8u))
			OBJECT(object)->flags &= (uint8_t)~0x0Cu;
		if (!sm_over(g))
			break;
		if (state == SS_KICK_2)
		{
			sm_resume(object, g);
			sm_hittable(object, true);
			break;
		}
		sm_hittable(object, false);
		OBJECT(object)->flags &= (uint8_t)~0x0Cu;
		sm_state(object, g, SS_KICK_2, 0u, SA_KICK_2);
		break;
	case SS_REEL:
		if (sm_over(g))
			sm_recovered(object, g);
		break;
	case SS_FALL:
		if (in_air(object) || OBJECT(object)->height_speed > 0)
			fall(object, 0x60);
		if (sm_over(g))
			sm_state(object, g, SS_GET_UP, 0u, SA_GET_UP);
		break;
	case SS_GET_UP:
		if (in_air(object))
			fall(object, 0x60);
		if (sm_over(g))
			sm_recovered(object, g);
		break;
	case SS_BEATEN:         /* (beaten: he staggers, the bursts go off about him, he lies, and blinks away) */
		if (in_air(object))
			fall(object, 0x60);
		if (--g->timer != 0u)
			break;
		effect(0x4700u, 0u);
		sm_state(object, g, SS_BEATEN_2, 0x50u, SA_BEATEN_2);
		break;
	case SS_BEATEN_2:
		if (--g->timer == 0u)
			sm_state(object, g, SS_BLASTS, 0u, SA_BLASTS);
		break;
	case SS_BLASTS:
	case SS_BLASTS_2:
		{
			static const uint8_t k_first[12] = { 0, 5, 10, 20, 30, 45, 65, 70, 75, 85, 95, 110 }, k_second[8] = { 0, 5, 10, 15, 18, 21, 24, 27 };

			for (unsigned each = 0; each < (state == SS_BLASTS ? 12u : 8u); each++)
				if (g_sm.ticks == (state == SS_BLASTS ? k_first[each] : k_second[each]))
					effect(0x6F00u, 0u);
			/* (the Japanese set's throws its foods out of him all through his blasts, an apple or an orange a frame,
			   as many as may lie about: JAPANESE SMITHERS FRUIT) */
			if (JAPANESE(SMITHERS_FRUIT))
				mod_food_jumps_out_as(object, roll(object) & 1u);
			if (!sm_over(g))
				break;
			if (state == SS_BLASTS)
				sm_state(object, g, SS_BLASTS_2, 0u, SA_BLASTS_2);
			else
				sm_state(object, g, SS_LIE, 0x3Cu, SA_LIE);
		}
		break;
	case SS_LIE:
		if (--g->timer != 0u)
			break;
		effect(0xFD00u, 0u);
		sm_state(object, g, SS_VANISH, 0x3Cu, -1);
		break;
	case SS_VANISH:
		OBJECT(object)->flags ^= 0x80u;
		if (--g->timer != 0u)
			break;
		g_sm.beaten = true;
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "frame %llu: Smithers is gone\n", (unsigned long long)tmnt_board.frame);
		br_start();             /* (the scene after him, and Mr. Burns' robot: its section) */
		remove_object(object);
		return;
	default:
		sm_resume(object, g);
		break;
	}
	g_sm.ticks++;
}

/* He is put in once the opening is over (that game's place for him: 1A0 across, B0 up its screen), and the backdrop's
   lights go round (its palette effects 3D and 3E) */
static void smithers_frame(void)
{
	if (!mod_power_plant())
	{
		if (g_sm.put || g_sm.beaten)
			memset(&g_sm, 0, sizeof(g_sm));
		return;
	}
	if (g_pp.portrait.on && (++g_pp.portrait_f & 0x7Fu) == 0u)      /* (the portrait's two looks, 128 frames each) */
		kt_look(g_pp.portrait.object, (g_pp.portrait_f & 0x80u) ? PP_BURNS_2 : PP_BURNS);
	mod_boss_shade(6u);             /* (a frame of the stage's palette effects: none is a boss's colours by his life) */
	if (g_sm.pick != 0u)            /* (his bomb left lying: it bursts once it has lain 256 frames, 6C) */
	{
		const bool there = OBJECT(g_sm.pick)->flags != 0u && (OBJECT(g_sm.pick)->kind & 0x7Fu) == GOON_KIND
			&& goon_of(g_sm.pick)->type == SM_PICK_TYPE && goon_of(g_sm.pick)->hat == 0u;

		if (!there)
			g_sm.pick = 0u;
		else if (goon_of(g_sm.pick)->step == 30u && --g_sm.pick_left == 0u)
		{
			unsigned which = 0;

			while (which < SM_BOMBS && g_sm.bomb[which].object != 0u)
				which++;
			if (which < SM_BOMBS && (g_sm.bomb[which].object = kt_make_of(SM_TYPE, 0u, 0u, (int16_t)OBJECT(g_sm.pick)->screen_x,
					(int16_t)OBJECT(g_sm.pick)->screen_y, 0u, SA_BLAST - 1u)) != 0u)
			{
				goon_of(g_sm.bomb[which].object)->timer = 0u;
				sm_bomb_burst(which);
				effect(0x6C00u, 0u);
			}
			remove_object(g_sm.pick);
			g_sm.pick = 0u;
		}
	}
	if (!mod_boss_effect_on(MOD_PLANT_LIGHTS_A))
		mod_boss_effect(MOD_PLANT_LIGHTS_A);
	if (!mod_boss_effect_on(MOD_PLANT_LIGHTS_B))
		mod_boss_effect(MOD_PLANT_LIGHTS_B);
	if (g_pp.done && !g_sm.put && !g_sm.beaten && !getenv("TMNT_NO_BOSS"))
		g_sm.put = springfield_put(SM_TYPE, MOD_SCREEN_RIGHT + 0x20, c7_depth(0xB0), 0u, 0u, 0u, 0u) != 0u;
}

/* ---- the power plant's second boss: Mr. Burns' robot ----

   That game's last boss (its bosses/burns_robot.c and burns_robot_parts.c, its list's type EC; stages/stage_8.c's
   phases after its first boss), from once Smithers is gone:
   - the players stand still, then walk to their places before Mr. Burns' portrait (3ED along the stage and 32 apart,
     Marge, Homer, Bart, Lisa), the screen going to 33C, 160 frames;
   - the wall bursts open where the portrait hangs (a piece of it flying out: the set 13's 09; the front layer's
     cells over the hole blanked on its marked frame, 31 frames on, its sound 4F): the robot stands in it from 33
     frames on, steps forward, says "Welcome to your grave, suckers" at 98 (its balloon 128 frames, its voice 3F36),
     tosses Maggie away over its shoulder at 157 (0301), and at 221 the fight is on (14, the tune 99): the players
     have their controls again, and it can be hit from 256.
   The robot has five forms, a set each: walking (CC), on its tracks (CD), its tank (CE, then D2 with less of it
   left) and the tank broken (D4); its life in each 160, 160, 128, 128 and 224, a form broken once a blow leaves it
   at the players' mark or under (64, 32, 16, 0). It walks at the nearest player (kept 64 frames), to a place 64
   beside it on its own side, at 0.75, 1, 1.5, 1.5 and 2.5 a frame, turning at once, then 1 and 3 of 256 a frame,
   only the floor's edges stopping it. With its target within 88 across and no more than 18 further back it swings
   (after 32 frames, or at once by chance or when it has lost more than 12 since: its sound 7D; the blow on its
   marked frame knocks down; its first form has a second swing, both arms, by chance; from its tank on it slides on
   as it swings); every 640 frames it lobs a bomb (three, its last form), which lands (52), slides on 32 frames and
   blasts (4C, the screen shaken); on its tracks it fires a volley, 2 or 3 shots by the players, level across the
   office (1D), when its target is out of reach and no more than 34 further back; its tank holds a part out before
   it 64 frames every 512 as it comes (11). No blow can reach it from its wind-up to its move's end. Hit, it flashes
   (its palette effect 3F, 66) and cannot be hit 16 frames. With no player up it gloats (3F38).
   Broken, its first two forms shake 64 frames, cry out (6E), shed two pieces, fall and lie 128 frames, and get up as
   the next (3F35); its tank sheds its pieces as it goes. The tunes: FD and AA as its first form lies broken, AC as
   its fourth begins. Its last form broken, it staggers to 420 along the stage (192 frames or more), stops (6E), and
   Mr. Burns steps out of it as it falls away; 192 frames on he gives up (98, 3F39), and the closing scenes follow
   (their section, below); a blow on him (63) makes him give up at once. */
enum { BK_CC, BK_CD, BK_CE, BK_D2, BK_D4, BK_D3 };
#define BL(kind, animation) ((unsigned)(kind) << 8 | (animation))
static const uint16_t k_br_stand[5] = { BL(BK_CC, 0x0B), BL(BK_CD, 0x0B), BL(BK_CE, 0x04), BL(BK_D2, 0x00), BL(BK_D4, 0x00) };
static const uint16_t k_br_walk[5] = { BL(BK_CC, 0x04), BL(BK_CD, 0x00), BL(BK_CE, 0x01), BL(BK_D2, 0x01), BL(BK_D4, 0x01) };
static const uint16_t k_br_breaking[5] = { BL(BK_CC, 0x0E), BL(BK_CD, 0x06), BL(BK_CE, 0x0E), BL(BK_D2, 0x0C), BL(BK_D4, 0x08) };
static const uint16_t k_br_gloat[5] = { BL(BK_CC, 0x12), BL(BK_CD, 0x0F), BL(BK_CE, 0x09), BL(BK_D2, 0x03), BL(BK_D4, 0x02) };
static const uint16_t k_br_hurt[5] = { BL(BK_CC, 0x0F), BL(BK_CD, 0x05), BL(BK_CE, 0x0A), BL(BK_D2, 0x0B), BL(BK_D4, 0x03) };
static const uint16_t k_br_aim[5] = { BL(BK_CC, 0x05), BL(BK_CD, 0x08), BL(BK_CE, 0x02), BL(BK_D2, 0x04), BL(BK_D4, 0x05) };
static const uint16_t k_br_recover[5] = { BL(BK_CC, 0x06), BL(BK_CD, 0x09), BL(BK_CE, 0x03), BL(BK_D2, 0x05), BL(BK_D4, 0x06) };
static const uint16_t k_br_attack[5][2] = { { BL(BK_CC, 0x0A), BL(BK_CC, 0x0D) }, { BL(BK_CD, 0x0A), BL(BK_CD, 0x03) },
	{ BL(BK_CE, 0x07), BL(BK_CE, 0x05) }, { BL(BK_D2, 0x06), BL(BK_D2, 0x08) }, { BL(BK_D4, 0x07), BL(BK_D4, 0x00) } };
static const uint8_t k_br_life[5] = { 0xA0, 0xA0, 0x80, 0x80, 0xE0 }, k_br_beaten[4] = { 0x40, 0x20, 0x10, 0x00 };
static const uint8_t k_br_speed[5] = { 0x18, 0x20, 0x30, 0x30, 0x50 }, k_br_second[4] = { 0x40, 0x60, 0x80, 0x80 };
static const uint8_t k_br_quick[2][4] = { { 0x20, 0x30, 0x50, 0x60 }, { 0x40, 0x60, 0x80, 0x80 } }, k_br_shots[4] = { 2, 2, 3, 3 };
static const uint8_t k_br_bomb_dx[5] = { 0x28, 0x28, 0x28, 0x28, 0x40 }, k_br_bomb_z[5] = { 0x28, 0x18, 0x10, 0x10, 0x10 };
/* (its things' animations past each set's own: mod/tools/mapping.py) */
enum { BX_BLAST = 20, BX_PIECE, BX_BALLOON, BX_BURST, BX_SHOT = 16, BX_PART_CE = 18, BX_PART_D2 = 17 };
enum { RS_HIDDEN, RS_ENTRANCE, RS_WALK, RS_WIND_UP, RS_SWING, RS_VOLLEY, RS_VOLLEY_NEXT, RS_VOLLEY_END, RS_PART_START,
	RS_PART_RAISE, RS_PART_HOLD, RS_LOB_AIM, RS_LOB_RECOVER, RS_GLOAT, RS_GLOAT_WAIT, RS_HURT, RS_SHAKE, RS_CRY, RS_FALL, RS_LIE,
	RS_RISE, RS_NEW_FORM, RS_SHED, RS_LAST, RS_LAST_STOP, RS_LEAVE };
enum { BV_NONE, BV_EXIT, BV_STORY, BV_ENTRANCE, BV_FIGHT, BV_BURNS, BV_DONE };
enum { BT_NONE, BT_PIECE, BT_BALLOON, BT_MAGGIE, BT_SHOT, BT_BURST, BT_BOMB, BT_FUSE, BT_BLAST, BT_DEBRIS, BT_PART, BT_BURNS };
#define BR_THINGS 14u
static struct
{
	unsigned act, f, toss;
	uint32_t object;
	bool put, gone;
	unsigned form, look, ticks, mark, choice, shots, bombs, wait, walk_direction, target, target_frames, health_mark, sub;
	unsigned lob_frames, volley_frames, part_frames, last_frames;
	bool holding, hole;
	struct { uint32_t object; uint8_t kind, state; uint16_t timer; int32_t xs, ys, z, zs; } thing[BR_THINGS];
	uint32_t burns;
	unsigned burns_by;              /* (the seat that struck Mr. Burns, and 1; 0 nobody) */
} g_br;

static void br_log(const char *what)
{
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "frame %llu: Mr. Burns' robot %s (form %u, life %u)\n", (unsigned long long)tmnt_board.frame, what, g_br.form + 1u,
			g_br.put && !g_br.gone ? goon_of(g_br.object)->life : 0u);
}

static void br_tune(unsigned word)
{
	if (!getenv("TMNT_GOONS_NO_TUNE"))
		mod_music(word);
}

/* one of its looks (a set of its forms' and an animation of it), from its start */
static void br_look(uint32_t object, goon *g, unsigned look)
{
	g->block = (uint8_t)(BR_TYPE + (look >> 8));
	g_block = g->block;
	replay(object, g, look & 0xFFu);
	g->lying = (uint16_t)time_of(look & 0xFFu);
	g_br.look = look;
	g_br.ticks = 0u;
	g_br.mark = strikes_at(look & 0xFFu) + 1u;      /* (its marked frame, where it has one: its box's) */
}

static bool br_over(goon *g)
{
	return g->lying == 0u || --g->lying == 0u;
}

/* a thing's animation, of any of the sets */
static void br_thing_look(uint32_t object, unsigned kind, unsigned animation)
{
	const unsigned own = g_block;

	g_block = BR_TYPE + kind;
	set_animation(0u, object, animation_address(animation));
	g_block = own;
}

/* one of its things put at a place on the screen, its depth and its height */
static int br_thing(unsigned what, unsigned kind, unsigned animation, int screen_x, int depth, int z, bool left)
{
	unsigned which = 0;
	uint32_t object;

	while (which < BR_THINGS && g_br.thing[which].object != 0u)
		which++;
	if (which >= BR_THINGS || (object = kt_make_of(BR_TYPE + kind, 0u, 0u, screen_x, depth, z > 0 ? (unsigned)z : 0u, 0u)) == 0u)
		return -1;
	memset(&g_br.thing[which], 0, sizeof(g_br.thing[which]));
	g_br.thing[which].object = object;
	g_br.thing[which].kind = (uint8_t)what;
	g_br.thing[which].z = z << 8;
	goon_of(object)->timer = 0u;
	if (left)
		OBJECT(object)->flags |= 0x40u;
	br_thing_look(object, kind, animation);
	return (int)which;
}

static void br_thing_gone(unsigned which)
{
	const uint32_t object = g_br.thing[which].object;

	if (object != 0u && (OBJECT(object)->kind & 0x7Fu) == GOON_KIND && goon_of(object)->hat == KT_HAT)
		kt_gone(object, goon_of(object));
	g_br.thing[which].object = 0u;
	g_br.thing[which].kind = BT_NONE;
}

static void br_things_gone(void)
{
	for (unsigned which = 0; which < BR_THINGS; which++)
		if (g_br.thing[which].object != 0u)
			br_thing_gone(which);
}

/* a piece it sheds: up and to a side, falling and bouncing */
static void br_debris(uint32_t object, unsigned kind, unsigned animation, int dx, int z, int xs, int ys, int zs)
{
	const int which = br_thing(BT_DEBRIS, kind, animation, (int16_t)OBJECT(object)->screen_x + dx, (int16_t)OBJECT(object)->screen_y,
		OBJECT(object)->height_whole + z, xs < 0);

	if (which < 0)
		return;
	g_br.thing[which].xs = xs;
	g_br.thing[which].ys = ys;
	g_br.thing[which].zs = zs;
}

/* its things, each frame: its bombs, shots and pieces; the part it holds out; its balloon and what its scenes move */
static void br_thing_run(uint32_t object, goon *t)
{
	unsigned which = 0;

	if (t->variant == KT_SCENE)     /* (a piece of the closing scenes, of one of its sets: they move it) */
		return;
	while (which < BR_THINGS && g_br.thing[which].object != object)
		which++;
	if (which >= BR_THINGS)
	{
		kt_gone(object, t);
		return;
	}
	g_br.thing[which].timer++;
	switch (g_br.thing[which].kind)
	{
	case BT_BALLOON:
		if (g_br.thing[which].timer >= 0x80u)
			br_thing_gone(which);
		return;
	case BT_MAGGIE:         /* (tossed away: up and off to the left, 128 frames) */
		OBJECT(object)->x += (uint32_t)g_br.thing[which].xs;
		OBJECT(object)->y += (uint32_t)g_br.thing[which].ys;
		g_br.thing[which].z += g_br.thing[which].zs;
		OBJECT(object)->height = (uint16_t)g_br.thing[which].z;
		if (g_br.thing[which].timer >= 0x80u)
			br_thing_gone(which);
		return;
	case BT_SHOT:           /* (level across the office: it strikes from 16 frames on, and bursts at a wall) */
		if (g_br.thing[which].timer == 0x10u)
			kt_strikes(object, true, 1u);
		{
			bool struck = false;    /* (a player it has just struck, by it: it bursts there) */

			for (unsigned seat = 0; seat < SEATS && g_br.thing[which].timer > 0x10u; seat++)
				struck = struck || (in_play(seat) && OBJECT(SEAT_OBJECT(seat))->routine == 4u
					&& abs(across(object, SEAT_OBJECT(seat))) < 0x18 && abs(in_depth(object, SEAT_OBJECT(seat))) < 0x0C);
			if (!struck && !sm_wall(object, g_br.thing[which].xs, 0) && (int16_t)OBJECT(object)->screen_x >= MOD_SCREEN_LEFT - 0x20
				&& (int16_t)OBJECT(object)->screen_x <= MOD_SCREEN_RIGHT + 0x20)
			{
				OBJECT(object)->x += (uint32_t)g_br.thing[which].xs;
				return;
			}
		}
		{
			kt_strikes(object, false, 0u);
			br_thing_look(object, BK_CC, BX_BURST);
			g_br.thing[which].kind = BT_BURST;
			g_br.thing[which].timer = 0u;
			return;
		}
	case BT_BURST:
		if (g_br.thing[which].timer >= 33u)
			br_thing_gone(which);
		return;
	case BT_BOMB:           /* (falling) */
	case BT_FUSE:           /* (landed: it slides on 32 frames, then blasts) */
		if (sm_wall(object, g_br.thing[which].xs, 0))
			g_br.thing[which].xs = -g_br.thing[which].xs;
		if (sm_wall(object, 0, g_br.thing[which].ys))
			g_br.thing[which].ys = -g_br.thing[which].ys;
		OBJECT(object)->x += (uint32_t)g_br.thing[which].xs;
		OBJECT(object)->y += (uint32_t)g_br.thing[which].ys;
		if (g_br.thing[which].kind == BT_BOMB)
		{
			g_br.thing[which].zs -= 0x60;
			g_br.thing[which].z += g_br.thing[which].zs;
			if (g_br.thing[which].z <= 0)
			{
				g_br.thing[which].z = 0;
				effect(0x5200u, 0u);
				br_thing_look(object, BK_CC, 0x07u);
				g_br.thing[which].kind = BT_FUSE;
				g_br.thing[which].timer = 0u;
			}
		}
		else if (g_br.thing[which].timer >= 0x20u)
		{
			effect(0x4C00u, 0u);
			mod_stage_shake(0x20u);
			mod_stage_flash(4);             /* (its white flash) */
			br_thing_look(object, BK_CC, BX_BLAST);
			kt_strikes(object, true, 2u);
			g_br.thing[which].kind = BT_BLAST;
			g_br.thing[which].timer = 0u;
		}
		OBJECT(object)->height = (uint16_t)((uint32_t)g_br.thing[which].z + ((uint32_t)OBJECT(object)->floor_height << 8));
		return;
	case BT_BLAST:          /* (its blow its first frames; gone after 54) */
		if (g_br.thing[which].timer == 3u)
			kt_strikes(object, false, 0u);
		if (g_br.thing[which].timer >= 54u)
			br_thing_gone(which);
		return;
	case BT_DEBRIS:         /* (three bounces, each half the last, then 64 frames blinking away) */
		if (sm_wall(object, g_br.thing[which].xs, 0))
			g_br.thing[which].xs = -g_br.thing[which].xs;
		OBJECT(object)->x += (uint32_t)g_br.thing[which].xs;
		OBJECT(object)->y += (uint32_t)g_br.thing[which].ys;
		g_br.thing[which].zs -= 0x60;
		g_br.thing[which].z += g_br.thing[which].zs;
		if (g_br.thing[which].z <= 0)
		{
			g_br.thing[which].z = 0;
			g_br.thing[which].zs = -g_br.thing[which].zs / 2;
			if (g_br.thing[which].state < 3u && ++g_br.thing[which].state == 3u)
				g_br.thing[which].timer = 0u;
		}
		OBJECT(object)->height = (uint16_t)g_br.thing[which].z;
		if (g_br.thing[which].state == 3u)
		{
			OBJECT(object)->flags = (uint8_t)((OBJECT(object)->flags & ~0x80u) | ((tmnt_board.frame & 1u) ? 0u : 0x80u));
			if (g_br.thing[which].timer >= 0x40u)
				br_thing_gone(which);
		}
		return;
	case BT_PART:           /* (held out before it, going with it, striking) */
		if (!g_br.holding || !g_br.put || g_br.gone)
		{
			br_thing_gone(which);
			return;
		}
		{
			const bool left = (OBJECT(g_br.object)->flags & 0x40u) != 0u;
			const int x = (int16_t)OBJECT(g_br.object)->screen_x + (left ? -0x30 : 0x30);

			OBJECT(object)->x += (uint32_t)((x - (int16_t)OBJECT(object)->screen_x) * 256);
			OBJECT(object)->y += (uint32_t)(((int16_t)OBJECT(g_br.object)->screen_y - (int16_t)OBJECT(object)->screen_y) * 256);
			OBJECT(object)->flags = (uint8_t)((OBJECT(object)->flags & ~0x40u) | (left ? 0x40u : 0u));
			OBJECT(object)->attack = (uint8_t)((left ? 0x80u : 0u) | 4u);
		}
		return;
	case BT_BURNS:          /* (a blow on him: he gives up at once, and who struck him takes Maggie up later) */
		if (kt_hit(object) && g_br.burns_by == 0u)
		{
			const uint32_t attacker = 0x60000u | OBJECT(object)->attacker;

			g_br.burns_by = is_seat_object(attacker) ? seat_of(attacker) + 1u : SEATS + 1u;
			effect(0x6300u, 0u);
		}
		return;
	default:                /* (the wall's piece: its scene's) */
		return;
	}
}

static void br_enter(uint32_t object, goon *g)
{
	g_br.object = object;
	g_br.put = true;
	g_br.gone = false;
	g_br.form = 0u;
	OBJECT(object)->flags = 0x81u;          /* (shown, out of the blows' reach) */
	OBJECT(object)->health_bars = 0x40u;
	OBJECT(object)->health = 0x10u;
	OBJECT(object)->depth = 8u;
	g->life = k_br_life[0];
	g_br.health_mark = g->life;
	g->target = NOBODY;
	g_br.target = NOBODY;
	OBJECT(object)->routine = ROBOT_BURNS;
	g->step = RS_ENTRANCE;
	br_look(object, g, BL(BK_CC, 0x00));
	br_log("stands in the wall");
}

static void br_walk_on(uint32_t object, goon *g)
{
	OBJECT(object)->flags &= (uint8_t)~0x0Cu;
	sm_hittable(object, true);
	g->step = RS_WALK;
	g_br.wait = 0u;
	g_br.look = 0xFFFFu;
}

static void br_new_form(uint32_t object, goon *g)
{
	g->life = k_br_life[g_br.form];
	g_br.health_mark = g->life;
	g_br.lob_frames = g_br.volley_frames = g_br.part_frames = 0u;
	br_walk_on(object, g);
	br_log("goes on as its next form");
}

static void br_gloat(uint32_t object, goon *g)
{
	effect(0x3F38u, 0u);
	if (g_br.form < 2u)
		stand_still(object);
	sm_hittable(object, false);
	g->step = RS_GLOAT;
	br_look(object, g, k_br_gloat[g_br.form]);
}

/* its move: only the floor's edges stop it (it turns from them); off the floor, in the wall it came out of, free */
static void br_step(uint32_t object)
{
	const int xs = OBJECT(object)->x_speed, ys = OBJECT(object)->y_speed;
	const int ahead = xs > 0 ? xs + 0x2000 : xs < 0 ? xs - 0x2000 : 0;

	/* (the Japanese set's turns back where its next step would take it within 79 of the screen's top: here past the
	   depth 6E, as far back; its speed up and down and its walk's direction the other way) */
	if (JAPANESE(BOSSES) && ys > 0 && (int16_t)OBJECT(object)->screen_y + ys / 256 > 0x6E)
	{
		OBJECT(object)->y_speed = (int16_t)-ys;
		g_br.walk_direction = (0u - g_br.walk_direction) & 0xFFu;
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "frame %llu: Mr. Burns' robot turns back near the screen's top (the Japanese set's)\n",
				(unsigned long long)tmnt_board.frame);
	}

	if (mod_simpsons_floor_under(object) != 0xFF)
	{
		if (sm_wall(object, ahead, 0))
		{
			g_br.walk_direction = (0x80u - g_br.walk_direction) & 0xFFu;
			stand_still(object);
		}
		else if (sm_wall(object, 0, ys))
		{
			g_br.walk_direction = (0u - g_br.walk_direction) & 0xFFu;
			stand_still(object);
		}
		else if (sm_wall(object, ahead, ys))
		{
			g_br.walk_direction = (g_br.walk_direction + 0x80u) & 0xFFu;
			stand_still(object);
		}
	}
	/* (nor past the screen's sides: there its floor ends within that game's narrower screen; here it would walk out
	   of sight) */
	if ((OBJECT(object)->x_speed > 0 && (int16_t)OBJECT(object)->screen_x >= MOD_SCREEN_RIGHT - 0x30)
		|| (OBJECT(object)->x_speed < 0 && (int16_t)OBJECT(object)->screen_x <= MOD_SCREEN_LEFT + 0x30))
		OBJECT(object)->x_speed = 0;
	move_object(object);
}

static void br_slow(uint32_t object)
{
	OBJECT(object)->x_speed = (int16_t)(OBJECT(object)->x_speed / 4);
	OBJECT(object)->y_speed = (int16_t)(OBJECT(object)->y_speed / 4);
}

/* ... where the Japanese set's slows it by another: 'by' its speeds' divisor there (1 keeps them, 0 stops it) */
static void br_slow_japanese(uint32_t object, int by)
{
	if (!JAPANESE(BOSSES))
		br_slow(object);
	else if (by == 0)
		stand_still(object);
	else
	{
		OBJECT(object)->x_speed = (int16_t)(OBJECT(object)->x_speed / by);
		OBJECT(object)->y_speed = (int16_t)(OBJECT(object)->y_speed / by);
	}
}

/* a bomb lobbed from before it */
static void br_bomb(uint32_t object)
{
	static const int16_t k_ys[3] = { 0, -0x100, 0x100 };
	const bool left = (OBJECT(object)->flags & 0x40u) != 0u;
	const int which = br_thing(BT_BOMB, BK_CC, 0x08u, (int16_t)OBJECT(object)->screen_x + (left ? -1 : 1) * k_br_bomb_dx[g_br.form],
		(int16_t)OBJECT(object)->screen_y, k_br_bomb_z[g_br.form], left);

	if (which < 0)
	{
		br_log("HAS NO ROOM FOR A BOMB");
		return;
	}
	g_br.thing[which].xs = left ? -0x200 : 0x200;
	g_br.thing[which].ys = k_ys[g_br.bombs % 3u];
	br_log("lobs a bomb");
}

static void br_hit(uint32_t object, goon *g)
{
	const uint32_t attacker = 0x60000u | OBJECT(object)->attacker;
	const bool by_player = is_seat_object(attacker);
	const unsigned move = (OBJECT(object)->hit & 0x7Fu) % 12u;
	const unsigned blow = g->thrown_blow ? g->thrown_blow : by_player ? player_blow(seat_of(attacker), move) : 0u;
	const unsigned takes = blow_takes(by_player, blow ? blow >> 8 : 4u);

	g->thrown_blow = 0u;
	OBJECT(object)->routine = ROBOT_BURNS;
	OBJECT(object)->health_bars = 0x40u;
	OBJECT(object)->health = 0x10u;
	OBJECT(object)->flags &= (uint8_t)~0x0Eu;
	g->hitter = by_player ? (uint8_t)(seat_of(attacker) + 1u) : 0u;
	g->life = (uint8_t)(g->life > takes ? g->life - takes : 0u);
	g_br.holding = false;
	if (g_br.form < 2u)
		stand_still(object);
	effect(0x6600u, 0xA8u);
	if (g->life <= k_br_beaten[players() - 1u])
	{
		g_br.wait = 0x40u;
		g_br.sub = 0u;
		if (g_br.form < 2u)             /* (its first two: it shakes, cries out, sheds, falls, lies, and rises) */
		{
			g->step = RS_SHAKE;
			br_look(object, g, k_br_stand[g_br.form]);
		}
		else if (g_br.form < 4u)        /* (its tank: it sheds as it goes) */
		{
			effect(0x6E00u, 0u);
			br_slow_japanese(object, 0);    /* (the Japanese set's stops as it breaks) */
			g->step = RS_SHED;
			br_look(object, g, k_br_breaking[g_br.form]);
		}
		else                            /* (its last: it staggers off to where Mr. Burns steps out) */
		{
			g->step = RS_LAST;
			g_br.wait = 0xC0u;
			g_br.last_frames = 0x100u;
			br_look(object, g, BL(BK_D4, 0x04));
		}
		br_log("is broken");
		return;
	}
	mod_boss_effect(MOD_PLANT_HIT);         /* (its flash) */
	br_log("is hit");
	g->step = RS_HURT;
	g_br.wait = 0x10u;
	br_look(object, g, k_br_hurt[g_br.form]);
}

/* walking: what it starts, if anything */
static bool br_decide(uint32_t object, goon *g, uint32_t target)
{
	const unsigned p = players() - 1u, form = g_br.form;
	const int dx = across(object, target), dy = in_depth(object, target);
	const bool middle = (int16_t)OBJECT(object)->screen_x >= 0x60 && (int16_t)OBJECT(object)->screen_x <= 0x1A0;
	const bool reach = abs(dx) <= 0x58 && dy >= 0 && dy <= 0x12;

	if (g_br.lob_frames > (JAPANESE(BOSSES) ? 0x480u : 0x280u) && middle)     /* (the Japanese set's 480) */
	{
		g_br.lob_frames = 0u;
		g_br.bombs = 0u;
		face(object, dx);
		sm_hittable(object, false);
		if (form >= 2u)
			br_slow_japanese(object, 16);   /* (the Japanese set's to a 16th as it aims) */
		else
			stand_still(object);
		g->step = RS_LOB_AIM;
		br_look(object, g, k_br_aim[form]);
		br_log("aims a bomb");
		return true;
	}
	/* (for tests: TMNT_ROBOT_VOLLEY has it fire wherever its target is) */
	if (form == 1u && g_br.volley_frames >= 0x80u && ((abs(dx) > 0x58 && dy >= 0 && dy <= 0x22 && middle) || getenv("TMNT_ROBOT_VOLLEY")))
	{
		face(object, dx);
		stand_still(object);
		sm_hittable(object, false);
		g_br.volley_frames = 0u;
		g_br.shots = 0u;
		effect(0x7D00u, 0u);
		g->step = RS_VOLLEY;
		br_look(object, g, BL(BK_CD, 0x03));
		br_log("fires a volley");
		return true;
	}
	if (reach)
	{
		const unsigned chance = roll(object);

		if (OBJECT(target)->routine == 4u)      /* (its target down) */
		{
			br_gloat(object, g);
			return true;
		}
		g_br.choice = form == 0u && k_br_second[p] > chance ? 1u : 0u;
		g_br.wait = 0x20u;
		/* (the Japanese set's quick attacks far more often in its first four forms: its table's 80 C0 FF FF) */
		if ((form != 4u && JAPANESE(BOSSES) ? mod_japanese_byte("burns_robot_quick_attack_chances_forms_0_to_3", p,
				k_br_quick[0][p]) : k_br_quick[form == 4u][p]) > chance
			|| (!JAPANESE(BOSSES) && g_br.health_mark - g->life > 0x0Cu))    /* (the Japanese set's not by the life lost) */
		{
			if (!JAPANESE(BOSSES))
				g_br.health_mark = g->life;
			g_br.wait = 0u;
		}
		if (form < 2u)
			stand_still(object);
		else
			br_slow_japanese(object, 1);    /* (the Japanese set's keeps its speed into its lunge) */
		g->step = RS_WIND_UP;
		br_look(object, g, k_br_stand[form]);
		return true;
	}
	if ((form == 2u || form == 3u) && g_br.part_frames >= 0x200u)   /* (the part it holds out: it walks on) */
	{
		g_br.part_frames = 0u;
		if (players() >= 3u)
			sm_hittable(object, false);
		g->step = RS_PART_START;
		br_look(object, g, k_br_attack[form][1]);
	}
	return false;
}

/* a walking frame's aim, turn, speeds and facing */
static void br_walk(uint32_t object, uint32_t target)
{
	const int dx = across(object, target), dy = in_depth(object, target);
	const unsigned aim = db_direction(dx + (dx < 0 ? 0x40 : -0x40), dy);
	const int turn = (int8_t)(aim - g_br.walk_direction);
	/* (its turn a frame, by its form: the first at once, the Japanese set's first 8) */
	const int most = g_br.form == 0u ? (JAPANESE(BOSSES) ? 8 : 0x80) : g_br.form == 1u ? 1 : 3;

	g_br.walk_direction = (g_br.walk_direction + (unsigned)(turn > most ? most : turn < -most ? -most : turn)) & 0xFFu;
	db_speed(object, g_br.walk_direction, k_br_speed[g_br.form]);
	face(object, dx);
}

static void robot_burns(uint32_t object, goon *g)
{
	const unsigned form = g_br.form, p = players() - 1u;
	uint32_t target;

	g_br.lob_frames++;
	g_br.volley_frames++;
	g_br.part_frames++;
	g_br.ticks++;
	if (g->step > RS_ENTRANCE && g->step < RS_SHAKE)       /* (its target: the nearest, kept 64 frames) */
	{
		if (g_br.target_frames != 0u)
			g_br.target_frames--;
		if (g_br.target >= NOBODY || !in_play(g_br.target) || g_br.target_frames == 0u)
		{
			g_br.target = nearest_player(object);
			g_br.target_frames = 0x40u;
		}
	}
	target = g_br.target < NOBODY ? SEAT_OBJECT(g_br.target) : 0u;
	switch (g->step)
	{
	case RS_ENTRANCE:       /* (its entrance: the scene moves it) */
		break;
	case RS_WALK:
		if (target == 0u || (sm_player_down() && nearest_player(object) >= NOBODY))
		{
			br_gloat(object, g);
			break;
		}
		if (br_decide(object, g, target))
			break;
		if (g->step == RS_WALK && g_br.look != k_br_walk[form])
			br_look(object, g, k_br_walk[form]);
		if (g->step == RS_WALK && form == 0u && g_br.ticks % 21u == 10u)
			effect(0x5A00u, 0u);            /* (its steps) */
		if (form == 1u && (tmnt_board.frame & 0x3Fu) == 0u)
			effect(0x1300u, 0u);            /* (its tracks) */
		br_walk(object, target);
		br_step(object);
		break;
	case RS_WIND_UP:        /* (its wait, a blow still reaching it; then its swing, none until it is over) */
		if (form < 2u)
			stand_still(object);
		else
			br_step(object);
		if (g_br.wait != 0u)
		{
			g_br.wait--;
			break;
		}
		effect(0x7D00u, 0u);
		if (!JAPANESE(BOSSES))          /* (the Japanese set's swing is not shielded) */
			sm_hittable(object, false);
		g->step = RS_SWING;
		br_look(object, g, k_br_attack[form][g_br.choice]);
		br_log(g_br.choice ? "swings both arms" : "swings");
		break;
	case RS_SWING:
		if (form >= 2u)
			br_step(object);
		if (g_br.ticks == g_br.mark)   /* (its marked frame: the blow, 3 frames) */
		{
			OBJECT(object)->damage = 0x303u;
			OBJECT(object)->attack = (uint8_t)(((OBJECT(object)->flags & 0x40u) ? 0x80u : 0u) | 4u);
			OBJECT(object)->flags = (uint8_t)((OBJECT(object)->flags & ~8u) | 4u);
		}
		else if (g_br.ticks == g_br.mark + 3u)
			OBJECT(object)->flags &= (uint8_t)~0x0Cu;
		if (br_over(g))
			br_walk_on(object, g);
		break;
	case RS_VOLLEY:         /* (a shot on the marked frame of each of its looks: CD's 03, then 0E for each more) */
	case RS_VOLLEY_NEXT:
		if (g_br.ticks == g_br.mark)
		{
			const bool left = (OBJECT(object)->flags & 0x40u) != 0u;
			const int which = br_thing(BT_SHOT, BK_CD, BX_SHOT, (int16_t)OBJECT(object)->screen_x + (left ? -8 : 8),
				(int16_t)OBJECT(object)->screen_y, OBJECT(object)->height_whole + 0x20, left);

			if (which >= 0)
				g_br.thing[which].xs = left ? -0x500 : 0x500;
			effect(0x1D00u, 0u);
		}
		if (!br_over(g))
			break;
		if (++g_br.shots < k_br_shots[p])
		{
			g->step = RS_VOLLEY_NEXT;
			br_look(object, g, BL(BK_CD, 0x0E));
		}
		else
		{
			g->step = RS_VOLLEY_END;
			br_look(object, g, BL(BK_CD, 0x0C));
		}
		break;
	case RS_VOLLEY_END:
		if (br_over(g))
			br_walk_on(object, g);
		break;
	case RS_PART_START:     /* (the part it holds out: it raises it, holds it 64 frames, walking on all the while) */
	case RS_PART_RAISE:
	case RS_PART_HOLD:
		if (target)
			br_walk(object, target);
		br_step(object);
		if (g->step == RS_PART_START && br_over(g))
		{
			effect(0x1100u, 0u);
			g->step = RS_PART_RAISE;
			br_look(object, g, form == 2u ? BL(BK_CE, 0x06) : BL(BK_D2, 0x09));
		}
		else if (g->step == RS_PART_RAISE && g_br.ticks >= g_br.mark)
		{
			const bool left = (OBJECT(object)->flags & 0x40u) != 0u;
			const int which = br_thing(BT_PART, form == 2u ? BK_CE : BK_D2, form == 2u ? BX_PART_CE : BX_PART_D2,
				(int16_t)OBJECT(object)->screen_x + (left ? -0x30 : 0x30), (int16_t)OBJECT(object)->screen_y, 0, left);

			sm_hittable(object, true);
			g_br.holding = which >= 0;
			if (which >= 0)
				kt_strikes(g_br.thing[which].object, true, 1u);
			g_br.wait = 0x40u;
			g->step = RS_PART_HOLD;
			br_log("holds a part out");
		}
		else if (g->step == RS_PART_HOLD && (g_br.wait == 0u || --g_br.wait == 0u))
		{
			g_br.holding = false;
			br_walk_on(object, g);
		}
		break;
	case RS_LOB_AIM:
		if (form >= 2u)
			br_step(object);
		if (g_br.ticks == g_br.mark)
			br_bomb(object);
		if (br_over(g))
		{
			g->step = RS_LOB_RECOVER;
			br_look(object, g, k_br_recover[form]);
		}
		break;
	case RS_LOB_RECOVER:
		if (form >= 2u)
			br_step(object);
		if (!br_over(g))
			break;
		if (form == 4u && ++g_br.bombs < 3u)    /* (its last form: three, the second nearer, the third further back) */
		{
			br_slow_japanese(object, 1);    /* (the Japanese set's keeps its speed into its bombs) */
			g->step = RS_LOB_AIM;
			br_look(object, g, k_br_aim[form]);
		}
		else
			br_walk_on(object, g);
		break;
	case RS_GLOAT:          /* (until a player is up; then 32 frames, and on) */
		if (form >= 2u)
			br_step(object);
		if (nearest_player(object) < NOBODY && !sm_player_down())
		{
			sm_hittable(object, true);
			g_br.wait = 0x20u;
			g->step = RS_GLOAT_WAIT;
		}
		break;
	case RS_GLOAT_WAIT:
		if (g_br.wait == 0u || --g_br.wait == 0u)
			br_walk_on(object, g);
		break;
	case RS_HURT:
		if (form >= 2u)
			br_step(object);
		if (g_br.wait == 0u || --g_br.wait == 0u)
			br_walk_on(object, g);
		break;
	case RS_SHAKE:          /* (broken, its first two forms: it shakes 64 frames, then cries out) */
	case RS_CRY:
		OBJECT(object)->x_speed = (tmnt_board.frame & 1u) ? -0x300 : 0x300;
		OBJECT(object)->y_speed = 0;
		br_step(object);
		if (g->step == RS_SHAKE)
		{
			if (--g_br.wait != 0u)
				break;
			if (form == 0u)
				effect(0xFD00u, 0u);
			effect(0x6E00u, 0u);
			g->step = RS_CRY;
			br_look(object, g, k_br_breaking[form]);
			break;
		}
		if (g_br.ticks < g_br.mark)
			break;
		/* (it sheds two pieces, and falls from 32 up) */
		stand_still(object);
		if (form == 0u)
		{
			br_debris(object, BK_CC, 0x10u, 0x10, 0x20, 0x100, 0, 0x500);
			br_debris(object, BK_CC, 0x10u, -0x10, 0x20, -0x100, 0, 0x500);
		}
		else
		{
			br_debris(object, BK_CD, 0x07u, 0, 0x20, 0x100, -0x40, 0x500);
			br_debris(object, BK_CD, 0x07u, 0, 0x20, -0x100, -0x20, 0x300);
		}
		OBJECT(object)->height = (uint16_t)(OBJECT(object)->height + 0x2000u);
		OBJECT(object)->height_speed = 0;
		g->step = RS_FALL;
		br_look(object, g, BL(BK_CD, 0x01));
		br_log("sheds its pieces and falls");
		break;
	case RS_FALL:
		if (fall(object, 0x60))
		{
			g_br.wait = 0x80u;
			g->step = RS_LIE;
		}
		break;
	case RS_LIE:
		if (--g_br.wait != 0u)
			break;
		if (form == 0u)
			br_tune(0xAA00u);
		g->step = RS_RISE;
		br_look(object, g, form == 0u ? BL(BK_CD, 0x02) : BL(BK_CE, 0x00));
		break;
	case RS_RISE:
		if (!br_over(g))
			break;
		g_br.form++;
		effect(0x3F35u, 0u);
		g_br.wait = 0x40u;
		g->step = RS_NEW_FORM;
		br_look(object, g, k_br_stand[g_br.form]);
		break;
	case RS_NEW_FORM:
		if (--g_br.wait == 0u)
			br_new_form(object, g);
		break;
	case RS_SHED:           /* (its tank broken: its pieces off on its look's marked frame, and it goes on at once) */
		br_step(object);
		if (g_br.ticks < g_br.mark)
			break;
		if (form == 2u)
		{
			br_debris(object, BK_CE, 0x10u, 0x50, 0x20, 0x80, 0, 0x500);
			br_debris(object, BK_CE, 0x10u, -0x30, 0x20, -0x100, 0, 0x500);
			br_debris(object, BK_CE, 0x10u, 0x30, 0x20, 0x100, 0, 0x500);
		}
		else
		{
			br_tune(0xAC00u);
			br_debris(object, BK_D2, 0x0Eu, 0x48, 0x30, 0x100, 0, 0x500);
			br_debris(object, BK_D2, 0x0Eu, -0x48, 0x30, -0x100, 0, 0x500);
			br_debris(object, BK_D2, 0x0Fu, -0x48, 0x20, -0x100, 0, 0x500);
		}
		g_br.form++;
		br_new_form(object, g);
		break;
	case RS_LAST:           /* (its last form broken: it staggers to where Mr. Burns steps out, 420 along the stage and A8
	                           up that game's screen) */
		{
			const int dx = c7_across(0x420) - (int16_t)OBJECT(object)->screen_x, dy = c7_depth(0xA8) - (int16_t)OBJECT(object)->screen_y;
			/* (straight at it, and there it only staggers: that game turns it 3 of 256 a frame, which here left it
			   circling short of the place) */
			g_br.walk_direction = db_direction(dx, dy);
			if (abs(dx) > 3 || abs(dy) > 3)
				db_speed(object, g_br.walk_direction, k_br_speed[4]);
			else
				stand_still(object);
			OBJECT(object)->x_speed = (int16_t)(OBJECT(object)->x_speed + ((tmnt_board.frame & 1u) ? -0x300 : 0x300));
			move_object(object);
			if (g_br.wait != 0u)
			{
				g_br.wait--;
				break;
			}
			if (--g_br.last_frames != 0u && (abs(dx) > 0x20 || abs(dy) > 0x20))
				break;
			effect(0x6E00u, 0u);
			effect(0x6E00u, 0u);
			stand_still(object);
			g->step = RS_LAST_STOP;
			br_look(object, g, BL(BK_D4, 0x08));
			br_log("stops");
		}
		break;
	case RS_LAST_STOP:      /* (Mr. Burns out of it where it stands, and it falls away) */
		if (!br_over(g))
			break;
		{
			const int which = br_thing(BT_BURNS, BK_D3, 0x00u, (int16_t)OBJECT(object)->screen_x, (int16_t)OBJECT(object)->screen_y, 0, false);

			g_br.burns = which >= 0 ? g_br.thing[which].object : 0u;
			g_br.burns_by = 0u;
			if (g_br.burns)
				OBJECT(g_br.burns)->flags |= 0x02u;     /* (he can be hit) */
		}
		g->step = RS_LEAVE;
		br_look(object, g, BL(BK_D4, 0x09));
		break;
	case RS_LEAVE:
		if (!br_over(g))
			break;
		if (g->hitter && g->hitter <= 4u)
			queue_job((uint16_t)(0x400u | TABLE8(attack_hit_jobs, 3u - ((g->hitter - 1u) & 3u))));
		else if (g->hitter)
			add_point_to_score(SEAT_RECORD(g->hitter - 1u) + 6u);
		if (g->hitter)    /* (and the Japanese set's own for it: JAPANESE SCORES) */
			japanese_points(g->hitter - 1u, 10u);
		g_br.gone = true;
		g_br.act = BV_BURNS;
		g_br.f = 0u;
		br_log("is gone: Mr. Burns stands there");
		remove_object(object);
		return;
	default:
		br_walk_on(object, g);
		break;
	}
}

/* (the players' way to their places in its scene: steered as a closing scene's are) */
static unsigned br_stick(unsigned seat)
{
	const uint32_t object = SEAT_OBJECT(seat & 7u);
	const int x = c7_across(0x3ED + 0x20 * (int)k_c7_set[kf_who(seat)]) - 10 * (int)(seat >= 4u ? 1u + (seat & 1u) : 0u);
	const int dx = x - (int16_t)OBJECT(object)->screen_x, dy = c7_depth(0xB0) - (int16_t)OBJECT(object)->screen_y;
	unsigned stick = 0;

	if (g_br.act != BV_STORY || !in_play(seat))
		return 0u;
	if (dx > 2)
		stick |= 2u;
	else if (dx < -2)
		stick |= 1u;
	if (dy > 2)
		stick |= 4u;
	else if (dy < -2)
		stick |= 8u;
	return stick;
}

/* Smithers is gone: the scene between the two begins (or, with TMNT_NO_ROBOT, for tests, the stage is over) */
static void br_start(void)
{
	if (getenv("TMNT_NO_ROBOT"))
	{
		mod_simpsons_stage_won();
		return;
	}
	memset(&g_br, 0, sizeof(g_br));
	g_br.act = BV_EXIT;
	g_br.target = NOBODY;
	mod_simpsons_players_stop();
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "frame %llu: the power plant's scene after Smithers starts\n", (unsigned long long)tmnt_board.frame);
}

/* the scene's frames, and the robot's put-in */
static void robot_burns_frame(void)
{
	static int piece = -1;

	if (!mod_power_plant() || g_br.act == BV_NONE)
	{
		if (g_br.act != BV_NONE || g_br.hole)
		{
			mod_stage_hole(0);
			memset(&g_br, 0, sizeof(g_br));
		}
		piece = -1;
		return;
	}
	g_br.f++;
	switch (g_br.act)
	{
	case BV_EXIT:           /* (the players stand still) */
		mod_simpsons_camera_drive(true, 0, 0);
		if (mod_simpsons_players_idle() || g_br.f >= 180u)
		{
			g_br.act = BV_STORY;
			g_br.f = 0u;
		}
		break;
	case BV_STORY:          /* (to their places, the screen to 33C and its top, 160 frames) */
		mod_simpsons_camera_drive(true, mod_simpsons_camera_x() < 0x33C ? 0x200 : mod_simpsons_camera_x() > 0x33E ? -0x200 : 0,
			mod_simpsons_camera_y() > 0 ? -0x100 : 0);
		if (g_br.f < 0xA0u)
			break;
		for (unsigned seat = 0; seat < SEATS; seat++)
			if (in_play(seat))
				OBJECT(SEAT_OBJECT(seat))->flags &= (uint8_t)~0x40u;
		g_br.act = BV_ENTRANCE;
		g_br.f = 0u;
		/* (the piece of wall: 420 along the stage, E0 up that game's screen, 32 up) */
		piece = br_thing(BT_PIECE, BK_CC, BX_PIECE, c7_across(0x420), c7_depth(0xE0), 0x20, false);
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "frame %llu: the power plant's wall bursts (its piece %s)\n", (unsigned long long)tmnt_board.frame,
				piece >= 0 ? "out" : "NOT PUT");
		break;
	case BV_ENTRANCE:
		mod_simpsons_camera_drive(true, 0, 0);
		if (g_br.f == 0x1Fu)
		{
			if (piece >= 0 && g_br.thing[piece].kind == BT_PIECE)
				OBJECT(g_br.thing[piece].object)->y -= 0x1000u;
			bc_end(&g_pp.portrait);
			mod_stage_hole(1);
			g_br.hole = true;
			effect(0x4F00u, 0u);
		}
		if (g_br.f == 0x3Cu && piece >= 0 && g_br.thing[piece].kind == BT_PIECE)
			br_thing_gone((unsigned)piece);
		if (g_br.f == 0x21u && !g_br.put)
			springfield_put(BR_TYPE, c7_across(0x420), c7_depth(0xE8), 0u, 0u, 0u, 0u);
		if (!g_br.put || g_br.gone)
		{
			if (g_br.f > 0x30u)     /* (no room for it: none) */
			{
				mod_simpsons_camera_drive(false, 0, 0);
				mod_simpsons_players_go();
				g_br.act = BV_DONE;
				mod_simpsons_stage_won();
			}
			break;
		}
		if (g_br.f == 0x22u)
			OBJECT(g_br.object)->y -= 0x1000u;
		if (g_br.f == 0x62u)
		{
			br_thing(BT_BALLOON, BK_CC, BX_BALLOON, (int16_t)OBJECT(g_br.object)->screen_x - 0x20, (int16_t)OBJECT(g_br.object)->screen_y - 2,
				OBJECT(g_br.object)->height_whole + 0x6C, false);
			effect(0x3F36u, 0u);
			br_look(g_br.object, goon_of(g_br.object), BL(BK_CC, 0x01));
			br_log("speaks");
		}
		if (g_br.f > 0x62u && g_br.toss == 0u && g_br.ticks >= g_br.mark)       /* (its look's marked frame: 157 there) */
		{
			g_br.toss = g_br.f;
			const int which = br_thing(BT_MAGGIE, BK_CC, 0x02u, (int16_t)OBJECT(g_br.object)->screen_x, (int16_t)OBJECT(g_br.object)->screen_y,
				OBJECT(g_br.object)->height_whole + 0x40, false);

			if (which >= 0)
			{
				g_br.thing[which].xs = -0x100;
				g_br.thing[which].ys = -0x40;
				g_br.thing[which].zs = 0x100;
			}
			effect(0x0301u, 0u);
		}
		if (g_br.toss != 0u && g_br.f == g_br.toss + 0x40u)
		{
			effect(0x1400u, 0u);
			br_tune(0x9900u);
			br_look(g_br.object, goon_of(g_br.object), BL(BK_CC, 0x03));
			mod_simpsons_camera_drive(false, 0, 0);
			mod_simpsons_players_go();
		}
		if (g_br.toss != 0u && g_br.f == g_br.toss + 0x63u)
		{
			g_br.lob_frames = g_br.volley_frames = g_br.part_frames = 0u;
			br_walk_on(g_br.object, goon_of(g_br.object));
			g_br.act = BV_FIGHT;
			br_log("fights");
		}
		break;
	case BV_FIGHT:
		break;
	case BV_BURNS:          /* (Mr. Burns: he gives up 192 frames on, or once he is hit, and 32 later the stage is over) */
		if (g_br.burns_by != 0u && g_br.f < 0xC0u)
			g_br.f = 0xC0u;
		if (g_br.f == 0xC0u)
		{
			if (g_br.burns)
				OBJECT(g_br.burns)->flags &= (uint8_t)~0x0Eu;
			br_tune(0x9800u);
			effect(0x3F39u, 0u);
			if (g_br.burns)
			{
				OBJECT(g_br.burns)->flags |= 0x40u;
				br_thing_look(g_br.burns, BK_D3, 0x01u);
			}
		}
		if (g_br.f == 0xE0u)
		{
			g_br.act = BV_DONE;
			if (getenv("TMNT_GOONS_LOG"))
				fprintf(stderr, "frame %llu: Mr. Burns is beaten\n", (unsigned long long)tmnt_board.frame);
			plant_end_start();      /* (the closing scenes: their section) */
			mod_simpsons_stage_won();
		}
		break;
	default:
		break;
	}
}

/* ---- the power plant's closing scenes ----

   After Mr. Burns gives up, as there (its mr_burns_run and rescued_maggie_run, stage_8.c's phases from 0A on, and
   scenes/stage_ends.c's stage_8_end):
   - Maggie, whom the robot tossed away, drops back in beside him from 256 up, bounces four times off to the right,
     sits up (48), looks about, crawls left (45 every 16 frames), stops and looks again, and crawls on until she is
     96 from him; there she sits 128 frames. Mr. Burns, as she lands, lies back (3F2C);
   - meanwhile, once the players stand still, the screen goes until he is B0 across that game's screen and to its
     lowest, and the players walk to their places past him, 32 apart and 16 further back, 255 frames;
   - then the end scene: Mr. Burns' face and Maggie's hand with her pacifier (its map's area 2; the tune 96), 144
     frames; the picture's other side, 96; Maggie putting it in his mouth (three pieces over the picture, one of them
     blinking; 45 every 32 frames), 256; the office again, 448 frames: Mr. Burns lying, Maggie sitting by him, the
     players by them, one of them taking her up after 128 frames; the family's members nobody plays walk in from the
     left (their voices 3F08 on), and with all four played Patty, Selma and Grampa after them (3F09, 3F0A); and the
     family together (its area 3; its colours going round, its palette effect 39; the tune 8B), 320 frames.
   The game's ending follows (below). In the reunion the players are drawn as the family, by its own looks, as in the
   stage's opening; in the office before it they are themselves, and only stand. */
#define PE_TYPE 107u
enum { PE_CRAWL, PE_SIT, PE_LOOK, PE_STOP, PE_TURN, PE_HUG, PE_FACE, PE_HAND, PE_BLINK, PE_PACIFIER, PE_PATTY, PE_PATTY_WALK,
	PE_SELMA, PE_SELMA_WALK, PE_GRAMPA, PE_GRAMPA_WALK };
enum { PE_FAMILY = PE_GRAMPA_WALK + 1, PE_GRASS, PE_GESTURE, PE_TOSS, PE_TOSSED, PE_TOSSED_2, PE_TOSSED_3 };
enum { PC_OFF, PC_OFFICE, PC_FACE, PC_VIEW, PC_PIECES, PC_REUNION, PC_HUG, PC_ROLL, PC_DONE };
/* (the staff roll's pages, as that game's tables have them, staff_roll_titles and staff_roll_names: a title in its
   small font, and one or two names in its big one, each with its row and column of the fixed layer) */
typedef struct { uint8_t row, column; const char *text; } pe_line;
static const struct { pe_line title, name[3]; } k_pe_pages[] = {
	{ { 0, 0, NULL }, { { 8, 0x14, "THE SIMPSONS" }, { 0x0B, 0x1C, "STAFF" } } },
	{ { 0x0A, 0x14, "MAIN PAROGRAM" }, { { 0x0C, 0x18, "A.SUZUKI" } } },
	{ { 6, 0x14, "SOFTWARE DESIGN" }, { { 8, 0x18, "HIROTAKA_2" }, { 0x0B, 0x18, "NWK" } } },
	{ { 0x0A, 0x14, "GRAPHIC DESIGN" }, { { 0x0C, 0x18, "K.NAKAMURA" } } },
	{ { 0x0A, 0x14, "MAIN CHARACTER DESIGN" }, { { 0x0C, 0x18, "Y.TAKANO" } } },
	{ { 6, 0x14, "CHARACTER DESIGN" }, { { 8, 0x18, "K.NAKAJIMA" }, { 0x0B, 0x18, "N.YOKOKI" } } },
	{ { 0x0A, 0x14, "SOUND PROGRAM & EFFECT" }, { { 0x0C, 0x18, "H.SHIKAMA" } } },
	{ { 0x0A, 0x14, "MUSIC BY" }, { { 0x0C, 0x18, "N.HANZAWA" } } },
	{ { 0x0A, 0x14, "HARDWARE DESIGN" }, { { 0x0C, 0x18, "H.MATSUURA" } } },
	{ { 6, 0x14, "PACKAGE DESIGN" }, { { 8, 0x18, "N.SATOH" }, { 0x0B, 0x18, "K.KAMIYA" } } },
	{ { 6, 0x14, "SPECIAL GUEST" }, { { 8, 0x18, "H.IUCHI_4" }, { 0x0B, 0x18, "M.SAMEJIMA" } } },
	{ { 0x0A, 0x14, "SPECIAL THANKS" }, { { 0x0C, 0x18, "M.INOUE" } } },
	{ { 0x0A, 0x14, "SPECIAL THANKS" }, { { 0x0C, 0x18, "A.NARITA" } } },
	{ { 0x0A, 0x14, "SPECIAL THANKS" }, { { 0x0C, 0x18, "TEAM GX963" } } },
	{ { 0x0A, 0x14, "SPECIAL THANKS" }, { { 0x0C, 0x18, "H.IMAI" } } },
	{ { 0x0A, 0x14, "MANAGEMENT" }, { { 0x0C, 0x1C, "S.KIDO" } } },
	{ { 0x0A, 0x14, "SUPERVISOR" }, { { 0x0C, 0x18, "K.NAKAMURA" } } },
	{ { 0x0A, 0x14, "CREATED BY" }, { { 0x0C, 0x14, "MATT GROENING" } } },
	{ { 0, 0, NULL }, { { 8, 0x16, "THANK YOU" }, { 0x0B, 0x1C, "FOR" }, { 0x0E, 0x18, "PLAYING" } } },
	/* (its maker's logo, small tiles of the fixed layer, 41 on: the font's 'a' on has them here) */
	{ { 0x0C, 0x1A, "abcdefghijklm" }, { { 0, 0, NULL } } } };
static struct
{
	unsigned state, f, story_f, maggie_step, maggie_wait, bounces, walkers, page, gesture, tossed_step, zoom, family_zoom;
	bool story, maggie_done, landed, turtles_stay;
	bc_actor ball, maggie, piece[3], walker[7], burns, cast[SEATS], japanese[7];
	uint8_t walker_set[7], walker_step[7];
	uint8_t japanese_wait[7], japanese_run[7], japanese_stop[7];    /* (JAPANESE ENDING CAST's seven) */
	int16_t walker_stop[7];
	int sx, sy;                     /* (where Mr. Burns lies, on the screen) */
} g_pe;

/* (the end scene's pieces over its pictures: that game's y 80 and its height there, which for these pushes them down
   the screen, as a depth here; measured against that game's pictures: Maggie's eyes in the family together) */
#define PE_PIECE_DEPTH(z) (0x80 - 0x88 + (z) - 0x18)

static void pe_log(const char *what)
{
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "frame %llu: the power plant's closing scenes: %s\n", (unsigned long long)tmnt_board.frame, what);
}

static void pe_put(bc_actor *a, unsigned type, unsigned look, int screen_x, int depth, int z)
{
	pp_put(a, type, look, screen_x, depth, z);
	if (a->on)
		goon_of(a->object)->front = 0u;
}

/* Mr. Burns has given up: Maggie drops back in beside him */
static void plant_end_start(void)
{
	memset(&g_pe, 0, sizeof(g_pe));
	g_pe.state = PC_OFFICE;
	if (g_br.burns)
	{
		g_pe.sx = (int16_t)OBJECT(g_br.burns)->screen_x;
		g_pe.sy = (int16_t)OBJECT(g_br.burns)->screen_y;
	}
	pe_put(&g_pe.ball, BR_TYPE, 1u, g_pe.sx + 0x20, g_pe.sy, 0x100);
	g_pe.ball.az = -0x60;
	pe_log("Maggie drops in");
}

/* the stage engine's, once the players stand still: their walk to their places by him */
static bool plant_closing_start(void)
{
	if (g_pe.state != PC_OFFICE)
		return false;
	g_pe.story = true;
	g_pe.story_f = 0u;
	pe_log("the players go to Mr. Burns");
	return true;
}

static unsigned pe_stick(unsigned seat)
{
	const uint32_t object = SEAT_OBJECT(seat & 7u);
	int dx, dy;
	unsigned stick = 0;

	if (g_pe.state != PC_OFFICE || !g_pe.story || !in_play(seat) || !g_br.burns)
		return 0u;
	dx = (int16_t)OBJECT(g_br.burns)->screen_x + 0x20 * (int)k_c7_set[kf_who(seat)] - 10 * (int)(seat >= 4u ? 1u + (seat & 1u) : 0u)
		- (int16_t)OBJECT(object)->screen_x;
	dy = (int16_t)OBJECT(g_br.burns)->screen_y + 0x10 - (int16_t)OBJECT(object)->screen_y;
	if (dx > 2)
		stick |= 2u;
	else if (dx < -2)
		stick |= 1u;
	if (dy > 2)
		stick |= 4u;
	else if (dy < -2)
		stick |= 8u;
	return stick;
}

/* Maggie: her fall and her bounces, then her looks and her crawl to him */
static void pe_maggie(void)
{
	static const uint8_t k_look[4] = { PE_STOP, PE_TURN, PE_LOOK, PE_CRAWL }, k_wait[4] = { 0x20, 0x20, 0x40, 0x28 };

	if (g_pe.ball.on)
	{
		bc_move(&g_pe.ball);
		if (g_pe.ball.on && g_pe.ball.z <= (g_pe.landed ? 0 : 0x1000) && g_pe.ball.zs < 0)
		{
			if (!g_pe.landed)       /* (her first landing: off to the right, and he lies back) */
			{
				g_pe.landed = true;
				g_pe.ball.xs = 0x300;
				g_pe.ball.ys = -0x80;
				effect(0x3F2Cu, 0u);
				if (g_br.burns)
					br_thing_look(g_br.burns, BK_D3, 0x02u);
			}
			else
				g_pe.bounces++;
			g_pe.ball.z = 0;
			g_pe.ball.zs = -g_pe.ball.zs / 2;
		}
		if (g_pe.ball.on && g_pe.bounces >= 4u)
		{
			const int x = (int16_t)OBJECT(g_pe.ball.object)->screen_x, y = (int16_t)OBJECT(g_pe.ball.object)->screen_y;

			bc_end(&g_pe.ball);
			effect(0x4800u, 0u);
			pe_put(&g_pe.maggie, PE_TYPE, PE_STOP, x, y, 0);
			bc_face(&g_pe.maggie, -1);
			g_pe.maggie_step = 0u;
			g_pe.maggie_wait = k_wait[0];
		}
		else if (!g_pe.ball.on)         /* (off the screen: she is taken as there) */
			g_pe.maggie_done = true;
		return;
	}
	if (!g_pe.maggie.on || g_pe.maggie_done)
		return;
	if (g_pe.maggie_step % 4u >= 2u && (tmnt_board.frame & 0x0Fu) == 0u)
		effect(0x4500u, 0u);
	if (g_pe.maggie_step == 8u)             /* (by him: she sits 128 frames) */
	{
		if (--g_pe.maggie_wait == 0u)
		{
			g_pe.maggie_done = true;
			pe_log("Maggie sits by Mr. Burns");
		}
		return;
	}
	bc_move(&g_pe.maggie);
	if (g_pe.maggie_step == 7u)             /* (her second crawl: until she is 96 from him) */
	{
		if (!g_pe.maggie.on || (int16_t)OBJECT(g_pe.maggie.object)->screen_x - (g_br.burns ? (int16_t)OBJECT(g_br.burns)->screen_x : g_pe.sx) <= 0x60)
		{
			g_pe.maggie.xs = 0;
			bc_look(&g_pe.maggie, PE_SIT);
			g_pe.maggie_step = 8u;
			g_pe.maggie_wait = 0x80u;
		}
		return;
	}
	if (--g_pe.maggie_wait != 0u)
		return;
	g_pe.maggie_step++;
	if (g_pe.maggie_step % 4u == 0u)
		effect(0x4800u, 0u);
	bc_look(&g_pe.maggie, k_look[g_pe.maggie_step % 4u]);
	g_pe.maggie.xs = g_pe.maggie_step % 4u == 3u ? -0x80 : 0;
	g_pe.maggie_wait = k_wait[g_pe.maggie_step % 4u];
}

/* A player whose character is a turtle stays a turtle in the family's glad poses: it hops for joy where it stands,
   16 up, every 48 frames (the turtle game has no cheer for its players: its turtle_cheer_animation is a far-off
   figure of one scene's), and they shout "Cowabunga" (the turtle game's coin's sound's sample, once: its sound command
   8D, the second of the two the coin's 86 plays) */
static bool pe_turtle(unsigned seat)
{
	return mod_player_character[seat & 7u] < 4u;
}

static void pe_turtles_cheer(bool shout)
{
	bool any = false;

	for (unsigned seat = 0; seat < SEATS; seat++)
		if (in_play(seat) && pe_turtle(seat))
		{
			const uint32_t player = SEAT_OBJECT(seat);
			const unsigned t = (unsigned)((tmnt_board.frame + 12u * seat) % 48u);

			any = true;
			OBJECT(player)->height = (uint16_t)(((uint16_t)OBJECT(player)->floor_height << 8)
				+ (t < 20u ? (16u * 4u * t * (20u - t) / 400u) << 8 : 0u));
		}
	if (any && shout)
		queue_sound(0x8Du);
}

static void pe_hide_players(void)
{
	for (unsigned seat = 0; seat < SEATS; seat++)
		if (in_play(seat) && !(g_pe.turtles_stay && pe_turtle(seat)))
		{
			OBJECT(SEAT_OBJECT(seat))->screen_y = (uint16_t)-0x100;
			OBJECT(SEAT_OBJECT(seat))->y = (uint32_t)(-0x100 << 8);
		}
}

static void pe_pieces_end(void)
{
	for (unsigned each = 0; each < 3u; each++)
		bc_end(&g_pe.piece[each]);
}

/* one who walks in from the left in the reunion: a family member nobody plays (its set), Patty, Selma or Grampa */
static void pe_walker(unsigned type, unsigned look, unsigned set, int x, int depth, int stop)
{
	bc_actor *a = &g_pe.walker[g_pe.walkers];

	if (g_pe.walkers >= 7u)
		return;
	pe_put(a, type, look, x, depth, 0);
	g_pe.walker_set[g_pe.walkers] = (uint8_t)set;
	g_pe.walker_step[g_pe.walkers] = 0u;
	g_pe.walker_stop[g_pe.walkers] = (int16_t)stop;
	g_pe.walkers++;
}

/* The Japanese set's seven more at the reunion (JAPANESE ENDING CAST): Santa's Little Helper, the cats and the rest,
   from its table (stage_8_end_reunion_table: each one's set, its run and the animation it stops on, its place from
   the reunion's spot, its wait and its run), the mod's type 200's looks (mod/tools/mapping.py, JAPANESE_CAST): each
   waits, then runs in from the left at 140 a frame its while, and stops on its animation */
#define JAPANESE_CAST_TYPE 200u
#define JAPANESE_CAST_ROWS ((16u * 12u + 5u) * 32u)    /* (the power plant's page's rows 5 and 6, in mod_palette) */
static uint8_t g_pe_kept_rows[64];
static bool g_pe_rows_kept;

static void pe_japanese_cast(void)
{
	static const uint8_t k_sets[6] = { 0xA5, 0xA6, 0xA7, 0xA8, 0xC5, 0x86 };    /* (JAPANESE_CAST's order) */

	if (mod_goon_block_of(JAPANESE_CAST_TYPE) == 0u)
		return;
	/* (that scene's sprite rows 5 and 6 there, the dog's and the cat's, in the power plant's page's while it lasts: those
	   of the ending's family on the hill and of the end scene's pictures, kept to be put back) */
	{
		size_t length = 0;
		const uint8_t *rows = mod_japanese_piece("stage_8_end_reunion_rows", &length);

		if (rows && length >= 64u)
		{
			memcpy(g_pe_kept_rows, &mod_palette[JAPANESE_CAST_ROWS], 64u);
			memcpy(&mod_palette[JAPANESE_CAST_ROWS], rows, 64u);
			g_pe_rows_kept = true;
		}
	}
	for (unsigned each = 0; each < 7u; each++)
	{
		const unsigned at = 9u * each, set = mod_japanese_byte("stage_8_end_reunion_table", at, 0u);
		const int dx = (int16_t)(mod_japanese_byte("stage_8_end_reunion_table", at + 3u, 0u) << 8
			| mod_japanese_byte("stage_8_end_reunion_table", at + 4u, 0u));
		const int dy = (int16_t)(mod_japanese_byte("stage_8_end_reunion_table", at + 5u, 0u) << 8
			| mod_japanese_byte("stage_8_end_reunion_table", at + 6u, 0u));
		unsigned look = 0;

		while (look < 6u && k_sets[look] != set)
			look++;
		if (look >= 6u)
			continue;
		pe_put(&g_pe.japanese[each], JAPANESE_CAST_TYPE, 2u * look, g_pe.sx + dx, g_pe.sy + dy, 0);
		bc_face(&g_pe.japanese[each], 1);
		g_pe.japanese_stop[each] = (uint8_t)(2u * look + 1u);
		g_pe.japanese_wait[each] = (uint8_t)mod_japanese_byte("stage_8_end_reunion_table", at + 7u, 0x40u);
		g_pe.japanese_run[each] = (uint8_t)mod_japanese_byte("stage_8_end_reunion_table", at + 8u, 0xC0u);
	}
	pe_log("the Japanese set's seven more come to the reunion");
}

static void pe_japanese_cast_frame(void)
{
	for (unsigned each = 0; each < 7u; each++)
	{
		bc_actor *a = &g_pe.japanese[each];

		if (!a->on)
			continue;
		if (g_pe.japanese_wait[each] != 0u)
			g_pe.japanese_wait[each]--;
		else if (g_pe.japanese_run[each] != 0u)
		{
			OBJECT(a->object)->x += 0x140u;         /* (moved without bc_move: they come from past the screen's left) */
			if (--g_pe.japanese_run[each] == 0u)
				bc_look(a, g_pe.japanese_stop[each]);
		}
	}
}

static void pe_reunion_start(void)
{
	unsigned present = 0, standers = 0, walkers = 0;
	bool taker = false;

	mod_stage_picture(0, 0);
	mod_stage_picture_bars(0);
	pe_pieces_end();
	pe_put(&g_pe.burns, BR_TYPE + BK_D3, 0u, g_pe.sx, g_pe.sy, 0);
	if (g_pe.burns.on)
	{
		br_thing_look(g_pe.burns.object, BK_D3, 0x03u);
		bc_face(&g_pe.burns, -1);
	}
	pe_put(&g_pe.maggie, PE_TYPE, PE_SIT, g_pe.sx + 0x60, g_pe.sy - 0x10, 0);
	bc_face(&g_pe.maggie, -1);
	/* (the players, drawn as the family by their own looks, as in the stage's opening, themselves out of sight: who
	   struck Mr. Burns takes her, or the first; the others stand by, glad) */
	for (unsigned seat = 0; seat < SEATS; seat++)
		if (in_play(seat))
		{
			const unsigned set = k_c7_set[kf_who(seat)];
			const bool takes = g_br.burns_by >= 1u && g_br.burns_by <= SEATS && in_play(g_br.burns_by - 1u) ? seat == g_br.burns_by - 1u : !taker;
			const int x = takes ? g_pe.sx + 0x70 : g_pe.sx + 0x60 - 0x20 * (int)standers++, y = takes ? g_pe.sy - 0x0E : g_pe.sy + 0x10;

			taker = taker || takes;
			present |= 1u << set;
			if (pe_turtle(seat))    /* (a turtle: itself, there, cheering) */
			{
				const uint32_t player = SEAT_OBJECT(seat);

				OBJECT(player)->x = (uint32_t)(x << 8);
				OBJECT(player)->y = (uint32_t)(y << 8);
				OBJECT(player)->screen_x = (uint16_t)x;
				OBJECT(player)->screen_y = (uint16_t)y;
				OBJECT(player)->height = 0u;
				OBJECT(player)->flags |= 0x40u;
				continue;
			}
			pe_put(&g_pe.cast[seat], C7_TYPE, C7_LOOKS_EACH * set + (takes ? C7_STAND : C7_CHEER), x, y, 0);
			bc_face(&g_pe.cast[seat], -1);
		}
	g_pe.turtles_stay = true;
	pe_turtles_cheer(true);
	g_pe.walkers = 0u;
	for (unsigned set = 0; set < 4u; set++)         /* (the family's members nobody plays) */
		if (!(present & (1u << set)))
			pe_walker(C7_TYPE, C7_LOOKS_EACH * set + C7_WALK, set, g_pe.sx - 0x180 - 0x20 * (int)walkers, g_pe.sy - 0x10,
				g_pe.sx + 0x20 - 0x20 * (int)walkers), walkers++;
	if (present == 0x0Fu)                           /* (all four played: Patty, Selma and Grampa) */
	{
		pe_walker(PE_TYPE, PE_PATTY_WALK, 4u, g_pe.sx - 0x180, g_pe.sy + 0x10, g_pe.sx);
		pe_walker(PE_TYPE, PE_SELMA_WALK, 5u, g_pe.sx - 0x1A0, g_pe.sy + 0x10, g_pe.sx - 0x20);
		pe_walker(PE_TYPE, PE_GRAMPA_WALK, 6u, g_pe.sx - 0x180, g_pe.sy + 0x10, g_pe.sx - 0x40);
	}
	if (JAPANESE(ENDING_CAST))
		pe_japanese_cast();
	pe_log("the reunion in the office");
}

static void pe_reunion(void)
{
	if (g_pe.f == 0x80u)            /* (she is taken up) */
	{
		bc_end(&g_pe.maggie);
		if (g_pe.walkers == 3u && g_pe.walker_set[0] == 4u)
		{
			effect(0x3F09u, 0u);
			effect(0x3F0Au, 0u);
		}
	}
	if (g_pe.f < 0x80u && (tmnt_board.frame & 0x1Fu) == 0u)
		effect(0x4500u, 0u);
	pe_japanese_cast_frame();
	for (unsigned each = 0; each < g_pe.walkers; each++)
	{
		bc_actor *a = &g_pe.walker[each];
		const unsigned set = g_pe.walker_set[each];

		if (!a->on || g_pe.walker_step[each] == 2u)
			continue;
		if (g_pe.walker_step[each] == 0u)
		{
			if (g_pe.f < 0x20u)
				continue;
			a->xs = set < 4u ? 0x300 : set < 6u ? 0x200 : 0x100;
			g_pe.walker_step[each] = 1u;
		}
		/* (they come from past the screen's left: moved without bc_move, which takes away what is off it) */
		OBJECT(a->object)->x += (uint32_t)a->xs;
		if ((int16_t)OBJECT(a->object)->screen_x >= g_pe.walker_stop[each])
		{
			a->xs = 0;
			g_pe.walker_step[each] = 2u;
			if (set < 4u)
			{
				effect(0x3F08u + set, 0u);
				bc_look(a, C7_LOOKS_EACH * set + C7_CHEER);
			}
			else
				bc_look(a, set == 4u ? PE_PATTY : set == 5u ? PE_SELMA : PE_GRAMPA);
		}
	}
}

/* ---- the game's ending, as there (its scenes/ending.c): the night sky over the town and the family on the hill
   (its map scene 8E; the stars twinkling, its palette effect 3A), the staff roll over them, a page every 161 frames
   from 161 on (a title in its small font, the names in its big one), the sky creeping a pixel every 104 frames, 27
   times; the family's gesture at 560, 1371 and 1942; at 2912 one of them tosses a thing up (2991, its sound 0101),
   which rises, comes down past them growing and is gone at 3327; from 3052 the family drifts up and shrinks; THANK
   YOU FOR PLAYING at 3059; from 3327 the picture is dimmed; over at 3712. Attack or jump ends it from its 193rd
   frame. Its maker's logo comes after the last page, with its flash (its palette effect 48) at 3583. */
static void pe_texts_clear(void)
{
	for (unsigned row = 6u; row <= 0x10u; row++)
		mod_text_line(row, 0u, "", 0u);
}

static void pe_roll_start(void)
{
	pe_pieces_end();
	mod_stage_pictures(7, 8);
	mod_stage_picture_y(0, 0);
	mod_stage_picture_bars(1);
	mod_boss_effect(MOD_PLANT_SKY);
	pe_put(&g_pe.piece[1], PE_TYPE, PE_GRASS, 0xE0 + 0x20, 0x80 - 0x88, 0x18);
	pe_put(&g_pe.piece[0], PE_TYPE, PE_FAMILY, 0xE0 + 0x20, 0x80 - 0x88, 0x20);
	g_pe.state = PC_ROLL;
	g_pe.f = 0u;
	g_pe.page = 0u;
	g_pe.family_zoom = 0x40u;
	pe_log("the ending's staff roll");
}

static void pe_roll_end(const char *why)
{
	pe_texts_clear();
	pe_pieces_end();
	mod_stage_fade(0);
	g_pe.state = PC_DONE;
	pe_log(why);
	mod_simpsons_stage_closed();
}

static void pe_roll(void)
{
	const unsigned i = g_pe.f, page = i / 161u;

	if (!mod_boss_effect_on(MOD_PLANT_STARS))
		mod_boss_effect(MOD_PLANT_STARS);
	for (unsigned seat = 0; seat < SEATS && i >= 193u; seat++)
		if (in_play(seat) && bn_pressed(seat))
		{
			pe_roll_end("its staff roll skipped");
			return;
		}
	mod_stage_picture_y((int)(i / 104u < 27u ? i / 104u : 27u), 0);
	if (page != g_pe.page && page >= 1u && page <= sizeof(k_pe_pages) / sizeof(k_pe_pages[0]))    /* (the next page, all at once) */
	{
		g_pe.page = page;
		pe_texts_clear();
		if (k_pe_pages[page - 1u].title.text)
			mod_text_line(k_pe_pages[page - 1u].title.row, k_pe_pages[page - 1u].title.column, k_pe_pages[page - 1u].title.text, MOD_TEXT_STAGE);
		if (page == sizeof(k_pe_pages) / sizeof(k_pe_pages[0]))        /* (the logo's two other rows) */
		{
			mod_text_line(0x0Du, 0x19u, "nopqrstuvwxyz{", MOD_TEXT_STAGE);
			mod_text_line(0x0Eu, 0x19u, "|}", MOD_TEXT_STAGE);
		}
		for (unsigned name = 0; name < 3u; name++)
			if (k_pe_pages[page - 1u].name[name].text)
				mod_text_line(k_pe_pages[page - 1u].name[name].row, k_pe_pages[page - 1u].name[name].column,
					k_pe_pages[page - 1u].name[name].text, MOD_TEXT_STAGE | MOD_TEXT_BIG);
	}
	if (i == 560u || i == 1371u || i == 1942u)      /* (the family's gesture, 250 frames) */
	{
		bc_look(&g_pe.piece[0], PE_GESTURE);
		g_pe.gesture = 225u;
	}
	if (g_pe.gesture != 0u && --g_pe.gesture == 0u)
		bc_look(&g_pe.piece[0], PE_FAMILY);
	if (i == 0xB60u)
		bc_look(&g_pe.piece[0], PE_TOSS);
	if (i >= 0xB61u && g_pe.piece[1].on)            /* (the grass held still from there) */
		OBJECT(g_pe.piece[1].object)->frame_time = 8u;
	if (i == 0xBAFu)                                /* (the thing tossed up) */
	{
		effect(0x0101u, 0u);
		pe_put(&g_pe.piece[2], PE_TYPE, PE_TOSSED, 0xF0 + 0x20, 0x7E - 0x88, 0x60);
		g_pe.piece[2].xs = -0x10;
		g_pe.piece[2].zs = 0x1E0;
		g_pe.piece[2].az = -4;
		g_pe.tossed_step = 0u;
		g_pe.zoom = 0x40u;
	}
	if (i > 0xBAFu && g_pe.piece[2].on)             /* (it grows through its three looks, each from small, and is gone) */
	{
		bc_move(&g_pe.piece[2]);
		if (g_pe.piece[2].on && (i - 0xBAFu) % 3u == 0u && --g_pe.zoom == 0x30u)
		{
			if (++g_pe.tossed_step >= 3u)
				bc_end(&g_pe.piece[2]);
			else
			{
				bc_look(&g_pe.piece[2], PE_TOSSED + g_pe.tossed_step);
				g_pe.zoom = 0x60u;
			}
		}
		if (g_pe.piece[2].on)
			goon_of(g_pe.piece[2].object)->zoom = (uint8_t)(g_pe.zoom == 0x40u ? 0u : g_pe.zoom);
	}
	if (i == 0xBEBu)
		bc_look(&g_pe.piece[0], PE_FAMILY);
	if (i >= 0xBECu && g_pe.piece[0].on)            /* (the family drifts up and shrinks) */
	{
		g_pe.piece[0].zs = 4;
		bc_move(&g_pe.piece[0]);
		if ((tmnt_board.frame & 0x0Fu) == 0u)
			g_pe.family_zoom++;
		if (g_pe.piece[0].on)
			goon_of(g_pe.piece[0].object)->zoom = (uint8_t)g_pe.family_zoom;
	}
	if (i == 0xDFFu)                                /* (the logo's flash) */
		mod_boss_effect(MOD_PLANT_LOGO);
	if (i >= 0xCFFu)                                /* (the picture dimmed) */
		mod_stage_fade((int)(i - 0xCFFu < 0x40u ? (i - 0xCFFu) / 0x10u : 4u));
	if (i >= 0xE7Fu)
		pe_roll_end("over");
}

static void plant_end_frame(void)
{
	if (!mod_power_plant() || g_pe.state == PC_OFF)
	{
		if (g_pe.state != PC_OFF)
		{
			mod_stage_picture(0, 0);
			mod_stage_picture_x(0, 0);
			mod_stage_picture_bars(0);
			mod_stage_fade(0);
			pe_texts_clear();
			memset(&g_pe, 0, sizeof(g_pe));
		}
		return;
	}
	g_pe.f++;
	switch (g_pe.state)
	{
	case PC_OFFICE:
		pe_maggie();
		if (g_pe.story)
		{
			const int x = g_br.burns ? (int16_t)OBJECT(g_br.burns)->screen_x : 0xD0, camera = mod_simpsons_camera_x();

			g_pe.story_f++;
			if (g_pe.story_f == 0xA0u)      /* (there: the family's glad pose, the players drawn as it from here; a
			                                   turtle stays itself and cheers) */
			{
				for (unsigned seat = 0; seat < SEATS; seat++)
					if (in_play(seat) && !pe_turtle(seat))
						pe_put(&g_pe.cast[seat], C7_TYPE, C7_LOOKS_EACH * k_c7_set[kf_who(seat)] + C7_CHEER,
							(int16_t)OBJECT(SEAT_OBJECT(seat))->screen_x, (int16_t)OBJECT(SEAT_OBJECT(seat))->screen_y, 0);
				g_pe.turtles_stay = true;
				pe_turtles_cheer(true);
			}
			if (g_pe.story_f > 0xA0u)
			{
				pe_hide_players();
				pe_turtles_cheer(false);
			}
			mod_simpsons_camera_drive(true, x < 0xCF && camera > 0x310 ? -0x200 : x > 0xD1 && camera < 0x3C0 ? 0x200 : 0,
				mod_simpsons_camera_y() < 0x1F ? 0x100 : 0);
		}
		if (!g_pe.story || g_pe.story_f < 0xFFu || !g_pe.maggie_done)
			break;
		/* (the end scene: Mr. Burns' face and Maggie's hand) */
		if (g_br.burns)
		{
			g_pe.sx = (int16_t)OBJECT(g_br.burns)->screen_x;
			g_pe.sy = (int16_t)OBJECT(g_br.burns)->screen_y;
		}
		br_things_gone();
		g_br.burns = 0u;
		g_pe.turtles_stay = false;
		for (unsigned seat = 0; seat < SEATS; seat++)
			bc_end(&g_pe.cast[seat]);
		bc_end(&g_pe.maggie);
		bc_end(&g_pp.poster);
		mod_simpsons_camera_drive(true, 0, 0);
		mod_stage_pictures(3, 4);
		mod_stage_picture_y(0, 0);
		mod_stage_picture_x(0, 0);
		mod_stage_picture_bars(1);
		br_tune(0x9600u);
		pe_put(&g_pe.piece[0], PE_TYPE, PE_FACE, 0x118 + 0x20, PE_PIECE_DEPTH(0x60), 0);
		g_pe.state = PC_FACE;
		g_pe.f = 0u;
		pe_log("Mr. Burns' face");
		break;
	case PC_FACE:           /* (its piece held on its first frame) */
		mod_simpsons_camera_drive(true, 0, 0);
		pe_hide_players();
		if (g_pe.piece[0].on)
			OBJECT(g_pe.piece[0].object)->frame_time = 8u;
		if (g_pe.f < 0x90u)
			break;
		pe_pieces_end();
		mod_stage_picture_x(0, 0x130);
		g_pe.state = PC_VIEW;
		g_pe.f = 0u;
		break;
	case PC_VIEW:
		mod_simpsons_camera_drive(true, 0, 0);
		pe_hide_players();
		if (g_pe.f < 0x60u)
			break;
		mod_stage_picture_x(0, 0);
		pe_put(&g_pe.piece[0], PE_TYPE, PE_HAND, 0xB8 + 0x20, PE_PIECE_DEPTH(0x48), 0);
		pe_put(&g_pe.piece[1], PE_TYPE, PE_PACIFIER, 0xE0 + 0x20, PE_PIECE_DEPTH(0x78), 0);
		pe_put(&g_pe.piece[2], PE_TYPE, PE_BLINK, 0x120 + 0x20, PE_PIECE_DEPTH(0x78), 0);
		g_pe.state = PC_PIECES;
		g_pe.f = 0u;
		pe_log("Maggie's pacifier");
		break;
	case PC_PIECES:
		mod_simpsons_camera_drive(true, 0, 0);
		pe_hide_players();
		if (g_pe.piece[2].on)
			OBJECT(g_pe.piece[2].object)->flags = (uint8_t)((OBJECT(g_pe.piece[2].object)->flags & ~0x80u) | ((tmnt_board.frame & 0x20u) ? 0x80u : 0u));
		if ((tmnt_board.frame & 0x1Fu) == 0u)
			effect(0x4500u, 0u);
		if (g_pe.f < 0x100u)
			break;
		pe_reunion_start();
		g_pe.state = PC_REUNION;
		g_pe.f = 0u;
		break;
	case PC_REUNION:
		mod_simpsons_camera_drive(true, 0, 0);
		pe_hide_players();
		pe_turtles_cheer(false);
		pe_reunion();
		if (g_pe.f < 0x1C0u)
			break;
		g_pe.turtles_stay = false;
		for (unsigned each = 0; each < g_pe.walkers; each++)
			bc_end(&g_pe.walker[each]);
		for (unsigned seat = 0; seat < SEATS; seat++)
			bc_end(&g_pe.cast[seat]);
		for (unsigned each = 0; each < 7u; each++)
			bc_end(&g_pe.japanese[each]);
		if (g_pe_rows_kept)             /* (the page's rows as they were) */
		{
			memcpy(&mod_palette[JAPANESE_CAST_ROWS], g_pe_kept_rows, 64u);
			g_pe_rows_kept = false;
		}
		bc_end(&g_pe.burns);
		bc_end(&g_pe.maggie);
		mod_stage_pictures(5, 6);
		mod_stage_picture_y(0, 0);
		mod_stage_picture_bars(1);
		pe_put(&g_pe.piece[0], PE_TYPE, PE_HUG, 0xE7 + 0x20, PE_PIECE_DEPTH(0x78), 0);
		mod_boss_effect(MOD_PLANT_END);
		br_tune(0x8B00u);
		g_pe.state = PC_HUG;
		g_pe.f = 0u;
		pe_log("the family together");
		break;
	case PC_HUG:
		mod_simpsons_camera_drive(true, 0, 0);
		pe_hide_players();
		if ((tmnt_board.frame & 0x1Fu) == 0u)
			effect(0x4500u, 0u);
		if (g_pe.f < 0x140u)
			break;
		if (getenv("TMNT_NO_ENDING"))   /* (for tests: no staff roll) */
		{
			g_pe.state = PC_DONE;
			pe_log("over");
			mod_simpsons_stage_closed();
			break;
		}
		pe_roll_start();
		break;
	case PC_ROLL:
		mod_simpsons_camera_drive(true, 0, 0);
		pe_hide_players();
		pe_roll();
		break;
	default:
		pe_hide_players();
		break;
	}
}

/* whether one of its bosses fights, the players' controls theirs: Smithers from his fight's start until he is beaten,
   Mr. Burns' robot in its fight until it is gone (foot_arrivals: the Foot soldiers come meanwhile) */
static bool power_plant_fighting(void)
{
	if (g_sm.put && !g_sm.beaten && g_sm.object != 0u && OBJECT(g_sm.object)->flags != 0u)
	{
		const uint8_t step = goon_of(g_sm.object)->step;

		return step >= SS_FIGHT && !(step >= SS_BEATEN && step <= SS_VANISH);
	}
	return g_br.act == BV_FIGHT && !g_br.gone;
}

/* (with no boss, for tests: the stage is over 300 frames after its opening) */
static bool power_plant_over(void)
{
	return g_pp.done && tmnt_board.frame >= g_pp.done_frame + 300u;
}

static void pp_put(bc_actor *a, unsigned type, unsigned look, int screen_x, int depth, int z)
{
	memset(a, 0, sizeof(*a));
	a->object = kt_make_of(type, KT_SCENE, 0u, screen_x, depth, z > 0 ? (unsigned)z : 0u, look);
	a->z = z << 8;
	a->on = a->object != 0u;
	if (a->on)
	{
		goon_of(a->object)->timer = 0u;
		goon_of(a->object)->front = 2u;         /* (behind the stage's front layer) */
	}
}

static void power_plant_frame(void)
{
	if (!mod_power_plant())
	{
		mod_stage_plant_begun(0);
		if (g_pp.on || g_pp.done)
			memset(&g_pp, 0, sizeof(g_pp));
		return;
	}
	/* (its backdrop is black until its entrance scene is on: runtime/src/mod_stage.c) */
	mod_stage_plant_begun(g_pp.yard || g_pp.yard_done || g_pp.on || g_pp.done);
	/* (before and in its entrance scene nothing of the players shows: not their coming in, nor their markers) */
	if (!g_pp.on && !g_pp.done && !g_pp.yard_done)
		for (unsigned seat = 0; seat < SEATS; seat++)
			if (in_play(seat))
			{
				OBJECT(SEAT_OBJECT(seat))->screen_y = (uint16_t)-0x100;
				OBJECT(SEAT_OBJECT(seat))->y = (uint32_t)(-0x100 << 8);
				OBJECT(OBJECT_ADDRESS(40u + (seat & 3u)) + (seat >= 4u ? SEAT_BANK : 0u))->flags = 0u;     /* (its marker) */
			}
	if (!g_pp.on && !g_pp.done && !g_pp.yard_done && mod_simpsons_stage_started())  /* (its entrance scene first) */
	{
		for (unsigned seat = 0; seat < SEATS; seat++)
			if (in_play(seat))
			{
				OBJECT(SEAT_OBJECT(seat))->screen_y = (uint16_t)-0x100;
				OBJECT(SEAT_OBJECT(seat))->y = (uint32_t)(-0x100 << 8);
			}
		mod_simpsons_camera_drive(true, 0, 0);
		pp_yard();
		return;
	}
	if (!g_pp.on && !g_pp.done && mod_simpsons_stage_started())
	{
		g_pp.on = true;
		g_pp.f = 0u;
		for (unsigned seat = 0; seat < SEATS; seat++)
		{
			const unsigned set = k_c7_set[kf_who(seat)];

			if (!in_play(seat))
				continue;
			g_pp.set[seat] = (uint8_t)set;
			pp_put(&g_pp.family[seat], C7_TYPE, C7_LOOKS_EACH * set + C7_WALK,
				0x20 + k_pp_start[set][0] + 0x20 - mod_wide_left() - 10 * (int)(seat >= 4u ? 1u + (seat & 1u) : 0u),
				c7_depth(0xA8 + k_pp_start[set][1]), 0);
			g_pp.family[seat].xs = 0x200;
		}
		/* (the office's door: its back half, 32 down, and its front half, 32 up, unseen while it is shut) */
		pp_put(&g_pp.door, PP_TYPE, PP_DOOR, c7_across(0x330), c7_depth(0xD0) - 0x20, 0);
		pp_put(&g_pp.door_front, PP_TYPE, PP_DOOR_FRONT, c7_across(0x328), c7_depth(0x90), 0x20);
		if (g_pp.door_front.on)
			OBJECT(g_pp.door_front.object)->flags &= (uint8_t)~0x80u;
		/* (Mr. Burns' portrait on the office's wall: its list's type 21, that game's burns_breakout_run; 408 along the
		   stage by that game's pictures, over the wall) */
		pp_put(&g_pp.portrait, PP_TYPE, PP_BURNS, c7_across(0x408), c7_depth(0x110), 0);
		if (g_pp.portrait.on)
			goon_of(g_pp.portrait.object)->front = 0u;
		mod_simpsons_camera_drive(true, 0, 0);
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "frame %llu: the power plant's opening starts\n", (unsigned long long)tmnt_board.frame);
	}
	if (!g_pp.on)
		return;
	for (unsigned seat = 0; seat < SEATS; seat++)  /* (the players are not in it: out of sight) */
		if (in_play(seat))
		{
			OBJECT(SEAT_OBJECT(seat))->screen_y = (uint16_t)-0x100;
			OBJECT(SEAT_OBJECT(seat))->y = (uint32_t)(-0x100 << 8);
		}
	mod_simpsons_camera_drive(true, g_pp.f >= 0x61u ? 0x200 : 0, 0);
	if (g_pp.f == 0x139u)   /* (the door opens; the family in single file behind it) */
	{
		if (g_pp.door.on)
			kt_look(g_pp.door.object, PP_DOOR_OPEN);
		if (g_pp.door_front.on)
			OBJECT(g_pp.door_front.object)->flags |= 0x80u;
		effect(0x6000u, 0u);
		effect(0xFD00u, 0u);
		for (unsigned seat = 0; seat < SEATS; seat++)
			if (g_pp.family[seat].on)
			{
				const uint32_t object = g_pp.family[seat].object;
				const int x = 0xC0 + 0x20 * g_pp.set[seat] + 0x20 - 10 * (int)(seat >= 4u ? 1u + (seat & 1u) : 0u);

				OBJECT(object)->x += (uint32_t)((x - (int16_t)OBJECT(object)->screen_x) * 256);
				OBJECT(object)->y += (uint32_t)((c7_depth(0xA0) - (int16_t)OBJECT(object)->screen_y) * 256);
			}
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "frame %llu: the power plant's office door opens\n", (unsigned long long)tmnt_board.frame);
	}
	if (g_pp.f == 0x1A9u)   /* (... and shuts) */
	{
		if (g_pp.door.on)
			kt_look(g_pp.door.object, PP_DOOR);
		if (g_pp.door_front.on)
			OBJECT(g_pp.door_front.object)->flags &= (uint8_t)~0x80u;
		effect(0x6000u, 0u);
	}
	if (mod_simpsons_camera_x() > 0x320)    /* (there: the players have their characters again, where the family stands) */
	{
		for (unsigned seat = 0; seat < SEATS; seat++)
		{
			const uint32_t player = SEAT_OBJECT(seat);
			int x = 0xBE + 0x20 * (int)k_c7_set[kf_who(seat)] + 0x20;

			if (g_pp.family[seat].on)
				x = (int16_t)OBJECT(g_pp.family[seat].object)->screen_x;
			bc_end(&g_pp.family[seat]);
			if (!in_play(seat))
				continue;
			OBJECT(player)->x = (uint32_t)(x << 8);
			OBJECT(player)->y = (uint32_t)(c7_depth(0xA0) << 8);
			OBJECT(player)->screen_x = (uint16_t)x;
			OBJECT(player)->screen_y = (uint16_t)c7_depth(0xA0);
			OBJECT(player)->height = 0u;
			OBJECT(player)->flags &= (uint8_t)~0x40u;
		}
		bc_end(&g_pp.door);
		bc_end(&g_pp.door_front);
		/* (the glints on the office's windows, as there: its list's type EF, that game's poster_update) */
		pp_put(&g_pp.poster, PP_TYPE, PP_POSTER, c7_across(0x4BF), c7_depth(0xF8), 1);
		mod_simpsons_camera_drive(false, 0, 0);
		mod_music(0u);
		g_pp.on = false;
		g_pp.done = true;
		g_pp.done_frame = tmnt_board.frame;
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "frame %llu: the power plant's opening is over (the camera at %d; its windows' glints %s)\n", (unsigned long long)tmnt_board.frame,
				mod_simpsons_camera_x(), g_pp.poster.on ? "up" : "NOT PUT");
		return;
	}
	for (unsigned seat = 0; seat < SEATS; seat++)
		bc_move(&g_pp.family[seat]);
	g_pp.f++;
}

static void butte_music_parts(void)
{
	static const uint16_t k_parts[8][2] = { { 0x370, 0x7F01 }, { 0x3C5, 0x7F02 }, { 0x41A, 0x7F03 }, { 0x470, 0x7F04 },
		{ 0x4B0, 0x7F05 }, { 0x500, 0x7F06 }, { 0x550, 0x7F07 }, { 0x5A0, 0x7F00 } };
	static unsigned next;

	if (!mod_butte())
	{
		next = 0u;
		return;
	}
	if (mod_simpsons_camera_x() < 0x100)
		next = 0u;
	while (next < 8u && mod_simpsons_camera_x() >= k_parts[next][0])
	{
		if (!getenv("TMNT_GOONS_NO_TUNE"))
			effect(k_parts[next][1], 0u);
		if (getenv("TMNT_STAGE_LOG"))
			fprintf(stderr, "simpsons stage: frame %llu Springfield Butte's tune goes on to its part %04X\n",
				(unsigned long long)tmnt_board.frame, k_parts[next][1]);
		next++;
	}
}

/* ---- Springfield's opening ----
   As there (its stage_1_opening: stage_1_events runs the actor at 5640 on story script 38, which puts the others on
   39 to 3E), 161 frames from the stage's start, before its play, the camera still: the whole family stands outside
   the jewellers, startled, Homer sitting dazed where Smithers knocked him down; Smithers stands with Maggie, a man in
   a suit at each side of him; Grampa, Patty and Selma stand about. Patty walks off to the left from 56, Selma from
   64. At 81 one of the players calls "MAGGIE!" (the line over him 30 frames, his voice: 3F08 and his set), Marge
   stands and Homer lies flat; at 95 the family stands, at 96 Smithers and the men run off to the right, 3 a frame, at
   97 those of the family nobody plays walk off to the left, 4 a frame, and at 128 Grampa goes, 1 a frame. At 161
   what is left of them is gone and the players have their characters again where the family stood (a turtle in the
   place of the family member of its seat, as kf_who has them; seats 5 to 8 a little behind those of 1 to 4).
   Meanwhile the players are out of sight, and the stage's enemies wait (mod_simpsons_spawns: those due come once it
   is over), as do the Foot soldiers and the HURRY UP. Its places are that game's (its camera at 0, 10), its looks
   the mod's type 112 (mod/tools/mapping.py) and Channel 6's closing scenes' and the power plant's.
   TMNT_NO_OPENING=1 leaves it out. */
#define SO_TYPE         112u
enum { SO_STARTLED, SO_DAZED = 4, SO_SMITHERS, SO_SUIT, SO_SUIT_RUN, SO_PATTY, SO_PATTY_WALK, SO_SELMA, SO_SELMA_WALK,
	SO_GRAMPA_STAND, SO_GRAMPA_WALK };
enum { SO_FRAMES = 161, SO_CALL = 81, SO_STAND = 95, SO_RUN = 96, SO_LEAVE = 97, SO_LINE_GONE = SO_CALL + 30, SO_GRAMPA = 128 };
/* (that game's places there, by the set: Marge, Homer, Bart, Lisa) */
static const int16_t k_so_family[4][2] = { { 0xB0, 0xB0 }, { 0x90, 0xB8 }, { 0xC0, 0xC8 }, { 0xA0, 0xD0 } };
static struct
{
	bool on, done;
	unsigned f;
	bc_actor family[4];             /* (by the set) */
	bc_actor smithers, suit[2], grampa, twin[2], line;
} g_so;

static bool springfield_stage(void)
{
	return mod_stage_chosen() == 1u && area == 0u;
}

/* the frames left of it (0: not on), for the stage's enemies to wait so long (system/mod_simpsons_stage.c) */
unsigned mod_springfield_opening_left(void)
{
	return g_so.on && g_so.f < SO_FRAMES ? SO_FRAMES - g_so.f : 0u;
}

static void so_put(bc_actor *a, unsigned type, unsigned look, int x, int y, int z)
{
	pp_put(a, type, look, c7_across(x), c7_depth(y - 0x10), z);
	if (a->on)
		goon_of(a->object)->front = 0u;
}

static void so_log(const char *what)
{
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "frame %llu: Springfield's opening: %s\n", (unsigned long long)tmnt_board.frame, what);
}

/* (a player's place: its family member's in it, those of seats 5 to 8 a little behind) */
static void so_player_place(unsigned seat, int *x, int *depth)
{
	const unsigned set = k_c7_set[kf_who(seat)];
	const bc_actor *a = &g_so.family[set];

	*x = a->on ? (int16_t)OBJECT(a->object)->screen_x : c7_across(k_so_family[set][0]);
	*depth = a->on ? (int16_t)OBJECT(a->object)->screen_y : c7_depth(k_so_family[set][1] - 0x10);
	if (seat >= 4u)
	{
		*x -= 10 * (int)(1u + (seat & 1u));
		*depth += 8;
	}
}

static void so_start(void)
{
	static const int16_t k_suits[2][2] = { { 0xE0, 0xD8 }, { 0xF0, 0xA0 } };

	memset(&g_so, 0, sizeof(g_so));
	g_so.on = true;
	for (unsigned set = 0; set < 4u; set++)
		so_put(&g_so.family[set], SO_TYPE, set == 1u ? SO_DAZED : SO_STARTLED + set, k_so_family[set][0], k_so_family[set][1], 0);
	so_put(&g_so.smithers, SO_TYPE, SO_SMITHERS, 0x100, 0xC0, 0);
	for (unsigned suit = 0; suit < 2u; suit++)
		so_put(&g_so.suit[suit], SO_TYPE, SO_SUIT, k_suits[suit][0], k_suits[suit][1], 0);
	so_put(&g_so.grampa, SO_TYPE, SO_GRAMPA_STAND, 0x60, 0xC0, 0);
	so_put(&g_so.twin[0], SO_TYPE, SO_PATTY, 0x80, 0xF0, 0);
	so_put(&g_so.twin[1], SO_TYPE, SO_SELMA, 0xA8, 0xF0, 0);
	mod_simpsons_camera_drive(true, 0, 0);
	so_log("starts");
}

static void so_end(void)
{
	for (unsigned set = 0; set < 4u; set++)
		bc_end(&g_so.family[set]);
	bc_end(&g_so.smithers);
	bc_end(&g_so.suit[0]);
	bc_end(&g_so.suit[1]);
	bc_end(&g_so.grampa);
	bc_end(&g_so.twin[0]);
	bc_end(&g_so.twin[1]);
	bc_end(&g_so.line);
	mod_simpsons_camera_drive(false, 0, 0);
	g_so.on = false;
	g_so.done = true;
	so_log("over");
}

/* (the players out of sight: the turtle game's coming in before it, which shows before the stage's own frames run,
   and in it; their markers with them, out of sight too, kept for its end; the turtle game's first cry, over the first
   player, after it) */
static void so_hide_players(void)
{
	for (unsigned seat = 0; seat < SEATS; seat++)
		if (in_play(seat))
		{
			OBJECT(SEAT_OBJECT(seat))->screen_y = (uint16_t)-0x100;
			OBJECT(SEAT_OBJECT(seat))->y = (uint32_t)(-0x100 << 8);
			if (marker_times((seat >= 4u ? SEAT_BANK : 0u) + (seat & 3u)) != 0u)
				marker_times((seat >= 4u ? SEAT_BANK : 0u) + (seat & 3u)) = 0x80u;
		}
	time_since_balloon = 0u;
}

/* once a frame (objects/mod_pickups.c), from the stage's start: the players out of sight until it is over */
void mod_springfield_opening_before(void)
{
	static bool started;            /* (the stage's camera on last frame: a stage that starts again has it again) */

	if (mod_simpsons_stage_started() && !started)       /* (a stage starts: its own again) */
		memset(&g_so, 0, sizeof(g_so));
	started = mod_simpsons_stage_started();
	if (mod_springfield() && springfield_stage() && !g_so.done && mod_simpsons_stage_started() && game_on != 0u
		&& !getenv("TMNT_NO_OPENING"))
		so_hide_players();
}

/* its frame: before the stage's list (mod_springfield_spawns) */
static void springfield_opening(void)
{
	const int absent = family_absent();

	if (!springfield_stage() || g_so.done || getenv("TMNT_NO_OPENING"))
		return;
	if (!g_so.on)
	{
		if (!mod_simpsons_stage_started())
			return;
		so_start();
	}
	so_hide_players();
	switch (g_so.f)
	{
	case 56:        /* (Patty walks off; Selma after her) */
		pp_look(&g_so.twin[0], SO_TYPE, SO_PATTY_WALK);
		g_so.twin[0].xs = -0x160;
		break;
	case 64:
		pp_look(&g_so.twin[1], SO_TYPE, SO_SELMA_WALK);
		g_so.twin[1].xs = -0x140;
		break;
	case SO_CALL:   /* ("MAGGIE!", by one of the players, at random; with none, by Marge) */
	{
		unsigned sets[4], count = 0, set = 0;

		for (unsigned each = 0; each < 4u; each++)
			if (!(absent & (1 << each)))
				sets[count++] = each;
		if (count)
			set = sets[random_below((uint16_t)count, OBJECT_ADDRESS(0)) % count];
		pp_look(&g_so.family[0], C7_TYPE, C7_LOOKS_EACH * 0u + C7_STAND);
		pp_look(&g_so.family[1], PP_TYPE, PP_LOOKS_EACH * 1u + PP_TURN);
		so_put(&g_so.line, C7_TYPE, C7_LINE, k_so_family[set][0], k_so_family[set][1] - 2, 0x42);
		effect(0x3F08u + set, 0u);
		so_log("MAGGIE!");
		break;
	}
	case SO_LINE_GONE:
		bc_end(&g_so.line);
		break;
	case SO_STAND:
		for (unsigned set = 0; set < 4u; set++)
			pp_look(&g_so.family[set], C7_TYPE, C7_LOOKS_EACH * set + C7_STAND);
		break;
	case SO_RUN:    /* (Smithers off with Maggie, the men after him) */
		pp_look(&g_so.smithers, C7_TYPE, C7_SMITHERS);
		g_so.smithers.xs = 0x300;
		for (unsigned suit = 0; suit < 2u; suit++)
		{
			pp_look(&g_so.suit[suit], SO_TYPE, SO_SUIT_RUN);
			g_so.suit[suit].xs = 0x300;
		}
		break;
	case SO_LEAVE:  /* (those of the family nobody plays go) */
		for (unsigned set = 0; set < 4u; set++)
			if (absent & (1 << set))
			{
				pp_look(&g_so.family[set], C7_TYPE, C7_LOOKS_EACH * set + C7_WALK);
				bc_face(&g_so.family[set], -1);
				g_so.family[set].xs = -0x400;
			}
		break;
	case SO_GRAMPA:
		pp_look(&g_so.grampa, SO_TYPE, SO_GRAMPA_WALK);
		g_so.grampa.xs = -0x100;
		break;
	default:
		break;
	}
	bc_move(&g_so.smithers);
	bc_move(&g_so.suit[0]);
	bc_move(&g_so.suit[1]);
	bc_move(&g_so.grampa);
	bc_move(&g_so.twin[0]);
	bc_move(&g_so.twin[1]);
	for (unsigned set = 0; set < 4u; set++)
		bc_move(&g_so.family[set]);
	if (++g_so.f < SO_FRAMES)
		return;
	for (unsigned seat = 0; seat < SEATS; seat++)    /* (the players where the family stands) */
	{
		const uint32_t player = SEAT_OBJECT(seat);
		int x, depth;

		if (!in_play(seat))
			continue;
		so_player_place(seat, &x, &depth);
		OBJECT(player)->x = (uint32_t)(x << 8);
		OBJECT(player)->y = (uint32_t)(depth << 8);
		OBJECT(player)->screen_x = (uint16_t)x;
		OBJECT(player)->screen_y = (uint16_t)depth;
		OBJECT(player)->height = 0u;
		OBJECT(player)->flags &= (uint8_t)~0x40u;
	}
	so_end();
}

/* each frame of the stage (objects/spawns.c): its start (its tune), its floor, its list (the stage engine's), its
   boss once the screen is at its end, and its closing scene */
/* A pause of more than 60 frames in the stage's frames is its start (a new game's, the next stage's), but for a
   continue's countdown, which is longer: after one the stage goes on (once it began again, its boss's tune the stage's
   and its boss to come again). mod_music_frame notes a continue, a new game or the attract forgets it. */
static bool g_spring_continued;

void mod_springfield_continued(int continued)
{
	g_spring_continued = continued != 0;
}

void mod_springfield_spawns(void)
{
	static uint64_t last_frame;

	if (!mod_stage())
		return;
	if ((tmnt_board.frame > last_frame + 60u && !g_spring_continued) || last_frame == 0u)   /* (the stage starts: its tune) */
	{
		g_spring_closing = 0u;
		g_spring_boss = false;
		g_spring_boss_gone = 0u;
		memset(&g_gang, 0, sizeof(g_gang));
		g_kc.on = false;
		g_kf.on = false;
		g_forest_closing = 0u;
		g_cem_closing = 0u;
		g_cem_gone = 0u;
		memset(&g_moes, 0, sizeof(g_moes));
		memset(&g_fb, 0, sizeof(g_fb));
		memset(&g_mc, 0, sizeof(g_mc));
		g_mc_on = 0u;
		memset(&g_bc, 0, sizeof(g_bc));
		memset(&g_be, 0, sizeof(g_be));
		mod_simpsons_camera_drive(false, 0, 0);
		mod_stage_picture(0, 0);
		memset(&g_ride, 0, sizeof(g_ride));
		if (!getenv("TMNT_GOONS_NO_TUNE"))
			mod_music(mod_power_plant() ? 0u : mod_channel6() ? 0x9300u : mod_dreamland() ? 0xA400u : mod_butte() ? 0x8600u : mod_moes() ? 0x8500u : mod_cemetery() ? 0x9600u : mod_forest() ? 0x8400u : mod_krustyland() ? 0x8200u
				: 0x8100u);    /* (each
			                                   stage's tune: its stage_music_lists; the cemetery's first, then its ride's) */
	}
	last_frame = tmnt_board.frame;
	g_spring_continued = false;
	mod_springfield_floor();
	springfield_closing();
	forest_closing();
	cemetery_closing();
	moes_closing();
	krusty_closing();
	krusty_cliff();
	butte_closing();
	butte_end();
	dreamland_closing();
	channel6_closing();
	channel6_end();
	power_plant_frame();
	springfield_opening();
	mod_bonus_frame();
	mod_simpsons_spawns();
	hurry_up_frame();
	foot_arrivals();
	if (mod_krustyland())
		teacup_ride_frame();
	/* (its end: when its boss is gone; the forest has none; the power plant with no boss, for tests: a while after
	   its opening) */
	mod_simpsons_stage_end(mod_power_plant() && getenv("TMNT_NO_BOSS") ? !power_plant_over() : !getenv("TMNT_NO_BOSS") && !mod_forest());
	butte_music_parts();
	butte_colours();
	butte_floor();
	dreamland_scroll();
	channel6_frame();
	if (mod_krustyland())
		krusty_balloon_put();
	cemetery_boss_frame();
	cemetery_things_frame();
	moes_boss_frame();
	butte_boss_frame();
	channel6_boss_frame();
	smithers_frame();
	robot_burns_frame();
	plant_end_frame();
	/* (the boss, once the screen is at the stage's end and there is room: his tune and his entrance) */
	if (!mod_simpsons_full() && !g_spring_boss && mod_simpsons_camera_x() >= 1359 - 8 && !getenv("TMNT_NO_BOSS")
		&& mod_stage_chosen() == 1u)
	{
		g_spring_boss = true;
		springfield_put(50u, 0x100, 0x2C, 0u, 0u, 0u, 0u);
	}
}

/* The other game's music past its stages' play, on them (that game's songs, its music.txt): CONTINUE to its continue
   tune (A1, when the last player's last life is lost), GAME OVER to its game over (92), and the ranking's name entry
   to its name entry (90); the turtle game's own music quiet meanwhile, as with every tune of that game's (mod_music),
   and back at the ranking's table before a name is entered. A continue taken: the tune that played before it again
   (the stage's, or its boss's). Each frame of a game (system/frame.c, run_game); back to the attract, none
   (scenes/ranking.c, back_to_attract). TMNT_GOONS_NO_TUNE=1 leaves these out with the rest. */
static int g_end_tune;          /* 0 none; 1 the continue's; 2 GAME OVER's; 3 the name entry's */
static unsigned g_tune_before;  /* (the one before the continue) */

void mod_music_frame(void)
{
	int now = 0;

	if (!(scene == 7u && scene_step == 2u))
		mod_simpsons_game_over(0);       /* (that game's GAME OVER, once the game has left it) */
	if (scene == 7u)
		mod_springfield_continued(1);    /* (the stage, if it goes on, goes on as it was) */
	else if (scene == 0u)
	{
		mod_springfield_continued(0);    /* (a new game: its stage from its start) */
		mod_simpsons_stage_idle();
	}
	if (!mod_springfield() || getenv("TMNT_GOONS_NO_TUNE"))
		now = 0;
	else if (scene == 7u && scene_step == 1u)
		now = 1;
	else if (scene == 7u && scene_step == 2u)
		now = scene_substep >= 2u ? 2 : g_end_tune;    /* (from its box on, as the turtle game's own sound) */
	else if (scene == 8u)
		now = scene_step >= 5u ? 3 : 0;
	if (now == g_end_tune)
		return;
	if (now == 1)
	{
		g_tune_before = mod_music_now();
		mod_music(0xA100u);
	}
	else if (now == 2)
		mod_music(0x9200u);
	else if (now == 3)
		mod_music(0x9000u);
	else if (g_end_tune == 1 && scene == 4u && g_tune_before)
		mod_music(g_tune_before);       /* (a continue taken: the play goes on to its tune) */
	else
		mod_music(0u);
	g_end_tune = now;
}

/* the game over: none of these tunes on (scenes/ranking.c, back_to_attract; the console's quitting a game) */
void mod_music_game_over(void)
{
	mod_springfield_continued(0);
	if (g_end_tune)
		mod_music(0u);
	g_end_tune = 0;
}

/* The robot's tune, as there (its sound command 9B, which its setup queues): it starts when a robot comes in and
   stops once none has been about for half a second; the turtle game's own music is quiet meanwhile (mod_music). */
static uint64_t g_robot_seen;
static bool g_robot_tune;

/* ---- the Japanese set's VITAL BONUS (JAPANESE LIFE BONUS) ----

   At a stage's end that set counts each player's life left into its score (its closing scenes' marks: the ends of its
   stages but the forest's and the power plant's): a point for every 2 of a life of 40 (a bar here is 4 of it), a
   point every 4 frames for each player at once, its sound (that set's effect 3B, on the board with LIFE BONUS:
   runtime/src/mod_japanese.c) every 8; VITAL BONUS over the stage in that game's font, each player's points under it
   in its panel's colour, until a second after the count. The players keep their life. */
#define VB_ROW 8u
#define VB_COLUMN(length) (13u + (40u - (unsigned)(length)) / 2u)

static struct
{
	bool on;
	unsigned left[SEATS], counted[SEATS], frames, after;
} g_vb;

static void vital_bonus_lines(bool shown)
{
	char line[24];
	unsigned row = VB_ROW + 2u;

	mod_text_line(VB_ROW, VB_COLUMN(11), shown ? "VITAL BONUS" : "", 0u);
	for (unsigned seat = 0; seat < SEATS; seat++)
	{
		if (!in_play(seat) && g_vb.counted[seat] == 0u && g_vb.left[seat] == 0u)
			continue;
		snprintf(line, sizeof(line), "%uP %3u", seat + 1u, g_vb.counted[seat]);
		mod_text_line(row++, VB_COLUMN(strlen(line)), shown ? line : "", seat & 3u);
	}
}

void mod_japanese_vital_bonus_start(void)
{
	const unsigned chosen = mod_stage_chosen();

	if (!JAPANESE(LIFE_BONUS) || chosen == 0u || chosen == 3u || chosen >= 9u || g_vb.on)
		return;
	memset(&g_vb, 0, sizeof(g_vb));
	for (unsigned seat = 0; seat < SEATS; seat++)
		if (in_play(seat))
			g_vb.left[seat] = 4u * OBJECT(SEAT_OBJECT(seat))->health_bars;
	g_vb.on = true;
	if (getenv("TMNT_GOONS_LOG"))
		fprintf(stderr, "frame %llu: VITAL BONUS (the Japanese set's): the players' life counted into their scores\n",
			(unsigned long long)tmnt_board.frame);
}

static void vital_bonus_frame(void)
{
	bool counting = false;

	if (!g_vb.on)
		return;
	g_vb.frames++;
	for (unsigned seat = 0; seat < SEATS; seat++)
		counting = counting || g_vb.left[seat] >= 2u;
	if (mod_simpsons_stage_done() || !mod_springfield())    /* (the stage over before the count: the rest at once) */
	{
		for (unsigned seat = 0; seat < SEATS; seat++)
			if (g_vb.left[seat] >= 2u)
				mod_add_points(seat, g_vb.left[seat] / 2u);
		vital_bonus_lines(false);
		g_vb.on = false;
		return;
	}
	if (counting && (g_vb.frames & 3u) == 0u)
	{
		for (unsigned seat = 0; seat < SEATS; seat++)
			if (g_vb.left[seat] >= 2u)
			{
				g_vb.left[seat] -= 2u;
				g_vb.counted[seat]++;
				mod_add_points(seat, 1u);
			}
		if ((g_vb.frames & 7u) == 0u)
			mod_sound_command(0x3B00u);
	}
	else if (!counting && ++g_vb.after > 60u)
	{
		vital_bonus_lines(false);
		g_vb.on = false;
		if (getenv("TMNT_GOONS_LOG"))
			fprintf(stderr, "frame %llu: VITAL BONUS over: %u %u %u %u points\n", (unsigned long long)tmnt_board.frame,
				g_vb.counted[0], g_vb.counted[1], g_vb.counted[2], g_vb.counted[3]);
		return;
	}
	vital_bonus_lines(true);
}

void mod_goon_frame(void)
{
	vital_bonus_frame();
	if (g_title_until != 0u && tmnt_board.frame >= g_title_until)   /* (Springfield's title's time is up) */
	{
		springfield_line(13u, "");
		springfield_line(15u, "");
		g_title_until = 0u;
	}
	if (g_robot_tune && tmnt_board.frame > g_robot_seen + 30u)
	{
		mod_music(0u);
		g_robot_tune = false;
	}
}

/* an object of the goon's kind run for a frame; 0 when the object is none */
static uint32_t goon_run(uint32_t object)
{
	goon *g = goon_of(object);

	if (mod_pickup_run(object))     /* (the mod's other kind of object: objects/mod_pickups.c) */
		return 1u;
	if (mod_goon_block() == 0u)
		return 0u;
	if ((OBJECT(object)->kind & 0x7Fu) != GOON_KIND)
		return 0u;
	/* (on the turtle game's skateboard ride, area 6, it and what it throws are carried on with the screen, 6 a frame,
	   as that game's own enemies and their things are there: objects/states.c, air_attacks.c's carry_with_ride) */
	if (area == 6u && !mod_springfield())
		OBJECT(object)->x += 0x600u;
	g_type = g->type;
	g_block = g->block ? g->block : g->type;
	if (g->type == 36u && g->hat == 0u && OBJECT(object)->routine != ENTER)         /* (a robot is about: its tune) */
	{
		g_robot_seen = tmnt_board.frame;
		if (!g_robot_tune && !getenv("TMNT_GOONS_NO_TUNE"))
		{
			mod_music(0x9B00u);
			g_robot_tune = true;
		}
	}
	if (g->hat)
	{
		g->seen = tmnt_board.frame + 1u;
		if (g->hat == 1u)
			run_hat(object, g);
		else if (g->hat == 2u)
			run_bomb(object, g);
		else if (g->hat == 4u)
			run_bolt(object, g);
		else if (g->hat == 5u)
			run_note(object, g);
		else if (g->hat == 6u)
			run_helmet(object, g);
		else if (g->hat == 7u)
			run_balloon(object, g);
		else if (g->hat == 10u)
			run_carried(object, g);
		else if (g->hat == 11u)
			run_prop(object, g);
		else if (g->hat == 12u)
			run_teacup_man(object, g);
		else if (g->hat == 13u)
			run_kb_shot(object, g);
		else if (g->hat == 14u)
			run_krusty_thing(object, g);
		else if (g->hat == 8u)
			run_piece(object, g);
		else if (g->hat == 9u)
			run_part(object, g);
		else if (g->hat == JAPANESE_ITEM_HAT)
			run_japanese_item(object, g);
		else
			run_star(object, g);
		return 1u;
	}
	if (OBJECT(object)->routine != ENTER)
	{
		uint32_t right = 0, left = 0, up = 0, down = 0;

		g->seen = tmnt_board.frame + 1u;
		/* (as a Foot soldier each frame: what it is up against, the solid objects and the floor's walls and edges,
		   into its contacts, which its moves stop at) */
		enemy_collide_with_objects(object);
		enemy_floor_contacts(object, &right, &left, &up, &down);
		if (mod_raised_floors())        /* (its floor's walls alone: Springfield Butte's ledges, Channel 6's stages and
		                                   platform, it steps up and down) */
		{
			mod_simpsons_enemy_contacts(object);
			right = left = up = down = 0u;
		}
		/* (the floor's map has no edge at the screen's foot, which a Foot soldier's moves do not take it past: it
		   does not go down past it; nor, keeping away from its target, past the screen's sides) */
		if ((int16_t)OBJECT(object)->screen_y < 0x10)
			OBJECT(object)->contacts |= 4u;
		/* (its target on another floor of the stage's, and an edge to it beside it: it hops over, as a Foot soldier) */
		if (OBJECT(object)->routine == THINK && edge_check(object, g, right, left, up, down))
			return 1u;
		if (g->entry >= 2u && OBJECT(object)->routine == THINK)
		{
			if (OBJECT(object)->screen_x < 0x78u)
				OBJECT(object)->contacts |= 0x10u;
			if (OBJECT(object)->screen_x >= 0x188u)
				OBJECT(object)->contacts |= 8u;
		}
	}
	if (getenv("TMNT_GOONS_LOG") && (OBJECT(object)->routine == ENTER || (tmnt_board.frame % (getenv("TMNT_GOONS_LOG")[0] == '2' ? 10u : 120u)) == 0u))
		fprintf(stderr, "goon %u frame %llu routine %u x %d y %d h %u screen %d,%d flags %02x anim %02x health %u target %u move %u entry %u side %02x step %u (its routine %u state %u x %d y %d flags %02x)\n",
			(unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u), (unsigned long long)tmnt_board.frame, OBJECT(object)->routine,
			(int)(OBJECT(object)->x >> 8), (int)(OBJECT(object)->y >> 8), OBJECT(object)->height_whole,
			(int)OBJECT(object)->screen_x, (int)OBJECT(object)->screen_y, OBJECT(object)->flags, g->animation,
			OBJECT(object)->health, g->target, g->move, g->entry, g->side, g->step, OBJECT(SEAT_OBJECT(g->target & 7u))->routine,
			OBJECT(SEAT_OBJECT(g->target & 7u))->state, (int)(OBJECT(SEAT_OBJECT(g->target & 7u))->x >> 8),
			(int)(OBJECT(SEAT_OBJECT(g->target & 7u))->y >> 8), OBJECT(SEAT_OBJECT(g->target & 7u))->flags);
	if (getenv("TMNT_GOONS_LOG") && (OBJECT(object)->flags & 8u) != 0u && OBJECT(object)->routine == ATTACK)
		fprintf(stderr, "goon %u frame %llu its blow landed: player %u bars %u health %u\n", (unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u),
			(unsigned long long)tmnt_board.frame, g->target, OBJECT(SEAT_OBJECT(g->target & 7u))->health_bars,
			OBJECT(SEAT_OBJECT(g->target & 7u))->health);
	if (getenv("TMNT_GOONS_LOG") && getenv("TMNT_GOONS_LOG")[0] == '3' && OBJECT(object)->routine == ATTACK)
		fprintf(stderr, "goon %u frame %llu attacking: flags %02x frame %06x time %u box depth %d step %u timer %u; target flags %02x routine %u\n",
			(unsigned)((object - OBJECT_ADDRESS(0)) / 0x50u), (unsigned long long)tmnt_board.frame, OBJECT(object)->flags,
			(unsigned)OBJECT(object)->frame, OBJECT(object)->frame_time, (int)(int8_t)DATA8(OBJECT(object)->frame + 8u), g->step, g->timer,
			OBJECT(SEAT_OBJECT(g->target & 7u))->flags, OBJECT(SEAT_OBJECT(g->target & 7u))->routine);
	if (getenv("TMNT_GOONS_LOG") && getenv("TMNT_GOONS_LOG")[0] == '3' && OBJECT(object)->routine == ATTACK
		&& (DATA8(OBJECT(object)->frame + 8u) & 0x80u) == 0u)
	{
		const uint32_t turtle = SEAT_OBJECT(g->target & 7u), frame = OBJECT(object)->frame;
		const uint32_t box = body_boxes_ADDRESS + (int16_t)ANIMATION_FRAME(OBJECT(turtle)->frame)->body_box;

		fprintf(stderr, "   its box: depth %d x %d y %d width %d height %d; it at %d,%d height %u; target at %d,%d height %u depth %u, body half %d height %d\n",
			ATTACK_FRAME(frame)->attack_depth, ATTACK_FRAME(frame)->attack_x, ATTACK_FRAME(frame)->attack_y, ATTACK_FRAME(frame)->attack_width,
			ATTACK_FRAME(frame)->attack_height, (int16_t)OBJECT(object)->screen_x, (int16_t)OBJECT(object)->screen_y, OBJECT(object)->height_whole,
			(int16_t)OBJECT(turtle)->screen_x, (int16_t)OBJECT(turtle)->screen_y, OBJECT(turtle)->height_whole, OBJECT(turtle)->depth,
			BODY_BOX(box)->half_width, BODY_BOX(box)->height);
	}
	if (g->shown < 255u)
		g->shown++;
	switch (OBJECT(object)->routine)
	{
	case ENTER:
		enter(object, g);
		break;
	case THINK:
		if (in_air(object))     /* (what it stood on is gone from under it: down to its floor) */
		{
			stand_still(object);
			g->move = NO_MOVE;
			fall(object, 0x40);
			break;
		}
		think(object, g);
		break;
	case ATTACK:
		attack(object, g);
		break;
	case HIT:
		if (flyer(g->type))
			fly_hit(object, g);
		else if (g->type == 30u)
			ghost_hit(object, g);
		else if (g->type == 36u)
			robot_hit(object, g);
		else if (animal(g->type))
			animal_hit(object, g);
		else if (g->type == 50u)
			wrestler_hit(object, g);
		else if (g->type == 51u)
			teacup_hit(object, g);
		else if (g->type == 52u)
			kb_hit(object, g);
		else if (g->type == 59u || g->type == 60u)
			gang_hit(object, g);
		else if (g->type == 68u)
			fb_hit(object, g);
		else if (g->type == 75u)
			bear_hit(object, g);
		else if (g->type == MC_TYPE)
			mc_hit(object, g);
		else if (g->type == DB_TYPE)
			db_hit(object, g);
		else if (g->type == C6B_TYPE)
			c6b_hit(object, g);
		else if (g->type == SM_TYPE)
			sm_hit(object, g);
		else if (g->type == BR_TYPE)
			br_hit(object, g);
		else
			hit(object, g);
		break;
	case ROBOT_HURT:
		robot_hurt(object, g);
		break;
	case GHOST:
		ghost(object, g);
		break;
	case SWARM:
		swarm(object, g);
		break;
	case JUMP_IN:
		jump_in(object, g);
		break;
	case NINJA_IN:
		ninja_in(object, g);
		break;
	case GOON_IN:
		goon_in(object, g);
		break;
	case EDGE:
		edge(object, g);
		break;
	case ANIMAL:
		animal_run(object, g);
		break;
	case WRESTLER:
		wrestler(object, g);
		break;
	case TEACUP:
		teacup(object, g);
		break;
	case KRUSTY:
		kb(object, g);
		break;
	case GANGSTER:
		gang(object, g);
		break;
	case BEAR:
		bear(object, g);
		break;
	case MARGE:
		mc(object, g);
		break;
	case DREAM:
		db(object, g);
		break;
	case FOOTBALL:
		football_player(object, g);
		break;
	case KABUKI:
		c6b(object, g);
		break;
	case SMITHERS:
		smithers(object, g);
		break;
	case ROBOT_BURNS:
		robot_burns(object, g);
		break;
	case LEAVE:             /* (a ninja its boss's defeat dismisses: its smoke, then gone) */
		if (g->timer == 0u || --g->timer == 0u)
			remove_object(object);
		break;
	case FLY_IN:
	case FLY:
	case FLY_ATTACK:
	case FLY_HURT:
	case FLY_BEATEN:
		fly(object, g);
		break;
	case REACT:
		react(object, g);
		break;
	case RISING:
		if (g->step == 0u)              /* (its hand shows for its wait) */
		{
			if (--g->timer == 0u)
			{
				replay(object, g, G_CLIMB);
				effect(0x4800u, 0u);
				g->step = 1u;
			}
		}
		else if (over(object, g))
		{
			OBJECT(object)->flags |= 2u;
			OBJECT(object)->routine = THINK;
		}
		break;
	default:
		OBJECT(object)->routine = THINK;
		break;
	}
	return 1u;
}

/* On the turtle game's skateboard ride, area 6, an enemy of the other game's rides a rocket skateboard, as that game's
   own Foot soldiers there do (objects/states.c, enemy_skateboard_think): the board is its shadow, drawn under it on the
   road while its contacts' bit 7 is set (what nothing but the drawing reads of an enemy's), the board's flame
   flickering every 4 frames; set after its frame, whose moves work its contacts out afresh. Not those that fly or
   float (the devil on a cloud, the saxophone, the ghost on a rope, the swarm), the clown on its ball, nor the animals,
   the things to throw and what is thrown (all carried on with the ride all the same: goon_run). */
static bool rides_board(uint32_t object)
{
	const goon *g = goon_of(object);

	return area == 6u && !mod_springfield() && OBJECT(object)->flags != 0u && (OBJECT(object)->kind & 0x7Fu) == GOON_KIND
		&& g->hat == 0u && !animal(g->type) && !flyer(g->type) && g->type != 27u && g->type != 30u && g->type != 31u;
}

uint32_t mod_goon_run(uint32_t object)
{
	const uint32_t ran = goon_run(object);

	if (ran && rides_board(object))
	{
		OBJECT(object)->shadow = (frame_count & 4u) == 0u ? skateboard_shadow_ADDRESS : skateboard_shadow_2_ADDRESS;
		OBJECT(object)->contacts |= 0x80u;
	}
	return ran;
}

/* How many pixels lower than its place an object's own sprites are drawn (engine/sprites.c, console/wide.c; not its
   shadow): on the skateboard ride, its feet in the middle of its board's deck. A goon on its rocket skateboard 3, as
   the ride's own Foot soldiers' are on theirs (the other game's enemies' feet are at their place, the board's top 6
   above it there); a player playing one of the other game's characters 5, as the turtles' are on theirs (that game's
   pictures' feet at their place, the turtles' 5 lower), but Bart, on his own skateboard there (turtle_skateboard_shadow) */
int mod_object_lower(uint32_t object)
{
	if (object < OBJECT_ADDRESS(0))
		return 0;
	if (rides_board(object))
		return 3;
	if (stage == 6u && !mod_springfield() && is_seat_object(object))
		for (unsigned seat = 0u; seat < SEATS; seat++)
			if (SEAT_OBJECT(seat) == object)
				return mod_player_character[seat] >= 4u && mod_player_character[seat] != 5u ? 5 : 0;
	return 0;
}
