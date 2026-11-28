/**
 *    Name:        objects/mod_moves.c
 *    Description: MOD: the extra characters' own moves, as in their own game
 *
 *    The extra characters (Lisa, Bart, Marge and Homer: runtime/src/mod_characters.c) run a turtle's object and its
 *    code, but what they do is their own game's (that game's players/states.c, reactions.c, motion.c and
 *    objects/collisions.c), with their own animations as it shows them (mod/tools/build_simpsons.py,
 *    own_moves_block: every frame for its own time, one tick more than its number there):
 *
 *    - Their box. One box there is both what their blows strike with and what the blows on them strike: 14 to each side,
 *      6 deep, 48 high from their feet (player_reset_box); standing still for 32 frames 16 by 8 (its team-up's); on a
 *      frame its blow strikes on, the blow's box (its width and place, the depth its own). (mod_body_box, for the
 *      enemies' blows: engine/sprites.c, check_attacks.)
 *    - Their attack. A press looks round them, 32 to each side and 16 deep (player_start_attack): with an enemy there
 *      they turn to it and make their combo's next move (object_1c_move_steps: 0 1 2 0 1 2 0 1 2 3 0, on from one press
 *      to the next), else the plain swing, twice, and the second swing the third time or with left or right held
 *      (player_plain_attack); after the move they face as they did. No attack behind, no enemy thrown: each press is
 *      a move of its own. The swing and the second swing creep along by the stick at an eighth of the walk. Four quick
 *      presses of the stick still make the third move at once (mod_flurry_move).
 *    - Their attack in a jump: the plain swing's in the air (C5, or C6 every third or with left or right held: the
 *      same count as on the floor), from 64 up a dive, falling, 4 a frame forward, lower a hop 2 forward
 *      (player_jump_attack_settings); its blow strikes every eighth frame while 30 above its floor, until one lands
 *      (player_jump_attack). The jump kick strikes in the one frame its rise passes 0x240 (player_jump_kick).
 *    - Their jump: up at 7.5 a frame less 0.25 a frame, 0.75 once jump is let go after its fourth frame; steered by
 *      the stick at 2 a frame, going on across as it was with no left or right held; no somersault, no kick off a
 *      wall; it lands standing (player_jump, player_fall, player_steer, player_land).
 *    - Their reactions to a blow (reactions.c, player_take_touches): by the blow's kind there, the turtle game's
 *      enemies' by the nearest of them (own_kind): reeling, knocked down and getting up, knocked flying and sliding,
 *      knocked up, bounced away, squashed, flung against the back, stunned; the third ordinary blow knocks them down;
 *      no blow reaches them while they react, nor blinking after. With no life left, the blow knocks them away and
 *      they are beaten as there: lying, then their defeat for 120 frames (blinking from 80 to 30, then gone), and the
 *      game takes the player out as it does a turtle. How much life a blow takes is the stage's (engine/sprites.c).
 *      The turtle game's holds, its manhole, Shredder's ray and the pizza stay the turtle's reactions.
 *    - Standing about for 159 frames they show their animation of it, with their line (player_stand).
 *
 *    TMNT_MOVES_LOG=1 writes to the terminal each reaction, jump and attack's choice.
 */
#include "game.h"

#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the other game's animation numbers (a character's own: mod/tools/mapping.py, OWN_MOVES) */
enum
{
	A_STAND = 0, A_JUMP_UP = 3, A_JUMP_TOP = 4, A_JUMP_DOWN = 5, A_IDLE = 47, A_GAME_OVER = 78,
	A_SQUASH = 80, A_REEL = 81, A_REEL_BEHIND = 82, A_FLYING = 83, A_DOWN = 84, A_LYING = 85, A_CRASH = 86,
	A_KNOCKED_UP = 87, A_DAZED = 88, A_SHOCKED = 89, A_FLUNG = 91, A_UP_FROM_DOWN = 92, A_UP_FROM_LYING = 93,
	A_DROP = 94, A_DEFEATED = 95
};

/* the kinds of blow there (player_take_touches) */
enum { K_BLOW = 1, K_HEAVY = 2, K_SHOCK = 4, K_DAZE = 5, K_AWAY = 6, K_SQUASH = 7, K_FLING = 8, K_DOWN = 9, K_UP = 0x0A,
	K_POSE = 0x0D };

/* a reaction's steps, each a state there (its number in the log) */
enum
{
	S_NONE = 0,
	S_REEL = 0x1E,          /* reeling, then standing */
	S_DOWN = 0x15,          /* knocked down (D4), then up (DC) */
	S_UP_FROM_DOWN = 0x23,
	S_LYING = 0x16,         /* down on its back (D5), then up (DD) */
	S_UP_FROM_LYING = 0x24,
	S_FLYING = 0x14,        /* knocked away: through the air and along the floor, then lying */
	S_KNOCKED_UP = 0x18,    /* knocked up, landing on its feet or not */
	S_BOUNCE = 0x19,        /* bounced away, then down */
	S_SQUASH = 0x11,        /* squashed, then lying */
	S_FLUNG = 0x0F,         /* flung against the back, stuck there, sliding down, off, dropping */
	S_STUCK = 0x3C, S_SLIDE_DOWN = 0x3D, S_PEEL = 0x3E, S_DROP = 0x0E,
	S_CRASH = 0x17,         /* with no life, against the screen's edge in the air */
	S_STUN = 0x1A,          /* dazed or shocked */
	S_DEFEAT = 0x1F         /* beaten */
};

#define HURT_STATE 1u           /* (the object's state through a reaction here: a turtle's flinch, harmless to look at) */
#define DEFEAT_FRAMES 120u
#define IDLE_FRAMES 159u
#define STILL_BOX_FRAMES (mod_japanese(MOD_SIMPSONS_JAPANESE_PLAYER_MOVES) ? 0x18u : 0x20u)    /* (JAPANESE PLAYER MOVES') */

