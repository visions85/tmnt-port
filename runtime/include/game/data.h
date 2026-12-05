/**
 *    Name:        data.h
 *    Description: the ROM set's regions as the board has them, for the tools that run the original code
 *    Version:     0.1.0
 *    Created:     29-10-2026
 *    Modified:    29-10-2026
 *    Author:      Sebastian Toyos
 *
 *    license:BSD-3-Clause
 *    The reference (tools/core/konami/reference) runs the original code, so it fills these regions from the
 *    player's ROM set when it starts (game/extract.h). The regions are laid out as MAME's ROM_START( tmnt )
 *    and init_tmnt leave them: the files interleaved as tools/tmnt_rom.py interleaves them, and then the
 *    tile and sprite ROMs' bits from chunky to planar and the sprite ROM's address lines unscrambled by the
 *    PROM (which tools/tmnt_rom.py does not do: it keeps the files' bytes as they are). The program reads
 *    the tile and sprite ROMs through the video chips (the ROM test), so it sees what MAME gives it.
 */
#ifndef GAME_DATA_H
#define GAME_DATA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define GAME_PROGRAM_SIZE   0x60000      /* the 68000's program, big endian */
#define GAME_SOUND_SIZE     0x8000       /* the Z80's */
#define GAME_TILES_SIZE     0x100000     /* the K052109's tile ROM */
#define GAME_SPRITES_SIZE   0x200000     /* the K051960's sprite ROM */
#define GAME_PROMS_SIZE     0x200        /* the sprite address decoder, then the priority PROM */
#define GAME_PCM_SIZE       0x20000      /* the K007232's samples */
#define GAME_SPEECH_SIZE    0x20000      /* the uPD7759's */
#define GAME_TITLE_SIZE     0x80000      /* the title music */

extern uint8_t game_program[GAME_PROGRAM_SIZE];
extern uint8_t game_sound[GAME_SOUND_SIZE];
extern uint8_t game_tiles[GAME_TILES_SIZE];
extern uint8_t game_sprites[GAME_SPRITES_SIZE];
extern uint8_t game_proms[GAME_PROMS_SIZE];
extern uint8_t game_pcm[GAME_PCM_SIZE];
extern uint8_t game_speech[GAME_SPEECH_SIZE];
extern uint8_t game_title[GAME_TITLE_SIZE];

/* MOD: the extra characters (runtime/src/mod_characters.c). Their sprites are a second bank of cells, for the
   sprite codes from GAME_SPRITES_SIZE / 128 on; their colours are palette rows of their own, from
   MOD_PALETTE_ROW on, which the board's palette RAM has no use for; their data is a piece at MOD_DATA.
   The palette is pages of 16 rows: a sprite's colour picks the row, and its cell the page (mod_pages, a page a
   cell). The first page is where the board's palette has room for it; the others have pens of their own past
   the board's. */
#define MOD_DATA            0x200000u
#define MOD_PALETTE_ROW     48
#define MOD_PAGES           13          /* (11 the turtles' pictures of the choice screen: bonus stage 1's balloons; 12 the
                                           other game's eighth stage's) */
#define MOD_PALETTE_ROWS    (16 * MOD_PAGES)
#define MOD_MARKER_PAGE     0xFE        /* (a cell's page: players 5 to 8's markers' rows, runtime/src/video.c) */
#define MOD_BOARD_PAGE      0xFD        /* (... and the board's own sprite rows: a turtle's own colours, drawn with an extra
                                           cell, so that one set of pictures is each turtle's in its colours) */
extern uint8_t mod_pages[3 * GAME_SPRITES_SIZE / 128];
extern uint8_t mod_sprites[3 * GAME_SPRITES_SIZE];     /* (three times the sprite ROM's cells: codes 4000 to FFFF) */
extern uint8_t mod_palette[MOD_PALETTE_ROWS * 16 * 2];
extern int mod_palette_rows;
extern uint8_t mod_player_character[8];
int mod_characters_available(void);
int mod_character_count(void);
void mod_set_player_character(unsigned player, unsigned character);
/* the turtles' NES look, a seat's (the choice: START held on a turtle; TMNT_NES=1,3 for tests), and whether it was made */
void mod_set_player_nes(unsigned player, int on);
int mod_player_nes(unsigned player);
int mod_nes_available(void);
/* MOD: the console's OPTIONS > CHEATS the game asks about (runtime/src/mod_cheats.c): its bits */
enum { MOD_CHEAT_LIVES = 1, MOD_CHEAT_HEALTH = 2, MOD_CHEAT_ONE_HIT = 4 };
void mod_set_cheats(unsigned cheats);
unsigned mod_cheats(void);
/* MOD: OPTIONS > MOD > JAPANESE FEATURES on the other game's stages played by this one (runtime/src/mod_japanese.c):
   MOD_SIMPSONS_JAPANESE_* bits, set by the console, taken at each stage's start; the Japanese program's pieces the
   converter put in simpsons/japanese.bin */
