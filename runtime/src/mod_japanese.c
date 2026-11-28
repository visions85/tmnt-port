/**
 *    Name:        mod_japanese.c
 *    Description: MOD: the Japanese set's features on the other game's stages as this game plays them (CROSSOVER)
 *
 *    The console's OPTIONS > MOD > JAPANESE FEATURES switches (MOD_SIMPSONS_JAPANESE_*, the bits the other game's own
 *    library takes when it plays as itself) reach this game's code too: mod_set_japanese (console/console.c, each
 *    frame of a game; none in a LAN game, whose devices must play the same), taken at each stage's start
 *    (mod_japanese_latch, src/system/mod_simpsons_stage.c), so that a stage plays all through with the same ones.
 *    For tests, in TMNT Arcade too, TMNT_JAPANESE=all (or names: scores,bosses,...) turns them on.
 *
 *    What they change comes from the Japanese set's own program, made from the player's ROM set by the converter
 *    (mod/tools/build_simpsons.py, --japanese) into simpsons/japanese.bin: no data of that game's is in this file.
 *      - patches of data.bin: where the converter's records copied from the World program read other bytes when
 *        the Japanese program's pieces of the same name stand in for the World's (a feature's bits, an address,
 *        the bytes): each written in at the latch when its feature is on, the World's bytes back when it is off;
 *      - pieces of the Japanese program by name, which this game's code reads with a feature on where it has the
 *        World's own values as its own (mod_japanese_piece).
 *    Without the file every feature is off.
 */
#include "game/assets.h"
#include "game/data.h"
#include "tmnt/machine.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct
{
	uint32_t features, address;
	uint16_t length;
	const uint8_t *japanese;
	uint8_t *world;             /* (data.bin's own bytes there, kept at the load) */
} patch;

typedef struct
{
	char name[64];
	uint16_t length;
	const uint8_t *bytes;
} named_piece;

static uint8_t *g_file;
static patch *g_patches;
static size_t g_patch_count;
static named_piece *g_pieces;
static size_t g_piece_count;
static const uint8_t *g_things;        /* (the Japanese stage lists' things: "SPW1"'s records, MOD_JAPANESE_THING bytes) */
static size_t g_thing_count;
static unsigned g_latches;              /* (how many stages have started: the things' code forgets which it put in) */
static uint32_t g_blocks;               /* (the pictures' blocks' address, "JPD1"'s: 0 none) */
static uint32_t g_wanted, g_latched;
static int g_from_environment = -1;     /* (-1 till asked: TMNT_JAPANESE) */
static uint32_t g_environment;

static uint32_t be32(const uint8_t *at)
{
	return ((uint32_t)at[0] << 24) | ((uint32_t)at[1] << 16) | ((uint32_t)at[2] << 8) | at[3];
}

static uint16_t be16(const uint8_t *at)
{
	return (uint16_t)((at[0] << 8) | at[1]);
}

static void forget(void)
{
	for (size_t index = 0; index < g_patch_count; index++)
		free(g_patches[index].world);
	free(g_patches);
	free(g_pieces);
	free(g_file);
	g_patches = NULL;
	g_pieces = NULL;
	g_file = NULL;
	g_things = NULL;
	g_blocks = 0u;
	g_patch_count = g_piece_count = g_thing_count = 0;
	g_latched = 0u;
}

/* simpsons/japanese.bin, after data.bin (runtime/src/assets.c): "JPF1", the patches' count and the pieces' count;
   each patch its features, its address and its length (32, 32 and 16 bits) and its bytes; each piece its name's
   length (8 bits), its name, its length (16 bits) and its bytes */
