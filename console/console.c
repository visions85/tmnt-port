/**
 *    Name:        console.c
 *    Description: the console version's own versions of the game functions console/replaced.txt lists, the
 *                 players' controls on the turtles' slots, START's coins and the DIP switches
 *    Version:     0.1.0
 *    Created:     04-11-2026
 *    Modified:    04-11-2026
 *    Author:      Sebastian Toyos
 *
 *    license:BSD-3-Clause
 *    The console version (TMNT) runs the arcade game's program with these in place of the game's own (whose
 *    definitions tools/decompile.py writes as CONSOLE_ORIGINAL(name): original_name here, for these to call), so
 *    the arcade build (TMNT Arcade) stays the program it is. In the attract mode the console's front end runs
 *    (run_attract): the Konami presentation at power-on (presentation.c), then the menus over the attract mode's
 *    own screens (menu.c), which it holds there: the title's logo for the menu, BEST 10 PLAYERS' picture for
 *    OPTIONS, the coin's screen for the turtle choice; the game starts as the cabinet's does, a coin and the attack
 *    button on the chosen turtle's slot.
 *
 *    No coins at home: a player's START puts the coin and the attack in (console_controls), on the slot of the
 *    turtle he plays, and every box that would show INSERT COIN(S) shows the game's PRESS START. The lives a coin
 *    gives are the PLAYERS switch's (ARCADE), or Splinter Way's 5, its continues 3 (the coins after the first).
 */
#include "console_internal.h"

#include "game.h"
#include "tmnt/machine.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define JOIN_COIN_FRAMES    2      /* the coin held this long */
#define JOIN_ATTACK_FROM    5      /* then, its credit counted (2 frames after it is let go), the attack */
#define JOIN_ATTACK_FRAMES  2
#define JOIN_FRAMES         10
#define TITLE_COPYRIGHT_NINJA   18u    /* game_texts: the title's copyright lines, NINJA and HERO */
#define TITLE_COPYRIGHT_HERO    19u
#define TEXT_END            0x3Fu
#define TEXT_NEXT           0x2Fu
#define BLANK_LINE          1u     /* positioned_texts' line under a box, cleared */
#define FIXED_ROW           0x80u  /* the fixed layer's row, in the program's addresses */
#define COPYRIGHT_ROWS_UP   1u     /* "(C) KONAMI 1989" on the menu's screen: a row over the title's (y 200) */
#define TITLE_MUSIC_STOP    0x7Eu  /* the sound program's commands: the title music stopped, silence */
#define SOUND_SILENCE       0xFFu

console_state console = { .last_presser = 0 };
int console_slot_of[CONSOLE_PLAYERS] = { -1, -1, -1, -1, -1, -1, -1, -1 };
int console_same_turtle = -1;
int console_coins_put[CONSOLE_PLAYERS];

console_settings_t console_settings = { .window_scale = 3, .pixels = PIXELS_SHARP, .volume = 5, .vsync = true,
	.dsw = { TMNT_DSW1_DEFAULT, TMNT_DSW2_DEFAULT, TMNT_DSW3_DEFAULT }, .cross_enemies = true, .show_colours = true,
	.cpu_last_level = 4 };

const char *const console_pixel_names[PIXELS_KINDS] = { "sharp", "smooth", "bilinear", "crt" };
const char *const console_wide_names[WIDE_KINDS] = { "off", "16:9", "20:9", "16:10" };
const char *const console_press_start_names[PRESS_START_KINDS] = { "blink", "on", "off" };

/* Each slot's join: its frames since START (-1: none), and whether a coin goes in first */
static struct
{
	int frames;
	bool coin;
} joins[CONSOLE_PLAYERS] = { { -1, false }, { -1, false }, { -1, false }, { -1, false }, { -1, false }, { -1, false }, { -1, false },
	{ -1, false } };

static uint8_t controls_last[CONSOLE_PLAYERS];    /* each player's controls at the last frame */
static void level_select_frame(void);
static bool arcade_test;                          /* console_arcade_test */

void console_mod_settings(void)
{
	mod_set_cross_enemies(console_settings.cross_enemies);
	mod_set_show_colours(console_settings.show_colours);
	if (!getenv("TMNT_STAGE"))
		mod_stage_choose(mod_stage_of_choice((unsigned)console_settings.mod_game));
}

void console_arcade_test(void)
{
	arcade_test = true;
	mod_select_fixed(false);    /* (MOD: the arcade's own choice on its coin's screen) */
	console.powered_on = true;
}

void console_power_on(bool lan_game)
{
	const console_state fresh = { .last_presser = 0 };

	console = fresh;
	console.powered_on = lan_game;    /* (a LAN game: no presentation, the turtle choice from the boot on) */
	for (int slot = 0; slot < CONSOLE_PLAYERS; slot++)
	{
		console_slot_of[slot] = -1;
		console_coins_put[slot] = 0;
		joins[slot].frames = -1;
		joins[slot].coin = false;
		controls_last[slot] = 0;
	}
	console_same_turtle = -1;
	arcade_test = false;
	free_play = 0u;
	tmnt_board.dsw[0] = console_settings.dsw[0];
	tmnt_board.dsw[1] = console_settings.dsw[1];
	tmnt_board.dsw[2] = (uint8_t)(console_settings.dsw[2] | TMNT_DSW3_SERVICE);    /* (the test mode's switch off) */
	menu_power_on(lan_game);
	wide_power_on();
	wide_turtles_power_on();
	modes_power_on();
	draw_power_on();
	mod_select_fixed(true);    /* MOD: the characters from the choice, the stage from OPTIONS > MOD */
	console_mod_settings();
}

/* ---- the DIP switches and the lives ---- */

/* As the boot reads them (reset): the switches' copies, the coins and credits of each slot, the lives a credit
   gives, the difficulty, the demo's sounds; then the screen's flip as the attract mode sets it */
void console_apply_dip_switches(void)
{
	uint16_t coinage, coinage_2;

	tmnt_board.dsw[0] = console_settings.dsw[0];
	tmnt_board.dsw[1] = console_settings.dsw[1];
	tmnt_board.dsw[2] = console_settings.dsw[2];
	dip_switches_1 = (uint8_t)~tmnt_board.dsw[0];
	dip_switches_2 = (uint8_t)~tmnt_board.dsw[1];
	dip_switches_3 = (uint8_t)~tmnt_board.dsw[2];
	coinage = (uint16_t)((dip_switches_1 & 0xFu) << 1);
	COIN_SLOT(COIN_SLOT_ADDRESS(0))->coins_per_credit = coinage_coins[coinage];
	COIN_SLOT(COIN_SLOT_ADDRESS(0))->credits_per_coins = coinage_credits[coinage];
	coinage_2 = (uint16_t)((dip_switches_1 & 0xF0u) >> 3);
	COIN_SLOT(COIN_SLOT_ADDRESS(1))->coins_per_credit = coinage_2_coins[coinage_2];
	COIN_SLOT(COIN_SLOT_ADDRESS(1))->credits_per_coins = coinage_2_credits[coinage_2];
	lives_per_credit = lives_settings[dip_switches_2 & 3u];
	difficulty_setting = (dip_switches_2 & 0x60u) >> 5;
	demo_sounds = dip_switches_2 & 0x80u;
	set_screen_flip();
}

