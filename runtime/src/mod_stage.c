/**
 *    Name:        mod_stage.c
 *    Description: MOD: the other game's first stage's backdrop, and the choice of a stage
 *
 *    The players choose a stage where they choose their characters (src/system/mod_select.c): the turtle game's
 *    own stages, or the other game's first, Springfield's downtown, which is played on the first area's machinery
 *    (src/objects/mod_goon.c, its Springfield section) and after which the turtle game's stages follow. Here are
 *    the choice and the backdrop: that game's two scrolling layers, as its program lays them out, converted from
 *    the player's ROM set (mod/tools/build_stage.py writes stage.bin beside the other converted data). The video
 *    draws them where it draws the area's own two (video.c, draw_stage_layer), at the place the game's back layer
 *    is at, which the game gives each frame (mod_stage_camera).
 */
#include "game/data.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>

/* the other game's stages: 0 its first, Springfield (stage.bin), 1 its second, Krustyland (stage2.bin), 2 its third's
   first part, the forest (stage3.bin), 3 its third's second, the cemetery (stage4.bin) */
#define STAGE_FILES 9u
#define ALL_FILES (STAGE_FILES + 2u)    /* (and the two bonus stages': bonus1.bin, bonus2.bin, mod_stage_bonus) */
static uint8_t *g_files[ALL_FILES];
static mod_stage_view g_views[ALL_FILES];
static unsigned g_bonus;                /* (a bonus stage shown, 1 or 2: its file's the current view; 0 none) */
#define g_file g_files[0]
#define g_view g_views[0]

/* each file's colours of the show's or of that game's, by OPTIONS > MOD > COLORS ('COR1': Bart's shirt in the
   scenes' pictures): a row, a pen, the show's red, green and blue, that game's */
static const uint8_t *g_cor[ALL_FILES];
static unsigned g_cor_count[ALL_FILES];

static void show_colours_of(unsigned which)
{
	const bool on = mod_show_colours() != 0;
	uint8_t *palette = (uint8_t *)(uintptr_t)g_views[which].palette;

	for (unsigned each = 0; g_files[which] && palette && each < g_cor_count[which]; each++)
	{
		const uint8_t *entry = g_cor[which] + 8u * each;

		if (entry[0] < g_views[which].rows && entry[1] < 16u)
			memcpy(palette + 48u * entry[0] + 3u * entry[1], entry + (on ? 2 : 5), 3u);
	}
}

void mod_stage_show_colours(void)
{
	for (unsigned which = 0; which < ALL_FILES; which++)
		show_colours_of(which);
}

/* The boss's palette effects (mod/tools/build_stage.py, shade_block): his colours by the fifths of his life left
   (0 to 5), and the others his program asks for (MOD_BOSS_), each its steps of so many frames of the same few
   colours, of the extra palette's page or of the backdrop. They run as that game's palette jobs: a few at once, a
   step's colours each so many frames, one that goes round for ever until it is replaced, one that stops leaving its
   last colours. His colours' job is the first; mod_boss_shade runs them all, a frame each call. */
enum { SHADE_EFFECTS = 16, SHADE_JOBS = 6, SHADE_PLACES = 40 };   /* (40: the power plant's ending's sets 35 colours at once) */
typedef struct
{
	unsigned count, loops, steps;
	uint16_t places[SHADE_PLACES];
	const uint8_t *first;
} shade_effect;
static struct
{
	unsigned page, effects;
	shade_effect effect[SHADE_EFFECTS];
	struct { int effect; unsigned step, wait; } job[SHADE_JOBS];
	uint8_t kept[SHADE_EFFECTS][SHADE_PLACES][2];   /* (each place's colour as loaded, for mod_boss_reset) */
	bool have_kept;
} g_shades[ALL_FILES];        /* (each stage's boss's: Springfield's wrestler, Krustyland's balloon) */
unsigned mod_stage_chosen(void);
static unsigned g_shade_which;  /* (whose: the stage being played's, or the one being loaded) */
#define g_shade g_shades[g_shade_which]

/* the file of the stage being played (mod_stage_chosen: 1 to 4) */
static unsigned file_of_stage(void)
{
	const unsigned chosen = mod_stage_chosen();

	if (g_bonus)
		return STAGE_FILES - 1u + g_bonus;
	return chosen >= 1u && chosen <= STAGE_FILES ? chosen - 1u : 0u;
}

/* the stage being played's boss's colours from here on */
static void shade_of_stage(void)
{
	g_shade_which = file_of_stage();
}

/* Krustyland's pit ('PIT1': mod/tools/build_stage.py, pit_block): layer B's columns drawn again after its boss, its
   stage broken open (that game's stage_2_after_boss), and those columns as loaded, to put back at the stage's start */
static struct
{
	const uint8_t *cells;
	unsigned first, columns, rows;
	uint8_t *kept;
	bool on;
} g_pit;