typedef struct
{
	uint8_t step;           /* S_*: the reaction it is in (0 none: no reaction, or the turtle's) */
	uint8_t blows;          /* the ordinary blows it has taken since it was last down */
	uint16_t timer;
	int16_t vx, vy, vz;     /* its speeds there, 256ths of a pixel a frame: across (right), in depth (to the front), up */
	int16_t gravity;
	bool turn_round;        /* it turns round as it stands */
	uint32_t shown;         /* the own animation it shows */
	uint16_t shown_at, shown_length;        /* (the frame it began, and its frames once through) */
	/* the jump */
	int16_t z_speed, jump_vx;
	uint8_t rising;         /* frames since the jump started */
	uint16_t air, peak, from;       /* (for the log: frames in the air, its highest, the floor it left) */
	/* the attack */
	uint8_t combo_step, swings;
	uint8_t facing;         /* how it faced as it pressed attack (the flags' 0x40) */
	bool facing_kept;
	bool looking;           /* it pressed attack: it looks round this frame, and its move starts the next */
	uint8_t looking_stick;  /* (the stick's left or right as it pressed) */
	/* standing still */
	uint16_t still, still_frame;
	/* held by one of the other game's enemies: frames of its hold */
	uint16_t held, hold_frame;
} own_t;

static own_t g_own[SEATS];

/* TMNT_MOVES_LOG: one line a thing a player's character does, with its seat and the frame */
void mod_moves_log(uint32_t object, const char *format, ...)
{
	static int wanted = -1;
	va_list list;

	if (wanted < 0)
		wanted = getenv("TMNT_MOVES_LOG") != NULL;
	if (!wanted)
		return;
	fprintf(stderr, "moves %u frame %u: ", seat_of(object) + 1u, (unsigned)frame_count);
	va_start(list, format);
	vfprintf(stderr, format, list);
	va_end(list);
	fputc('\n', stderr);
}

static bool own(uint32_t object)
{
	return is_seat_object(object) && mod_own_moves(OBJECT(object)->kind & 7u);
}

static own_t *own_of(uint32_t object)
{
	return &g_own[seat_of(object) & 7u];
}

/* how many frames an animation lasts once through, to its end or to where it goes round */
static uint16_t length_of(uint32_t at)
{
	uint16_t total = 0u;

	for (unsigned frame = 0; frame < 64u && ANIMATION_FRAME(at)->time != 0u; frame++)
	{
		total = (uint16_t)(total + ANIMATION_FRAME(at)->time);
		at += ATTACK_FRAME(at)->attack_depth >= 0 ? 18u : 10u;
	}
	return total;
}

/* shows the character's own animation 'number' (once: not again while it shows) */
static void show(uint32_t object, own_t *o, unsigned number)
{
	const uint32_t at = mod_own_animation(OBJECT(object)->kind & 7u, number);

	if (at != 0u && at != o->shown)
	{
		set_animation(0u, object, at);
		o->shown = at;
		o->shown_at = (uint16_t)frame_count;
		o->shown_length = length_of(at);
	}
}

/* its animation has come to its end once, as there (that game's animation_flags, set as its end record is reached,
   whether it goes round from there or not) */
static bool shown_out(uint32_t object, const own_t *o)
{
	return OBJECT(object)->frame_time == 0u || (uint16_t)((uint16_t)frame_count - o->shown_at) >= o->shown_length;
}

/* ---- the box ---- */

void mod_body_box(uint32_t player, body_box_t *body)
{
	const uint32_t frame = OBJECT(player)->frame;

	if (!own(player))
		return;
	body->depth = 6;
	body->x = 0;
	body->half_width = 14;
	body->height = 48;
	if (OBJECT(player)->routine == 3u && ATTACK_FRAME(frame)->attack_depth >= 0
		&& (OBJECT(player)->state != 8u || (OBJECT(player)->flags & 4u) != 0u))
	{
		body->depth = ATTACK_FRAME(frame)->attack_depth;
		body->half_width = ATTACK_FRAME(frame)->attack_width;
		body->x = (OBJECT(player)->flags & 0x40u) ? -ATTACK_FRAME(frame)->attack_x : ATTACK_FRAME(frame)->attack_x;
	}
	else if (OBJECT(player)->routine == 0u && own_of(player)->still >= STILL_BOX_FRAMES
		&& (uint16_t)(own_of(player)->still_frame + 1u) >= (uint16_t)frame_count)
	{
		body->half_width = 16;
		body->depth = 8;
	}
}

/* ---- the attack ---- */

/* the enemy its look round touches as it presses attack (32 to each side, 16 deep, its height and 48 up), 0 none */
static uint32_t enemy_round(uint32_t object)
{
	for (uint32_t other = OBJECT_ADDRESS(4); other < OBJECT_ADDRESS(40); other += 0x50u)    /* (check_attacks' enemies) */
	{
		uint32_t box;
		int dx, dy, dz;

		if ((OBJECT(other)->flags & 2u) == 0u)
			continue;
		box = body_boxes_ADDRESS + (int16_t)ANIMATION_FRAME(OBJECT(other)->frame)->body_box;
		dx = abs((int16_t)(OBJECT(other)->screen_x - OBJECT(object)->screen_x));
		dy = abs((int16_t)(OBJECT(other)->screen_y - OBJECT(object)->screen_y));
		dz = (int)OBJECT(other)->height_whole - (int)OBJECT(object)->height_whole;
		if (dx <= 32 + (int)BODY_BOX(box)->half_width && dy <= 16 + (int)mod_blow_depth(other)
			&& dz <= 48 && dz >= -(int)BODY_BOX(box)->height)
			return other;
	}
	return 0u;
}

