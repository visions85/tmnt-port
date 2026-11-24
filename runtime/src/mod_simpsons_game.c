/**
 *    Name:        mod_simpsons_game.c
 *    Description: MOD: the other game itself, running beside this game's, for its attract
 *
 *    The Simpsons decompilation is that whole game as C on a model of its board, its picture and its sound made
 *    from its own assets (simpsons-decomp's runtime/src/game.c, its src/). This file is built with all of it into a
 *    library of its own (CMakeLists.txt: mod_simpsons_game; apart from this game because the two games have names
 *    in common), and is all of it this game sees. That game's program runs as its board's CPU does, without end:
 *    when a frame of it is done, it calls back (game_frame_done). So it runs in a thread of its own, from its reset
 *    on, and its callback waits there until this game asks for its next frame (mod_simpsons_game_step): a frame of
 *    it for each one of this game's that shows it, none while it is not shown. Nobody plays it: no coin, no stick,
 *    its attract going round as a cabinet's does when nobody is at it.
 *
 *    Its assets are the player's own, made from their ROM set by that decompilation's tools: mod/build.sh copies
 *    them to assets/simpsons/game.
 */
#include "game/game.h"
#include "simpsons/machine.h"
#include "simpsons/program.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define EXPORTED __attribute__((visibility("default")))
#define STACK    (64u << 20)            /* (its calls nest as its program's do: simpsons-decomp's simpsons_game_stack) */
#define AUDIO    4096                   /* (a frame's samples at most, stereo) */

static pthread_t g_thread;
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_wake = PTHREAD_COND_INITIALIZER;
static int g_started, g_asked, g_done;
static uint32_t g_pixels[SIMPSONS_VIDEO_WIDTH * SIMPSONS_VIDEO_HEIGHT];
static int16_t g_audio[2 * AUDIO];
static size_t g_audio_count;
static uint64_t g_frames;

/* a frame of it is done: its picture and its sound kept, then the wait for the next one asked for */
static void frame_done(void)
{
	size_t count;
	const int16_t *samples;

	game_end_frame();
	samples = game_audio(&count);
	pthread_mutex_lock(&g_lock);
	memcpy(g_pixels, game_frame()->pixels, sizeof(g_pixels));
	g_audio_count = count < AUDIO ? count : AUDIO;
	memcpy(g_audio, samples, 2u * g_audio_count * sizeof(int16_t));
	g_frames++;
	g_done = 1;
	pthread_cond_broadcast(&g_wake);
	while (!g_asked)
		pthread_cond_wait(&g_wake, &g_lock);
	g_asked = 0;
	pthread_mutex_unlock(&g_lock);
}

static void *run(void *unused)
{
	(void)unused;
	pthread_mutex_lock(&g_lock);
	while (!g_asked)
		pthread_cond_wait(&g_wake, &g_lock);
	g_asked = 0;
	pthread_mutex_unlock(&g_lock);
	game_frame_done = frame_done;
	program_run();
	return NULL;
}

/* its assets loaded and its board reset, its thread waiting for its first frame: 0 when it cannot be */
EXPORTED int mod_simpsons_game_start(const char *folder)
{
	pthread_attr_t attributes;
	const char *problem;

	if (g_started)
		return 1;
	if ((problem = game_load(folder)) != NULL || (problem = game_reset(false, true)) != NULL)
	{
		if (getenv("TMNT_STAGE_LOG"))
			fprintf(stderr, "the other game's attract: its assets in %s: %s\n", folder, problem);
		return 0;
	}
	pthread_attr_init(&attributes);
	pthread_attr_setstacksize(&attributes, STACK);
	if (pthread_create(&g_thread, &attributes, run, NULL) != 0)
	{
		pthread_attr_destroy(&attributes);
		return 0;
	}
	pthread_attr_destroy(&attributes);
	pthread_detach(g_thread);
	g_started = 1;
	return 1;
}

/* its next frame, waited for */
EXPORTED void mod_simpsons_game_step(void)
{
	if (!g_started)
		return;
	pthread_mutex_lock(&g_lock);
	g_done = 0;
	g_asked = 1;
	pthread_cond_broadcast(&g_wake);
	while (!g_done)
		pthread_cond_wait(&g_wake, &g_lock);
	pthread_mutex_unlock(&g_lock);
}

/* its last frame's picture (SIMPSONS_VIDEO_WIDTH by SIMPSONS_VIDEO_HEIGHT, 0x00RRGGBB) and how many it has made */
EXPORTED const uint32_t *mod_simpsons_game_pixels(uint64_t *frames)
{
	if (frames)
		*frames = g_frames;
	return g_pixels;
}

/* its last frame's sound: 'count' stereo samples at 'rate' a second */
EXPORTED const int16_t *mod_simpsons_game_audio(size_t *count, uint32_t *rate)
{
	*count = g_started ? g_audio_count : 0u;
	*rate = game_audio_rate();
	return g_audio;
}