/* (the 'SHD2' block's: the extra palette's page, how many effects, then each) */
static void shade_load(const uint8_t *at, size_t left)
{
	const uint8_t *const end = at + left;

	memset(&g_shade, 0, sizeof(g_shade));
	for (unsigned job = 0; job < SHADE_JOBS; job++)
		g_shade.job[job].effect = -1;
	if (left < 2u || at[1] > SHADE_EFFECTS)
		return;
	g_shade.page = at[0];
	g_shade.effects = at[1];
	at += 2;
	for (unsigned number = 0; number < g_shade.effects; number++)
	{
		shade_effect *effect = &g_shade.effect[number];

		if (at >= end || at[0] == 0u || at[0] > SHADE_PLACES || (size_t)(end - at) < 3u + 2u * at[0])
		{
			g_shade.effects = 0;
			return;
		}
		effect->count = at[0];
		for (unsigned place = 0; place < effect->count; place++)
			effect->places[place] = (uint16_t)(at[1 + 2 * place] << 8 | at[2 + 2 * place]);
		at += 1 + 2 * effect->count;
		effect->loops = at[0];
		effect->steps = at[1];
		effect->first = at + 2;
		at += 2;
		if (effect->steps == 0u || (size_t)(end - at) < effect->steps * (1u + 2u * effect->count))
		{
			g_shade.effects = 0;
			return;
		}
		at += effect->steps * (1u + 2u * effect->count);
	}
}

/* a place's colour: of the extra palette's page (as the palette RAM's words), or of the backdrop (as red, green,
   blue: the word turned as mod/tools/simpstage.py turns them) */
static uint8_t *shade_place(uint16_t place, bool *backdrop)
{
	*backdrop = (place & 0x8000u) != 0u;
	if (*backdrop)
		return (place & 0x7FFFu) < 16u * (unsigned)g_views[g_shade_which].rows
			? (uint8_t *)g_views[g_shade_which].palette + 3u * (place & 0x7FFFu) : NULL;
	return (g_shade.page * 256u + place) * 2u + 1u < sizeof(mod_palette) ? mod_palette + (g_shade.page * 256u + place) * 2u : NULL;
}

static void shade_set(uint16_t place, unsigned word)
{
	bool backdrop;
	uint8_t *at = shade_place(place, &backdrop);

	if (!at)
		return;
	if (backdrop)
	{
		for (unsigned part = 0; part < 3u; part++)
		{
			const unsigned five = (word >> (5u * part)) & 31u;

			at[part] = (uint8_t)(five << 3 | five >> 2);
		}
		return;
	}
	at[0] = (uint8_t)(word >> 8);
	at[1] = (uint8_t)word;
}

/* each place's colour as it was loaded: kept the first time, put back by mod_boss_reset */
static void shade_keep(void)
{
	if (g_shade.have_kept)
		return;
	g_shade.have_kept = true;
	for (unsigned number = 0; number < g_shade.effects; number++)
		for (unsigned place = 0; place < g_shade.effect[number].count; place++)
		{
			bool backdrop;
			const uint8_t *at = shade_place(g_shade.effect[number].places[place], &backdrop);

			if (at && backdrop)
			{
				g_shade.kept[number][place][0] = (uint8_t)((at[0] >> 3) | (at[1] >> 3) << 5);
				g_shade.kept[number][place][1] = (uint8_t)((at[1] >> 6) | (at[2] >> 3) << 2);
			}
			else if (at)
			{
				g_shade.kept[number][place][0] = at[1];
				g_shade.kept[number][place][1] = at[0];
			}
		}
}

static void shade_start(unsigned job, unsigned number)
{
	if (number >= g_shade.effects || job >= SHADE_JOBS)
		return;
	g_shade.job[job].effect = (int)number;
	g_shade.job[job].step = 0;
	g_shade.job[job].wait = 0;
}

/* the boss's colours as loaded, and no effects running (at his coming in, and the stage's start) */
void mod_boss_reset(void)
{
	shade_of_stage();
	shade_keep();
	for (unsigned job = 0; job < SHADE_JOBS; job++)
		g_shade.job[job].effect = -1;
	for (unsigned number = 0; number < g_shade.effects; number++)
		for (unsigned place = 0; place < g_shade.effect[number].count; place++)
			shade_set(g_shade.effect[number].places[place], (unsigned)g_shade.kept[number][place][1] << 8 | g_shade.kept[number][place][0]);
}

/* one of the effects his program asks for (MOD_BOSS_), in a free job (or the one already running it) */
void mod_boss_effect(unsigned which)
{
	const unsigned number = 6u + which;
	unsigned job, free_job = SHADE_JOBS;

	shade_of_stage();

	for (job = 1; job < SHADE_JOBS; job++)
	{
		if (g_shade.job[job].effect == (int)number)
			break;
		if (g_shade.job[job].effect < 0 && free_job == SHADE_JOBS)
			free_job = job;
	}
	shade_start(job < SHADE_JOBS ? job : free_job, number);
}

/* whether one of those effects is running (one that goes round for ever, until a reset) */
bool mod_boss_effect_on(unsigned which)
{
	shade_of_stage();
	for (unsigned job = 1; job < SHADE_JOBS; job++)
		if (g_shade.job[job].effect == (int)(6u + which))
			return true;
	return false;
}

