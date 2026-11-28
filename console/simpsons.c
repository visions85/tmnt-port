/**
 *    Name:        simpsons.c
 *    Description: MOD: The Simpsons played as itself, from the console's menus
 *
 *    The other game is its own decompiled program, beside this one's (runtime/src/mod_simpsons_game.c, through
 *    runtime/src/mod_attract.c): on the menu with its title (LEFT and RIGHT), ARCADE plays it, the players having
 *    picked Marge, Homer, Bart or Lisa on the choice, which picks their place at its cabinet (its seats 1 to 4: Marge,
 *    Homer, Bart, Lisa). This file is the console's side of it, on its own page (PAGE_SIMPSONS), while this game's
 *    program goes on in its attract underneath, unseen and unheard, its controls idle:
 *    - its power-on, where it is not in its attract (the first time, or after a game left in the middle): run unseen,
 *      SPEED of its frames in each of this game's, until its attract has held a few frames (its boot's RAM test
 *      leaves anything in the bytes it is read by);
 *    - each player brought in as at its cabinet, at their seat: a coin in that seat's slot, then START once it shows
 *      a credit, until the seat plays (as its own game has it: players_join); a while apart, seat by seat. Later, a
 *      START brings in a player who is not in (on the first seat nobody has), or one whose character is out (its
 *      continue);
 *    - their controls on their seats, as its board has them (attack and jump the other way round from this game's);
 *      START is the console's: the pause, or a coming in;
 *    - its game over (its attract again, after a game): back to the menu, on ARCADE. It stays in its attract, held,
 *      for the next game;
 *    - SIMPSONS SETTINGS (OPTIONS > MOD): its own test mode, as its cabinet's switch opens it, the player who opened it
 *      at its first seat; leaving it (its own EXIT, which powers it on again) back to OPTIONS > MOD. Its settings are
 *      its EEPROM's, which the port keeps (simpsons.eeprom beside tmnt.ini).
 *    The Japanese set (OPTIONS > MOD > SIMPSONS VERSION: JAPAN, MAME's simpsons2pj, its own decompilation and library)
 *    has a cabinet of two seats, each player picking a character on its own PLAYER SELECT: ARCADE brings the player who
 *    chose it in at its first seat (its coin, its START), with no choice of the console's before it, and their
 *    controls go to it from their START on, its choice its own (a seat is in from then: choosing, or playing). Another
 *    player's START brings them in on the second seat. Each set keeps its own EEPROM (simpsons2pj.eeprom).
 *    CHARACTER CHOICE (OPTIONS > MOD > JAPANESE FEATURES, the World set's): a START during its game, of a player who
 *    is not in or whose character is out, opens a choice over the game as the Japanese set's mid-game PLAYER SELECT
 *    does ("2P < HOMER > 5", menu.c's simpsons_choice_overlay): it starts on the first character free (no other
 *    player's, not playing), its own for one who continues; LEFT and RIGHT go among the free ones, attack or START
 *    takes it, and its count's end the one it is on (that set's count: 5 to 0, a second each, player_select). The
 *    player comes in at that character's seat; one who continues on another leaves their old seat free.
 *    The pause's QUIT GAME ends it where it is (its next session powers it on again), RESTART powers it on again with
 *    the same players. Its picture is shown whole, its 320 columns; its sound as it makes it, in stereo where the port
 *    plays it so (ports/sdl/main.c).
 */
#include "console_internal.h"

#include "game.h"
#include "game/data.h"
#include "tmnt/machine.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TITLE_MUSIC_STOP 0x7Eu  /* this game's sound program's commands: the title music stopped, silence */
#define SOUND_SILENCE    0xFFu

#define SPEED           16      /* its frames in one of this game's while it powers on, unseen */
#define STEADY          8       /* this game's frames its attract must hold, to be its attract */
#define COIN_FRAMES     4       /* a coin's pulse, in its slot */
#define START_FRAMES    4       /* START's press */
#define WAIT_FRAMES     90      /* the longest wait for a credit, or for the seat to play */
#define TRIES           3
#define TRIES_JAPAN     12      /* (the Japanese set's: its START is not taken while a stage's title or its story shows;
	                           its credit stays, START again) */
#define SEAT_APART      10      /* the frames between two seats' coming in */
#define SERVICE_FRAMES  10      /* its test mode's switch held */
#define OVER_FRAMES     8       /* its attract again for this long after a game: the game is over */
#define CHOICE_SECONDS  5       /* CHARACTER CHOICE's count, the Japanese set's mid-game PLAYER SELECT's (player_join) */
#define CHOICE_SECOND   60      /* (its frames a second, as that set counts them) */

