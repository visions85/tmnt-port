/**
 *    Name:        mod_ranking.c
 *    Description: MOD: the ranking after a game that players 5 to 8 played in (scenes/ranking.c has the cabinet's
 *                 four): all eight players' scores into the table, their places, and the name entry for each of
 *                 them in the top ten, eight columns across the screen
 *
 *    license:BSD-3-Clause
 */
#include "game.h"

#include <string.h>

/* The game's ranking (scenes/ranking.c) is the four seats': their scores into the table of 99 (the top ten with
   initials), each player's column with his label, place, score and picture, and the top ten's initials entered with
   each player's stick and buttons. With players 5 to 8 in the game it is this one in its place, its steps the same
   (frame.c, run_game): the same table and rules (a score goes in above every one no higher, and each place that comes
   above another player's moves his down one), the same coloured rows behind, the same digits, letters and sounds, in
   eight columns of 40 pixels (the compact row's), each with the player's label, place, score, his character's
   picture at half its size (system/mod_select.c, mod_seat_pictures), and his initials; every player of the top ten
   enters his own at once with his own controls (players 5 to 8's in the second bank, system/mod_seats.c). */

#define FIXED_COLUMN    12u         /* the fixed layer's column at the screen's left edge */
#define COLUMN_STEP     5u          /* tiles a seat's column */
#define PLACE_ROW       5u
#define SCORE_ROW       8u
#define PICTURE_MIDDLE  120         /* the pictures' middles, pixels down the screen */
#define INITIALS_ROW    21u
#define TABLE_ENTRIES   99u         /* the table's scores, ranking_scores(0) the best */
#define NAMED_ENTRIES   10u         /* the first ten with initials, 4 bytes each */
#define ENTRY_TIME      0x5DCu      /* the name entry's frames (as ranking_choose_entry's) */
#define SHOWN_TIME      0x1E0u      /* the ranking's when nobody is in the top ten */
#define LETTER_FRAMES   8u          /* a letter's step, as enter_initials (frame_count & 7) */

static uint8_t g_played;            /* the seats that played in this game */
static uint8_t g_place[SEATS];      /* each seat's place, 1 to 99; 0 none */
static uint8_t g_entered[SEATS];    /* the initials a seat has entered, 0 to 3 */
static uint8_t g_entering;          /* the seats in the top ten, entering their initials */
static uint8_t g_held;              /* the seats whose button was held at the last step */
static uint8_t g_seen[SEATS];       /* each seat's controls since the last step */

/* each frame of a game (frame.c, run_game): the seats in play noted; a new game, none */
void mod_ranking_frame(void)
{
	if (scene == 0u)
		g_played = 0u;
	else if (scene != 8u)
		g_played |= players_in_play;
}

/* the game over, back to the attract (scenes/ranking.c, back_to_attract) */
void mod_ranking_reset(void)
{
	g_played = 0u;
	mod_set_ranking_labels(0);
}

/* whether this ranking is the eight seats' */
bool mod_ranking_eight(void)
{
	return (g_played & 0xF0u) != 0u;
}

static uint32_t cell(unsigned row, unsigned column)
{
	return TILE_RAM + 2u * (row * 64u + column);
}

static unsigned column_of(unsigned seat)
{
	return FIXED_COLUMN + COLUMN_STEP * seat;
}

static uint8_t controls_of(unsigned seat)
{
	return RAM8(player_inputs_ADDRESS + (seat >= 4u ? SEAT_BANK : 0u) + (seat & 3u));
}

/* ---- the scores into the table ---- */

static void initials_copy(unsigned to, unsigned from)
{
	for (unsigned at = 0; at < 4u; at++)
		ranking_initials(4u * to + at) = ranking_initials(4u * from + at);
}