/* each frame of the boss's: his colours' level (a new one starts its effect in the first job), and a frame of
   every job */
void mod_boss_shade(unsigned level)
{
	shade_of_stage();
	if (level < 6u && g_shade.job[0].effect != (int)level)
		shade_start(0, level);
	for (unsigned job = 0; job < SHADE_JOBS; job++)
	{
		const shade_effect *effect;
		const uint8_t *step;

		if (g_shade.job[job].effect < 0)
			continue;
		if (g_shade.job[job].wait != 0u && --g_shade.job[job].wait != 0u)
			continue;
		effect = &g_shade.effect[g_shade.job[job].effect];
		if (g_shade.job[job].step >= effect->steps)
		{
			if (!effect->loops)
			{
				g_shade.job[job].effect = -1;   /* (stopped: its last colours stay) */
				continue;
			}
			g_shade.job[job].step = 0;
		}
		step = effect->first + g_shade.job[job].step * (1u + 2u * effect->count);
		for (unsigned place = 0; place < effect->count; place++)
			shade_set(effect->places[place], (unsigned)step[1 + 2 * place] << 8 | step[2 + 2 * place]);
		g_shade.job[job].wait = step[0];
		g_shade.job[job].step++;
	}
}

/* one stage's file (mod/tools/build_stage.py): its backdrop, then that game's list of the stage (how many, then
   MOD_STAGE_RECORD bytes each), then its blocks, each its tag, its length (32 bits) and what it holds: the boss's
   colours ('SHD2', Springfield's), the floor ('FLR1'), the camera ('CAM1') and the waves ('WAV1', Krustyland's) */
static void load_one(const char *path, unsigned which)
{
	FILE *file = fopen(path, "rb");
	mod_stage_view *view = &g_views[which];
	uint8_t *data;
	long size;

	if (!file)
		return;
	fseek(file, 0, SEEK_END);
	size = ftell(file);
	fseek(file, 0, SEEK_SET);
	data = (uint8_t *)malloc((size_t)(size > 0 ? size : 1));
	if (!data || size < 12 || fread(data, 1, (size_t)size, file) != (size_t)size || memcmp(data, "STG1", 4) != 0)
	{
		free(data);
		fclose(file);
		return;
	}
	fclose(file);
	memset(view, 0, sizeof(*view));
	g_cor[which] = NULL;
	g_cor_count[which] = 0;
	view->width = data[4] << 8 | data[5];
	view->height = data[6] << 8 | data[7];
	view->tiles = data[8] << 8 | data[9];
	view->rows = data[10] << 8 | data[11];
	view->palette = data + 12;
	view->cells = view->palette + 48 * view->rows;
	view->layer[0] = view->cells + 64 * view->tiles;
	view->layer[1] = view->layer[0] + 2 * view->width * view->height;
	if (view->rows > MOD_STAGE_ROWS || (size_t)size < (size_t)(view->layer[1] - data) + 2u * (size_t)view->width * (size_t)view->height)
	{
		free(data);
		return;
	}
	g_files[which] = data;
	{
		const uint8_t *after = view->layer[1] + 2 * view->width * view->height;
		const size_t left = (size_t)size - (size_t)(after - data);
		const uint8_t *rest;
		size_t rest_left;

		view->spawn_count = left >= 2u ? after[0] << 8 | after[1] : 0;
		view->spawns = after + 2;
		if (left < 2u + MOD_STAGE_RECORD * (size_t)view->spawn_count)
		{
			view->spawn_count = 0;
			return;
		}
		rest = view->spawns + MOD_STAGE_RECORD * view->spawn_count;
		rest_left = (size_t)(data + size - rest);
		while (rest_left >= 8u)
		{
			const size_t length = (size_t)rest[4] << 24 | (size_t)rest[5] << 16 | (size_t)rest[6] << 8 | rest[7];
			const uint8_t *const payload = rest + 8;

			if (length > rest_left - 8u)
				break;
			if (memcmp(rest, "SHD2", 4) == 0)
			{
				g_shade_which = which;
				shade_load(payload, length);
			}
			else if (memcmp(rest, "FLR1", 4) == 0 && length >= 3u && length >= 3u + (size_t)(payload[0] << 8 | payload[1]) * payload[2])
			{
				view->floor_columns = payload[0] << 8 | payload[1];
				view->floor_rows = payload[2];
				view->floor = payload + 3;
			}
			else if (memcmp(rest, "CAM1", 4) == 0 && length >= MOD_CAMERA_HEAD + 1u
				&& length >= MOD_CAMERA_HEAD + 1u + (size_t)payload[MOD_CAMERA_HEAD] * MOD_CAMERA_ENTRY)
				view->camera = payload;
			else if ((memcmp(rest, "CLF1", 4) == 0 && length >= 2u) || (memcmp(rest, "CLF2", 4) == 0 && length >= 4u))
			{
				const bool wider = rest[3] == '2';
				const unsigned size = wider ? 4u : 2u;
				const uint8_t *at = payload + (wider ? 4 : 2);
				const unsigned count = payload[0] << 8 | payload[1];

				view->picture_cell = (int)size;
				view->picture_sky = wider && (payload[2] << 8 | payload[3]) != 0xFFFF ? (payload[2] << 8 | payload[3]) : -1;
				for (unsigned picture = 0; picture < count && picture < MOD_PICTURES; picture++)
				{
					const unsigned wide = at[0] << 8 | at[1], high = at[2] << 8 | at[3];

					if ((size_t)(at + 4 + size * wide * high - payload) > length)
						break;
					view->picture[picture] = at + 4;
					view->picture_width[picture] = (int)wide;
					view->picture_height[picture] = (int)high;
					at += 4 + size * wide * high;
				}
			}
			else if (memcmp(rest, "PIT1", 4) == 0 && which == 1u && length >= 6u)
			{
				g_pit.first = payload[0] << 8 | payload[1];
				g_pit.columns = payload[2] << 8 | payload[3];
				g_pit.rows = payload[4] << 8 | payload[5];
				if (length >= 6u + 2u * (size_t)g_pit.columns * g_pit.rows && g_pit.first + g_pit.columns <= (unsigned)view->width
					&& g_pit.rows <= (unsigned)view->height)
					g_pit.cells = payload + 6;
			}
			else if (memcmp(rest, "FIX1", 4) == 0 && length >= 4u)       /* (a bonus stage's fixed layer) */
			{
				view->fix_first = payload[0] << 8 | payload[1];
				view->fix_row[0] = payload[2];
				view->fix_row[1] = payload[3];
				view->fix_on = view->fix_first + 256 <= view->tiles;
				view->fix_tables = length >= 4u + MOD_BONUS_TABLES ? payload + 4 : NULL;
			}
			else if (memcmp(rest, "COR1", 4) == 0 && length >= 2u && length >= 2u + 8u * (size_t)(payload[0] << 8 | payload[1]))
			{
				g_cor[which] = payload + 2;
				g_cor_count[which] = payload[0] << 8 | payload[1];
			}
			else if (memcmp(rest, "WAV1", 4) == 0 && length >= 1u)
			{
				view->waves = payload;
				view->waves_length = (int)length;
			}
			rest += 8u + length;
			rest_left -= 8u + length;
		}
	}
	show_colours_of(which);
}

