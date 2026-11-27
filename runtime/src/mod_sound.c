/**
 *    Name:        mod_sound.c
 *    Description: MOD: the extra characters' voices, samples of their own mixed into the board's sound
 *
 *    assets/simpsons/sounds.bin (mod/tools/build_simpsons.py): a count, then a record a sample (its offset in
 *    the file, its length and its rate, 32 bits each, big endian), then the samples, 8 bits unsigned. A sample is
 *    a character's voice: MOD_VOICES of them a character, in the order of the extra characters; after them the
 *    other game's sound effects that are one sample (MOD_EFFECT_*).
 *
 *    The other game's sounds that its sound program makes on its chips come from that program itself, running
 *    beside this game's (runtime/src/mod_simpsons_board.c, when the game is built with it): mod_sound_command
 *    hands it a command as that game's program would, and what it plays is mixed in here.
 */
#include "game/data.h"
#include "tmnt/machine.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PLAYING 8
#define GAIN    0.35f

#ifdef MOD_SIMPSONS_SOUND
int mod_simpsons_sound_start(const char *folder);
int mod_simpsons_sound_command(unsigned word);
float mod_simpsons_sound_next(uint32_t rate);
#else
static int mod_simpsons_sound_start(const char *folder) { (void)folder; return 0; }
static int mod_simpsons_sound_command(unsigned word) { (void)word; return 0; }
static float mod_simpsons_sound_next(uint32_t rate) { (void)rate; return 0.0f; }
#endif

typedef struct
{
	const uint8_t *data;    /* NULL: free */
	size_t length;
	double position, step;  /* in the sample, and what a sample of the mix moves it by (0: not set yet) */
	uint32_t rate;
	unsigned sample;
	uint64_t started;
} playing;

static uint8_t *g_file;
static size_t g_size;
static uint32_t g_count;
static playing g_playing[PLAYING];
static uint64_t g_starts;

static uint32_t read32(size_t at)
{
	return at + 4u <= g_size ? (uint32_t)g_file[at] << 24 | (uint32_t)g_file[at + 1] << 16
		| (uint32_t)g_file[at + 2] << 8 | g_file[at + 3] : 0u;
}

void mod_sound_load(const char *folder)
{
	char path[1024];
	FILE *file;
	long length;

	snprintf(path, sizeof(path), "%s/simpsons/sounds.bin", folder);
	if (!(file = fopen(path, "rb")))
		return;
	fseek(file, 0, SEEK_END);
	length = ftell(file);
	fseek(file, 0, SEEK_SET);
	free(g_file);
	g_file = length > 4 ? malloc((size_t)length) : NULL;
	if (g_file && fread(g_file, 1, (size_t)length, file) == (size_t)length)
	{
		g_size = (size_t)length;
		g_count = read32(0);
	}
	else
		g_count = 0;
	fclose(file);
	memset(g_playing, 0, sizeof(g_playing));
	mod_simpsons_sound_start(folder);
}

/* One of the other game's sounds, by the word its program queues for its sound board (the command, and its
   argument): 0 when that board is not here to play it */
int mod_sound_command(unsigned word)
{
	if (getenv("TMNT_SOUND_LOG"))    /* (for tests; TMNT_MOD_VOICES is a file the sound is written into) */
		fprintf(stderr, "sound command %04x (frame %llu)\n", word, (unsigned long long)tmnt_board.frame);
	return mod_simpsons_sound_command(word);
}

/* A tune of the other game's (its sound command for one, as 9B00; 0 stops it): while it plays, the turtle game's own
   music is quiet (its FM chip's music channels: mod_music_gain, which the sound board asks for each sample and
   which goes down or comes back over a fraction of a second; its sound effects stay as they are). Nothing changes without that game's sound board. */
static int g_tune;
static unsigned g_tune_word;    /* (the tune asked for last, while one is: mod_music_now) */
static uint32_t g_quiet, g_quiet_rate;  /* (the mix's samples in a row that board has had nothing in, and their rate) */

void mod_music(unsigned word)
{
	if (word != 0u)
	{
		g_tune = mod_sound_command(word);
		g_tune_word = g_tune ? word : 0u;
		g_quiet = 0u;
	}
	else if (g_tune)
	{
		mod_sound_command(0u);
		g_tune = 0;
		g_tune_word = 0u;
	}
}

/* the other game's tune playing now (its sound command), 0 none */
unsigned mod_music_now(void)
{
	return g_tune ? g_tune_word : 0u;
}

/* the other game's tune asked for has ended: that board has been quiet for a second (a tune that plays once, as its
   theme, 8000, to be asked for again) */
int mod_music_ended(void)
{
	return g_tune && g_quiet_rate && g_quiet > g_quiet_rate;
}

float mod_music_gain(void)
{
	static float gain = 1.0f;

	gain += ((g_tune ? 0.0f : 1.0f) - gain) * 0.0005f;
	if (!g_tune && gain > 0.9999f)
		gain = 1.0f;            /* (all the way back: the chip's own one sum again) */
	return gain;
}