void mod_japanese_load(const char *folder);
int mod_japanese_available(void);
void mod_set_japanese(uint32_t features);
void mod_japanese_latch(void);
int mod_japanese(uint32_t feature);
const uint8_t *mod_japanese_piece(const char *name, size_t *length);
unsigned mod_japanese_byte(const char *name, size_t offset, unsigned otherwise);
#define MOD_JAPANESE_THING 12u
size_t mod_japanese_things(const uint8_t **records);
unsigned mod_japanese_latches(void);
void mod_simpsons_sound_japanese(int on, const uint8_t patches[75], const uint8_t priorities[4]);    /* (the board's) */
void mod_japanese_vital_bonus_start(void);
uint32_t mod_japanese_block(unsigned number);
void mod_hud_japanese_rows(const uint8_t *rows);
const uint8_t *mod_hud_gauge_rows(void);
#define MOD_JAPANESE_TYPES 200u     /* (the types of the Japanese features' pictures, from 200: mod_goon_block_of) */
#define MOD_JAPANESE_FOOD 0x3Fu      /* (mod_drop_thing's thing for that set's own food 0B, the strongbox's: its pictures
                                       the type MOD_JAPANESE_FOOD_TYPE's looks 1 lying and 2 eaten) */
#define MOD_JAPANESE_FOOD_TYPE 204u
uint32_t mod_turtle_of(uint32_t player);
uint32_t mod_animation(uint32_t player, uint32_t animation, uint32_t routine_state);
uint32_t mod_own_animation(uint32_t player, unsigned number);     /* (an extra character's own animations: 0 none) */
uint32_t mod_own_slot_animation(uint32_t player, uint32_t routine_state);
int mod_held_by_goon(uint32_t player);
uint32_t mod_portrait(unsigned character, unsigned *count);
uint32_t mod_icon(unsigned character, unsigned *row);
uint32_t mod_head(unsigned character, unsigned *count);
uint32_t mod_combos(uint32_t player, uint32_t table);
uint32_t mod_walk_speeds(uint32_t player);
uint32_t mod_combo_choice(uint32_t player, uint32_t random);
void mod_combo_missed(uint32_t player);
int mod_own_moves(uint32_t player);
uint32_t mod_air_gravity(uint32_t player, uint32_t move);
void mod_track_presses(uint32_t player, uint32_t pressed);
uint32_t mod_flurry_move(uint32_t player);
uint32_t mod_blow(uint32_t player, uint32_t move);
uint32_t mod_blow_of_move(uint32_t move);
uint32_t mod_zoom_step(unsigned zoom);
/* (a zoomed sprite's extras: its zoom up and down when not its zoom across, 0 the same; behind the front layer) */
void mod_sprite_extra(unsigned index, unsigned zoom_y, int behind);
void mod_sprite_wide(unsigned index, unsigned zoom, unsigned zoom_y, unsigned piece, int behind);    /* (console/wide.c) */
uint32_t mod_seat_marker(unsigned seat);    /* (players 5 to 8's markers' animations; 0 without them) */
uint32_t mod_profile_count(void);
uint32_t mod_profile(uint32_t number, uint32_t what);
uint32_t mod_profile_forced(uint32_t number);
#define MOD_GOON_TYPES 115u      /* (the types of the other game's enemies: mod_goon_block_of) */
uint32_t mod_goon_block(void);
uint32_t mod_goon_block_of(unsigned type);      /* (0 the goon, 1 the goon with a hat, 2 an umbrella, 3 a shovel, 4 bombs, 5 to 8 the fat goons, 9 the zombie,
                                                   10 the lumberjack, 11 the gorilla, 12 the rabbit, 13 to 15 the ninjas, 16 the zombie that
                                                   takes hold, 17 the donut, 18 the zombie that goes under the ground, 19 the
                                                   devil on a cloud, 20 the saxophone, 21 to 26 the men in suits,
                                                   27 the clown on a ball, 28 the goon with a hose, 29 the man with a
                                                   mallet, 30 the ghost on a rope, 31 the swarm, 32 to 34 the
                                                   goon with other behaviours, 35 the one with a hat with another,
                                                   36 the robot; 37 to 39 the animals that harm nobody: a cat,
                                                   a squirrel, a dog, and 40 and 41 the bluebird and the rabbit that stands about; 42 to 44
                                                   the things to pick up and throw: a newspaper box, a sign, a barrel; 45 the
                                                   other game's first stage's things that are only seen; 46 to 48 its
                                                   round sign, flower pot and bowling ball to throw; 49 its parked car's
                                                   top; 50 its boss, the wrestler) */
