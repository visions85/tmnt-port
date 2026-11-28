/**
 *    Name:        mod_simpsons_game.c
 *    Description: MOD: the other game itself, running beside this game's: for its attract, and played as itself
 *
 *    The Simpsons decompilation is that whole game as C on a model of its board, its picture and its sound made
 *    from its own assets (simpsons-decomp's runtime/src/game.c, its src/). This file is built with all of it into a
 *    library of its own (CMakeLists.txt: mod_simpsons_game; apart from this game because the two games have names
 *    in common), and is all of it this game sees (mod_simpsons_api.h). That game's program runs as its board's CPU
 *    does, without end: when a frame of it is done, it calls back (game_frame_done). So it runs in a thread of its
 *    own, from its reset on, and its callback waits there until this game asks for its next frame
 *    (mod_simpsons_game_step): a frame of it for each one of this game's that shows it, none while it is not shown.
 *
 *    Played (console/simpsons.c), it takes its cabinet's controls from this game (mod_simpsons_game_controls), as
 *    simpsons-decomp's own ports give them: on its board, before its next frame. It powers on again when asked
 *    (mod_simpsons_game_restart: its program left where it waits and run from its reset), its EEPROM kept as a
 *    board's is, or the one given (mod_simpsons_game_set_eeprom). Its sources are built as that decompilation has
 *    them: this file is all of the mod's in that library but its features (below).
 *
 *    The World set's decompilation is the user's own fork of it (visions85/simpsons-decomp, branch mod), with the
 *    Japanese set's features it can take, each a switch (its game/japanese.h; 0, the default, plays it as it is): this
 *    game gives them (mod_simpsons_game_set_features) and its program takes them where no game is on (its attract,
 *    its test mode, its power-on), never during one. What they need of the Japanese set's data is that set's own
 *    assets', read beside the World set's at its start (assets/simpsons/game_japan: game_assets_load_japanese); without
 *    them no feature is taken (mod_simpsons_game_japanese).
 *
 *    For tests it runs one of its own control scripts by its own frames (mod_simpsons_game_script), as
 *    simpsons-decomp's simpsons_headless does, and keeps the hashes that runner writes of each frame
 *    (mod_simpsons_game_hashes): the same game in this one as there, frame for frame.
 *
 *    Its assets are the player's own, made from their ROM set by that decompilation's tools: mod/build.sh copies
 *    them to assets/simpsons/game.
 *
 *    The same file is built with the Japanese set's decompilation (MAME's simpsons2pj, 2 Players Japan: SIMPSONS_JAPAN)
 *    into a library of its own beside it (CMakeLists.txt: mod_simpsonsj_game), its names this game sees
 *    mod_simpsonsj_game_* there (EXPORTED_NAME); its assets in assets/simpsons/game_japan. That set seats two players,
 *    each of whom picks a character on its own choice: its status says which seats are in (its 4853, where the World
 *    set's seat is its character, 4850) and which are choosing.
 */
#include "game/game.h"
#include "simpsons/machine.h"
#include "simpsons/program.h"
#include "simpsons/script.h"
#include "simpsons/video.h"
#include "../include/game/mod_simpsons_api.h"    /* (by its path: this game's headers are not on this library's) */
#ifndef SIMPSONS_JAPAN
#include "game/assets.h"
#include "game/japanese.h"
#endif

#include <pthread.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define EXPORTED __attribute__((visibility("default")))
#ifdef SIMPSONS_JAPAN
#define EXPORTED_NAME(name) mod_simpsonsj_game_##name    /* (the Japanese set's library: CMakeLists.txt) */
#define SEATS_IN      0x4853u           /* (its seats_playing, bit n seat n: set as a seat's player is picked on its
	                                   PLAYER SELECT, player_select at 07B30E) */
#define PLAY_STATUS   0x49F0u           /* (each seat's: 1 on its PLAYER SELECT, 2 playing; its decompilation keeps the
	                                   World set's names, marge_play_status...: there a seat is its character) */
#define SEATS         2u
#else
#define EXPORTED_NAME(name) mod_simpsons_game_##name
#define SEATS_IN      0x4850u           /* (its players_playing: a seat is its character) */
#define SEATS         4u
#endif
#define GAME_MODE     0x4800u           /* (its game_mode: 2 a game) */
#define MODE_GAME     2u
#define STACK    (64u << 20)            /* (its calls nest as its program's do: simpsons-decomp's simpsons_game_stack) */
#define AUDIO    4096                   /* (a frame's samples at most, stereo) */

