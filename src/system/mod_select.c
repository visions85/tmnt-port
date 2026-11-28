/**
 *    Name:        system/mod_select.c
 *    Description: MOD: the choice of a character. A player who has a credit and is not in play picks one of the
 *                 eight with left and right before he presses a button to come in; its name shows under his box
 */
#include "game.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NAME_LENGTH 9
#define NAME_ROW    7u          /* the fixed layer's row under the boxes' PRESS START (the screen starts at row 2) */
#define BOX_COLUMN  15u         /* the first box's column (the screen starts at column 13), a box every 9 */
#define TEXT_SPACE  0x10u       /* the fixed layer's font: a character less 0x30, '@' a space */
#define INPUT_LEFT  0x01u
#define INPUT_RIGHT 0x02u

static const char k_names[8][NAME_LENGTH + 1] = {
	"LEONARDO", "MICHAEL", "DONATELLO", "RAPHAEL", "LISA", "BART", "MARGE", "HOMER",
};

static bool g_plain;                    /* the pictures drawn are the four turtles', whatever the players chose */
static uint8_t g_pictures;              /* the seats whose picture shows */
static uint32_t g_picture_flags;        /* how they were drawn: bit 7 the ranking's places, bit 6 in black */
static void mod_best_players_hidden(void);
static void mod_title_check(void);
static bool g_title_shown;               /* the title's heads are in their sprites */
static uint64_t g_title_frame;          /* the frame the title last drew them */
static uint8_t g_shown[SEATS];          /* the name under a player's box, plus one; 0 when there is none */
static uint64_t g_frame = ~(uint64_t)0;

/* The choice of a game, before a game starts: a player who waits to come in picks with up and down between the
   turtle game's own stages and the other game's, from its first (runtime/src/mod_stage.c); GAME and its name show
   under the boxes' names, in the middle of the screen, while nobody is in play. Once a game is on, it is that
   game's. */
#define STAGE_ROW       (NAME_ROW + 2u)
#define STAGE_COLUMN    23u             /* (the screen is 40 columns from column 13: 20 in the middle of it) */
#define STAGE_LENGTH    20u
#define EIGHT_NAME_ROW  17u             /* with eight pictures: the names' two rows under them, then the stage's */
#define EIGHT_STAGE_ROW 20u
#define INPUT_UP        0x04u
#define INPUT_DOWN      0x08u

static const char k_stages[2][STAGE_LENGTH + 1] = { "GAME  TURTLES", "GAME  SIMPSONS" };     /* (the turtle game's
	                                               letters: without the other game's font) */
static uint8_t g_stage_shown;           /* the stage's name is on the screen, plus one */

static bool g_eight;                    /* the choice's screen laid out for eight (its pictures, names and stage) */
static bool g_fixed;                    /* the characters and the stage chosen before (the console version's menus) */

/* the console version (console/console.c): its choice and OPTIONS > MOD choose the characters and the stage, not
   those who wait on the coin's screen */
void mod_select_fixed(bool fixed)
{
	g_fixed = fixed;
}
static void eight_layout(void);
static void eight_names(void);
static void eight_pictures(void);

/* TMNT Arcade's attract (not the console version's, whose menu has its own: console/menu.c and console.c): with the
   other game chosen, that game's own attract shows in this one's place, its picture and its sound
   (runtime/src/mod_attract.c), this one's going on underneath; left or right on a player's stick, while the attract
   shows and nobody has a credit, switches between the two games (and so between the two attracts), as up and down
   on the coin's screen do */
static uint8_t seat_pressed(unsigned seat);
#define ATTRACT_STATE           1u
#define COIN_SCREEN_STEP        1u
static void arcade_attract(void)
{
	const bool attract = !g_fixed && game_state == ATTRACT_STATE && game_step != COIN_SCREEN_STEP && new_credit == 0u
		&& mod_stage_choices() > 1u;

	if (attract)
	{
		bool switched = false;

		for (unsigned seat = 0; seat < SEATS; seat++)
			switched = switched || (seat_pressed(seat) & (INPUT_LEFT | INPUT_RIGHT)) != 0u;
		if (switched)
			mod_stage_choose(mod_stage_of_choice(1u - mod_choice_of_stage(mod_stage_chosen())));
	}
	if (!g_fixed)
		mod_attract_want(attract && mod_choice_of_stage(mod_stage_chosen()) == 1u);
}

/* (the other game's name in its own font, after GAME: runtime/src/mod_hud.c, mod_text_line) */
static const char *const k_stage_titles[2] = { NULL, "SIMPSONS" };
#define STAGE_LABEL     "GAME  "

/* the game chosen, centred in its 20 cells: the turtle game's letters, or, for the other game ('title') when that
   game's font is there, GAME in the turtle game's and its name in that game's over cells left blank; none, the cells
   blank */
static void draw_stage(const char *name, const char *title)
{
	/* (with eight pictures, under their names: see eight_layout) */
	const unsigned row = g_eight ? EIGHT_STAGE_ROW : STAGE_ROW;
	const bool own_font = title && mod_hud() && mod_hud()->font;
	char line[STAGE_LENGTH + 1];
	uint32_t place = TILE_RAM + 2u * (row * 64u + STAGE_COLUMN);
	size_t length, before;

	if (own_font)           /* (the label, and blanks where the name goes) */
		snprintf(line, sizeof(line), "%s%*s", STAGE_LABEL, (int)strlen(title), "");
	else
		snprintf(line, sizeof(line), "%s", name ? name : "");
	length = strlen(line);
	before = (STAGE_LENGTH - length) / 2u;
	for (size_t at = 0; at < STAGE_LENGTH; at++, place += 2u)
	{
		const char character = at >= before && at < before + length ? line[at - before] : ' ';

		io_write8(place, 0u);
		io_write8(place + 1u, character == ' ' ? TEXT_SPACE : (uint8_t)(character - 0x30));
	}
	mod_text_line(STAGE_ROW, 0u, NULL, 0u);
	mod_text_line(EIGHT_STAGE_ROW, 0u, NULL, 0u);
	if (own_font)
		mod_text_line(row, STAGE_COLUMN + (unsigned)before + (unsigned)strlen(STAGE_LABEL), title, 0u);
}