void mod_stage_load(const char *folder)
{
	char path[1024];

	if (g_file || !folder)
		return;
	snprintf(path, sizeof(path), "%s/simpsons/stage.bin", folder);
	load_one(path, 0u);
	for (unsigned which = 1; which < STAGE_FILES && g_files[which - 1u]; which++)
	{
		snprintf(path, sizeof(path), "%s/simpsons/stage%u.bin", folder, which + 1u);
		load_one(path, which);
	}
	for (unsigned bonus = 1; bonus <= 2u; bonus++)  /* (the bonus stages': their pictures, mod/tools/build_stage.py) */
	{
		snprintf(path, sizeof(path), "%s/simpsons/bonus%u.bin", folder, bonus);
		load_one(path, STAGE_FILES - 1u + bonus);
	}
}

/* A bonus stage shown (1 or 2; 0 none): its file's pictures and fixed layer are the scene's from now on, whatever the
   stage (src/objects/mod_goon.c, the bonus stages) */
int mod_stage_bonus(int which)
{
	if (which < 0 || which > 2 || (which && !g_files[STAGE_FILES - 1u + (unsigned)which]))
		which = 0;
	g_bonus = (unsigned)which;
	if (g_bonus)
	{
		mod_stage_view *const view = &g_views[STAGE_FILES - 1u + g_bonus];

		view->on = 1;
		view->picture_wide = 1;
		memset(view->fix, 0, sizeof(view->fix));
	}
	return (int)g_bonus;
}

/* a cell of the bonus stage's fixed layer, on the screen's cells (40 by 28): its tile (0 to 255: that game's 3200
   on) in its colour (0 or 1: that layer's rows 2 and 3, as the bonus's palette loads them), or none (tile < 0) */
void mod_stage_fix(int column, int row, int tile, int colour)
{
	mod_stage_view *const view = &g_views[file_of_stage()];

	column += MOD_FIX_LEFT;         /* (the screen's column: from MOD_FIX_LEFT left of the board's, in WIDE) */
	if (column < 0 || column >= MOD_FIX_COLUMNS || row < 0 || row >= MOD_FIX_ROWS)
		return;
	view->fix[row][column] = (uint16_t)(tile < 0 ? 0u : 1u + ((unsigned)tile & 0xFFu) + ((colour & 1) ? 0x100u : 0u));
}

/* a bonus stage's results' tables (mod/tools/build_stage.py, BONUS_RESULTS: that game's 021D9C on), or NULL */
const uint8_t *mod_stage_bonus_tables(void)
{
	return g_bonus ? g_views[file_of_stage()].fix_tables : NULL;
}

void mod_stage_fix_clear(void)
{
	memset(g_views[file_of_stage()].fix, 0, sizeof(g_views[file_of_stage()].fix));
}

