/**
 *    Name:        video.c
 *    Description: TMNT's video: the K052109's three tile layers, the K051960's sprites and the palette, drawn
 *                 from the board's memories as the board shows them
 *    Version:     0.2.0
 *    Created:     29-10-2026
 *    Modified:    20-11-2026
 *    Author:      Sebastian Toyos
 *
 *    license:BSD-3-Clause
 *    Behavior follows MAME 0.289 pixel for pixel: konami/tmnt.cpp's screen update (Nicola Salmoria), the
 *    K052109's and the K051960's (konami/k052109.cpp, konami/k051960.cpp), and what they use of emu/tilemap.cpp
 *    and emu/drawgfx.cpp (Aaron Giles) and of the palette (util/palette.cpp). tools/core/konami/reference
 *    builds those files into kref, and kref --video-check compares its frames with these. MAME's terms are in
 *    tools/core/konami/reference/mame/LICENSE.
 *
 *    How a frame is made, in a 384 x 264 bitmap of palette pens (lines 16-239 and columns 0-319 shown): layer B
 *    with all its pixels, then the sprites when the priority's bit 0 is set, layer A without its pen 0, the
 *    sprites if they were not drawn yet, and the fixed layer without its pen 0. A layer is a 512 x 256 map of
 *    8 x 8 tiles; the screen's pixel shows the map's pixel its scroll gives (one for the layer, or one a row,
 *    a column, or both, as the K052109's scroll control register says), all of it turned round when the
 *    screen is flipped. A sprite is 1 to 8 x 8 cells of 16 x 16 pixels; its pen 15 shades what is under it
 *    when it casts a shadow. The pens become colours through the palette RAM (xBGR 555), and a shaded pen
 *    takes 0.75 of its colour.
 *
 *    It is drawn a tile's row at a time, and a sprite cell's: a row's 8 pixels are four bytes of the ROM, a bit
 *    plane each, which k_spread turns into 8 pens in one number (row_pens). A layer with one scroll, as nearly all
 *    the game's are, is drawn a tile at a time (draw_tiles: a tile's rows are together in the ROM, and it is looked
 *    up once), an empty one left out at once; the others a line at a time, the rows of the tiles it crosses
 *    (draw_layer). The palette's colours are worked out again only where the palette RAM changed (update_colours).
 */
#include "tmnt/video.h"

#include "game/data.h"
#include "tmnt/machine.h"

#include <string.h>

#define BITMAP_LEFT     TMNT_VIDEO_MAX_LEFT    /* the screen's first column in the bitmap: room for WIDE's left side */
#define BITMAP_WIDTH    (BITMAP_LEFT + TMNT_VIDEO_WIDTH + TMNT_VIDEO_MAX_MORE)
#define BITMAP_HEIGHT   264
#define CLIP_LEFT       0
#define CLIP_RIGHT      319
#define CLIP_TOP        16
#define CLIP_BOTTOM     239
#define MAP_WIDTH       512
#define MAP_HEIGHT      256
#define PENS            1024            /* the palette's */
/* MOD: with the pens of the extra palette's pages past its first; the shaded ones follow them all */
#define STAGE_PEN       (PENS + 256 * (MOD_PAGES - 1))          /* (a trial: the other game's stage's backdrop's pens) */
#define HUD_PEN         (STAGE_PEN + 16 * MOD_STAGE_ROWS)       /* (the other game's players' panels' pens) */
#define MARKER_PEN      (HUD_PEN + 16 * MOD_HUD_PEN_ROWS)      /* (players 5 to 8's markers' pens: update_marker_colours) */
#define SEAT_PEN        (MARKER_PEN + 16 * 4)                   /* (players 5 to 8's boxes' pens: update_seat_colours) */
#define ALL_PENS        (SEAT_PEN + 16 * 4)
/* MOD: the seats whose box is the other game's panel this frame (their characters are that game's, and the turtle
   game's box is up: the top left of a box is its tile 2C), and where the boxes are in the fixed layer */
static uint8_t g_hud_seats;
static bool g_compact;          /* MOD: the boxes are the compact row of eight this frame (draw_compact_seat) */
#define HUD_COLUMN      14
#define HUD_ROW         2
#define BOX_ROWS        6
#define BOX_CORNER      0x2C
#define TILES           (GAME_TILES_SIZE / 32)
#define SPRITES         (GAME_SPRITES_SIZE / 128)
#define SHADOW_FACTOR   0.75f           /* tmnt.cpp's video_start */
/* tilemap.cpp's flip sums: the visible area's x0 + x1 + 1 and y0 + y1 + 1 */
#define X_EXTENT        (CLIP_RIGHT + CLIP_LEFT + 1)
#define Y_EXTENT        (CLIP_BOTTOM + CLIP_TOP + 1)

/* the K052109's RAM: colour (attribute), then code for the fixed layer, A and B, its registers among them */
#define COLOUR_RAM      0x0000
#define CODE_RAM        0x2000
#define CODE_RAM_2      0x4000
#define SCROLL_Y        0x1800
#define SCROLL_X        0x1A00
#define REG_ADDRESS_MAP 0x1C00
#define REG_SCROLL      0x1C80
#define REG_FLIP        0x1E80

typedef struct
{
	int dx;                         /* set_scrolldx (the same flipped) */
	int rows, cols;                 /* its scroll: one, a row, a column... (set_scroll_rows, set_scroll_cols) */
	int rowscroll[MAP_HEIGHT];
	int colscroll[MAP_WIDTH / 8];
} layer;

static const int k_colour_base[3] = { 0, 32, 40 };     /* tmnt.cpp's layer_colorbase */
static const int k_sprite_colour_base = 16;

/* MOD: the turtle's head in the first player's box, in the fixed layer: its first tile's code, row and column */
#define MOD_HEAD_TILE   0x92
#define MOD_SAD_TILE    0xB0    /* the same place's crying head when the player is out: four frames, four tiles apart */
#define MOD_GREY_ROW    9       /* the extra palette's row of greys */
#define MOD_EMPTY_TILE  0x5E    /* the inside of a box with nothing in it, its upper row's tile */
#define MOD_HEAD_ROW    4
#define MOD_HEAD_COLUMN 19

/* A bit plane's byte of a row (its leftmost pixel in bit 7) with its bits a nibble apart, the leftmost pixel's the
   lowest: the four planes' put together are the row's 8 pens, pixel n's in bits 4n to 4n + 3 (row_pens) */
#define SPREAD(byte)    ((uint32_t)(((byte) >> 7 & 1) | ((byte) >> 6 & 1) << 4 | ((byte) >> 5 & 1) << 8 \
	| ((byte) >> 4 & 1) << 12 | ((byte) >> 3 & 1) << 16 | ((byte) >> 2 & 1) << 20 | ((byte) >> 1 & 1) << 24 \
	| ((byte) & 1) << 28))
#define SPREAD_4(byte)  SPREAD(byte), SPREAD((byte) + 1), SPREAD((byte) + 2), SPREAD((byte) + 3)
#define SPREAD_16(byte) SPREAD_4(byte), SPREAD_4((byte) + 4), SPREAD_4((byte) + 8), SPREAD_4((byte) + 12)
#define SPREAD_64(byte) SPREAD_16(byte), SPREAD_16((byte) + 16), SPREAD_16((byte) + 32), SPREAD_16((byte) + 48)

static const uint32_t k_spread[256] = { SPREAD_64(0), SPREAD_64(64), SPREAD_64(128), SPREAD_64(192) };

static layer g_layers[3];
static uint8_t g_sprite_buffer[TMNT_SPRITE_RAM_SIZE];  /* the K051960's DMA copy */
/* MOD: what a zoomed sprite has past what its 8 bytes can hold (src/engine/sprites.c): its zoom up and down when it is
   not its zoom across (0: the same), and whether it is behind the front layer; with the sprite's bytes as they were
   then, so that it is only taken for that sprite (copied with the sprites, as the chip's DMA copies them) */
typedef struct
{
	uint8_t zoom_y, behind;
	uint8_t wide, zoom, piece;    /* (WIDE's: the console writes the sprite's x with a tenth bit where the zoom's would
	                                 be, so its zoom and piece are here, mod_sprite_wide; 0 none) */
	uint8_t bytes[8];
} sprite_extra;
static sprite_extra g_sprite_extras[TMNT_SPRITE_RAM_SIZE / 8], g_sprite_extras_buffer[TMNT_SPRITE_RAM_SIZE / 8];

void mod_sprite_extra(unsigned index, unsigned zoom_y, int behind)
{
	if (index >= TMNT_SPRITE_RAM_SIZE / 8u)
		return;
	g_sprite_extras[index].zoom_y = (uint8_t)zoom_y;
	g_sprite_extras[index].behind = behind ? 1u : 0u;
	g_sprite_extras[index].wide = 0u;
	memcpy(g_sprite_extras[index].bytes, &tmnt_board.sprite_ram[8u * index], 8u);
}

/* MOD: a sprite the console's WIDE wrote (console/wide.c, draw_sprites): its x with the tenth bit in byte 6's bit 2,
   its zoom (0: its own size), zoom up and down (0: as across), piece and being behind the front layer here */
void mod_sprite_wide(unsigned index, unsigned zoom, unsigned zoom_y, unsigned piece, int behind)
{
	if (index >= TMNT_SPRITE_RAM_SIZE / 8u)
		return;
	g_sprite_extras[index].zoom_y = (uint8_t)zoom_y;
	g_sprite_extras[index].behind = behind ? 1u : 0u;
	g_sprite_extras[index].wide = 1u;
	g_sprite_extras[index].zoom = (uint8_t)zoom;
	g_sprite_extras[index].piece = (uint8_t)piece;
	memcpy(g_sprite_extras[index].bytes, &tmnt_board.sprite_ram[8u * index], 8u);
}

/* (a sprite of the copy's extras, when they are its) */
static const sprite_extra *extra_of(int offset)
{
	const sprite_extra *extra = &g_sprite_extras_buffer[offset / 8];

	return memcmp(extra->bytes + 1, &g_sprite_buffer[offset + 1], 7u) == 0 ? extra : NULL;
}
static uint16_t g_bitmap[BITMAP_HEIGHT * BITMAP_WIDTH];
static uint32_t g_colours[2 * ALL_PENS + 1];           /* the pens' colours, the shaded ones' after them, and black
                                                          (MOD: all the pens', the extra ones' too) */
static uint8_t g_palette_seen[TMNT_PALETTE_SIZE];      /* the palette RAM g_colours was made from */
static int g_left, g_right, g_left_next, g_right_next;    /* WIDE: the columns drawn more at each side */
static int g_first[3] = { -0x10000, -0x10000, -0x10000 }, g_last[3] = { 0x10000, 0x10000, 0x10000 };
static int g_first_next[3] = { -0x10000, -0x10000, -0x10000 }, g_last_next[3] = { 0x10000, 0x10000, 0x10000 };
                                        /* WIDE: the maps' ends on the screen (the fixed layer's never set) */