/* a seat's controls this frame and the frame before (players 5 to 8's in the second bank: system/mod_seats.c) */
static uint8_t seat_inputs(unsigned seat)
{
	return RAM8(player_inputs_ADDRESS + SEAT_BANK_OF(seat) + (seat & 3u));
}

static uint8_t seat_pressed(unsigned seat)
{
	return seat_inputs(seat) & (uint8_t)~RAM8(player_inputs_last_frame_ADDRESS + SEAT_BANK_OF(seat) + (seat & 3u));
}

/* whether another seat than this one has the character: in play, or waiting with lives (each one once) */
static bool taken(unsigned seat, unsigned character)
{
	for (unsigned other = 0; other < SEATS; other++)
		if (other != seat && mod_player_character[other] == character
			&& (PLAYER(SEAT_RECORD(other))->lives != 0u || (players_in_play & (1u << other)) != 0u))
			return true;
	return false;
}

static void draw_name(unsigned player, const char *name)
{
	if (g_eight)
		return;         /* (eight_names draws them, in its rows) */
	/* (players 5 to 8's under their boxes, the second row's: system/mod_seats.c) */
	uint32_t place = TILE_RAM + 2u * ((NAME_ROW + (player >= 4u ? 6u : 0u)) * 64u + BOX_COLUMN + 9u * (player & 3u));
	const size_t length = name ? strlen(name) : 0;
	const size_t before = (NAME_LENGTH - length) / 2u;

	for (size_t at = 0; at < NAME_LENGTH; at++, place += 2u)
	{
		const char character = at >= before && at < before + length ? name[at - before] : ' ';

		io_write8(place, 0u);
		io_write8(place + 1u, character == ' ' ? TEXT_SPACE : character == '.' ? TEXT_SPACE : (uint8_t)(character - 0x30));
	}
}

/* every frame, where the game looks for the players who come in: before it does */
/* ---- the other game's panels ---- */

/* Each frame, a seat whose character is the other game's has that game's panel in place of the turtle game's box
   (runtime/src/mod_hud.c draws it), showing what the turtle game knows of that player as that game shows it:
     in play       the character's portrait; the score's digits at the top right; the life gauge, 4 cells of 8 steps
                   of a life of 40 (a turtle's 10 bars are 4 of that life each), going toward the life a step every
                   3 frames, its colour pulsing (runtime/src/video.c); the lives in big digits;
     not in play   CONTINUE and the count while the continue's countdown runs, GAME OVER after it or for a while once
                   its lives run out, else PRESS START when its seat has lives bought, else INSERT COIN; and the score. */
static uint16_t hud_tile(const uint8_t *pair_list, unsigned number)
{
	return (uint16_t)(pair_list[2 * number] << 8 | pair_list[2 * number + 1]);
}

static void hud_picture(uint16_t *cells, const mod_hud_data *hud, unsigned picture, unsigned colour)
{
	const uint8_t *at = hud->picture[picture];
	const unsigned column = at[0], row = at[1], width = at[2], height = at[3];

	for (unsigned y = 0; y < height; y++)
		for (unsigned x = 0; x < width; x++)
			if (row + y < MOD_HUD_ROWS && column + x < MOD_HUD_COLUMNS)
				cells[(row + y) * MOD_HUD_COLUMNS + column + x] = (uint16_t)(hud_tile(at + 4, y * width + x) | colour << 12);
}

static void compact_boxes(void);
static uint8_t g_gauge[SEATS], g_gauge_wait[SEATS];     /* each seat's gauge as shown, in its 32 steps; frames until its next */