int mod_goons_wanted(void);
int mod_foot_wanted(void);
void mod_set_cross_enemies(int on);
/* The characters the mod draws in the show's colours (Bart, Smithers, Moe, Barney, Skinner, Milhouse, Nelson,
   Sherri and Terri): the console's OPTIONS > MOD > COLORS, IMPROVED (1, as TMNT Arcade) or ORIGINAL (0: that game's
   own colours, its cells and its rows as they were: twins.bin); TMNT_COLORS=original or improved forces it */
void mod_twins_load(const char *path);
void mod_set_show_colours(int on);
void mod_stage_show_colours(void);    /* (runtime/src/mod_stage.c: the scenes' pictures' by it) */
int mod_show_colours(void);
const uint8_t *mod_cell_pixels(int cell);       /* (a cell of the extra bank's, from 0: its 128 bytes as drawn) */
void mod_set_held_by_goon(uint32_t player, int held);
/* the things to pick up: their block of data.bin (mod/tools/build_simpsons.py, pickups_block), where in it the
   weapons, the characters' sets with them and the foods are, and the weapon a player has in hand */
enum { MOD_PICKUPS_PELLET = 20, MOD_PICKUPS_HEIGHTS = 24, MOD_PICKUPS_WEAPONS = 40, MOD_PICKUPS_SETS = 120, MOD_PICKUPS_SET = 16,
	MOD_PICKUPS_TAKING = 440, MOD_PICKUPS_STUMBLE = 456, MOD_PICKUPS_FOODS = 472 };
/* (a thing held is one of five: the three weapons, 6 to 8; 9, an animal carried over the head; 10, a thing of a
   scene's carried the same way: objects/mod_goon.c) */
#define MOD_HELD_ANIMAL 9u
#define MOD_HELD_OBSTACLE 10u
#define MOD_HELD_KINDS 5u
/* the other game's players' panels (runtime/src/mod_hud.c), for the seats whose characters are that game's: 9 cells
   across and 4 down, a seat's every 9 cells from the fixed layer's column 14 and row 2. A cell is a tile's number in
   hud.bin and its colour row (0 to 3) in the top 4 bits; MOD_HUD_EMPTY is nothing */
#define MOD_HUD_COLUMNS 9
#define MOD_HUD_ROWS 4
#define MOD_HUD_COLOUR_ROWS 4
#define MOD_HUD_PEN_ROWS 6      /* (and two more for the gauge's second and third bars: JAPANESE LIFE OVER FULL's) */
#define MOD_HUD_PICTURES 11
#define MOD_HUD_EMPTY 0xFFFFu
/* MOD: the compact row of eight boxes (src/system/mod_select.c, compact_box), in place of the two rows of four while
   players 5 to 8 are about: a seat's box 5 cells across and 6 down, every 40 pixels from the screen's left. A cell is
   empty (0), a copy of a cell of the fixed layer (its place in the map), a tile of the fixed layer by its attribute
   and code, or a cell of the other game's panels as above */