#define BLACK_PEN       (2 * ALL_PENS)  /* (WIDE: past a map's end on layer B; black, after the shaded pens) */
static uint32_t g_wide[TMNT_VIDEO_MAX_WIDTH * TMNT_VIDEO_HEIGHT];
static int g_wide_width = TMNT_VIDEO_WIDTH;
static int g_wide_left;    /* (g_left when g_wide was drawn) */
static int g_band_dx, g_band_rows, g_band_dx_next, g_band_rows_next;    /* WIDE: the fixed layer's top rows moved */

uint8_t *tmnt_video_tiles_shown = NULL;
uint8_t *tmnt_video_sprites_shown = NULL;
uint8_t *tmnt_video_tile_palettes = NULL;
uint8_t *tmnt_video_sprite_palettes = NULL;

void tmnt_video_reset(void)
{
	memset(g_layers, 0, sizeof(g_layers));
	g_layers[0].dx = -96;
	g_layers[1].dx = -90;
	g_layers[2].dx = -90;
	for (int index = 0; index < 3; index++)
		g_layers[index].rows = g_layers[index].cols = 1;
	memset(g_sprite_buffer, 0, sizeof(g_sprite_buffer));
	memset(g_sprite_extras, 0, sizeof(g_sprite_extras));
	memset(g_sprite_extras_buffer, 0, sizeof(g_sprite_extras_buffer));
}

/* k052109.cpp's update_scroll, for layers A and B */
void tmnt_video_vblank_end(void)
{
	static const int rows_table[4] = { 1, 1, 32, 256 };
	const uint8_t *ram = tmnt_board.tile_ram;

	for (int map = 0; map < 2; map++)
	{
		const int control = (ram[REG_SCROLL] >> (map * 3)) & 7;
		const int rows = rows_table[control & 3];
		const int cols = (control & 4) ? 64 : 1;
		const uint8_t *scroll_y = &ram[SCROLL_Y | (map ? 0x2000 : 0)];
		const uint8_t *scroll_x = &ram[SCROLL_X | (map ? 0x2000 : 0)];
		layer *target = &g_layers[map + 1];

		if (rows == 1 && cols == 1)
		{
			target->rows = target->cols = 1;
			target->rowscroll[0] = scroll_x[0] + 256 * scroll_x[1];
			target->colscroll[0] = scroll_y[12];
		}
		else if (cols == 1)
		{
			const int y = scroll_y[12];
			const int mask = rows == 256 ? 0xFF : 0xF8;

			target->rows = 256;
			target->cols = 1;
			target->colscroll[0] = y;
			for (int offset = 0; offset < 256; offset++)
				target->rowscroll[(offset + y) & 0xFF] = scroll_x[2 * (offset & mask)] + 256 * scroll_x[2 * (offset & mask) + 1];
		}
		else if (rows == 1)
		{
			const int x = scroll_x[0] + 256 * scroll_x[1];

			target->rows = 1;
			target->cols = 64;
			target->rowscroll[0] = x;
			for (int offset = 0; offset < 64; offset++)
				target->colscroll[(offset + x / 8) & 0x3F] = scroll_y[offset];
		}
		else
		{
			const int step = rows == 256 ? 2 : 16;

			target->rows = rows;
			target->cols = 64;
			for (int offset = 0; offset < rows; offset++)
				target->rowscroll[offset] = scroll_x[step * offset] + 256 * scroll_x[step * offset + 1];
			for (int offset = 0; offset < 64; offset++)
				target->colscroll[offset] = scroll_y[offset];
		}
	}
}

/* tilemap.cpp's effective_rowscroll and effective_colscroll: where the map's pixmap starts on the screen */
static int effective_rowscroll(const layer *map, int index, bool flipped)
{
	int value;

	if (flipped)
		index = map->rows - 1 - index;
	value = flipped ? X_EXTENT - MAP_WIDTH - (map->dx - map->rowscroll[index]) : map->dx - map->rowscroll[index];
	return value < 0 ? MAP_WIDTH - (-value) % MAP_WIDTH : value % MAP_WIDTH;
}

static int effective_colscroll(const layer *map, int index, bool flipped)
{
	int value;

	if (flipped)
		index = map->cols - 1 - index;
	value = flipped ? Y_EXTENT - MAP_HEIGHT - (0 - map->colscroll[index]) : 0 - map->colscroll[index];
	return value < 0 ? MAP_HEIGHT - (-value) % MAP_HEIGHT : value % MAP_HEIGHT;
}

static int wrap(int value, int size)
{
	value %= size;
	return value < 0 ? value + size : value;
}

/* The 8 pens of a row of a tile, or of half a sprite cell's row (four bytes of the ROM, a bit plane each), its
   leftmost pixel's in the lowest nibble */
static uint32_t row_pens(const uint8_t *data)
{
	return k_spread[data[0]] | k_spread[data[1]] << 1 | k_spread[data[2]] << 2 | k_spread[data[3]] << 3;
}

/* A row's pens the other way round (a flip in x) */
static uint32_t pens_reversed(uint32_t pens)
{
	pens = (pens & 0x0F0F0F0Fu) << 4 | (pens >> 4 & 0x0F0F0F0Fu);
	return pens << 24 | (pens & 0xFF00u) << 8 | (pens >> 8 & 0xFF00u) | pens >> 24;
}

/* A whole row's 8 pens onto a line, in the colour whose first pen is 'base' */
static void put_row(uint16_t *line, uint32_t pens, int base)
{
	line[0] = (uint16_t)(base + (pens & 15));
	line[1] = (uint16_t)(base + (pens >> 4 & 15));
	line[2] = (uint16_t)(base + (pens >> 8 & 15));
	line[3] = (uint16_t)(base + (pens >> 12 & 15));
	line[4] = (uint16_t)(base + (pens >> 16 & 15));
	line[5] = (uint16_t)(base + (pens >> 20 & 15));
	line[6] = (uint16_t)(base + (pens >> 24 & 15));
	line[7] = (uint16_t)(base + (pens >> 28));
}

/* A cell of a layer's map: its tile in the ROM and how it shows (k052109.cpp's get_tile_info, tmnt.cpp's callback) */
typedef struct
{
	int index;              /* the cell: its row * 64 + its column; -1 none yet */
	const uint8_t *data;    /* the tile's 8 rows in the ROM */
	int code, colour;
	bool flip_y;            /* its rows upside down */
	bool empty;             /* all its pixels pen 0 */
} tile;

/* MOD: players 5 to 8's labels (5UP to 8UP, in the second row of boxes: src/system/mod_seats.c). The game has the
   label's numbers 1 to 4 only; the game writes the number there in the tall digits the lives are drawn in (top
   half LIVES_DIGIT + n, bottom half 10 on), whose pens are another colour than the label's. Here it is drawn as
   the label's are: the digit 14 rows tall (two of its rows twice), in the label's pens (D for the digit's 8,
   B its shadow), over the box's line where the label's 1 has it. */
#define LABEL_ROW       (HUD_ROW + BOX_ROWS)
#define LIVES_DIGIT     0x110
#define LABEL_PEN       0xD
#define LIVES_PEN       0x8

static const uint8_t *label_digit(int code, int half)
{
	static uint8_t made[10][2][32];
	static int made_from[10][2];
	const int digit = (code - LIVES_DIGIT - 0x10 * half) % TILES;
	const int top = code - 0x10 * half;
	uint8_t pens[16][8];
	int row = 0;

	if (digit < 5 || digit > 8 || top + 0x10 >= TILES)
		return NULL;
	if (made_from[digit][half] == code + 1)
		return made[digit][half];
	/* (the digit's 12 rows, its rows 3 and 7 twice: 14) */
	for (int from = 0; from < 12; from++)
	{
		const uint32_t source = row_pens(&game_tiles[(size_t)(top + 0x10 * (from / 8)) * 32u + (from & 7) * 4u]);

		for (int copies = (from == 3 || from == 7) ? 2 : 1; copies > 0; copies--, row++)
			for (int x = 0; x < 8; x++)
			{
				const int pen = (int)(source >> (4 * x)) & 15;

				pens[row][x] = (uint8_t)(pen == LIVES_PEN ? LABEL_PEN : pen);
			}
	}
	for (; row < 16; row++)
		memset(pens[row], 0, 8);
	/* (the box's line under the label, behind the digit) */
	for (int x = 0; x < 8; x++)
		for (row = 9; row < 12; row++)
			if (pens[row][x] == 0)
				pens[row][x] = row < 11 ? 0xA : 0xB;
	memset(made[digit][half], 0, 32);
	for (row = 0; row < 8; row++)
		for (int x = 0; x < 8; x++)
			for (int plane = 0; plane < 4; plane++)
				made[digit][half][row * 4 + plane] |= (uint8_t)(((pens[8 * half + row][x] >> plane) & 1) << (7 - x));
	made_from[digit][half] = code + 1;
	return made[digit][half];
}

static void tile_of(int map, int index, int attribute, int code, tile *into);

static void take_tile(int map, int index, tile *into)
{
	const uint8_t *ram = tmnt_board.tile_ram;

	/* MOD: a seat whose box is the other game's panel: the turtle game's box is left out there; and all the boxes,
	   both rows, while the boxes are the compact row of eight (draw_compact_seat) */
	if (map == 0 && (index >> 6) >= HUD_ROW && (index & 63) >= HUD_COLUMN && (index & 63) < HUD_COLUMN + 4 * MOD_HUD_COLUMNS
		&& ((g_compact && (index >> 6) < HUD_ROW + 2 * BOX_ROWS)
			|| (g_hud_seats && (index >> 6) < HUD_ROW + BOX_ROWS
				&& ((g_hud_seats >> (((index & 63) - HUD_COLUMN) / MOD_HUD_COLUMNS)) & 1))))
	{
		into->index = index;
		into->code = 0;
		into->colour = 0;
		into->flip_y = false;
		into->data = game_tiles;
		into->empty = true;
		return;
	}
	tile_of(map, index, ram[COLOUR_RAM + map * 0x800 + index],
		ram[CODE_RAM + map * 0x800 + index] + 256 * ram[CODE_RAM_2 + map * 0x800 + index], into);
}