void mod_hud_frame(void)
{
	if (game_state == 2u && scene == 8u && mod_ranking_eight())
	{
		/* (the ranking of eight, system/mod_ranking.c: its own columns, no boxes, no panels) */
		mod_hud_compact(0, 0u, NULL);
		for (unsigned seat = 0; seat < SEATS; seat++)
			mod_hud_set(seat, 0, NULL);
		return;
	}
	mod_seat_boxes();        /* (players 5 to 8's boxes, under the four's: system/mod_seats.c) */
	static const uint8_t k_portraits[4] = { MOD_HUD_LISA, MOD_HUD_BART, MOD_HUD_MARGE, MOD_HUD_HOMER };
	const mod_hud_data *hud = mod_hud();

	for (unsigned seat = 0; seat < SEATS; seat++)
	{
		uint16_t cells[MOD_HUD_ROWS * MOD_HUD_COLUMNS];
		const uint32_t player = SEAT_RECORD(seat);      /* (players 5 to 8's in the second bank) */
		const bool playing = (players_in_play & (1u << seat)) != 0u;
		unsigned score = PLAYER(player)->score;

		/* (none on the ranking after a game, scenes/ranking.c: its boxes are the game's, with the scores and the places
		   it draws there, for the other game's characters too) */
		if (!hud || mod_player_character[seat] < 4u || (seat >= 4u && !mod_seats_second_row())
			|| (game_state == 2u && scene == 8u))
		{
			mod_hud_set(seat, 0, NULL);
			continue;
		}
		for (unsigned cell = 0; cell < MOD_HUD_ROWS * MOD_HUD_COLUMNS; cell++)
			cells[cell] = MOD_HUD_EMPTY;
		if (playing)
		{
			const unsigned bars = OBJECT(SEAT_OBJECT(seat))->health_bars;
			/* (with the Japanese set's LIFE OVER FULL its gauge of 120 of life, 95 steps in three bars of 32, each over
			   the last in another colour row: 3, then the panels' rows 4 and 5, which are that set's for them:
			   runtime/src/mod_hud.c) */
			const bool over = mod_japanese(MOD_SIMPSONS_JAPANESE_LIFE_OVER_FULL) != 0;
			const unsigned life = 4u * (bars < (over ? 30u : 10u) ? bars : (over ? 30u : 10u)), lives = PLAYER(player)->lives_low;
			unsigned row = 3u;

			hud_picture(cells, hud, MOD_HUD_FOOT, seat & 3u);
			hud_picture(cells, hud, k_portraits[mod_player_character[seat] & 3u], seat & 3u);
			/* (the gauge, as that game draws it: 32 steps, 31 for 40 of life and one, which it goes toward a step
			   every 3 frames; a cell is 8 of them, the gauge's colour row 3, whoever's) */
			const unsigned target = life ? (over ? 95u * life / 120u : 31u * life / 40u) + 1u : 0u;
			unsigned shown;

			if (g_gauge_wait[seat] != 0u)
				g_gauge_wait[seat]--;
			else if (g_gauge[seat] != target)
			{
				g_gauge[seat] = (uint8_t)(g_gauge[seat] < target ? g_gauge[seat] + 1u : g_gauge[seat] - 1u);
				g_gauge_wait[seat] = 2u;
			}
			shown = g_gauge[seat];
			if (over && shown > 32u)
			{
				shown -= 32u;
				row = 4u;
				if (shown > 32u)
				{
					shown -= 32u;
					row = 5u;
				}
			}
			for (unsigned cell = 0; cell < 4u; cell++, shown = shown > 8u ? shown - 8u : 0u)
			{
				const unsigned step = shown > 8u ? 8u : shown;

				cells[1 * MOD_HUD_COLUMNS + 3 + cell] = (uint16_t)(hud_tile(hud->steps, 2u * step) | row << 12);
				cells[2 * MOD_HUD_COLUMNS + 3 + cell] = (uint16_t)(hud_tile(hud->steps, 2u * step + 1u) | row << 12);
			}
			{
				/* (the lives, a binary-coded decimal: a blank for a single digit's tens) */
				const unsigned tens = (lives >> 4) & 15u, units = lives & 15u;
				const unsigned first = tens != 0u && tens < 10u ? tens : 10u, second = units < 10u ? units : 0u;

				cells[1 * MOD_HUD_COLUMNS + 7] = (uint16_t)(hud_tile(hud->big, 2u * first) | (seat & 3u) << 12);
				cells[2 * MOD_HUD_COLUMNS + 7] = (uint16_t)(hud_tile(hud->big, 2u * first + 1u) | (seat & 3u) << 12);
				cells[1 * MOD_HUD_COLUMNS + 8] = (uint16_t)(hud_tile(hud->big, 2u * second) | (seat & 3u) << 12);
				cells[2 * MOD_HUD_COLUMNS + 8] = (uint16_t)(hud_tile(hud->big, 2u * second + 1u) | (seat & 3u) << 12);
			}
		}
		else
		{
			/* (out of the game: while the turtle game's countdown to continue runs, when nobody plays, CONTINUE and
			   its count in big digits, as that game's panel shows its own countdown; at its end, and for a while
			   when its lives run out while others play on, GAME OVER, as there; else a coin in a seat's slot buys
			   that seat its lives, and then it can come in) */
			const bool counting = scene == 7u && scene_step == 1u;
			const bool over = (scene == 7u && scene_step == 2u) || (players_out_of_lives & (1u << seat)) != 0u;

			g_gauge[seat] = 0u;     /* (it fills up as the player comes in) */
			hud_picture(cells, hud, MOD_HUD_EMPTY_FOOT, seat & 3u);
			hud_picture(cells, hud, MOD_HUD_TAB, seat & 3u);
			if (counting)
			{
				const unsigned count = continue_count < 99u ? continue_count : 99u;
				const unsigned first = count >= 10u ? count / 10u : 10u, second = count % 10u;

				hud_picture(cells, hud, MOD_HUD_CONTINUE, seat & 3u);
				cells[1 * MOD_HUD_COLUMNS + 7] = (uint16_t)(hud_tile(hud->big, 2u * first) | (seat & 3u) << 12);
				cells[2 * MOD_HUD_COLUMNS + 7] = (uint16_t)(hud_tile(hud->big, 2u * first + 1u) | (seat & 3u) << 12);
				cells[1 * MOD_HUD_COLUMNS + 8] = (uint16_t)(hud_tile(hud->big, 2u * second) | (seat & 3u) << 12);
				cells[2 * MOD_HUD_COLUMNS + 8] = (uint16_t)(hud_tile(hud->big, 2u * second + 1u) | (seat & 3u) << 12);
			}
			else
				hud_picture(cells, hud, over ? MOD_HUD_GAME_OVER : PLAYER(player)->lives != 0u ? MOD_HUD_PRESS_START : MOD_HUD_INSERT_COIN,
					seat);
		}
		/* (the score, a binary-coded decimal, its digits from the panel's right: colour row 0) */
		for (unsigned digit = 0; digit < 4u; digit++, score >>= 4)
		{
			if (digit > 0u && score == 0u)
				break;
			cells[8 - digit] = (uint16_t)(hud_tile(hud->small, (score & 15u) < 10u ? score & 15u : 0u));
		}
		mod_hud_set(seat, 1, cells);
	}
	compact_boxes();
}

/* ---- the compact row of eight boxes ---- */

/* While players 5 to 8 are about (their row of boxes is wanted: system/mod_seats.c), the boxes are one row of eight
   instead of two of four, each 40 pixels across (runtime/src/video.c draws them, in place of both rows), all in the
   turtle game's style, whatever the character: made of the pieces of the seat's own box, which the game goes on
   drawing where it was, out of sight (players 5 to 8's in a second row 6 rows lower). Its label (1UP to 8UP) at
   the top; under it its lives' tall digit and its bar of 10, as in the box, and its score under them. Players 5 to 8's have
   colours of their own, those of their markers (lime, white, mint and pink), the video's (draw_compact_seat). Out of
   play, a word for what the seat waits for in place of the bar: COIN (no lives bought) and PLAY (lives bought:
   START would fill the box, and run into the next) blinking, GAME OVER, and CONT with the count while the
   continue's countdown runs. */
#define C_COLUMNS MOD_COMPACT_COLUMNS
#define BOX_FIRST_ROW 2u                /* (the first row of boxes' first row in the fixed layer, its first column 14) */
#define BOX_FIRST_COLUMN 14u
#define BOX_CORNER 0x2Cu

/* a cell of the seat's box in the fixed layer (row and column in it) */
static uint32_t box_cell(unsigned seat, unsigned row, unsigned column)
{
	return MOD_COMPACT_COPY((BOX_FIRST_ROW + (seat >= 4u ? 6u : 0u) + row) * 64u + BOX_FIRST_COLUMN + 9u * (seat & 3u) + column);
}

/* a word in the fixed layer's font, in the middle of a row of the box (half a cell on for an even length), in the
   colours of the seat's box (the font's colour rows 1 to 4: the video gives players 5 to 8's theirs) */
#define WORD_COLUMNS 5u                 /* (a box's width, 40 pixels: the WIDE row's icons past them) */