#define MOD_COMPACT_COLUMNS 6       /* (the compact row's boxes 5 of them; the console's WIDE row 6: its icons) */
#define MOD_COMPACT_ROWS 6
#define MOD_COMPACT_EMPTY 0u
#define MOD_COMPACT_COPY(index) (0x1000000u | (uint32_t)(index))
#define MOD_COMPACT_TILE(attribute, code) (0x2000000u | (uint32_t)(attribute) << 8 | (uint32_t)(code))
#define MOD_COMPACT_HUD(cell) (0x3000000u | (uint32_t)(cell))
#define MOD_COMPACT_HALF 0x800000u      /* (with a cell: drawn half a cell, 4 pixels, to the right) */
#define MOD_COMPACT_OWN 0x400000u       /* (with a tile: in its own colours, never the seat's: a turtle's head) */
#define MOD_COMPACT_ICON(character) (0x4000000u | (uint32_t)(character))    /* (an extra character's icon, 2 cells of 16) */
void mod_hud_compact(int on, unsigned seat, const uint32_t *cells);
int mod_hud_compact_on(void);
void mod_set_wide_row(int on, int first_x, int step, int narrow);    /* (console/wide.c) */
int mod_wide_row(void);
void mod_wide_row_place(int *first_x, int *step, int *narrow);
void mod_set_compact_place(int first_x, int step);
void mod_set_ranking_labels(int seats);
int mod_ranking_labels(void);
void mod_compact_place(int *first_x, int *step);
const uint32_t *mod_hud_compact_cells(unsigned seat);
enum { MOD_HUD_FOOT, MOD_HUD_TAB, MOD_HUD_CONTINUE, MOD_HUD_INSERT_COIN, MOD_HUD_GAME_OVER, MOD_HUD_PRESS_START,
	MOD_HUD_MARGE, MOD_HUD_HOMER, MOD_HUD_BART, MOD_HUD_LISA, MOD_HUD_EMPTY_FOOT };
typedef struct
{
	int tiles;                      /* how many */
	const uint8_t *palette;         /* 4 rows of 16 colours: red, green, blue */
	const uint8_t *cells;           /* the tiles, 64 bytes each, a pen a pixel */
	const uint8_t *picture[MOD_HUD_PICTURES];       /* each: its column, row, width, height, a tile (16 bits) a cell */
	const uint8_t *steps;           /* the gauge's 9 steps, empty to full: the upper tile, the lower (16 bits each) */
	const uint8_t *big;             /* the big digits 0 to 9 and the blank one: upper and lower */
	const uint8_t *small;           /* the small digits 0 to 9 */
	int pulse_steps, pulse_delay;   /* the gauge's colour (each row's 5th): how many steps, the frames less one of each */
	const uint8_t *pulse;           /* ... and each row's steps' colours, red, green, blue */
	const uint8_t *font;            /* the game's font: a tile (16 bits, FFFF none) a character, 20 to 7F */
	const uint8_t *big_font;        /* its big font: four tiles a character (top left and right, bottom left and right) */
	const uint8_t *game_over;       /* its GAME OVER: column, row, width, height, colour row, a tile (16 bits) a cell; then
	                                   its pulse: the pen, the frames a step, how many steps, each red, green, blue */
} mod_hud_data;
/* the other game's GAME OVER across the screen, shown or not (the game's side: scenes/continue.c), and since when */
void mod_game_over_show(int on);
int mod_game_over_frames(void);         /* (the frames it has been shown; -1 when it is not) */
int mod_game_over_tick(void);
void mod_hud_load(const char *folder);
/* the other game's title screen (runtime/src/mod_title.c): its sky's colour, its colours (red, green, blue; 0 none),
   its two cloud layers (a colour a pixel, 'layer_width' across, going round, from the frame's top) and its logo */