/* The lives a credit gives in the game being started: the PLAYERS switch's, or Splinter Way's */
void console_set_mode_lives(int mode)
{
	lives_per_credit = mode == MODE_SPLINTER_WAY ? SPLINTER_WAY_LIVES : lives_settings[dip_switches_2 & 3u];
}

/* ---- the players and the slots ---- */

/* Whether a START on 'slot' would bring its turtle in: always, but in Splinter Way once its continues are
   used (the first coin and 3 more; BOSS RUSH the first coin alone) */
static bool start_open(int slot)
{
	if (console.ronin && console.page == PAGE_GAME && console_slot_of[console.chooser] != slot)
		return false;    /* (RONIN: its one player alone, the other boxes' lines cleared) */
	if (PLAYER(SEAT_RECORD(slot))->lives != 0u)
		return true;
	return console.mode != MODE_SPLINTER_WAY
		|| console_coins_put[slot] <= (console.boss_rush ? BOSS_RUSH_CONTINUES : SPLINTER_WAY_CONTINUES);
}

/* MOD: a CPU player's seat out of lives comes back in only as a START would bring it (src/system/mod_cpu.c): in
   Splinter Way while its continues last, each counted as a coin (its first coming in, by the game's own join, is
   not counted: its coins are its continues) */
bool console_cpu_may_return(unsigned seat)
{
	if (seat >= CONSOLE_PLAYERS || console.mode != MODE_SPLINTER_WAY)
		return true;
	if (console_coins_put[seat] >= (console.boss_rush ? BOSS_RUSH_CONTINUES : SPLINTER_WAY_CONTINUES))
		return false;
	console_coins_put[seat]++;
	return true;
}

/* ---- COINS (players' issue 17) ---- */

static bool coin_starts[CONSOLE_PLAYERS];    /* this frame's coins (console_coin): their players' START, with a credit */
static int coin_frames[CONSOLE_PLAYERS] = { -1, -1, -1, -1, -1, -1, -1, -1 };    /* a playing turtle's coin going in: its lives more */

bool console_coins_on(void)
{
	return console_settings.coins && console.mode == MODE_ARCADE && !console.level_select && !console_lan_playing();
}

void console_coin(int player)
{
	int slot;

	if (!console_coins_on() || player < 0 || player >= CONSOLE_PLAYERS)
		return;
	slot = console_slot_of[player];
	if (console.page == PAGE_GAME && slot >= 0 && (players_in_play & (1u << slot)) != 0u
		&& PLAYER(SEAT_RECORD(slot))->lives != 0u)
	{
		if (coin_frames[slot] < 0)
			coin_frames[slot] = 0;    /* (his turtle playing: the coin's lives, as at the cabinet) */
		return;
	}
	coin_starts[player] = true;
	if (console.page == PAGE_CHOICE)
		console.player_coined[player] = true;    /* (the turtle choice's pick: menu.c, run_attract lets it go) */
}

/* With COINS, a START brings no turtle in without its credits: that of a player out of the game whose turtle has no
   lives, his coin's alone (coin_starts) */
static uint8_t coin_gated_starts(uint8_t starts)
{
	for (int player = 0; player < CONSOLE_PLAYERS; player++)
	{
		const int slot = console_slot_of[player];

		if (coin_starts[player])
			starts |= (uint8_t)(1u << player);
		else if (console_coins_on() && console.page == PAGE_GAME && (starts & (1u << player))
			&& (slot < 0 || PLAYER(SEAT_RECORD(slot))->lives == 0u))
			starts &= (uint8_t)~(1u << player);
	}
	return starts;
}

void console_join(int slot)
{
	const bool coin = PLAYER(SEAT_RECORD(slot))->lives == 0u;

	if (slot < 0 || slot >= CONSOLE_PLAYERS || joins[slot].frames >= 0 || !start_open(slot))
		return;
	if (coin)
		console_coins_put[slot]++;
	joins[slot].frames = 0;
	joins[slot].coin = coin;
}

#define SCENE_CONTINUE      7u    /* the game's continue's countdown (its step 2, GAME OVER) */

/* ---- a continue's turtle change (Sebas: "que despues de un game over y use un continue deje cambiar de tortuga") ----

   A player whose turtle has no lives left, coming back with START, chooses his turtle again: a line over the game
   ("1P < MICHELANGELO >", turtle_change_overlay) starts on his own; LEFT and RIGHT go among the free ones (their
   turtle not playing nor coming in, no other player on them), attack or START brings him in on it (his continues
   with him: Splinter Way's count goes to the new slot), jump leaves it. The game goes on meanwhile (the countdown
   too), and it is the console's own state, the same on every device of a LAN game. Not in RONIN (its one turtle),
   BOSS RUSH (its crossings' turtles) nor with everyone the same turtle */

static bool turtle_change_allowed(void)
{
	return !console.ronin && !console.boss_rush && console_same_turtle < 0;
}

/* MOD: whether 'player' may take 'character' (of the mod's eight: its turtles and the other game's family): no other
   player plays it, comes in on it, or waits with lives on it */
static bool character_free_for(int player, int character)
{
	for (int other = 0; other < CONSOLE_PLAYERS; other++)
		if (other != player && mod_player_character[other] == character
			&& (((players_in_play | players_joining) & (1u << other)) != 0u || joins[other].frames >= 0
				|| PLAYER(SEAT_RECORD(other))->lives != 0u))
			return false;
	return true;
}

/* 'character', or the next free one for 'player' in the direction 'by' (+1, -1); -1 for none */
static int free_character_for(int player, int character, int by)
{
	const int count = mod_character_count();

	for (int tries = 0; tries < count; tries++, character = (character + by + count) % count)
		if (character_free_for(player, character))
			return character;
	return -1;
}

/* A frame of 'player''s change (MOD: of his character, on the seat he plays: start_pressed): his controls newly
   pressed ('fresh') and his START */