static void compact_word(uint32_t *row, const char *word, unsigned seat)
{
	const size_t length = strlen(word) < WORD_COLUMNS ? strlen(word) : WORD_COLUMNS, before = (WORD_COLUMNS - length) / 2u;
	const uint32_t half = ((WORD_COLUMNS - length) & 1u) ? MOD_COMPACT_HALF : 0u;

	for (size_t at = 0; at < length; at++)
		row[before + at] = word[at] == ' ' ? MOD_COMPACT_EMPTY
			: MOD_COMPACT_TILE(((seat & 3u) + 1u) << 5, (uint8_t)(word[at] - 0x30)) | half;
}

/* what a seat out of play waits for, in two rows of the box */
static void compact_waiting(uint32_t *first, uint32_t *second, unsigned seat)
{
	const bool counting = scene == 7u && scene_step == 1u;
	const bool over = (scene == 7u && scene_step == 2u) || (players_out_of_lives & (1u << seat)) != 0u;
	const bool shown = (tmnt_board.frame & 0x30u) != 0x30u;        /* (blinking: off a quarter of the time) */

	if (counting)
	{
		char count[3] = { 0 };
		const unsigned value = continue_count < 99u ? continue_count : 99u;

		count[0] = (char)('0' + value / 10u);
		count[1] = (char)('0' + value % 10u);
		compact_word(first, "CONT", seat);
		compact_word(second, value >= 10u ? count : count + 1, seat);
	}
	else if (over)
	{
		compact_word(first, "GAME", seat);
		compact_word(second, "OVER", seat);
	}
	else if (shown)
		compact_word(first, PLAYER(SEAT_RECORD(seat))->lives != 0u ? "PLAY" : "COIN", seat);
}

static void compact_boxes(void)
{
	if (!mod_seats_second_row())
	{
		mod_hud_compact(0, 0u, NULL);
		return;
	}
	for (unsigned seat = 0; seat < SEATS; seat++)
	{
		uint32_t cells[MOD_COMPACT_ROWS * C_COLUMNS] = { 0 };
		uint32_t *row[MOD_COMPACT_ROWS];
		const bool playing = (players_in_play & (1u << seat)) != 0u;

		for (unsigned at = 0; at < MOD_COMPACT_ROWS; at++)
			row[at] = cells + at * C_COLUMNS;
		/* (none while the game's box of its column is not on the screen, as between the areas: the top left of a
		   box is its tile 2C) */
		if (tmnt_board.tile_ram[0x2000u + BOX_FIRST_ROW * 64u + BOX_FIRST_COLUMN + 9u * (seat & 3u)] != BOX_CORNER)
		{
			mod_hud_compact(1, seat, cells);
			continue;
		}
		for (unsigned y = 0; y < 2u; y++)
			for (unsigned x = 0; x < 2u; x++)                       /* (the label) */
				row[y][x] = box_cell(seat, y, 1u + x);
		for (unsigned x = 0; x < 4u; x++)                               /* (the score, under the bar) */
			row[4][1u + x] = box_cell(seat, 1u, 4u + x);
		if (playing)
			for (unsigned y = 0; y < 2u; y++)
				for (unsigned x = 0; x < 5u; x++)                       /* (the lives' digit and the bar, as in the box) */
					row[2u + y][x] = box_cell(seat, 2u + y, 3u + x);
		else
			compact_waiting(row[2], row[3], seat);
		if (mod_wide_row())
		{
			/* (the console's WIDE row: the character's icon right of the label, columns 2 to 5: a turtle's head as the
			   game's box shows it when the seat waits, its tiles 92 on and A2 on under them, in that turtle's colours;
			   the other game's characters' icon, the video's) */
			const unsigned character = mod_player_character[seat];

			if (character >= 4u)
				row[0][2] = MOD_COMPACT_ICON(character);
			else
				for (unsigned y = 0; y < 2u; y++)
					for (unsigned x = 0; x < 4u; x++)
						row[y][2u + x] = MOD_COMPACT_TILE(((character + 1u) << 5) | 1u, 0x92u + 0x10u * y + x) | MOD_COMPACT_OWN;
		}
		mod_hud_compact(1, seat, cells);
	}
}

void mod_choose_characters(void)
{
	const int count = mod_character_count();

	if (g_frame == tmnt_board.frame)
		return;
	g_frame = tmnt_board.frame;
	mod_hud_frame();
	eight_layout();
	mod_title_check();
	arcade_attract();
	mod_attract_frame();
	mod_pickups_frame();
	{
		/* the stage: chosen by those who wait, while nobody plays */
		bool choosing = false;
		const unsigned was = mod_choice_of_stage(mod_stage_chosen());
		unsigned choice = was;

		if (players_in_play == 0u && mod_stage_choices() > 1u && !g_fixed)
			for (unsigned player = 0; player < SEATS; player++)
				if (PLAYER(SEAT_RECORD(player))->lives != 0u)
				{
					const uint8_t pressed = seat_pressed(player);

					choosing = true;
					if (pressed & INPUT_DOWN)
						choice = (choice + 1u) % mod_stage_choices();
					if (pressed & INPUT_UP)
						choice = (choice + mod_stage_choices() - 1u) % mod_stage_choices();
				}
		if (choosing)
		{
			if (choice != was)      /* (a change of game: from its first stage; a later one chosen before kept) */
				mod_stage_choose(mod_stage_of_choice(choice));
			draw_stage(k_stages[choice], k_stage_titles[choice]);   /* (each frame, as the names: the screen is drawn
			                                                           again under it) */
			g_stage_shown = (uint8_t)(choice + 1u);
		}
		else if (g_stage_shown)
		{
			draw_stage(NULL, NULL);
			g_stage_shown = 0u;
		}
	}
	for (unsigned player = 0; player < SEATS; player++)
	{
		const bool waiting = PLAYER(SEAT_RECORD(player))->lives != 0u && (players_in_play & (1u << player)) == 0u;

		mod_track_presses(player, seat_pressed(player) & 0x0Fu);

		if (!waiting || g_fixed)
		{
			if (g_shown[player])
			{
				draw_name(player, NULL);
				g_shown[player] = 0u;
			}
			continue;
		}
		{
			const uint8_t pressed = seat_pressed(player);
			int character = mod_player_character[player];

			/* (to the next or the one before that no other seat has: each one once) */
			for (int tries = 0; (pressed & INPUT_RIGHT) && tries < count; tries++)
				if (!taken(player, (unsigned)(character = (character + 1) % count)))
					break;
			for (int tries = 0; (pressed & INPUT_LEFT) && tries < count; tries++)
				if (!taken(player, (unsigned)(character = (character + count - 1) % count)))
					break;
			if (character != mod_player_character[player])
			{
				mod_set_player_character(player, (unsigned)character);
				/* his picture, where the pictures show */
				if (g_pictures & (1u << player))
					draw_turtle_pictures(3u, (1u << player) | g_picture_flags);
			}
			draw_name(player, k_names[character]);
			g_shown[player] = (uint8_t)(character + 1);
		}
	}
	if (g_eight)
	{
		eight_names();
		eight_pictures();
	}
}