typedef struct
{
	uint8_t background[3];
	int colours;
	const uint8_t *palette;
	const uint8_t *layer[2];
	int layer_width, layer_height;
	const uint8_t *logo;
	int logo_x, logo_y, logo_width, logo_height;
} mod_title_data;
void mod_title_load(const char *folder);
const mod_title_data *mod_title(void);
/* the other game's attract in this one's place (runtime/src/mod_attract.c) */
void mod_attract_load(const char *folder);
void mod_attract_want(int on);
void mod_attract_frame(void);
int mod_attract_shown(void);
void mod_attract_line(uint32_t *colours, int y, int width, int left);
float mod_attract_gain(void);
float mod_attract_sound_next(uint32_t rate);
/* ... and that game played as itself (runtime/src/mod_attract.c, through its library: console/simpsons.c) */
#include "game/mod_simpsons_api.h"
void mod_simpsons_choose(int version);     /* (its set run from now on: MOD_SIMPSONS_WORLD, MOD_SIMPSONS_JAPAN) */
int mod_simpsons_version(void);
int mod_simpsons_available_version(int version);
int mod_simpsons_available(void);          /* (the chosen set's) */
int mod_simpsons_open(void);
void mod_simpsons_drive(const mod_simpsons_controls *controls, unsigned frames, int shown);
void mod_simpsons_undrive(void);
int mod_simpsons_shown(void);
void mod_simpsons_get_status(mod_simpsons_status *status);
void mod_simpsons_restart(void);
void mod_simpsons_set_eeprom(int version, const uint8_t eeprom[MOD_SIMPSONS_EEPROM_SIZE]);
void mod_simpsons_eeprom(uint8_t eeprom[MOD_SIMPSONS_EEPROM_SIZE]);
const int16_t *mod_simpsons_sound(size_t *count, uint32_t *rate);
int mod_simpsons_test(const char *script, char *error, size_t error_size);
int mod_simpsons_hashes(uint64_t *frame, uint64_t *state, uint64_t *video, uint64_t *samples, uint64_t *sound);
const uint32_t *mod_simpsons_picture(uint64_t *frames);    /* (its last frame's picture, 320 by 224: for tests) */
void mod_simpsons_set_features(uint32_t features);    /* (the World set's Japanese features: MOD_SIMPSONS_JAPANESE_*) */
int mod_simpsons_japanese_features_available(void);
const char *mod_simpsons_japanese_name(int bit);      /* (their names in tmnt.ini: scores, refill...) */
uint32_t mod_simpsons_japanese_named(const char *list, const char **bad);
const mod_hud_data *mod_hud(void);
void mod_hud_set(unsigned seat, int on, const uint16_t *cells);
int mod_hud_seat(unsigned seat);
const uint16_t *mod_hud_cells(unsigned seat);
void mod_hud_frame(void);
/* lines of text in the other game's font over the fixed layer (its stages' titles), by the fixed layer's row: from
   its column, in a colour row of the panels' (0 to 3); none, or empty, takes the row's away. With MOD_TEXT_STAGE
   the colours are the stage's backdrop's last row's (the power plant's ending's staff roll: its text's own), with
   MOD_TEXT_BIG the font its big one, 16 by 16 a character, over this row and the next */