/* A cell's tile from its attribute and code, as the layer's map at 'index' has them (-1: at no place of it) */
static void tile_of(int map, int index, int attribute, int code, tile *into)
{
	const uint8_t *ram = tmnt_board.tile_ram;
	int bank = tmnt_board.char_rom_bank[(attribute & 0x0C) >> 2];
	uint64_t rows[4];

	/* MOD: the turtle's head in a player's box has its seat's colour (the fixed layer's colours 1 to 4 are the
	   four turtles', in their order): the colour of the turtle the player chose instead */
	if (map == 0 && index >= 0 && (index >> 6 == MOD_HEAD_ROW || index >> 6 == MOD_HEAD_ROW + 1))
	{
		const int column = (index & 63) - MOD_HEAD_COLUMN, first = MOD_HEAD_TILE + 0x10 * ((index >> 6) - MOD_HEAD_ROW);

		const int sad = first - MOD_HEAD_TILE + MOD_SAD_TILE;

		if (column >= 0 && column < 36 && column % 9 < 4
			&& (((code & 0xFF) >= first && (code & 0xFF) < first + 8) || ((code & 0xFF) >= sad && (code & 0xFF) < sad + 16)))
		{
			if (mod_player_character[column / 9] < 4)
				attribute = (attribute & 0x1F) | ((mod_player_character[column / 9] + 1) << 5);
			else    /* an extra character's icon goes there: the box's empty inside under it */
				code = (code & ~0xFF) | (MOD_EMPTY_TILE + 0x10 * ((index >> 6) - MOD_HEAD_ROW));
		}
	}
	if (!(ram[REG_ADDRESS_MAP] & 0x40))
		attribute = (attribute & 0xF3) | ((bank & 3) << 2);
	bank >>= 2;
	code |= ((attribute & 0x03) << 8) | ((attribute & 0x10) << 6) | ((attribute & 0x0C) << 9) | (bank << 13);
	into->index = index;
	into->code = code % TILES;
	into->colour = k_colour_base[map] + ((attribute & 0xE0) >> 5);
	into->flip_y = (attribute & 0x02) && (ram[REG_FLIP] & 0x04);
	into->data = &game_tiles[(size_t)into->code * 32u];
	if (map == 0 && index >= 0 && (index >> 6) >= LABEL_ROW && (index >> 6) <= LABEL_ROW + 1 && (index & 63) > HUD_COLUMN
		&& (index & 63) < HUD_COLUMN + 36 && ((index & 63) - HUD_COLUMN) % 9 == 1)
	{
		const uint8_t *made = label_digit(into->code, (index >> 6) - LABEL_ROW);     /* MOD: 5UP to 8UP */

		if (made)
			into->data = made;
	}
	memcpy(rows, into->data, sizeof(rows));
	into->empty = !(rows[0] | rows[1] | rows[2] | rows[3]);
}

/* A row of a tile's as a line shows it: the pens of 'count' of its pixels, the first in the lowest nibble, after
   the 'before' that are left of them on the screen. 'py' is the map's row; 'flipped', the screen turned round */
static uint32_t shown_pens(const tile *cell, int py, bool flipped, int before, int count)
{
	uint32_t pens = row_pens(cell->data + (cell->flip_y ? 7 - (py & 7) : py & 7) * 4);

	if (flipped)
		pens = pens_reversed(pens);    /* (the map's columns from right to left) */
	pens >>= 4 * before;
	return count < 8 - before ? pens & ((1u << (4 * count)) - 1u) : pens;
}

/* Those pens onto a line in the colour whose first pen is 'base': all of them, or those that are not pen 0 */
static void put_pens(uint16_t *line, uint32_t pens, int count, int base, bool opaque)
{
	if (count == 8 && (opaque || ((pens | pens >> 1 | pens >> 2 | pens >> 3) & 0x11111111u) == 0x11111111u))
		put_row(line, pens, base);    /* (a whole row, none of its pixels left out) */
	else if (opaque)
		for (int pixel = 0; pixel < count; pixel++, pens >>= 4)
			line[pixel] = (uint16_t)(base + (pens & 15));
	else
		for (; pens; pens >>= 4, line++)
			if (pens & 15)
				*line = (uint16_t)(base + (pens & 15));
}

/* The screen's columns the layer 'map' shows on a line, 'from' to 'to' (none: from past to), and how far right of
   its place the map is drawn there: all the columns drawn, WIDE's sides with them, but only the board's 320, moved,
   on the fixed layer's band (WIDE: tmnt_video_set_fixed_band), and up to the map's ends
   (tmnt_video_set_layer_window) */
static int layer_columns(int map, bool banded, int *from, int *to)
{
	const int moved = banded ? g_band_dx : 0;

	*from = CLIP_LEFT - g_left;
	*to = CLIP_RIGHT + g_right;
	if (banded)
	{
		*from = *from > CLIP_LEFT + moved ? *from : CLIP_LEFT + moved;
		*to = *to < CLIP_RIGHT + moved ? *to : CLIP_RIGHT + moved;
	}
	*from = *from > g_first[map] ? *from : g_first[map];
	*to = *to < g_last[map] ? *to : g_last[map];
	return moved;
}

/* WIDE: black on a line of the layer drawn whole, past the map's ends */
static void black_past(uint16_t *line, int from, int to)
{
	const int first = CLIP_LEFT - g_left, last = CLIP_RIGHT + g_right;

	for (int x = first; x < from && x <= last; x++)
		line[x] = BLACK_PEN;
	for (int x = to + 1 > first ? to + 1 : first; x <= last; x++)
		line[x] = BLACK_PEN;
}

/* A layer with one scroll, a tile at a time: the screen's lines 'top' to 'bottom', its columns 'from' to 'to', the
   screen's (x, y) showing the map's (x - scroll_x, y - scroll_y), turned round when 'flipped' */
static void draw_tiles(int map, bool opaque, bool flipped, int top, int bottom, int from, int to, int scroll_x,
	int scroll_y)
{
	const int first_px = wrap(from - scroll_x, MAP_WIDTH);

	for (int y = top, lines; y <= bottom; y += lines)
	{
		int py = wrap(y - scroll_y, MAP_HEIGHT), px = first_px;

		/* the lines that cross this row of tiles: down the tiles' rows, or up them when flipped */
		if (flipped)
			py = MAP_HEIGHT - 1 - py;
		lines = flipped ? (py & 7) + 1 : 8 - (py & 7);
		lines = lines < bottom - y + 1 ? lines : bottom - y + 1;
		for (int x = from, count; x <= to; x += count, px = (px + count) & (MAP_WIDTH - 1))
		{
			const int before = px & 7;    /* (the tile's pixels left of these) */
			uint16_t *line = &g_bitmap[y * BITMAP_WIDTH + BITMAP_LEFT + x];
			tile cell;

			count = 8 - before < to - x + 1 ? 8 - before : to - x + 1;
			take_tile(map, (py >> 3) * 64 + ((flipped ? MAP_WIDTH - 1 - px : px) >> 3), &cell);
			if (cell.empty && !opaque)
				continue;
			for (int row = 0; row < lines; row++, line += BITMAP_WIDTH)
				put_pens(line, shown_pens(&cell, flipped ? py - row : py + row, flipped, before, count), count,
					cell.colour * 16, opaque);
		}
	}
}

/* k052109's tilemap_draw: the map 'map' over the bitmap, all its pixels or only those that are not pen 0 */
static void draw_layer(int map, bool opaque)
{
	const layer *scroll = &g_layers[map];
	const bool flipped = (tmnt_board.tile_ram[REG_FLIP] & 0x01) != 0;
	const int band_rows = map == 0 ? g_band_rows : 0;    /* (the first lines, the fixed layer's band's) */
	int rowscroll[MAP_HEIGHT], colscroll[MAP_WIDTH / 8];
	tile tiles[MAP_WIDTH / 8];    /* the cell drawn last at each column of the map: the next line's too, most times */
	bool same_rows = true, same_cols = true;
	int rows, cols;

	for (int index = 0; index < scroll->rows; index++)
	{
		rowscroll[index] = effective_rowscroll(scroll, index, flipped);
		same_rows = same_rows && rowscroll[index] == rowscroll[0];
	}
	for (int index = 0; index < scroll->cols; index++)
	{
		colscroll[index] = effective_colscroll(scroll, index, flipped);
		same_cols = same_cols && colscroll[index] == colscroll[0];
	}
	/* (k052109's tile_blitter takes the scroll of both rows and columns; else tilemap.cpp, which treats a
	   scroll whose rows, or columns, are all the same as one) */
	const bool mixed = scroll->rows > 1 && scroll->cols > 1;
	rows = same_rows ? 1 : scroll->rows;
	cols = same_cols ? 1 : scroll->cols;

	if (!mixed && rows == 1 && cols == 1 && !tmnt_video_tiles_shown)
	{
		/* one scroll: a tile at a time, the band's lines and then the rest (what was shown is marked a line at a
		   time, below: tmnt_video_tile_palettes keeps each code's last pixel's, in the order of the lines) */
		for (int part = 0; part < 2; part++)
		{
			const int top = part == 0 ? CLIP_TOP : CLIP_TOP + band_rows;
			const int bottom = part == 0 ? CLIP_TOP + band_rows - 1 : CLIP_BOTTOM;
			int from, to;
			const int moved = layer_columns(map, part == 0, &from, &to);

			for (int y = top; opaque && y <= bottom; y++)
				black_past(&g_bitmap[y * BITMAP_WIDTH + BITMAP_LEFT], from, to);
			if (from <= to)
				draw_tiles(map, opaque, flipped, top, bottom, from, to, moved + rowscroll[0], colscroll[0]);
		}
		return;
	}
	for (int column = 0; column < MAP_WIDTH / 8; column++)
		tiles[column].index = -1;
	for (int y = CLIP_TOP; y <= CLIP_BOTTOM; y++)
	{
		uint16_t *line = &g_bitmap[y * BITMAP_WIDTH + BITMAP_LEFT];
		int from, to;    /* the screen's columns the map shows on this line */
		const int moved = layer_columns(map, y < CLIP_TOP + band_rows, &from, &to);
		int row_scroll, start_x = 0, line_py = 0, px;
		bool by_column = false;    /* the map's row is each column's own (its scroll) */

		if (opaque)
			black_past(line, from, to);
		if (from > to)
			continue;
		if (mixed)
		{
			const int band = y / (MAP_HEIGHT / scroll->rows);

			start_x = scroll->rowscroll[flipped ? scroll->rows - 1 - band : band] & ~7;
			if (!flipped)
				start_x = -start_x;
			row_scroll = rowscroll[band];
			by_column = true;
		}
		else if (rows == 1 && cols == 1)
		{
			row_scroll = rowscroll[0];
			line_py = wrap(y - colscroll[0], MAP_HEIGHT);
		}
		else if (cols == 1)
		{
			line_py = wrap(y - colscroll[0], MAP_HEIGHT);
			row_scroll = rowscroll[line_py / (MAP_HEIGHT / rows)];
		}
		else
		{
			row_scroll = rowscroll[0];
			by_column = true;
		}
		/* the line, the part of a tile's row at a time: 'count' pixels from the map's column px on */
		px = wrap(from - moved - row_scroll, MAP_WIDTH);
		for (int x = from, count; x <= to; x += count, px = (px + count) & (MAP_WIDTH - 1))
		{
			const int before = px & 7;    /* (the row's pixels left of these) */
			int py = line_py, column = px >> 3;
			uint32_t pens;
			tile *cell;

			count = 8 - before < to - x + 1 ? 8 - before : to - x + 1;
			if (by_column)
				py = wrap(y - colscroll[mixed ? ((start_x + (px & ~7)) >> 3) & 0x3F : px / (MAP_WIDTH / cols)], MAP_HEIGHT);
			if (flipped)
			{
				column = (MAP_WIDTH - 1 - px) >> 3;
				py = MAP_HEIGHT - 1 - py;
			}
			cell = &tiles[column];
			if (cell->index != (py >> 3) * 64 + column)
				take_tile(map, (py >> 3) * 64 + column, cell);
			if (cell->empty && !opaque)
				continue;
			pens = shown_pens(cell, py, flipped, before, count);
			put_pens(&line[x], pens, count, cell->colour * 16, opaque);
			if (pens && tmnt_video_tiles_shown)
			{
				tmnt_video_tiles_shown[cell->code] |= (uint8_t)(1 << map);
				if (tmnt_video_tile_palettes)
					tmnt_video_tile_palettes[cell->code] = (uint8_t)cell->colour;
			}
		}
	}
}