void mod_japanese_load(const char *folder)
{
	char path[1024];
	FILE *file;
	long size;
	size_t at = 12;

	forget();
	snprintf(path, sizeof(path), "%s/simpsons/japanese.bin", folder);
	if (!(file = fopen(path, "rb")))
		return;
	if (fseek(file, 0, SEEK_END) != 0 || (size = ftell(file)) < 12 || fseek(file, 0, SEEK_SET) != 0
		|| !(g_file = malloc((size_t)size)) || fread(g_file, 1, (size_t)size, file) != (size_t)size
		|| memcmp(g_file, "JPF1", 4) != 0)
	{
		fclose(file);
		forget();
		return;
	}
	fclose(file);
	g_patch_count = be32(g_file + 4);
	g_piece_count = be32(g_file + 8);
	g_patches = calloc(g_patch_count ? g_patch_count : 1u, sizeof(*g_patches));
	g_pieces = calloc(g_piece_count ? g_piece_count : 1u, sizeof(*g_pieces));
	if (!g_patches || !g_pieces)
	{
		forget();
		return;
	}
	for (size_t index = 0; index < g_patch_count; index++)
	{
		patch *p = &g_patches[index];
		const uint8_t *here;

		if (at + 10u > (size_t)size)
			goto bad;
		p->features = be32(g_file + at);
		p->address = be32(g_file + at + 4u);
		p->length = be16(g_file + at + 8u);
		at += 10u;
		if (at + p->length > (size_t)size || !(here = assets_data_at(p->address))
			|| !assets_data_at(p->address + p->length - 1u) || !(p->world = malloc(p->length)))
			goto bad;
		p->japanese = g_file + at;
		memcpy(p->world, here, p->length);
		at += p->length;
	}
	for (size_t index = 0; index < g_piece_count; index++)
	{
		named_piece *n = &g_pieces[index];
		const size_t name_length = at < (size_t)size ? g_file[at] : 0u;

		if (!name_length || name_length >= sizeof(n->name) || at + 1u + name_length + 2u > (size_t)size)
			goto bad;
		memcpy(n->name, g_file + at + 1u, name_length);
		n->name[name_length] = '\0';
		at += 1u + name_length;
		n->length = be16(g_file + at);
		at += 2u;
		if (at + n->length > (size_t)size)
			goto bad;
		n->bytes = g_file + at;
		at += n->length;
	}
	if (at + 12u <= (size_t)size && memcmp(g_file + at, "JPD1", 4) == 0)
	{
		/* (the pictures' blocks: a piece of the program's data at its address, as data.bin; the mod's types 200 on) */
		const uint32_t address = be32(g_file + at + 4u), length = be32(g_file + at + 8u);

		if (at + 12u + length > (size_t)size)
			goto bad;
		if (length && assets_add_piece("simpsons_japanese_data", address, g_file + at + 12u, length))
			g_blocks = address;
		at += 12u + length;
	}
	if (at + 6u <= (size_t)size && memcmp(g_file + at, "SPW1", 4) == 0)
	{
		g_thing_count = be16(g_file + at + 4u);
		if (at + 6u + MOD_JAPANESE_THING * g_thing_count > (size_t)size)
			goto bad;
		g_things = g_file + at + 6u;
	}
	return;
bad:
	fprintf(stderr, "%s: not read (it is not the converter's, or not for this data.bin): the Japanese features are off\n",
		path);
	forget();
}

int mod_japanese_available(void)
{
	return g_file != NULL;
}

void mod_set_japanese(uint32_t features)
{
	g_wanted = features & MOD_SIMPSONS_JAPANESE_ALL;
}