/* The stage the players chose before the game started (system/mod_select.c): 0 the turtle game's own stages, 1 the
   other game's first, Springfield's downtown, 2 its second, Krustyland, 3 its third's forest, 4 its cemetery, 5 its
   fourth, Moe's Tavern, 6 its fifth, Springfield Butte, 7 its sixth, Dreamland, 8 its seventh, Channel 6, and 9 its
   eighth, the Springfield Nuclear Power Plant. TMNT_STAGE=1 to 9 chooses one
   from the start, for tests. Only the stages
   whose data is there can be chosen: the count, the turtles' and those loaded */
static int g_chosen = -1;

unsigned mod_stage_count(void)
{
	unsigned count = 1;

	while (count <= STAGE_FILES && g_files[count - 1u])
		count++;
	return count;
}

/* the games to choose from: the turtles' stages, and the other game's, when its data is there, from its first,
   Springfield (all of its stages one after another, then the turtles'; TMNT_STAGE=2 to 5 starts at a later one, for
   tests) */
unsigned mod_stage_choices(void)
{
	return mod_stage_count() > 1u ? 2u : 1u;
}

/* the stage a choice starts the games on: the turtles' (0) or the other game's first (1) */
unsigned mod_stage_of_choice(unsigned choice)
{
	return choice != 0u && mod_stage_count() > 1u ? 1u : 0u;
}

/* ... and the choice a stage is: any of the other game's, its */
unsigned mod_choice_of_stage(unsigned stage)
{
	return stage != 0u ? 1u : 0u;
}

unsigned mod_stage_chosen(void)
{
	if (g_chosen < 0)
		g_chosen = getenv("TMNT_STAGE") ? atoi(getenv("TMNT_STAGE")) : 0;
	return (unsigned)g_chosen < mod_stage_count() ? (unsigned)g_chosen : 0u;
}

void mod_stage_choose(unsigned stage)
{
	g_chosen = (int)(stage % mod_stage_count());
}

/* the game's side, each frame: whether the backdrop is to be shown, and where the area's back layer is, in pixels */
static unsigned g_shake;
static int g_black;
static int g_lift_from, g_lift;

/* the front layer's part from 'from_x' across its map on drawn so many pixels up, nothing under it (Channel 6's
   helicopter, which is in its map, taking off: that game scrolls the layer up, blanking the rows that come round);
   0 as it is */
void mod_stage_lift(int from_x, int pixels)
{
	g_lift_from = from_x;
	g_lift = pixels;
}

/* nothing of the stage shown, black behind the sprites and the panels (after a bonus stage, whose stage is over:
   until the next stage starts), or as it is: whichever stage's view is the one shown */
void mod_stage_black(int on)
{
	g_black = on != 0;
}

/* The power plant begins with its entrance scene, a picture: its own backdrop is black until the game's code says the
   stage has begun (src/objects/mod_goon.c, power_plant_frame, which the frames before the stage starts do not run) */
#define PLANT_FILE 8u
static int g_plant_begun;
void mod_stage_plant_begun(int on)
{
	g_plant_begun = on != 0;
}

/* the backdrop shaken up and down for some frames (as that game's screen shakes when its boss lands) */
void mod_stage_shake(unsigned frames)
{
	g_shake = frames;
}

void mod_stage_camera(int on, int x, int y)
{
	const unsigned which = file_of_stage();
	mod_stage_view *const view = &g_views[which];

	for (unsigned other = 0; other < ALL_FILES; other++)
		if (other != which)
			g_views[other].on = 0;
	/* (by 3, or with the Japanese set's bosses by its table's 2: runtime/src/mod_japanese.c) */
	const int shake = mod_japanese(MOD_SIMPSONS_JAPANESE_BOSSES) ? (int)mod_japanese_byte("screen_shake_steps", 0u, 3u) : 3;

	view->shake = g_shake ? ((g_shake & 2u) ? shake : -shake) : 0;
	if (g_shake)
		g_shake--;
	if (getenv("TMNT_STAGE_LOG"))
	{
		static int count;

		if (count++ % 600 == 0)
			fprintf(stderr, "stage: wanted %d, loaded %d, the layer at %d, %d\n", on, g_files[which] != NULL, x, y);
	}
	view->on = (on || g_bonus) && g_files[which] != NULL;
	view->black = (g_black || (which == PLANT_FILE && !g_plant_begun)) && !g_bonus;
	view->lift_from = g_lift_from;
	view->lift = g_lift;
	if (view->flash > 0 && on)
		view->flash--;
	view->x = x;
	view->y = y;
}

/* the view of the stage being played (or chosen) */
/* a picture of the stage's shown in its layers' place (1 or 2: Krustyland's cliff scene's), scrolled up so far, or
   none (0); and everything darker by so many steps */