static void rank_eight(void)
{
	for (unsigned seat = 0; seat < SEATS; seat++)
		g_place[seat] = 0u;
	for (unsigned n = SEATS; n-- > 0u;)    /* (as the game, the last seat first) */
	{
		const uint16_t score = PLAYER(SEAT_RECORD(n))->score;
		unsigned at = 0;

		if (!(g_played & (1u << n)))
			continue;
		while (at < TABLE_ENTRIES && ranking_scores(at) > score)
			at++;
		if (at == TABLE_ENTRIES)
			continue;    /* (lower than all of them) */
		for (unsigned k = TABLE_ENTRIES - 1u; k > at; k--)
			ranking_scores(k) = ranking_scores(k - 1u);
		ranking_scores(at) = score;
		if (at < NAMED_ENTRIES)
		{
			for (unsigned k = NAMED_ENTRIES - 1u; k > at; k--)
				initials_copy(k, k - 1u);
			ranking_initials(4u * at) = 'A';
			ranking_initials(4u * at + 1u) = 'A';
			ranking_initials(4u * at + 2u) = 'A';
			ranking_initials(4u * at + 3u) = 0u;
		}
		for (unsigned other = 0; other < SEATS; other++)
			if (g_place[other] > at)
				g_place[other] = g_place[other] < TABLE_ENTRIES ? (uint8_t)(g_place[other] + 1u) : 0u;
		g_place[n] = (uint8_t)(at + 1u);
	}
	for (unsigned seat = 0; seat < 4u; seat++)
		ranking_places(seat) = 0u;    /* (the game's four: none, this ranking's are its own) */
}

/* ---- the screen ---- */

/* a place in the big digits with its ending (draw_ranking_place's tiles) */
static void place_at(unsigned row, unsigned column, unsigned place)
{
	const unsigned ending = 2u * ((place % 100u >= 11u && place % 100u <= 13u) || place % 10u == 0u || place % 10u > 3u
		? 3u : place % 10u - 1u);
	const unsigned tens = place / 10u, units = place % 10u;
	unsigned at = column;

	if (tens)
	{
		io_write8(cell(row, at), 0u);
		io_write8(cell(row, at) + 1u, big_font_tiles_table[2u * tens]);
		io_write8(cell(row + 1u, at), 0u);
		io_write8(cell(row + 1u, at) + 1u, big_font_tiles_table[2u * tens + 1u]);
		at++;
	}
	io_write8(cell(row, at), 0u);
	io_write8(cell(row, at) + 1u, big_font_tiles_table[2u * units]);
	io_write8(cell(row + 1u, at), 0u);
	io_write8(cell(row + 1u, at) + 1u, big_font_tiles_table[2u * units + 1u]);
	io_write8(cell(row + 1u, at + 1u), 0u);
	io_write8(cell(row + 1u, at + 1u) + 1u, ranking_place_tiles_1[ending]);
	io_write8(cell(row + 1u, at + 2u), 0u);
	io_write8(cell(row + 1u, at + 2u) + 1u, ranking_place_tiles_2[ending]);
}

/* a seat's three initials, the one being entered in the game's highlight (draw_initials) */
static void initials_at(unsigned seat)
{
	const unsigned entry = g_place[seat] - 1u;

	for (unsigned letter = 0; letter < 3u; letter++)
		draw_initial((g_entering & (1u << seat)) && g_entered[seat] == letter ? 0xA0u : 0u,
			ranking_initials(4u * entry + letter), cell(INITIALS_ROW, column_of(seat) + 1u + letter));    /* (side by
			side in the middle of the column, not a cell apart as in the game's wider ones) */
}

static void pictures(void)
{
	uint32_t shown = 0;

	for (unsigned seat = 0; seat < SEATS; seat++)
		if (g_place[seat])
			shown |= 1u << seat;
	mod_seat_pictures(shown, 20, 40, PICTURE_MIDDLE);
}

static void show_eight(void)
{
	(void)draw_ranking_background();
	for (unsigned seat = 0; seat < SEATS; seat++)
	{
		const unsigned column = column_of(seat);
		if (!(g_played & (1u << seat)))
			continue;
		draw_score_digits(cell(SCORE_ROW, column), SEAT_RECORD(seat) + 4u);    /* (the record's score, its +4) */
		if (!g_place[seat])
			continue;
		place_at(PLACE_ROW, column, g_place[seat]);
		if (g_place[seat] <= NAMED_ENTRIES)
			initials_at(seat);
	}
	pictures();
	mod_set_ranking_labels(g_played);    /* (their labels, 1P to 8P in their colours: the video's) */
}

