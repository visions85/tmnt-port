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
 *
 *    Played as itself (console/simpsons.c: mod_simpsons_drive), it runs here the same way, with that cabinet's
 *    controls, as many of its frames in one of this game's as the console asks (none: held; more: unseen, as while
 *    it powers on), shown or not; the console reads where it is (mod_simpsons_status), powers it on again
 *    (mod_simpsons_restart) and keeps its EEPROM. For tests (mod_simpsons_test), it runs one of its own control
 *    scripts from its start, a frame of it in each of this game's whatever this game shows, and gives the hashes
 *    simpsons-decomp's own runner writes of each frame (mod_simpsons_hashes).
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
void mod_simpsons_game_controls(const mod_simpsons_controls *controls);
void mod_simpsons_game_status(mod_simpsons_status *status);
void mod_simpsons_game_restart(void);
void mod_simpsons_game_set_eeprom(const uint8_t eeprom[MOD_SIMPSONS_EEPROM_SIZE]);
void mod_simpsons_game_eeprom(uint8_t eeprom[MOD_SIMPSONS_EEPROM_SIZE]);
int mod_simpsons_game_script(const char *path, char *error, size_t error_size);
void mod_simpsons_game_hashes(uint64_t *frame, uint64_t *state, uint64_t *video, uint64_t *samples, uint64_t *sound);
#else
static int mod_simpsons_game_start(const char *folder) { (void)folder; return 0; }
static void mod_simpsons_game_step(void) { }
static const uint32_t *mod_simpsons_game_pixels(uint64_t *frames) { *frames = 0; return NULL; }
static const int16_t *mod_simpsons_game_audio(size_t *count, uint32_t *rate) { *count = 0; *rate = 0; return NULL; }
static void mod_simpsons_game_controls(const mod_simpsons_controls *controls) { (void)controls; }
static void mod_simpsons_game_status(mod_simpsons_status *status) { memset(status, 0, sizeof(*status)); }
static void mod_simpsons_game_restart(void) { }
static void mod_simpsons_game_set_eeprom(const uint8_t eeprom[MOD_SIMPSONS_EEPROM_SIZE]) { (void)eeprom; }
static void mod_simpsons_game_eeprom(uint8_t eeprom[MOD_SIMPSONS_EEPROM_SIZE]) { memset(eeprom, 0xFF, MOD_SIMPSONS_EEPROM_SIZE); }
static int mod_simpsons_game_script(const char *path, char *error, size_t error_size)
{
	(void)path;
	snprintf(error, error_size, "the game is built without the other game");
	return 0;
}
static void mod_simpsons_game_hashes(uint64_t *frame, uint64_t *state, uint64_t *video, uint64_t *samples, uint64_t *sound)
{
	*frame = *state = *video = *samples = *sound = 0u;
}
#endif

#define WIDTH       320         /* (that game's frame: simpsons-decomp's SIMPSONS_VIDEO_WIDTH by its HEIGHT, as this one's) */
#define HEIGHT      224
#define RING        32768       /* (its sound waiting to be mixed: a power of two, mono) */
#define KEEP        8192        /* (no more than this waiting: what is over it, from a frame rate a little faster than
	                           this game's, is left out) */

static char g_folder[1024];
static int g_state;             /* 0 not started, 1 running, -1 cannot be (no library, no assets) */
static int g_wanted, g_shown;
static int g_driven, g_drive_shown, g_test;     /* (played as itself: console/simpsons.c; a test's script) */
static unsigned g_drive_frames;
static mod_simpsons_controls g_drive_controls;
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

/* that game started, the first time it is wanted (for its attract, or played as itself): 0 when it cannot be */
static int started(int for_attract)
{
	if (g_state < 0 || !g_folder[0])
		return 0;
	if (g_state == 0)
	{
		g_state = mod_simpsons_game_start(g_folder) ? 1 : -1;
		if (getenv("TMNT_STAGE_LOG"))
			fprintf(stderr, "frame %llu: the other game%s %s\n", (unsigned long long)tmnt_board.frame,
				for_attract ? "'s attract" : " itself", g_state > 0 ? "starts" : "cannot start");
	}
	return g_state > 0;
}

/* once a frame of this game's: a frame of that game's while its attract is wanted, or as many as the console asks
   while it is played, or one for a test */