/* starts the move (a turtle's move number: 0 the swing, 1 the combo's second swing, 2 its third move, 3 the plain
   second swing, 4 the combo's last move), its blow pushing the way it faces */
static void start_move(uint32_t object, uint8_t move)
{
	turtle_start_attack(move, object);
	if (move == 3u)
		OBJECT(object)->attack ^= 0x80u;        /* (the turtle's move 3 is its attack behind: here the second swing) */
}

/* an extra character presses attack on the floor (objects/turtles.c, turtle_start_combo, the stick's left or right
   already turning it): after four quick presses of the stick its third move at once; else, as there, it stands a
   frame looking round (player_start_attack's state 29) and its move starts the next (choose). False for a turtle */
bool mod_own_attack(uint32_t object, uint8_t stick)
{
	own_t *o;
	uint32_t flurry, ignored = 0, ignored_2 = 0, ignored_3 = 0;

	if (!own(object))
		return false;
	o = own_of(object);
	o->facing = OBJECT(object)->flags & 0x40u;
	o->facing_kept = true;
	o->still = 0u;
	if (mod_weapon(OBJECT(object)->kind & 7u) != 0u)       /* (a thing in hand: its use at once, player_use_held) */
	{
		mod_moves_log(object, "attack: the thing in its hand");
		start_move(object, 0u);
		return true;
	}
	if ((flurry = mod_flurry_move(OBJECT(object)->kind)) != 0u)
	{
		mod_moves_log(object, "attack: after four quick presses, move %u", (unsigned)flurry);
		OBJECT(object)->turtle.combo = 0u;
		start_move(object, (uint8_t)flurry);
		return true;
	}
	o->looking = true;
	o->looking_stick = stick;
	if (OBJECT(object)->routine != 0u || OBJECT(object)->state != 0u)
		turtle_set_state(OBJECT(object)->turtle.has_gun != 0u ? 4u : 0u, object, &ignored, &ignored_2, &ignored_3);
	return true;
}

/* the frame after the press: the move by what it found round it (player_choose_attack) */
static void choose(uint32_t object, own_t *o)
{
	static const uint8_t k_steps[12] = { 0, 1, 2, 0, 1, 2, 0, 1, 2, 3, 0, 0xFF };
	static const uint8_t k_moves[4] = { 0, 1, 2, 4 };
	const uint8_t stick = o->looking_stick;
	uint32_t enemy;
	uint8_t move;

	o->looking = false;
	if ((enemy = enemy_round(object)) != 0u)
	{
		uint8_t step = k_steps[o->combo_step % 12u];

		if (step == 0xFFu)
		{
			step = 0u;
			o->combo_step = 0u;
		}
		o->combo_step++;
		move = k_moves[step];
		if ((int16_t)(OBJECT(enemy)->screen_x - OBJECT(object)->screen_x) < 0)
			OBJECT(object)->flags |= 0x40u;
		else
			OBJECT(object)->flags &= ~0x40u;
		mod_moves_log(object, "attack: an enemy beside it, turned %s, its combo's move %u", (OBJECT(object)->flags & 0x40u) ? "left" : "right", (unsigned)move);
	}
	else if ((stick & 3u) == 0u && ++o->swings < 3u)
	{
		move = 0u;
		mod_moves_log(object, "attack: the swing");
	}
	else
	{
		o->swings = 0u;
		move = 3u;
		mod_moves_log(object, "attack: the second swing");
	}
	start_move(object, move);
}

/* the end of an extra character's move on the floor (objects/turtles.c, turtle_attack_over): facing as it did, back
   to standing, its buttons and stick taken from the next frame on (player_end_on_animation, player_back_to_stand),
   with no next move of a combo. False for a turtle */
bool mod_own_attack_over(uint32_t object, uint8_t held, uint8_t pressed, uint32_t inputs, uint32_t presses)
{
	own_t *o;
	uint32_t ignored = 0, ignored_2 = 0, ignored_3 = 0;

	if (!own(object))
		return false;
	o = own_of(object);
	if (o->facing_kept)
	{
		OBJECT(object)->flags = (uint8_t)((OBJECT(object)->flags & ~0x40u) | o->facing);
		o->facing_kept = false;
	}
	OBJECT(object)->flags &= ~0xCu;
	(void)held;
	(void)pressed;
	(void)inputs;
	(void)presses;
	turtle_set_state(OBJECT(object)->turtle.has_gun != 0u ? 4u : 0u, object, &ignored, &ignored_2, &ignored_3);
	return true;
}

/* an extra character's move on the floor, each frame (objects/turtles.c, turtle_attack): the swing and the second
   swing creep along by the stick's left or right at an eighth of the walk (player_attack_walking), the others and a
   thing's use not; the stick does nothing more. False for a turtle */
bool mod_own_attack_frame(uint32_t object, uint32_t inputs)
{
	const uint8_t state = OBJECT(object)->state;
	const uint8_t stick = PLAYER_INPUT(inputs)->bits;

	if (!own(object))
		return false;
	if ((state == 0u || state == 1u || state == 3u) && mod_weapon(OBJECT(object)->kind & 7u) == 0u)
	{
		if ((stick & 1u) != 0u && (OBJECT(object)->contacts & 0x10u) == 0u)
			OBJECT(object)->x -= 0x40u;
		else if ((stick & 2u) != 0u && (OBJECT(object)->contacts & 8u) == 0u)
			OBJECT(object)->x += 0x40u;
	}
	PLAYER_INPUT(inputs)->bits = 0u;
	return true;
}

/* whether an extra character's press of attack in a jump makes an attack: rising, only from 24 over its floor
   (player_jump) */
bool mod_own_air_attack_allowed(uint32_t object)
{
	if (!own(object))
		return true;
	return OBJECT(object)->state == 3u
		|| (int)OBJECT(object)->height_whole - (int)OBJECT(object)->floor_height > 0x18;
}