/* drawgfx's transtable for one cell (k051960's spritelayout_reverse: 16 x 16 pixels in four 8 x 8 quarters): pen 0
   left out, pen 15 a shadow when the sprite casts one; a row at a time, its 16 pens in one number */
static void draw_cell(int code, int colour, bool flip_x, bool flip_y, int left, int top, bool shadow)
{
	/* MOD: the codes past the sprite ROM's are the extra bank's */
	const uint8_t *data = code >= SPRITES ? mod_cell_pixels((code - SPRITES) % (3 * SPRITES))     /* (MOD: or its twin, data.h) */
		: &game_sprites[(size_t)code * 128u];
	/* (the cell's columns on the screen) */
	const int first = CLIP_LEFT - g_left - left > 0 ? CLIP_LEFT - g_left - left : 0;
	const int last = CLIP_RIGHT + g_right - left < 15 ? CLIP_RIGHT + g_right - left : 15;
	const int base = colour * 16;
	bool shown = false;

	if (first > last)
		return;
	for (int y = 0; y < 16; y++)
	{
		const int screen_y = top + y, row = flip_y ? 15 - y : y;
		const uint8_t *halves = data + (row & 8) * 8 + (row & 7) * 4;
		uint64_t pens;
		uint16_t *pixel;

		if (screen_y < CLIP_TOP || screen_y > CLIP_BOTTOM)
			continue;
		pens = row_pens(halves) | (uint64_t)row_pens(halves + 32) << 32;
		if (!pens)
			continue;
		if (flip_x)
			pens = (uint64_t)pens_reversed((uint32_t)pens) << 32 | pens_reversed((uint32_t)(pens >> 32));
		pens >>= 4 * first;
		if (last < 15)
			pens &= ((uint64_t)1 << (4 * (last - first + 1))) - 1u;
		if (!pens)
			continue;
		shown = true;
		pixel = &g_bitmap[screen_y * BITMAP_WIDTH + BITMAP_LEFT + left + first];
		for (; pens; pens >>= 4, pixel++)
		{
			const int pen = (int)(pens & 15);

			if (!pen)
				continue;
			if (pen == 15 && shadow)
			{
				if (*pixel < ALL_PENS)
					*pixel = (uint16_t)(*pixel + ALL_PENS);
			}
			else
				*pixel = (uint16_t)(base + pen);
		}
	}
	if (shown && tmnt_video_sprites_shown && code < SPRITES)
	{
		tmnt_video_sprites_shown[code % SPRITES] = 1;
		if (tmnt_video_sprite_palettes)
			tmnt_video_sprite_palettes[code % SPRITES] = (uint8_t)colour;
	}
}

static const int x_offset[8] = { 0, 1, 4, 5, 16, 17, 20, 21 };
static const int y_offset[8] = { 0, 2, 8, 10, 32, 34, 40, 42 };

/* MOD: a sprite of the extra bank's cells drawn bigger or smaller, as the other game's sprite chip (the K053247)
   draws one: by a zoom of which 40 is the sprite's own size and a smaller number is bigger (20 twice, 80 half), about
   its middle, each of its cells as many pixels as the zoom makes of its 16, placed so that they meet (MAME's
   k053247_draw_yxloop_gx and drawgfx's zoom, which simpsons-decomp's runtime/src/video.c has too). The board's own
   sprite chip can only make a sprite smaller, and the turtle game never does: its zoom bits (2 to 7 of the sprite's
   bytes 4 and 6) carry this zoom, for the extra bank's cells and, on the choice of characters with eight players,
   for the board's pictures; the sprite's place is that of its middle. */
static void draw_cell_zoomed(int cell, int colour, bool flip_x, bool flip_y, int left, int top, int wide, int high, bool shadow)
{
	const uint8_t *cells = cell >= SPRITES ? mod_cell_pixels((cell - SPRITES) % (3 * SPRITES))
		: &game_sprites[(size_t)cell * 128u];
	const int base = colour * 16;
	int32_t dx, dy, right, bottom, source_x = 0, source_y = 0;

	if (wide < 1 || high < 1)
		return;
	dx = (16 << 16) / wide;
	dy = (16 << 16) / high;
	right = left + wide - 1;
	/* (the picture's columns: the board's, and WIDE's sides) */
	if (left > CLIP_RIGHT + g_right || right < CLIP_LEFT - g_left)
		return;
	if (left < CLIP_LEFT - g_left)
	{
		source_x = (CLIP_LEFT - g_left - left) * dx;
		left = CLIP_LEFT - g_left;
	}
	if (right > CLIP_RIGHT + g_right)
		right = CLIP_RIGHT + g_right;
	bottom = top + high - 1;
	if (top > CLIP_BOTTOM || bottom < CLIP_TOP)
		return;
	if (top < CLIP_TOP)
	{
		source_y = (CLIP_TOP - top) * dy;
		top = CLIP_TOP;
	}
	if (bottom > CLIP_BOTTOM)
		bottom = CLIP_BOTTOM;
	if (flip_x)
	{
		source_x = (int32_t)(wide - 1) * dx - source_x;
		dx = -dx;
	}
	if (flip_y)
	{
		source_y = (int32_t)(high - 1) * dy - source_y;
		dy = -dy;
	}
	for (int y = top; y <= bottom; y++, source_y += dy)
	{
		const int row = (source_y >> 16) & 15;
		const uint8_t *halves = cells + (row & 8) * 8 + (row & 7) * 4;
		const uint64_t pens = row_pens(halves) | (uint64_t)row_pens(halves + 32) << 32;
		uint16_t *line = &g_bitmap[y * BITMAP_WIDTH + BITMAP_LEFT + left];
		int32_t sx = source_x;

		if (!pens)
			continue;
		for (int x = 0; x <= right - left; x++, sx += dx)
		{
			const int pen = (int)((pens >> (4 * ((sx >> 16) & 15))) & 15);

			if (!pen)
				continue;
			if (pen == 15 && shadow)
			{
				if (line[x] < ALL_PENS)
					line[x] = (uint16_t)(line[x] + ALL_PENS);
			}
			else
				line[x] = (uint16_t)(base + pen);
		}
	}
}

/* ('piece': a sprite of that game's that is not one of this board's sizes is two or four here, side by side or one
   above another; 0 for a whole one, else which of them this is (1 and 2 the two, 3 to 6 the four, 8 more when they
   are one above another). The middle given is then the whole sprite's, and this piece's cells are drawn where
   they are in it, so the pieces meet as the cells of one sprite do.) */
static void draw_zoomed(int code, int colour, bool flip_x, bool flip_y, int w, int h, int middle_x, int middle_y, bool shadow, int value,
	int piece, int value_y)
{
	const int zoom = (0x400000 + (value >> 1)) / value;     /* (16.16: 10000 its own size) */
	const int zoom_y = value_y ? (0x400000 + (value_y >> 1)) / value_y : zoom;      /* (MOD: up and down, when not as across) */
	const int count = !piece ? 1 : (piece & 7) >= 3 ? 4 : 2, index = !piece ? 0 : (piece & 7) - (count == 4 ? 3 : 1);
	const bool down = (piece & 8) != 0;
	const int all_w = down ? w : count * w, all_h = down ? count * h : h, from_x = down ? 0 : index * w, from_y = down ? index * h : 0;
	const int ox = middle_x - ((zoom * all_w) >> 13), oy = middle_y - ((zoom_y * all_h) >> 13);

	for (int y = 0; y < h; y++)
	{
		const int sy = oy + ((zoom_y * (from_y + y) + (1 << 11)) >> 12), high = oy + ((zoom_y * (from_y + y + 1) + (1 << 11)) >> 12) - sy;

		for (int x = 0; x < w; x++)
		{
			const int sx = ox + ((zoom * (from_x + x) + (1 << 11)) >> 12), wide = ox + ((zoom * (from_x + x + 1) + (1 << 11)) >> 12) - sx;

			draw_cell_zoomed(code + x_offset[flip_x ? w - 1 - x : x] + y_offset[flip_y ? h - 1 - y : y], colour, flip_x, flip_y,
				sx, sy, wide, high, shadow);
		}
	}
}

/* k051960_sprites_draw, as tmnt.cpp calls it (no priority buffer, priorities 0 to 0) */
/* MOD: which of the sprites a pass draws: all of them (0), those that are behind the front layer (1), the others (2).
   One of the extra bank's that is not zoomed is behind the front layer when bit 7 of its byte 4 is set (the stage
   of the other game's, whose enemies in a doorway are behind the shop's front) */
static int g_sprite_pass;

