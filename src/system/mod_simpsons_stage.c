/**
 *    Name:        mod_simpsons_stage.c
 *    Description: MOD: the other game's stage engine, for its stages played here (Springfield, Krustyland)
 *
 *    The other game's stages are played on the turtle game's first area, whose players, objects, collisions and
 *    boxes they share; but the stage runs as that game's runs it (the Simpsons decompilation's src/stages/scroll.c,
 *    src/players/motion.c), from its own data (mod/tools/build_stage.py: the stage's 'CAM1'):
 *
 *    The camera.  camera_update: each frame its move is the players' push (below), unless it is held; then its
 *        stage record's checks, by the way it moves: going right the entry's first check (0 it stops at the check's
 *        place, 1 it does not move, 2 it goes on to the record's next entry once it passes the entry's x), going
 *        left its second (0 it stops at the check's place, 1 it does not move, 2 it is free), going down its third
 *        and going up its fourth (0 free, 1 it stops at the check's place, 2 it does not move, 3 free). Springfield's
 *        and Krustyland's records: right up to the stage's end (1359, 1871) and never left; there the boss's part,
 *        between two places; up and down between 0 and 31.
 *    The players' push.  player_request_scroll: a player walking right past that game's screen line 100 pushes the
 *        camera by its move, when no player is left of line 98 (walking left: left of C0, none right of 118); one
 *        walking down the screen past line A8 (that game's object y: from the screen's foot) pushes it down when
 *        none is above 140, one walking up past C0 pushes it up when none is below A8 (the stage's own lines, its
 *        story_scene_settings); the push down or up is 2 pixels a frame (players_update_second_sprites). Here a
 *        player's place is that game's object x less 20 and its object y less 136, in the turtle game's units.
 *    The bridge.  The turtle game moves its screen by its layer, which its players' and its objects' places on the
 *        screen follow (objects/turtles.c, turtle_run_all: every player is moved by the layer's speed; spawn_x, the
 *        place objects are seen from, by the same speed: objects/spawns.c). So the camera's move is the layer's,
 *        each frame: the layer is at the camera's x and 32, and at 272 less its y (the floor map, which goes with
 *        the layer's y, stays where it is on the map; video.c draws the backdrop at the camera). The turtles' own
 *        push of the layer at the screen's edges is not made on these stages (turtle_push_scroll_*).
 */
#include "game.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int cell_at(int32_t x, int32_t y);

/* the camera block's head (build_stage.py, camera_block) */
enum { CAM_START_X = 0, CAM_START_Y = 2, CAM_LINES = 4, CAM_LIMITS = 12, CAM_MUSIC = 20, CAM_ENTRIES = 24 };

static void list_reset(void);
static void end_reset(void);
static struct
{
	bool on;
	int32_t x, y;                   /* the camera, in 256ths of a pixel */
	unsigned entry;                 /* the record's entry it follows */
	bool held_x, held_y;            /* held this frame (by the enemies about, a lock, the waves) */
	bool driven;                    /* moved by a closing scene, so far a frame (mod_simpsons_camera_drive) */
	int32_t drive_x, drive_y;
	unsigned wait_frames;
	int32_t player_x[SEATS], player_y[SEATS];       /* the players' places before their moves this frame */
	uint8_t player_floor[SEATS];                    /* ... their floors' heights */
	uint16_t player_height[SEATS];                  /* ... and their heights */
	int32_t step_x[SEATS], step_y[SEATS];           /* their places as the floor map takes them, after their moves */
	uint8_t step_floor[SEATS];
	uint16_t step_height[SEATS];
	bool no_floor[SEATS];                           /* the turtle game's floor map found none for one this frame */
	int32_t moved_x, moved_y;                       /* the camera's move this frame, which moved the players */
	bool unknown_logged;
} g_cam;

static const uint8_t *camera_block(void)
{
	const mod_stage_view *view = mod_stage();

	return view && view->camera ? view->camera : NULL;
}

static unsigned read16(const uint8_t *at)
{
	return (unsigned)at[0] << 8 | at[1];
}

static const uint8_t *entry_of(unsigned entry)
{
	const uint8_t *camera = camera_block();

	if (!camera || entry >= camera[CAM_ENTRIES])
		return NULL;
	return camera + CAM_ENTRIES + 1u + MOD_CAMERA_ENTRY * entry;
}

/* WIDE (runtime/src/mod_stage.c, mod_stage_room): the furthest the camera goes across, by its record (its entries'
   stops and the places it goes on from): the map past that and the screen is no part of the stage (Krustyland's
   past its boss's part is empty); -1 for no record */
int mod_simpsons_camera_most(void)
{
	int most = -1;

	for (unsigned entry = 0; entry_of(entry); entry++)
	{
		const uint8_t *data = entry_of(entry);
		const int place = data[2] == 0u ? (int)read16(data + 3) : 0, past = (int)read16(data);

		most = place > most ? place : most;
		most = past > most && past < 0xFFFF ? past : most;
	}
	return most;
}

static bool in_play(unsigned seat)
{
	return (players_in_play & (1u << seat)) != 0u && (OBJECT(SEAT_OBJECT(seat))->flags & 1u) != 0u;
}

int mod_simpsons_camera_x(void)
{
	return (int)(g_cam.x >> 8);
}

int mod_simpsons_camera_y(void)
{
	return (int)(g_cam.y >> 8);
}

/* a closing scene moves the camera itself, so far a frame across and in y (256ths; that game's y, up the screen
   growing), until it stops driving it (Springfield Butte's: down to the river, then on to the waterfall) */
void mod_simpsons_camera_drive(bool on, int32_t x, int32_t y)
{
	g_cam.driven = on;
	g_cam.drive_x = x;
	g_cam.drive_y = y;
}

void mod_simpsons_camera_hold(bool x, bool y)
{
	g_cam.held_x = g_cam.held_x || x;
	g_cam.held_y = g_cam.held_y || y;
}

/* ---- the cemetery's ride (that game's src/stages/scroll.c, cemetery_scroll_update) ----

   The cemetery is an elevator going down a shaft: its front layer (B) the elevator, which the camera keeps where it
   is, its back layer (A) the shaft, which goes up past it, the players on the elevator unable to push the camera.
   As there: at the play's start its sounds (5A00) and its tune's next part (A7); the speed grows a step every other
   frame to 90 (in 256ths of a pixel a frame), holds until the shaft is past 4E0, then falls a step a frame and stops
   at 500, with its sound (5B00). The shaft is drawn so far further down than the ride by its steps (that game's
   stage_3_part_2_layer_offsets): E0 until 320, then FDE0 (its middle seen again) until 420, then FFE0. */
static bool log_on(void);
enum { RIDE_START, RIDE_SPEED_UP, RIDE_CRUISE, RIDE_SLOW_DOWN, RIDE_STOPPED };
#define RIDE_TOP_SPEED  0x90
#define RIDE_CRUISE_END 0x4E0
#define RIDE_END        0x500
static struct
{
	unsigned step;
	int32_t y;                      /* how far down, in 256ths of a pixel */
	int speed;
} g_ride;

static int ride_offset(int y)
{
	static const int k_offsets[3][2] = { { 0x320, 0xE0 }, { 0x420, -0x220 }, { 0x1000, -0x20 } };

	for (unsigned step = 0; step < 3u; step++)
		if (y < k_offsets[step][0])
			return k_offsets[step][1];
	return k_offsets[2][1];
}

/* how far down the ride is, in pixels (the cemetery's list is due by it: mod_simpsons_spawns) */
int mod_simpsons_ride(void)
{
	return (int)(g_ride.y >> 8);
}