void mod_stage_picture(int which, int scroll_y)
{
	mod_stage_view *const view = &g_views[file_of_stage()];

	view->picture_on = which >= 1 && which <= MOD_PICTURES && view->picture[which - 1] ? which : 0;
	view->picture_front = 0;
	view->picture_front_y = 0;
	view->picture_x = view->picture_front_x = 0;
	view->picture_blank = 0;
	view->picture_y = scroll_y;
	if (!view->picture_on)
		view->fade = 0;
}

/* two of the stage's pictures shown in its layers' place, one over the other (Springfield Butte's end scene's: its
   areas' layers A and B), or none (0) */
void mod_stage_pictures(int back, int front)
{
	mod_stage_picture(back, 0);
	g_views[file_of_stage()].picture_front = front >= 1 && front <= MOD_PICTURES && g_views[file_of_stage()].picture[front - 1] ? front : 0;
}

/* ... and other places of theirs (the car scene after the second bonus stage: a strip each) */
void mod_stage_blank_rects(const int rects[4][4])
{
	memcpy(g_views[file_of_stage()].blank_rect, rects, sizeof(g_views[file_of_stage()].blank_rect));
}

void mod_stage_picture_x(int back, int front)
{
	g_views[file_of_stage()].picture_x = back;
	g_views[file_of_stage()].picture_front_x = front;
}

/* a bonus stage's pictures drawn past that game's 288 columns (their sides made), or as there (the car scene: the
   family over it cut at its edges, which wider would show) */
void mod_stage_picture_wide(int on)
{
	g_views[file_of_stage()].picture_wide = on;
}

/* ... or, no wider than that game's 288 columns, its sides black over the sprites too (Channel 6's end scene's
   helicopter comes in from past them) */
void mod_stage_picture_bars(int on)
{
	g_views[file_of_stage()].picture_bars = on;
}

/* the pictures shown scrolled up so far, each by its own (a bonus stage's TV: its screen's board rises behind it) */
void mod_stage_picture_y(int back, int front)
{
	g_views[file_of_stage()].picture_y = back;
	g_views[file_of_stage()].picture_front_y = front;
}

/* Dreamland's closing scene's: everything but the players' panels lit toward white, a step of 8 in each of a
   colour's parts a step (that game's palette job of kind 5, request 0EFF), up to 31; and its back picture's lines
   each put across by its own (its dream's wave over layer A's line scroll), or straight (NULL) */
void mod_stage_whiten(int steps)
{
	g_views[file_of_stage()].whiten = steps < 0 ? 0 : steps > 31 ? 31 : steps;
}

/* the family on the lake's bank (Springfield Butte's end scene, Dreamland's): those not played (bits by that game's
   sets: 1 Marge, 2 Homer, 4 Bart, 8 Lisa) left out of the picture over the bank, as there (blank_absent_player) */
void mod_stage_blank(int family)
{
	/* (by default the lake's bank's: a quarter of the picture each, 18 cells by 14: Marge's the lower left, Homer's
	   the upper left, Bart's the lower right, Lisa's the upper right) */
	static const int k_quarters[4][4] = { { 0, 14, 18, 14 }, { 0, 0, 18, 14 }, { 18, 14, 18, 14 }, { 18, 0, 18, 14 } };
	mod_stage_view *const view = &g_views[file_of_stage()];

	view->picture_blank = family & 0x0F;
	memcpy(view->blank_rect, k_quarters, sizeof(k_quarters));
}

void mod_stage_wave(const int16_t *lines)
{
	mod_stage_view *const view = &g_views[file_of_stage()];

	view->wave_on = lines != NULL;
	if (lines)
		memcpy(view->wave, lines, sizeof(view->wave));
}

/* the screen lit white for so many frames (the forest's lightning: that game's palette job of kind 6, request 0E08,
   at its stage_cue) */
void mod_stage_flash(int frames)
{
	g_views[file_of_stage()].flash = frames > 0 ? frames : 0;
}

/* a layer (0 the back, A; 1 the front, B) drawn so far across and down from where the camera has the stage (the
   cemetery's: its shaft going up past its elevator, then both put over for its corridor; 0, 0 the others) */
void mod_stage_layer_offset(int which, int dx, int dy)
{
	mod_stage_view *const view = &g_views[file_of_stage()];

	if (which >= 0 && which < 2)
	{
		view->layer_dx[which] = dx;
		view->layer_dy[which] = dy;
	}
}

/* Dreamland's (that game's dreamland_scroll): its back layer, the starry sky, going round in its height as it scrolls
   on without end, and the sprites drawn so far up as its front layer bobs */
void mod_stage_layer_wrap(int which, int on)
{
	if (which >= 0 && which < 2)
		g_views[file_of_stage()].layer_wrap[which] = on != 0;
}

void mod_stage_sprite_offset(int dy)
{
	g_views[file_of_stage()].sprite_dy = dy;
}

int mod_stage_sprite_dy(void)
{
	const mod_stage_view *const view = &g_views[file_of_stage()];

	return view->on ? view->sprite_dy : 0;
}

void mod_stage_fade(int steps)
{
	g_views[file_of_stage()].fade = steps < 0 ? 0 : steps > 31 ? 31 : steps;
}