/* an extra character's attack in a jump has started (objects/turtles.c, turtle_jump: move 9 from high, 11 from low):
   the plain swing's in the air or the second swing's, by the swings' count */
void mod_own_air_attack(uint32_t object, uint8_t stick)
{
	own_t *o;

	if (!own(object))
		return;
	o = own_of(object);
	o->facing_kept = false;
	if ((stick & 3u) == 0u && ++o->swings < 3u)
	{
		mod_moves_log(object, "attack in the air from %s: the swing's", OBJECT(object)->state == 9u ? "high" : "low");
		return;
	}
	o->swings = 0u;
	{
		const uint32_t second = mod_own_slot_animation(OBJECT(object)->kind & 7u, 0x30Au);

		if (second != 0u)
			set_animation(0u, object, second);
	}
	mod_moves_log(object, "attack in the air from %s: the second swing's", OBJECT(object)->state == 9u ? "high" : "low");
}

/* an extra character's attack in the air, each frame before it moves (objects/turtles.c, turtle_attack): whether its
   blow strikes this frame (the flags' 4) as there. False for a turtle */
bool mod_own_air_frame(uint32_t object, uint32_t inputs)
{
	own_t *o;
	bool live;

	if (!own(object))
		return false;
	o = own_of(object);
	o->air++;
	if ((unsigned)OBJECT(object)->height_whole > o->from && OBJECT(object)->height_whole - o->from > o->peak)
		o->peak = (uint16_t)(OBJECT(object)->height_whole - o->from);
	if (OBJECT(object)->state == 8u)        /* (the jump kick: the frame its rise passes 0x240) */
	{
		const uint8_t stick = PLAYER_INPUT(inputs)->bits;

		live = OBJECT(object)->turtle.falling == 0u
			&& OBJECT(object)->turtle.jump_speed == 0x240u + mod_air_gravity(OBJECT(object)->kind, 8u);
		if ((stick & 1u) != 0u)         /* (the stick turns it, its way across kept: player_jump_kick) */
			OBJECT(object)->flags |= 0x40u;
		else if ((stick & 2u) != 0u)
			OBJECT(object)->flags &= ~0x40u;
		if (o->jump_vx > 0 && (OBJECT(object)->contacts & 8u) == 0u)
			OBJECT(object)->x += (uint32_t)o->jump_vx;
		else if (o->jump_vx < 0 && (OBJECT(object)->contacts & 0x10u) == 0u)
			OBJECT(object)->x -= (uint32_t)-o->jump_vx;
	}
	else
		live = (OBJECT(object)->flags & 8u) == 0u && (frame_count & 7u) == 0u
			&& (int)OBJECT(object)->height_whole - (int)OBJECT(object)->floor_height > 0x1E;
	if (live)
		OBJECT(object)->flags |= 4u;
	else
		OBJECT(object)->flags &= ~4u;
	return true;
}

/* an extra character's blow in the air lands (objects/turtles.c, turtle_land): for the log, as its jump's landing */
void mod_own_landed(uint32_t object)
{
	const own_t *o;

	if (!own(object) || OBJECT(object)->routine != 3u || OBJECT(object)->state < 8u)
		return;
	o = own_of(object);
	mod_moves_log(object, "lands from its %s: %u frames in the air, %u high",
		OBJECT(object)->state == 8u ? "jump kick" : "attack in the air", (unsigned)o->air, (unsigned)o->peak);
}

/* ---- the jump ---- */

/* a jump starts (objects/turtles.c, turtle_start_jump): its count of frames, and an extra character's speed up and
   across (the stick's left or right as it jumps: 2 a frame, its jump kick's 0.75: player_stand) */
void mod_own_jump_start(uint32_t object, uint32_t inputs, uint32_t presses)
{
	own_t *o = own_of(object);
	const uint8_t stick = PLAYER_INPUT(inputs)->bits;
	const bool kick = (PLAYER_INPUT(presses)->bits & 0x20u) != 0u;

	o->rising = 0u;
	o->still = 0u;
	o->looking = false;
	if (!own(object))
		return;
	o->z_speed = 0x780;
	o->jump_vx = (int16_t)(((stick & 1u) ? -1 : (stick & 2u) ? 1 : 0) * (kick ? 0xC0 : 0x200));
	o->shown = 0u;
	o->air = 0u;
	o->peak = 0u;
	o->from = OBJECT(object)->floor_height;
	mod_moves_log(object, kick ? "jump kick" : "jumps");
}

/* how much a turtle's rise slows this frame (objects/turtles.c, turtle_jump_rise): on the other game's stages its
   jump's, the more once jump is let go after its fourth frame */
uint32_t mod_jump_gravity(uint32_t object, uint32_t inputs, uint32_t gravity)
{
	own_t *o = own_of(object);

	if (o->rising < 0xFFu)
		o->rising++;
	if (mod_springfield() && (PLAYER_INPUT(inputs)->bits & 0x10u) == 0u && o->rising > 3u)
		return gravity + 0x80u;
	return gravity;
}

static void land(uint32_t object, own_t *o)
{
	uint32_t ignored = 0, ignored_2 = 0, ignored_3 = 0;

	OBJECT(object)->height_whole = OBJECT(object)->floor_height;
	OBJECT(object)->height &= 0xFF00u;
	OBJECT(object)->contacts &= 0x7Fu;
	o->z_speed = 0;
	o->jump_vx = 0;
	mod_moves_log(object, "lands: %u frames in the air, %u high", (unsigned)o->air, (unsigned)o->peak);
	turtle_set_state(OBJECT(object)->turtle.has_gun != 0u ? 4u : 0u, object, &ignored, &ignored_2, &ignored_3);
}

/* an extra character in its jump, each frame (objects/turtles.c, turtle_jump, its attack's press aside). False for
   a turtle */