/* the ride's speed, in 256ths of a pixel a frame (the goons riding the shaft's ground up: objects/mod_goon.c, E_RISE) */
int mod_simpsons_ride_speed(void)
{
	return mod_simpsons_riding() ? g_ride.speed : 0;
}

bool mod_simpsons_riding(void)
{
	return mod_cemetery() && g_ride.step < RIDE_STOPPED;
}

static void ride_frame(void)
{
	if (!mod_cemetery())
		return;
	switch (g_ride.step)
	{
	case RIDE_START:
		mod_sound_command(0x5A00u);
		mod_music(0xA700u);             /* (the cemetery's tune's next part: stage_part++, play_scene_music) */
		g_ride.step = RIDE_SPEED_UP;
		break;
	case RIDE_SPEED_UP:
		if ((tmnt_board.frame & 1u) == 0u && ++g_ride.speed >= RIDE_TOP_SPEED)
		{
			g_ride.speed = RIDE_TOP_SPEED;
			g_ride.step = RIDE_CRUISE;
		}
		g_ride.y += g_ride.speed;
		break;
	case RIDE_CRUISE:
		g_ride.y += g_ride.speed;
		if ((g_ride.y >> 8) > RIDE_CRUISE_END)
			g_ride.step = RIDE_SLOW_DOWN;
		break;
	case RIDE_SLOW_DOWN:
		if (g_ride.speed > 1)
			g_ride.speed--;
		g_ride.y += g_ride.speed;
		if ((g_ride.y >> 8) >= RIDE_END)
		{
			g_ride.y = (int32_t)RIDE_END << 8;
			g_ride.speed = 0;
			mod_sound_command(0x5B00u);
			mod_stage_cemetery_floor(1);
			g_ride.step = RIDE_STOPPED;
			if (log_on())
				fprintf(stderr, "simpsons stage: frame %llu the cemetery's elevator stops\n", (unsigned long long)tmnt_board.frame);
		}
		break;
	default:
		break;
	}
	mod_stage_layer_offset(0, 0, mod_simpsons_ride() + ride_offset(mod_simpsons_ride()) - 0x100);    /* (and its second
	                                                  offset, FF00: cemetery_follow_camera's, the shaft's foot there) */
	mod_stage_layer_offset(1, 0, 0);
}

/* Between stages (scenes/game.c, when the next stage is chosen at a stage's exit; a new game's start: objects/
   mod_goon.c, mod_music_frame): the engine at rest until the next stage starts. Without it the next stage's first
   frame, which comes before its layers are put and its camera starts, ran its list from where the last stage's ended,
   with the last stage's camera: a stage with a longer list than the one before had its enemies from there on put in at
   once, at its start (Channel 6's after Dreamland: eight of them), and what goes by the camera's place (a tune's
   parts) took the stage for far along. */
void mod_simpsons_stage_idle(void)
{
	memset(&g_cam, 0, sizeof(g_cam));
	list_reset();
	end_reset();
	mod_stage_black(0);
}

/* whether the stage's camera has started (and its stage not left since): from then its backdrop is shown, whether or
   not a player's object is there yet (objects/mod_pickups.c, mod_stage_view_frame) */
bool mod_simpsons_stage_started(void)
{
	return g_cam.on;
}

/* where the area's back layer is at the stage's start (as mod_simpsons_stage_start puts it): the backdrop's place
   while it is shown before that */
void mod_simpsons_start_place(int *x, int *y)
{
	const uint8_t *camera = camera_block();

	if (!camera)
		return;
	*x = (int)read16(camera + CAM_START_X) + 32;
	*y = 272 - (int)read16(camera + CAM_START_Y);
}

/* the stage starts (stage/layers.c, as the first area's layers are put): the camera at its start, the layer there */
void mod_simpsons_stage_start(void)
{
	const uint8_t *camera = camera_block();

	mod_stage_black(0);
	memset(&g_cam, 0, sizeof(g_cam));
	memset(&g_ride, 0, sizeof(g_ride));
	mod_stage_cemetery_floor(0);
	mod_stage_moes_floor(0, 0, 0);  /* (Moe's Tavern's booths' floor as it was: objects/mod_goon.c) */
	mod_stage_layer_offset(0, 0, 0);
	mod_stage_layer_offset(1, 0, 0);
	mod_stage_layer_wrap(0, 0);
	mod_stage_sprite_offset(0);
	list_reset();
	end_reset();
	mod_stage_pit(0);       /* (Krustyland's stage whole again, its pit after its boss gone) */
	if (!mod_springfield() || !camera)
		return;
	g_cam.on = true;
	g_cam.x = (int32_t)read16(camera + CAM_START_X) << 8;
	g_cam.y = (int32_t)read16(camera + CAM_START_Y) << 8;
	LAYER(LAYER_B)->x = LAYER(LAYER_A)->x = LAYER(WORKING_LAYER)->x = (uint32_t)(g_cam.x + (32 << 8));
	LAYER(LAYER_B)->y = LAYER(LAYER_A)->y = LAYER(WORKING_LAYER)->y = (uint32_t)((272 << 8) - g_cam.y);
	LAYER(LAYER_B)->x_max = LAYER(LAYER_A)->x_max = LAYER(WORKING_LAYER)->x_max = 0xFFFFFFFFu;
	if (getenv("TMNT_STAGE_LOG"))
		fprintf(stderr, "simpsons stage: frame %llu the camera starts at %d, %d\n", (unsigned long long)tmnt_board.frame,
			mod_simpsons_camera_x(), mod_simpsons_camera_y());
}

/* each frame, before the players move (objects/turtles.c, turtle_run_all): where they are */
void mod_simpsons_camera_before(void)
{
	g_cam.moved_x = g_cam.moved_y = 0;
	if (!g_cam.on || !mod_springfield())
		return;
	for (unsigned seat = 0; seat < SEATS; seat++)
	{
		if (mod_simpsons_controls_cut())        /* (from the stage's end on, no player is steered) */
		{
			const uint32_t bank = seat >= 4u ? SEAT_BANK : 0u;

			PLAYER_INPUT(turtle_inputs_ADDRESS + bank + (seat & 3u))->bits = (uint8_t)mod_closing_stick(seat);   /* (or
			                                   the closing scene's: objects/mod_goon.c) */
			PLAYER_INPUT(turtle_presses_ADDRESS + bank + (seat & 3u))->bits = 0u;
		}
		g_cam.player_x[seat] = (int32_t)OBJECT(SEAT_OBJECT(seat))->x;
		g_cam.player_y[seat] = (int32_t)OBJECT(SEAT_OBJECT(seat))->y;
		g_cam.player_floor[seat] = OBJECT(SEAT_OBJECT(seat))->floor_height;
		g_cam.player_height[seat] = OBJECT(SEAT_OBJECT(seat))->height;
	}
}

/* A player walking against the screen's side (the turtle game keeps a player's place between 90 and 160 across and
   10 and A0 in depth, turtles.c, turtle_run_all) does not move; but that game's push is the speed the player walks at
   (its x speed from the stick, player_steer), whether or not it gets anywhere: so there, a player standing at the
   screen's side and walking into it pushes the camera. Here too: a player standing or walking (its routine 0 or 1)
   that the stick steers and that has not moved pushes by its walking speed (turtle_walk_speed). */