static void draw_sprites(void)
{
	static const int width[8] = { 1, 2, 1, 2, 4, 2, 4, 8 };
	static const int height[8] = { 1, 1, 2, 2, 2, 4, 4, 8 };
	int sorted[128];

	for (int index = 0; index < 128; index++)
		sorted[index] = -1;
	for (int offset = 0; offset < TMNT_SPRITE_RAM_SIZE; offset += 8)
		if (g_sprite_buffer[offset] & 0x80)
			sorted[g_sprite_buffer[offset] & 0x7F] = offset;

	for (int priority = 0; priority < 128; priority++)
	{
		const uint8_t *sprite;
		const sprite_extra *extra;
		int code, colour, size, w, h, ox, oy;
		bool shadow, flip_x, flip_y;

		if (sorted[priority] < 0)
			continue;
		sprite = &g_sprite_buffer[sorted[priority]];
		/* (MOD: WIDE's sprites have the x's tenth bit in byte 6's bit 2, a zoom's bits 3 to 7 clear: the console's
		   zoomed ones have theirs in the side table) */
		const bool wide_now = g_left || g_right;
		const uint8_t zoom_bits = wide_now ? sprite[6] & 0xF8 : sprite[6] & 0xFC;

		extra = zoom_bits != 0 || wide_now ? extra_of(sorted[priority]) : NULL;
		const bool wide_extra = extra && extra->wide;
		const int zoom_value = wide_extra ? extra->zoom : zoom_bits ? (sprite[6] & 0xFC) | ((sprite[4] >> 2) & 3) : 0;
		const bool behind = wide_extra ? extra->behind != 0
			: (zoom_bits == 0 && !wide_now && (sprite[4] & 0x80) != 0) || (extra && extra->behind);

		if (g_sprite_pass && (g_sprite_pass == 1) != behind)
			continue;
		code = sprite[2] + ((sprite[1] & 0x1F) << 8);
		colour = sprite[3];
		shadow = !(tmnt_board.shadow_config & 4) && ((tmnt_board.shadow_config & 2) || (colour & 0x80));
		/* tmnt.cpp's sprite callback */
		code |= (colour & 0x10) << 9;
		/* MOD: the colour's bits 5 and 6 are two more bits of the code, the extra bank's cells, which has palette rows
		   of its own */
		code |= (colour & 0x60) << 9;
		if (code >= SPRITES)
		{
			/* (the extra palette's row: in its first page, the board's palette's rows it has no use for; in another,
			   the pens past the board's) */
			const int raw = mod_pages[(code - SPRITES) % (3 * SPRITES)], page = raw % MOD_PAGES;

			if (raw == MOD_MARKER_PAGE)     /* (players 5 to 8's markers: rows of their own) */
				colour = MARKER_PEN / 16 + (colour & 0x03);
			else if (raw == MOD_BOARD_PAGE) /* (the board's own rows, as a cell of the sprite ROM's: a turtle's colours) */
				colour = k_sprite_colour_base + (colour & 0x0F);
			else
				colour = (page ? PENS / 16 + 16 * (page - 1) : MOD_PALETTE_ROW) + (colour & 0x0F);
		}
		else
			colour = k_sprite_colour_base + (colour & 0x0F);
		size = (sprite[1] & 0xE0) >> 5;
		w = width[size];
		h = height[size];
		if (w >= 2) code &= ~0x01;
		if (h >= 2) code &= ~0x02;
		if (w >= 4) code &= ~0x04;
		if (h >= 4) code &= ~0x08;
		if (w >= 8) code &= ~0x10;
		if (h >= 8) code &= ~0x20;
		ox = (256 * sprite[6] + sprite[7]) & 0x1FF;
		if (wide_now && (wide_extra || !zoom_bits))
		{
			/* (WIDE: the tenth bit, x from -256 to 767, no wrap at 512) */
			ox |= (sprite[6] & 0x04) << 7;
			if (ox >= 768)
				ox -= 1024;
		}
		oy = 256 - ((256 * sprite[4] + sprite[5]) & 0x1FF) - mod_stage_sprite_dy();    /* (MOD: Dreamland's bob) */
		flip_x = (sprite[6] & 0x02) != 0;
		flip_y = (sprite[4] & 0x02) != 0;
		/* (the zoom bits, 2-7 of bytes 4 and 6: tmnt never sets them, so the cells keep their 16 pixels) */
		if (tmnt_board.sprite_control & 0x08)
		{
			ox = 512 - 16 * w - ox;
			oy = 256 - 16 * h - oy;
			flip_x = !flip_x;
			flip_y = !flip_y;
		}
		if (zoom_value != 0)    /* MOD: bigger or smaller: one of the extra bank's, or a picture of eight (src/system/mod_select.c) */
		{
			/* (the zoom: its top six bits in byte 6's, its low two in byte 4's, whose top four say which piece of a
			   sprite this is; the place is the sprite's as if it were its own size about its middle, or about the
			   middle of the sprite it is a piece of. WIDE's: all in the side table, the x of ten bits) */
			draw_zoomed(code, colour, flip_x, flip_y, w, h, (wide_extra ? ox + 8 * w : (ox + 8 * w) & 0x1FF) - 96, oy + 8 * h,
				shadow, zoom_value, wide_extra ? extra->piece : sprite[4] >> 4, extra ? extra->zoom_y : 0);
			continue;
		}
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++)
			{
				const int cell = code + x_offset[flip_x ? w - 1 - x : x] + y_offset[flip_y ? h - 1 - y : y];

				draw_cell(cell, colour, flip_x, flip_y, (g_left || g_right ? ox + 16 * x : (ox + 16 * x) & 0x1FF) - 96,
					oy + 16 * y, shadow);
			}
	}
}

static uint8_t pal5bit(int value)
{
	return (uint8_t)((value << 3) | (value >> 2));
}

static uint8_t shade(uint8_t component)
{
	const int value = (int)((float)component * SHADOW_FACTOR);

	return (uint8_t)(value < 0 ? 0 : value > 255 ? 255 : value);
}

/* The pens' colours from the palette RAM, the entries that changed since the last frame drawn: all of them the
   first time (the RAM seen and the colours start as zeroes, which are each other's) */
static void update_colours(void)
{
	const uint8_t *palette = tmnt_board.palette;

	if (memcmp(g_palette_seen, palette, sizeof(g_palette_seen)) == 0)
		return;
	for (int entry = 0; entry < PENS; entry++)
	{
		const int raw = palette[entry * 2] << 8 | palette[entry * 2 + 1];
		const uint8_t red = pal5bit(raw & 0x1F), green = pal5bit((raw >> 5) & 0x1F), blue = pal5bit((raw >> 10) & 0x1F);

		if (g_palette_seen[entry * 2] == palette[entry * 2] && g_palette_seen[entry * 2 + 1] == palette[entry * 2 + 1])
			continue;
		g_colours[entry] = (uint32_t)red << 16 | (uint32_t)green << 8 | blue;
		g_colours[ALL_PENS + entry] = (uint32_t)shade(red) << 16 | (uint32_t)shade(green) << 8 | shade(blue);
	}
	memcpy(g_palette_seen, palette, sizeof(g_palette_seen));
}

/* MOD: players 5 to 8's markers' colours (src/system/mod_seats.c): the board's rows of the four's markers (its
   sprite rows 0 to 3, which the game sets: the bubble's green and black the same in all four), each with the
   number's two pens (B, and A its shadow) a colour none of the four's has, so that no two of the eight are alike */
static void update_marker_colours(void)
{
	static const uint8_t k_numbers[4][2][3] = {
		{ { 160, 255, 0 }, { 88, 150, 0 } },            /* 5UP lime */
		{ { 255, 255, 255 }, { 148, 148, 164 } },       /* 6UP white */
		{ { 0, 255, 164 }, { 0, 148, 98 } },            /* 7UP mint */
		{ { 255, 140, 205 }, { 172, 74, 131 } },        /* 8UP pink */
	};

	for (int row = 0; row < 4; row++)
		for (int pen = 0; pen < 16; pen++)
		{
			const int to = MARKER_PEN + 16 * row + pen, from = 16 * (k_sprite_colour_base + row) + pen;

			if (pen == 0xA || pen == 0xB)
			{
				const uint8_t *colour = k_numbers[row][pen == 0xA];

				g_colours[to] = (uint32_t)colour[0] << 16 | (uint32_t)colour[1] << 8 | colour[2];
				g_colours[ALL_PENS + to] = (uint32_t)shade(colour[0]) << 16 | (uint32_t)shade(colour[1]) << 8 | shade(colour[2]);
			}
			else
			{
				g_colours[to] = g_colours[from];
				g_colours[ALL_PENS + to] = g_colours[ALL_PENS + from];
			}
		}
}

/* MOD: players 5 to 8's colours in the compact row of boxes (draw_compact_seat): the fixed layer's colour row of
   the box of the four of the same column (rows 1 to 4), its own colours, pens 1 to 5 its bar's (darkest to
   palest; the score's digits 1 and 2), 9 a darker one and 13 its label's, made those of the seat's marker
   (update_marker_colours): lime, white, mint and pink; the rest (white, black, greys, the lives' green) kept */
#define SEAT_PENS 7
static void update_seat_colours(void)
{
	static const uint8_t k_pens[SEAT_PENS] = { 1, 2, 3, 4, 5, 9, 13 };
	static const uint8_t k_colours[4][SEAT_PENS][3] = {
		{ { 96, 196, 0 }, { 130, 228, 0 }, { 168, 250, 40 }, { 204, 255, 128 }, { 228, 255, 188 }, { 56, 108, 0 }, { 160, 255, 0 } },
		{ { 150, 150, 170 }, { 188, 188, 204 }, { 214, 214, 226 }, { 234, 234, 242 }, { 250, 250, 255 }, { 100, 100, 116 }, { 255, 255, 255 } },
		{ { 0, 196, 118 }, { 0, 228, 148 }, { 64, 255, 180 }, { 150, 255, 210 }, { 200, 255, 230 }, { 0, 110, 70 }, { 0, 255, 164 } },
		{ { 255, 84, 166 }, { 255, 128, 194 }, { 255, 160, 210 }, { 255, 200, 230 }, { 255, 226, 242 }, { 150, 40, 100 }, { 255, 140, 205 } },
	};

	for (int seat = 0; seat < 4; seat++)
	{
		for (int pen = 0; pen < 16; pen++)
		{
			g_colours[SEAT_PEN + 16 * seat + pen] = g_colours[16 * (k_colour_base[0] + 1 + seat) + pen];
			g_colours[ALL_PENS + SEAT_PEN + 16 * seat + pen] = g_colours[ALL_PENS + 16 * (k_colour_base[0] + 1 + seat) + pen];
		}
		for (int at = 0; at < SEAT_PENS; at++)
		{
			const uint8_t *colour = k_colours[seat][at];
			const int to = SEAT_PEN + 16 * seat + k_pens[at];

			g_colours[to] = (uint32_t)colour[0] << 16 | (uint32_t)colour[1] << 8 | colour[2];
			g_colours[ALL_PENS + to] = (uint32_t)shade(colour[0]) << 16 | (uint32_t)shade(colour[1]) << 8 | shade(colour[2]);
		}
	}
}

/* MOD, A TRIAL: a layer of the other game's first stage's backdrop (runtime/src/mod_stage.c), in place of one of the
   area's own two. That game's frame shows its map from where its scroll is, and its scroll starts at 0 across and
   16 down; the turtle game's first area's back layer starts 32 across, and that is taken for the scroll here, kept
   within the map. The back layer is drawn over black, the front one where its pens are not 0. */
static void draw_stage_layer(const mod_stage_view *stage, int which, bool opaque)
{
	const int wide = 8 * stage->width, high = 8 * stage->height;
	const int scroll_x = mod_stage_scroll_x(stage) + stage->layer_dx[which];
	/* (the camera's y, as the layer's is 272 less it: src/system/mod_simpsons_stage.c) */
	const int camera_y = 272 - stage->y < 0 ? 0 : 272 - stage->y > high - 224 ? high - 224 : 272 - stage->y;
	const int scroll_y = camera_y + stage->shake + stage->layer_dy[which];

	for (int y = CLIP_TOP; y <= CLIP_BOTTOM; y++)
	{
		const int map_y = stage->layer_wrap[which] ? ((y - 16 + scroll_y) % high + high) % high
			: y - 16 + scroll_y < 0 ? 0 : y - 16 + scroll_y >= high ? high - 1 : y - 16 + scroll_y;
		const uint8_t *cells = stage->layer[which] + 2 * (map_y >> 3) * stage->width;
		uint16_t *line = &g_bitmap[y * BITMAP_WIDTH + BITMAP_LEFT];

		for (int x = CLIP_LEFT - g_left; x <= CLIP_RIGHT + g_right; x++)    /* (WIDE's sides too) */
		{
			const int map_x = x + scroll_x;

			if (map_x < 0 || map_x >= wide)
			{
				if (opaque)
					line[x] = STAGE_PEN;    /* (past the map's ends: black) */
				continue;
			}
			int row_y = map_y;
			const uint8_t *row_cells = cells;

			if (which == 1 && stage->lift != 0 && map_x >= stage->lift_from)        /* (its part that rises, nothing
			                                                                           under it: mod_stage_lift) */
			{
				row_y = y - 16 + scroll_y + stage->lift;
				if (row_y < 0 || row_y >= high)
					continue;
				row_cells = stage->layer[which] + 2 * (row_y >> 3) * stage->width;
			}
			const int cell = row_cells[2 * (map_x >> 3)] << 8 | row_cells[2 * (map_x >> 3) + 1];
			const int pen = (cell & 0xFFF) < stage->tiles ? stage->cells[64 * (cell & 0xFFF) + 8 * (row_y & 7) + (map_x & 7)] & 15 : 0;

			if (pen)
				line[x] = (uint16_t)(STAGE_PEN + 16 * (cell >> 12) + pen);
			else if (opaque)
				line[x] = STAGE_PEN;            /* (its first pen, which no tile shows: black) */
		}
	}
}