enum { MODE_TEST = 0, MODE_ATTRACT = 1, MODE_GAME = 2 };    /* (its game_mode, 4800; 3 and 4 its test mode's) */
enum { STEP_POWER, STEP_PLAY, STEP_SERVICE, STEP_TEST };
enum { JOIN_IDLE, JOIN_COIN, JOIN_CREDIT, JOIN_START, JOIN_PLAYS };

typedef struct
{
	int step;               /* JOIN_*: where its coming in is */
	int frames;             /* (in that step) */
	int tries;
	int delay;              /* (frames before it begins: the seats a while apart) */
} join_state;

static struct
{
	bool on;
	int kind;               /* SIMPSONS_SESSION_GAME, SIMPSONS_SESSION_SETTINGS */
	int step;               /* STEP_* */
	int frames;             /* (in that step) */
	int steady;
	int seat_of[CONSOLE_PLAYERS];    /* each player's seat there, -1 none */
	int opener;             /* the player who opened it */
	join_state join[MOD_SIMPSONS_SEATS];
	bool seen_game, seen_test;
	int over;
	uint8_t starts_last;
	int choosing[CONSOLE_PLAYERS];      /* CHARACTER CHOICE: its frames so far plus 1 (0: none) */
	int choice[CONSOLE_PLAYERS];        /* (the seat, the character, it is on) */
	uint8_t pressed_last[CONSOLE_PLAYERS];
} g_s;

static bool g_eeprom_known[MOD_SIMPSONS_VERSIONS];    /* (each set's EEPROM as last kept: g_eeprom_kept) */
static uint8_t g_eeprom_kept[MOD_SIMPSONS_VERSIONS][MOD_SIMPSONS_EEPROM_SIZE];

/* its cabinet's seats: the World set's four, the Japanese set's two */
static int seats(void)
{
	return mod_simpsons_version() == MOD_SIMPSONS_JAPAN ? 2 : MOD_SIMPSONS_SEATS;
}

/* whether a seat is in its game: playing, or (the Japanese set's) choosing its character */
static bool seat_in(const mod_simpsons_status *status, int seat)
{
	return ((status->players_playing | status->choosing) & (1u << seat)) != 0u;
}

bool simpsons_available(void)
{
	return mod_simpsons_available() != 0;
}

bool console_simpsons_on(void)
{
	return g_s.on;
}

/* its seat for one of the mod's characters (4 Lisa, 5 Bart, 6 Marge, 7 Homer), -1 for a turtle */
int simpsons_seat_of_character(int character)
{
	static const int k_seats[4] = { 3, 2, 0, 1 };

	return character >= 4 && character < 8 ? k_seats[character - 4] : -1;
}

static void begin_join(int seat, int delay)
{
	join_state *join = &g_s.join[seat];

	join->step = JOIN_COIN;
	join->frames = 0;
	join->delay = delay;
	join->tries++;
}

static int seat_owner(int seat)
{
	for (int player = 0; player < CONSOLE_PLAYERS; player++)
		if (g_s.seat_of[player] == seat)
			return player;
	return -1;
}

/* a session: its power-on first where it is not in its attract (none yet, or a game left in the middle) */
void simpsons_open(int kind, const int seat_of_player[CONSOLE_PLAYERS], int opener)
{
	mod_simpsons_status status;

	memset(&g_s, 0, sizeof(g_s));
	g_s.on = true;
	g_s.kind = kind;
	g_s.opener = opener;
	for (int player = 0; player < CONSOLE_PLAYERS; player++)
		g_s.seat_of[player] = seat_of_player ? seat_of_player[player] : -1;
	if (kind == SIMPSONS_SESSION_SETTINGS)
		g_s.seat_of[opener >= 0 && opener < CONSOLE_PLAYERS ? opener : 0] = 0;
	mod_simpsons_open();    /* (its start, the first time: its power-on) */
	if (!g_eeprom_known[mod_simpsons_version()] && simpsons_available())
	{
		mod_simpsons_eeprom(g_eeprom_kept[mod_simpsons_version()]);    /* (its EEPROM as it powers on: what a change
		                                                                   is a change from) */
		g_eeprom_known[mod_simpsons_version()] = true;
	}
	mod_simpsons_get_status(&status);
	if (status.frame == 0u || status.game_mode != MODE_ATTRACT || !status.in_attract)
		mod_simpsons_restart();     /* (none yet: its start is its power-on) */
	g_s.step = STEP_POWER;
	for (int slot = 0; slot < CONSOLE_PLAYERS; slot++)
		tmnt_board.players[slot] = 0xFFu;    /* (this game's controls and coins idle under it: its attract, no credit) */
	tmnt_board.coins = 0xFFu;
	tmnt_board.coins_2 = 0xFFu;
	queue_sound_command(TITLE_MUSIC_STOP);    /* (this game's own quiet under it) */
	queue_sound_command(SOUND_SILENCE);
	mod_music(0u);
	console.page = PAGE_SIMPSONS;
	console.page_frames = 0;
	if (getenv("TMNT_STAGE_LOG"))
		fprintf(stderr, "frame %llu: the other game itself: %s\n", (unsigned long long)tmnt_board.frame,
			kind == SIMPSONS_SESSION_SETTINGS ? "its settings" : "a game");
}