/* At a stage's start: the features it plays with, data.bin's patches written in or taken out by them */
void mod_japanese_latch(void)
{
	if (g_from_environment < 0)
	{
		const char *text = getenv("TMNT_JAPANESE");
		const char *bad = NULL;

		g_environment = text && *text ? mod_simpsons_japanese_named(text, &bad) : 0u;
		if (bad)
			fprintf(stderr, "TMNT_JAPANESE: no feature is named %s\n", bad);
		g_from_environment = 1;
	}
	g_latched = g_file ? (g_wanted | g_environment) : 0u;
	g_latches++;
	{
		/* (the Japanese pictures' rows, in the extra palette's page 11's rows that none of the game's draws with: its
		   row and its 32 bytes each, as the converter put them, JAPANESE_ROWS) */
		size_t length = 0;
		const uint8_t *rows = mod_japanese_piece("palette_rows", &length);

		for (size_t at = 0; rows && at + 33u <= length; at += 33u)
			if (rows[at] < 16u)
				memcpy(&mod_palette[(16u * 11u + rows[at]) * 32u], rows + at + 1u, 32u);
	}
	{
		/* (the panels' gauge in that set's colours with LIFE OVER FULL: its three bars, runtime/src/mod_hud.c) */
		static const char *const k_rows[3] = { "palette_sets_0_0_rest", "palette_sets_0_0_rest_2", "palette_sets_0_0_rest_3" };
		uint8_t rows[3 * 32];
		int all = (g_latched & MOD_SIMPSONS_JAPANESE_LIFE_OVER_FULL) != 0u;

		for (unsigned row = 0; row < 3u && all; row++)
		{
			size_t length = 0;
			const uint8_t *piece = mod_japanese_piece(k_rows[row], &length);

			if (!piece || length < 32u)
				all = 0;
			else
				memcpy(rows + 32u * row, piece, 32u);
		}
		mod_hud_japanese_rows(all ? rows : NULL);
	}
#ifdef MOD_SIMPSONS_SOUND
	{
		/* (the board's Japanese effects, LIFE BONUS's count's sound: on with it, where the file has their pieces) */
		size_t patches_length = 0, priorities_length = 0;
		const uint8_t *patches = mod_japanese_piece("sound_fm_patches", &patches_length);
		const uint8_t *priorities = mod_japanese_piece("sound_effect_priorities", &priorities_length);
		const int on = (g_latched & MOD_SIMPSONS_JAPANESE_LIFE_BONUS) && patches && patches_length >= 75u && priorities
			&& priorities_length >= 4u;

		mod_simpsons_sound_japanese(on, on ? patches : NULL, on ? priorities : NULL);
	}
#endif
	for (size_t index = 0; index < g_patch_count; index++)
	{
		const patch *p = &g_patches[index];
		/* (data.bin's piece is the file as read into memory, the converter's, not a ROM's: it may be written) */
		uint8_t *there = (uint8_t *)assets_data_at(p->address);

		memcpy(there, (g_latched & p->features) ? p->japanese : p->world, p->length);
	}
	if (g_latched && getenv("TMNT_JAPANESE_LOG"))
		fprintf(stderr, "japanese: frame %llu, the stage's features %06X (%u patches of data.bin)\n",
			(unsigned long long)tmnt_board.frame, (unsigned)g_latched, (unsigned)g_patch_count);
}

int mod_japanese(uint32_t feature)
{
	return (g_latched & feature) != 0u;
}

/* A piece of the Japanese program by its name (the converter's list), its length into 'length'; NULL if none */
const uint8_t *mod_japanese_piece(const char *name, size_t *length)
{
	for (size_t index = 0; index < g_piece_count; index++)
		if (!strcmp(g_pieces[index].name, name))
		{
			if (length)
				*length = g_pieces[index].length;
			return g_pieces[index].bytes;
		}
	return NULL;
}

/* The things the Japanese stage lists have that the World's have not (the converter's, simpjapan.py): their records,
   MOD_JAPANESE_THING bytes each (its stage, 1 to 9; when it is due, the camera's x, 16 bits; its place across, 16
   bits, on the map's lines, 16 bits signed, and up; its type there; what it holds; whether it is hidden; its
   feature's bit), and how many */
size_t mod_japanese_things(const uint8_t **records)
{
	*records = g_things;
	return g_things ? g_thing_count : 0u;
}

unsigned mod_japanese_latches(void)
{
	return g_latches;
}

/* The block of one of the pictures the converter made for the features (the mod's types 200 on: its
   JAPANESE_BLOCKS' order), as mod_goon_block_of gives the others'; 0 none */
uint32_t mod_japanese_block(unsigned number)
{
	const uint8_t *count = g_blocks ? assets_data_at(g_blocks) : NULL;

	if (!count || number >= (uint32_t)(count[0] << 24 | count[1] << 16 | count[2] << 8 | count[3]))
		return 0u;
	count = assets_data_at(g_blocks + 4u + 4u * number);
	return count ? (uint32_t)(count[0] << 24 | count[1] << 16 | count[2] << 8 | count[3]) : 0u;
}

/* A byte of such a piece, or 'otherwise' where it has none (or is shorter) */
unsigned mod_japanese_byte(const char *name, size_t offset, unsigned otherwise)
{
	size_t length = 0;
	const uint8_t *bytes = mod_japanese_piece(name, &length);

	return bytes && offset < length ? bytes[offset] : otherwise;
}