/* The power plant's office's wall broken open where Mr. Burns' portrait hangs (that game's burns_breakout_break_wall
   blanks the front layer's cells over it, 32 across and 16 down from its tile RAM's 30AC: the map's columns 108 to
   139, its rows 2 to 18; the hole is in the back layer under them), or as it was */
#define HOLE_FIRST 108
#define HOLE_COLUMNS 32
#define HOLE_TOP 2
#define HOLE_ROWS 17
void mod_stage_hole(int on)
{
	static uint8_t kept[2 * HOLE_COLUMNS * HOLE_ROWS];
	static bool open;
	static unsigned of;
	const unsigned which = open ? of : file_of_stage();
	uint8_t *layer = g_files[which] ? (uint8_t *)g_views[which].layer[1] : NULL;
	const int width = layer ? g_views[which].width : 0;

	if (!layer || (on != 0) == open || width < HOLE_FIRST + HOLE_COLUMNS || g_views[which].height < HOLE_TOP + HOLE_ROWS)
		return;
	for (int row = 0; row < HOLE_ROWS; row++)
		for (int column = 0; column < HOLE_COLUMNS; column++)
		{
			uint8_t *at = layer + 2 * ((HOLE_TOP + row) * width + HOLE_FIRST + column);

			if (on)
			{
				memcpy(kept + 2 * (row * HOLE_COLUMNS + column), at, 2u);
				memcpy(at, layer + 2 * (width - 1), 2u);        /* (its first row's last cell: nothing drawn) */
			}
			else
				memcpy(at, kept + 2 * (row * HOLE_COLUMNS + column), 2u);
		}
	open = on != 0;
	of = which;
}

/* Krustyland's stage broken open after its boss (its pit's columns over layer B), or as it was */
void mod_stage_pit(int on)
{
	uint8_t *layer = (uint8_t *)g_views[1].layer[1];

	if (!g_pit.cells || !layer || (on != 0) == g_pit.on)
		return;
	if (!g_pit.kept && (g_pit.kept = (uint8_t *)malloc(2u * g_pit.columns * g_pit.rows)) == NULL)
		return;
	for (unsigned column = 0; column < g_pit.columns; column++)
		for (unsigned row = 0; row < g_pit.rows; row++)
		{
			uint8_t *at = layer + 2u * ((size_t)row * (unsigned)g_views[1].width + g_pit.first + column);
			uint8_t *kept = g_pit.kept + 2u * (column * g_pit.rows + row);

			if (on)
			{
				memcpy(kept, at, 2u);
				memcpy(at, g_pit.cells + 2u * (column * g_pit.rows + row), 2u);
			}
			else
				memcpy(at, kept, 2u);
		}
	g_pit.on = on != 0;
}

const mod_stage_view *mod_stage(void)
{
	const unsigned which = file_of_stage();

	return g_files[which] ? &g_views[which] : NULL;
}

/* The backdrop's map's column at the board's screen's first (runtime/src/video.c, draw_stage_layer): the area's back
   layer's place less 32, kept within the map */
int mod_stage_scroll_x(const mod_stage_view *stage)
{
	const int wide = 8 * stage->width;

	return stage->x - 32 < 0 ? 0 : stage->x - 32 > wide - 320 ? wide - 320 : stage->x - 32;
}

/* (the camera record's entries: mod/tools/build_stage.py's CAM1, src/system/mod_simpsons_stage.c's camera_block) */
#define CAMERA_ENTRIES_AT 24u

/* WIDE (mod_stage_room): the furthest the camera goes across, by its record (its entries' stops and the places it goes
   on from): the map past that and the screen is no part of the stage (Krustyland's past its boss's part is empty); -1
   for no record. (Here, with the record's reader, so that what links the runtime without the game, kref, links) */
int mod_simpsons_camera_most(void)
{
	const mod_stage_view *view = mod_stage();
	const uint8_t *camera = view && view->camera ? view->camera : NULL;
	int most = -1;

	for (unsigned entry = 0; camera && entry < camera[CAMERA_ENTRIES_AT]; entry++)
	{
		const uint8_t *data = camera + CAMERA_ENTRIES_AT + 1u + MOD_CAMERA_ENTRY * entry;
		const int place = data[2] == 0u ? (int)((unsigned)data[3] << 8 | data[4]) : 0;
		const int past = (int)((unsigned)data[0] << 8 | data[1]);

		most = place > most ? place : most;
		most = past > most && past < 0xFFFF ? past : most;
	}
	return most;
}


/* WIDE (the console version's): how far the backdrop's map goes past the board's 320 columns at its left and its
   right now, for the sides the console shows (console/wide.c); 0 when not on the backdrop's map (a scene's picture:
   the board's 320). Not one of the other game's stages: 0, and the caller's room as it was (the turtle game's own
   stages measure theirs from their layers; set to 0 here before, it left them no room at all: no WIDE there) */