/* MOD: a picture of the other game's stage's in its layers' place (Krustyland's cliff scene), its left at the screen's,
   its rows going round as they scroll up */
static int picture_pen(const mod_stage_view *stage, int which, int x, int y)
{
	const int wide = 8 * stage->picture_width[which], high = 8 * stage->picture_height[which];
	const uint8_t *cell;
	int tile, row, pen;

	if (x < 0 || x >= wide || y < 0 || y >= high)
		return 0;
	cell = stage->picture[which] + 4 * ((y >> 3) * stage->picture_width[which] + (x >> 3));
	tile = cell[0] << 8 | cell[1];
	row = cell[2];
	pen = tile < stage->tiles ? stage->cells[64 * tile + 8 * (y & 7) + (x & 7)] & 15 : 0;
	return pen ? 16 * row + pen : 0;
}

static void draw_stage_picture(const mod_stage_view *stage)
{
	const int which = stage->picture_on - 1, wide = 8 * stage->picture_width[which], high = 8 * stage->picture_height[which];

	if (stage->picture_cell == 4)   /* (Springfield Butte's: its cells' tiles 16 bits, a picture over it, the sky) */
	{
		for (int y = CLIP_TOP; y <= CLIP_BOTTOM; y++)
		{
			uint16_t *line = &g_bitmap[y * BITMAP_WIDTH + BITMAP_LEFT];

			for (int x = CLIP_LEFT - g_left; x <= CLIP_RIGHT + g_right; x++)
			{
				/* (that game's 288 columns, 16 in from the board's left as there, black at their sides) */
				const int map_x = x - 16 + stage->picture_x, map_y = y - 16 + stage->picture_y;
				const int front_x = x - 16 + stage->picture_front_x, front_y = y - 16 + stage->picture_front_y;
				/* (the family not played left out of the picture over the other, each its place's cells, as that
				   game's absent_player_blanks: mod_stage_blank) */
				bool blanked = false;

				for (int member = 0; member < 4 && stage->picture_blank; member++)
					if ((stage->picture_blank & (1 << member)) != 0 && (front_x >> 3) >= stage->blank_rect[member][0]
						&& (front_x >> 3) < stage->blank_rect[member][0] + stage->blank_rect[member][2]
						&& (front_y >> 3) >= stage->blank_rect[member][1] && (front_y >> 3) < stage->blank_rect[member][1] + stage->blank_rect[member][3])
						blanked = true;
				const int front_wide = stage->picture_front ? 8 * stage->picture_width[stage->picture_front - 1] : 0;
				/* (a picture narrower than the screen goes round across, as the tile RAM there: a bonus stage's TV) */
				int pen = stage->picture_front && !blanked ? picture_pen(stage, stage->picture_front - 1,
					front_wide && front_wide < 288 ? ((front_x % front_wide) + front_wide) % front_wide : front_x, front_y) : 0;
				/* (a bonus stage's: the back one going round across, its sides made where the screen goes past its
				   288 columns, round its map's end at the left: mod/tools/build_stage.py, BONUS_SIDES) */
				const int back_x = stage->picture_wide ? ((map_x + (stage->wave_on ? stage->wave[y & 255] : 0)) % wide + wide) % wide
					: map_x + (stage->wave_on ? stage->wave[y & 255] : 0);

				if (pen == 0)   /* (the back one's lines put across by Dreamland's wave) */
					pen = picture_pen(stage, which, back_x, map_y);
				if (!stage->picture_wide && (x - 16 < 0 || x - 16 >= 288 || map_x < 0 || map_x >= wide))
					line[x] = STAGE_PEN;    /* (WIDE: black at its sides) */
				else
					line[x] = (uint16_t)(pen ? STAGE_PEN + pen : stage->picture_sky >= 0 ? STAGE_PEN + 16 * stage->picture_sky : STAGE_PEN);
			}
		}
		return;
	}
	for (int y = CLIP_TOP; y <= CLIP_BOTTOM; y++)
	{
		const int map_y = ((y - 16 + stage->picture_y) % high + high) % high;
		const uint8_t *cells = stage->picture[which] + 2 * (map_y >> 3) * stage->picture_width[which];
		uint16_t *line = &g_bitmap[y * BITMAP_WIDTH + BITMAP_LEFT];

		for (int x = CLIP_LEFT - g_left; x <= CLIP_RIGHT + g_right; x++)
		{
			const int map_x = x % wide;

			if (x < 0 || x >= wide)
			{
				line[x] = STAGE_PEN;    /* (WIDE: black at its sides) */
				continue;
			}
			const int cell = cells[2 * (map_x >> 3)] << 8 | cells[2 * (map_x >> 3) + 1];
			const int pen = (cell & 0xFFF) < stage->tiles ? stage->cells[64 * (cell & 0xFFF) + 8 * (map_y & 7) + (map_x & 7)] & 15 : 0;

			line[x] = (uint16_t)(pen ? STAGE_PEN + 16 * (cell >> 12) + pen : STAGE_PEN);
		}
	}
}

/* MOD: a bonus stage's fixed layer (its results' boxes, their texts and points; its title card's HIT BUTTONS), over
   its pictures and over the sprites, as that game's fixed layer is in front of all (its balloons, its figures) */
static void draw_stage_fix(const mod_stage_view *stage)
{
	if (!stage->fix_on || stage->picture_cell != 4)
		return;
	for (int y = CLIP_TOP; y <= CLIP_BOTTOM; y++)
	{
		uint16_t *line = &g_bitmap[y * BITMAP_WIDTH + BITMAP_LEFT];

		if (y - 16 < 0 || ((y - 16) >> 3) >= MOD_FIX_ROWS)
			continue;
		for (int x = CLIP_LEFT - g_left; x <= CLIP_RIGHT + g_right; x++)
		{
			const int fix_column = (x + 8 * MOD_FIX_LEFT) >> 3;    /* (from MOD_FIX_LEFT left of the board's) */
			const uint16_t fix = x + 8 * MOD_FIX_LEFT >= 0 && fix_column < MOD_FIX_COLUMNS ? stage->fix[(y - 16) >> 3][fix_column] : 0;

			if (fix)
			{
				const int tile = stage->fix_first + ((fix - 1) & 0xFF);
				const int fix_pen = stage->cells[64 * tile + 8 * ((y - 16) & 7) + (x & 7)] & 15;

				if (fix_pen)
					line[x] = (uint16_t)(STAGE_PEN + 16 * stage->fix_row[(fix - 1) >> 8 & 1] + fix_pen);
			}
		}
	}
}

/* MOD: a seat's panel of the other game's (runtime/src/mod_hud.c), where its box is */
static void draw_hud_seat(const mod_hud_data *hud, unsigned seat)
{
	const uint16_t *cells = mod_hud_cells(seat);

	for (int row = 0; row < MOD_HUD_ROWS; row++)
		for (int column = 0; column < MOD_HUD_COLUMNS; column++)
		{
			const uint16_t cell = cells[row * MOD_HUD_COLUMNS + column];
			/* (players 5 to 8's under the four's, 6 rows down: system/mod_seats.c) */
			const int x = (HUD_COLUMN + 9 * (int)(seat & 3u) + column) * 8 - 96 + g_band_dx, y = (HUD_ROW + (seat >= 4u ? 6 : 0) + row) * 8;

			if (cell == MOD_HUD_EMPTY || (cell & 0xFFF) >= hud->tiles)
				continue;
			for (int dy = 0; dy < 8; dy++)
			{
				const uint8_t *pens = hud->cells + 64 * (cell & 0xFFF) + 8 * dy;

				if (y + dy < CLIP_TOP || y + dy > CLIP_BOTTOM)
					continue;
				for (int dx = 0; dx < 8; dx++)
					if (pens[dx] && x + dx >= CLIP_LEFT - g_left && x + dx <= CLIP_RIGHT + g_right)
						g_bitmap[(y + dy) * BITMAP_WIDTH + BITMAP_LEFT + x + dx] = (uint16_t)(HUD_PEN + 16 * (cell >> 12) + (pens[dx] & 15));
			}
		}
}

/* MOD: lines of text in the other game's font over the fixed layer (runtime/src/mod_hud.c, mod_text_line: its stages'
   titles), each character a tile of its font in the panels' colours, where the fixed layer's cell would be */
static bool g_stage_text;        /* (a line in the stage's own colours is shown this frame: the fade leaves its row as it is) */

static void draw_text_lines(const mod_hud_data *hud, bool scene)
{
	g_stage_text = false;
	for (unsigned row = 0; hud && hud->font && row < MOD_TEXT_ROWS; row++)
	{
		unsigned column = 0, colour = 0;
		const char *text = mod_text_of(row, &column, &colour);

		if (scene && !(colour & MOD_TEXT_STAGE))        /* (over a scene's picture only its own: the ending's staff roll) */
			continue;
		if (text && (colour & MOD_TEXT_STAGE))
			g_stage_text = true;
		for (int at = 0; text && text[at]; at++)
		{
			const int character = (unsigned char)text[at];
			const bool big = (colour & MOD_TEXT_BIG) != 0u && hud->big_font;
			const int base = (colour & MOD_TEXT_STAGE) ? STAGE_PEN + 16 * (MOD_STAGE_ROWS - 1) : HUD_PEN + 16 * (int)(colour & 3u);
			const int x = ((int)column + (big ? 2 * at : at)) * 8 - 96 + g_band_dx, y = (int)row * 8;
			unsigned tile;

			if (character < 0x20 || character >= 0x80)
				continue;
			for (int part = 0; big && part < 4; part++)     /* (its big font: four tiles) */
			{
				const uint8_t *entry = hud->big_font + 8 * (character - 0x20) + 2 * part;
				const int px = x + 8 * (part & 1), py = y + 8 * (part >> 1);

				tile = (unsigned)entry[0] << 8 | entry[1];
				if (tile == 0xFFFFu || (int)tile >= hud->tiles)
					continue;
				for (int dy = 0; dy < 8; dy++)
				{
					const uint8_t *pens = hud->cells + 64 * tile + 8 * dy;

					if (py + dy < CLIP_TOP || py + dy > CLIP_BOTTOM)
						continue;
					for (int dx = 0; dx < 8; dx++)
						if (pens[dx] && px + dx >= CLIP_LEFT - g_left && px + dx <= CLIP_RIGHT + g_right)
							g_bitmap[(py + dy) * BITMAP_WIDTH + BITMAP_LEFT + px + dx] = (uint16_t)(base + (pens[dx] & 15));
				}
			}
			if (big)
				continue;
			tile = (unsigned)hud->font[2 * (character - 0x20)] << 8 | hud->font[2 * (character - 0x20) + 1];
			if (tile == 0xFFFFu || (int)tile >= hud->tiles)
				continue;
			for (int dy = 0; dy < 8; dy++)
			{
				const uint8_t *pens = hud->cells + 64 * tile + 8 * dy;

				if (y + dy < CLIP_TOP || y + dy > CLIP_BOTTOM)
					continue;
				for (int dx = 0; dx < 8; dx++)
					if (pens[dx] && x + dx >= CLIP_LEFT - g_left && x + dx <= CLIP_RIGHT + g_right)
						g_bitmap[(y + dy) * BITMAP_WIDTH + BITMAP_LEFT + x + dx] = (uint16_t)(base + (pens[dx] & 15));
			}
		}
	}
}

