/**
 *    Name:        mod_hud.c
 *    Description: MOD: the other game's players' panels, for the players whose characters are that game's
 *
 *    A player's box at the top of the screen is the turtle game's for a turtle, and the other game's panel for one
 *    of that game's characters, each seat by its own character, on every stage. mod/tools/simphud.py converts the
 *    panel's pieces from the player's ROM set into hud.bin (its colours, tiles and pictures, the gauge's steps, the
 *    big and small digits); the game says each frame what a seat's panel shows (src/system/mod_select.c, mod_hud_frame);
 *    the video leaves the turtle game's box out of that seat's columns and draws the panel there (video.c).
 */
#include "game/data.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t *g_file;
static mod_hud_data g_hud;
static uint16_t g_cells[8][MOD_HUD_ROWS * MOD_HUD_COLUMNS];     /* (MOD: eight seats) */
static uint8_t g_seats;
static int g_compact;           /* (MOD: the compact row of eight boxes) */
static uint32_t g_compact_cells[8][MOD_COMPACT_ROWS * MOD_COMPACT_COLUMNS];

/* MOD: the Japanese set's colours for the gauge's second and third bars (JAPANESE LIFE OVER FULL): two rows of their own,
   the panels' 4 and 5 (the renderer's, runtime/src/video.c), each the panels' row that set draws that bar with (1, 2)
   with that set's pens 10 and 12 for it (the ones it changes: 'rows', its fixed layer's palettes 1 to 3, 48 words,
   xBGR, big-endian); the panels' own four rows are the seats' and their portraits', untouched. NULL: none */
static uint8_t g_gauge_rows[2 * 16 * 3];
static int g_gauge_on;

void mod_hud_japanese_rows(const uint8_t *rows)
{
	g_gauge_on = rows != NULL && g_file != NULL;
	if (!g_gauge_on)
		return;
	memcpy(g_gauge_rows, g_file + 4 + 3 * 16, sizeof(g_gauge_rows));     /* (the panels' rows 1 and 2) */
	for (unsigned row = 0; row < 2u; row++)
		for (unsigned pen = 10; pen <= 12u; pen += 2u)
		{
			const unsigned at = 16u * row + pen, word = (unsigned)rows[2u * at] << 8 | rows[2u * at + 1u];
			const unsigned red = word & 31u, green = (word >> 5) & 31u, blue = (word >> 10) & 31u;

			g_gauge_rows[3u * at] = (uint8_t)(red << 3 | red >> 2);
			g_gauge_rows[3u * at + 1u] = (uint8_t)(green << 3 | green >> 2);
			g_gauge_rows[3u * at + 2u] = (uint8_t)(blue << 3 | blue >> 2);
		}
}

/* ... the two rows, or NULL when they are not on */
const uint8_t *mod_hud_gauge_rows(void)
{
	return g_gauge_on ? g_gauge_rows : NULL;
}

void mod_hud_load(const char *folder)
{
	char path[1024];
	FILE *file;
	long size;
	const uint8_t *at;

	if (g_file || !folder)
		return;
	snprintf(path, sizeof(path), "%s/simpsons/hud.bin", folder);
	file = fopen(path, "rb");
	if (!file)
		return;
	fseek(file, 0, SEEK_END);
	size = ftell(file);
	fseek(file, 0, SEEK_SET);
	g_file = (uint8_t *)malloc((size_t)(size > 0 ? size : 1));
	if (!g_file || size < 200 || fread(g_file, 1, (size_t)size, file) != (size_t)size || memcmp(g_file, "HUD1", 4) != 0)
		goto bad;
	fclose(file);
	file = NULL;
	g_hud.palette = g_file + 4;
	at = g_hud.palette + 3 * 16 * MOD_HUD_COLOUR_ROWS;
	g_hud.tiles = at[0] << 8 | at[1];
	g_hud.cells = at + 2;
	at = g_hud.cells + 64 * g_hud.tiles;
	for (int number = 0; number < MOD_HUD_PICTURES; number++)
	{
		if (at + 4 > g_file + size)
			goto bad;
		g_hud.picture[number] = at;
		at += 4 + 2 * at[2] * at[3];
	}
	g_hud.steps = at;
	g_hud.big = at + 4 * 9;
	g_hud.small = g_hud.big + 4 * 11;
	if (g_hud.small + 2 * 10 > g_file + size)
		goto bad;
	at = g_hud.small + 2 * 10;      /* (the gauge's colour's steps, when there) */
	if (at + 2 <= g_file + size && at[0] > 0 && at + 2 + 3 * MOD_HUD_COLOUR_ROWS * at[0] <= g_file + size)
	{
		g_hud.pulse_steps = at[0];
		g_hud.pulse_delay = at[1];
		g_hud.pulse = at + 2;
		at += 2 + 3 * MOD_HUD_COLOUR_ROWS * at[0];
	}
	if (at + 4 + 2 * 96 <= g_file + size && memcmp(at, "FNT1", 4) == 0)   /* (its font, when there) */
	{
		g_hud.font = at + 4;
		at += 4 + 2 * 96;
		if (at + 4 + 8 * 96 <= g_file + size && memcmp(at, "FNT2", 4) == 0)   /* (... and its big one) */
		{
			g_hud.big_font = at + 4;
			at += 4 + 8 * 96;
			if (at + 9 <= g_file + size && memcmp(at, "GOV1", 4) == 0
				&& at + 9 + 2 * at[6] * at[7] + 3 + 3 * at[9 + 2 * at[6] * at[7] + 2] <= g_file + size)       /* (... and its GAME OVER) */
				g_hud.game_over = at + 4;
		}
	}
	return;
bad:
	if (file)
		fclose(file);
	free(g_file);
	g_file = NULL;
}