extern uint16_t leftover_y;             /* (src/table.c: what its routines leave in Y for later ones, the one value
                                           of its program kept outside its board) */
uint64_t game_sound_samples_hash(void);    /* (simpsons-decomp's runtime/src/sound.c, as simpsons_headless takes them) */
uint64_t game_sound_state_hash(void);

static pthread_t g_thread;
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_wake = PTHREAD_COND_INITIALIZER;
static int g_started, g_asked, g_done;
static uint32_t g_pixels[SIMPSONS_VIDEO_WIDTH * SIMPSONS_VIDEO_HEIGHT];
static int16_t g_audio[2 * AUDIO];
static size_t g_audio_count;
static uint64_t g_frames;
static jmp_buf g_top;                   /* (where its thread runs its program from: its power-on) */
static int g_restart;                   /* (a power-on asked for, at its next frame) */
static mod_simpsons_controls g_controls;
static uint8_t g_eeprom[MOD_SIMPSONS_EEPROM_SIZE];
static int g_eeprom_given;              /* (the EEPROM to power on with: g_eeprom, else the board's own) */
static simpsons_script *g_script;
static uint64_t g_hash_frame, g_hash_state, g_hash_video, g_hash_samples, g_hash_sound;
static uint32_t g_features;             /* (the Japanese set's features asked for: taken where no game is on) */

#ifndef SIMPSONS_JAPAN
_Static_assert(MOD_SIMPSONS_JAPANESE_SCORES == JAPANESE_SCORES && MOD_SIMPSONS_JAPANESE_BOSSES == JAPANESE_BOSSES
	&& MOD_SIMPSONS_JAPANESE_CHARACTER_CHOICE == JAPANESE_CHARACTER_CHOICE
	&& MOD_SIMPSONS_JAPANESE_ENDING_CAST == JAPANESE_ENDING_CAST && MOD_SIMPSONS_JAPANESE_FOOD_VALUES == JAPANESE_FOOD_VALUES
	&& MOD_SIMPSONS_JAPANESE_PLAYER_MOVES == JAPANESE_PLAYER_MOVES && MOD_SIMPSONS_JAPANESE_GAME_ENDS == JAPANESE_GAME_ENDS
	&& MOD_SIMPSONS_JAPANESE_COUNT == JAPANESE_FEATURE_COUNT, "the features' bits are game/japanese.h's");
#endif

/* the features asked for, taken by its program (with the lock held): at its power-on, and at a frame's end where no
   game is on */
static void take_features(void)
{
#ifndef SIMPSONS_JAPAN
	const uint32_t wanted = game_japanese_loaded() ? g_features & ~(uint32_t)JAPANESE_CHARACTER_CHOICE : 0u;

	if (wanted != japanese_features)
		japanese_features_set(wanted);    /* (its overrides and its tables with them) */
#endif
}

/* the controls given, on its board (all active low there; the test port's other bits are its EEPROM's) */
static void apply_controls(void)
{
	simpsons_board.coins = (uint8_t)(0xFFu & ~(g_controls.coins & 0x0Fu));
	for (int seat = 0; seat < MOD_SIMPSONS_SEATS; seat++)
		simpsons_board.players[seat] = (uint8_t)~g_controls.players[seat];
	if (g_controls.service)
		simpsons_board.test &= (uint8_t)~SIMPSONS_TEST_SERVICE;
	else
		simpsons_board.test |= SIMPSONS_TEST_SERVICE;
}

/* its board powered on: as at its start, its EEPROM the one given or the one it had (a board's keeps it) */
static void power_on(void)
{
	uint8_t eeprom[MOD_SIMPSONS_EEPROM_SIZE];

	memcpy(eeprom, g_eeprom_given ? g_eeprom : simpsons_board.eeprom.data, sizeof(eeprom));
	game_reset(false, true);
	memcpy(simpsons_board.eeprom.data, eeprom, sizeof(eeprom));
	g_eeprom_given = 0;
	leftover_y = 0u;
	pthread_mutex_lock(&g_lock);    /* (its power-on comes from next_asked's longjmp, the lock let go) */
	take_features();
	pthread_mutex_unlock(&g_lock);
	if (g_script)
		simpsons_script_apply(g_script, 0);
	else
		apply_controls();
}