/* the session over: its own place again (held in its attract), and the console's menu or OPTIONS > MOD */
static void close_session(void)
{
	const int kind = g_s.kind;

	mod_simpsons_undrive();
	g_s.on = false;
	if (getenv("TMNT_STAGE_LOG"))
		fprintf(stderr, "frame %llu: the other game itself: over\n", (unsigned long long)tmnt_board.frame);
	menu_session_over(kind == SIMPSONS_SESSION_SETTINGS);
}

/* a player's controls as its board has them: attack and jump the other way round from this game's; START never
   (the console's) */
static uint8_t its_controls(uint8_t pressed)
{
	return (uint8_t)((pressed & (TMNT_LEFT | TMNT_RIGHT | TMNT_UP | TMNT_DOWN))
		| ((pressed & TMNT_ATTACK) ? MOD_SIMPSONS_ATTACK : 0u) | ((pressed & TMNT_JUMP) ? MOD_SIMPSONS_JUMP : 0u));
}

/* a seat's coming in, a frame of it: its coin, its credit waited for, its START, the seat playing */
static void join_frame(int seat, const mod_simpsons_status *status, mod_simpsons_controls *controls)
{
	join_state *join = &g_s.join[seat];
	const bool plays = seat_in(status, seat);

	if (join->step == JOIN_IDLE || join->step == JOIN_PLAYS)
		return;
	if (join->delay > 0)
	{
		join->delay--;
		return;
	}
	join->frames++;
	switch (join->step)
	{
		case JOIN_COIN:
			if (seats() == 2 && status->credits > 0u)
			{
				join->step = JOIN_START;    /* (the Japanese set's one count of credits: one waits, no coin more) */
				join->frames = 0;
				break;
			}
			controls->coins |= (uint8_t)(1u << seat);
			if (join->frames >= COIN_FRAMES)
			{
				join->step = JOIN_CREDIT;
				join->frames = 0;
			}
			break;
		case JOIN_CREDIT:
			if (status->credits > 0u || status->game_mode == MODE_GAME || join->frames >= WAIT_FRAMES)
			{
				join->step = JOIN_START;
				join->frames = 0;
			}
			break;
		case JOIN_START:
			if (join->frames <= START_FRAMES)
				controls->players[seat] |= MOD_SIMPSONS_START;
			if (plays)
				join->step = JOIN_PLAYS;
			else if (join->frames >= START_FRAMES + WAIT_FRAMES)
			{
				if (join->tries < (seats() == 2 ? TRIES_JAPAN : TRIES))
					begin_join(seat, 0);
				else
					join->step = JOIN_IDLE;    /* (it would not: given up) */
			}
			break;
		default:
			break;
	}
}

/* CHARACTER CHOICE: on, for the World set */
static bool choice_on(void)
{
	return seats() == MOD_SIMPSONS_SEATS && (console_settings.simpsons_japanese & MOD_SIMPSONS_JAPANESE_CHARACTER_CHOICE);
}

/* whether 'player' may take the character of 'seat': not playing, nobody else on it (coming in there, or choosing it) */
static bool seat_free_for(int player, int seat, const mod_simpsons_status *status)
{
	if (seat_in(status, seat))
		return false;
	for (int other = 0; other < CONSOLE_PLAYERS; other++)
		if (other != player && ((g_s.choosing[other] && g_s.choice[other] == seat) || (g_s.seat_of[other] == seat
			&& g_s.join[seat].step != JOIN_IDLE && g_s.join[seat].step != JOIN_PLAYS)))
			return false;
	return true;
}

