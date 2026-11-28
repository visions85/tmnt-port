/**
 *    Name:        mod_simpsons_board.c
 *    Description: MOD: the other game's sound board, running beside this game's
 *
 *    The Simpsons decompilation has that game's Z80 sound program as C and its two sound chips, the YM2151 and the
 *    K053260 (simpsons-decomp's src/sound/, runtime/src/sound_cpu.c, sound_board.c, ym2151.c and k053260.c). This
 *    file is built with them into a library of its own (CMakeLists.txt: mod_simpsons_sound; apart from the game
 *    because the two games' sound programs have names in common), and is all of it the game sees: it gives that
 *    board what it has of the rest of its machine (the board's clock and the ports between its two CPUs; the sound
 *    program's ROM and the samples' ROMs as that decompilation's tools lay them out), hands it the commands its
 *    main CPU would (a command and its argument in the ports, and the Z80's interrupt), runs it a frame at a time
 *    as its sound is wanted, and hands its sound back.
 *
 *    The ROMs are the player's own: assets/simpsons/sound_program.bin and sound_samples.bin, which
 *    mod/tools/build_simpsons.py copies from the ROM set.
 */
#include "game/data.h"
#include "simpsons/machine.h"
#include "simpsons/sound_board.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define EXPORTED __attribute__((visibility("default")))

/* what the sound board takes from the rest of that game's runtime */
simpsons_machine simpsons_board;
uint8_t game_sound[GAME_SOUND_SIZE];
uint8_t game_samples[GAME_SAMPLES_SIZE];

#define QUEUED      32
#define FIXED       0x8000u         /* the program's first 32 KB are at 0000; the rest, its banks, from 10000 */
#define WARM_UP     240             /* frames the board runs before anything is asked of it: its program's start */

static int g_running;
static uint16_t g_queue[QUEUED];
static unsigned g_queue_first, g_queue_count;
static const int16_t *g_frame;      /* the frame's samples, stereo */
static size_t g_frame_count;
static double g_position;           /* where in the frame the next sample of the mix is */

static size_t read_file(const char *folder, const char *name, uint8_t *into, size_t size)
{
	char path[1024];
	FILE *file;
	size_t count;

	snprintf(path, sizeof(path), "%s/simpsons/%s", folder, name);
	if (!(file = fopen(path, "rb")))
		return 0u;
	count = fread(into, 1, size, file);
	fclose(file);
	return count;
}

/* A frame of the board: the next command waiting goes to it as its main CPU sends one (the two ports, the Z80's
   interrupt), the board's clock moves a frame on, and the frame's samples are there */
static void run_frame(void)
{
	if (g_queue_count)
	{
		simpsons_board.sound_ports[0] = (uint8_t)(g_queue[g_queue_first] >> 8);
		simpsons_board.sound_ports[1] = (uint8_t)g_queue[g_queue_first];
		g_queue_first = (g_queue_first + 1u) % QUEUED;
		g_queue_count--;
		simpsons_sound_irq();
	}
	simpsons_board.cycles += SIMPSONS_FRAME_CYCLES;
	simpsons_sound_end_frame(simpsons_board.cycles);
	g_frame = simpsons_sound_mix(&g_frame_count);
	g_frame_count /= 2u;            /* (the mix counts its values: two a sample, left and right) */
}

/* Starts the board on the ROMs in the assets' folder; 0 when they are not there or it does not start */
EXPORTED int mod_simpsons_sound_start(const char *folder)
{
	static uint8_t program[0x20000];

	g_running = 0;
	if (read_file(folder, "sound_program.bin", program, sizeof(program)) != sizeof(program)
		|| read_file(folder, "sound_samples.bin", game_samples, GAME_SAMPLES_SIZE) != GAME_SAMPLES_SIZE)
		return 0;
	memset(game_sound, 0, GAME_SOUND_SIZE);
	memcpy(game_sound, program, FIXED);
	memcpy(game_sound + 0x10000u, program + FIXED, sizeof(program) - FIXED);
	memset(&simpsons_board, 0, sizeof(simpsons_board));
	if (simpsons_sound_init() != NULL)
		return 0;
	g_queue_first = g_queue_count = 0u;
	for (int frame = 0; frame < WARM_UP; frame++)
		run_frame();
	g_frame_count = 0u;
	g_position = 0.0;
	g_running = 1;
	return 1;
}

/* A command for the board, as that game's program queues one: the command in the word's high byte, its argument in
   the low. 0 when the board is not running */
/* MOD: the Japanese set's own effects 39 to 3C on this board (JAPANESE LIFE BONUS on the other game's stages: its
   count's 3B), whose code is the decompilation's src/sound/japanese_effects.c, built in here; their patches and
   priorities from that set's sound program (runtime/src/mod_japanese.c, japanese.bin's pieces) */
void japanese_sound_effects_set(int on, const uint8_t patches[75], const uint8_t priorities[4]);

EXPORTED void mod_simpsons_sound_japanese(int on, const uint8_t patches[75], const uint8_t priorities[4])
{
	japanese_sound_effects_set(on, patches, priorities);
}

EXPORTED int mod_simpsons_sound_command(unsigned word)
{
	if (!g_running)
		return 0;
	if (g_queue_count < QUEUED)
		g_queue[(g_queue_first + g_queue_count++) % QUEUED] = (uint16_t)word;
	return 1;
}

/* The board's next sample for a mix at 'rate' (the two sides as one), running it a frame on when the frame it has
   is used up */
EXPORTED float mod_simpsons_sound_next(uint32_t rate)
{
	const double step = rate ? (double)simpsons_sound_mix_rate() / (double)rate : 1.0;
	size_t at;

	if (!g_running)
		return 0.0f;
	while ((size_t)g_position >= g_frame_count)
	{
		g_position -= (double)g_frame_count;
		run_frame();
		if (!g_frame_count)
			return 0.0f;
	}
	at = (size_t)g_position;
	g_position += step;
	return ((float)g_frame[2u * at] + (float)g_frame[2u * at + 1u]) / 65536.0f;
}