static void turtle_change_frame(int player, uint8_t fresh, bool start)
{
	const int count = mod_character_count();
	const int seat = console_slot_of[player] >= 0 ? console_slot_of[player] : player;
	int character = console.turtle_change[player] - 1;

	if (fresh & TMNT_JUMP)
	{
		console.turtle_change[player] = 0;    /* (left: his START opens it again) */
		return;
	}
	if (fresh & (TMNT_LEFT | TMNT_RIGHT))
	{
		const int by = (fresh & TMNT_LEFT) ? -1 : 1;

		character = free_character_for(seat, (character + by + count) % count, by);
	}
	else if (!character_free_for(seat, character))
		character = free_character_for(seat, character, 1);    /* (another player came in on it meanwhile) */
	if (character < 0)
	{
		console.turtle_change[player] = 0;
		return;
	}
	if ((fresh & TMNT_ATTACK) || start)
	{
		console.turtle_change[player] = 0;
		mod_set_player_character((unsigned)seat, (unsigned)character);
		console_slot_of[player] = seat;
		console_join(seat);
		return;
	}
	console.turtle_change[player] = character + 1;
}

/* MOD: whether a seat is free for a player coming into the game: no player on it, no CPU player, nothing of it
   playing or coming in */
static bool seat_free(int seat)
{
	if (mod_cpu_level((unsigned)seat) || joins[seat].frames >= 0
		|| ((players_in_play | players_joining) & (1u << seat)) != 0u)
		return false;
	for (int other = 0; other < CONSOLE_PLAYERS; other++)
		if (console_slot_of[other] == seat)
			return false;
	return true;
}

/* MOD: the seat a START brings a player not in the game in on, whatever his controller: his own if free, else the
   first free one (with one player and six CPU players, the eighth); with none free, a CPU player's to take over, his
   own first, else the last; -1 for none. A LAN game's players stay on their own seats */
static int seat_to_join(int player)
{
	if (console_lan_playing() || seat_free(player))
		return player;
	for (int seat = 0; seat < CONSOLE_PLAYERS; seat++)
		if (seat_free(seat))
			return seat;
	if (mod_cpu_level((unsigned)player))
		return player;
	for (int seat = CONSOLE_PLAYERS - 1; seat >= 0; seat--)
		if (mod_cpu_level((unsigned)seat))
			return seat;
	return -1;
}

#define TAKE_OVER_HOLD  40    /* MOD: the frames a START is held to take a CPU player over (as the choice's NES look) */

/* MOD: the CPU player a START held takes over: his own seat's, else the last; -1 for none */
int console_cpu_to_take(int player)
{
	if (player < 0 || player >= CONSOLE_PLAYERS)
		return -1;
	if (mod_cpu_level((unsigned)player))
		return player;
	for (int seat = CONSOLE_PLAYERS - 1; seat >= 0; seat--)
		if (mod_cpu_level((unsigned)seat))
			return seat;
	return -1;
}

/* A player out of the game coming in (MOD: on 'seat', -1: seat_to_join's; a CPU player's seat, taken over), or with
   no lives left, his character chosen again first (turtle_change_frame) */
static void come_in(int player, int seat)
{
	int slot = console_slot_of[player];

	if (slot < 0)
	{
		slot = seat >= 0 ? seat : seat_to_join(player);
		if (slot < 0)
			return;    /* (MOD: every seat a player's) */
		if (mod_cpu_level((unsigned)slot))
		{
			/* (MOD: a CPU player's seat: the player takes it over, its character as it stands; in play, he plays on
			   with it, else he comes in as a START would bring him back; the next choice without that CPU player) */
			mod_cpu_set((unsigned)slot, 0u);
			console_slot_of[player] = slot;
			if (slot < 8 && console_settings.cpu_level[slot])
			{
				console_settings.cpu_level[slot] = 0;
				console_settings.changed = true;
			}
			if ((players_in_play & (1u << slot)) != 0u || (players_joining & (1u << slot)) != 0u)
				return;
		}
	}
	if (console_slot_of[player] >= 0 && PLAYER(SEAT_RECORD(slot))->lives == 0u && turtle_change_allowed()
		&& start_open(slot) && (players_in_play & (1u << slot)) == 0u && (players_joining & (1u << slot)) == 0u
		&& joins[slot].frames < 0)
	{
		const int first = free_character_for(slot, (int)mod_player_character[slot], 1);

		if (first >= 0)
		{
			console.turtle_change[player] = first + 1;    /* (a continue: his character chosen again) */
			return;
		}
	}
	if (console_slot_of[player] < 0)
	{
		const int character = free_character_for(slot, (int)mod_player_character[slot], 1);

		if (character < 0)
			return;    /* (every character played) */
		console_slot_of[player] = slot;
		mod_set_player_character((unsigned)slot, (unsigned)character);    /* (MOD: the seat's last, or the next free one) */
	}
	if ((players_in_play & (1u << slot)) != 0u || (players_joining & (1u << slot)) != 0u)
		return;
	console_join(slot);
}

/* A START in a game: the player on his own seat (MOD: on a free one, or a CPU player's: seat_to_join), unless he
   plays (come_in). MOD: a player out of the game, a seat free and a CPU player in it: his START held TAKE_OVER_HOLD
   frames takes that CPU player over (console_cpu_to_take), let go before it brings him in on the free seat
   (join_hold_frame) */
static void start_pressed(int player)
{
	int slot = console_slot_of[player];

	if (game_state != GAME_STATE_GAME || (console.ronin && slot < 0))
		return;    /* (RONIN: its one player alone) */
	if (slot >= 0 && mod_cpu_level((unsigned)slot))
	{
		slot = -1;    /* (MOD: his seat a CPU player's, as the choice gave it: he is not in the game) */
		console_slot_of[player] = -1;
	}
	if (slot < 0 && !console_lan_playing() && console_cpu_to_take(player) >= 0)
	{
		const int seat = seat_to_join(player);

		if (seat >= 0 && !mod_cpu_level((unsigned)seat))
		{
			console.join_hold[player] = 1;    /* (MOD: a free seat, or a CPU player's: his START held decides) */
			return;
		}
	}
	come_in(player, -1);
}

/* MOD: a frame of a START held by a player out of the game (start_pressed): held long enough, the CPU player taken
   over; let go before, the free seat */
static void join_hold_frame(int player)
{
	if (game_state != GAME_STATE_GAME)
	{
		console.join_hold[player] = 0;
		return;
	}
	if (console.starts_held & (1u << player))
	{
		if (++console.join_hold[player] < TAKE_OVER_HOLD)
			return;
		console.join_hold[player] = 0;
		come_in(player, console_cpu_to_take(player));
		return;
	}
	console.join_hold[player] = 0;
	come_in(player, -1);
}