bool mod_own_jump(uint32_t object, uint32_t inputs)
{
	const uint8_t stick = PLAYER_INPUT(inputs)->bits;
	own_t *o;
	int32_t height, floor;

	if (!own(object))
		return false;
	o = own_of(object);
	o->air++;
	if ((unsigned)OBJECT(object)->height_whole > o->from && OBJECT(object)->height_whole - o->from > o->peak)
		o->peak = (uint16_t)(OBJECT(object)->height_whole - o->from);
	/* (across: steered by the stick, which turtle_move does; with no left or right held it goes on as it went) */
	if ((stick & 1u) != 0u)
		o->jump_vx = -0x200;
	else if ((stick & 2u) != 0u)
		o->jump_vx = 0x200;
	else if (o->jump_vx > 0 && (OBJECT(object)->contacts & 8u) == 0u)
		OBJECT(object)->x += (uint32_t)o->jump_vx;
	else if (o->jump_vx < 0 && (OBJECT(object)->contacts & 0x10u) == 0u)
		OBJECT(object)->x -= (uint32_t)-o->jump_vx;
	height = OBJECT(object)->height;
	floor = (int32_t)OBJECT(object)->floor_height << 8;
	if (OBJECT(object)->state != 3u)
	{
		if (o->rising < 0xFFu)
			o->rising++;
		o->z_speed -= 0x40;
		if (o->z_speed < 0 || ((stick & 0x10u) == 0u && o->rising > 3u))
			OBJECT(object)->state = 3u;
		height += o->z_speed;
		show(object, o, OBJECT(object)->state == 3u ? A_JUMP_DOWN : o->z_speed > 0x480 ? A_JUMP_UP : A_JUMP_TOP);
	}
	else
	{
		if (height <= floor)
		{
			land(object, o);
			return true;
		}
		o->z_speed -= 0x40;
		if (o->z_speed >= 0)
			o->z_speed -= 0x80;
		height += o->z_speed;
		show(object, o, A_JUMP_DOWN);
	}
	if (OBJECT(object)->state == 3u && height <= floor)
	{
		land(object, o);
		return true;
	}
	OBJECT(object)->height = (uint16_t)(height < 0 ? 0 : height > 0xFFFF ? 0xFFFF : height);
	return true;
}

/* ---- standing about ---- */

/* an extra character standing, each frame (objects/turtles.c, turtle_stand): the move after its frame of looking
   round (true: that is this frame's), the frames it has stood still, and its animation of standing about every 159 */
bool mod_own_stand(uint32_t object, uint8_t held, uint8_t pressed)
{
	own_t *o;

	if (!is_seat_object(object))
		return false;
	o = own_of(object);
	if (o->looking)
	{
		if (own(object))
		{
			choose(object, o);
			return true;
		}
		o->looking = false;
	}
	if (held != 0u || pressed != 0u || (uint16_t)(o->still_frame + 1u) != (uint16_t)frame_count)
		o->still = 0u;
	o->still_frame = (uint16_t)frame_count;
	if (held != 0u || pressed != 0u)
		return false;
	if (o->still < 0xFFFFu)
		o->still++;
	if (!own(object) || mod_weapon(OBJECT(object)->kind & 7u) != 0u)     /* (with a thing in hand, not) */
		return false;
	if (o->still % IDLE_FRAMES == 0u && mod_own_animation(OBJECT(object)->kind & 7u, A_IDLE) != 0u)
	{
		o->shown = 0u;
		show(object, o, A_IDLE);
		mod_voice_word(OBJECT(object)->kind & 7u, 0x10u);
		mod_moves_log(object, "stands about");
	}
	else if (o->still > IDLE_FRAMES && o->shown == mod_own_animation(OBJECT(object)->kind & 7u, A_IDLE)
		&& shown_out(object, o))
		show(object, o, A_STAND);       /* (its animation of standing about over: standing) */
	return false;
}

/* frames a player has stood still (src/system/mod_cpu.c and the team-ups can ask) */
unsigned mod_still_frames(unsigned seat)
{
	return g_own[seat & 7u].still;
}

/* ---- held ---- */

/* how many presses free a player held (objects/turtles.c, turtle_held_struggle): by one of the other game's enemies
   twelve, as there (that game's grabbers set its hold_presses to 12), else the turtle game's eight */
unsigned mod_hold_presses(uint32_t object)
{
	return is_seat_object(object) && mod_held_by_goon(OBJECT(object)->kind & 7u) ? 12u : 8u;
}

/* whether a hold takes a bar this frame: one of the other game's enemies' on its stages every 60 frames, the first at
   once unless a bar is all that is left (player_grabbed); else the turtle game's every 128 */
bool mod_hold_drains(uint32_t object)
{
	own_t *o;

	if (!is_seat_object(object) || !mod_springfield() || !mod_held_by_goon(OBJECT(object)->kind & 7u))
		return (frame_count & 0x7Fu) == 0u;
	o = own_of(object);
	if ((uint16_t)((uint16_t)frame_count - o->hold_frame) > 60u)
		o->held = OBJECT(object)->health_bars == 1u ? 1u : 0u;      /* (a new hold) */
	o->hold_frame = (uint16_t)frame_count;
	return o->held++ % 60u == 0u;
}

/* ---- the reactions ---- */

/* the reaction there to the blow that hit it, by its kind there: an enemy's of the other game its own
   (objects/mod_goon.c, mod_enemy_kind); the turtle game's enemies' by the nearest there to their reaction; 0 for one
   that stays the turtle's (holds, the manhole, Shredder's ray, the pizza's) */