static void walking_push(unsigned seat, int32_t *moved_x, int32_t *moved_y)
{
	const uint32_t object = SEAT_OBJECT(seat);
	const uint32_t inputs = turtle_inputs_ADDRESS + (seat >= 4u ? SEAT_BANK : 0u) + (seat & 3u);
	const unsigned stick = PLAYER_INPUT(inputs)->bits & 0xFu;
	uint32_t offset = 0, speeds = 0;

	if (OBJECT(object)->routine > 1u || stick == 0u || mod_simpsons_controls_cut())
		return;
	turtle_walk_speed(object, inputs, &offset, &speeds);
	/* (the stick: left 1, right 2, up 4, down 8; up the screen is a place's y growing) */
	if (*moved_x == 0 && (stick & 3u) != 0u && (stick & 3u) != 3u)
		*moved_x = (stick & 2u) ? (int32_t)WALK_SPEED(speeds + (uint16_t)offset) : -(int32_t)WALK_SPEED(speeds + (uint16_t)offset);
	if (*moved_y == 0 && (stick & 0xCu) != 0u && (stick & 0xCu) != 0xCu)
		*moved_y = (stick & 4u) ? (int32_t)WALK_SPEED(speeds + (uint16_t)offset + 4u) : -(int32_t)WALK_SPEED(speeds + (uint16_t)offset + 4u);
}

/* the players' push this frame (player_request_scroll), in that game's units: x as its x speed, y as its y speed
   (up the screen positive) */
static void players_push(int32_t *push_x, int32_t *push_y)
{
	const uint8_t *camera = camera_block();
	/* (that game's lines in the turtle game's places: x less 20 and y less 136, both in 256ths) */
	const int32_t right_line = (0x100 + 0x20) << 8, right_others = (0x98 + 0x20) << 8;
	const int32_t left_line = (0xC0 + 0x20) << 8, left_others = (0x118 + 0x20) << 8;
	const int32_t down_line = ((int32_t)read16(camera + CAM_LINES + 2) - 136) << 8;      /* (1842: going down the screen) */
	const int32_t down_others = ((int32_t)read16(camera + CAM_LINES + 4) - 136) << 8;    /* (1844) */
	const int32_t up_line = ((int32_t)read16(camera + CAM_LINES + 0) - 136) << 8;        /* (1840: going up) */
	const int32_t up_others = ((int32_t)read16(camera + CAM_LINES + 6) - 136) << 8;      /* (1846) */

	*push_x = 0;
	*push_y = 0;
	for (unsigned seat = 0; seat < SEATS; seat++)
	{
		const int32_t x = (int32_t)OBJECT(SEAT_OBJECT(seat))->x, y = (int32_t)OBJECT(SEAT_OBJECT(seat))->y;
		int32_t moved_x = x - g_cam.player_x[seat], moved_y = y - g_cam.player_y[seat];
		bool others = true;

		if (!in_play(seat))
			continue;
		/* (a player put somewhere else this frame, as one back with a new life is, has not walked there: no push of
		   its. The layer's speed, which the players and the objects' places follow, is 16 bits signed in 256ths: a
		   push of 128 or more across left them 256 off the backdrop for good) */
		if (moved_x > 0x1000 || moved_x < -0x1000)
			moved_x = 0;
		if (moved_y > 0x1000 || moved_y < -0x1000)
			moved_y = 0;
		walking_push(seat, &moved_x, &moved_y);
		if (moved_x > 0 && x > right_line)
		{
			for (unsigned other = 0; other < SEATS; other++)
				others = others && (!in_play(other) || (int32_t)OBJECT(SEAT_OBJECT(other))->x > right_others);
			if (others)
				*push_x = moved_x;
		}
		else if (moved_x < 0 && x < left_line)
		{
			for (unsigned other = 0; other < SEATS; other++)
				others = others && (!in_play(other) || (int32_t)OBJECT(SEAT_OBJECT(other))->x < left_others);
			if (others)
				*push_x = moved_x;
		}
		others = true;
		if (moved_y < 0 && y < down_line)
		{
			for (unsigned other = 0; other < SEATS; other++)
				others = others && (!in_play(other) || (int32_t)OBJECT(SEAT_OBJECT(other))->y < down_others);
			if (others)
				*push_y += moved_y;
		}
		else if (moved_y > 0 && y > up_line)
		{
			for (unsigned other = 0; other < SEATS; other++)
				others = others && (!in_play(other) || (int32_t)OBJECT(SEAT_OBJECT(other))->y > up_others);
			if (others)
				*push_y += moved_y;
		}
	}
	if (*push_y != 0)               /* (its push up or down is 2 a frame, players_update_second_sprites) */
		*push_y = *push_y > 0 ? 0x200 : -0x200;
}

bool mod_simpsons_controls_cut(void);

static void unknown_check(const char *which, unsigned code)
{
	if (!g_cam.unknown_logged && getenv("TMNT_STAGE_LOG"))
		fprintf(stderr, "simpsons stage: the camera's %s check %02X is not one of this stage's: taken as free\n", which, code);
	g_cam.unknown_logged = true;
}

/* each frame, after the players move: the camera's move, and the layer's (camera_update) */
void mod_simpsons_camera(void)
{
	const uint8_t *data;
	int32_t push_x, push_y, vx, vy;
	unsigned code, place;

	if (!g_cam.on || !mod_springfield() || !(data = entry_of(g_cam.entry)))
		return;
	players_push(&push_x, &push_y);
	ride_frame();
	if (mod_simpsons_riding())
		push_x = push_y = 0;    /* (on the elevator the players push nothing: scroll.c, cemetery_scroll_up) */
	if (g_cam.held_x)
		push_x = 0;
	if (g_cam.held_y)
		push_y = 0;
	if (push_x > 0)
		g_cam.wait_frames = 0;
	vx = push_x;
	vy = -push_y;                   /* (down the screen: the camera's y grows) */
	if (vx >= 0)
	{
		code = data[2];
		place = read16(data + 3);
		switch (data[2])
		{
		case 0:                 /* (it stops at the place) */
			if ((g_cam.x + vx) >> 8 >= (int32_t)place)
				vx = ((int32_t)place << 8) - g_cam.x;
			break;
		case 1:                 /* (it does not move) */
			vx -= push_x;
			break;
		case 2:                 /* (on to the next entry once past this one's x) */
			if (!g_cam.held_x)
				g_cam.wait_frames++;
			if ((unsigned)((g_cam.x + vx) >> 8) >= read16(data) && entry_of(g_cam.entry + 1u))
			{
				g_cam.entry++;
				data = entry_of(g_cam.entry);
				if (data[2 + 0] != 0u && getenv("TMNT_STAGE_LOG"))
					fprintf(stderr, "simpsons stage: entry %u's start %02X\n", g_cam.entry, data[2]);
				if (getenv("TMNT_STAGE_LOG"))
					fprintf(stderr, "simpsons stage: frame %llu the camera at %d goes on to its record's entry %u\n",
						(unsigned long long)tmnt_board.frame, (int)((g_cam.x + vx) >> 8), g_cam.entry);
			}
			break;
		default:
			unknown_check("right", code);
			break;
		}
	}
	else
	{
		code = data[2 + 3];
		place = read16(data + 2 + 4);
		switch (code)
		{
		case 0:
			if ((g_cam.x + vx) >> 8 <= (int32_t)place)
				vx = ((int32_t)place << 8) - g_cam.x;
			break;
		case 1:
			vx -= push_x;
			break;
		case 2:
			break;
		default:
			unknown_check("left", code);
			break;
		}
	}
	if (vy >= 0)
	{
		code = data[2 + 6];
		place = read16(data + 2 + 7);
	}
	else
	{
		code = data[2 + 9];
		place = read16(data + 2 + 10);
	}
	switch (code)
	{
	case 0:
	case 3:
		break;
	case 1:
		if (vy >= 0 ? (g_cam.y + vy) >> 8 >= (int32_t)place : (g_cam.y + vy) >> 8 <= (int32_t)place)
			vy = ((int32_t)place << 8) - g_cam.y;
		break;
	case 2:
		vy += push_y;
		break;
	default:
		unknown_check(vy >= 0 ? "down" : "up", code);
		break;
	}
	if (g_cam.driven)               /* (a closing scene's move, past the record's stops) */
	{
		vx = g_cam.drive_x;
		vy = g_cam.drive_y;
	}
	g_cam.x += vx;
	g_cam.y += vy;
	g_cam.moved_x = vx;
	g_cam.moved_y = vy;
	g_cam.held_x = g_cam.held_y = false;
	/* (the layer with it, and so the players and what is seen of the objects: turtle_run_all then moves the players
	   by the layer's speed, spawn_x follows it) */
	LAYER(WORKING_LAYER)->x += (uint32_t)vx;
	LAYER(WORKING_LAYER)->x_speed = (uint16_t)(vx >= 0 ? vx : -vx);
	LAYER(WORKING_LAYER)->x_direction = vx > 0 ? -0x80 : vx < 0 ? 0x7F : 0;
	LAYER(WORKING_LAYER)->y -= (uint32_t)vy;
	LAYER(WORKING_LAYER)->y_speed = (uint16_t)(vy >= 0 ? vy : -vy);
	LAYER(WORKING_LAYER)->y_direction = vy > 0 ? -0x80 : vy < 0 ? 0x7F : 0;
	if (getenv("TMNT_STAGE_LOG") && tmnt_board.frame % 120u == 0u)
	{
		int low = 0x7FFF, high = -0x7FFF;      /* (the players' y, that game's way: up the screen growing) */

		for (unsigned seat = 0; seat < SEATS; seat++)
			if (in_play(seat))
			{
				const int y = (int)((int32_t)OBJECT(SEAT_OBJECT(seat))->y >> 8);

				low = y < low ? y : low;
				high = y > high ? y : high;
			}
		fprintf(stderr, "simpsons stage: frame %llu the camera at %d, %d (entry %u%s; the players' y %d to %d)\n",
			(unsigned long long)tmnt_board.frame, mod_simpsons_camera_x(), mod_simpsons_camera_y(), g_cam.entry,
			push_x && !vx ? ", stopped" : "", low, high);
	}
}