static void cheats_frame(void);    /* (MOD: OPTIONS > CHEATS, below) */

void console_controls(const uint8_t pressed[CONSOLE_PLAYERS], uint8_t starts)
{
	uint8_t slots[CONSOLE_PLAYERS] = { 0 };
	uint8_t coins = 0, coins_2 = 0;    /* (MOD: 1 to 4's coins, and 5 to 8's: tmnt_board.coins_2) */

	console_keep_sprites();
	level_select_frame();
	cheats_frame();    /* (MOD) */
	ronin_frame();
	if (console.page == PAGE_SIMPSONS)
	{
		/* (MOD: The Simpsons played as itself: the players its; this game's controls and coins left idle under it, as
		   simpsons_open left them) */
		simpsons_controls(pressed, starts);
		for (int slot = 0; slot < CONSOLE_PLAYERS; slot++)
			controls_last[slot] = pressed[slot];
		return;
	}
	if (arcade_test)
	{
		/* (the board's inputs as the script left them: its coins, and each player's buttons on his own slot) */
		console.page = game_state == GAME_STATE_GAME ? PAGE_GAME : PAGE_MENU;
		for (int slot = 0; slot < CONSOLE_PLAYERS; slot++)
			tmnt_board.players[slot] = (uint8_t)~pressed[slot];
		return;
	}
	uint8_t fresh_of[CONSOLE_PLAYERS];

	starts = coin_gated_starts(starts);
	for (int player = 0; player < CONSOLE_PLAYERS; player++)
	{
		const uint8_t buttons = TMNT_ATTACK | TMNT_JUMP;
		uint8_t fresh = (uint8_t)(pressed[player] & ~controls_last[player]);

		if ((fresh & buttons) == buttons)
			fresh &= (uint8_t)~TMNT_JUMP;    /* (both at once, SPECIAL's: in the menus and the turtle change, a pick) */
		fresh_of[player] = fresh;

		if ((starts & (1u << player)) || (fresh & buttons))
			console.last_presser = player;
		controls_last[player] = pressed[player];
		/* out of a game, a player's controls newly pressed are the menus' actions too (whatever the port reads into
		   them: its keys and pads as each player's), besides the ones the port sends (console_actions) */
		if (console.page != PAGE_GAME)
		{
			const uint32_t actions = ((fresh & TMNT_UP) ? ACTION_BIT(ACTION_UP) : 0u)
				| ((fresh & TMNT_DOWN) ? ACTION_BIT(ACTION_DOWN) : 0u)
				| ((fresh & TMNT_LEFT) ? ACTION_BIT(ACTION_LEFT) : 0u)
				| ((fresh & TMNT_RIGHT) ? ACTION_BIT(ACTION_RIGHT) : 0u)
				| ((fresh & TMNT_ATTACK) ? ACTION_BIT(ACTION_ACCEPT) : 0u)
				| ((fresh & TMNT_JUMP) ? ACTION_BIT(ACTION_BACK) : 0u);

			console.pressed |= actions;
			console.player_pressed[player] |= actions | ((starts & (1u << player)) ? ACTION_BIT(ACTION_START) : 0u);
		}
	}
	if (console.page != PAGE_GAME && starts)
		console.pressed |= ACTION_BIT(ACTION_START);    /* (any player's START, in the menus) */
	if (console.page != PAGE_GAME || game_state != GAME_STATE_GAME || (scene == SCENE_CONTINUE && scene_step >= 2u))
	{
		memset(console.turtle_change, 0, sizeof(console.turtle_change));    /* (GAME OVER: no change open) */
		memset(console.join_hold, 0, sizeof(console.join_hold));    /* (MOD: nor a START held to take a CPU player over) */
	}
	if (console.page == PAGE_GAME)
	{
		for (int player = 0; player < CONSOLE_PLAYERS; player++)
		{
			if (console.turtle_change[player])
				turtle_change_frame(player, fresh_of[player], (starts & (1u << player)) != 0);
			else if (console.join_hold[player])
				join_hold_frame(player);    /* (MOD) */
			else if (starts & (1u << player))
				start_pressed(player);
			if (console_slot_of[player] >= 0 && !console.turtle_change[player])
				slots[console_slot_of[player]] |= pressed[player];    /* (choosing a turtle: none, so that his
					buttons do not hurry the continue's countdown) */
		}
	}
	for (int slot = 0; slot < CONSOLE_PLAYERS; slot++)
	{
		const int frame = joins[slot].frames;

		if (frame < 0)
			continue;
		if (joins[slot].coin && frame < JOIN_COIN_FRAMES)
			*(slot < 4 ? &coins : &coins_2) |= (uint8_t)(TMNT_COIN1 << (slot & 3));
		if (frame < JOIN_ATTACK_FROM)
			slots[slot] &= (uint8_t)~(TMNT_ATTACK | TMNT_JUMP);    /* (let go, for the attack's press to be new) */
		else if (frame < JOIN_ATTACK_FROM + JOIN_ATTACK_FRAMES)
			slots[slot] |= TMNT_ATTACK;
		if (++joins[slot].frames >= JOIN_FRAMES)
			joins[slot].frames = -1;
	}
	for (int slot = 0; slot < CONSOLE_PLAYERS; slot++)
	{
		if (coin_frames[slot] < 0)
			continue;
		if (coin_frames[slot] < JOIN_COIN_FRAMES)
			*(slot < 4 ? &coins : &coins_2) |= (uint8_t)(TMNT_COIN1 << (slot & 3));
		if (++coin_frames[slot] >= JOIN_FRAMES)
			coin_frames[slot] = -1;
	}
	memset(coin_starts, 0, sizeof(coin_starts));
	for (int slot = 0; slot < CONSOLE_PLAYERS; slot++)
		tmnt_board.players[slot] = (uint8_t)~slots[slot];
	tmnt_board.coins = (uint8_t)~coins;
	tmnt_board.coins_2 = (uint8_t)~coins_2;
	boss_rush_frame();    /* (BOSS RUSH's crossing: its turtles' controls over the players') */
}

void console_actions(uint32_t pressed)
{
	console.pressed |= pressed;
	console.player_pressed[0] |= pressed;    /* (the port's fixed keys: player 1's, as his keys are by default) */
}

/* A game over and the attract mode again: the players off their slots, the coins and the lives back to the
   switches' */
static void slots_game_over(void);

/* A LAN game over for this device (lan.c: ended, left, its host gone): the LAN page, after the game over the pause's
   QUIT GAME has (at the attract mode's next frame, when it was in the game itself); the board's controls and the
   presses the network put let go */