static unsigned own_kind(uint32_t object)
{
	const uint32_t hit_by = OBJECT(object)->turtle.hit_by;
	const unsigned reaction = OBJECT(object)->hit & 0x7Fu;
	unsigned kind;

	if ((uint8_t)(OBJECT(object)->hit_routine >> 8u) == 4u)
		return 0u;              /* (hit while held: the turtle's) */
	if (hit_by != 0u && (kind = mod_enemy_kind(hit_by)) != 0u && reaction != 0x0Eu)
		return kind;
	switch (reaction)
	{
	case 0u: case 1u: case 2u: case 3u: case 6u: case 13u: case 22u: case 23u:
		return K_BLOW;
	case 4u:
		return K_DOWN;
	case 5u:
		return K_AWAY;
	case 7u: case 8u:
		return K_HEAVY;
	case 9u: case 11u:
		return K_DAZE;          /* (frozen, blasted: dazed there, as by the bomb's burst) */
	case 10u:
		return K_SHOCK;
	default:
		return 0u;
	}
}

static void begin(uint32_t object, own_t *o, uint8_t step, unsigned animation)
{
	o->step = step;
	o->timer = 0u;
	o->shown = 0u;
	/* (the turtle's reaction the turtle game's enemies take it for, hit_reaction_down: reeling a flinch, which they stay
	   near without striking; down, flying or stunned knocked down, which they back off from; beaten knocked flying,
	   as a beaten turtle is) */
	OBJECT(object)->turtle.hit_reaction = step == S_REEL ? 0u : step == S_DEFEAT ? 7u : 4u;
	show(object, o, animation);
	mod_moves_log(object, "reaction %02X", (unsigned)step);
}

/* knocked away along the way the blow pushes (6: for 32 frames on the floor; 9: 8, its count of blows gone) */
static void knock_flying(uint32_t object, own_t *o, bool pushed_left, uint16_t frames)
{
	o->vx = pushed_left ? -0x400 : 0x400;
	o->vz = 0;
	o->gravity = 0x60;
	o->turn_round = true;
	if (pushed_left)
		OBJECT(object)->flags |= 0x40u;         /* (facing away from the hitter) */
	else
		OBJECT(object)->flags &= ~0x40u;
	begin(object, o, S_FLYING, A_FLYING);
	o->timer = frames;
	mod_voice(OBJECT(object)->kind & 7u, MOD_VOICE_SCREAM);
}

static void knock_up(uint32_t object, own_t *o, bool pushed_left)
{
	o->vz = 0x680;
	o->vx = pushed_left ? -0x1C0 : 0x1C0;
	o->gravity = 0x60;
	if (pushed_left)
		OBJECT(object)->flags &= ~0x40u;        /* (facing the hitter) */
	else
		OBJECT(object)->flags |= 0x40u;
	begin(object, o, S_KNOCKED_UP, A_KNOCKED_UP);
}

static void bounce_away(uint32_t object, own_t *o, bool pushed_left)
{
	o->vz = 0x400;
	o->vx = pushed_left ? -0x400 : 0x400;
	o->gravity = 0x60;
	o->turn_round = true;
	if (pushed_left)
		OBJECT(object)->flags |= 0x40u;         /* (facing as the hitter does) */
	else
		OBJECT(object)->flags &= ~0x40u;
	begin(object, o, S_BOUNCE, A_REEL_BEHIND);
}

static void lie(uint32_t object, own_t *o)
{
	o->blows = 0u;
	o->vx = 0;
	begin(object, o, S_LYING, A_LYING);
}

static void squash(uint32_t object, own_t *o)
{
	o->blows = 0u;
	o->vx = o->vy = 0;
	o->vz = -0x600;
	o->gravity = 0;
	begin(object, o, S_SQUASH, A_SQUASH);
}

static void stun(uint32_t object, own_t *o, bool shocked)
{
	o->vx = o->vy = 0;
	o->vz = 0;
	o->gravity = 0x60;
	begin(object, o, S_STUN, shocked ? A_SHOCKED : A_DAZED);
	o->timer = 60u;
	if (shocked)
		mod_voice_word(OBJECT(object)->kind & 7u, 0x28u);
	else
		mod_voice(OBJECT(object)->kind & 7u, MOD_VOICE_STUNNED);
}

static void defeat(uint32_t object, own_t *o)
{
	const unsigned seat = OBJECT(object)->kind & 7u;
	const bool last = PLAYER(SEAT_RECORD(seat))->lives == 0u;

	o->vx = o->vy = o->vz = 0;
	begin(object, o, S_DEFEAT, last ? A_GAME_OVER : A_DEFEATED);
	o->timer = DEFEAT_FRAMES;
	mod_voice(seat, MOD_VOICE_DEFEATED);
}

/* a reaction is over: it stands, turned round where it was to be */
static void stand(uint32_t object, own_t *o)
{
	uint32_t ignored = 0, ignored_2 = 0, ignored_3 = 0;

	if (OBJECT(object)->health == 0u)
		OBJECT(object)->health = 3u;
	if (o->turn_round)
		OBJECT(object)->flags ^= 0x40u;
	o->step = S_NONE;
	o->turn_round = false;
	o->vx = o->vy = o->vz = 0;
	o->shown = 0u;
	mod_moves_log(object, "stands");
	turtle_set_state(OBJECT(object)->turtle.has_gun != 0u ? 4u : 0u, object, &ignored, &ignored_2, &ignored_3);
}

/* a fall or a stun is over: up, or beaten with no life left (player_end_state) */
static void over(uint32_t object, own_t *o, uint8_t up, unsigned up_animation)
{
	if (OBJECT(object)->health_bars == 0u)
		defeat(object, o);
	else if (up != S_NONE)
		begin(object, o, up, up_animation);
	else
		stand(object, o);
}