/* ---- the list, its holds and its events ----

   spawn_stage_objects (objects/spawning.c), each frame of play, first of all check_enemy_limit: with more enemies
   about than the level allows (the stage's limits by level, 'CAM1') the camera's x is held and nothing comes this
   frame. Else the list is walked in its order while its next record is due (its x no further than the camera's and
   150: here its 'due', the scroll it comes at): one that needs a higher level, or a list (that game's object lists:
   8 enemies, 10 objects, 6 child objects, 1 stage event) that has no free place, is passed over for good; the others
   come in. The level is the players less one, plus the difficulty setting (rank.c, set_spawn_level; it counts four
   players at most). Those a door, a car or the gates let out (the list's child objects) come when due, as their
   parent lets them out there, whatever the enemies about, after their wait.
   The stage events (stages/stage_events.c): a lock (scroll_lock) holds the camera while more enemies are about than
   its number, and is gone once there are not; the waves (enemy_waves) hold it while they run: each wave's enemies
   come in (those for whom enough players are in the game), and the next comes once the enemies are down to its
   count (by the players); after the last, once they are down to its last count, the event is gone. */
enum { LIST_SLOTS_0 = 8, LIST_SLOTS_1 = 10, LIST_SLOTS_2 = 6, PENDING = 12 };

static struct
{
	unsigned next;                  /* the list's next record */
	uint8_t list_of[64];            /* the list each object the stage put in is of, and 1 (0: none) */
	bool full;                      /* too many enemies about this frame */
	bool held;                      /* the camera held this frame */
	struct { uint16_t record, frames; } pending[PENDING];
	unsigned waiting;
	/* the stage event (that game's list 3 has the one place) */
	enum { NO_EVENT, LOCK, WAVES } event;
	unsigned lock_left;
	const uint8_t *wave_list;       /* its spawns, how many, the one it is at */
	unsigned wave_spawns, wave_at, wave, wave_step, wave_next_enemies, wave_end_enemies;
	uint8_t early[128];             /* (WIDE: the records of things on the map put in before the camera came to them, a
	                                   bit each: put_early) */
} g_list;

static void list_reset(void)
{
	memset(&g_list, 0, sizeof(g_list));
}

static unsigned players_counted(void)
{
	unsigned count = 0;

	for (unsigned seat = 0; seat < SEATS; seat++)
		count += in_play(seat);
	return count;
}

/* Players 5 to 8, past that game's four, count as there: the level goes on rising with them (to 7, the last of its
   enemy limits; its list's records need at most 6), and each of them past the fourth allows one enemy more about,
   and leaves one more about before a lock, the waves or the teacup ride go on (more_about). */
static unsigned spawn_level(void)
{
	const unsigned players = players_counted() ? players_counted() : 1u;
	const unsigned level = players - 1u + difficulty_setting;

	return level < 7u ? level : 7u;
}

unsigned mod_simpsons_more_about(void)
{
	const unsigned players = players_counted();

	return players > 4u ? players - 4u : 0u;
}

static unsigned list_count(unsigned list)
{
	unsigned count = 0;

	for (unsigned number = 0; number < 64u; number++)
	{
		if (g_list.list_of[number] == 0u)
			continue;
		if (OBJECT(OBJECT_ADDRESS(0) + 0x50u * number)->flags == 0u)
			g_list.list_of[number] = 0u;
		else if (g_list.list_of[number] == list + 1u)
			count++;
	}
	return count + (list == 3u && g_list.event != NO_EVENT);
}

static bool list_has_room(unsigned list)
{
	static const uint8_t k_slots[4] = { LIST_SLOTS_0, LIST_SLOTS_1, LIST_SLOTS_2, 1 };

	return list_count(list & 3u) < k_slots[list & 3u];
}

static void note_made(uint32_t object, unsigned list)
{
	if (object >= OBJECT_ADDRESS(0) && object < OBJECT_ADDRESS(64))
		g_list.list_of[((object - OBJECT_ADDRESS(0)) / 0x50u) & 63u] = (uint8_t)(list + 1u);
}

static bool log_on(void)
{
	return getenv("TMNT_STAGE_LOG") != NULL;
}

/* (the stage's waves list 'number', from its 'WAV1') */
static void waves_start(unsigned number)
{
	const mod_stage_view *view = mod_stage();
	const uint8_t *at, *end;
	unsigned players = players_counted();

	g_list.event = NO_EVENT;
	if (!view || !view->waves || view->waves_length < 1)
		return;
	at = view->waves + 1;
	end = view->waves + view->waves_length;
	for (unsigned list = 0; list < view->waves[0] && at + 6 <= end; list++)
	{
		const unsigned count = at[5];

		if (list == number)
		{
			g_list.event = WAVES;
			g_list.wave_end_enemies = at[0] + mod_simpsons_more_about();
			g_list.wave_next_enemies = at[1 + (players == 0u ? 0u : players < 4u ? players - 1u : 3u)] + mod_simpsons_more_about();
			g_list.wave_list = at + 6;
			g_list.wave_spawns = count;
			g_list.wave_at = 0;
			g_list.wave = 0;
			g_list.wave_step = 0;
			return;
		}
		at += 6 + 8 * count;
	}
}