#define MOD_TEXT_STAGE 0x40u
#define MOD_TEXT_BIG 0x80u
#define MOD_TEXT_ROWS 32
#define MOD_TEXT_LENGTH 40
void mod_text_line(unsigned row, unsigned column, const char *text, unsigned colour);
const char *mod_text_of(unsigned row, unsigned *column, unsigned *colour);
/* A TRIAL: the other game's first stage's backdrop (runtime/src/mod_stage.c) */
#define MOD_STAGE_ROWS 16
#define MOD_PICTURES 8                  /* (a stage's pictures at most: 'CLF1', 'CLF2') */
#define MOD_FIX_COLUMNS 64              /* (a bonus stage's fixed layer: the screen's cells, and WIDE's past its sides) */
#define MOD_FIX_LEFT 12                 /* (... its first column, so many left of the board's first) */
#define MOD_FIX_ROWS 28
#define MOD_BONUS_TABLES 257u           /* (021D28 to 021E29: bonus 2's, the signs' hop, the results' texts, the boxes' tiles) */
typedef struct
{
	int on;                         /* it is shown */
	int width, height, tiles, rows; /* the layers' size in cells of 8 by 8; how many tiles and palette rows */
	const uint8_t *palette;         /* the rows' colours, 16 a row, red, green and blue */
	const uint8_t *cells;           /* the tiles, 64 bytes each, a pen a pixel */
	const uint8_t *layer[2];        /* the back layer's cells and the front layer's, 16 bits each, big endian: the row in
	                                   the top 4 bits, the tile in the other 12 */
	int x, y;                       /* where the area's own back layer is, in pixels */
	int shake;                      /* how far it is shaken up or down this frame */
	const uint8_t *spawns;          /* that game's enemies of the stage, 13 bytes each (mod/tools/build_stage.py) */
	int spawn_count;
	const uint8_t *floor;           /* its floor: a byte a cell of 8, a column after another (FF a wall, else its height
	                                   in eights) */
	int floor_columns, floor_rows;
	const uint8_t *camera;          /* its camera and settings ('CAM1': mod/tools/build_stage.py, camera_block) */
	const uint8_t *waves;           /* its waves ('WAV1': waves_block), and their length */
	int waves_length;
	/* its pictures shown in its layers' place in a scene after it ('CLF1': Krustyland's cliff scene), the one shown
	   (from 1; 0 none) and how far it is scrolled up, and how dark everything is (0 as it is, a step 8 of 255 less) */
	const uint8_t *picture[MOD_PICTURES];
	int picture_width[MOD_PICTURES], picture_height[MOD_PICTURES];
	int picture_on, picture_y, fade;
	/* ('CLF2', Springfield Butte's end scene's: its cells 4 bytes, a tile of 16 bits and its row; a picture drawn over
	   the one shown, from 1, 0 none; and the row whose first colour is where neither has a pen, -1 none) */
	int picture_cell, picture_front, picture_sky;
	int flash;                      /* (frames left of a white flash: the forest's lightning, mod_stage_flash) */
	int layer_dx[2], layer_dy[2];   /* (each layer's own offset from the camera: the cemetery's shaft going by) */
	int layer_wrap[2];              /* (a layer going round in its height: Dreamland's sky) */
	int sprite_dy;                  /* (the sprites drawn so far up: Dreamland's bob) */
	int whiten;                     /* (everything but the panels lit toward white, 0 to 31 steps: Dreamland's end) */
	int fix_on, fix_first, fix_row[2];
	const uint8_t *fix_tables;      /* (... and its results' tables: MOD_BONUS_TABLES bytes, that game's 021D9C on) */  /* (a bonus stage's fixed layer ('FIX1'): its tiles' first, its two rows) */
	uint16_t fix[MOD_FIX_ROWS][MOD_FIX_COLUMNS];    /* (... its cells: 0 none, else 1 + the tile, 100 its second row) */
	int picture_front_y;            /* (the picture over the other scrolled up by its own: 0 as the other's is not) */
	int picture_x, picture_front_x; /* (each picture's own scroll across: a bonus stage's car scene's) */
	int blank_rect[4][4];           /* (each of the family's place left out of it: column, row, width, height) */
	int picture_blank;              /* (the family on the lake's bank not played, its bits by that game's sets: their
	                                   quarters of the picture over it left out) */
	int black;                      /* (nothing of the stage shown, black behind the sprites: after a bonus stage,
	                                   until the next stage starts, mod_stage_black) */
	int picture_wide;               /* (its pictures drawn past that game's 288 columns, their sides made: a bonus
	                                   stage's, mod/tools/build_stage.py's BONUS_SIDES; WIDE gives it room) */
	int picture_bars;               /* (a picture's sides black over the sprites too: mod_stage_picture_bars) */
	int lift_from, lift;            /* (the front layer from so far across its map drawn so many pixels up: Channel
	                                   6's helicopter taking off, mod_stage_lift) */
	int wave_on;                    /* (the back picture's lines put across each by its own: Dreamland's wave) */
	int16_t wave[256];
} mod_stage_view;
int mod_stage_scroll_x(const mod_stage_view *stage);
/* a record of a stage's list, and the camera block's head and its entries (mod/tools/build_stage.py) */
#define MOD_STAGE_RECORD 14u
#define MOD_CAMERA_HEAD 24u
#define MOD_CAMERA_ENTRY 21u
void mod_stage_load(const char *folder);
unsigned mod_stage_chosen(void);        /* (the stage the players chose to play: 0 the turtle game's own, 1 Springfield, 2 Krustyland) */
int mod_stage_floor(int column, int row);
void mod_stage_choose(unsigned which);
int mod_simpsons_camera_most(void);    /* (src/system/mod_simpsons_stage.c) */
int mod_stage_room(int *left, int *right);    /* (WIDE: the backdrop's map past the board's 320 at each side) */
void mod_set_wide_sides(int left, int right);    /* (WIDE's sides now, console/wide.c) */
int mod_wide_left(void);
int mod_wide_right(void);
unsigned mod_stage_count(void);
unsigned mod_stage_choices(void);
unsigned mod_stage_of_choice(unsigned choice);
unsigned mod_choice_of_stage(unsigned stage);
int mod_springfield(void);              /* (the first area is being played as one of the other game's stages: objects/mod_goon.c) */
int mod_krustyland(void);               /* (... as its second, Krustyland) */
int mod_forest(void);                   /* (... as its third's first part, the forest) */
int mod_cemetery(void);                 /* (... and its second, the cemetery) */
int mod_moes(void);                     /* (... its fourth stage, Moe's Tavern) */
int mod_butte(void);                    /* (... its fifth, Springfield Butte) */
int mod_dreamland(void);                /* (... its sixth, Dreamland) */
int mod_channel6(void);                 /* (... its seventh, Channel 6) */
int mod_power_plant(void);              /* (... its eighth, the Springfield Nuclear Power Plant) */
int mod_raised_floors(void);            /* (a stage whose floor has raised parts: Springfield Butte's, Channel 6's) */
void mod_springfield_jump_in_start(uint32_t object);
void mod_springfield_jump_in(void);
void mod_turtle_arrivals(int list_through);
void mod_springfield_floor(void);
void mod_springfield_spawns(void);
void mod_springfield_title(void);
uint32_t mod_scroll_end(uint32_t end);  /* (where the area's part of the scroll ends, and its mode: Springfield's own) */
unsigned mod_scroll_mode(unsigned mode);
int mod_object_behind(uint32_t object);
int mod_object_lower(uint32_t object);       /* (pixels to draw its own sprites lower than its place: engine/sprites.c) */
void mod_stage_camera(int on, int x, int y);
void mod_stage_shake(unsigned frames);
void mod_boss_shade(unsigned level);    /* (the boss's colours by the fifths of his life left, 0 to 5: 5 as he is) */
void mod_boss_reset(void);
void mod_stage_pit(int on);
void mod_stage_picture(int which, int scroll_y);
void mod_stage_pictures(int back, int front);           /* (Springfield Butte's: two of its end scene's, 1 to 4) */        /* (Krustyland's: a picture of its cliff scene's, 1 or 2, or none) */
void mod_stage_fade(int steps);
void mod_stage_flash(int frames);
void mod_stage_layer_offset(int which, int dx, int dy);
void mod_stage_layer_wrap(int which, int on);
void mod_stage_sprite_offset(int dy);
int mod_stage_sprite_dy(void);
void mod_stage_cemetery_floor(int on);
void mod_stage_moes_floor(int on, int column, int row);    /* (Moe's Tavern's booths' floor laid, or as it was) */                   /* (the cemetery's elevator stopped: its floor joined to the corridor's) */    /* (a layer drawn so far from the camera's place) */                       /* (the screen lit white so many frames: the forest's lightning) */                         /* (... everything that much darker, 0 to 31) */         /* (Krustyland's stage broken open after its boss, or as it was: mod_stage.c) */
void mod_boss_effect(unsigned which);
bool mod_boss_effect_on(unsigned which);
void mod_simpsons_stand(uint32_t object);
void mod_simpsons_lift(uint32_t object, bool on);
void mod_simpsons_camera_drive(bool on, int32_t x, int32_t y);
int mod_simpsons_floor_under(uint32_t object);
void mod_simpsons_enemy_contacts(uint32_t object);
/* (the other palette effects the boss's program asks for: mod/tools/build_stage.py, BOSS_EFFECTS) */
enum { MOD_BOSS_HIT, MOD_BOSS_POSE, MOD_BOSS_LIGHTS_DOWN_A, MOD_BOSS_LIGHTS_DOWN_B, MOD_BOSS_LIGHTS_UP_B, MOD_BOSS_RIG,
	MOD_BOSS_LIGHTS_UP_A };