/* 'seat', or the next free one for 'player' in the direction 'by' (+1, -1); -1 for none */
static int free_seat_for(int player, int seat, int by, const mod_simpsons_status *status)
{
	for (int tries = 0; tries < MOD_SIMPSONS_SEATS; tries++, seat = (seat + by + MOD_SIMPSONS_SEATS) % MOD_SIMPSONS_SEATS)
		if (seat_free_for(player, seat, status))
			return seat;
	return -1;
}

/* a player's choice taken: the seat theirs (another's who had it out, theirs no more), and the player coming in */
static void choice_taken(int player, int seat)
{
	g_s.choosing[player] = 0;
	for (int other = 0; other < CONSOLE_PLAYERS; other++)
		if (g_s.seat_of[other] == seat)
			g_s.seat_of[other] = -1;
	g_s.seat_of[player] = seat;
	g_s.join[seat].tries = 0;
	begin_join(seat, 0);
	if (getenv("TMNT_STAGE_LOG"))
		fprintf(stderr, "frame %llu: the other game: player %d takes seat %d (character choice)\n",
			(unsigned long long)tmnt_board.frame, player + 1, seat + 1);
}

/* a frame of a player's choice: LEFT and RIGHT among the free characters, attack or START takes one, the count's end
   the one it is on */
static void choice_frame(int player, uint8_t fresh, bool start, const mod_simpsons_status *status)
{
	int seat = g_s.choice[player];

	g_s.choosing[player]++;
	if (fresh & (TMNT_LEFT | TMNT_RIGHT))
	{
		const int by = (fresh & TMNT_LEFT) ? -1 : 1;

		seat = free_seat_for(player, (seat + by + MOD_SIMPSONS_SEATS) % MOD_SIMPSONS_SEATS, by, status);
	}
	else if (!seat_free_for(player, seat, status))
		seat = free_seat_for(player, seat, 1, status);    /* (another came in on it meanwhile) */
	if (seat < 0)
	{
		g_s.choosing[player] = 0;    /* (none free any more) */
		return;
	}
	g_s.choice[player] = seat;
	if ((fresh & TMNT_ATTACK) || start || g_s.choosing[player] > (CHOICE_SECONDS + 1) * CHOICE_SECOND)
		choice_taken(player, seat);
}

/* START of a player during its game: one with no seat comes in on the first free one; one whose character is out
   comes back (its continue); with CHARACTER CHOICE, either chooses first */
static void start_pressed(int player, const mod_simpsons_status *status)
{
	int seat = g_s.seat_of[player];

	if (choice_on() && status->game_mode == MODE_GAME && !g_s.choosing[player]
		&& (seat < 0 || (!seat_in(status, seat) && (g_s.join[seat].step == JOIN_IDLE || g_s.join[seat].step == JOIN_PLAYS))))
	{
		const int first = free_seat_for(player, seat >= 0 ? seat : 0, 1, status);

		if (first >= 0)
		{
			g_s.choosing[player] = 1;
			g_s.choice[player] = first;
		}
		return;
	}
	if (seat < 0)
	{
		for (int free_seat = 0; free_seat < seats() && seat < 0; free_seat++)
			if (seat_owner(free_seat) < 0)
				seat = free_seat;
		if (seat < 0)
			return;    /* (all of them taken) */
		g_s.seat_of[player] = seat;
	}
	if (!seat_in(status, seat) && (g_s.join[seat].step == JOIN_IDLE || g_s.join[seat].step == JOIN_PLAYS))
	{
		g_s.join[seat].tries = 0;
		begin_join(seat, 0);
	}
}

/* Each frame, before this game's next one (console_controls): where it is after its last frame, and what it gets
   for its next ones */
