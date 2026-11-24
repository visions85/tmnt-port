/**
 *    Name:        mod_title.c
 *    Description: MOD: the other game's title screen, for the console's title (console/menu.c)
 *
 *    assets/simpsons/title.bin (mod/tools/simptitle.py): its sky's colour, its colours, its two cloud layers (512
 *    pixels across, going round, from their row 32) and its logo, a colour a pixel; colour 0 is none.
 */
#include "game/data.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t *g_file;
static mod_title_data g_title;
static int g_loaded;

static unsigned read16(const uint8_t *at)
{
	return (unsigned)at[0] << 8 | at[1];
}

void mod_title_load(const char *folder)
{
	char path[1024];
	FILE *file;
	long size;
	const uint8_t *at, *end;

	if (g_file || !folder)
		return;
	snprintf(path, sizeof(path), "%s/simpsons/title.bin", folder);
	if (!(file = fopen(path, "rb")))
		return;
	fseek(file, 0, SEEK_END);
	size = ftell(file);
	fseek(file, 0, SEEK_SET);
	g_file = size > 16 ? (uint8_t *)malloc((size_t)size) : NULL;
	if (!g_file || fread(g_file, 1, (size_t)size, file) != (size_t)size || memcmp(g_file, "TTL1", 4) != 0)
		goto bad;
	fclose(file);
	file = NULL;
	end = g_file + size;
	memcpy(g_title.background, g_file + 4, 3);
	g_title.colours = (int)read16(g_file + 7);
	g_title.palette = g_file + 9;
	at = g_title.palette + 3 * g_title.colours;
	for (int layer = 0; layer < 2; layer++)
	{
		if (at + 4 > end)
			goto bad;
		g_title.layer_width = (int)read16(at);
		g_title.layer_height = (int)read16(at + 2);
		g_title.layer[layer] = at + 4;
		at += 4 + (size_t)g_title.layer_width * (size_t)g_title.layer_height;
	}
	if (at + 8 > end || g_title.layer_width != 512)
		goto bad;
	g_title.logo_x = (int16_t)read16(at);
	g_title.logo_y = (int16_t)read16(at + 2);
	g_title.logo_width = (int)read16(at + 4);
	g_title.logo_height = (int)read16(at + 6);
	g_title.logo = at + 8;
	if (g_title.logo + (size_t)g_title.logo_width * (size_t)g_title.logo_height > end)
		goto bad;
	g_loaded = 1;
	return;
bad:
	if (file)
		fclose(file);
	free(g_file);
	g_file = NULL;
}

const mod_title_data *mod_title(void)
{
	return g_loaded ? &g_title : NULL;
}