static struct
{
	char text[MOD_TEXT_LENGTH + 1];
	unsigned column, colour;
} g_text[MOD_TEXT_ROWS];

void mod_text_line(unsigned row, unsigned column, const char *text, unsigned colour)
{
	if (row >= MOD_TEXT_ROWS)
		return;
	snprintf(g_text[row].text, sizeof(g_text[row].text), "%s", text ? text : "");
	g_text[row].column = column;
	g_text[row].colour = colour & (3u | MOD_TEXT_STAGE | MOD_TEXT_BIG);
}

const char *mod_text_of(unsigned row, unsigned *column, unsigned *colour)
{
	if (row >= MOD_TEXT_ROWS || !g_text[row].text[0] || !g_file || !g_hud.font)
		return NULL;
	*column = g_text[row].column;
	*colour = g_text[row].colour;
	return g_text[row].text;
}

static int g_game_over = -1;

void mod_game_over_show(int on)
{
	if (!on)
		g_game_over = -1;
	else if (g_game_over < 0)
		g_game_over = 0;
}

int mod_game_over_frames(void)
{
	return g_file && g_hud.game_over ? g_game_over : -1;
}

/* (a frame of it, the video's side: its count) */
int mod_game_over_tick(void)
{
	return g_game_over >= 0 ? g_game_over++ : -1;
}

const mod_hud_data *mod_hud(void)
{
	return g_file ? &g_hud : NULL;
}

/* the game's side, each frame: a seat's panel, its cells a row after another (MOD_HUD_EMPTY where nothing is), or
   'on' 0 for the turtle game's own box */
void mod_hud_set(unsigned seat, int on, const uint16_t *cells)
{
	seat &= 7u;
	if (on && g_file && cells)
	{
		memcpy(g_cells[seat], cells, sizeof(g_cells[seat]));
		g_seats |= (uint8_t)(1u << seat);
	}
	else
		g_seats &= (uint8_t)~(1u << seat);
}

int mod_hud_seat(unsigned seat)
{
	return (g_seats >> (seat & 7u)) & 1;
}

const uint16_t *mod_hud_cells(unsigned seat)
{
	return g_cells[seat & 7u];
}

/* the game's side, each frame: whether the boxes are the compact row of eight, and a seat's box in it (cells NULL to
   leave it as it is) */
void mod_hud_compact(int on, unsigned seat, const uint32_t *cells)
{
	g_compact = on;
	if (on && cells)
		memcpy(g_compact_cells[seat & 7u], cells, sizeof(g_compact_cells[0]));
}

int mod_hud_compact_on(void)
{
	return g_compact;
}

/* The console version's WIDE row: eight players' boxes one row across the wider screen, each with its character's
   icon (the turtle's head, or the other game's character's), in place of the compact row of the board's 320; set
   each frame by console/wide.c (in WIDE, unless OPTIONS > MOD > HUD is MINIMAL), never in TMNT Arcade: the first box's
   left (the board's columns), the next ones' 'step' further, and 'narrow' boxes of 40 pixels (the label's number
   alone before the icon) rather than 48 */
static int g_wide_row, g_row_first, g_row_step, g_row_narrow;

void mod_set_wide_row(int on, int first_x, int step, int narrow)
{
	g_wide_row = on != 0;
	g_row_first = first_x;
	g_row_step = step;
	g_row_narrow = narrow != 0;
}

int mod_wide_row(void)
{
	return g_wide_row;
}

/* The ranking of eight (src/system/mod_ranking.c): the seats whose label (1P to 8P) the video draws over its columns,
   each in its seat's colours, players 5 to 8's too (runtime/src/video.c, draw_ranking_labels); 0 none */
static int g_ranking_labels;

void mod_set_ranking_labels(int seats)
{
	g_ranking_labels = seats;
}

int mod_ranking_labels(void)
{
	return g_ranking_labels;
}

/* The compact row's place, where it is not the WIDE row: its first box's left and the next ones' step (TMNT Arcade's:
   0 and 40, the board's 320; the console version's 4:3 window leaves out the first 6 columns: console/wide.c) */
static int g_compact_first = 0, g_compact_step = 40;

void mod_set_compact_place(int first_x, int step)
{
	g_compact_first = first_x;
	g_compact_step = step;
}

void mod_compact_place(int *first_x, int *step)
{
	*first_x = g_compact_first;
	*step = g_compact_step;
}

void mod_wide_row_place(int *first_x, int *step, int *narrow)
{
	*first_x = g_row_first;
	*step = g_row_step;
	*narrow = g_row_narrow;
}

const uint32_t *mod_hud_compact_cells(unsigned seat)
{
	return g_compact_cells[seat & 7u];
}