static void run_event(void)
{
	const unsigned enemies = mod_springfield_enemies();

	switch (g_list.event)
	{
	case LOCK:
		if (enemies > g_list.lock_left + mod_simpsons_more_about())
			mod_simpsons_camera_hold(true, false);
		else
		{
			g_list.event = NO_EVENT;
			if (log_on())
				fprintf(stderr, "simpsons stage: frame %llu its lock is gone\n", (unsigned long long)tmnt_board.frame);
		}
		break;
	case WAVES:
		mod_simpsons_camera_hold(true, false);
		if (g_list.wave_step == 0u)             /* (its wave's spawns) */
		{
			const unsigned players = players_counted();

			if (g_list.wave_at >= g_list.wave_spawns)
			{
				g_list.wave_step = 2u;
				break;
			}
			while (g_list.wave_at < g_list.wave_spawns && g_list.wave_list[8 * g_list.wave_at] == g_list.wave)
			{
				const uint8_t *spawn = g_list.wave_list + 8 * g_list.wave_at;
				/* (its x on the screen, that game's object x; its map line as a list record's) */
				const int screen_x = (spawn[1] << 8 | spawn[2]) + 0x20;
				const int depth = 256 - spawn[3] + (mod_simpsons_camera_y() - 16);

				if (players > spawn[5] && list_has_room(0u))
				{
					const uint32_t made = mod_springfield_put(spawn[6], screen_x, depth < 0x10 ? 0x10 : depth, spawn[4], spawn[7]);

					if (made && spawn[4] == 0u)
						mod_simpsons_stand(made);       /* (on its floor) */
					note_made(made, 0u);
					if (log_on())
						fprintf(stderr, "simpsons stage: frame %llu its wave %u puts in type %u\n", (unsigned long long)tmnt_board.frame,
							g_list.wave, spawn[6]);
				}
				g_list.wave_at++;
			}
			g_list.wave_step = 1u;
		}
		else if (g_list.wave_step == 1u)        /* (the next wave once few enough are about) */
		{
			if (enemies <= g_list.wave_next_enemies)
			{
				g_list.wave++;
				g_list.wave_step = 0u;
			}
		}
		else if (enemies <= g_list.wave_end_enemies)    /* (its end) */
		{
			g_list.event = NO_EVENT;
			if (log_on())
				fprintf(stderr, "simpsons stage: frame %llu its waves are over\n", (unsigned long long)tmnt_board.frame);
		}
		break;
	default:
		break;
	}
}

/* whether too many enemies are about (this frame's check_enemy_limit) */
bool mod_simpsons_full(void)
{
	return g_list.full;
}

/* whether the camera is held this frame, for the turtle game's own question (stage/scroll.c) */
uint32_t mod_simpsons_held(void)
{
	return g_list.held ? 1u : 0u;
}

static void take(unsigned number, const uint8_t *record)
{
	const unsigned list = record[13] & 3u;

	if (record[6] == 0xFFu)                 /* (a lock: that game's stage event) */
	{
		g_list.event = LOCK;
		g_list.lock_left = record[8];
		if (log_on())
			fprintf(stderr, "simpsons stage: frame %llu a lock while more than %u enemies are about\n",
				(unsigned long long)tmnt_board.frame, record[8]);
		return;
	}
	if (record[6] == 0xFDu)                 /* (the waves) */
	{
		waves_start(record[8]);
		if (log_on())
			fprintf(stderr, "simpsons stage: frame %llu its waves begin\n", (unsigned long long)tmnt_board.frame);
		return;
	}
	note_made(mod_springfield_take(number), list);
}

/* WIDE (the console version's): what stands on the map where it is put (a thing to see or to do a little,
   Krustyland's things, the car's top) comes when the camera has come to its record, its place then just past the
   board's 320 columns; WIDE's right side would show it come from nothing. With WIDE it is put in that much earlier,
   when the camera is within the right side of its record, at the same place; the list, coming to it, passes it. The
   enemies keep their time, coming in past the wider screen's edges (objects/mod_goon.c, MOD_SCREEN_RIGHT) */
#define EARLY_RECORDS (8u * sizeof(g_list.early))

static bool put_early(unsigned number)
{
	return number < EARLY_RECORDS && (g_list.early[number >> 3] & (1u << (number & 7u))) != 0u;
}

static void put_in_early(const mod_stage_view *view, int scroll, unsigned level, unsigned players)
{
	const int side = mod_wide_right();

	for (unsigned number = g_list.next; side > 0 && number < (unsigned)view->spawn_count && number < EARLY_RECORDS; number++)
	{
		const uint8_t *record = view->spawns + MOD_STAGE_RECORD * number;
		const unsigned list = record[13] & 3u;

		if ((record[0] << 8 | record[1]) > scroll + side)
			break;
		if ((record[6] != 0xFEu && record[6] != 0xFAu && record[6] != 49u) || put_early(number) || record[12] != 0u)
			continue;
		if (record[6] != 0xFEu && (level < record[9] || players < record[10]))
			continue;
		if (!list_has_room(list))
			continue;
		g_list.early[number >> 3] |= (uint8_t)(1u << (number & 7u));
		take(number, record);
	}
}

void mod_simpsons_spawns(void)
{
	const mod_stage_view *view = mod_stage();
	const uint8_t *camera = camera_block();
	const unsigned players = players_counted();
	unsigned level, limit;
	const unsigned opening = mod_springfield_opening_left();    /* (Springfield's opening: its enemies wait for its end) */
	const int scroll = mod_cemetery() ? mod_simpsons_ride() : mod_simpsons_camera_x();     /* (the cemetery's: due by its ride) */

	if (!g_cam.on || !view || !camera || getenv("TMNT_STAGE_EMPTY"))       /* (for tests: none of its list) */
		return;
	level = spawn_level();
	/* (with more than four players, one more about for each: that game's limits stop at four) */
	limit = camera[CAM_LIMITS + (level < 7u ? level : 7u)] + mod_simpsons_more_about();
	g_list.full = mod_springfield_enemies() > limit;
	g_list.held = g_list.full;
	if (g_list.full)
		mod_simpsons_camera_hold(true, false);
	/* (those let out by a door, a car or the gates, after their wait) */
	for (unsigned at = 0; at < g_list.waiting; at++)
		if (--g_list.pending[at].frames == 0u)
		{
			const unsigned number = g_list.pending[at].record;

			if (list_has_room(view->spawns[MOD_STAGE_RECORD * number + 13] & 3u))
				take(number, view->spawns + MOD_STAGE_RECORD * number);
			g_list.pending[at] = g_list.pending[--g_list.waiting];
			at--;
		}
	while (g_list.next < (unsigned)view->spawn_count)
	{
		const unsigned number = g_list.next;
		const uint8_t *record = view->spawns + MOD_STAGE_RECORD * number;
		const unsigned list = record[13] & 3u;

		if ((record[0] << 8 | record[1]) > scroll)
			break;
		if (put_early(number))                  /* (WIDE: put in already, put_in_early) */
		{
			g_list.next++;
			continue;
		}
		if (g_list.full && list != 2u)          /* (too many about: nothing comes, the camera held; a door's own come) */
			break;
		g_list.next++;
		if (record[6] != 0xFEu && record[6] != 0xFFu && record[6] != 0xFDu && (level < record[9] || players < record[10]))
			continue;
		if (!list_has_room(list))
		{
			if (log_on())
				fprintf(stderr, "simpsons stage: frame %llu record %u passed over: its list %u is full\n",
					(unsigned long long)tmnt_board.frame, number, list);
			continue;
		}
		if (opening && list == 0u && g_list.waiting < PENDING)
		{
			g_list.pending[g_list.waiting].record = (uint16_t)number;
			g_list.pending[g_list.waiting++].frames = (uint16_t)(opening + 4u * record[12]);
		}
		else if (record[12] != 0u && g_list.waiting < PENDING)
		{
			g_list.pending[g_list.waiting].record = (uint16_t)number;
			g_list.pending[g_list.waiting++].frames = (uint16_t)(4u * record[12]);
		}
		else
			take(number, record);
	}
	put_in_early(view, scroll, level, players);
	run_event();
	g_list.held = g_list.held || g_list.event != NO_EVENT;
	if (getenv("TMNT_STAGE_TRACE") && tmnt_board.frame % 40u == 0u)  /* (for comparing with that game's: frame, camera,
	                                                                     the list's next record, the entry, held, level) */
		fprintf(stderr, "trace %llu %d %d %u %u %d %u %u\n", (unsigned long long)tmnt_board.frame, mod_simpsons_camera_x(),
			mod_simpsons_camera_y(), g_list.next, g_cam.entry, g_list.held, level, players);
}