/* the speeds this frame: across (stopped at a wall), in depth, up with its fall; true when it is on its floor */
static bool move(uint32_t object, own_t *o)
{
	const int32_t floor = (int32_t)OBJECT(object)->floor_height << 8;
	int32_t height = OBJECT(object)->height;

	if (o->vx > 0 && (OBJECT(object)->contacts & 8u) == 0u)
		OBJECT(object)->x += (uint32_t)o->vx;
	else if (o->vx < 0 && (OBJECT(object)->contacts & 0x10u) == 0u)
		OBJECT(object)->x -= (uint32_t)-o->vx;
	if (o->vy > 0)
		OBJECT(object)->y += (uint32_t)o->vy;
	else if (o->vy < 0)
		OBJECT(object)->y -= (uint32_t)-o->vy;
	if (height <= floor && o->vz <= 0)
	{
		OBJECT(object)->height_whole = OBJECT(object)->floor_height;
		OBJECT(object)->height &= 0xFF00u;
		o->vz = 0;
		return true;
	}
	height += o->vz;
	o->vz -= o->gravity;
	if (height <= floor)
	{
		OBJECT(object)->height_whole = OBJECT(object)->floor_height;
		OBJECT(object)->height &= 0xFF00u;
		o->vz = 0;
		return true;
	}
	OBJECT(object)->height = (uint16_t)(height > 0xFFFF ? 0xFFFF : height);
	return false;
}

/* against a wall or the screen's side the way it goes across */
static bool blocked(uint32_t object, const own_t *o)
{
	const uint32_t left = (uint32_t)(SCREEN_LEFT + 0x30 - SCREEN_MORE_LEFT) << 8;
	const uint32_t right = (uint32_t)(SCREEN_RIGHT - 0x40 + SCREEN_MORE_RIGHT) << 8;

	if (o->vx > 0)
		return (OBJECT(object)->contacts & 8u) != 0u || OBJECT(object)->x >= right;
	if (o->vx < 0)
		return (OBJECT(object)->contacts & 0x10u) != 0u || OBJECT(object)->x <= left;
	return false;
}

/* the blow that hit it: its reaction (false: the turtle's) */
static bool hit(uint32_t object, own_t *o)
{
	const uint32_t hit_by = OBJECT(object)->turtle.hit_by;
	const bool facing_left = (OBJECT(object)->flags & 0x40u) != 0u;
	const bool pushed_left = (int8_t)OBJECT(object)->hit >= 0;
	const bool behind = pushed_left == facing_left;
	const bool in_air = OBJECT(object)->height_whole > OBJECT(object)->floor_height;
	const bool no_life = OBJECT(object)->health_bars == 0u;
	const unsigned x = (OBJECT(object)->x >> 8) & 0xFFu;
	unsigned kind = own_kind(object);
	uint32_t sound;

	if (kind == 0u)
		return false;
	if (kind == K_POSE)
		kind = K_BLOW;
	OBJECT(object)->state = HURT_STATE;
	o->turn_round = false;
	o->vx = o->vy = o->vz = 0;
	o->gravity = 0x60;
	sound = hit_by != 0u ? turtle_hit_sounds[OBJECT(hit_by)->hit_sound >> 2] : 0xFFu;
	if (sound != 0xFFu)
		mod_turtle_sound(object, (uint8_t)sound, MOD_VOICE_HURT);
	else
		mod_voice(OBJECT(object)->kind & 7u, MOD_VOICE_HURT);
	turtle_save_health(offset_high_word & ~0xFFFFu, object);
	mod_moves_log(object, "hit: kind %X (its reaction %u), %s, %u bars, %s", kind, OBJECT(object)->hit & 0x7Fu,
		behind ? "from behind" : "from the front", OBJECT(object)->health_bars, in_air ? "in the air" : "on its floor");
	switch (kind)
	{
	case K_BLOW:
		if (in_air)
		{
			if (no_life)
				bounce_away(object, o, pushed_left);
			else
				knock_up(object, o, pushed_left);
			return true;
		}
		if (no_life)
		{
			knock_flying(object, o, pushed_left, 0x20u);
			return true;
		}
		o->blows++;
		if (hit_by != 0u && (int)OBJECT(hit_by)->height_whole > (int)OBJECT(object)->height_whole + 16)
		{
			if (o->blows >= 3u)             /* (a stomp from above: down on its back, the third squashed) */
				squash(object, o);
			else
				lie(object, o);
			return true;
		}
		if (o->blows >= 3u)
		{
			o->blows = 0u;
			begin(object, o, S_DOWN, A_DOWN);
			return true;
		}
		if (!behind)
			begin(object, o, S_REEL, A_REEL);
		else if ((x & 2u) != 0u)
			begin(object, o, S_REEL, A_REEL_BEHIND);
		else
			lie(object, o);
		return true;
	case K_HEAVY:
		if (in_air)
			knock_up(object, o, pushed_left);
		else if ((x & 2u) != 0u)
			knock_flying(object, o, pushed_left, 0x20u);
		else
			bounce_away(object, o, pushed_left);
		return true;
	case K_SHOCK:
	case K_DAZE:
		stun(object, o, kind == K_SHOCK);
		return true;
	case K_AWAY:
		knock_flying(object, o, pushed_left, 0x20u);
		return true;
	case K_SQUASH:
		squash(object, o);
		return true;
	case K_FLING:
		o->vx = 0x100;
		o->vy = -0x600;
		o->vz = 0x500;
		o->gravity = 0;
		begin(object, o, S_FLUNG, A_FLUNG);
		mod_voice(OBJECT(object)->kind & 7u, MOD_VOICE_SCREAM);
		return true;
	case K_DOWN:
		if (no_life)
			knock_flying(object, o, pushed_left, 0x20u);
		else
		{
			o->blows = 0u;
			knock_flying(object, o, pushed_left, 8u);
		}
		return true;
	case K_UP:
		if (no_life)
			bounce_away(object, o, pushed_left);
		else
			knock_up(object, o, pushed_left);
		return true;
	default:
		return false;
	}
}