int mod_stage_room(int *left, int *right)
{
	const mod_stage_view *stage = mod_stage();

	if (!stage || !stage->on)
		return 0;
	*left = *right = 0;
	if (stage->picture_on && stage->picture_wide)  /* (a bonus stage's pictures: their sides made, as wide as WIDE goes) */
	{
		*left = *right = 0x200;
		return 1;
	}
	if (!stage->picture_on)
	{
		const int most = mod_simpsons_camera_most();    /* (the camera's furthest: past it, nothing of the stage) */
		const int end = most >= 0 && most < 8 * stage->width - 320 ? most : 8 * stage->width - 320;

		*left = mod_stage_scroll_x(stage);
		*right = end - *left > 0 ? end - *left : 0;
	}
	return 1;
}

/* WIDE's sides now (console/wide.c sets them each frame; TMNT Arcade none): where the screen's edges are for what
   comes in and goes off on the other game's stages */
static int g_wide_left, g_wide_right;

void mod_set_wide_sides(int left, int right)
{
	g_wide_left = left > 0 ? left : 0;
	g_wide_right = right > 0 ? right : 0;
}

int mod_wide_left(void)
{
	return g_wide_left;
}

int mod_wide_right(void)
{
	return g_wide_right;
}

/* the floor of the stage being played: the cell 'row' rows below its floor's top line (the map's line 128) of the
   column of 8 pixels 'column' across its map: 0xFF a wall, else the floor's height in eights; -1 where the stage
   gives none */
/* The cemetery's elevator stopped at the shaft's foot (that game's cemetery_scroll_slow_down): 6 rows of 9 cells of
   floor laid in its floor map (4460: from column 32 and the map's line 136, here row 1), the elevator's floor joined
   to the corridor's; 'on' 0 puts the walls back (the stage again from its start) */
#define CEMETERY_FLOOR_COLUMN   32
#define CEMETERY_FLOOR_ROW      1
#define CEMETERY_FLOOR_COLUMNS  9
#define CEMETERY_FLOOR_ROWS     6
static uint8_t g_cemetery_kept[CEMETERY_FLOOR_COLUMNS][CEMETERY_FLOOR_ROWS];
static bool g_cemetery_laid;

void mod_stage_cemetery_floor(int on)
{
	mod_stage_view *const view = &g_views[3];
	uint8_t *floor = (uint8_t *)view->floor;

	if (!floor || (on != 0) == g_cemetery_laid || view->floor_columns < CEMETERY_FLOOR_COLUMN + CEMETERY_FLOOR_COLUMNS
		|| view->floor_rows < CEMETERY_FLOOR_ROW + CEMETERY_FLOOR_ROWS)
		return;
	for (int column = 0; column < CEMETERY_FLOOR_COLUMNS; column++)
		for (int row = 0; row < CEMETERY_FLOOR_ROWS; row++)
		{
			uint8_t *cell = &floor[(CEMETERY_FLOOR_COLUMN + column) * view->floor_rows + CEMETERY_FLOOR_ROW + row];

			if (on)
			{
				g_cemetery_kept[column][row] = *cell;
				*cell = 0u;             /* (that game's floor code 10: the ground) */
			}
			else
				*cell = g_cemetery_kept[column][row];
		}
	g_cemetery_laid = on != 0;
}

/* Moe's Tavern's booths' scenery come down at its end (that game's moes_street_scenery_dropper, 02C37E): its floor
   map's 32 columns from 'column' on, 6 cells down from 'row', laid as the ground, but for the top cell of the first
   two (no floor there); or, off, as they were (the stage's start) */
#define MOES_FLOOR_COLUMNS      32
#define MOES_FLOOR_ROWS         6
static uint8_t g_moes_kept[MOES_FLOOR_COLUMNS][MOES_FLOOR_ROWS];
static int g_moes_laid_column = -1, g_moes_laid_row;

void mod_stage_moes_floor(int on, int column, int row)
{
	mod_stage_view *const view = &g_views[4];
	uint8_t *floor = (uint8_t *)view->floor;

	if (!floor || (on != 0) == (g_moes_laid_column >= 0))
		return;
	if (!on)
	{
		column = g_moes_laid_column;
		row = g_moes_laid_row;
	}
	if (column < 0 || row < 0 || column + MOES_FLOOR_COLUMNS > view->floor_columns || row + MOES_FLOOR_ROWS > view->floor_rows)
		return;
	for (int at = 0; at < MOES_FLOOR_COLUMNS; at++)
		for (int down = 0; down < MOES_FLOOR_ROWS; down++)
		{
			uint8_t *cell = &floor[(column + at) * view->floor_rows + row + down];

			if (on)
			{
				g_moes_kept[at][down] = *cell;
				*cell = at < 2 && down == 0 ? 0xFFu : 0u;
			}
			else
				*cell = g_moes_kept[at][down];
		}
	g_moes_laid_column = on ? column : -1;
	g_moes_laid_row = row;
}

int mod_stage_floor(int column, int row)
{
	const mod_stage_view *view = mod_stage();

	if (!view || !view->floor || row < 0 || row >= view->floor_rows)
		return -1;
	column = column < 0 ? 0 : column >= view->floor_columns ? view->floor_columns - 1 : column;
	return view->floor[column * view->floor_rows + row];
}