/* ... Krustyland's boss's (the Krusty balloon's, in stage2.bin): hit, and the backdrop's three as he rises into view */
enum { MOD_BALLOON_HIT, MOD_BALLOON_RISE_A, MOD_BALLOON_RISE_B, MOD_BALLOON_RISE_C };
enum { MOD_FOOTBALL_HIT };      /* (Moe's Tavern's boss's: mod/tools/build_stage.py, FOOTBALL_EFFECTS) */
enum { MOD_BUTTE_HIT, MOD_BUTTE_WATER, MOD_BUTTE_FALLS_A, MOD_BUTTE_FALLS_B, MOD_BUTTE_BANK_A, MOD_BUTTE_BANK_B };
	/* (Springfield Butte's: BUTTE_EFFECTS, then its end scene's: its falls' and its lake's bank's water) */
enum { MOD_DREAM_BANK_A, MOD_DREAM_BANK_B };    /* (Dreamland's: its closing scene's water, effects 12 and 13) */
enum { MOD_PLANT_LIGHTS_A, MOD_PLANT_LIGHTS_B, MOD_PLANT_HIT, MOD_PLANT_END, MOD_PLANT_SKY, MOD_PLANT_STARS, MOD_PLANT_LOGO };  /* (the power plant's: its backdrop's lights, 3D and 3E) */
enum { MOD_CHANNEL6_LIGHTS, MOD_CHANNEL6_HIT };  /* (Channel 6's: its studio's lights, 29, its boss's flash, 28) */
void mod_stage_whiten(int steps);
int mod_stage_bonus(int which);
int mod_bonus_after_stage(void);
void mod_stage_fix(int column, int row, int tile, int colour);
void mod_stage_fix_clear(void);
const uint8_t *mod_stage_bonus_tables(void);
void mod_stage_picture_y(int back, int front);
void mod_stage_picture_x(int back, int front);
void mod_stage_picture_wide(int on);
void mod_stage_black(int on);
void mod_stage_lift(int from_x, int pixels);
void mod_stage_plant_begun(int on);
void mod_stage_hole(int on);       /* (the power plant's office's wall broken open, or as it was) */
void mod_stage_picture_bars(int on);
void mod_stage_blank_rects(const int rects[4][4]);
void mod_stage_blank(int family);
void mod_stage_wave(const int16_t *lines);
unsigned mod_enemies_about(void);
void mod_food_jumps_out(uint32_t object);
void mod_food_jumps_out_as(uint32_t object, unsigned which);
uint32_t mod_give_thing(uint32_t at, unsigned what, unsigned player, unsigned up);
uint32_t mod_lay_thing(uint32_t at, unsigned what, unsigned up);
const mod_stage_view *mod_stage(void);
void mod_music(unsigned word);
unsigned mod_music_now(void);
int mod_music_ended(void);
float mod_music_gain(void);
void mod_goon_frame(void);
int mod_animal_take(uint32_t turtle);
void mod_animal_throw(unsigned player);
void mod_animal_let_go(unsigned player);
uint32_t mod_pickups_block(void);
unsigned mod_weapon(uint32_t player);
void mod_take_weapon(uint32_t player, unsigned weapon);
void mod_lose_weapon(uint32_t player);
unsigned mod_weapon_used(uint32_t player);
unsigned mod_weapon_uses(uint32_t player);
void mod_show_next(uint32_t player, uint32_t animation);
void mod_stumble(unsigned player);
/* the other game's team-ups (src/system/mod_team.c): its animations' block (mod/tools/build_simpsons.py, team_block),
   each frame's pairing, a teamed player's frame in place of the turtle game's control and move, a pair's blow there */