/* ---- the players' pictures (scenes/attract.c's draw_turtle_pictures) ---- */

#define PORTRAIT_SLOT   16u     /* an extra character's portrait is in sprites of its own: 12 a seat from this one */
#define PORTRAIT_SLOTS  12u

void mod_pictures_plain(bool plain)
{
	g_plain = plain;
}

/* the sprites are cleared: no picture shows */
void mod_pictures_hidden(void)
{
	g_pictures = 0u;
	mod_best_players_hidden();
}

/* the turtle whose picture a seat shows: the one its player chose */
uint32_t mod_picture_turtle(uint32_t seat, uint32_t turtle)
{
	return g_plain ? turtle : mod_turtle_of(seat);
}

/* A portrait's sprite list into the sprites from 'first' (PORTRAIT_SLOTS of them, the rest off): 'x' the left of
   the 64 by 128 rectangle it stands in and 'y' its top, as the sprite chip has them; 'row' its palette row, or
   under 0 the list's own */
/* a sprite off, with its priority: its cell a blank one too (the game may show the slot again as it is: what it had
   would show) */
static void sprite_off(unsigned slot, unsigned priority)
{
	io_write8(SPRITE_RAM + 8u * slot, (uint8_t)(priority & 0x7Fu));
	io_write8(SPRITE_RAM + 8u * slot + 1u, 0u);
	io_write8(SPRITE_RAM + 8u * slot + 2u, 0u);
	io_write8(SPRITE_RAM + 8u * slot + 3u, 0u);
}

static void write_portrait(unsigned first, uint32_t list, unsigned count, uint32_t x, uint32_t y, int row)
{
	for (unsigned slot = first; slot < first + PORTRAIT_SLOTS; slot++)
		sprite_off(slot, 0x4Fu - slot);         /* off, its priority as hide_all_sprites gives it */
	if (list == 0u)
		return;
	if (count > PORTRAIT_SLOTS)
		count = PORTRAIT_SLOTS;
	for (unsigned index = 0; index < count; index++)
	{
		const uint32_t entry = list + 8u * index, place = SPRITE_RAM + 8u * (first + index);
		const uint8_t colour = (uint8_t)DATA8(entry + 2u), flips = (uint8_t)DATA8(entry + 3u);
		const uint32_t sprite_x = ((x + 32u + (uint32_t)DATA16S(entry + 4u)) & 0x1FFu) | ((flips & 0x80u) ? 0x200u : 0u);
		const uint32_t sprite_y = ((y - 128u + (uint32_t)DATA16S(entry + 6u)) & 0x1FFu) | ((flips & 0x40u) ? 0x200u : 0u);

		io_write8(place, 0x80u | ((0x4Fu - (first + index)) & 0x7Fu));
		io_write8(place + 1u, DATA8(entry));
		io_write8(place + 2u, DATA8(entry + 1u));
		io_write8(place + 3u, row < 0 ? colour : (colour & 0xF0u) | ((unsigned)row & 0x0Fu));
		io_write8(place + 4u, sprite_y >> 8);
		io_write8(place + 5u, sprite_y);
		io_write8(place + 6u, sprite_x >> 8);
		io_write8(place + 7u, sprite_x);
	}
}

/* after a seat's turtle picture is written at sprite_place: an extra character's portrait in its place, in the
   picture's rectangle (64 by 128, the portrait's point at the middle of its bottom edge) */
static void draw_portrait(uint32_t seat, uint32_t sprite_place, uint32_t players);

void mod_draw_portrait(uint32_t seat, uint32_t sprite_place, uint32_t players)
{
	draw_portrait(seat, sprite_place, players);
	if (g_eight)
		eight_pictures();       /* (the coin's screen drawn again, with eight: at once as eight) */
}

static void draw_portrait(uint32_t seat, uint32_t sprite_place, uint32_t players)
{
	const unsigned character = mod_player_character[seat & 3u];
	const unsigned first = PORTRAIT_SLOT + PORTRAIT_SLOTS * (seat & 3u);
	unsigned count = 0;
	uint32_t list, x, y;

	write_portrait(first, 0u, 0u, 0u, 0u, -1);    /* (off) */
	if (!g_plain)
	{
		g_pictures |= (uint8_t)(1u << (seat & 3u));
		g_picture_flags = players & 0xC0u;
		/* a picture's two sprites have their turtle's priorities, and a priority shows one sprite: by the seat,
		   so that two players on the same turtle both show */
		io_write8(sprite_place, (io_read8(sprite_place) & 0x80u) | (2u * (seat & 3u)));
		io_write8(sprite_place + 8u, (io_read8(sprite_place + 8u) & 0x80u) | (2u * (seat & 3u) + 1u));
	}
	if (g_plain || (list = mod_portrait(character, &count)) == 0u)
		return;
	y = (((uint32_t)io_read8(sprite_place + 4u) << 8) | io_read8(sprite_place + 5u)) & 0x1FFu;
	x = (((uint32_t)io_read8(sprite_place + 6u) << 8) | io_read8(sprite_place + 7u)) & 0x1FFu;
	io_write8(sprite_place, io_read8(sprite_place) & 0x7Fu);
	io_write8(sprite_place + 8u, io_read8(sprite_place + 8u) & 0x7Fu);
	write_portrait(first, list, count, x, y, (players & 0x40u) ? 0x0F : -1);    /* (in black: the black row) */
}

/* ---- the choice of characters with eight players ---- */