void simpsons_controls(const uint8_t pressed[CONSOLE_PLAYERS], uint8_t starts)
{
	mod_simpsons_status status;
	mod_simpsons_controls controls;
	unsigned frames = 1u;
	int shown = 1;
	const uint8_t fresh_starts = (uint8_t)(starts & ~g_s.starts_last);

	if (!g_s.on)
		return;
	g_s.starts_last = starts;
	memset(&controls, 0, sizeof(controls));
	mod_simpsons_get_status(&status);
	g_s.frames++;
	switch (g_s.step)
	{
		case STEP_POWER:    /* (to its attract, unseen) */
			frames = SPEED;
			shown = 0;
			g_s.steady = status.frame > 0u && status.game_mode == MODE_ATTRACT && status.in_attract ? g_s.steady + 1 : 0;
			if (g_s.steady >= STEADY)
			{
				g_s.frames = 0;
				if (g_s.kind == SIMPSONS_SESSION_SETTINGS)
					g_s.step = STEP_SERVICE;
				else
				{
					int order = 0;

					g_s.step = STEP_PLAY;
					for (int seat = 0; seat < seats(); seat++)
						if (seat_owner(seat) >= 0)
							begin_join(seat, SEAT_APART * order++);
				}
			}
			break;
		case STEP_PLAY:
			for (int player = 0; player < CONSOLE_PLAYERS; player++)
			{
				const int seat = g_s.seat_of[player];
				const uint8_t fresh = (uint8_t)(pressed[player] & ~g_s.pressed_last[player]);

				g_s.pressed_last[player] = pressed[player];
				if (g_s.choosing[player])
				{
					choice_frame(player, fresh, (fresh_starts & (1u << player)) != 0u, &status);
					continue;
				}
				if (fresh_starts & (1u << player))
					start_pressed(player, &status);
				if (seat >= 0 && g_s.join[seat].step == JOIN_PLAYS)
					controls.players[seat] |= its_controls(pressed[player]);
			}
			for (int seat = 0; seat < seats(); seat++)
			{
				join_frame(seat, &status, &controls);
				if (g_s.join[seat].step == JOIN_PLAYS && !seat_in(&status, seat) && status.game_mode == MODE_GAME)
					g_s.join[seat].step = JOIN_IDLE;    /* (its character out: a START brings it back) */
			}
			if (status.game_mode == MODE_GAME)
				g_s.seen_game = true;
			g_s.over = g_s.seen_game && status.game_mode == MODE_ATTRACT ? g_s.over + 1 : 0;
			{
				bool joining = false;

				for (int seat = 0; seat < seats(); seat++)
					joining |= g_s.join[seat].step != JOIN_IDLE && g_s.join[seat].step != JOIN_PLAYS;
				if (g_s.over >= OVER_FRAMES || (!g_s.seen_game && !joining && g_s.frames > SEAT_APART * 4))
				{
					close_session();    /* (its game over; or nobody came in) */
					return;
				}
			}
			break;
		case STEP_SERVICE:  /* (its test mode's switch, held a while) */
			controls.service = g_s.frames <= SERVICE_FRAMES;
			if (status.game_mode != MODE_ATTRACT)
				g_s.seen_test = true;
			if (g_s.frames > SERVICE_FRAMES)
			{
				g_s.step = STEP_TEST;
				g_s.frames = 0;
			}
			break;
		case STEP_TEST:     /* (its test mode, by the player who opened it, at its first seat; START its START) */
			controls.players[0] = (uint8_t)(its_controls(pressed[g_s.opener]) | ((starts & (1u << g_s.opener))
				? MOD_SIMPSONS_START : 0u));
			if (status.game_mode != MODE_ATTRACT)
			{
				g_s.seen_test = true;
				g_s.steady = 0;
			}
			else if (g_s.seen_test && ++g_s.steady >= STEADY)
			{
				close_session();    /* (left by its own EXIT: its power-on, its attract again) */
				return;
			}
			break;
		default:
			break;
	}
	mod_simpsons_drive(&controls, frames, shown);
}

/* whether it shows now (its picture whole, its sound its own): the ports */
bool console_simpsons_shown(void)
{
	return g_s.on && mod_simpsons_shown();
}

/* its last frame's sound, stereo (NULL when it does not show) */
const int16_t *console_simpsons_sound(size_t *count, uint32_t *rate)
{
	if (!console_simpsons_shown())
	{
		*count = 0u;
		*rate = 0u;
		return NULL;
	}
	return mod_simpsons_sound(count, rate);
}

bool simpsons_can_pause(void)
{
	return g_s.on && (g_s.step == STEP_PLAY || g_s.step == STEP_TEST);
}

/* CHARACTER CHOICE's state for the overlay: whether 'player' chooses, the seat it is on and its count's number */
bool simpsons_choosing(int player, int *seat, int *count)
{
	if (!g_s.on || player < 0 || player >= CONSOLE_PLAYERS || !g_s.choosing[player])
		return false;
	*seat = g_s.choice[player];
	*count = CHOICE_SECONDS - (g_s.choosing[player] - 1) / CHOICE_SECOND;
	if (*count < 0)
		*count = 0;
	return true;
}