/* (after waiting for this game's next ask, with the lock held: a power-on asked for leaves the program where it
   is and runs it again from its reset; else this game's controls on its board) */
static void next_asked(void)
{
	if (g_restart)
	{
		g_restart = 0;
		pthread_mutex_unlock(&g_lock);
		longjmp(g_top, 1);
	}
	if (*simpsons_work_ram_byte(GAME_MODE) != MODE_GAME)
		take_features();
	if (!g_script)
		apply_controls();
}

/* a frame of it is done: its picture and its sound kept (and for a script, the controls of its next frame and the
   frame's hashes, as simpsons_headless takes them), then the wait for the next one asked for */
static void frame_done(void)
{
	const uint64_t number = simpsons_board.frame;
	size_t count;
	const int16_t *samples;

	if (g_script)
		simpsons_script_apply(g_script, number);
	game_end_frame();
	samples = game_audio(&count);
	pthread_mutex_lock(&g_lock);
	if (g_script)
	{
		g_hash_frame = number;
		g_hash_state = simpsons_state_hash();
		g_hash_video = simpsons_video_hash(game_frame());
		g_hash_samples = game_sound_samples_hash();
		g_hash_sound = game_sound_state_hash();
	}
	memcpy(g_pixels, game_frame()->pixels, sizeof(g_pixels));
	g_audio_count = count < AUDIO ? count : AUDIO;
	memcpy(g_audio, samples, 2u * g_audio_count * sizeof(int16_t));
	g_frames++;
	g_done = 1;
	pthread_cond_broadcast(&g_wake);
	while (!g_asked)
		pthread_cond_wait(&g_wake, &g_lock);
	g_asked = 0;
	next_asked();
	pthread_mutex_unlock(&g_lock);
}

static void *run(void *unused)
{
	(void)unused;
	pthread_mutex_lock(&g_lock);
	while (!g_asked)
		pthread_cond_wait(&g_wake, &g_lock);
	g_asked = 0;
	take_features();
	pthread_mutex_unlock(&g_lock);
	game_frame_done = frame_done;
	if (setjmp(g_top) != 0)     /* (a power-on: from its reset again) */
		power_on();
	else if (g_script)
		simpsons_script_apply(g_script, 0);
	else
		apply_controls();
	program_run();
	return NULL;
}