/* a reaction's frame */
static void react(uint32_t object, own_t *o)
{
	bool on_floor;

	switch (o->step)
	{
	case S_REEL:
		move(object, o);
		if (shown_out(object, o))
			stand(object, o);
		return;
	case S_DOWN:
		move(object, o);
		if (shown_out(object, o))
			over(object, o, S_UP_FROM_DOWN, A_UP_FROM_DOWN);
		return;
	case S_LYING:
		move(object, o);
		if (shown_out(object, o))
			over(object, o, S_UP_FROM_LYING, A_UP_FROM_LYING);
		return;
	case S_UP_FROM_DOWN:
	case S_UP_FROM_LYING:
		if (shown_out(object, o))
			over(object, o, S_NONE, 0u);
		return;
	case S_FLYING:
		if (blocked(object, o) && OBJECT(object)->height_whole > OBJECT(object)->floor_height
			&& OBJECT(object)->health_bars == 0u)
		{
			o->vx = 0;
			o->vz = 0;
			o->gravity = 0;
			begin(object, o, S_CRASH, A_CRASH);
			return;
		}
		on_floor = move(object, o);
		if (on_floor)
		{
			if (o->timer > 0u)
				o->timer--;
			if (o->timer == 0u || blocked(object, o))
				lie(object, o);
		}
		return;
	case S_KNOCKED_UP:
		if (move(object, o))
		{
			const unsigned x = (OBJECT(object)->x >> 8) & 0xFFu;

			o->vx = 0;
			if ((x & 1u) == 0u)
				stand(object, o);                       /* (on its feet) */
			else if ((x & 2u) == 0u)
				begin(object, o, S_DOWN, A_DOWN);
			else
			{
				const bool left = (OBJECT(object)->flags & 0x40u) == 0u;      /* (the way it was knocked) */

				knock_flying(object, o, left, 8u);
			}
		}
		return;
	case S_BOUNCE:
		if (move(object, o))
		{
			o->vx = 0;
			begin(object, o, S_DOWN, A_DOWN);
		}
		return;
	case S_SQUASH:
		on_floor = move(object, o);
		if (on_floor && shown_out(object, o))
			lie(object, o);
		return;
	case S_FLUNG:
		o->vz = 0x500;
		move(object, o);
		if ((OBJECT(object)->contacts & 4u) != 0u || OBJECT(object)->y <= 0x1000u || ++o->timer >= 24u)
		{
			o->vx = o->vy = o->vz = 0;
			o->gravity = 0;
			o->step = S_STUCK;
			o->timer = 16u;
			mod_moves_log(object, "reaction %02X", (unsigned)o->step);
		}
		return;
	case S_STUCK:
	case S_SLIDE_DOWN:
	case S_PEEL:
		if (o->step == S_SLIDE_DOWN && OBJECT(object)->height >= 0x80u)
			OBJECT(object)->height -= 0x80u;
		if (o->timer > 0u && --o->timer != 0u)
			return;
		if (o->step != S_PEEL)
		{
			o->step = o->step == S_STUCK ? S_SLIDE_DOWN : S_PEEL;
			o->timer = 16u;
			mod_moves_log(object, "reaction %02X", (unsigned)o->step);
			return;
		}
		o->vz = -0x300;
		o->gravity = 0;
		begin(object, o, S_DROP, A_DROP);
		return;
	case S_DROP:
		if (o->timer == 0u)
		{
			if (move(object, o))
				o->timer = 1u;
			return;
		}
		if (++o->timer > 15u)
			over(object, o, S_NONE, 0u);
		return;
	case S_CRASH:
		if (++o->timer <= 16u)
			return;
		if (o->timer == 17u)
		{
			o->vz = -0x300;
			o->gravity = 0;
		}
		if (move(object, o) && o->timer >= 32u + 15u)
			defeat(object, o);
		return;
	case S_STUN:
		move(object, o);
		if (o->timer > 0u)
			o->timer--;
		if (o->timer == 0u)
			over(object, o, S_NONE, 0u);
		return;
	case S_DEFEAT:
		move(object, o);
		if (o->timer > 0u)
			o->timer--;
		if (o->timer < 0x1Eu || (o->timer < 0x50u && (o->timer & 1u) != 0u))
			OBJECT(object)->flags &= ~0x80u;        /* (blinking, then gone) */
		if (o->timer == 0u)
		{
			if (OBJECT(object)->health == 0u)
				OBJECT(object)->health = 3u;
			o->step = S_NONE;
			mod_moves_log(object, "beaten: out");
			time_without_knockout = 0u;
			OBJECT(object)->flags = 0u;
			players_knocked_out |= (uint8_t)(1u << (OBJECT(object)->kind & 7u));
		}
		return;
	default:
		stand(object, o);
		return;
	}
}

/* an extra character in the turtle's routine 4, hit (objects/turtles.c, turtle_hit; console/same_turtle.c): its own
   reaction. False where the turtle's code goes on (a turtle, or a reaction that stays the turtle's) */
bool mod_own_reaction(uint32_t object, uint32_t inputs, uint32_t presses)
{
	own_t *o;

	(void)presses;
	if (!own(object))
		return false;
	o = own_of(object);
	o->still = 0u;
	o->facing_kept = false;
	o->looking = false;
	if (OBJECT(object)->state == 0u)
	{
		o->step = S_NONE;
		PLAYER_INPUT(inputs)->bits = 0u;
		OBJECT(object)->flags &= ~0xEu;
		return hit(object, o);
	}
	if (o->step == S_NONE || OBJECT(object)->state != HURT_STATE)
	{
		o->step = S_NONE;
		return false;
	}
	PLAYER_INPUT(inputs)->bits = 0u;
	OBJECT(object)->flags &= ~0xEu;
	react(object, o);
	return true;
}