static bool lan_page_next;

void console_back_to_lan_page(void)
{
	for (int slot = 0; slot < CONSOLE_PLAYERS; slot++)
	{
		tmnt_board.players[slot] = 0xFFu;
		controls_last[slot] = 0;
		console.player_pressed[slot] = 0;
	}
	tmnt_board.coins = 0xFFu;
	tmnt_board.coins_2 = 0xFFu;
	console.pressed = 0;
	if (console.page == PAGE_GAME)
	{
		lan_page_next = true;    /* (run_attract's game over first) */
		return;
	}
	slots_game_over();
	console_open_lan_page();
}

static void slots_game_over(void)
{
	for (int slot = 0; slot < CONSOLE_PLAYERS; slot++)
	{
		mod_cpu_set((unsigned)slot, 0u);    /* (MOD: no CPU players till a choice gives some) */
		console_slot_of[slot] = -1;
		console_coins_put[slot] = 0;
		joins[slot].frames = -1;
	}
	free_play = 0u;
	console_set_mode_lives(MODE_ARCADE);
	if (!console.restarting)
	{
		console.level_select = false;    /* (RESTART: LEVEL SELECT's game again, in its area, its turtle) */
		console_same_turtle = -1;
		console.ronin = false;
		console.boss_rush = false;
	}
	console.level_pending = false;
}

/* LEVEL SELECT's game: its area set when the game has put its own (new_game_first_area: area 0) and not yet read it
   (area_setup_variables, the area's set-up's first step: its stage and the rest by it), as the scenarios poke it;
   its lives kept up, each box drawn again when they are (players_credited, redraw_new_lives) */
/* "Original turtles" (guideline 18: as the comics first drew them): each turtle keeps its moves and weapon, and its
   bandana is Raphael's red, wherever the game shows it (Sebas: the turtle choice's pictures and the boxes' faces too).
   The colours the palette RAM has (faded with the rest) of Raphael's go into the other three's each frame:
   - in a game, the turtles' sprites: the sprite banks 0-3 (colours 16-19 x 16, by their animations' pieces),
     Leonardo's to Raphael's, whose pens 10 and 11 are the bandana's;
   - on the turtle choice (the coin's screen), the four pictures: their own sprite palettes in the same banks, the
     bandana pens 1 to 3 (14 and 15 the picture's background);
   - in both, the boxes' faces: the fixed layer's cells of each box's face (rows 4 and 5, its columns 5 to 8; the
     face's tiles 92-9F and A2-AF) in Raphael's box's colours (the fixed layer's bank 4, the players' 1-4 alike but
     the bandana's and the label's pens, which the label shares: the cells' bank, not the pens) */
#define TURTLE_BANKS        16      /* the sprites' first palette, Leonardo's */
#define RAPHAEL_BANK        19
#define FIXED_LAYER_CELLS   0x100000u    /* the fixed layer as the program writes it: an attribute and a code a cell */
#define FIXED_ROW_BYTES     0x80u
#define BOX_COLUMNS         9       /* the boxes' cells: 9 columns from column 14, each */
#define FIRST_BOX_COLUMN    14
#define FACE_COLUMN         5       /* the face's 4 columns in its box, from the 5th */
#define FACE_ROW            4       /* its 2 rows */
#define RAPHAEL_BOX_BANK    4       /* the attribute's colour bits (5-7): the players' boxes 1-4 */

static void copy_pens(int from_bank, int to_bank, int pen, int count)
{
	for (int index = pen; index < pen + count; index++)
	{
		tmnt_board.palette[(to_bank * 16 + index) * 2] = tmnt_board.palette[(from_bank * 16 + index) * 2];
		tmnt_board.palette[(to_bank * 16 + index) * 2 + 1] = tmnt_board.palette[(from_bank * 16 + index) * 2 + 1];
	}
}

static void red_bandanas(bool choice)
{
	for (int turtle = 0; turtle < 3; turtle++)
	{
		if (choice)
			copy_pens(RAPHAEL_BANK, TURTLE_BANKS + turtle, 1, 3);
		else
			copy_pens(RAPHAEL_BANK, TURTLE_BANKS + turtle, 10, 2);
		for (int row = 0; row < 2; row++)
			for (int column = 0; column < 4; column++)
			{
				const uint32_t place = FIXED_LAYER_CELLS + (uint32_t)(FACE_ROW + row) * FIXED_ROW_BYTES
					+ (uint32_t)(FIRST_BOX_COLUMN + turtle * BOX_COLUMNS + FACE_COLUMN + column) * 2u;
				const uint8_t attribute = io_read8(place), code = io_read8(place + 1u);

				if ((code & 0xF0u) == (row ? 0xA0u : 0x90u) && (code & 0x0Fu) >= 2u && (attribute >> 5) == turtle + 1)
					io_write8(place, (uint8_t)((attribute & 0x1Fu) | (RAPHAEL_BOX_BANK << 5)));
			}
	}
}

#define SCENE_CHOOSE_TURTLES    1u
#define SCENE_AREA_SETUP        2u
#define FULL_HEALTH_BARS        0x0Au    /* a turtle's health, full (turtle_refill_health, turtle_join) */
#define FULL_HEALTH             3u

static void level_select_frame(void)
{
	if (console.level_select && console.original_turtles
		&& (console.page == PAGE_CHOICE || console.page == PAGE_STARTING || game_state == GAME_STATE_GAME))
		red_bandanas(game_state != GAME_STATE_GAME);
	if ((!console.level_select && !console.boss_rush) || game_state != GAME_STATE_GAME)
		return;
	if (console.level_pending && (scene == SCENE_CHOOSE_TURTLES || (scene == SCENE_AREA_SETUP && scene_step == 0u)))
	{
		area = (uint8_t)console.level_area;
		console.level_pending = false;
	}
	for (int slot = 0; slot < CONSOLE_PLAYERS && console.infinite_lives && console.level_select; slot++)
		if ((players_in_play & (1u << slot)) != 0u && PLAYER(SEAT_RECORD(slot))->lives < SPLINTER_WAY_LIVES)
		{
			PLAYER(SEAT_RECORD(slot))->lives = SPLINTER_WAY_LIVES;
			players_credited |= (uint8_t)(1u << slot);
		}
	/* HEALTH INFINITE: each turtle in play with its health full before every frame, as turtle_refill_health leaves it.
	   A hit takes a bar at most, and a knock-out waits for its reaction's end with no bars (turtle_hit's last steps):
	   by then they are full again, Shredder's ray's too (it leaves none). The hits' reactions are the game's */
	for (int slot = 0; slot < CONSOLE_PLAYERS && console.infinite_health && console.level_select; slot++)
	{
		const uint32_t turtle = OBJECT_ADDRESS(slot);

		if ((players_in_play & (1u << slot)) != 0u && OBJECT(turtle)->flags != 0u
			&& (OBJECT(turtle)->health_bars != FULL_HEALTH_BARS || OBJECT(turtle)->health != FULL_HEALTH))
		{
			OBJECT(turtle)->health_bars = FULL_HEALTH_BARS;
			OBJECT(turtle)->health = FULL_HEALTH;
		}
	}
}