uint32_t mod_team_block(void);
/* whether the turtles have pictures of carrying a thing overhead (mod/tools/build_simpsons.py, turtle_carry_block) */
bool mod_turtle_carry_pictures(void);
/* whether the turtles have pictures with the weapon (6 to 8) in hand (turtle_weapon_block), and how long into its use
   it strikes or shoots */
bool mod_turtle_weapon_pictures(unsigned weapon);
unsigned mod_turtle_weapon_delay(unsigned weapon);
void mod_team_frame(void);
bool mod_team_turtle(uint32_t object, uint32_t inputs, uint32_t presses);
unsigned mod_team_blow(uint32_t object);
bool mod_team_on(unsigned seat);
void mod_voice_skip(unsigned player);
void mod_voice_word(unsigned player, unsigned word);
/* their voices (runtime/src/mod_sound.c): MOD_VOICES a character */
enum { MOD_VOICE_ATTACK, MOD_VOICE_HURT, MOD_VOICE_DEFEATED, MOD_VOICE_SCREAM, MOD_VOICE_STUNNED, MOD_VOICE_EATING,
	MOD_VOICES };
/* ... and the other game's sound effects that are one sample, after the four characters' voices: the mop's swing */
enum { MOD_EFFECT_MOP = 4 * MOD_VOICES };
/* ... and after it the turtles' NES look's (src/system/mod_nes.c): the swing, a blow landing, an enemy beaten, hurt,
   knocked down */
enum { MOD_NES_SWING = MOD_EFFECT_MOP + 1, MOD_NES_HIT, MOD_NES_DEFEAT, MOD_NES_HURT, MOD_NES_KNOCKED, MOD_NES_SOUNDS };
int mod_nes_sounds(void);
/* ... and those its sound program makes on its chips, by the word that game's program queues for its sound board
   (runtime/src/mod_simpsons_board.c runs it): a jump in, a landing, an enemy hit; the mop's swing, the hammer's
   blow, and the slingshot's shot or a weapon thrown away */
enum { MOD_SOUND_JUMP_IN = 0x0301, MOD_SOUND_LANDING = 0x2000, MOD_SOUND_HIT = 0x6300, MOD_SOUND_MOP = 0x6A00,
	MOD_SOUND_HAMMER = 0x1E00, MOD_SOUND_THROW = 0x1900 };
void mod_sound_load(const char *folder);
void mod_sound_play(unsigned sample);
int mod_sound_command(unsigned word);
void mod_voice(unsigned player, unsigned voice);
float mod_sound_next(uint32_t rate);
void mod_characters_from_environment(void);

#ifdef __cplusplus
}
#endif

#endif