/* MOD: the ranking of eight's labels (src/system/mod_ranking.c, mod_set_ranking_labels): "1P" to "8P" at the top of
   each seat's column of 40 pixels, the fixed layer's font in the seat's colours, as the compact row's labels have
   theirs (players 5 to 8 their markers': update_seat_colours) */
#define RANKING_LABEL_Y (CLIP_TOP + 8)

static void draw_ranking_labels(int seats)
{
	for (int seat = 0; seat < 8; seat++)
	{
		const int codes[2] = { 1 + seat, 'P' - 0x30 };

		if (!((seats >> seat) & 1))
			continue;
		for (int letter = 0; letter < 2; letter++)
		{
			tile into;
			const int x = 40 * seat + 8 + 8 * letter;

			tile_of(0, -1, ((seat & 3) + 1) << 5, codes[letter], &into);
			const int base = seat >= 4 ? SEAT_PEN + 16 * (seat & 3) : into.colour * 16;

			for (int dy = 0; dy < 8; dy++)
			{
				uint32_t pens = row_pens(into.data + dy * 4);

				for (int dx = 0; dx < 8; dx++, pens >>= 4)
					if ((pens & 15) && x + dx >= CLIP_LEFT - g_left && x + dx <= CLIP_RIGHT + g_right)
						g_bitmap[(RANKING_LABEL_Y + dy) * BITMAP_WIDTH + BITMAP_LEFT + x + dx] = (uint16_t)(base + (int)(pens & 15));
			}
		}
	}
}

/* MOD: a seat's box in the compact row of eight (runtime/src/mod_hud.c): its cells, each 8 pixels square, from the
   screen's top, 40 pixels a seat from its left */
static void draw_compact_seat(const mod_hud_data *hud, unsigned seat)
{
	const uint32_t *cells = mod_hud_compact_cells(seat);
	const uint8_t *ram = tmnt_board.tile_ram;
	/* (the console's WIDE row: each box at its place across the wider screen, 48 pixels, the label, then the icon,
	   and under them the rest in the middle; or 40, the label's number alone before the icon. Else the compact row,
	   40 pixels a box from the band's left: WIDE's on the fixed layer's band) */
	int first = 0, step = 40, narrow = 0;
	const bool wide_row = mod_wide_row() != 0;

	if (wide_row)
		mod_wide_row_place(&first, &step, &narrow);
	else
		mod_compact_place(&first, &step);
	const int box_x = first + (int)seat * step + (wide_row ? 0 : g_band_dx);

	for (int row = 0; row < MOD_COMPACT_ROWS; row++)
		for (int column = 0; column < MOD_COMPACT_COLUMNS; column++)
		{
			const uint32_t cell = cells[row * MOD_COMPACT_COLUMNS + column], kind = cell >> 24, value = cell & 0x7FFFFFu;
			int shown_column = column, centred = 0;

			if (wide_row && narrow && row < 2)
			{
				if (column == 1)
					continue;    /* (the label's UP) */
				shown_column = column >= 2 ? column - 1 : column;
			}
			else if (wide_row && !narrow && row >= 2)
				centred = 4;    /* (the 40 pixels under the label and the icon in the middle of 48) */
			const int x = box_x + 8 * shown_column + (cell & MOD_COMPACT_HALF ? 4 : 0) + centred, y = CLIP_TOP + 8 * row;

			if (kind == 4u)    /* (an extra character's icon: its two cells of 16, its palette row) */
			{
				unsigned icon_row = 0;
				const uint32_t icon = mod_icon(value & 7u, &icon_row);

				if (icon)
				{
					draw_cell((int)icon, MOD_PALETTE_ROW + (int)icon_row, false, false, x, y, false);
					draw_cell((int)icon + 1, MOD_PALETTE_ROW + (int)icon_row, false, false, x + 16, y, false);
				}
				continue;
			}
			if (kind == 1u || kind == 2u)
			{
				tile into;
				const int index = (int)(value & 0x7FFu);

				if (kind == 1u)
					tile_of(0, index, ram[COLOUR_RAM + index], ram[CODE_RAM + index] + 256 * ram[CODE_RAM_2 + index], &into);
				else
					tile_of(0, -1, (int)(value >> 8) & 0xFF, (int)(value & 0xFF), &into);
				/* (players 5 to 8's in their own colours, where the box's are its column's: update_seat_colours) */
				const int base = seat >= 4u && !(cell & MOD_COMPACT_OWN) && into.colour == k_colour_base[0] + 1 + (int)(seat & 3u)
					? SEAT_PEN + 16 * (int)(seat & 3u) : into.colour * 16;

				for (int dy = 0; dy < 8; dy++)
				{
					uint32_t pens = row_pens(into.data + dy * 4);

					for (int dx = 0; dx < 8; dx++, pens >>= 4)
						if ((pens & 15) && x + dx <= CLIP_RIGHT + g_right && x + dx >= CLIP_LEFT - g_left)
							g_bitmap[(y + dy) * BITMAP_WIDTH + BITMAP_LEFT + x + dx] = (uint16_t)(base + (int)(pens & 15));
				}
			}
			else if (kind == 3u && hud && (value & 0xFFF) < (uint32_t)hud->tiles)
				for (int dy = 0; dy < 8; dy++)
				{
					const uint8_t *pens = hud->cells + 64 * (value & 0xFFF) + 8 * dy;

					for (int dx = 0; dx < 8; dx++)
						if (pens[dx] && x + dx <= CLIP_RIGHT + g_right && x + dx >= CLIP_LEFT - g_left)
							g_bitmap[(y + dy) * BITMAP_WIDTH + BITMAP_LEFT + x + dx] = (uint16_t)(HUD_PEN + 16 * ((value >> 12) & 15) + (pens[dx] & 15));
				}
		}
}

void tmnt_video_set_layer_window(int map, int first, int last)
{
	if (map >= 1 && map <= 2)
	{
		g_first_next[map] = first;
		g_last_next[map] = last;
	}
}

void tmnt_video_set_wide(int left, int right)
{
	g_left_next = left < 0 ? 0 : (left > TMNT_VIDEO_MAX_LEFT ? TMNT_VIDEO_MAX_LEFT : left);
	g_right_next = right < 0 ? 0 : (right > TMNT_VIDEO_MAX_MORE - g_left_next ? TMNT_VIDEO_MAX_MORE - g_left_next : right);
}

void tmnt_video_set_fixed_band(int dx, int rows)
{
	g_band_dx_next = dx;
	g_band_rows_next = rows < 0 ? 0 : (rows > TMNT_VIDEO_HEIGHT ? TMNT_VIDEO_HEIGHT : rows);
}

const uint32_t *tmnt_video_wide_frame(int *width)
{
	*width = g_wide_width;
	return g_wide;
}

int tmnt_video_wide_left(void)
{
	return g_wide_width > TMNT_VIDEO_WIDTH ? g_wide_left : 0;
}