/* MOD: OPTIONS > CHEATS, in any game (not a LAN game's, whose devices must play the same): LIVES INFINITE and HEALTH
   INFINITE as the level select's above, for every seat in play; ONE-HIT KILLS by the game's code (mod_cheats) */
static void cheats_frame(void)
{
	const bool on = !console_lan_playing() && game_state == GAME_STATE_GAME;

	mod_set_cheats(on && console_settings.cheat_one_hit ? MOD_CHEAT_ONE_HIT : 0u);
	/* (and OPTIONS > MOD > JAPANESE FEATURES on the other game's stages: CROSSOVER's, taken at each stage's start) */
	mod_set_japanese(on ? console_settings.simpsons_japanese : 0u);
	if (!on)
		return;
	for (int slot = 0; slot < CONSOLE_PLAYERS; slot++)
	{
		const uint32_t turtle = SEAT_OBJECT(slot);

		if ((players_in_play & (1u << slot)) == 0u)
			continue;
		if (console_settings.cheat_lives && PLAYER(SEAT_RECORD(slot))->lives < SPLINTER_WAY_LIVES)
		{
			PLAYER(SEAT_RECORD(slot))->lives = SPLINTER_WAY_LIVES;
			players_credited |= (uint8_t)(1u << slot);
		}
		if (console_settings.cheat_health && OBJECT(turtle)->flags != 0u
			&& (OBJECT(turtle)->health_bars != FULL_HEALTH_BARS || OBJECT(turtle)->health != FULL_HEALTH))
		{
			OBJECT(turtle)->health_bars = FULL_HEALTH_BARS;
			OBJECT(turtle)->health = FULL_HEALTH;
		}
	}
}

/* ---- the game's functions in the console's versions ---- */

/* The attract mode's frame: the presentation at power-on, then the menus over the attract's screens they hold;
   the attract's own step and its start of a game after them (with no step while the presentation runs). Its own
   attract mode, the menu closed, after the presentation untouched and after a while on the menu with nothing
   pressed (menu.c's console_attract_open: players' issue 20) */
void run_attract(void)
{
	uint32_t pressed = console.pressed;
	uint32_t player_pressed[CONSOLE_PLAYERS];

	memcpy(player_pressed, console.player_pressed, sizeof(player_pressed));
	memset(console.player_pressed, 0, sizeof(console.player_pressed));
	if (arcade_test)
	{
		original_run_attract();
		return;
	}
	console.pressed = 0;
	if (console.page == PAGE_GAME)
	{
		/* (back from a game: the menu, the actions pressed during the game let go; after the pause's RESTART, the
		   turtle choice, which picks the same turtle at once) */
		slots_game_over();
		console.page = console.restarting ? PAGE_CHOICE : PAGE_MENU;
		console.choice = 0;
		console.page_frames = 0;
		if (console_lan_playing())
			console_lan_game_over();    /* (a LAN game's: the LAN page again) */
		else if (lan_page_next)
		{
			lan_page_next = false;    /* (a LAN game left in the game itself) */
			console_open_lan_page();
		}
		pressed = 0;
		memset(player_pressed, 0, sizeof(player_pressed));
	}
	{
		static bool mod_applied;    /* MOD: the characters from the choice, the stage from OPTIONS > MOD (not in
		                               the arcade's own test, console_arcade_test) */

		if (!mod_applied)
		{
			mod_applied = true;
			mod_select_fixed(!arcade_test);
			console_mod_settings();
		}
	}
	if (!console.powered_on)
	{
		if (presentation_frame(pressed))
		{
			game_step = ATTRACT_CONSOLE_STEP;
			original_run_attract();
			return;
		}
		console.powered_on = true;
		console.page = PAGE_MENU;
		console.choice = 0;
		pressed = 0;
		memset(player_pressed, 0, sizeof(player_pressed));
		if (!presentation_skipped())
			console_attract_open(true);
	}
	/* MOD: the other game's attract in the turtle game's place on the attract's page, with that game chosen
	   (runtime/src/mod_attract.c), of the set OPTIONS > MOD > SIMPSONS VERSION chooses (never changed while it is
	   played) */
	mod_simpsons_choose(simpsons_version_of(console_settings.simpsons_version));
	mod_simpsons_set_features(console_settings.simpsons_japanese);    /* (OPTIONS > MOD > JAPANESE FEATURES: the World set
	                                                                     takes them where no game of it is on) */
	mod_attract_want(console.page == PAGE_ATTRACT && console_settings.mod_game == 1 && mod_stage_choices() > 1u);
	if (console.page == PAGE_ATTRACT)
	{
		console_attract_frame(pressed, player_pressed);
		original_run_attract();
		if (game_state != GAME_STATE_ATTRACT)
		{
			free_play = 0u;
			console.page = PAGE_GAME;
		}
		return;
	}
	menu_frame(pressed, player_pressed);
	memset(console.player_coined, 0, sizeof(console.player_coined));
	original_run_attract();
	if (game_state != GAME_STATE_ATTRACT)
	{
		/* (the game started: the players' controls on their slots from now on) */
		free_play = 0u;
		console.page = PAGE_GAME;
	}
}

/* The last line of a text of game_texts into the fixed layer, in 'colour', as print_table_text writes its
   lines, 'rows_up' rows higher than its place */
static void print_last_line(uint32_t text_number, uint8_t colour, uint32_t rows_up)
{
	uint32_t text = TEXT_POINTER(game_texts_ADDRESS + text_number * 4u), line = text;

	for (;;)
	{
		uint8_t character;

		text += 4u;
		while ((character = TEXT(text)) != TEXT_END && character != TEXT_NEXT)
			text++;
		if (character == TEXT_END)
			break;
		line = ++text;
	}
	text = line;
	{
		uint32_t tile_place = TEXT_32(text) - rows_up * FIXED_ROW;

		for (text += 4u; TEXT(text) != TEXT_END; text++)
		{
			io_write8(tile_place, colour);
			io_write8(tile_place + 1u, TEXT(text) - 0x30u);
			tile_place += 2u;
		}
	}
}