/* its assets loaded and its board reset, its thread waiting for its first frame: 0 when it cannot be */
EXPORTED int EXPORTED_NAME(start)(const char *folder)
{
	pthread_attr_t attributes;
	const char *problem;

	if (g_started)
		return 1;
	if ((problem = game_load(folder)) == NULL)
	{
#ifndef SIMPSONS_JAPAN
		char japanese[1024];    /* (the Japanese set's assets beside its own: assets/simpsons/game_japan) */
		const char *japanese_problem;

		snprintf(japanese, sizeof(japanese), "%s_japan", folder);
		if ((japanese_problem = game_assets_load_japanese(japanese)) != NULL && getenv("TMNT_STAGE_LOG"))
			fprintf(stderr, "the other game: no Japanese features (%s: %s)\n", japanese, japanese_problem);
#endif
		problem = game_reset(false, true);
	}
	if (problem)
	{
		if (getenv("TMNT_STAGE_LOG"))
			fprintf(stderr, "the other game: its assets in %s: %s\n", folder, problem);
		return 0;
	}
	if (g_eeprom_given)     /* (the EEPROM it powers on with, given before its start) */
	{
		memcpy(simpsons_board.eeprom.data, g_eeprom, sizeof(g_eeprom));
		g_eeprom_given = 0;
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
EXPORTED void EXPORTED_NAME(step)(void)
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
EXPORTED const uint32_t *EXPORTED_NAME(pixels)(uint64_t *frames)
{
	if (frames)
		*frames = g_frames;
	return g_pixels;
}

/* its last frame's sound: 'count' stereo samples at 'rate' a second */
EXPORTED const int16_t *EXPORTED_NAME(audio)(size_t *count, uint32_t *rate)
{
	*count = g_started ? g_audio_count : 0u;
	*rate = game_audio_rate();
	return g_audio;
}

/* its cabinet's controls for its next frames (NULL: nobody at it) */
EXPORTED void EXPORTED_NAME(controls)(const mod_simpsons_controls *controls)
{
	pthread_mutex_lock(&g_lock);
	if (controls)
		g_controls = *controls;
	else
		memset(&g_controls, 0, sizeof(g_controls));
	pthread_mutex_unlock(&g_lock);
}

/* where it is, after its last frame */
EXPORTED void EXPORTED_NAME(status)(mod_simpsons_status *status)
{
	memset(status, 0, sizeof(*status));
	if (!g_started)
		return;
	pthread_mutex_lock(&g_lock);
	status->frame = simpsons_board.frame;
	status->seats = SEATS;
	status->game_mode = *simpsons_work_ram_byte(0x4800u);
	status->in_attract = *simpsons_work_ram_byte(0x4811u);
	status->players_playing = *simpsons_work_ram_byte(SEATS_IN);
	status->characters = *simpsons_work_ram_byte(0x4850u);
#ifdef PLAY_STATUS
	for (unsigned seat = 0; seat < SEATS; seat++)
		if (*simpsons_work_ram_byte((uint16_t)(PLAY_STATUS + seat)) == 1u)
			status->choosing |= (uint8_t)(1u << seat);
#endif
	status->credits = *(const uint16_t *)simpsons_work_ram_at(0x4837u, 2u);
	pthread_mutex_unlock(&g_lock);
}

/* its power-on, at its next frame: its program from its reset, its EEPROM kept (or the one given) */
EXPORTED void EXPORTED_NAME(restart)(void)
{
	pthread_mutex_lock(&g_lock);
	g_restart = 1;
	pthread_mutex_unlock(&g_lock);
}

/* the EEPROM it powers on with next (at its start, or at its next restart) */
EXPORTED void EXPORTED_NAME(set_eeprom)(const uint8_t eeprom[MOD_SIMPSONS_EEPROM_SIZE])
{
	pthread_mutex_lock(&g_lock);
	memcpy(g_eeprom, eeprom, sizeof(g_eeprom));
	g_eeprom_given = 1;
	pthread_mutex_unlock(&g_lock);
}

/* MOD: the Japanese set's features it takes from now on where no game is on (MOD_SIMPSONS_JAPANESE_*; the Japanese set's
   own library has them all as they are, and takes none) */
EXPORTED void EXPORTED_NAME(set_features)(uint32_t features)
{
	pthread_mutex_lock(&g_lock);
	g_features = features;
	pthread_mutex_unlock(&g_lock);
}

/* whether it can take them: the Japanese set's data loaded at its start (0 before it, and in the Japanese set's) */
EXPORTED int EXPORTED_NAME(japanese)(void)
{
#ifndef SIMPSONS_JAPAN
	return g_started && game_japanese_loaded();
#else
	return 0;
#endif
}

/* its EEPROM as it is (its settings and their sum: written by its test mode) */
EXPORTED void EXPORTED_NAME(eeprom)(uint8_t eeprom[MOD_SIMPSONS_EEPROM_SIZE])
{
	pthread_mutex_lock(&g_lock);
	memcpy(eeprom, simpsons_board.eeprom.data, MOD_SIMPSONS_EEPROM_SIZE);
	pthread_mutex_unlock(&g_lock);
}

/* For tests: one of its own control scripts (simpsons-decomp's tests/controls/*.txt), by its own frames from its
   power-on, in place of this game's controls; before its start (or a restart). 0 and 'error' when it cannot be read */
EXPORTED int EXPORTED_NAME(script)(const char *path, char *error, size_t error_size)
{
	simpsons_script *script = simpsons_script_load(path, error, error_size);

	if (!script)
		return 0;
	pthread_mutex_lock(&g_lock);
	g_script = script;
	pthread_mutex_unlock(&g_lock);
	return 1;
}

/* For tests, with a script: its last frame's number and hashes, as simpsons_headless writes them (--hashes,
   --video-hashes, --sound-hashes) */
EXPORTED void EXPORTED_NAME(hashes)(uint64_t *frame, uint64_t *state, uint64_t *video, uint64_t *samples,
	uint64_t *sound)
{
	pthread_mutex_lock(&g_lock);
	*frame = g_hash_frame;
	*state = g_hash_state;
	*video = g_hash_video;
	*samples = g_hash_samples;
	*sound = g_hash_sound;
	pthread_mutex_unlock(&g_lock);
}