/* ---- its end ----

   As there (stages/stage.c): once the stage is won (Springfield's boss gone; a stage with no boss, once its camera
   is at its record's last entry with its list through, its event over and no enemy about), stage_over: the enemies
   are cleared and the players' controls cut (players_stop_request: they stop where they are); once every player in
   play stands still (players_all_idle), the stage's closing scene (Springfield's: objects/mod_goon.c); after it the
   stage is over and the next follows at once (no exit of the turtle game's: scenes/game.c). */
enum { STAGE_PLAY, STAGE_OVER, STAGE_CLOSING, STAGE_DONE, IDLE_AT_MOST = 600 };
static struct
{
	unsigned state, frames;
	bool stop;              /* (a boss asked the players to stop before the stage is won: players_stop_request) */
} g_end;

static void end_reset(void)
{
	memset(&g_end, 0, sizeof(g_end));
}

/* For the HURRY UP's count (objects/mod_goon.c, as that game's stages/rank.c, hurry_up_timer): the stage in play, its
   camera record's entry one where the stage still scrolls on (the entry's last byte, that game's stage_scrolls_on: 0
   at a boss's part), and the camera neither held nor moved this frame (after the list's walk, which holds it) */
bool mod_simpsons_camera_idle(void)
{
	const uint8_t *data = entry_of(g_cam.entry);

	return g_cam.on && g_end.state == STAGE_PLAY && data != NULL && data[MOD_CAMERA_ENTRY - 1u] != 0u && !g_cam.held_x
		&& !g_cam.held_y && g_cam.moved_x == 0 && g_cam.moved_y == 0;
}

static bool all_idle(void)
{
	for (unsigned seat = 0; seat < SEATS; seat++)
	{
		const uint32_t object = SEAT_OBJECT(seat);

		if (in_play(seat) && (OBJECT(object)->routine != 0u || OBJECT(object)->height_whole != OBJECT(object)->floor_height))
			return false;
	}
	return true;
}

/* the stage won: its boss gone (or, with none, at its end with nobody about) */
void mod_simpsons_stage_won(void)
{
	if (!g_cam.on || g_end.state != STAGE_PLAY)
		return;
	g_end.state = STAGE_OVER;
	g_end.frames = 0;
	mod_springfield_clear_enemies();
	if (log_on())
		fprintf(stderr, "simpsons stage: frame %llu the stage is over: its enemies cleared, the players stopped\n",
			(unsigned long long)tmnt_board.frame);
}

/* its closing scene is over */
void mod_simpsons_stage_closed(void)
{
	if (mod_bonus_after_stage())    /* (the bonus stage after it first: objects/mod_goon.c, the bonus stages) */
		return;
	g_end.state = STAGE_DONE;
	if (log_on())
		fprintf(stderr, "simpsons stage: frame %llu its closing scene is over: the stage ends\n", (unsigned long long)tmnt_board.frame);
}

bool mod_simpsons_stage_done(void)
{
	return g_end.state == STAGE_DONE;
}

/* the players' controls are cut from the stage's end on, or from when its boss asks (Krustyland's, before it falls
   beaten: that game's players_stop_request), and whether they all stand still then (players_all_idle) */
bool mod_simpsons_controls_cut(void)
{
	return g_cam.on && mod_springfield() && (g_end.state != STAGE_PLAY || g_end.stop);
}

void mod_simpsons_players_stop(void)
{
	g_end.stop = true;
}

/* (the game is over after that game's last stage and its ending: scenes/game.c, area_exit_next_area) */
static bool g_game_ended;

void mod_simpsons_game_ends(void)
{
	g_game_ended = true;
	if (log_on())
		fprintf(stderr, "simpsons stage: frame %llu the game is over after its last stage: GAME OVER, then the ranking\n",
			(unsigned long long)tmnt_board.frame);
}

/* That game's GAME OVER on its stages (its game/game_over.c: game_over_start, game_over_show, game_over_wait), in the
   turtle game's GAME OVER's place (scenes/continue.c): its letters across the screen, their colour pulsing (the
   runtime draws them: mod_game_over_show), the stage and the sprites darkened by half in 8 steps over 128 frames, 384 frames in all, of which
   the turtle game's own count is the last 240. With 1 it starts; with -1, each frame of the wait, it says whether
   its own first 144 frames are still running; with 0 it is taken away (objects/mod_goon.c, mod_music_frame, once
   the game has left its GAME OVER), and after that game's ending the turtle game's stage is the next game's again. */
int mod_simpsons_game_over(int on)
{
	static unsigned frames;

	if (on > 0)
	{
		frames = 0u;
		mod_game_over_show(1);
		if (log_on())
			fprintf(stderr, "simpsons stage: frame %llu its GAME OVER\n", (unsigned long long)tmnt_board.frame);
		return 1;
	}
	if (on == 0)
	{
		if (mod_game_over_frames() >= 0)
		{
			mod_game_over_show(0);
			mod_stage_fade(0);
		}
		if (g_game_ended)
		{
			g_game_ended = false;
			mod_stage_choose(0u);
			mod_simpsons_stage_idle();
		}
		return 0;
	}
	if (mod_game_over_frames() < 0)
		return 0;
	frames++;
	mod_stage_fade((int)(frames < 0x80u ? frames / 8u : 16u));     /* (8 steps of 2 of its 31: the fade's 16 of 8 of 255) */
	return frames < 0x180u - 0xF0u;
}

/* (... and theirs again: the power plant's scene between its bosses is over) */
void mod_simpsons_players_go(void)
{
	g_end.stop = false;
}

bool mod_simpsons_players_idle(void)
{
	return all_idle();
}

/* each frame of the stage, after its list: whether it is won (with no boss), and its end's steps */
void mod_simpsons_stage_end(bool has_boss)
{
	const mod_stage_view *view = mod_stage();
	const uint8_t *camera = camera_block();

	if (!g_cam.on || !view || !camera)
		return;
	if (g_end.state == STAGE_PLAY && !has_boss && (g_cam.entry + 1u >= camera[CAM_ENTRIES]
			|| (mod_cemetery() && !mod_simpsons_riding() && mod_simpsons_camera_x() >= mod_simpsons_camera_most() - 8))
		&& g_list.next >= (unsigned)view->spawn_count && g_list.waiting == 0u && g_list.event == NO_EVENT
		&& mod_springfield_enemies() == 0u)
		mod_simpsons_stage_won();
	g_end.frames++;
	if (g_end.state == STAGE_OVER && (all_idle() || g_end.frames >= IDLE_AT_MOST))
	{
		g_end.state = STAGE_CLOSING;
		if (log_on())
			fprintf(stderr, "simpsons stage: frame %llu the players stand still: its closing scene\n", (unsigned long long)tmnt_board.frame);
		if (!mod_springfield_closing_start())
			mod_simpsons_stage_closed();
	}
}