/* While players 5 to 8 are about (their boxes are wanted, which the choice before a game counts too: system/
   mod_seats.c), the choice's screen has eight pictures, a seat's each, half their size (32 by 64), one under each
   box of the compact row of eight (40 pixels a seat); the names of those who choose under them, short (LEO, MIKE,
   DON, RAPH, LISA, BART, MARGE, HOMER), the seats by turns a row lower (a seat has room for five letters, which
   would meet the next seat's), then the stage's choice. The board's sprite chip cannot make a
   sprite smaller: the zoom is the mod's (runtime/src/video.c, draw_zoomed), for the turtles' pictures and the
   portraits of the other game's characters alike. A turtle's picture is the game's two sprites (scenes/attract.c,
   draw_turtle_pictures), players 5 to 8's in sprites 8 to 15; a portrait is in sprites of its own (12 a seat from
   PORTRAIT_SLOT, the eight seats' to sprite 111), each its priority its sprite's number. */
#define EIGHT_ZOOM      0x80u           /* (the mod's zoom: 40 the sprite's own size, 80 half) */
#define EIGHT_MIDDLE_Y  84              /* the pictures' middles on the screen: 40 pixels a seat across, 84 down */
#define EIGHT_SLOT      8u              /* players 5 to 8's pictures' two sprites each */

static const uint8_t k_cells_wide[8] = { 1, 2, 1, 2, 4, 2, 4, 8 }, k_cells_high[8] = { 1, 1, 2, 2, 2, 4, 4, 8 };

/* a sprite at half its size: (x, y) the middle of the whole sprite it is a piece of (or its own), as the sprite chip
   has places (y upward); w and h its own size; piece as the game's zoomed sprites have it (engine/sprites.c) */
static void zoomed_sprite(unsigned slot, unsigned priority, uint8_t size_code, uint8_t code, uint8_t colour, uint8_t flips,
	int x, int y, unsigned piece)
{
	const int w = 16 * k_cells_wide[size_code >> 5], h = 16 * k_cells_high[size_code >> 5];
	const uint32_t left = (uint32_t)(x - w / 2) & 0x1FFu, bottom = (uint32_t)(y + h / 2) & 0x1FFu, place = SPRITE_RAM + 8u * slot;

	io_write8(place, 0x80u | (priority & 0x7Fu));
	io_write8(place + 1u, size_code);
	io_write8(place + 2u, code);
	io_write8(place + 3u, colour);
	io_write8(place + 4u, (uint8_t)((piece & 0x0Fu) << 4 | (EIGHT_ZOOM & 3u) << 2 | ((flips & 0x40u) ? 2u : 0u) | bottom >> 8));
	io_write8(place + 5u, (uint8_t)bottom);
	io_write8(place + 6u, (uint8_t)((EIGHT_ZOOM >> 2) << 2 | ((flips & 0x80u) ? 2u : 0u) | left >> 8));
	io_write8(place + 7u, (uint8_t)left);
}

/* a seat's picture's two sprites (a turtle's) */
static unsigned picture_slot(unsigned seat)
{
	return seat < 4u ? 2u * (3u - seat) : EIGHT_SLOT + 2u * (seat - 4u);
}

static void eight_pictures(void)
{
	for (unsigned seat = 0; seat < SEATS; seat++)
	{
		const unsigned character = mod_player_character[seat], slot = picture_slot(seat);
		const unsigned first = PORTRAIT_SLOT + PORTRAIT_SLOTS * seat;
		const int x = 40 * (int)seat + 20 + 96, y = 240 - EIGHT_MIDDLE_Y;
		unsigned count = 0;
		const uint32_t list = character >= 4u ? mod_portrait(character, &count) : 0u;

		write_portrait(first, 0u, 0u, 0u, 0u, -1);      /* (off) */
		if (PLAYER(SEAT_RECORD(seat))->lives == 0u)    /* (as the game's: the pictures of those with lives) */
		{
			sprite_off(slot, 2u * seat);
			sprite_off(slot + 1u, 2u * seat + 1u);
			continue;
		}
		if (list == 0u)
		{
			/* (the game's picture of the turtle: its two sprites, one above the other, the picture's halves) */
			const uint32_t sprites = turtle_picture_sprites_ADDRESS + ((uint32_t)mod_turtle_of(seat) << 4);

			for (unsigned half = 0; half < 2u; half++)
				zoomed_sprite(slot + half, 2u * seat + half, PICTURE_SPRITE_BYTE(sprites + 8u * half + 1u),
					PICTURE_SPRITE_BYTE(sprites + 8u * half + 2u), PICTURE_SPRITE_BYTE(sprites + 8u * half + 3u), 0u, x, y,
					8u | (1u + half));
			continue;
		}
		sprite_off(slot, 2u * seat);           /* (the turtle's picture off) */
		sprite_off(slot + 1u, 2u * seat + 1u);
		if (count > PORTRAIT_SLOTS)
			count = PORTRAIT_SLOTS;
		for (unsigned index = 0; index < count; index++)
		{
			/* (each sprite at its place in the picture's rectangle, its point 64 under the middle, as write_portrait
			   puts it; then the middle of the whole sprite it is a piece of half as far from the picture's middle) */
			const uint32_t entry = list + 8u * index;
			const uint8_t size_code = (uint8_t)DATA8(entry), flips = (uint8_t)DATA8(entry + 3u);
			const int w = 16 * k_cells_wide[size_code >> 5], h = 16 * k_cells_high[size_code >> 5];
			const unsigned piece = flips & 0x0Fu;
			const int pieces = !piece ? 1 : (piece & 7u) >= 3u ? 4 : 2, which = !piece ? 0 : (int)(piece & 7u) - (pieces == 4 ? 3 : 1);
			const bool down = (piece & 8u) != 0u;
			const int left = x + DATA16S(entry + 4u), top = y - 64 + DATA16S(entry + 6u);
			const int middle_x = left + (down ? w : (pieces - 2 * which) * w) / 2;
			const int middle_y = top - (down ? (pieces - 2 * which) * h : h) / 2;

			zoomed_sprite(first + index, first + index, size_code, (uint8_t)DATA8(entry + 1u), (uint8_t)DATA8(entry + 2u),
				flips, x + (middle_x - x) / 2, y + (middle_y - y) / 2, piece);
		}
	}
}