void mod_attract_frame(void)
{
	size_t count;
	const int16_t *samples;
	uint64_t frames;
	const unsigned steps = g_test ? 1u : g_driven ? g_drive_frames : g_wanted ? 1u : 0u;
	const int shown = g_test || (g_driven ? g_drive_shown : g_wanted);

	if (steps == 0u || !started(!g_driven && !g_test))
	{
		g_shown = g_driven && g_drive_shown && g_state > 0;     /* (held: its last picture) */
		return;
	}
	if (!g_test)
		mod_simpsons_game_controls(g_driven ? &g_drive_controls : NULL);
	for (unsigned step = 0; step < steps; step++)
		mod_simpsons_game_step();
	samples = mod_simpsons_game_audio(&count, &g_rate);
	for (size_t index = 0; shown && samples && index < count; index++)
		g_ring[g_written++ & (RING - 1u)] = ((float)samples[2 * index] + (float)samples[2 * index + 1]) / 65536.0f;
	if ((double)g_written - g_read > KEEP)
		g_read = (double)g_written - KEEP / 2;
	g_shown = shown && mod_simpsons_game_pixels(&frames) != NULL && frames > 0u;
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

/* ---- that game played as itself (console/simpsons.c) ---- */

/* whether it can be played: built with its library, its assets there (not started for it: that is its attract's or
   its play's) */
int mod_simpsons_available(void)
{
#ifdef MOD_SIMPSONS_GAME
	static int known = -1;
	char path[1100];
	FILE *probe;

	if (g_state != 0 || !g_folder[0])
		return g_state > 0;
	if (known < 0)
	{
		snprintf(path, sizeof(path), "%s/eeprom.txt", g_folder);
		known = (probe = fopen(path, "r")) != NULL;
		if (probe)
			fclose(probe);
	}
	return known;
#else
	return 0;
#endif
}

/* it started, for its play (console/simpsons.c): 0 when it cannot be */
int mod_simpsons_open(void)
{
	return started(0);
}

/* for this game's next frames: that game's controls, how many of its frames in each (0: held), and whether it shows
   (its picture and its sound in this game's place) */
void mod_simpsons_drive(const mod_simpsons_controls *controls, unsigned frames, int shown)
{
	g_driven = 1;
	g_drive_frames = frames;
	g_drive_shown = shown;
	if (controls)
		g_drive_controls = *controls;
	else
		memset(&g_drive_controls, 0, sizeof(g_drive_controls));
}

/* ... no more: back to its attract's place, nobody at it */
void mod_simpsons_undrive(void)
{
	g_driven = 0;
	memset(&g_drive_controls, 0, sizeof(g_drive_controls));
}

int mod_simpsons_shown(void)
{
	return g_shown;
}

void mod_simpsons_get_status(mod_simpsons_status *status)
{
	if (g_state > 0)
		mod_simpsons_game_status(status);
	else
		memset(status, 0, sizeof(*status));
}

void mod_simpsons_restart(void)
{
	if (g_state > 0)
		mod_simpsons_game_restart();
}

/* the EEPROM it powers on with (given before its start, or at its next restart) */
void mod_simpsons_set_eeprom(const uint8_t eeprom[MOD_SIMPSONS_EEPROM_SIZE])
{
	mod_simpsons_game_set_eeprom(eeprom);
}

void mod_simpsons_eeprom(uint8_t eeprom[MOD_SIMPSONS_EEPROM_SIZE])
{
	if (g_state > 0)
		mod_simpsons_game_eeprom(eeprom);
	else
		memset(eeprom, 0xFF, MOD_SIMPSONS_EEPROM_SIZE);
}

/* its last frame's sound, stereo, as it makes it (for a port that plays it as it is) */
const int16_t *mod_simpsons_sound(size_t *count, uint32_t *rate)
{
	if (!g_shown)
	{
		*count = 0u;
		*rate = 0u;
		return NULL;
	}
	return mod_simpsons_game_audio(count, rate);
}

/* For tests: one of its own control scripts from its start, a frame of it in each of this game's from now on;
   0 and 'error' when it cannot be */
int mod_simpsons_test(const char *script, char *error, size_t error_size)
{
	if (!mod_simpsons_game_script(script, error, error_size))
		return 0;
	g_test = 1;
	return 1;
}

/* ... and its last frame's number and hashes (0 when there is none yet) */
int mod_simpsons_hashes(uint64_t *frame, uint64_t *state, uint64_t *video, uint64_t *samples, uint64_t *sound)
{
	if (g_state <= 0)
		return 0;
	mod_simpsons_game_hashes(frame, state, video, samples, sound);
	return 1;
}