void tmnt_video_vblank_start(tmnt_frame *frame)
{
	g_left = g_left_next;
	g_right = g_right_next;
	g_band_dx = g_left || g_right ? g_band_dx_next : 0;    /* (only with a wider picture) */
	g_band_rows = g_left || g_right ? g_band_rows_next : 0;
	for (int map = 0; map < 3; map++)
	{
		/* (the maps' ends only with a wider picture: the board's own shows them all) */
		g_first[map] = g_left || g_right ? g_first_next[map] : -0x10000;
		g_last[map] = g_left || g_right ? g_last_next[map] : 0x10000;
	}
	if (frame)
	{
		const int left = g_left, width = TMNT_VIDEO_WIDTH + g_left + g_right;
		const bool wide = width > TMNT_VIDEO_WIDTH;

		update_colours();
		update_marker_colours();
		update_seat_colours();
		g_compact = mod_hud_compact_on() != 0;
		/* MOD: the extra characters' palette rows, which are not the palette RAM's */
		for (int entry = 0; entry < mod_palette_rows * 16; entry++)
		{
			const int raw = mod_palette[entry * 2] << 8 | mod_palette[entry * 2 + 1];
			const uint8_t red = pal5bit(raw & 0x1F), green = pal5bit((raw >> 5) & 0x1F), blue = pal5bit((raw >> 10) & 0x1F);
			const int pen = entry < 256 ? MOD_PALETTE_ROW * 16 + entry : PENS + (entry - 256);

			g_colours[pen] = (uint32_t)red << 16 | (uint32_t)green << 8 | blue;
			g_colours[ALL_PENS + pen] = (uint32_t)shade(red) << 16 | (uint32_t)shade(green) << 8 | shade(blue);
		}
		/* MOD: the other game's stage's backdrop's colours, and its two layers in place of the area's own, both
		   behind the sprites */
		const mod_stage_view *stage = mod_stage();

		if (stage && stage->on)
		{
			for (int entry = 0; entry < 16 * stage->rows; entry++)
			{
				const uint8_t red = entry ? stage->palette[3 * entry] : 0, green = entry ? stage->palette[3 * entry + 1] : 0,
					blue = entry ? stage->palette[3 * entry + 2] : 0;

				g_colours[STAGE_PEN + entry] = (uint32_t)red << 16 | (uint32_t)green << 8 | blue;
				g_colours[ALL_PENS + STAGE_PEN + entry] = (uint32_t)shade(red) << 16 | (uint32_t)shade(green) << 8 | shade(blue);
			}
			if (stage->black)       /* (nothing of it: black, the sprites over it) */
			{
				for (int y = CLIP_TOP; y <= CLIP_BOTTOM; y++)
					for (int x = CLIP_LEFT - g_left; x <= CLIP_RIGHT + g_right; x++)
						g_bitmap[y * BITMAP_WIDTH + BITMAP_LEFT + x] = STAGE_PEN;
				draw_sprites();
			}
			else if (stage->picture_on)     /* (a scene's picture in its layers' place, the sprites over it) */
			{
				draw_stage_picture(stage);
				draw_sprites();
				draw_stage_fix(stage);
				if (stage->picture_bars && !stage->picture_wide)        /* (... but for what is past its sides,
				                                                           which that game's screen does not show) */
					for (int y = CLIP_TOP; y <= CLIP_BOTTOM; y++)
						for (int x = CLIP_LEFT - g_left; x <= CLIP_RIGHT + g_right; x++)
							if (x - 16 < 0 || x - 16 >= 288)
								g_bitmap[y * BITMAP_WIDTH + BITMAP_LEFT + x] = STAGE_PEN;
			}
			else
			{
				draw_stage_layer(stage, 0, true);
				g_sprite_pass = 1;
				draw_sprites();
				draw_stage_layer(stage, 1, false);
				g_sprite_pass = 2;
				draw_sprites();
				g_sprite_pass = 0;
			}
		}
		else
		{
		/* tmnt.cpp's screen_update */
		draw_layer(2, true);
		if ((tmnt_board.priority & 1) == 1)
			draw_sprites();
		draw_layer(1, false);
		if ((tmnt_board.priority & 1) == 0)
			draw_sprites();
		}
		/* MOD: the seats whose box is the other game's panel, their colours, and the turtle game's box left out
		   there (take_tile) */
		{
			const mod_hud_data *hud = mod_hud();

			g_hud_seats = 0;
			for (unsigned seat = 0; hud && seat < 4u; seat++)
				if (mod_hud_seat(seat) && tmnt_board.tile_ram[CODE_RAM + HUD_ROW * 64 + HUD_COLUMN + 9 * seat] == BOX_CORNER)
					g_hud_seats |= (uint8_t)(1u << seat);
			/* (players 5 to 8's, in a second row under the four's: system/mod_seats.c) */
			for (unsigned seat = 4; hud && seat < 8u; seat++)
				if (mod_hud_seat(seat))
					g_hud_seats |= (uint8_t)(1u << seat);
			if (g_compact)
				g_hud_seats = 0;        /* (the compact row's boxes instead) */
			/* (the gauge's colour, each row's 5th, goes through its steps and back, as that game's palette
			   effects 7 to 10 have it there all the time: a step a delay's frames and one, the turns twice as long) */
			int pulse = -1;

			if (hud && hud->pulse)
			{
				const int each = hud->pulse_delay + 1, steps = hud->pulse_steps;
				const int round = steps > 1 ? 2 * steps * each : each;
				const int at = (int)(tmnt_board.frame % (uint64_t)round) / each;

				pulse = at < steps ? at : 2 * steps - 1 - at;
			}
			const uint8_t *gauge_rows = mod_hud_gauge_rows();

			for (int entry = 0; hud && entry < 16 * MOD_HUD_PEN_ROWS; entry++)
			{
				/* (the rows past the panels' four, the gauge's second and third bars' (mod_hud.c): their own colours, or
				   the panels' rows 1 and 2's, whose pulse they take) */
				const int row = entry >> 4, own_row = row < MOD_HUD_COLOUR_ROWS ? row : row - (MOD_HUD_COLOUR_ROWS - 1);
				const uint8_t *colour = pulse >= 0 && (entry & 15) == 5
					? hud->pulse + 3 * (own_row * hud->pulse_steps + pulse)
					: row < MOD_HUD_COLOUR_ROWS ? hud->palette + 3 * entry
					: gauge_rows ? gauge_rows + 3 * (entry - 16 * MOD_HUD_COLOUR_ROWS)
					: hud->palette + 3 * (16 * own_row + (entry & 15));
				const uint8_t red = colour[0], green = colour[1], blue = colour[2];

				g_colours[HUD_PEN + entry] = (uint32_t)red << 16 | (uint32_t)green << 8 | blue;
				g_colours[ALL_PENS + HUD_PEN + entry] = (uint32_t)shade(red) << 16 | (uint32_t)shade(green) << 8 | shade(blue);
			}
		}
		/* (MOD: no fixed layer, panels or icons over a scene's picture: that game's gauges are off then) */
		/* (... nor under that game's GAME OVER, which clears its fixed layer first) */
		const bool scene = (stage && stage->on && stage->picture_on) || (mod_hud() && mod_hud()->game_over && mod_game_over_frames() >= 0);

		if (!scene)
			draw_layer(0, false);
		for (unsigned seat = 0; !scene && seat < 8u; seat++)
			if ((g_hud_seats >> seat) & 1)
				draw_hud_seat(mod_hud(), seat);
		for (unsigned seat = 0; !scene && g_compact && seat < 8u; seat++)
			draw_compact_seat(mod_hud(), seat);
		if (mod_ranking_labels())
			draw_ranking_labels(mod_ranking_labels());    /* MOD */
		draw_text_lines(mod_hud(), scene);      /* MOD */
		/* MOD: the other game's GAME OVER across the screen (runtime/src/mod_hud.c, mod_game_over_show), its colour
		   pulsing through its steps and back */
		if (mod_hud() && mod_hud()->game_over && mod_game_over_frames() >= 0)
		{
			const mod_hud_data *hud = mod_hud();
			const uint8_t *picture = hud->game_over, *pulse = picture + 5 + 2 * picture[2] * picture[3];
			const int frames = mod_game_over_tick(), steps = pulse[2], at = (frames / (pulse[1] ? pulse[1] : 1)) % (2 * steps > 2 ? 2 * steps - 2 : 1);
			const uint8_t *colour = pulse + 3 + 3 * (at < steps ? at : 2 * steps - 2 - at);

			g_colours[HUD_PEN + 16 * picture[4] + pulse[0]] = (uint32_t)colour[0] << 16 | (uint32_t)colour[1] << 8 | colour[2];
			for (int row = 0; row < picture[3]; row++)
				for (int column = 0; column < picture[2]; column++)
				{
					const unsigned tile = (unsigned)picture[5 + 2 * (row * picture[2] + column)] << 8 | picture[6 + 2 * (row * picture[2] + column)];
					const int x = (picture[0] + column) * 8 - 96 + g_band_dx, y = (picture[1] + row) * 8;

					if ((int)tile >= hud->tiles)
						continue;
					for (int dy = 0; dy < 8; dy++)
					{
						const uint8_t *pens = hud->cells + 64 * tile + 8 * dy;

						if (y + dy < CLIP_TOP || y + dy > CLIP_BOTTOM)
							continue;
						for (int dx = 0; dx < 8; dx++)
							if (pens[dx] && x + dx >= CLIP_LEFT - g_left && x + dx <= CLIP_RIGHT + g_right)
								g_bitmap[(y + dy) * BITMAP_WIDTH + BITMAP_LEFT + x + dx] = (uint16_t)(HUD_PEN + 16 * picture[4] + (pens[dx] & 15));
					}
				}
		}
		/* MOD: where a player's box shows its turtle's head (4 by 2 tiles of the fixed layer, from MOD_HEAD_TILE
		   and the row under it), an extra character's icon in its place (take_tile leaves the head's tiles out) */
		for (int seat = 0; seat < 4; seat++)
		{
			const int column = MOD_HEAD_COLUMN + 9 * seat, index = MOD_HEAD_ROW * 64 + column;
			const uint8_t *codes = &tmnt_board.tile_ram[CODE_RAM];
			unsigned row = 0;
			const uint32_t icon = mod_icon(mod_player_character[seat], &row);

			/* (the head has two frames, four tiles apart; the crying one four) */
			const bool sad = (codes[index] & 0xF3) == MOD_SAD_TILE;

			if (((g_hud_seats >> seat) & 1) || g_compact || scene)  /* (its box is the other game's panel, or the boxes
			                                                           compact; or no boxes at all) */
				continue;
			if (!icon || (codes[index] != MOD_HEAD_TILE && codes[index] != MOD_HEAD_TILE + 4 && !sad)
				|| codes[index + 64] != codes[index] + 0x10)
				continue;
			if (sad)
				row = MOD_GREY_ROW;
			draw_cell((int)icon, MOD_PALETTE_ROW + (int)row, false, false, (column - 12) * 8 + g_band_dx, MOD_HEAD_ROW * 8, false);
			draw_cell((int)icon + 1, MOD_PALETTE_ROW + (int)row, false, false, (column - 12) * 8 + 16 + g_band_dx, MOD_HEAD_ROW * 8, false);
		}

		/* the pens into colours, a line at a time: the board's picture, or WIDE's with its sides and the board's
		   320 columns out of it */
		g_wide_width = width;
		g_wide_left = left;
		for (int y = 0; y < TMNT_VIDEO_HEIGHT; y++)
		{
			const uint16_t *line = &g_bitmap[(CLIP_TOP + y) * BITMAP_WIDTH + BITMAP_LEFT - left];
			uint32_t *board = &frame->pixels[y * TMNT_VIDEO_WIDTH];
			uint32_t *colours = wide ? &g_wide[y * TMNT_VIDEO_MAX_WIDTH] : board;

			for (int x = 0; x < width; x++)
				colours[x] = g_colours[line[x]];
			/* (MOD: Dreamland's end: everything but the panels lit toward white, the layers' pens and the sprites') */
			if (stage && stage->on && stage->whiten)
			{
				const uint32_t more = (uint32_t)(8 * stage->whiten);

				for (int x = 0; x < width; x++)
				{
					const unsigned pen = line[x] % ALL_PENS;

					if (pen >= 256u && pen < HUD_PEN)
					{
						const uint32_t c = colours[x];
						const uint32_t r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;

						colours[x] = (r + more > 255u ? 255u : r + more) << 16 | (g + more > 255u ? 255u : g + more) << 8
							| (b + more > 255u ? 255u : b + more);
					}
				}
			}
			mod_attract_line(colours, y, width, left);  /* (MOD: the other game's attract in this one's place, when chosen) */
			/* (MOD: everything lit nearly white while the stage's flash lasts: the forest's lightning) */
			if (stage && stage->on && stage->flash > 0)
				for (int x = 0; x < width; x++)
				{
					const uint32_t c = colours[x];
					const uint32_t r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;

					colours[x] = (r + 3u * (255u - r) / 4u) << 16 | (g + 3u * (255u - g) / 4u) << 8 | (b + 3u * (255u - b) / 4u);
				}
			/* (MOD: everything darker by the scene's fade, each of its colour's parts a step of 8 less a step) */
			if (stage && stage->on && stage->fade)
			{
				const uint32_t less = (uint32_t)(8 * stage->fade);
				const bool over = mod_hud() && mod_hud()->game_over && mod_game_over_frames() >= 0;

				for (int x = 0; x < width; x++)
				{
					const uint32_t c = colours[x];

					/* (not the staff roll's text and that game's maker's logo, in the stage's last row; nor that
					   game's GAME OVER's letters, the panels' pens: its fade is of its layers and sprites) */
					if ((g_stage_text && line[x] >= STAGE_PEN + 16 * (MOD_STAGE_ROWS - 1) && line[x] < STAGE_PEN + 16 * MOD_STAGE_ROWS)
						|| (over && line[x] >= HUD_PEN && line[x] < HUD_PEN + 16 * MOD_HUD_PEN_ROWS))
						continue;
					const uint32_t r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;

					colours[x] = (r > less ? r - less : 0) << 16 | (g > less ? g - less : 0) << 8 | (b > less ? b - less : 0);
				}
			}
			if (wide)
				memcpy(board, colours + left, TMNT_VIDEO_WIDTH * sizeof(uint32_t));
		}
	}
	/* the K051960's DMA, unless the 051937 has the sprites off */
	if (!(tmnt_board.sprite_control & 0x10))
	{
		memcpy(g_sprite_buffer, tmnt_board.sprite_ram, sizeof(g_sprite_buffer));
		memcpy(g_sprite_extras_buffer, g_sprite_extras, sizeof(g_sprite_extras_buffer));
	}
}

uint64_t tmnt_video_hash(const tmnt_frame *frame)
{
	uint64_t hash = 0xcbf29ce484222325ull;

	for (int index = 0; index < TMNT_VIDEO_WIDTH * TMNT_VIDEO_HEIGHT; index++)
		for (int shift = 16; shift >= 0; shift -= 8)
			hash = (hash ^ ((frame->pixels[index] >> shift) & 0xFFu)) * 0x100000001b3ull;
	return hash;
}