/* MOD: the console version's choice (console/menu.c, its choice page): the eight characters' pictures, a character's
   each, not a seat's, half their size, the first one's middle 'first_x' across the screen and the next ones' 'step'
   further, their middles 'middle_y' down;
   'shown' those drawn (a bit a character), the others off. A turtle's picture is its own two sprites as the game's
   (character 0 in sprites 6 and 7, as seat 0's), an extra character's portrait in the sprites of its own number's
   seat */
/* a character's picture at half its size in the sprites of 'place' (0 to 7: a turtle's picture in sprites 6 and 7 for
   0, as seat 0's; a portrait in place 0's portrait sprites, PORTRAIT_SLOT on), its middle 'middle_x' across the screen
   and 'middle_y' down; or those sprites off */
static void half_picture(unsigned place, unsigned character, bool on, int middle_x, int middle_y)
{
	const unsigned slot = picture_slot(place), first = PORTRAIT_SLOT + PORTRAIT_SLOTS * place;
	const int x = middle_x + 96, y = 240 - middle_y;
	unsigned count = 0;
	const uint32_t list = character >= 4u && on ? mod_portrait(character, &count) : 0u;

	write_portrait(first, 0u, 0u, 0u, 0u, -1);      /* (off) */
	sprite_off(slot, 2u * place);
	sprite_off(slot + 1u, 2u * place + 1u);
	if (!on)
		return;
	if (character < 4u)
	{
		const uint32_t sprites = turtle_picture_sprites_ADDRESS + ((uint32_t)character << 4);

		for (unsigned half = 0; half < 2u; half++)
			zoomed_sprite(slot + half, 2u * place + half, PICTURE_SPRITE_BYTE(sprites + 8u * half + 1u),
				PICTURE_SPRITE_BYTE(sprites + 8u * half + 2u), PICTURE_SPRITE_BYTE(sprites + 8u * half + 3u), 0u, x, y,
				8u | (1u + half));
		return;
	}
	if (count > PORTRAIT_SLOTS)
		count = PORTRAIT_SLOTS;
	for (unsigned index = 0; index < count; index++)
	{
		/* (as eight_pictures: each piece's middle half as far from the picture's middle) */
		const uint32_t entry = list + 8u * index;
		const uint8_t size_code = (uint8_t)DATA8(entry), flips = (uint8_t)DATA8(entry + 3u);
		const int w = 16 * k_cells_wide[size_code >> 5], h = 16 * k_cells_high[size_code >> 5];
		const unsigned piece = flips & 0x0Fu;
		const int pieces = !piece ? 1 : (piece & 7u) >= 3u ? 4 : 2, which = !piece ? 0 : (int)(piece & 7u) - (pieces == 4 ? 3 : 1);
		const bool down = (piece & 8u) != 0u;
		const int left = x + DATA16S(entry + 4u), top = y - 64 + DATA16S(entry + 6u);
		const int piece_x = left + (down ? w : (pieces - 2 * which) * w) / 2;
		const int middle = top - (down ? (pieces - 2 * which) * h : h) / 2;

		zoomed_sprite(first + index, first + index, size_code, (uint8_t)DATA8(entry + 1u), (uint8_t)DATA8(entry + 2u),
			flips, x + (piece_x - x) / 2, y + (middle - y) / 2, piece);
	}
}

void mod_choice_pictures(uint32_t shown, int first_x, int step, int middle_y)
{
	for (unsigned character = 0; character < SEATS; character++)
		half_picture(character, character, (shown & (1u << character)) != 0u, first_x + step * (int)character, middle_y);
}

/* MOD: the ranking after a game with players 5 to 8 (system/mod_ranking.c): each seat's character's picture, half its
   size, in the seat's own sprites ('shown' a bit a seat, the others off), the first one's middle 'first_x' across and
   the next ones' 'step' further, their middles 'middle_y' down */
void mod_seat_pictures(uint32_t shown, int first_x, int step, int middle_y)
{
	for (unsigned seat = 0; seat < SEATS; seat++)
		half_picture(seat, mod_player_character[seat] & 7u, (shown & (1u << seat)) != 0u, first_x + step * (int)seat, middle_y);
}

/* the names of those who choose, under their pictures, short: a name in the middle of its seat's 40 pixels, every
   other seat's a row lower */
static const char k_short_names[8][6] = { "LEO", "MIKE", "DON", "RAPH", "LISA", "BART", "MARGE", "HOMER" };

static void eight_names(void)
{
	for (unsigned row = 0; row < 2u; row++)
		for (unsigned column = 12; column < 52u; column++)
		{
			io_write8(TILE_RAM + 2u * ((EIGHT_NAME_ROW + row) * 64u + column), 0u);
			io_write8(TILE_RAM + 2u * ((EIGHT_NAME_ROW + row) * 64u + column) + 1u, TEXT_SPACE);
		}
	for (unsigned seat = 0; seat < SEATS; seat++)
	{
		const char *name = k_short_names[mod_player_character[seat] & 7u];
		const int length = (int)strlen(name);
		int column = (40 * (int)seat + 20 - 4 * length + 4) / 8 + 12;

		if (PLAYER(SEAT_RECORD(seat))->lives == 0u || (players_in_play & (1u << seat)) != 0u)
			continue;
		column = column < 12 ? 12 : column + length > 52 ? 52 - length : column;
		for (int at = 0; at < length; at++)
			io_write8(TILE_RAM + 2u * ((EIGHT_NAME_ROW + (seat & 1u)) * 64u + (unsigned)(column + at)) + 1u,
				name[at] == '.' ? TEXT_SPACE : (uint8_t)(name[at] - 0x30));
	}
}

/* each frame: the coin's screen (where the players choose) laid out for eight while players 5 to 8 are about; when
   that begins or ends, the names and the stage moved, and the four's pictures as the game has them again, or off
   once a game begins */
static bool on_coin_screen(void)
{
	return game_on == 0u && scene == 1u && scene_step >= 3u;    /* (scenes/attract.c, coin_screen_show: its drawing and wait) */
}

/* the sprites of the eight pictures off */
static void eight_pictures_off(unsigned from_seat)
{
	for (unsigned seat = from_seat; seat < SEATS; seat++)
	{
		sprite_off(picture_slot(seat), 2u * seat);
		sprite_off(picture_slot(seat) + 1u, 2u * seat + 1u);
		write_portrait(PORTRAIT_SLOT + PORTRAIT_SLOTS * seat, 0u, 0u, 0u, 0u, -1);
	}
}