/* ---- its raised floors ----

   That game's floor has heights (players/motion.c, player_floor_against_height): a player moves onto a cell of the
   floor only if it is no higher than the player is (from below, only by jumping onto it), and there its floor is
   that cell's: it stands on it, or falls to it from higher up. Here, after the turtle game has moved and collided a
   player (objects/turtles.c, turtle_run_all), the cell it is now over is checked against how high it was before
   this frame: a wall, or a floor higher than that, and its move is undone (with any climb the turtle game made);
   else its floor is that cell's (the jump comes down onto it; one that walks off a raised floor falls). The floor
   map has the raised floors where they are seen (objects/mod_goon.c, mod_springfield_floor), so that standing on
   one the turtle game finds its floor under it. */

/* that game's cell under a place on the screen (a player's x and y): FF a wall, else the floor's height in eights */
static int cell_at(int32_t x, int32_t y)
{
	const int layer = (int)(LAYER(LAYER_B)->x >> 8);
	const int place = ((int)(x >> 8) - 0x60 + layer) & ~7;
	const unsigned feet = (unsigned)(y >> 8) & 0xFFu;
	const int row = (int)((((0u - feet - LAYER(LAYER_B)->y_pixel) & 0xFFu) & 0xF8u) >> 3) - 16;
	const int floor = row < 0 ? 0xFF : mod_stage_floor((place - 26) / 8, row);

	return floor < 0 ? 0 : floor;
}

/* an enemy's place as a player's (its x and y on the screen, in 256ths: the turtle game puts an enemy at the spawns'
   scroll plus its place less 1A0 across and 100 in depth, objects/spawns.c) */
static int enemy_cell(uint32_t object)
{
	return cell_at((int32_t)(OBJECT(object)->x - (spawn_x & ~0xFFu)) + (0x1A0 << 8),
		(int32_t)(OBJECT(object)->y - (spawn_y & ~0xFFu)) + (0x100 << 8));
}

/* the floor's cell under an enemy or a thing of the stage's (FF a wall, else its height in eights; -1 with no stage
   engine) */
int mod_simpsons_floor_under(uint32_t object)
{
	return g_cam.on && mod_springfield() ? enemy_cell(object) : -1;
}

/* Springfield Butte's enemies' contacts from its floor, in place of the turtle game's floor map's (where a raised
   floor's foot is a wall): only its walls stop them, 8 ahead of them across and 4 in depth (8 to the right, 10 to
   the left, 2 behind, 4 in front); its ledges they step up and down (mod_simpsons_lift) */
void mod_simpsons_enemy_contacts(uint32_t object)
{
	static const struct { int dx, dy; uint8_t bit; } k_sides[4] = { { 8, 0, 8u }, { -8, 0, 0x10u }, { 0, 4, 2u }, { 0, -4, 4u } };
	const uint32_t x = OBJECT(object)->x, y = OBJECT(object)->y;

	if (!g_cam.on || !mod_springfield())
		return;
	OBJECT(object)->contacts &= (uint8_t)~0x1Eu;
	for (unsigned side = 0; side < 4u; side++)
	{
		OBJECT(object)->x = x + (uint32_t)(k_sides[side].dx << 8);
		OBJECT(object)->y = y + (uint32_t)(k_sides[side].dy << 8);
		if (enemy_cell(object) == 0xFF)
			OBJECT(object)->contacts |= k_sides[side].bit;
	}
	OBJECT(object)->x = x;
	OBJECT(object)->y = y;
}

/* (a player's or an enemy's) */
static int place_cell(uint32_t object, bool enemy)
{
	return enemy ? enemy_cell(object) : cell_at((int32_t)OBJECT(object)->x, (int32_t)OBJECT(object)->y);
}

/* An enemy put on the stage stands on its floor, as that game's do: on a raised floor (Springfield Butte's strip
   across its river) as high as it is; put where the floor is a wall (the river), at the nearest floor of its column
   in depth, the nearer of in front and behind */
static void stand(uint32_t object, bool enemy)
{
	int cell;

	if (!g_cam.on || !mod_springfield())
		return;
	cell = place_cell(object, enemy);
	for (int step = 1; cell == 0xFF && step <= 16; step++)
		for (int way = -1; way <= 1; way += 2)
		{
			const uint32_t y = OBJECT(object)->y;
			int there;

			OBJECT(object)->y = (uint32_t)((int32_t)y + way * step * (8 << 8));
			there = place_cell(object, enemy);
			if (there == 0xFF)
				OBJECT(object)->y = y;
			else
			{
				cell = there;
				break;
			}
		}
	if (cell == 0xFF || cell == 0)
		return;
	OBJECT(object)->height = (uint16_t)((8 * cell) << 8);
	OBJECT(object)->floor_height = (uint8_t)(8 * cell);
}

void mod_simpsons_stand(uint32_t object)
{
	stand(object, true);
}

/* Each frame, an enemy on Springfield Butte's floor (objects/mod_goon.c, butte_floor), which the turtle game's floor
   map does not keep it on: one standing that comes over a ledge's other floor jumps onto it or hops down to it, as
   that game's enemies climb and hop (enemies/enemy_climbing.c: up at its climb_speeds by the steps, 8 pixels each,
   it climbs; a hop down at 6 a frame; under a gravity of 0x60, falling at most 8 a frame); one over a raised floor
   that stood on it (the turtle game's knock down lands a thing at 0) or is as high as it (put there, or come down
   onto it) stands on it; one inside a wall (the river, thrown there) steps out onto the nearest floor. 'on': whether
   its object is in use (else what it stood on is forgotten). */
void mod_simpsons_lift(uint32_t object, bool on)
{
	static const uint8_t k_climb_speeds[16] = { 0x00, 0x90, 0x7A, 0x7C, 0x7E, 0x80, 0x82, 0x84, 0x86, 0x88, 0x8A, 0x8C,
		0x8E, 0x90, 0x92, 0x94 };
	static struct { uint8_t stood, target, last; bool hopping; int16_t speed; } k[64];
	const unsigned n = ((object - OBJECT_ADDRESS(0)) / 0x50u) & 63u;
	int cell;

	if (!on || !g_cam.on || !mod_springfield())
	{
		k[n].stood = 0u;
		k[n].hopping = false;
		return;
	}
	if (k[n].hopping && OBJECT(object)->height_whole == k[n].last)         /* (its jump or hop: an arc to its floor) */
	{
		int height = (int)OBJECT(object)->height + k[n].speed;

		k[n].speed = (int16_t)(k[n].speed - 0x60 < -0x800 ? -0x800 : k[n].speed - 0x60);
		if (k[n].speed < 0 && height <= (int)k[n].target << 8)
		{
			height = (int)k[n].target << 8;
			k[n].hopping = false;
		}
		OBJECT(object)->height = (uint16_t)(height > 0 ? height : 0);
		OBJECT(object)->floor_height = OBJECT(object)->height_whole;
		k[n].last = OBJECT(object)->height_whole;
		k[n].stood = OBJECT(object)->floor_height;
		return;
	}
	k[n].hopping = false;
	cell = enemy_cell(object);
	if (cell == 0xFF)
	{
		if (OBJECT(object)->height_whole == OBJECT(object)->floor_height)
			stand(object, true);
	}
	else if (OBJECT(object)->floor_height < 8 * cell && (k[n].stood >= 8 * cell || OBJECT(object)->height_whole >= 8 * cell))
	{
		OBJECT(object)->floor_height = (uint8_t)(8 * cell);
		if (OBJECT(object)->height_whole < OBJECT(object)->floor_height)
			OBJECT(object)->height = (uint16_t)(OBJECT(object)->floor_height << 8);
	}
	else if (OBJECT(object)->floor_height != 8 * cell && OBJECT(object)->height_whole == OBJECT(object)->floor_height)
	{
		const int steps = cell - OBJECT(object)->floor_height / 8;

		k[n].speed = (int16_t)(steps > 0 ? k_climb_speeds[steps < 15 ? steps : 15] << 4 : 0x600);
		k[n].target = (uint8_t)(8 * cell);
		k[n].hopping = true;
		k[n].last = OBJECT(object)->height_whole;
	}
	k[n].stood = OBJECT(object)->floor_height;
}