/* A sample starts: again from its start when it is playing, else in a free place or the oldest one's */
/* whether the sounds file has the turtles' NES look's (src/system/mod_nes.c) */
int mod_nes_sounds(void)
{
	return g_count >= MOD_NES_SOUNDS;
}

void mod_sound_play(unsigned sample)
{
	playing *chosen = &g_playing[0];
	uint32_t offset, length;

	if (sample >= g_count)
		return;
	offset = read32(4u + 12u * sample);
	length = read32(8u + 12u * sample);
	if (!length || (size_t)offset + length > g_size)
		return;
	for (int index = 0; index < PLAYING; index++)
	{
		playing *each = &g_playing[index];

		if (each->data && each->sample == sample)
		{
			chosen = each;
			break;
		}
		if (!each->data ? chosen->data != NULL || index == 0 : chosen->data && each->started < chosen->started)
			chosen = each;
	}
	chosen->data = g_file + offset;
	chosen->length = length;
	chosen->position = 0.0;
	chosen->step = 0.0;
	chosen->rate = read32(12u + 12u * sample);
	chosen->sample = sample;
	chosen->started = ++g_starts;
	if (getenv("TMNT_SOUND_LOG"))
		fprintf(stderr, "voice %u\n", sample);
}

static uint8_t g_skip[8];         /* (MOD: eight seats) */

/* The player's next voice is not heard (an attack that is none: it takes a thing) */
void mod_voice_skip(unsigned player)
{
	g_skip[player & 7u] = 1u;
}

/* The voice of a player's character: nothing for a turtle. The other game's sound board plays it when it is here,
   by that game's own word for it: its command 3F with, for the argument, the voice (20 the attack's shout, 24 hurt,
   28 defeated, 00 knocked flying, 04 stunned, 0C eating) plus the character's number there (Marge, Homer, Bart,
   Lisa); else the voice's sample */
void mod_voice(unsigned player, unsigned voice)
{
	static const uint8_t k_voices[MOD_VOICES] = { 0x20, 0x24, 0x28, 0x00, 0x04, 0x0C };
	static const uint8_t k_there[4] = { 3, 2, 0, 1 };       /* (the extra characters are Lisa, Bart, Marge, Homer) */
	const unsigned character = mod_player_character[player & 7u];

	if (g_skip[player & 7u])
	{
		g_skip[player & 7u] = 0u;
		return;
	}
	if (character >= 4u && voice < MOD_VOICES
		&& !mod_sound_command(0x3F00u | (unsigned)(k_voices[voice] + k_there[(character - 4u) & 3u])))
		mod_sound_play((character - 4u) * MOD_VOICES + voice);
}

/* A voice of a player's character by that game's own word for it (command 3F's argument less the character's number
   there: 10 its line when it stands about, 28 shocked), on the other game's sound board only; nothing for a turtle */
void mod_voice_word(unsigned player, unsigned word)
{
	static const uint8_t k_there[4] = { 3, 2, 0, 1 };       /* (the extra characters are Lisa, Bart, Marge, Homer) */
	const unsigned character = mod_player_character[player & 7u];

	if (character >= 4u)
		(void)mod_sound_command(0x3F00u | ((word + k_there[(character - 4u) & 3u]) & 0xFFu));
}

/* The samples playing, for the mix's next sample at 'rate' */
float mod_sound_next(uint32_t rate)
{
	float mixed = 0.0f;

	for (int index = 0; index < PLAYING; index++)
	{
		playing *each = &g_playing[index];

		if (!each->data)
			continue;
		if (each->step == 0.0)
			each->step = rate ? (double)each->rate / (double)rate : 1.0;
		if ((size_t)each->position >= each->length)
		{
			each->data = NULL;
			continue;
		}
		mixed += ((float)each->data[(size_t)each->position] - 128.0f) / 128.0f;
		each->position += each->step;
	}
	{
		const float board = mod_simpsons_sound_next(rate);     /* (and what the other game's sound board plays) */

		g_quiet = board > 0.0005f || board < -0.0005f ? 0u : g_quiet + 1u;
		g_quiet_rate = rate;
		mixed = mixed * GAIN + board;
	}
	/* for tests: the voices alone, 16 bits at the mix's rate, into the file TMNT_MOD_VOICES names */
	{
		static FILE *dump;
		static int asked;

		if (!asked)
		{
			const char *path = getenv("TMNT_MOD_VOICES");

			asked = 1;
			dump = path ? fopen(path, "wb") : NULL;
		}
		if (dump)
		{
			const int16_t value = (int16_t)(mixed * 32767.0f > 32767.0f ? 32767 : mixed * 32767.0f < -32768.0f ? -32768
				: mixed * 32767.0f);

			fwrite(&value, sizeof(value), 1, dump);
		}
	}
	return mixed;
}