/* TURTLES slides in as the title's does; then of the copyright lines the title prints with it (in the colour
   its job list sets, text_colours' first), "(C) KONAMI 1989" alone, a row higher than the title's (room under it
   for "@cheviman", menu.c): the menu goes where the others were */
void title_turtles_slide_in(void)
{
	const uint32_t object = OBJECT_ADDRESS(12);

	OBJECT(object)->screen_x -= 0xAu;
	if (OBJECT(object)->screen_x >= 0x100u)
		return;
	OBJECT(object)->screen_x = 0x100u;
	attract_timer = 0xF0u;
	scene_step++;
	print_last_line((version & 1u) != 0u ? TITLE_COPYRIGHT_HERO : TITLE_COPYRIGHT_NINJA, text_colours[0],
		COPYRIGHT_ROWS_UP);
}

/* BEST 10 PLAYERS' table: none under OPTIONS, which shows its picture alone */
void draw_best_players(void)
{
	if (!OPTIONS_PAGE(console.page))
		original_draw_best_players();
}

#define PRESS_START_TEXT    2u     /* positioned_texts' PRESS START under a box (message_press_start: 3 its blink's
                                      other half, the line clear and the box's head kept; 8 with hide_press_start) */
#define PRESS_START_HIDDEN  8u

/* PRESS START still (OPTIONS > VIDEO > PRESS START ON), or never ('shown' false: OFF): message_press_start's, but
   one half of its blink */
static void press_start_still(uint8_t player_message, uint32_t player, uint32_t *p_colour, uint32_t *p_text_number,
	bool shown)
{
	const uint16_t text = (uint16_t)((hide_press_start != 0u ? PRESS_START_HIDDEN : PRESS_START_TEXT) + (shown ? 0u : 1u));
	uint32_t colour = *p_colour;

	if ((PLAYER(player)->message & 2u) == 0u || (frame_count & 0xFu) == 0u)
	{
		PLAYER(player)->message = 2u;
		colour = print_text_at(colour, text, player_message);
	}
	*p_colour = (*p_colour & 0xFFFF0000u) | (colour & 0xFFFFu);
	*p_text_number = text;
}

/* The line under a box with no lives: the game's PRESS START (message_press_start, blinking) where the
   cabinet's says INSERT COIN(S); cleared when no START brings the turtle in (Splinter Way's continues used). In a
   game's play as OPTIONS > VIDEO > PRESS START says (a LAN game's, the game's own: the devices' boards the same) */
void message_insert_coin(uint8_t player_message, uint32_t player, uint32_t *p_colour, uint32_t *p_text_number)
{
	/* (MOD: 5 to 8's records in the second bank) */
	const int slot = (int)((((player - PLAYER_ADDRESS(0)) & ~SEAT_BANK) / 8u) & 3u) + (player >= PLAYER_ADDRESS(0) + SEAT_BANK ? 4 : 0);
	const int kind = console.page != PAGE_GAME || scene == SCENE_CONTINUE || console_lan_playing()
		? PRESS_START_BLINK : console_settings.press_start;

	if (console_coins_on() && (console.page == PAGE_GAME || console.page == PAGE_CHOICE || console.page == PAGE_STARTING)
		&& PLAYER(player)->lives == 0u)
	{
		original_message_insert_coin(player_message, player, p_colour, p_text_number);    /* (COINS: the cabinet's) */
		return;
	}
	if (console.page != PAGE_GAME || (start_open(slot) && !mod_cpu_level((unsigned)slot)))    /* (MOD: a CPU player's box
		                                                                                    none: it comes back by itself) */
	{
		if (kind == PRESS_START_BLINK)
			message_press_start(player_message, player, p_colour, p_text_number);
		else
			press_start_still(player_message, player, p_colour, p_text_number, kind == PRESS_START_ON);
		return;
	}
	*p_text_number = BLANK_LINE;
	*p_colour = (*p_colour & 0xFFFF0000u) | (print_text_at(*p_colour, BLANK_LINE, player_message) & 0xFFFFu);
}

/* ---- the port ---- */

bool console_attach(const char *folder)
{
	console.infinite_lives = true;    /* (KONAMI CODE's at first; set here, not in the data: their bytes matched a
	                                     stretch of the sprites' planes, tools/rom_in_executables.py) */
	console_settings.dsw[0] = TMNT_DSW1_DEFAULT;    /* (the coins: 1 coin 1 credit, a START's coin a credit) */
	tmnt_board.dsw[0] = console_settings.dsw[0];
	tmnt_board.dsw[1] = console_settings.dsw[1];
	console_settings.dsw[2] |= 0x01u;    /* (the screen the right way up: OPTIONS has no SCREEN, Sebas) */
	tmnt_board.dsw[2] = console_settings.dsw[2] | TMNT_DSW3_SERVICE;    /* (the test mode's switch off) */
	console_settings.dsw[2] = tmnt_board.dsw[2];
	console_correct_data();
	return draw_load_font(folder);
}

void console_overlay(console_picture *frame)
{
	if (!console.powered_on && game_state <= GAME_STATE_ATTRACT)
		presentation_overlay(frame);
	else
		menu_overlay(frame);
	boss_rush_overlay(frame);
	turtle_change_overlay(frame);
	simpsons_choice_overlay(frame);    /* (MOD: CHARACTER CHOICE over The Simpsons) */
	if (console_lan_playing() && game_state < GAME_STATE_ATTRACT)
	{
		/* (a LAN game's start: the board's boot, its RAM and ROM checks, under black) */
		draw_fill(frame, PICTURE_FIRST(frame), 0, PICTURE_END(frame) - PICTURE_FIRST(frame), TMNT_VIDEO_HEIGHT,
			0x000000u);
		draw_game_letters_centred(frame, 108, 1, GAME_LETTERS_OWN, "MULTIPLAYER GAME");
	}
	if (console_lan_waiting())
	{
		char text[40];

		snprintf(text, sizeof(text), "WAITING FOR %s", console_lan_waiting());
		draw_shade(frame, PICTURE_FIRST(frame), 100, PICTURE_END(frame) - PICTURE_FIRST(frame), 24, 80);
		draw_game_letters_centred(frame, 108, 1, GAME_LETTERS_OWN, text);
	}
	/* the picture's first 6 columns black: the K052109 shows layers A and B 6 pixels further than the fixed layer
	   (tmnt.cpp: -90 and -96), and there they show the end of their maps, which the game never draws for that
	   place; the cabinet's monitor hid them under its bezel (the arcade build keeps them, as MAME draws them). The
	   window leaves them out; WIDE's picture shows them, with what lies past them (wide.c) */
	if (console.page == PAGE_SIMPSONS)
	{
		/* (MOD: The Simpsons' picture, whole; black while it powers on) */
		if (!console_simpsons_shown())
			draw_fill(frame, PICTURE_FIRST(frame), 0, PICTURE_END(frame) - PICTURE_FIRST(frame), TMNT_VIDEO_HEIGHT,
				0x000000u);
	}
	else if (!frame->left && !frame->right)
		draw_fill(frame, 0, 0, LEFT_STRIPE, TMNT_VIDEO_HEIGHT, 0x000000u);
	else
	{
		wide_picture_sides(frame);
		if (console_wide_hidden_left())
			draw_fill(frame, PICTURE_FIRST(frame), 0, console_wide_hidden_left(), TMNT_VIDEO_HEIGHT, 0x000000u);
		if (console_wide_hidden_right())    /* (the Technodrome's lift in 20:9, wide.c) */
			draw_fill(frame, PICTURE_END(frame) - console_wide_hidden_right(), 0, console_wide_hidden_right(),
				TMNT_VIDEO_HEIGHT, 0x000000u);
	}
}