/* Before the turtle game collides a player with the floor map (which, as that game's does not, finds its walls in
   the cells beside its floor's, whether it is up in the air or not): the bases of the raised floors it is as high as
   are open to it, so that a jump carries it over them; after, walls again (mod_simpsons_floor_rule). */
void mod_simpsons_floor_before(uint32_t object)
{
	const unsigned seat = seat_of(object) & 7u;

	if (!g_cam.on || !mod_springfield())
		return;
	g_cam.step_x[seat] = (int32_t)OBJECT(object)->x;
	g_cam.step_y[seat] = (int32_t)OBJECT(object)->y;
	g_cam.step_floor[seat] = OBJECT(object)->floor_height;
	g_cam.step_height[seat] = OBJECT(object)->height;
	g_cam.no_floor[seat] = false;
	if (OBJECT(object)->height_whole != 0u)
		mod_springfield_bases(OBJECT(object)->height_whole);
}

/* The turtle game's floor map, finding no floor 20 rows up or down from a step a player takes onto a cell of a
   level up or down (objects/turtles.c, turtle_raise_floor and turtle_lower_floor), puts the player at a place of its
   own, C0 across and 20 deep, which on that game's stages is always floor. On the other game's, it can be behind
   the scenery for good (Moe's Tavern's bar, from its pool table), and the camera waits there for that player: so
   there the step is not taken, and the floor rule below takes the move as it takes one into a wall. */
void mod_simpsons_no_floor(uint32_t object)
{
	if (g_cam.on && mod_springfield() && is_seat_object(object))
		g_cam.no_floor[seat_of(object) & 7u] = true;
}

void mod_simpsons_floor_rule(uint32_t object)
{
	const unsigned seat = seat_of(object) & 7u;
	int32_t before_x, before_y;
	int now, was, below;

	if (!g_cam.on || !mod_springfield())
		return;
	if (g_cam.no_floor[seat])       /* (the turtle game's place for one it found no floor for: where it stepped) */
	{
		g_cam.no_floor[seat] = false;
		OBJECT(object)->x = (uint32_t)g_cam.step_x[seat];
		OBJECT(object)->y = (uint32_t)g_cam.step_y[seat];
		OBJECT(object)->floor_height = g_cam.step_floor[seat];
		OBJECT(object)->height = g_cam.step_height[seat];
		OBJECT(object)->contacts = OBJECT(object)->height_whole == OBJECT(object)->floor_height ? 1u : 0x80u;
	}
	if (OBJECT(object)->height_whole != 0u || g_cam.player_height[seat] != 0u)
		mod_springfield_bases(0u);
	if (!in_play(seat))
		return;
	/* (its place before this frame, as the camera's move has moved it since) */
	before_x = g_cam.player_x[seat] - g_cam.moved_x;
	before_y = g_cam.player_y[seat] + g_cam.moved_y;
	now = cell_at((int32_t)OBJECT(object)->x, (int32_t)OBJECT(object)->y);
	was = cell_at(before_x, before_y);
	below = g_cam.player_height[seat] >> 8;         /* (how high it was) */
	/* (Springfield Butte's, for now: lower than the floor it was on, the turtle game's knock down landing it at 0, it
	   is on that floor still) */
	if (mod_raised_floors() && was != 0xFF && 8 * was > below)
		below = 8 * was;
	if (mod_raised_floors() && (now == 0xFF || 8 * now > below) && !(was == 0xFF || 8 * was > below))
	{
		/* (as that game's player_check_motion: the move across alone, else the move up or down alone, so that one
		   walking against a wall at a slant slides along it; for now on Springfield Butte, whose ledges and river
		   banks are walls at a slant) */
		const int across = cell_at((int32_t)OBJECT(object)->x, before_y), along = cell_at(before_x, (int32_t)OBJECT(object)->y);
		const unsigned stick = PLAYER_INPUT(turtle_inputs_ADDRESS + (seat >= 4u ? SEAT_BANK : 0u) + (seat & 3u))->bits & 0xFu;

		/* (up or down only as the stick pushes it: not the turtle game's own nudge off a wall, which is in depth) */
		if ((int32_t)OBJECT(object)->x != before_x && across != 0xFF && 8 * across <= below)
		{
			OBJECT(object)->contacts |= (uint8_t)((int32_t)OBJECT(object)->y > before_y ? 2u : 4u);
			OBJECT(object)->y = (uint32_t)before_y;
			now = across;
		}
		else if ((int32_t)OBJECT(object)->y != before_y && (stick & 0xCu) != 0u && along != 0xFF && 8 * along <= below)
		{
			OBJECT(object)->contacts |= (uint8_t)((int32_t)OBJECT(object)->x > before_x ? 8u : 0x10u);
			OBJECT(object)->x = (uint32_t)before_x;
			now = along;
		}
	}
	if (now == 0xFF || 8 * now > below)
	{
		if (was == 0xFF || 8 * was > below)     /* (where it was is no better: as it is; inside a wall, where the
		                                           screen's side has pushed it, out onto the nearest floor) */
		{
			if (mod_raised_floors() && was == 0xFF && now == 0xFF && !mod_simpsons_controls_cut() && OBJECT(object)->height_whole == OBJECT(object)->floor_height)
			{
				stand(object, false);
				OBJECT(object)->floor_height = (uint8_t)(OBJECT(object)->height >> 8);
			}
			return;
		}
		/* (the wall it walked into, as the turtle game's contacts have one: 8 to the right, 10 to the left, 2 behind,
		   4 in front; one standing still stands on its floor, not off a ledge, which the turtle game takes a cell
		   of no floor beside it for, so it can jump) */
		const uint8_t wall = (uint8_t)(((int32_t)OBJECT(object)->x > before_x ? 8u : (int32_t)OBJECT(object)->x < before_x ? 0x10u : 0u)
			| ((int32_t)OBJECT(object)->y > before_y ? 2u : (int32_t)OBJECT(object)->y < before_y ? 4u : 0u));

		OBJECT(object)->x = (uint32_t)before_x;
		OBJECT(object)->y = (uint32_t)before_y;
		if (OBJECT(object)->floor_height != g_cam.player_floor[seat])   /* (the turtle game's climb or drop undone) */
		{
			OBJECT(object)->floor_height = g_cam.player_floor[seat];
			if (OBJECT(object)->height_whole > below)
				OBJECT(object)->height = g_cam.player_height[seat];
		}
		OBJECT(object)->contacts |= wall;
		if (OBJECT(object)->height_whole == OBJECT(object)->floor_height)
			OBJECT(object)->contacts = (uint8_t)((OBJECT(object)->contacts & ~0x80u) | 1u);
		now = was;
	}
	OBJECT(object)->floor_height = (uint8_t)(8 * now);
	if (OBJECT(object)->height_whole < OBJECT(object)->floor_height)      /* (come down onto it) */
	{
		OBJECT(object)->height = (uint16_t)(OBJECT(object)->floor_height << 8);
		OBJECT(object)->contacts |= 1u;
	}
	if (OBJECT(object)->floor_height != g_cam.player_floor[seat] && getenv("TMNT_STAGE_LOG"))
		fprintf(stderr, "simpsons stage: frame %llu player %u's floor %u -> %u (it is %u high)\n", (unsigned long long)tmnt_board.frame,
			seat, g_cam.player_floor[seat], OBJECT(object)->floor_height, OBJECT(object)->height_whole);
}
