/**
 *    Name:        mod_attract.c
 *    Description: MOD: the other game's attract in this one's place, when that game is the one chosen
 *
 *    The other game itself runs beside this one (runtime/src/mod_simpsons_game.c, its own library, when the game is
 *    built with it), from its assets in assets/simpsons/game: started the first time its attract is wanted, then a
 *    frame of it for each frame of this game's that shows it, held where it is while it is not shown (it goes on
 *    from there the next time). While it shows, its picture is this game's (runtime/src/video.c, mod_attract_line)
 *    and its sound this game's sound (runtime/src/sound_board.c: this game's own quiet, mod_attract_gain, and that
 *    game's in its place, mod_attract_sound_next). This game's own attract goes on underneath, unseen and unheard:
 *    a coin, a START, the menus are its, as ever.
 */
#include "game/data.h"
#include "tmnt/machine.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#ifdef MOD_SIMPSONS_GAME
int mod_simpsons_game_start(const char *folder);
void mod_simpsons_game_step(void);
const uint32_t *mod_simpsons_game_pixels(uint64_t *frames);
const int16_t *mod_simpsons_game_audio(size_t *count, uint32_t *rate);
#else
static int mod_simpsons_game_start(const char *folder) { (void)folder; return 0; }
static void mod_simpsons_game_step(void) { }
static const uint32_t *mod_simpsons_game_pixels(uint64_t *frames) { *frames = 0; return NULL; }
static const int16_t *mod_simpsons_game_audio(size_t *count, uint32_t *rate) { *count = 0; *rate = 0; return NULL; }
#endif

#define WIDTH       320         /* (that game's frame: simpsons-decomp's SIMPSONS_VIDEO_WIDTH by its HEIGHT, as this one's) */
#define HEIGHT      224
#define RING        32768       /* (its sound waiting to be mixed: a power of two, mono) */
#define KEEP        8192        /* (no more than this waiting: what is over it, from a frame rate a little faster than
	                           this game's, is left out) */

static char g_folder[1024];
static int g_state;             /* 0 not started, 1 running, -1 cannot be (no library, no assets) */
static int g_wanted, g_shown;
static float g_ring[RING];
static uint32_t g_written, g_rate;
static double g_read;

void mod_attract_load(const char *folder)
{
	if (folder)
		snprintf(g_folder, sizeof(g_folder), "%s/simpsons/game", folder);
}

/* whether the other game's attract is wanted in this one's this frame (TMNT Arcade's attract with that game chosen:
   src/system/mod_select.c; the console version's attract page: console/console.c) */
void mod_attract_want(int on)
{
	g_wanted = on;
}

int mod_attract_shown(void)
{
	return g_shown;
}

/* once a frame of this game's: a frame of that game's while it is wanted */
void mod_attract_frame(void)
{
	size_t count;
	const int16_t *samples;
	uint64_t frames;

	if (!g_wanted || g_state < 0 || !g_folder[0])
	{
		g_shown = 0;
		return;
	}
	if (g_state == 0)
	{
		g_state = mod_simpsons_game_start(g_folder) ? 1 : -1;
		if (getenv("TMNT_STAGE_LOG"))
			fprintf(stderr, "frame %llu: the other game's attract %s\n", (unsigned long long)tmnt_board.frame,
				g_state > 0 ? "starts" : "cannot start");
		if (g_state < 0)
			return;
	}
	mod_simpsons_game_step();
	samples = mod_simpsons_game_audio(&count, &g_rate);
	for (size_t index = 0; samples && index < count; index++)
		g_ring[g_written++ & (RING - 1u)] = ((float)samples[2 * index] + (float)samples[2 * index + 1]) / 65536.0f;
	if ((double)g_written - g_read > KEEP)
		g_read = (double)g_written - KEEP / 2;
	g_shown = mod_simpsons_game_pixels(&frames) != NULL && frames > 0u;
	if (getenv("TMNT_STAGE_LOG"))   /* (for tests: where it is, and how loud its sound is, every 600 of its frames) */
	{
		static double level;

		for (size_t index = 0; samples && index < count; index++)
			level += (double)samples[2 * index] * samples[2 * index];
		if (frames % 600u == 0u)
		{
			fprintf(stderr, "frame %llu: the other game's attract at its frame %llu, its sound %.0f\n",
				(unsigned long long)tmnt_board.frame, (unsigned long long)frames, level > 0.0 ? sqrt(level / (600.0 * 800.0)) : 0.0);
			level = 0.0;
		}
	}
}

/* its picture's line 'y' in this game's: 'width' colours, the board's column 0 at 'left' (WIDE's sides black) */
void mod_attract_line(uint32_t *colours, int y, int width, int left)
{
	uint64_t frames;
	const uint32_t *pixels;

	if (!g_shown || y < 0 || y >= HEIGHT || !(pixels = mod_simpsons_game_pixels(&frames)))
		return;
	for (int x = 0; x < width; x++)
	{
		const int board = x - left;

		colours[x] = board >= 0 && board < WIDTH ? pixels[y * WIDTH + board] : 0u;
	}
}

/* this game's own sound while that game's attract shows: quiet, going down or coming back over a few hundredths of a
   second */
float mod_attract_gain(void)
{
	static float gain = 1.0f;

	if (g_shown)
		gain = gain > 0.002f ? gain - 0.002f : 0.0f;
	else if (gain < 1.0f)
		gain = gain < 0.998f ? gain + 0.002f : 1.0f;
	return gain;
}

/* that game's sound for the mix's next sample at 'rate' (0 while it does not show) */
float mod_attract_sound_next(uint32_t rate)
{
	float sample;

	if (!g_shown || !g_rate || !rate || g_read >= (double)g_written)
		return 0.0f;
	sample = g_ring[(uint32_t)g_read & (RING - 1u)];
	g_read += (double)g_rate / (double)rate;
	return sample;
}