/* START of a player whose seat plays: the pause (one who does not play comes in: simpsons_controls) */
bool simpsons_start_pauses(int player)
{
	mod_simpsons_status status;
	const int seat = player >= 0 && player < CONSOLE_PLAYERS ? g_s.seat_of[player] : -1;

	if (!g_s.on || g_s.step != STEP_PLAY || seat < 0 || g_s.choosing[player])
		return false;
	mod_simpsons_get_status(&status);
	return seat_in(&status, seat);
}

/* the pause's QUIT GAME: left where it is (its next session powers it on again) */
void simpsons_quit(void)
{
	if (g_s.on)
		close_session();
}

/* the pause's RESTART: its power-on, the same players at the same seats */
void simpsons_restart(void)
{
	int seats[CONSOLE_PLAYERS];

	if (!g_s.on)
		return;
	memcpy(seats, g_s.seat_of, sizeof(seats));
	simpsons_open(g_s.kind, seats, g_s.opener);
	mod_simpsons_restart();     /* (its power-on, whatever it said of its attract) */
}

/* the state line's part of it (console_describe) */
void simpsons_describe(char *text, size_t size)
{
	mod_simpsons_status status;

	mod_simpsons_get_status(&status);
	if (!g_s.on)
	{
		snprintf(text, size, "%s", status.frame ? ", simpsons held" : "");    /* (nothing while it has not started) */
		return;
	}
	snprintf(text, size, ", simpsons %s %s, its frame %llu, mode %u, attract %u, players %02X, credits %u, seats %d %d %d %d,"
		" joins %d%d%d%d", g_s.kind == SIMPSONS_SESSION_SETTINGS ? "settings" : "game",
		g_s.step == STEP_POWER ? "powering on" : g_s.step == STEP_PLAY ? "playing" : "test mode",
		(unsigned long long)status.frame, status.game_mode, status.in_attract, status.players_playing, status.credits,
		seat_owner(0), seat_owner(1), seat_owner(2), seat_owner(3), g_s.join[0].step, g_s.join[1].step, g_s.join[2].step,
		g_s.join[3].step);
	if (status.seats == 2u)    /* (the Japanese set's: its seats choosing, and the characters in the game) */
	{
		const size_t length = strlen(text);

		snprintf(text + length, size - length, ", japanese set, choosing %02X, characters %02X", status.choosing,
			status.characters);
	}
}

/* ---- its EEPROM, which the port keeps ---- */

/* a set's EEPROM kept (the port's file: simpsons.eeprom, simpsons2pj.eeprom), for its power-on */
void console_simpsons_set_eeprom(int which_set, const uint8_t eeprom[MOD_SIMPSONS_EEPROM_SIZE])
{
	if (which_set < 0 || which_set >= MOD_SIMPSONS_VERSIONS)
		return;
	mod_simpsons_set_eeprom(which_set, eeprom);
	memcpy(g_eeprom_kept[which_set], eeprom, sizeof(g_eeprom_kept[which_set]));
	g_eeprom_known[which_set] = true;
}

/* a set's EEPROM when it is not the one kept (its test mode wrote it): to keep; false while it is the same, or that
   set is not the one running, or it has not started */
bool console_simpsons_eeprom_changed(int which_set, uint8_t eeprom[MOD_SIMPSONS_EEPROM_SIZE])
{
	mod_simpsons_status status;

	if (which_set != mod_simpsons_version())
		return false;
	mod_simpsons_get_status(&status);
	if (status.frame == 0u)
		return false;
	mod_simpsons_eeprom(eeprom);
	if (!g_eeprom_known[which_set])
	{
		memcpy(g_eeprom_kept[which_set], eeprom, sizeof(g_eeprom_kept[which_set]));    /* (the factory's, as it started:
		                                                                               nothing to keep) */
		g_eeprom_known[which_set] = true;
		return false;
	}
	if (memcmp(eeprom, g_eeprom_kept[which_set], sizeof(g_eeprom_kept[which_set])) == 0)
		return false;
	memcpy(g_eeprom_kept[which_set], eeprom, sizeof(g_eeprom_kept[which_set]));
	return true;
}

/* MOD: OPTIONS > MOD > SIMPSONS VERSION's set, when it can be played (its library and its assets), else the World
   set's: the one the console runs (console.c) */
int simpsons_version_of(int setting)
{
	return setting == MOD_SIMPSONS_JAPAN && mod_simpsons_available_version(MOD_SIMPSONS_JAPAN) ? MOD_SIMPSONS_JAPAN
		: MOD_SIMPSONS_WORLD;
}