bool console_quit_requested(void)
{
	return console.quit;
}

bool console_can_pause(void)
{
	if (console.page == PAGE_SIMPSONS)
		return simpsons_can_pause();    /* (MOD) */
	return console.page == PAGE_GAME && game_state == GAME_STATE_GAME && !console_lan_playing();    /* (a LAN game's
		pause would hold every device: Escape leaves it) */
}

/* Whether a START of 'player' pauses the game: his turtle plays, or is coming in (a START of one who does not play
   brings him in, start_pressed). Sebas: "no anda el start para la pausa" */
bool console_start_pauses(int player)
{
	const int slot = player >= 0 && player < CONSOLE_PLAYERS ? console_slot_of[player] : -1;

	if (console.page == PAGE_SIMPSONS)
		return simpsons_start_pauses(player);    /* (MOD) */
	return slot >= 0 && console_can_pause()
		&& ((players_in_play & (1u << slot)) != 0u || (players_joining & (1u << slot)) != 0u);
}

/* The game ended where it is, as its own game over ends it (back_to_attract): the play, the layers and the players
   cleared, the sound silenced; the console's menu (or RESTART's turtle choice) at the attract mode's next frame */
void console_quit_game(void)
{
	if (console.page == PAGE_SIMPSONS)
	{
		simpsons_quit();    /* (MOD: The Simpsons left where it is, the menu) */
		return;
	}
	clear_play();
	clear_layers();
	clear_player_1();
	clear_player_2();
	clear_player_3();
	clear_player_4();
	players_in_play = 0u;
	players_joining = 0u;
	queue_sound_command(TITLE_MUSIC_STOP);
	queue_sound_command(SOUND_SILENCE);
	mod_music(0u);    /* (MOD: the other game's tune too, its stage's) */
	back_to_attract();
}

/* RESTART: the same game again, every player on the turtle he plays (those who came in during the game too) */
void console_restart_game(void)
{
	if (console.page == PAGE_SIMPSONS)
	{
		simpsons_restart();    /* (MOD: its power-on, the same players) */
		return;
	}
	for (int player = 0; player < CONSOLE_PLAYERS; player++)
	{
		/* (MOD: the character he plays) */
		console.choice_turtle[player] = console_slot_of[player] >= 0 ? (int)mod_player_character[console_slot_of[player]] : -1;
		console.choice_picked[player] = console_slot_of[player] >= 0;
		console.choice_nes[player] = console_slot_of[player] >= 0 && mod_player_nes((unsigned)console_slot_of[player]);
	}
	console_quit_game();
	console.restarting = true;
}

void console_starts_held(uint8_t held)
{
	console.starts_held = held;
}

void console_controls_held(const uint8_t pressed[CONSOLE_PLAYERS])
{
	for (int player = 0; player < CONSOLE_PLAYERS; player++)
		controls_last[player] = pressed[player];
}

void console_describe(char *text, size_t size)
{
	static const char *const pages[] = { "presentation", "attract", "menu", "splinter way", "level select", "options",
		"video", "mod", "cheats", "japanese", "sound test", "controls", "lan", "lan name", "lan rooms", "lan room", "choice",
		"starting", "game", "simpsons" };    /* (MOD: by the pages' order, console_internal.h: CHEATS after MOD, JAPANESE
		                                        FEATURES after it, THE SIMPSONS last) */
	_Static_assert(sizeof(pages) / sizeof(pages[0]) == PAGE_SIMPSONS + 1, "a name for each page, in its order");

	size_t length;

	snprintf(text, size, "page %s, mode %s, turtle %d, slots %d %d %d %d, coins %d %d %d %d, lives %X, area %u, difficulty %u%s%s%s%s%s",
		pages[console.page],
		console.mode == MODE_SPLINTER_WAY ? "splinter way" : "arcade", console.turtle, console_slot_of[0],
		console_slot_of[1], console_slot_of[2], console_slot_of[3], console_coins_put[0], console_coins_put[1],
		console_coins_put[2], console_coins_put[3], (unsigned)lives_per_credit, (unsigned)area, (unsigned)difficulty,
		console.level_select ? (console.infinite_lives ? ", level select, infinite lives" : ", level select") : "",
		console.level_select && console.infinite_health ? ", infinite health" : "",
		console.level_select && console.original_turtles ? ", original turtles" : "", console_same_turtle >= 0 ? ", same turtle" : "", console.ronin ? ", ronin" : console.boss_rush ? (console.rush_crossing ? ", boss rush, crossing" : ", boss rush") : "");
	length = strlen(text);
	if (length < size)    /* (MOD: its settings, and players 5 to 8's slots) */
	{
		unsigned nes = 0;    /* (the seats whose turtle has its NES look) */

		for (unsigned seat = 0; seat < 8u; seat++)
			nes |= (mod_player_nes(seat) ? 1u : 0u) << seat;
		snprintf(text + length, size - length, ", slots 5-8 %d %d %d %d, stage %u, cross-game enemies %s, NES looks %02X, cheats%s%s%s",
			console_slot_of[4], console_slot_of[5], console_slot_of[6], console_slot_of[7], mod_stage_chosen(),
			mod_goons_wanted() ? "on" : mod_foot_wanted() ? "foot only" : "off", nes,
			console_settings.cheat_lives ? " lives" : "", console_settings.cheat_health ? " health" : "",
			console_settings.cheat_one_hit ? " one-hit" : console_settings.cheat_lives || console_settings.cheat_health ? "" : " none");
		length = strlen(text);
		if (length < size)
			simpsons_describe(text + length, size - length);
	}
}