/* ---- the name entry ---- */

static void entry_over(uint16_t time, uint8_t step, bool named)
{
	uint8_t sound = 0xFEu;

	queue_sound(sound);
	if (named)
		name_entered = 1u;    /* (BEST 10 PLAYERS after it, leave_ranking) */
	ranking_time = time;
	scene_step = step;
}

static void enter_eight(void)
{
	const uint16_t time = ranking_time;
	unsigned done = 0;

	for (unsigned seat = 0; seat < SEATS; seat++)
		g_seen[seat] |= controls_of(seat);
	ranking_time = (uint16_t)(time - 1u);
	if (time == 1u)
	{
		entry_over(0x3Cu, 7u, true);
		return;
	}
	pictures();
	if ((frame_count & (LETTER_FRAMES - 1u)) != 0u)
		return;
	for (unsigned seat = 0; seat < SEATS; seat++)
	{
		const uint8_t controls = g_seen[seat], buttons = controls & 0x30u;
		const unsigned entry = g_place[seat] - 1u;

		g_seen[seat] = 0u;
		if (!(g_entering & (1u << seat)) || g_entered[seat] >= 3u)
		{
			done++;
			continue;
		}
		if (buttons && !(g_held & (1u << seat)))
		{
			g_entered[seat]++;
			queue_sound_d0(0x1Du);    /* (a letter taken) */
		}
		else if (controls & 3u)
		{
			const unsigned at = 4u * entry + g_entered[seat];
			const uint8_t letter = (uint8_t)(ranking_initials(at) - 0x40u);

			ranking_initials(at) = (uint8_t)((((controls & 1u) ? letter - 1u : letter + 1u) & 0x1Fu) + 0x40u);
			queue_sound_d0(1u);
		}
		g_held = (uint8_t)((g_held & ~(1u << seat)) | (buttons ? 1u << seat : 0u));
		initials_at(seat);
		if (g_entered[seat] >= 3u)
			done++;
	}
	if (done == SEATS)
		entry_over(0x78u, 6u, true);
}

/* ---- the scene ---- */

void mod_scene_ranking(void)
{
	switch (scene_step)
	{
	case 0:
		ranking_setup();    /* (the game's: the layers and the screen cleared, its scroll) */
		return;
	case 1:
		rank_eight();
		scene_step++;
		return;
	case 2:
		show_eight();
		scene_step++;
		return;
	case 3:
	{
		uint8_t sound = 0x71u;
		bool ranked = false;

		g_entering = 0u;
		for (unsigned seat = 0; seat < SEATS; seat++)
		{
			ranked = ranked || g_place[seat] != 0u;
			g_entered[seat] = 3u;
			if (g_place[seat] && g_place[seat] <= NAMED_ENTRIES)
			{
				g_entering |= (uint8_t)(1u << seat);
				g_entered[seat] = 0u;
			}
			g_seen[seat] = 0u;
		}
		if (!ranked)
		{
			back_to_attract();
			return;
		}
		queue_sound(sound);
		g_held = 0xFFu;    /* (a button held from the play is no letter) */
		show_eight();
		ranking_time = g_entering ? ENTRY_TIME : SHOWN_TIME;
		scene_step = g_entering ? 5u : 4u;
		return;
	}
	case 4:    /* (nobody in the top ten: the ranking a while, or a button) */
	{
		const uint16_t time = ranking_time;
		uint8_t buttons = 0;

		pictures();
		for (unsigned seat = 0; seat < SEATS; seat++)
			buttons |= controls_of(seat);
		ranking_time = (uint16_t)(time - 1u);
		if (time == 1u || (buttons & 0x30u))
			entry_over(0x3Cu, 7u, false);
		return;
	}
	case 5:
		enter_eight();
		return;
	case 6:
		pictures();
		ranking_entry_done();
		break;
	case 7:
		pictures();
		ranking_end_wait();
		break;
	}
	if (game_state != 2u)
		mod_set_ranking_labels(0);    /* (left for BEST 10 PLAYERS or the attract: the labels off) */
}