static void eight_layout(void)
{
	const bool wanted = mod_seats_second_row() && on_coin_screen() && !g_plain && !g_fixed;    /* (the console: its own) */

	if (wanted == g_eight)
		return;
	if (wanted)
	{
		for (unsigned seat = 0; seat < SEATS; seat++)
		{
			draw_name(seat, NULL);
			g_shown[seat] = 0u;
		}
		if (g_stage_shown)
			draw_stage(NULL, NULL);
		g_eight = true;
		return;
	}
	/* (its rows of names and the stage cleared; still the choice's screen, the four's pictures back as the game has
	   them, those of the four with lives; else, a game begun, the pictures off) */
	for (unsigned row = 0; row < 2u; row++)
		for (unsigned column = 12; column < 52u; column++)
			io_write8(TILE_RAM + 2u * ((EIGHT_NAME_ROW + row) * 64u + column) + 1u, TEXT_SPACE);
	draw_stage(NULL, NULL);
	g_eight = false;
	if (on_coin_screen())
	{
		uint32_t players = 0u;

		for (unsigned seat = 0; seat < 4u; seat++)
			if (PLAYER(SEAT_RECORD(seat))->lives != 0u)
				players |= 1u << seat;
		eight_pictures_off(0u);
		draw_turtle_pictures(3u, players);
	}
	else
		eight_pictures_off(0u);
	for (unsigned seat = 0; seat < SEATS; seat++)
		g_shown[seat] = 0u;
	g_stage_shown = 0u;
}

/* ---- BEST 10 PLAYERS (scenes/attract.c): the extra characters' portraits behind the table with the turtles' ---- */

#define TINT_ROW 10u    /* the extra palette's rows of one colour each, a character's from this one */

static bool g_best_shown;
static uint8_t g_best_x[4];    /* a portrait's place across, as the game slides a picture: the low byte of its x */

/* a portrait at its place: the first two in the screen's left half, the others in its right, as the turtles' are */
static void write_best_portrait(unsigned which)
{
	unsigned count = 0;
	const uint32_t list = mod_portrait(4u + which, &count);

	write_portrait(PORTRAIT_SLOT + PORTRAIT_SLOTS * which, list, count, ((which & 2u) ? 0x100u : 0u) + g_best_x[which], 0xC0u,
		(int)(TINT_ROW + which));
}

/* after the turtles' four pictures are drawn there: the portraits between them (a picture is 64 across, 128 from
   the next one) */
void mod_best_players_portraits(void)
{
	if (mod_character_count() <= 4)
		return;
	for (unsigned which = 0; which < 4u; which++)
	{
		g_best_x[which] = (which & 1u) ? 0xE0u : 0x60u;
		write_best_portrait(which);
	}
	g_best_shown = true;
}

/* every frame the turtles' pictures slide: the portraits with them, 4 across */
void mod_best_players_slide(void)
{
	if (!g_best_shown)
		return;
	for (unsigned which = 0; which < 4u; which++)
	{
		g_best_x[which] = (uint8_t)(g_best_x[which] + 4u);
		write_best_portrait(which);
	}
}

static void mod_best_players_hidden(void)
{
	g_best_shown = false;
	g_title_shown = false;    /* (the sprites are cleared: the title's heads with them) */
}

/* ---- the title (scenes/attract.c): the extra characters' heads in its corners ---- */

#define TITLE_SLOT 64u          /* sprites of their own, clear of the logo's: PORTRAIT_SLOTS a head */

/* a head into its corner: 'which' the character, 'x' the middle of its foot on the screen and 'y' its foot */
static void write_title_head(unsigned which, int x, int y)
{
	unsigned count = 0;
	const uint32_t list = mod_head(4u + which, &count);

	/* (as write_portrait takes a place: the left and top of a 64 by 128 rectangle the picture stands at the foot
	   of, in the sprite chip's numbers; the screen is 96 in across them and its top 16 down the bitmap) */
	write_portrait(TITLE_SLOT + PORTRAIT_SLOTS * which, list, count, (uint32_t)(x + 96 - 32) & 0x1FFu,
		(uint32_t)(384 - (y + 16)) & 0x1FFu, -1);
}

/* every frame the title shows its logo, after its sprites are drawn */
void mod_title_heads(void)
{
	/* (the top two beside the banner; the bottom two outside the licence text's lines) */
	static const int16_t k_places[4][2] = { { 22, 34 }, { 298, 34 }, { 16, 222 }, { 304, 222 } };

	if (mod_character_count() <= 4)
		return;
	for (unsigned which = 0; which < 4u; which++)
		write_title_head(which, k_places[which][0], k_places[which][1]);
	g_title_shown = true;
	g_title_frame = tmnt_board.frame;
}

/* every frame: the heads off once the title no longer draws them (a coin leaves it at once) */
static void mod_title_check(void)
{
	if (!g_title_shown || tmnt_board.frame <= g_title_frame + 1u)
		return;
	for (unsigned which = 0; which < 4u; which++)
		write_portrait(TITLE_SLOT + PORTRAIT_SLOTS * which, 0u, 0u, 0u, 0u, -1);
	g_title_shown = false;
}

/* ---- the pizza ---- */

/* a pizza is taken: the eating voice of the player's character nearest to it */
void mod_pizza_taken(uint32_t pizza)
{
	int nearest = -1;
	int32_t least = 0;

	for (unsigned player = 0; player < 4u; player++)
	{
		const uint32_t turtle = OBJECT_ADDRESS(player);
		int32_t across, down, distance;

		if ((players_in_play & (1u << player)) == 0u || OBJECT(turtle)->flags == 0u)
			continue;
		across = (int16_t)OBJECT(turtle)->screen_x - (int16_t)OBJECT(pizza)->screen_x;
		down = (int16_t)OBJECT(turtle)->screen_y - (int16_t)OBJECT(pizza)->screen_y;
		distance = (across < 0 ? -across : across) + (down < 0 ? -down : down);
		if (nearest < 0 || distance < least)
		{
			nearest = (int)player;
			least = distance;
		}
	}
	if (getenv("TMNT_SOUND_LOG"))
		fprintf(stderr, "pizza taken, nearest player %d\n", nearest);
	if (nearest >= 0)
		mod_voice((unsigned)nearest, MOD_VOICE_EATING);
}
