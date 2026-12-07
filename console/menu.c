/**
 *    Name:        menu.c
 *    Description: the console's menus over the attract mode's own screens: the menu under the title's logo
 *                 (ARCADE, SPLINTER WAY, OPTIONS, EXIT), Splinter Way's modes, OPTIONS over BEST 10 PLAYERS'
 *                 picture, and the turtle choice on the coin's screen
 *    Version:     0.1.0
 *    Created:     04-11-2026
 *    Modified:    04-11-2026
 *    Author:      Sebastian Toyos
 *
 *    license:BSD-3-Clause
 *    The menus hold an attract step on the screen while they are open (the title, BEST 10 PLAYERS, the coin's
 *    screen: their own set-up, as the attract mode runs them), and write over it with the game's own letters
 *    (draw.c). The menu's screen is the title's logo on its light blue (title_turtles_slide_in in the console's
 *    version: of the copyright lines "(C) KONAMI 1989" alone), with "@cheviman" under it (Sebas). The turtle choice
 *    is the coin's screen: the four turtles' pictures (draw_turtle_pictures, as the coin's screen draws them), the
 *    ones not chosen darkened over them; the game starts as the cabinet's does, the coin and the attack on that
 *    turtle's slot (console.c). The menus' music is the staff roll's song (Sebas); the turtle choice has the coin's
 *    screen's, which that screen starts itself.
 */
#include "console_internal.h"

#include "tmnt/sound_board.h"    /* (before game.h: ram.h's names are macros) */
#include "game.h"
#include "tmnt/machine.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SCREEN_WIDTH        320
#define SCREEN_HEIGHT       224
#define ITEM_COLOUR         0xFFFFFFu
#define CHOSEN_COLOUR       0xFFD840u    /* yellow */
#define HEADING_COLOUR      0x60E060u    /* the turtles' green */
#define SIGNATURE_COLOUR    0xFFFFFFu
#define MENU_Y              122          /* the menu, under the logo (where the title's copyright lines were) */
#define ITEM_STEP           12
#define LEVEL_STEP          11           /* (KONAMI CODE's page: seven lines between the logo and the copyright) */
#define KONAMI_LINES_TOP    192          /* the coin's screen's Konami logo and (C) KONAMI 1989, to its bottom */
#define SIGNATURE           "@cheviman"  /* the port's author, under the title's (C) KONAMI 1989 (Sebas) */
#define SIGNATURE_Y         210          /* under "(C) KONAMI 1989", which console.c puts at 200-207 */
#define VERSION_TEXT        "V" TMNT_VERSION    /* OPTIONS: the port's release, at the bottom right (Sebas: as
                                            outrunners-port's) */
#define VERSION_Y           212
#define VERSION_MARGIN      3            /* its right edge, to the window's */
/* WIDE's columns the window leaves out at each side: 16:9's picture 416 columns, the window's the middle 398; 16:10's
   384, the middle 358 (ports/sdl's view_width; Sebas: "en options esta mal la version", cut at the right) */
static const int wide_crops[WIDE_KINDS] = { 0, 9, 0, 13 };
#define PAGE_Y              28           /* OPTIONS' heading, and its pages' */
#define LINE_Y              52           /* and its first line */
#define LINE_STEP           13
#define LINE_LEFT           40
#define LINE_RIGHT          (SCREEN_WIDTH - 40)
/* (the menus' sounds go straight into the sound board's queue, queue_sound_command: the menus are no demo, so
   they sound whatever DEMO SOUND says) */
#define MOVE_SOUND          0xA2u        /* speech A2, the uPD7759's sample 2 (speech_02): a line moved to, a
                                            setting or the turtle changed (Sebas: not the name entry's letter, 1D,
                                            then this one and the coin's for the presentation); a line picked or a
                                            page left sounds nothing */
#define MENU_SONG           0x70u        /* the staff roll's song (staff_roll): the menus' music (Sebas), which the
                                            game plays once (the staff roll): asked for again when it ends */
#define MUSIC_RECORDS       0x0040u      /* the music's channel records in the sound board's RAM (8040-827F: its FM
                                            channels 1-7, its PCM channels; tools' sound_symbols.txt) */
#define MUSIC_RECORD_COUNT  9
#define RECORD_SIZE         0x40u
#define RECORD_SOUND        1u           /* a record's sound, 0 when free */
#define SONG_START_FRAMES   30           /* the song's command reaching the sound board, its channels taken */
#define COIN_SCREEN_SONG    0x6Fu        /* the coin's screen's, which coin_screen_draw starts: the turtle choice's */
#define TITLE_TIME          0xF0u        /* the title's wait, kept from running out (title_wait) */
#define ATTRACT_OPENING     2u           /* the attract's story (attract_opening), its first step after the presentation */
#define ATTRACT_DEMO        4u           /* a demo's play (attract_demo) */
#define ATTRACT_END         8u           /* the screen cleared and the video set back, the attract from its start again
                                            (attract_end) */
#define MENU_IDLE_FRAMES    (30 * 60)    /* the menu with nothing pressed this long (30 s): the attract mode */
#define BEST_PLAYERS_TIME   0xFFu        /* BEST 10 PLAYERS' (best_players_scroll) */
#define PICTURES_SLOTS      3u           /* draw_turtle_pictures: slots 3 to 0 */
#define PICTURE_DIMMED      72           /* of 256: the pictures of the turtles not chosen */
#define PICTURE_LEFT       20           /* the first slot's picture on the coin's screen, and the next one's */
#define PICTURE_STEP        72
#define PICTURE_TOP         56
#define PICTURE_WIDTH       64
#define PICTURE_HEIGHT      128
#define CHOICE_HEADING_Y    44
#define CHOICE_NAME_Y       188
#define CHOICE_JOIN_Y       206          /* PRESS START TO JOIN, under the pictures */
#define START_GAME_Y        62           /* MOD: START GAME, between the heading and the eight pictures */
/* MOD: with the mod's eight characters, eight pictures half their size, 38 pixels a character across, in the middle
   of what the window shows (the picture's first 6 columns left out)
   (src/system/mod_select.c, mod_choice_pictures); their short names under them, a row lower every other one, and
   the players' tags under those, two to a row */
#define EIGHT_LEFT          14
#define EIGHT_STEP          38
#define EIGHT_TOP           88
#define EIGHT_WIDTH         32
#define EIGHT_HEIGHT        64
#define EIGHT_NAME_Y        160
#define EIGHT_TAGS_Y        182
#define EIGHT_TAGS_STEP     10
#define PAUSE_Y             76           /* the pause's PAUSE, and its lines under it */
#define PAUSE_LINES_Y       108
#define PAUSE_LINE_STEP     14

/* (a device's menus: no EXIT where the system leaves games, TMNT_SYSTEM_EXIT: the Switch's HOME; no CONTROLS where its
   controls are fixed, TMNT_HANDHELD, and in VIDEO the pixels and FPS alone: its screen is the window, WIDE as it is
   (Sebas: "la version de android no tiene video, no le puedo poner filtros"). Their names then past their lists,
   never chosen) */
#ifdef TMNT_SYSTEM_EXIT
enum { MENU_ARCADE, MENU_SPLINTER_WAY, MENU_LAN, MENU_OPTIONS, MENU_ITEMS, MENU_EXIT = 100 };
#else
enum { MENU_ARCADE, MENU_SPLINTER_WAY, MENU_LAN, MENU_OPTIONS, MENU_EXIT, MENU_ITEMS };
#endif
enum { WAY_NORMAL, WAY_BOSS_RUSH, WAY_RONIN, WAY_BACK, WAY_ITEMS };
enum { LEVEL_AREA, LEVEL_LIVES, LEVEL_HEALTH, LEVEL_ORIGINAL, LEVEL_SAME, LEVEL_START, LEVEL_BACK, LEVEL_ITEMS };
#ifdef TMNT_HANDHELD
enum { OPTION_DIFFICULTY, OPTION_LIVES, OPTION_COINS, OPTION_DEMO_SOUND, OPTION_REGION, OPTION_VIDEO, OPTION_MOD,
	OPTION_VOLUME, OPTION_SOUND_TEST, OPTION_CHEATS, OPTION_BACK, OPTION_ITEMS, OPTION_CONTROLS = 100 };
enum { VIDEO_PIXELS, VIDEO_INTEGER_SCALE, VIDEO_PRESS_START, VIDEO_FPS, VIDEO_BACK, VIDEO_ITEMS, VIDEO_WINDOW = 100,
	VIDEO_FULL_SCREEN, VIDEO_WIDE, VIDEO_VSYNC };
#else
enum { OPTION_CONTROLS, OPTION_DIFFICULTY, OPTION_LIVES, OPTION_COINS, OPTION_DEMO_SOUND, OPTION_REGION, OPTION_VIDEO,
	OPTION_MOD, OPTION_VOLUME, OPTION_SOUND_TEST, OPTION_CHEATS, OPTION_BACK, OPTION_ITEMS };
enum { VIDEO_WINDOW, VIDEO_FULL_SCREEN, VIDEO_PIXELS, VIDEO_INTEGER_SCALE, VIDEO_WIDE, VIDEO_VSYNC, VIDEO_FPS,
	VIDEO_PRESS_START, VIDEO_BACK, VIDEO_ITEMS };
#endif
enum { SOUND_MUSIC, SOUND_EFFECT, SOUND_VOICE, SOUND_STOP, SOUND_BACK, SOUND_ITEMS };
enum { MOD_GAME, MOD_CROSS_ENEMIES, MOD_COLOURS, MOD_HUD, MOD_SIMPSONS_SETTINGS, MOD_SIMPSONS_VERSION, MOD_JAPANESE,
	MOD_BACK, MOD_ITEMS };    /* (MOD: OPTIONS > MOD) */
/* (MOD: OPTIONS > MOD > JAPANESE FEATURES: ALL, then each feature by its bit, MOD_SIMPSONS_JAPANESE_*, then BACK) */
enum { JAPANESE_ALL, JAPANESE_FIRST, JAPANESE_BACK = JAPANESE_FIRST + MOD_SIMPSONS_JAPANESE_COUNT, JAPANESE_ITEMS };
#define JAPANESE_SHOWN 12    /* (its lines on the page at once: the list scrolls with the cursor) */
enum { MENU_CROSSOVER = 200 };    /* (MOD: on the other game's own title, the mod's game of its stages: menu_lines) */
enum { CHEAT_LIVES, CHEAT_HEALTH, CHEAT_ONE_HIT, CHEAT_BACK, CHEAT_ITEMS };      /* (MOD: OPTIONS > CHEATS) */

#ifdef TMNT_SYSTEM_EXIT
static const char *const menu_items[MENU_ITEMS] = { "ARCADE", "SPLINTER WAY", "MULTIPLAYER", "OPTIONS" };
#else
static const char *const menu_items[MENU_ITEMS] = { "ARCADE", "SPLINTER WAY", "MULTIPLAYER", "OPTIONS", "EXIT" };
#endif
static const char *const way_items[WAY_ITEMS] = { "NORMAL", "BOSS RUSH", "RONIN", "BACK" };    /* (RONIN: modes.c) */
/* LEVEL SELECT: the areas by number (the game's 0-9 shown 1-10) and by what they are (the scenarios' names) */
#define AREAS               10
static const char *const area_names[AREAS] = { "BUILDING", "APARTMENT", "STREET", "SEWER", "PARKED CARS", "HIGHWAY",
	"SKATEBOARDS", "BUILDING SITE", "TECHNODROME", "KRANG" };
/* OPTIONS as outrunners-port's (CONTROLS, VIDEO, VOLUME, SOUND TEST, FPS: Sebas), with the DIP switches by the test
   mode's DIP SW SELECT names (test_mode_texts), but its PLAYERS, the lives a credit gives (1, 2, 3 or 5), as LIVES;
   no coins at home, so no COIN1 (Sebas): COINS, off by default, the ARCADE game with them (players' issue 17) */
#ifdef TMNT_HANDHELD
static const char *const option_items[OPTION_ITEMS] = { "DIFFICULTY", "LIVES", "COINS", "DEMO SOUND", "REGION",
	"VIDEO", "MOD", "VOLUME", "SOUND TEST", "CHEATS", "BACK" };
static const char *const video_items[VIDEO_ITEMS] = { "PIXELS", "INTEGER SCALE", "PRESS START", "FPS", "BACK" };
#else
static const char *const option_items[OPTION_ITEMS] = { "CONTROLS", "DIFFICULTY", "LIVES", "COINS", "DEMO SOUND",
	"REGION", "VIDEO", "MOD", "VOLUME", "SOUND TEST", "CHEATS", "BACK" };
static const char *const video_items[VIDEO_ITEMS] = { "WINDOW", "FULL SCREEN", "PIXELS", "INTEGER SCALE", "WIDE",
	"VSYNC", "FPS", "PRESS START", "BACK" };
#endif
#ifndef TMNT_HANDHELD
static const char *const wide_kinds[WIDE_KINDS] = { "OFF", "16:9", "20:9", "16:10" };
#endif
static const int wide_order[WIDE_KINDS] = { WIDE_OFF, WIDE_16_10, WIDE_16_9, WIDE_20_9 };    /* (VIDEO's, narrow to wide) */
static const char *const sound_items[SOUND_ITEMS] = { "MUSIC", "EFFECT", "VOICE", "STOP", "BACK" };
/* SOUND TEST's songs in the game's order, by the names tools/sound_music.py gives them (music.txt): the songs'
   commands 60-78 (74 plays 60's song again: left out) and the title music (7D) */
static const struct
{
	uint8_t command;
	const char *name;
} songs[] = {
	{ 0x7Du, "TITLE" }, { 0x63u, "AREA 0" }, { 0x68u, "AREA 1" }, { 0x67u, "AREA 2" }, { 0x65u, "AREA 3" },
	{ 0x66u, "AREA 4 AND 7" }, { 0x61u, "AREA 5" }, { 0x60u, "AREA 6" }, { 0x69u, "AREA 8" }, { 0x62u, "AREA 9" },
	{ 0x64u, "BOSS" }, { 0x6Au, "SHREDDER APPEARS" }, { 0x6Eu, "AREA EXIT" }, { 0x72u, "SHREDDER TAKES APRIL" },
	{ 0x73u, "AREA 2 AND 8 EXIT" }, { 0x75u, "AREA 7 EXIT DROP" }, { 0x6Fu, "COIN SCREEN" }, { 0x78u, "PROFILE" },
	{ 0x77u, "CONTINUE" }, { 0x6Du, "GAME OVER" }, { 0x71u, "RANKING" }, { 0x6Cu, "ENDING" }, { 0x70u, "STAFF ROLL" },
	{ 0x6Bu, "SONG 6B" }, { 0x76u, "SONG 76" },
};
#define SONGS               ((int)(sizeof(songs) / sizeof(songs[0])))
/* its effects: the FM ones (01-41) and the PCM ones (80-93), by their commands; its voices, the uPD7759's samples
   (A0-C3: speech_00 to speech_35 in the assets) */
#define FM_EFFECTS          0x41
#define PCM_EFFECT_FIRST    0x80
#define EFFECTS             (FM_EFFECTS + 0x14)
#define VOICE_FIRST         0xA0u
#define VOICES              36
#define SOUND_SILENCE       0xFFu        /* the sound program's silence */
#define TITLE_MUSIC_STOP    0x7Eu
/* the DIP switch's four (the test mode says DIFFICULT and VERY DIFFICULT: Sebas, "es hard y very hard") */
static const char *const difficulties[4] = { "EASY", "NORMAL", "HARD", "VERY HARD" };
static const char *const filters[PIXELS_KINDS] = { "SHARP", "SMOOTH", "BILINEAR", "CRT" };
static const char *const press_start_kinds[PRESS_START_KINDS] = { "BLINK", "ON", "OFF" };
/* the version byte's values, by what the title shows with them (console/PLAN.md): TEENAGE MUTANT NINJA TURTLES
   (the World and US sets'), HERO (the UK's), NINJA with its Japanese subtitle under TURTLES (the Japanese set's,
   the banner a little higher), and HERO with the subtitle (no set's) */
static const char *const regions[CONSOLE_REGIONS] = { "NINJA", "HERO", "JAPAN", "HERO JAPAN" };
static const char *const turtle_names[8] = { "LEONARDO", "MICHELANGELO", "DONATELLO", "RAPHAEL", "LISA", "BART",
	"MARGE", "HOMER" };    /* (MOD: the other game's family after the turtles, the mod's characters 4 to 7) */
static const char *const short_names[8] = { "LEO", "MIKE", "DON", "RAPH", "LISA", "BART", "MARGE", "HOMER" };

static uint8_t song;           /* the song the menus asked for, or the coin's screen started (0: none) */
static int sound_song, sound_effect, sound_voice;    /* SOUND TEST's: a song (songs[]), an effect, a voice */

/* CONTROLS: PLAYER on top, the controls in two columns (each its name, and under it the pictures of its keys and
   button, the port's), DEFAULTS and BACK side by side at the bottom; as outrunners-port's */
enum { CONTROLS_PLAYER, CONTROLS_FIRST, CONTROLS_DEFAULTS = CONTROLS_FIRST + CONTROLS, CONTROLS_BACK };
#define CONTROLS_COLUMN_ROWS  4      /* UP, DOWN, LEFT, RIGHT; then ATTACK, JUMP, SPECIAL, START */
#define CONTROLS_HEADING_Y    18
#define CONTROLS_PLAYER_Y     44
#define CONTROLS_CELL_Y       64     /* the first row of controls: their names */
#define CONTROLS_CELL_STEP    30     /* a name, its pictures under it, a gap */
#define CONTROLS_PICTURES_Y   10     /* under the name */
#define CONTROLS_BOTTOM_Y     194    /* DEFAULTS and BACK, or PRESS A KEY OR BUTTON */
#define CONTROLS_SETTLE       2      /* frames the menus take no action after a key or button is bound (it is held) */
static const int controls_column_x[2] = { 40, 176 };
static const char *const control_names[CONTROLS] = { "UP", "DOWN", "LEFT", "RIGHT", "ATTACK", "JUMP", "SPECIAL",
	"START" };
static int controls_player;        /* whose controls are shown */
static int controls_waiting = -1;  /* the control waiting for its key or button, or -1 */
static bool controls_defaults;     /* DEFAULTS picked, for the port */
static int controls_settle;        /* frames left without actions after a binding */
static int song_frames;        /* the frames since the menus asked for theirs */
static bool settings_touched;  /* OPTIONS changed a switch: onto the board when it closes */

/* ---- the attract steps the pages hold ---- */

/* 'step' of the attract mode on the screen, from its start (the region's version for the title's logo) */
static void show_step(uint8_t step)
{
	if (game_step == step)
		return;
	if (step == ATTRACT_TITLE || console_lan_playing())
		version = (uint8_t)console_settings.region;    /* (a LAN game's: the host's, as its turtle choice opens) */
	game_step = step;
	scene = 0u;
	scene_step = 0u;
	scene_substep = 0u;
	scene_subsubstep = 0u;
}

/* The title's logo in its place (TURTLES in, the copyright line printed) */
static bool logo_in(void)
{
	return game_step == ATTRACT_TITLE && scene == 1u && scene_step >= 3u;
}

static void hold_steps(void)
{
	if (logo_in())
		attract_timer = TITLE_TIME;
	if (game_step == ATTRACT_BEST_PLAYERS && scene == 1u)
		step_timer = BEST_PLAYERS_TIME;
}

/* ---- the pages ---- */

static void open_page(int page, int choice)
{
	console.page = page;
	console.choice = choice;
	console.page_frames = 0;
}

/* ---- the attract mode (players' issue 20: "have the attract mode play when you open the console version") ---- */

void console_attract_open(bool after_presentation)
{
	console.page = PAGE_ATTRACT;
	console.page_frames = 0;
	console.idle_frames = 0;
	console.attract_leaving = false;
	version = (uint8_t)console_settings.region;    /* (the story's and the title's texts by the region, as the menu's) */
	if (song)
	{
		song = 0u;
		queue_sound(0u);    /* (the menus' song stopped: the attract's steps play their own) */
	}
	if (mod_music_now() == 0x8000u)
		mod_music(0u);      /* (MOD: and the other game's title's theme) */
	if (after_presentation)
		show_step(ATTRACT_OPENING);    /* (from the menu: on from its title, no longer held there) */
}

/* A key or button in the attract mode: the menu. Over the title, the best players or the coin's screen (the menus'
   own steps) at once; over the story, a demo or the profiles, once the attract's end has cleared their screen and set
   the video back (attract_end, as between its rounds), a demo's settings put back first (end_demo) */
static void attract_leave(void)
{
	if (game_step == ATTRACT_TITLE || game_step == ATTRACT_BEST_PLAYERS || game_step == ATTRACT_COIN_SCREEN
		|| game_step == 0u)
	{
		hold_steps();    /* (the step's time kept from running out in this frame's step) */
		open_page(PAGE_MENU, 0);
		return;
	}
	if (game_step == ATTRACT_DEMO && scene != 0u)
		end_demo();
	console.attract_leaving = true;
	game_step = ATTRACT_END;
	scene = 0u;
	scene_step = 0u;
	scene_substep = 0u;
	scene_subsubstep = 0u;
}

void console_attract_frame(uint32_t pressed, const uint32_t player_pressed[CONSOLE_PLAYERS])
{
	bool touched = pressed != 0u;

	for (int player = 0; player < CONSOLE_PLAYERS; player++)
		touched |= player_pressed[player] != 0u;
	console.page_frames++;
	if (console.attract_leaving)
	{
		if (game_step == 0u)    /* (attract_end_restart: the screen cleared, the attract at its start) */
		{
			console.attract_leaving = false;
			open_page(PAGE_MENU, 0);
		}
		return;
	}
	if (touched)
		attract_leave();
}

static int step(int value, int by, int low, int high)
{
	value += by;
	return value < low ? high : (value > high ? low : value);
}

/* LEFT or RIGHT: -1, +1 or 0 */
static int change(uint32_t pressed)
{
	return (pressed & ACTION_BIT(ACTION_LEFT)) ? -1 : ((pressed & ACTION_BIT(ACTION_RIGHT)) ? 1 : 0);
}

static int free_turtle(int player, int turtle, int by);
static bool konami_code_under_way(void);    /* (MOD) */
static void switch_game(void);

static bool picked(uint32_t pressed)
{
	return (pressed & (ACTION_BIT(ACTION_ACCEPT) | ACTION_BIT(ACTION_START))) != 0;
}

#define NES_HOLD    40    /* MOD: the frames START is held on a turtle on the choice for its NES look */

bool console_choice_auto_start;    /* MOD: console.h */

/* MOD: the choice for The Simpsons itself (simpsons.c: its ARCADE, on its own title): its four characters alone,
   each its seat at its cabinet, no CPU players; the next choice's (g_simpsons_next) taken by choose_turtle */
static bool g_simpsons_choice, g_simpsons_next;

/* MOD: whether the choice can have CPU players (src/system/mod_cpu.c): not RONIN's one player, not a LAN game, not
   The Simpsons itself */
static bool cpu_players_allowed(void)
{
	return !console.ronin && !console_lan_playing() && !console_lan_in_room() && !g_simpsons_choice;
}

/* MOD: a character the choice offers (The Simpsons itself: its four, 4 to 7) */
static bool character_offered(int character)
{
	return !g_simpsons_choice || (character >= 4 && character < 8);
}

/* MOD: the menu's lines. With the other game's own title (LEFT and RIGHT) and that game itself here (its library and
   its assets), its ARCADE is that game itself (simpsons.c), and CROSSOVER after it the turtle game's ARCADE on its
   stages, the mod's game; the other lines as ever */
static bool menu_crossover(void)
{
	return console_settings.mod_game == 1 && mod_stage_choices() > 1u && mod_title() != NULL && simpsons_available();
}

static int menu_lines(void)
{
	return MENU_ITEMS + (menu_crossover() ? 1 : 0);
}

static int menu_item_at(int line)
{
	if (!menu_crossover() || line == 0)
		return line;
	return line == 1 ? MENU_CROSSOVER : line - 1;
}

static int menu_line_of(int item)
{
	if (!menu_crossover())
		return item;
	return item == MENU_CROSSOVER ? 1 : item == MENU_ARCADE ? 0 : item + 1;
}

/* The turtle choice opened by the player who picked the mode: Leonardo his first; the others come in with START */
static void choose_turtle(int mode)
{
	g_simpsons_choice = g_simpsons_next;    /* (MOD) */
	g_simpsons_next = false;
	console.mode = mode;
	console.turtle = 0;
	console.chooser = console.last_presser;
	for (int player = 0; player < CONSOLE_PLAYERS; player++)
		console.choice_picked[player] = false;
	for (int player = 0; player < CONSOLE_PLAYERS; player++)
	{
		console.choice_turtle[player] = player == console.chooser ? free_turtle(player, (int)mod_player_character[player], 1)
			: -1;    /* (MOD: the character he played last) */
		console.choice_cpu[player] = 0;
		console.choice_editing[player] = -1;
		console.choice_nes[player] = false;
		console.choice_start_frames[player] = 0;
	}
	/* (MOD: the last choice's CPU players again, on their seats, picked; the chooser's seat his own) */
	for (int seat = 0; seat < CONSOLE_PLAYERS && cpu_players_allowed(); seat++)
		if (seat != console.chooser && console_settings.cpu_level[seat])
		{
			const int character = free_turtle(seat, console_settings.cpu_character[seat], 1);

			if (character < 0)
				continue;
			console.choice_turtle[seat] = character;
			console.choice_picked[seat] = true;
			console.choice_cpu[seat] = console_settings.cpu_level[seat];
			console.choice_nes[seat] = console_settings.cpu_nes[seat] && character < 4 && mod_nes_available();
		}
	if (console.choice_turtle[console.chooser] >= 0)
		console.choice_turtle[console.chooser] = free_turtle(console.chooser, console.choice_turtle[console.chooser], 1);
	open_page(PAGE_CHOICE, 0);
}

static void menu_page(uint32_t pressed)
{
	if (change(pressed) && mod_stage_choices() > 1u && !konami_code_under_way())
	{
		switch_game();          /* (MOD: LEFT and RIGHT, the other game's title and its stages, or the turtles') */
		return;
	}
	if (!picked(pressed))
		return;
	switch (menu_item_at(console.choice))
	{
		case MENU_ARCADE:
		case MENU_CROSSOVER:
			console.level_select = false;
			console.ronin = false;
			console.boss_rush = false;
			g_simpsons_next = menu_item_at(console.choice) == MENU_ARCADE && menu_crossover();    /* (MOD) */
			if (g_simpsons_next && mod_simpsons_version() == MOD_SIMPSONS_JAPAN)
			{
				/* (MOD: The Simpsons' Japanese set: its own PLAYER SELECT, no choice before it; the player who chose
				   ARCADE at its first seat, the others coming in with START: simpsons.c) */
				int seats[CONSOLE_PLAYERS];

				g_simpsons_next = false;
				console.mode = MODE_ARCADE;
				console.chooser = console.last_presser;
				for (int player = 0; player < CONSOLE_PLAYERS; player++)
					seats[player] = player == console.last_presser ? 0 : -1;
				console.restarting = false;
				simpsons_open(SIMPSONS_SESSION_GAME, seats, console.last_presser);
				break;
			}
			choose_turtle(MODE_ARCADE);
			break;
		case MENU_SPLINTER_WAY:
			open_page(PAGE_SPLINTER_WAY, WAY_NORMAL);
			break;
		case MENU_LAN:
			open_page(PAGE_LAN, 0);
			break;
		case MENU_OPTIONS:
			open_page(PAGE_OPTIONS, 0);
			break;
		case MENU_EXIT:
			console.quit = true;
			break;
	}
}

static void way_page(uint32_t pressed)
{
	if (pressed & ACTION_BIT(ACTION_BACK))
	{
		open_page(PAGE_MENU, menu_line_of(MENU_SPLINTER_WAY));
		return;
	}
	if (!picked(pressed))
		return;
	if (console.choice == WAY_NORMAL || console.choice == WAY_RONIN || console.choice == WAY_BOSS_RUSH)
	{
		console.level_select = false;
		console.ronin = console.choice == WAY_RONIN;    /* (RONIN: one player alone, the enemies of four) */
		console.boss_rush = false;
		if (console.choice == WAY_BOSS_RUSH)
			boss_rush_start();    /* (modes.c: from area 1, each area crossed to its boss) */
		choose_turtle(MODE_SPLINTER_WAY);
	}
	else if (console.choice == WAY_BACK)
		open_page(PAGE_MENU, menu_line_of(MENU_SPLINTER_WAY));
}

/* ---- LAN (guideline 20: lan.c) ---- */

/* LAN: HOST, JOIN, NAME, BACK, over BEST 10 PLAYERS' picture as OPTIONS; what went wrong last under them. NAME:
   UP and DOWN change the letter, LEFT and RIGHT go to the one beside it, ACCEPT keeps the name, BACK leaves it as it
   was (as outrunners-port's). JOIN: the rooms found, one picked; the room: its devices, the host's START (two
   devices or more) and LEAVE */
enum { LAN_HOST, LAN_JOIN, LAN_NAME, LAN_BACK, LAN_ITEMS };
static const char *const lan_items[LAN_ITEMS] = { "HOST", "JOIN", "NAME", "BACK" };
static const char name_letters[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-";
static char name_edit[CONSOLE_NAME_LENGTH + 1];    /* NAME: the name being written */
static int name_at;
static int name_then = -1;    /* (HOST or JOIN, asked with no name yet: what NAME goes on to once kept; -1 none) */
static int lan_blink;

void console_open_lan_page(void)
{
	open_page(PAGE_LAN, LAN_HOST);
}

static const char *own_name(void)
{
	return console_settings.name[0] ? console_settings.name : CONSOLE_DEFAULT_NAME;
}

/* HOST: a room of its own; JOIN: the rooms looked for */
static void host_or_join(int item)
{
	if (item == LAN_HOST)
	{
		if (console_lan_host())
			open_page(PAGE_LAN_ROOM, 0);
		else
			open_page(PAGE_LAN, LAN_HOST);
		return;
	}
	console_lan_search();
	open_page(console_lan_searching() ? PAGE_LAN_ROOMS : PAGE_LAN, console_lan_searching() ? 0 : LAN_JOIN);
}

/* NAME, its letters the name kept (blank when none yet), 'then' HOST or JOIN once kept (-1: the LAN page) */
static void open_name(int then)
{
	snprintf(name_edit, sizeof(name_edit), "%-*s", CONSOLE_NAME_LENGTH, console_settings.name);
	name_at = 0;
	name_then = then;
	open_page(PAGE_LAN_NAME, 0);
}

static void lan_page(uint32_t pressed)
{
	if (pressed & (ACTION_BIT(ACTION_UP) | ACTION_BIT(ACTION_DOWN) | ACTION_BIT(ACTION_ACCEPT) | ACTION_BIT(ACTION_START)))
		console_lan_problem_seen();
	if ((pressed & ACTION_BIT(ACTION_BACK)) || (picked(pressed) && console.choice == LAN_BACK))
	{
		console_lan_leave();
		open_page(PAGE_MENU, menu_line_of(MENU_LAN));
		return;
	}
	if (!picked(pressed))
		return;
	switch (console.choice)
	{
		case LAN_HOST:
		case LAN_JOIN:
			if (!console_settings.name[0])
				open_name(console.choice);    /* (the player's name first, the one the room shows: Sebas, "que
				                                 pueda poner nombre el usuario que se conecta") */
			else
				host_or_join(console.choice);
			break;
		case LAN_NAME:
			open_name(-1);
			break;
		default:
			break;
	}
}

static int letter_of(char letter)
{
	for (int index = 0; name_letters[index]; index++)
		if (name_letters[index] == letter)
			return index;
	return 0;
}

static void lan_name_page(uint32_t pressed)
{
	const int letters = (int)sizeof(name_letters) - 1;

	if (pressed & ACTION_BIT(ACTION_BACK))
	{
		open_page(PAGE_LAN, name_then >= 0 ? name_then : LAN_NAME);
		name_then = -1;
		return;
	}
	if (picked(pressed))
	{
		const int then = name_then;
		int length = CONSOLE_NAME_LENGTH;

		while (length > 0 && name_edit[length - 1] == ' ')
			length--;
		if (length > 0 || !console_settings.name[0])
		{
			/* (none written: PLAYER, not asked again) */
			snprintf(console_settings.name, sizeof(console_settings.name), "%.*s", length ? length : (int)strlen(CONSOLE_DEFAULT_NAME),
				length ? name_edit : CONSOLE_DEFAULT_NAME);
			console_settings.changed = true;    /* (the port keeps it) */
			console_lan_name_changed();
		}
		name_then = -1;
		if (then >= 0)
			host_or_join(then);
		else
			open_page(PAGE_LAN, LAN_NAME);
		return;
	}
	if (pressed & (ACTION_BIT(ACTION_UP) | ACTION_BIT(ACTION_DOWN)))
		name_edit[name_at] = name_letters[step(letter_of(name_edit[name_at]),
			(pressed & ACTION_BIT(ACTION_UP)) ? 1 : -1, 0, letters - 1)];
	name_at = step(name_at, change(pressed), 0, CONSOLE_NAME_LENGTH - 1);
}

static void lan_rooms_page(uint32_t pressed)
{
	const int rooms = console_lan_room_count();

	if (!console_lan_searching())
	{
		open_page(PAGE_LAN, LAN_JOIN);
		return;
	}
	if (console.choice > rooms)
		console.choice = rooms;    /* (a room forgotten: BACK where it was) */
	if ((pressed & ACTION_BIT(ACTION_BACK)) || (picked(pressed) && console.choice >= rooms))
	{
		console_lan_leave();
		open_page(PAGE_LAN, LAN_JOIN);
		return;
	}
	if (picked(pressed) && console_lan_join(console.choice))
		open_page(PAGE_LAN_ROOM, 0);
}

static void lan_room_page(uint32_t pressed)
{
	const bool host = console_lan_hosting();

	if (console_lan_reset_wanted())
		return;    /* (its game started: the board reset at this frame's end) */
	if (!console_lan_in_room())
	{
		open_page(PAGE_LAN, 0);
		return;
	}
	if ((pressed & ACTION_BIT(ACTION_BACK)) || (picked(pressed) && console.choice == (host ? 1 : 0)))
	{
		console_lan_leave();
		open_page(PAGE_LAN, 0);
		return;
	}
	if (picked(pressed) && host && console.choice == 0 && console_lan_can_start())
		console_lan_start();
}

/* The Konami code on the menu (guideline 8: Sebas, "agreguemos el konami code"): up, up, down, down, left, right,
   left, right, B, A (B the jump, BACK, and A the attack, ACCEPT: the cabinet's two buttons as a pad has them), from
   any player's keys or game controller, opens its level select with the coin's sound; the menu has no line of it.
   Its ups and downs move the menu's line there and back, its A picks nothing. The last presses kept, one a frame */
#define CODE_SOUND          0x86u        /* the coin's sound (PCM effect 86), as the presentation's */
#define CODE_LENGTH         10
static const uint8_t konami_code[CODE_LENGTH] = { ACTION_UP, ACTION_UP, ACTION_DOWN, ACTION_DOWN, ACTION_LEFT,
	ACTION_RIGHT, ACTION_LEFT, ACTION_RIGHT, ACTION_BACK, ACTION_ACCEPT };
static uint8_t code_pressed[CODE_LENGTH] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
	/* (the last presses, the newest last; 0xFF none, or several at once) */
static int code_choice;    /* (the menu's line it was entered on: back there from the level select) */

static void forget_code(void)
{
	memset(code_pressed, 0xFF, sizeof(code_pressed));
}

static bool konami_code_entered(uint32_t pressed)
{
	const uint32_t code_keys = ACTION_BIT(ACTION_UP) | ACTION_BIT(ACTION_DOWN) | ACTION_BIT(ACTION_LEFT)
		| ACTION_BIT(ACTION_RIGHT) | ACTION_BIT(ACTION_BACK) | ACTION_BIT(ACTION_ACCEPT) | ACTION_BIT(ACTION_START);
	uint8_t action = 0xFFu;

	pressed &= code_keys;
	if (!pressed)
		return false;
	for (int bit = 0; bit < ACTIONS; bit++)
		if (pressed == ACTION_BIT(bit))
			action = (uint8_t)bit;
	memmove(code_pressed, code_pressed + 1, CODE_LENGTH - 1);
	code_pressed[CODE_LENGTH - 1] = action;
	if (memcmp(code_pressed, konami_code, CODE_LENGTH) != 0)
		return false;
	forget_code();
	return true;
}

/* MOD: the code under way: its first presses, past its UP UP DOWN DOWN, the last ones pressed (its LEFT and RIGHT
   then switch no game on the title) */
static bool konami_code_under_way(void)
{
	for (int count = 5; count < CODE_LENGTH; count++)
		if (memcmp(code_pressed + CODE_LENGTH - count, konami_code, (size_t)count) == 0)
			return true;
	return false;
}

/* MOD: the title the menu shows: the turtle game's, or the other game's (OPTIONS > MOD > GAME, which LEFT and RIGHT
   switch on the menu's page): its title screen, from runtime/src/mod_title.c, with its theme */
static bool simpsons_title(void)
{
	return console_settings.mod_game == 1 && mod_stage_choices() > 1u && mod_title() != NULL
		&& (console.page == PAGE_MENU || console.page == PAGE_SPLINTER_WAY || console.page == PAGE_LEVEL_SELECT);
}

static void switch_game(void)
{
	console_settings.mod_game = (console_settings.mod_game + 1) % (int)mod_stage_choices();
	console_settings.changed = true;
	console_mod_settings();
}

/* The Konami code's level select: LEFT and RIGHT choose the area, the lives and the health, START or attack on START
   opens the turtle choice; Splinter Way's game (5 lives a coin, 3 continues), started in that area, its lives kept
   up when they are infinite, its turtles' health full when it is */
static void level_select_page(uint32_t pressed)
{
	const int by = change(pressed) ? change(pressed) : (picked(pressed) ? 1 : 0);

	if ((pressed & ACTION_BIT(ACTION_BACK)) || (picked(pressed) && console.choice == LEVEL_BACK))
	{
		open_page(PAGE_MENU, code_choice);
		return;
	}
	if (picked(pressed) && console.choice == LEVEL_START)
	{
		console.level_select = true;
		console.ronin = false;
		console.boss_rush = false;
		choose_turtle(MODE_SPLINTER_WAY);
		return;
	}
	if (!by)
		return;
	if (console.choice == LEVEL_AREA)
		console.level_area = step(console.level_area, by, 0, AREAS - 1);
	else if (console.choice == LEVEL_LIVES)
		console.infinite_lives = !console.infinite_lives;
	else if (console.choice == LEVEL_HEALTH)
		console.infinite_health = !console.infinite_health;    /* (no turtle takes damage: console.c) */
	else if (console.choice == LEVEL_ORIGINAL)
		console.original_turtles = !console.original_turtles;    /* (guideline 18: tried here meanwhile) */
	else if (console.choice == LEVEL_SAME)
		console.same_turtle = !console.same_turtle;
}

/* The DIP switches as OPTIONS shows them (active low on the board) */
static int lives_setting(void)
{
	return ~console_settings.dsw[1] & 3;
}

static int difficulty_switch(void)
{
	return (~console_settings.dsw[1] & 0x60) >> 5;
}

static bool demo_sound_on(void)
{
	return (console_settings.dsw[1] & 0x80) == 0;
}

static void set_bits(uint8_t *bank, uint8_t mask, int shift, int value)
{
	*bank = (uint8_t)((*bank & ~mask) | ((~value << shift) & mask));
}

static void options_page(uint32_t pressed)
{
	const int by = change(pressed) ? change(pressed) : (picked(pressed) ? 1 : 0);    /* (ACCEPT: the next value) */
	console_settings_t *settings = &console_settings;

	if ((pressed & ACTION_BIT(ACTION_BACK)) || (picked(pressed) && console.choice == OPTION_BACK))
	{
		if (settings_touched)
			console_apply_dip_switches();
		settings_touched = false;
		settings->changed = true;    /* (the port keeps them) */
		open_page(PAGE_MENU, menu_line_of(MENU_OPTIONS));
		return;
	}
	if (picked(pressed))
		switch (console.choice)
		{
			case OPTION_CONTROLS:
				open_page(PAGE_CONTROLS, 0);
				return;
			case OPTION_VIDEO:
				open_page(PAGE_VIDEO, 0);
				return;
			case OPTION_MOD:
				open_page(PAGE_MOD, 0);
				return;
			case OPTION_CHEATS:
				open_page(PAGE_CHEATS, 0);
				return;
			case OPTION_SOUND_TEST:
				open_page(PAGE_SOUND_TEST, 0);
				return;
			default:
				break;
		}
	if (!by)
		return;
	switch (console.choice)
	{
		case OPTION_DIFFICULTY:
			set_bits(&settings->dsw[1], 0x60, 5, step(difficulty_switch(), by, 0, 3));
			settings_touched = true;
			break;
		case OPTION_LIVES:
			set_bits(&settings->dsw[1], 0x03, 0, step(lives_setting(), by, 0, 3));
			settings_touched = true;
			break;
		case OPTION_COINS:
			settings->coins = !settings->coins;
			settings->changed = true;
			break;
		case OPTION_DEMO_SOUND:
			settings->dsw[1] ^= 0x80;
			settings_touched = true;
			break;
		case OPTION_REGION:
			settings->region = step(settings->region, by, 0, CONSOLE_REGIONS - 1);
			break;
		case OPTION_VOLUME:
			settings->volume = step(settings->volume, by, 0, 10);
			settings->changed = true;
			break;
		default:
			break;
	}
}

/* VIDEO: the window's size (1 to 6 times the picture), full screen, the pixels, WIDE, VSYNC, FPS (a device's: the
   pixels and FPS, its screen's refresh the system's); the port applies them */
static void video_page(uint32_t pressed)
{
	const int by = change(pressed) ? change(pressed) : (picked(pressed) ? 1 : 0);
	console_settings_t *settings = &console_settings;

	if ((pressed & ACTION_BIT(ACTION_BACK)) || (picked(pressed) && console.choice == VIDEO_BACK))
	{
		open_page(PAGE_OPTIONS, OPTION_VIDEO);
		return;
	}
	if (!by)
		return;
	switch (console.choice)
	{
		case VIDEO_WINDOW:
			settings->window_scale = step(settings->window_scale, by, 1, 6);
			break;
		case VIDEO_FULL_SCREEN:
			settings->full_screen = !settings->full_screen;
			break;
		case VIDEO_PIXELS:
			settings->pixels = step(settings->pixels, by, 0, PIXELS_KINDS - 1);
			break;
		case VIDEO_INTEGER_SCALE:
			settings->integer_scale = !settings->integer_scale;
			break;
		case VIDEO_PRESS_START:
			settings->press_start = step(settings->press_start, by, 0, PRESS_START_KINDS - 1);
			break;
		case VIDEO_WIDE:
		{
			int place = 0;

			while (place < WIDE_KINDS - 1 && wide_order[place] != settings->wide)
				place++;
			settings->wide = wide_order[step(place, by, 0, WIDE_KINDS - 1)];
			break;
		}
		case VIDEO_VSYNC:
			settings->vsync = !settings->vsync;
			break;
		case VIDEO_FPS:
			settings->fps = !settings->fps;
			break;
		default:
			return;
	}
	settings->changed = true;
}

/* MOD: OPTIONS > MOD: the game the games start on (the turtles' stages, or the other game's, from its first, when its
   data is there: all of them, then the turtles'), the cross-game enemies, and eight players' boxes in WIDE (FULL: one
   row across the window, each box with its character's icon; MINIMAL: the compact row of eight, as in 4:3 always);
   onto the game at once (console_mod_settings, console_wide_frame), kept by the port */
static const char *const mod_items[MOD_ITEMS] = { "GAME", "CROSS-GAME ENEMIES", "COLORS", "HUD", "SIMPSONS SETTINGS",
	"SIMPSONS VERSION", "JAPANESE FEATURES", "BACK" };
/* (The Simpsons itself: its World set, MAME's simpsons, or its Japanese set, simpsons2pj, when its library and its
   assets are there: simpsons.c. Its settings are the chosen set's) */
static const char *const simpsons_versions[MOD_SIMPSONS_VERSIONS] = { "WORLD", "JAPAN" };
static const char *const mod_games[2] = { "TURTLES", "SIMPSONS" };
/* (the other game's name in its own font: mod_overlay) */
static const char *const mod_game_titles[2] = { NULL, "SIMPSONS" };

static void mod_page(uint32_t pressed)
{
	const int by = change(pressed) ? change(pressed) : (picked(pressed) ? 1 : 0);
	console_settings_t *settings = &console_settings;

	if ((pressed & ACTION_BIT(ACTION_BACK)) || (picked(pressed) && console.choice == MOD_BACK))
	{
		open_page(PAGE_OPTIONS, OPTION_MOD);
		return;
	}
	if (picked(pressed) && console.choice == MOD_SIMPSONS_SETTINGS)
	{
		if (simpsons_available())    /* (its own test mode: simpsons.c) */
			simpsons_open(SIMPSONS_SESSION_SETTINGS, NULL, console.last_presser);
		return;
	}
	if (picked(pressed) && console.choice == MOD_JAPANESE)
	{
		open_page(PAGE_JAPANESE, JAPANESE_ALL);
		return;
	}
	if (!by)
		return;
	switch (console.choice)
	{
		case MOD_GAME:
			settings->mod_game = (settings->mod_game + by + (int)mod_stage_choices()) % (int)mod_stage_choices();
			break;
		case MOD_CROSS_ENEMIES:
			settings->cross_enemies = !settings->cross_enemies;
			break;
		case MOD_COLOURS:
			settings->show_colours = !settings->show_colours;
			break;
		case MOD_HUD:
			settings->minimal_hud = !settings->minimal_hud;
			break;
		case MOD_SIMPSONS_VERSION:
			settings->simpsons_version = settings->simpsons_version == MOD_SIMPSONS_JAPAN
				|| !mod_simpsons_available_version(MOD_SIMPSONS_JAPAN) ? MOD_SIMPSONS_WORLD : MOD_SIMPSONS_JAPAN;
			break;
		default:
			return;
	}
	settings->changed = true;
	console_mod_settings();
}

/* MOD: OPTIONS > CHEATS, each ON or OFF, kept in tmnt.ini, in any game but a LAN game's (console.c's cheats_frame):
   LIVES INFINITE, HEALTH INFINITE (as the level select's, there for its games alone) and ONE-HIT KILLS */
static const char *const cheat_items[CHEAT_ITEMS] = { "LIVES INFINITE", "HEALTH INFINITE", "ONE-HIT KILLS", "BACK" };

static void cheats_page(uint32_t pressed)
{
	const int by = change(pressed) ? change(pressed) : (picked(pressed) ? 1 : 0);
	console_settings_t *settings = &console_settings;

	if ((pressed & ACTION_BIT(ACTION_BACK)) || (picked(pressed) && console.choice == CHEAT_BACK))
	{
		open_page(PAGE_OPTIONS, OPTION_CHEATS);
		return;
	}
	if (!by)
		return;
	switch (console.choice)
	{
		case CHEAT_LIVES:
			settings->cheat_lives = !settings->cheat_lives;
			break;
		case CHEAT_HEALTH:
			settings->cheat_health = !settings->cheat_health;
			break;
		case CHEAT_ONE_HIT:
			settings->cheat_one_hit = !settings->cheat_one_hit;
			break;
		default:
			return;
	}
	settings->changed = true;
}

/* MOD: OPTIONS > MOD > JAPANESE FEATURES, each ON or OFF, kept in tmnt.ini: the Japanese Simpsons' (MAME's simpsons2pj)
   features the World set takes (runtime/src/mod_simpsons_game.c, its decompilation's game/japanese.h), from its next
   game on. ALL turns every one on, or off when they all are. They read that set's own data, so they need its assets
   (mod_simpsons_japanese_features_available); CHARACTER CHOICE alone is the console's, and needs nothing */
static const char *const japanese_items[JAPANESE_ITEMS] = { "ALL", "SCORES", "LIFE REFILL", "LIFE BONUS", "BONUS GAMES",
	"LIFE OVER FULL", "FOOD BY BUTTON", "FOOD VALUES", "PLAYER MOVES", "WEAPONS IN THE AIR", "WEAPON DAMAGE",
	"HAT THROWERS", "ENEMIES", "BOSSES", "ITEM BOXES", "ATOMIC BOMBS", "STRONGBOX", "OBSTACLES", "SMITHERS FRUIT",
	"CHARACTER CHOICE", "ENDING CAST", "GAME ENDS", "BACK" };
/* (each line's feature, MOD_SIMPSONS_JAPANESE_*'s bit: the later bits beside their kin, FOOD VALUES and PLAYER MOVES
   after FOOD BY BUTTON, ENEMIES after HAT THROWERS, GAME ENDS last) */
static const uint8_t japanese_bits[MOD_SIMPSONS_JAPANESE_COUNT] = { 0, 1, 2, 3, 4, 5, 18, 19, 6, 7, 8, 17, 9, 10, 11, 12,
	13, 14, 15, 16, 20 };
static int japanese_top;    /* (the first line shown) */

/* the features a switch can turn on: all of them with the Japanese set's assets there, else CHARACTER CHOICE alone */
static uint32_t japanese_possible(void)
{
	return mod_simpsons_japanese_features_available() ? MOD_SIMPSONS_JAPANESE_ALL
		: (uint32_t)MOD_SIMPSONS_JAPANESE_CHARACTER_CHOICE;
}

static void japanese_page(uint32_t pressed)
{
	const int by = change(pressed) ? change(pressed) : (picked(pressed) ? 1 : 0);
	const uint32_t possible = japanese_possible();
	console_settings_t *settings = &console_settings;

	if ((pressed & ACTION_BIT(ACTION_BACK)) || (picked(pressed) && console.choice == JAPANESE_BACK))
	{
		open_page(PAGE_MOD, MOD_JAPANESE);
		return;
	}
	if (!by)
		return;
	if (console.choice == JAPANESE_ALL)
		settings->simpsons_japanese = (settings->simpsons_japanese & possible) == possible ? 0u : possible;
	else if (console.choice < JAPANESE_BACK && (possible & (1u << japanese_bits[console.choice - JAPANESE_FIRST])))
		settings->simpsons_japanese ^= 1u << japanese_bits[console.choice - JAPANESE_FIRST];
	else
		return;
	settings->changed = true;
}

/* SOUND TEST: LEFT and RIGHT choose a song, an effect or a voice, ACCEPT plays it (a song after silence); STOP
   silences it all; leaving it, the menus' song again if another sounded */
static void sound_test_options_page(uint32_t pressed)
{
	const int by = change(pressed);

	if ((pressed & ACTION_BIT(ACTION_BACK)) || (picked(pressed) && console.choice == SOUND_BACK))
	{
		if (song == 0u)
		{
			queue_sound_command(TITLE_MUSIC_STOP);
			queue_sound_command(SOUND_SILENCE);
		}
		open_page(PAGE_OPTIONS, OPTION_SOUND_TEST);
		return;
	}
	switch (console.choice)
	{
		case SOUND_MUSIC:
			sound_song = step(sound_song, by, 0, SONGS - 1);
			if (picked(pressed))
			{
				queue_sound_command(TITLE_MUSIC_STOP);
				queue_sound_command(SOUND_SILENCE);
				queue_sound_command(songs[sound_song].command);
				song = 0u;
			}
			break;
		case SOUND_EFFECT:
			sound_effect = step(sound_effect, by, 0, EFFECTS - 1);
			if (picked(pressed))
				queue_sound_command((uint8_t)(sound_effect < FM_EFFECTS ? 1 + sound_effect
					: PCM_EFFECT_FIRST + sound_effect - FM_EFFECTS));
			break;
		case SOUND_VOICE:
			sound_voice = step(sound_voice, by, 0, VOICES - 1);
			if (picked(pressed))
				queue_sound_command((uint8_t)(VOICE_FIRST + sound_voice));
			break;
		case SOUND_STOP:
			if (picked(pressed))
			{
				queue_sound_command(TITLE_MUSIC_STOP);
				queue_sound_command(SOUND_SILENCE);
				song = 0u;
			}
			break;
		default:
			break;
	}
}

/* ---- CONTROLS ---- */

static void control_place(int control, int *x, int *y)
{
	*x = controls_column_x[control / CONTROLS_COLUMN_ROWS];
	*y = CONTROLS_CELL_Y + (control % CONTROLS_COLUMN_ROWS) * CONTROLS_CELL_STEP;
}

/* The arrows on the grid: up and down within a column (to PLAYER above it, to DEFAULTS or BACK under it), left and
   right across the columns (on PLAYER: the player) */
static void controls_move(uint32_t pressed)
{
	const int choice = console.choice;
	const int control = choice - CONTROLS_FIRST;
	const bool on_control = choice >= CONTROLS_FIRST && choice < CONTROLS_DEFAULTS;
	const int column = on_control ? control / CONTROLS_COLUMN_ROWS : (choice == CONTROLS_BACK ? 1 : 0);
	const int column_last = column ? CONTROLS - 1 : CONTROLS_COLUMN_ROWS - 1;

	if (pressed & ACTION_BIT(ACTION_UP))
	{
		if (choice == CONTROLS_DEFAULTS || choice == CONTROLS_BACK)
			console.choice = CONTROLS_FIRST + column_last;
		else if (on_control && control % CONTROLS_COLUMN_ROWS != 0)
			console.choice = choice - 1;
		else if (on_control)
			console.choice = CONTROLS_PLAYER;
		else
			console.choice = CONTROLS_DEFAULTS;    /* (from PLAYER round to the bottom) */
	}
	else if (pressed & ACTION_BIT(ACTION_DOWN))
	{
		if (choice == CONTROLS_PLAYER)
			console.choice = CONTROLS_FIRST;
		else if (on_control && control != column_last)
			console.choice = choice + 1;
		else if (on_control)
			console.choice = column ? CONTROLS_BACK : CONTROLS_DEFAULTS;
		else
			console.choice = CONTROLS_PLAYER;
	}
	else if (change(pressed))
	{
		if (choice == CONTROLS_PLAYER)
			controls_player = step(controls_player, change(pressed), 0, CONTROL_PLAYERS - 1);
		else if (on_control)
		{
			const int row = control % CONTROLS_COLUMN_ROWS;
			const int other = column ? row : CONTROLS_COLUMN_ROWS + row;

			console.choice = CONTROLS_FIRST + (other > CONTROLS - 1 ? CONTROLS - 1 : other);
		}
		else
			console.choice = choice == CONTROLS_DEFAULTS ? CONTROLS_BACK : CONTROLS_DEFAULTS;
	}
}

static void controls_page(uint32_t pressed)
{
	if (controls_waiting >= 0)
		return;    /* (the port takes the next key or button: console_controls_bound) */
	if (controls_settle > 0)
	{
		controls_settle--;
		return;
	}
	if ((pressed & ACTION_BIT(ACTION_BACK)) || (picked(pressed) && console.choice == CONTROLS_BACK))
	{
		open_page(PAGE_OPTIONS, OPTION_CONTROLS);
		return;
	}
	controls_move(pressed);
	if (!picked(pressed))
		return;
	if (console.choice >= CONTROLS_FIRST && console.choice < CONTROLS_DEFAULTS)
		controls_waiting = console.choice - CONTROLS_FIRST;
	else if (console.choice == CONTROLS_DEFAULTS)
		controls_defaults = true;
}

bool console_controls_place(int control, int *x, int *y)
{
	if (console.page != PAGE_CONTROLS || game_state != GAME_STATE_ATTRACT || controls_waiting >= 0 || control < 0
		|| control >= CONTROLS)
		return false;
	control_place(control, x, y);
	*y += CONTROLS_PICTURES_Y;
	return true;
}

int console_controls_player(void)
{
	return controls_player;
}

int console_controls_waiting(void)
{
	return console.page == PAGE_CONTROLS ? controls_waiting : -1;
}

void console_controls_bound(void)
{
	controls_waiting = -1;
	controls_settle = CONTROLS_SETTLE;
}

bool console_controls_defaults(void)
{
	const bool chosen = controls_defaults;

	controls_defaults = false;
	return chosen;
}

/* MOD: the characters to choose from (the mod's eight, or the four turtles without the other game's), and where
   each one's picture is on the coin's screen */
static int characters(void)
{
	return mod_character_count();
}

static bool eight_characters(void)
{
	return characters() > 4;
}

static int character_x(int character)
{
	return eight_characters() ? EIGHT_LEFT + character * EIGHT_STEP : PICTURE_LEFT + character * PICTURE_STEP;
}

static int character_top(void)
{
	return eight_characters() ? EIGHT_TOP : PICTURE_TOP;
}

static int character_width(void)
{
	return eight_characters() ? EIGHT_WIDTH : PICTURE_WIDTH;
}

static int character_height(void)
{
	return eight_characters() ? EIGHT_HEIGHT : PICTURE_HEIGHT;
}

/* The coin's screen's pictures: the four turtles' while they are chosen (those no player is on darkened over them,
   choice_overlay), then the picked ones' */
static void draw_pictures(void)
{
	uint32_t shown = 0;

	if (game_step != ATTRACT_COIN_SCREEN || scene != 1u || scene_step < 4u)
		return;
	for (int player = 0; player < CONSOLE_PLAYERS; player++)
		if (console.choice_turtle[player] >= 0 && console.choice_picked[player])
			shown |= 1u << console.choice_turtle[player];
	if (eight_characters())
	{
		mod_choice_pictures(console.page == PAGE_CHOICE ? (g_simpsons_choice ? 0xF0u : 0xFFu) : shown, EIGHT_LEFT + EIGHT_WIDTH / 2, EIGHT_STEP,
			EIGHT_TOP + EIGHT_HEIGHT / 2);    /* MOD */
		return;
	}
	mod_pictures_plain(true);    /* (MOD: the turtles' own pictures, a turtle's each, whatever the seats play) */
	draw_turtle_pictures(PICTURES_SLOTS, console.page == PAGE_CHOICE ? 0xFu : shown);
	mod_pictures_plain(false);
}

/* A turtle (MOD: a character) no other player has picked: 'turtle', or the next one in the direction 'by' (+1, -1);
   -1 for none */
static int free_turtle(int player, int turtle, int by)
{
	const int count = characters();

	turtle = ((turtle % count) + count) % count;
	for (int tries = 0; tries < count; tries++, turtle = (turtle + by + count) % count)
	{
		bool taken = !character_offered(turtle);    /* (MOD) */

		for (int other = 0; other < CONSOLE_PLAYERS; other++)
			taken = taken || (other != player && console.choice_picked[other] && console.choice_turtle[other] == turtle);
		if (!taken)
			return turtle;
	}
	return -1;
}

/* Every player who picked a turtle on its slot, with its coin and attack: the game starts (MOD: each player on his
   own seat, the mod's, with the character he picked) */
static void start_chosen_game(void)
{
	if (g_simpsons_choice)
	{
		/* (MOD: The Simpsons itself, each player at the seat of the character he picked: simpsons.c) */
		int seats[CONSOLE_PLAYERS];

		for (int player = 0; player < CONSOLE_PLAYERS; player++)
			seats[player] = console.choice_turtle[player] >= 0 && console.choice_picked[player]
				? simpsons_seat_of_character(console.choice_turtle[player]) : -1;
		console.restarting = false;
		simpsons_open(SIMPSONS_SESSION_GAME, seats, console.chooser);
		return;
	}
	console.restarting = false;
	console_set_mode_lives(console.mode);
	console_mod_settings();    /* MOD */
	for (int player = 0; player < CONSOLE_PLAYERS; player++)
	{
		console_slot_of[player] = -1;
		console_coins_put[player] = 0;
	}
	mod_cpu_set_return(console_cpu_may_return);    /* (MOD: a CPU player's continues, as a START's) */
	for (int seat = 0; seat < CONSOLE_PLAYERS; seat++)
	{
		mod_cpu_set((unsigned)seat, 0u);    /* (MOD: the seats a player's, but those the choice gives the game) */
		mod_set_player_nes((unsigned)seat, 0);    /* (MOD: and their turtles' own look, but the NES picks') */
	}
	for (int player = 0; player < CONSOLE_PLAYERS; player++)
		if (console.choice_turtle[player] >= 0 && console.choice_picked[player])
		{
			const int slot = console.ronin ? 0 : player;    /* (RONIN: its one player on the first seat, its box) */

			mod_set_player_character((unsigned)slot, (unsigned)console.choice_turtle[player]);
			mod_set_player_nes((unsigned)slot, console.choice_nes[player] && console.choice_turtle[player] < 4);
			console_slot_of[player] = slot;
			if (console.choice_cpu[player] && cpu_players_allowed())
				mod_cpu_set((unsigned)slot, (unsigned)console.choice_cpu[player]);    /* (MOD: the game brings it in) */
			else
				console_join(slot);
		}
	if (cpu_players_allowed())    /* (MOD: the CPU players kept for the next choice) */
		for (int seat = 0; seat < CONSOLE_PLAYERS && seat < 8; seat++)
		{
			const uint8_t level = (uint8_t)(console.choice_picked[seat] ? console.choice_cpu[seat] : 0);
			const uint8_t character = (uint8_t)(level ? console.choice_turtle[seat] : console_settings.cpu_character[seat]);
			const bool nes = level ? console.choice_nes[seat] : console_settings.cpu_nes[seat];

			if (console_settings.cpu_level[seat] != level || console_settings.cpu_character[seat] != character
				|| console_settings.cpu_nes[seat] != nes)
			{
				console_settings.cpu_level[seat] = level;
				console_settings.cpu_character[seat] = character;
				console_settings.cpu_nes[seat] = nes;
				console_settings.changed = true;
			}
		}
	console.level_pending = console.level_select || console.boss_rush;    /* (its area, once the game has started) */
	console_same_turtle = console.level_select && console.same_turtle && console.choice_turtle[console.chooser] >= 0
		&& console.choice_turtle[console.chooser] < 4 ? console.choice_turtle[console.chooser] : -1;    /* (everyone the
		turtle the first player picked; MOD: not with one of the other game's) */
	open_page(PAGE_STARTING, 0);
}

/* The turtle choice for each player (guideline 5): the one who opened it is in, and any other comes in with START or
   attack, on a turtle none has picked; LEFT and RIGHT move among those, attack or START picks (a turtle one picks
   is none other's), jump takes back the pick, or leaves (the one who opened it: back to the menu). The game starts
   when every player in has picked; the pause's RESTART picks again at once what each picked */
/* MOD: CPU players on the choice (src/system/mod_cpu.c). A player not yet picked presses DOWN: a CPU player on the
   first free seat, on a character none has picked, at the level the last one was given; he sets it up: LEFT and
   RIGHT its character, UP and DOWN its level (1 to 8), attack or START picks it, jump takes it away. UP (not
   setting one up) sets up again the last CPU player picked. The one who opened the choice, not picked, takes the CPU
   players on it away with jump, the last first (the last choice's come back on the next), before jump takes him back
   to the menu. A CPU player's seat's own START or attack brings its player in, the CPU player moved to a free seat (with none,
   taken over). The game starts on START GAME, a picked player's START or attack, once every one in has picked, a
   player among them (console_choice_auto_start: at once, as it was); a picked player still adds and sets up CPU
   players with DOWN and UP. */

/* MOD: whether START GAME starts the game: every one in has picked, a player among them */
static bool choice_ready(void)
{
	int in = 0, picked_count = 0, players = 0;

	for (int player = 0; player < CONSOLE_PLAYERS; player++)
	{
		in += console.choice_turtle[player] >= 0;
		picked_count += console.choice_turtle[player] >= 0 && console.choice_picked[player];
		players += console.choice_turtle[player] >= 0 && !console.choice_cpu[player];
	}
	return in > 0 && picked_count == in && players > 0;
}

/* whether a player is setting up a seat's CPU player */
static bool cpu_edited(int seat)
{
	for (int player = 0; player < CONSOLE_PLAYERS; player++)
		if (console.choice_editing[player] == seat)
			return true;
	return false;
}

/* the last CPU player picked that no one is setting up (-1: none): UP sets it up again, the jump of the one who
   opened the choice takes it away */
static int last_cpu(void)
{
	for (int seat = CONSOLE_PLAYERS - 1; seat >= 0; seat--)
		if (console.choice_turtle[seat] >= 0 && console.choice_cpu[seat] && console.choice_picked[seat] && !cpu_edited(seat))
			return seat;
	return -1;
}

/* a CPU player taken away: its seat free, and the next choice without it */
static void take_cpu_away(int seat)
{
	console.choice_turtle[seat] = -1;
	console.choice_cpu[seat] = 0;
	console.choice_picked[seat] = false;
	console.choice_nes[seat] = false;
	if (seat < 8 && console_settings.cpu_level[seat])
	{
		console_settings.cpu_level[seat] = 0;
		console_settings.changed = true;
	}
}

/* DOWN: a CPU player on the first free seat, the player setting it up */
static bool add_cpu(int player)
{
	for (int seat = 0; seat < CONSOLE_PLAYERS; seat++)
		if (console.choice_turtle[seat] < 0)
		{
			const int character = free_turtle(seat, console.choice_turtle[player] + 1, 1);
			const int level = console_settings.cpu_last_level;

			if (character < 0)
				return false;
			console.choice_turtle[seat] = character;
			console.choice_picked[seat] = false;
			console.choice_cpu[seat] = level < 1 ? 1 : level > 8 ? 8 : level;
			console.choice_nes[seat] = false;
			console.choice_editing[player] = seat;
			queue_sound_command(MOVE_SOUND);
			return true;
		}
	return false;
}

/* UP: the last CPU player picked set up again */
static bool edit_cpu(int player)
{
	const int seat = last_cpu();

	if (seat < 0)
		return false;
	console.choice_picked[seat] = false;
	console.choice_editing[player] = seat;
	queue_sound_command(MOVE_SOUND);
	return true;
}

/* a player setting up a CPU player */
static void cpu_setup(int player, uint32_t pressed, bool shown)
{
	const int seat = console.choice_editing[player];
	int *turtle = &console.choice_turtle[seat], *level = &console.choice_cpu[seat];

	if (*turtle < 0 || !*level)
	{
		console.choice_editing[player] = -1;    /* (taken over meanwhile) */
		console.choice_start_frames[player] = 0;
		return;
	}
	if (pressed & ACTION_BIT(ACTION_BACK))
	{
		take_cpu_away(seat);
		console.choice_editing[player] = -1;
		console.choice_start_frames[player] = 0;
		return;
	}
	bool pick = false, nes = false;

	if (console.choice_start_frames[player] > 0)
	{
		/* (START held on a turtle, as a player's: the CPU player's NES look, once held NES_HOLD frames) */
		if ((console.starts_held & (1u << player)) && ++console.choice_start_frames[player] < NES_HOLD)
			return;
		nes = (console.starts_held & (1u << player)) != 0;
		pick = true;
		console.choice_start_frames[player] = 0;
	}
	else if (shown && !console_coins_on() && (pressed & ACTION_BIT(ACTION_START)) && *turtle < 4 && mod_nes_available()
		&& free_turtle(seat, *turtle, 1) == *turtle)
	{
		console.choice_start_frames[player] = 1;
		return;
	}
	if (change(pressed))
	{
		const int other = free_turtle(seat, *turtle + change(pressed), change(pressed));

		*turtle = other >= 0 ? other : *turtle;
	}
	if ((pressed & ACTION_BIT(ACTION_UP)) && *level < 8)
	{
		(*level)++;
		queue_sound_command(MOVE_SOUND);
	}
	if ((pressed & ACTION_BIT(ACTION_DOWN)) && *level > 1)
	{
		(*level)--;
		queue_sound_command(MOVE_SOUND);
	}
	if (shown && (pick || picked(pressed)) && free_turtle(seat, *turtle, 1) == *turtle)
	{
		console.choice_picked[seat] = true;
		console.choice_nes[seat] = nes && *turtle < 4;    /* (MOD: its NES look, START held) */
		if (nes)
			queue_sound_command(MOVE_SOUND);
		console.choice_editing[player] = -1;
		if (console_settings.cpu_last_level != *level)
		{
			console_settings.cpu_last_level = *level;
			console_settings.changed = true;
		}
		for (int other = 0; other < CONSOLE_PLAYERS; other++)
			if (other != seat && console.choice_turtle[other] == *turtle && !console.choice_picked[other])
				console.choice_turtle[other] = free_turtle(other, *turtle, 1);    /* (off the picked one) */
	}
}

static void choice_page(const uint32_t player_pressed[CONSOLE_PLAYERS])
{
	const bool shown = scene == 1u && scene_step >= 4u;
	int in = 0, picked_count = 0, players = 0;
	bool start_game = false;    /* (MOD: START GAME pressed) */

	if (console.restarting)
	{
		if (shown)
			start_chosen_game();
		return;
	}
	for (int player = 0; player < CONSOLE_PLAYERS; player++)
	{
		const uint32_t pressed = player_pressed[player];
		int *turtle = &console.choice_turtle[player];
		bool *chosen = &console.choice_picked[player];

		if (console.choice_editing[player] >= 0)    /* (MOD: setting up a CPU player) */
		{
			cpu_setup(player, pressed, shown);
			continue;
		}
		if (*turtle >= 0 && console.choice_cpu[player])
		{
			/* (MOD: a CPU player's seat: its own START or attack brings its player in on it, the CPU player moved to the
			   first free seat as it is, set up or not; with every seat taken, he takes the CPU player over, as it is
			   set up too: cpu_setup lets it go) */
			if (shown && picked(pressed))
			{
				int to = 0;

				while (to < CONSOLE_PLAYERS && console.choice_turtle[to] >= 0)
					to++;
				if (to < CONSOLE_PLAYERS)
				{
					console.choice_turtle[to] = *turtle;
					console.choice_cpu[to] = console.choice_cpu[player];
					console.choice_picked[to] = *chosen;
					console.choice_nes[to] = console.choice_nes[player];
					for (int other = 0; other < CONSOLE_PLAYERS; other++)
						if (console.choice_editing[other] == player)
							console.choice_editing[other] = to;
					console.choice_nes[player] = false;
					*chosen = false;
					console.choice_cpu[player] = 0;
					*turtle = free_turtle(player, (int)mod_player_character[player], 1);
				}
				else
				{
					console.choice_cpu[player] = 0;
					*chosen = false;
				}
				queue_sound_command(MOVE_SOUND);
			}
			continue;
		}
		if (*turtle < 0)
		{
			if (console.ronin)
				continue;    /* (RONIN: its one player alone) */
			if (shown && picked(pressed) && (*turtle = free_turtle(player, (int)mod_player_character[player], 1)) >= 0)
				queue_sound_command(MOVE_SOUND);
			continue;
		}
		if (pressed & ACTION_BIT(ACTION_BACK))
		{
			console.choice_start_frames[player] = 0;    /* (MOD: a START held let go of) */
			if (*chosen)
				*chosen = false;
			else if (player != console.chooser)
				*turtle = -1;
			else if (last_cpu() >= 0)    /* (MOD: the CPU players on the choice taken away first, the last first) */
				take_cpu_away(last_cpu());
			else
			{
				free_play = 0u;
				if (console.level_select)
					open_page(PAGE_LEVEL_SELECT, LEVEL_START);
				else if (console.mode == MODE_SPLINTER_WAY)
					open_page(PAGE_SPLINTER_WAY, WAY_NORMAL);
				else
					open_page(PAGE_MENU, menu_line_of(MENU_ARCADE));
				return;
			}
			continue;
		}
		if (*chosen)
		{
			/* (MOD: picked, his START or attack is START GAME's, once every one in has picked; DOWN and UP his CPU
			   players' still) */
			if (shown && picked(pressed))
				start_game = true;
			else if (shown && cpu_players_allowed() && (pressed & ACTION_BIT(ACTION_DOWN)))
				add_cpu(player);
			else if (shown && cpu_players_allowed() && (pressed & ACTION_BIT(ACTION_UP)))
				edit_cpu(player);
			continue;
		}
		if (shown && cpu_players_allowed() && (pressed & ACTION_BIT(ACTION_DOWN)) && add_cpu(player))
			continue;    /* (MOD: a CPU player added, set up by him) */
		if (shown && cpu_players_allowed() && (pressed & ACTION_BIT(ACTION_UP)) && edit_cpu(player))
			continue;
		bool pick = false, nes = false;

		if (console.choice_start_frames[player] > 0)
		{
			/* (MOD: START held on a turtle: its NES look, once held NES_HOLD frames; let go before, the turtle) */
			if ((console.starts_held & (1u << player)) && ++console.choice_start_frames[player] < NES_HOLD)
				continue;
			nes = (console.starts_held & (1u << player)) != 0;
			pick = true;
			console.choice_start_frames[player] = 0;
		}
		else if (shown && !console_coins_on() && (pressed & ACTION_BIT(ACTION_START)) && *turtle < 4 && mod_nes_available()
			&& free_turtle(player, *turtle, 1) == *turtle)
		{
			console.choice_start_frames[player] = 1;    /* (MOD: START on a turtle: held, its NES look) */
			continue;
		}
		if (change(pressed))
		{
			const int other = free_turtle(player, *turtle + change(pressed), change(pressed));

			*turtle = other >= 0 ? other : *turtle;
		}
		if (shown && (pick || (console_coins_on() ? console.player_coined[player] : picked(pressed)))
			&& free_turtle(player, *turtle, 1) == *turtle)    /* (COINS: his coin picks it, its credit) */
		{
			*chosen = true;
			console.choice_nes[player] = nes;    /* (MOD) */
			if (nes)
				queue_sound_command(MOVE_SOUND);
			for (int other = 0; other < CONSOLE_PLAYERS; other++)
				if (other != player && console.choice_turtle[other] == *turtle && !console.choice_picked[other])
					console.choice_turtle[other] = free_turtle(other, *turtle, 1);    /* (off the picked one) */
		}
	}
	for (int player = 0; player < CONSOLE_PLAYERS; player++)
	{
		in += console.choice_turtle[player] >= 0;
		picked_count += console.choice_turtle[player] >= 0 && console.choice_picked[player];
		players += console.choice_turtle[player] >= 0 && !console.choice_cpu[player];
	}
	if (console.choice_turtle[console.chooser] >= 0)
		console.turtle = console.choice_turtle[console.chooser];
	if (in > 0 && picked_count == in && players > 0    /* (MOD: a player among them) */
		&& (start_game || console_choice_auto_start || console.ronin))    /* (MOD: on START GAME; RONIN at once) */
		start_chosen_game();
}

/* Whether a song plays: one of the music's channel records has a sound (a song that ends frees them all) */
static bool music_playing(void)
{
	for (unsigned record = 0; record < MUSIC_RECORD_COUNT; record++)
		if (tmnt_sound.ram[MUSIC_RECORDS + record * RECORD_SIZE + RECORD_SOUND] != 0u)
			return true;
	return false;
}

/* Whether the game's demo sounds are heard: queue_sound lets them through with the test mode's switch, in a game, or
   with DEMO SOUND on as the game's own copy of the switch has it (demo_sounds) */
static bool demo_sounds_heard(void)
{
	return (dip_switches_3 & 4u) != 0u || game_on != 0u || demo_sounds != 0u;
}

/* The title's logo coming in (the banner dropping, TURTLES sliding in): while it does, the menu takes no action
   (Sebas: "no tendria que moverse nada mientras se esta animando"), and a press of attack, START or jump puts the logo
   in its place at once (the title's own steps run on to their end), as the arcade's START skips nothing: the menu's
   first Enter skips it, the next picks */
static bool skip_title;

static bool title_coming_in(void)
{
	return (console.page == PAGE_MENU || console.page == PAGE_SPLINTER_WAY || console.page == PAGE_LEVEL_SELECT)
		&& !logo_in();
}

static void title_skipped(void)
{
	if (!skip_title || game_step != ATTRACT_TITLE || scene != 1u || scene_step < 1u)
		return;
	for (int steps = 0; steps < 1000 && scene_step < 3u; steps++)
		if (scene_step == 1u)
			title_banner_move();
		else
			title_turtles_slide_in();
	skip_title = false;
}

void menu_frame(uint32_t pressed, const uint32_t player_pressed[CONSOLE_PLAYERS])
{
	const int page = console.page;
	int lines = 0;

	console.page_frames++;
	lan_blink++;
	if (page == PAGE_MENU && !console_lan_playing())
	{
		bool touched = pressed != 0u;

		for (int player = 0; player < CONSOLE_PLAYERS; player++)
			touched |= player_pressed[player] != 0u;
		console.idle_frames = touched ? 0 : console.idle_frames + 1;
		if (console.idle_frames >= MENU_IDLE_FRAMES && logo_in())
		{
			console_attract_open(false);
			return;
		}
	}
	else
		console.idle_frames = 0;
	if (page >= PAGE_LAN && page <= PAGE_LAN_ROOM)
		console_lan_update();    /* (the rooms' datagrams, the game's start) */
	if (page != PAGE_MENU)
		forget_code();    /* (the code entered on the menu, from its start) */
	if (title_coming_in())
	{
		if (pressed & (ACTION_BIT(ACTION_ACCEPT) | ACTION_BIT(ACTION_START) | ACTION_BIT(ACTION_BACK)))
			skip_title = true;
		pressed = 0;
	}
	switch (page)
	{
		case PAGE_MENU: lines = menu_lines(); break;
		case PAGE_SPLINTER_WAY: lines = WAY_ITEMS; break;
		case PAGE_LEVEL_SELECT: lines = LEVEL_ITEMS; break;
		case PAGE_OPTIONS: lines = OPTION_ITEMS; break;
		case PAGE_VIDEO: lines = VIDEO_ITEMS; break;
		case PAGE_MOD: lines = MOD_ITEMS; break;
		case PAGE_CHEATS: lines = CHEAT_ITEMS; break;
		case PAGE_JAPANESE: lines = JAPANESE_ITEMS; break;
		case PAGE_SOUND_TEST: lines = SOUND_ITEMS; break;
		case PAGE_LAN: lines = LAN_ITEMS; break;
		case PAGE_LAN_ROOMS: lines = console_lan_room_count() + 1; break;
		case PAGE_LAN_ROOM: lines = console_lan_hosting() ? 2 : 1; break;
		default: break;
	}
	if (lines)
	{
		if (pressed & ACTION_BIT(ACTION_UP))
			console.choice = step(console.choice, -1, 0, lines - 1);
		if (pressed & ACTION_BIT(ACTION_DOWN))
			console.choice = step(console.choice, 1, 0, lines - 1);
	}
	if (page != PAGE_SOUND_TEST && ((lines && (pressed & (ACTION_BIT(ACTION_UP) | ACTION_BIT(ACTION_DOWN))))
		|| ((page == PAGE_OPTIONS || page == PAGE_VIDEO || page == PAGE_MOD || page == PAGE_CHEATS
			|| page == PAGE_JAPANESE || page == PAGE_CHOICE
			|| page == PAGE_LEVEL_SELECT || (page == PAGE_MENU && mod_stage_choices() > 1u))
			&& change(pressed))
		|| (page == PAGE_CONTROLS && controls_waiting < 0 && controls_settle == 0
			&& (pressed & (ACTION_BIT(ACTION_UP) | ACTION_BIT(ACTION_DOWN) | ACTION_BIT(ACTION_LEFT)
				| ACTION_BIT(ACTION_RIGHT))))))
		queue_sound_command(MOVE_SOUND);    /* (none on SOUND TEST: it would cut what is tested) */
	switch (page)
	{
		case PAGE_MENU:
			if (konami_code_entered(pressed))
			{
				code_choice = console.choice;
				queue_sound_command(CODE_SOUND);
				open_page(PAGE_LEVEL_SELECT, LEVEL_AREA);
			}
			else
				menu_page(pressed);
			break;
		case PAGE_SPLINTER_WAY:
			way_page(pressed);
			break;
		case PAGE_LEVEL_SELECT:
			level_select_page(pressed);
			break;
		case PAGE_OPTIONS:
			options_page(pressed);
			break;
		case PAGE_VIDEO:
			video_page(pressed);
			break;
		case PAGE_MOD:
			mod_page(pressed);
			break;
		case PAGE_CHEATS:
			cheats_page(pressed);
			break;
		case PAGE_JAPANESE:
			japanese_page(pressed);
			break;
		case PAGE_SOUND_TEST:
			sound_test_options_page(pressed);
			break;
		case PAGE_CONTROLS:
			controls_page(pressed);
			break;
		case PAGE_CHOICE:
			choice_page(player_pressed);
			break;
		case PAGE_LAN:
			lan_page(pressed);
			break;
		case PAGE_LAN_NAME:
			lan_name_page(pressed);
			break;
		case PAGE_LAN_ROOMS:
			lan_rooms_page(pressed);
			break;
		case PAGE_LAN_ROOM:
			lan_room_page(pressed);
			break;
		default:
			break;
	}
	/* the attract step the page shows, held there */
	switch (console.page)
	{
		case PAGE_MENU:
		case PAGE_SPLINTER_WAY:
		case PAGE_LEVEL_SELECT:
			show_step(ATTRACT_TITLE);
			break;
		case PAGE_OPTIONS:
		case PAGE_VIDEO:
		case PAGE_MOD:
		case PAGE_CHEATS:
		case PAGE_JAPANESE:
		case PAGE_SOUND_TEST:
		case PAGE_CONTROLS:
		case PAGE_LAN:
		case PAGE_LAN_NAME:
		case PAGE_LAN_ROOMS:
		case PAGE_LAN_ROOM:
			show_step(ATTRACT_BEST_PLAYERS);
			break;
		case PAGE_CHOICE:
		case PAGE_STARTING:
			free_play = 1u;    /* (the coin's screen without credits, as with the switch's free play) */
			show_step(ATTRACT_COIN_SCREEN);
			break;
		case PAGE_SIMPSONS:
			show_step(ATTRACT_BEST_PLAYERS);    /* (MOD: this game's attract held, unseen, under The Simpsons) */
			break;
		default:
			break;
	}
	title_skipped();
	hold_steps();
	console_wide_menus();
	if (console.page == PAGE_CHOICE || console.page == PAGE_STARTING)
		draw_pictures();
	/* MOD: the choice with one of the other game's stages to start on (OPTIONS > MOD > STAGE): that game's theme, its
	   attract's song (80), the coin's screen's quiet under it (mod_music), until the stage's own tune; off again back in
	   the menus */
	{
		/* (and its title's: the theme with it, again once it has ended) */
		const bool title = simpsons_title() && !getenv("TMNT_GOONS_NO_TUNE");
		const bool theme = title || ((console.page == PAGE_CHOICE || console.page == PAGE_STARTING) && mod_stage_chosen() != 0u
			&& !getenv("TMNT_GOONS_NO_TUNE"));

		if (theme && (console.page == PAGE_CHOICE || title) && (mod_music_now() != 0x8000u || mod_music_ended()))
			mod_music(0x8000u);
		else if (!theme && mod_music_now() == 0x8000u)
			mod_music(0u);
	}
	/* the menus' song, but on the coin's screen (its own) and from the game's start (the game's own: the menus'
	   song again after it) */
	if (console.page == PAGE_SOUND_TEST)
		;    /* (its own sounds: the menus' song again after it, if another sounded) */
	else if (console.page == PAGE_CHOICE)
	{
		/* (the coin's screen sends the title music's stop and its song with queue_sound, as the demo's sounds, which
		   DEMO SOUND off leaves out; the turtle choice is a menu, its song whatever DEMO SOUND says: then the menus
		   send both, as the coin's screen would) */
		if (song != COIN_SCREEN_SONG && !demo_sounds_heard())
		{
			queue_sound_command(TITLE_MUSIC_STOP);
			queue_sound_command(COIN_SCREEN_SONG);
		}
		song = COIN_SCREEN_SONG;
	}
	else if (console.page == PAGE_STARTING || console.page == PAGE_SIMPSONS)
		song = 0u;    /* (MOD: none under The Simpsons) */
	else if (song != MENU_SONG || (++song_frames > SONG_START_FRAMES && !music_playing()))
	{
		song = MENU_SONG;
		song_frames = 0;
		queue_sound_command(MENU_SONG);
	}
}

/* ---- the picture ---- */

static console_picture *target;    /* the frame being drawn over */

/* The menus write with the game's own letters (Sebas: the white and light blue ones; draw.c): an item in the game's
   colours, the one chosen in yellow, 'step' rows apart */
static void list_by(const char *const *items, int count, int y, int step)
{
	for (int index = 0; index < count; index++)
		draw_game_letters_centred(target, y + index * step, 1,
			index == console.choice ? CHOSEN_COLOUR : GAME_LETTERS_OWN, items[index]);
}

static void list(const char *const *items, int count, int y)
{
	list_by(items, count, y, ITEM_STEP);
}

/* A page of OPTIONS': its heading twice the letters' size over its 'lines', the picture darkened behind them */
static void page_box(const char *heading, int lines)
{
	draw_shade(target, LINE_LEFT - 12, PAGE_Y - 8, LINE_RIGHT - LINE_LEFT + 24, LINE_Y - PAGE_Y + lines * LINE_STEP + 10, 80);
	draw_game_letters_centred(target, PAGE_Y, 2, GAME_LETTERS_OWN, heading);
}

/* A line of a page: its name at the left, its value (or none: a page of its own, or BACK) at the right; on the
   page's row 'row' (MOD: a list that scrolls has its lines on other rows) */
static void option_line_at(const char *const *items, int index, int row, const char *value)
{
	const uint32_t colour = index == console.choice ? CHOSEN_COLOUR : GAME_LETTERS_OWN;
	const int y = LINE_Y + row * LINE_STEP;

	draw_game_letters(target, LINE_LEFT, y, 1, colour, items[index]);
	if (value)
		draw_game_letters(target, LINE_RIGHT - draw_game_letters_width(value, 1), y, 1, colour, value);
}

static void option_line(const char *const *items, int index, const char *value)
{
	option_line_at(items, index, index, value);
}

/* The picture's end as the window shows it: less the columns WIDE's window leaves out (wide_crops) */
static int shown_end(const console_picture *picture)
{
	return PICTURE_END(picture) - (picture->right && console_settings.wide > 0 && console_settings.wide < WIDE_KINDS
		? wide_crops[console_settings.wide] : 0);
}

static void options_overlay(void)
{
	char value[40];

	page_box("OPTIONS", OPTION_ITEMS);
#ifndef TMNT_HANDHELD
	option_line(option_items, OPTION_CONTROLS, NULL);
#endif
	option_line(option_items, OPTION_DIFFICULTY, difficulties[difficulty_switch()]);
	snprintf(value, sizeof(value), "%d", lives_settings[lives_setting()]);
	option_line(option_items, OPTION_LIVES, value);
	option_line(option_items, OPTION_COINS, console_settings.coins ? "ON" : "OFF");
	option_line(option_items, OPTION_DEMO_SOUND, demo_sound_on() ? "ON" : "OFF");
	option_line(option_items, OPTION_REGION, regions[console_settings.region]);
	option_line(option_items, OPTION_VIDEO, NULL);
	option_line(option_items, OPTION_MOD, NULL);
	snprintf(value, sizeof(value), "%d", console_settings.volume);
	option_line(option_items, OPTION_VOLUME, value);
	option_line(option_items, OPTION_SOUND_TEST, NULL);
	option_line(option_items, OPTION_CHEATS, NULL);
	option_line(option_items, OPTION_BACK, NULL);
	draw_game_letters(target, shown_end(target) - VERSION_MARGIN - draw_game_letters_width(VERSION_TEXT, 1), VERSION_Y, 1,
		GAME_LETTERS_OWN, VERSION_TEXT);    /* (of WIDE's wider picture too, as the window shows it) */
}

static void video_overlay(void)
{
	char value[16];

	page_box("VIDEO", VIDEO_ITEMS);
#ifndef TMNT_HANDHELD
	snprintf(value, sizeof(value), "%dX", console_settings.window_scale);
	option_line(video_items, VIDEO_WINDOW, value);
	option_line(video_items, VIDEO_FULL_SCREEN, console_settings.full_screen ? "ON" : "OFF");
#else
	(void)value;
#endif
	option_line(video_items, VIDEO_PIXELS, filters[console_settings.pixels]);
	option_line(video_items, VIDEO_INTEGER_SCALE, console_settings.integer_scale ? "ON" : "OFF");
#ifndef TMNT_HANDHELD
	option_line(video_items, VIDEO_WIDE, wide_kinds[console_settings.wide]);
	option_line(video_items, VIDEO_VSYNC, console_settings.vsync ? "ON" : "OFF");
#endif
	option_line(video_items, VIDEO_FPS, console_settings.fps ? "ON" : "OFF");
	option_line(video_items, VIDEO_PRESS_START, press_start_kinds[console_settings.press_start]);
	option_line(video_items, VIDEO_BACK, NULL);
}

static void mod_overlay(void)
{
	const int chosen = console_settings.mod_game % 2;
	const char *const title = mod_game_titles[chosen];

	page_box("MOD", MOD_ITEMS);
	/* (the other game: its name in that game's font, when its data is there) */
	if (title && mod_hud() && mod_hud()->font)
	{
		option_line(mod_items, MOD_GAME, NULL);
		draw_simpsons_letters(target, LINE_RIGHT - draw_simpsons_letters_width(title, 1), LINE_Y + MOD_GAME * LINE_STEP, 1,
			MOD_GAME == console.choice ? CHOSEN_COLOUR : GAME_LETTERS_OWN, title);
	}
	else
		option_line(mod_items, MOD_GAME, mod_games[chosen]);
	option_line(mod_items, MOD_CROSS_ENEMIES, console_settings.cross_enemies ? "ON" : "OFF");
	option_line(mod_items, MOD_COLOURS, console_settings.show_colours ? "IMPROVED" : "ORIGINAL");
	option_line(mod_items, MOD_HUD, console_settings.minimal_hud ? "MINIMAL" : "FULL");
	option_line(mod_items, MOD_SIMPSONS_SETTINGS, simpsons_available() ? NULL : "OFF");
	option_line(mod_items, MOD_SIMPSONS_VERSION, simpsons_versions[simpsons_version_of(console_settings.simpsons_version)]);
	{
		const uint32_t on = console_settings.simpsons_japanese & MOD_SIMPSONS_JAPANESE_ALL;
		char value[16];
		int count = 0;

		for (int bit = 0; bit < MOD_SIMPSONS_JAPANESE_COUNT; bit++)
			count += (int)((on >> bit) & 1u);
		snprintf(value, sizeof(value), "%d ON", count);
		option_line(mod_items, MOD_JAPANESE, simpsons_version_of(console_settings.simpsons_version) == MOD_SIMPSONS_JAPAN
			? "JAPAN SET" : !count ? "OFF" : on == MOD_SIMPSONS_JAPANESE_ALL ? "ALL" : value);
	}
	option_line(mod_items, MOD_BACK, NULL);
}

/* (a list's mark that it goes on above or below: a small triangle at the page's right) */
static void scroll_mark(int y, bool down)
{
	for (int row = 0; row < 4; row++)
		draw_fill(target, LINE_RIGHT + 4 + (down ? row : 3 - row), y + row, 2 * (down ? 3 - row : row) + 1, 1,
			GAME_LETTERS_OWN);
}

static void japanese_overlay(void)
{
	const uint32_t on = console_settings.simpsons_japanese, possible = japanese_possible();
	const bool ready = possible == MOD_SIMPSONS_JAPANESE_ALL;

	if (console.choice < japanese_top)
		japanese_top = console.choice;
	if (console.choice >= japanese_top + JAPANESE_SHOWN)
		japanese_top = console.choice - JAPANESE_SHOWN + 1;
	page_box("JAPANESE FEATURES", JAPANESE_SHOWN + (ready ? 0 : 1));
	for (int row = 0; row < JAPANESE_SHOWN; row++)
	{
		const int line = japanese_top + row;
		const char *value = NULL;

		if (line == JAPANESE_ALL)
			value = (on & possible) == possible ? "ON" : (on & possible) ? "SOME" : "OFF";
		else if (line < JAPANESE_BACK)
			value = ((on & possible) >> japanese_bits[line - JAPANESE_FIRST]) & 1u ? "ON" : "OFF";
		option_line_at(japanese_items, line, row, value);
	}
	if (japanese_top > 0)
		scroll_mark(LINE_Y + 2, false);
	if (japanese_top + JAPANESE_SHOWN < JAPANESE_ITEMS)
		scroll_mark(LINE_Y + (JAPANESE_SHOWN - 1) * LINE_STEP + 2, true);
	if (!ready)    /* (the Japanese set's assets are not there: what its features read) */
		draw_game_letters_centred(target, LINE_Y + JAPANESE_SHOWN * LINE_STEP, 1, CHOSEN_COLOUR, "NEEDS THE JAPANESE SET");
}

static void cheats_overlay(void)
{
	page_box("CHEATS", CHEAT_ITEMS);
	option_line(cheat_items, CHEAT_LIVES, console_settings.cheat_lives ? "ON" : "OFF");
	option_line(cheat_items, CHEAT_HEALTH, console_settings.cheat_health ? "ON" : "OFF");
	option_line(cheat_items, CHEAT_ONE_HIT, console_settings.cheat_one_hit ? "ON" : "OFF");
	option_line(cheat_items, CHEAT_BACK, NULL);
}

static void sound_test_options_overlay(void)
{
	char value[16];
	const int effect = sound_effect < FM_EFFECTS ? 1 + sound_effect : PCM_EFFECT_FIRST + sound_effect - FM_EFFECTS;

	page_box("SOUND TEST", SOUND_ITEMS);
	option_line(sound_items, SOUND_MUSIC, songs[sound_song].name);
	snprintf(value, sizeof(value), "%s %02X", sound_effect < FM_EFFECTS ? "FM" : "PCM", effect);
	option_line(sound_items, SOUND_EFFECT, value);
	snprintf(value, sizeof(value), "%02d", sound_voice);
	option_line(sound_items, SOUND_VOICE, value);
	option_line(sound_items, SOUND_STOP, NULL);
	option_line(sound_items, SOUND_BACK, NULL);
}

static void lan_overlay(void)
{
	const char *problem = console_lan_problem();

	page_box("MULTIPLAYER", LAN_ITEMS + 2);    /* (the LAN game: MULTIPLAYER, Sebas) */
	option_line(lan_items, LAN_HOST, NULL);
	option_line(lan_items, LAN_JOIN, NULL);
	option_line(lan_items, LAN_NAME, own_name());
	option_line(lan_items, LAN_BACK, NULL);
	if (problem)
		draw_game_letters_centred(target, LINE_Y + (LAN_ITEMS + 1) * LINE_STEP, 1, CHOSEN_COLOUR, problem);
}

static void lan_name_overlay(void)
{
	const int scale = 2, letter = draw_game_letters_width("A", scale);
	int x = draw_centred_x(target, CONSOLE_NAME_LENGTH * letter);
	char shown[2] = { 0, 0 };

	page_box(name_then >= 0 ? "YOUR NAME" : "NAME", 4);
	for (int at = 0; at < CONSOLE_NAME_LENGTH; at++, x += letter)
	{
		const uint32_t colour = at == name_at ? CHOSEN_COLOUR : GAME_LETTERS_OWN;

		shown[0] = name_edit[at];
		if (shown[0] != ' ')
			draw_game_letters(target, x, LINE_Y + LINE_STEP, scale, colour, shown);
		draw_fill(target, x + 1, LINE_Y + LINE_STEP + 17, letter - 3, 2, at == name_at ? CHOSEN_COLOUR : 0x8080A0u);
	}
	draw_game_letters_centred(target, LINE_Y + 3 * LINE_STEP + 4, 1, GAME_LETTERS_OWN, "UP DOWN: LETTER  ACCEPT: OK");
}

static void lan_rooms_overlay(void)
{
	const int rooms = console_lan_room_count();
	char text[40];

	page_box("JOIN", LAN_ITEMS + 2);
	for (int room = 0; room < rooms; room++)
	{
		console_lan_room_text(room, text, sizeof(text));
		draw_game_letters(target, LINE_LEFT, LINE_Y + room * LINE_STEP, 1,
			room == console.choice ? CHOSEN_COLOUR : GAME_LETTERS_OWN, text);
	}
	draw_game_letters(target, LINE_LEFT, LINE_Y + rooms * LINE_STEP, 1,
		console.choice == rooms ? CHOSEN_COLOUR : GAME_LETTERS_OWN, "BACK");
	if (rooms == 0 && (lan_blink & 32) == 0)
		draw_game_letters_centred(target, LINE_Y + 3 * LINE_STEP, 1, GAME_LETTERS_OWN, "LOOKING FOR ROOMS");
}

static void lan_room_overlay(void)
{
	const bool host = console_lan_hosting();
	const int members = console_lan_member_count();
	const char *problem = console_lan_problem();
	char text[40];

	page_box(console_lan_joining() ? "JOINING" : "ROOM", LAN_ITEMS + 4);
	for (int index = 0; index < members; index++)
	{
		console_lan_member_text(index, text, sizeof(text));
		draw_game_letters(target, LINE_LEFT, LINE_Y + index * LINE_STEP, 1, GAME_LETTERS_OWN, text);
	}
	if (host)
	{
		draw_game_letters(target, LINE_LEFT, LINE_Y + 5 * LINE_STEP, 1,
			console.choice == 0 ? CHOSEN_COLOUR : GAME_LETTERS_OWN, console_lan_can_start() ? "START" : "START: 2 OR MORE");
		draw_game_letters(target, LINE_LEFT, LINE_Y + 6 * LINE_STEP, 1,
			console.choice == 1 ? CHOSEN_COLOUR : GAME_LETTERS_OWN, "LEAVE");
	}
	else
	{
		if ((lan_blink & 32) == 0)
			draw_game_letters_centred(target, LINE_Y + 5 * LINE_STEP, 1, GAME_LETTERS_OWN, "THE HOST STARTS");
		draw_game_letters(target, LINE_LEFT, LINE_Y + 6 * LINE_STEP, 1, CHOSEN_COLOUR, "LEAVE");
	}
	if (problem)
		draw_game_letters_centred(target, LINE_Y + 7 * LINE_STEP, 1, CHOSEN_COLOUR, problem);
}

static void controls_overlay(void)
{
	char value[16];
	int x, y;

	draw_shade(target, 16, CONTROLS_HEADING_Y - 8, SCREEN_WIDTH - 32, CONTROLS_BOTTOM_Y - CONTROLS_HEADING_Y + 18, 80);
	draw_game_letters_centred(target, CONTROLS_HEADING_Y, 2, GAME_LETTERS_OWN, "CONTROLS");
	if (controls_waiting >= 0)
	{
		control_place(controls_waiting, &x, &y);
		draw_game_letters(target, x, y, 1, CHOSEN_COLOUR, control_names[controls_waiting]);
		draw_game_letters_centred(target, CONTROLS_BOTTOM_Y, 1, GAME_LETTERS_OWN, "PRESS A KEY OR BUTTON");
		return;
	}
	snprintf(value, sizeof(value), "< PLAYER %d >", controls_player + 1);    /* (LEFT and RIGHT: players 1-8) */
	draw_game_letters_centred(target, CONTROLS_PLAYER_Y, 1,
		console.choice == CONTROLS_PLAYER ? CHOSEN_COLOUR : GAME_LETTERS_OWN, value);
	for (int control = 0; control < CONTROLS; control++)
	{
		control_place(control, &x, &y);
		draw_game_letters(target, x, y, 1, console.choice == CONTROLS_FIRST + control ? CHOSEN_COLOUR : GAME_LETTERS_OWN,
			control_names[control]);
	}
	draw_game_letters(target, controls_column_x[0], CONTROLS_BOTTOM_Y, 1,
		console.choice == CONTROLS_DEFAULTS ? CHOSEN_COLOUR : GAME_LETTERS_OWN, "DEFAULTS");
	draw_game_letters(target, controls_column_x[1], CONTROLS_BOTTOM_Y, 1,
		console.choice == CONTROLS_BACK ? CHOSEN_COLOUR : GAME_LETTERS_OWN, "BACK");
}

/* A frame around a turtle's picture, 'out' pixels further out than the first one (inwards when less than 0) */
static void picture_frame(int x, int out, uint32_t colour)
{
	const int left = x - 2 - out, top = character_top() - 2 - out;
	const int width = character_width() + 4 + 2 * out, height = character_height() + 4 + 2 * out;

	draw_fill(target, left, top, width, 1, colour);
	draw_fill(target, left, top + height - 1, width, 1, colour);
	draw_fill(target, left, top, 1, height, colour);
	draw_fill(target, left + width - 1, top, 1, height, colour);
}

/* The choice: each player in a frame around his turtle's picture (the one who opened it alone: in yellow, the
   turtle's name under it; more of them: each in his box's colour, his 1P to 4P under it, blinking until he picks),
   the turtles no one is on darkened, and while there is room, PRESS START TO JOIN */
/* LEVEL SELECT's lines under the logo, as the menu's, their values between < > */
static void level_select_overlay(void)
{
	char lines[LEVEL_ITEMS][40];

	snprintf(lines[LEVEL_AREA], sizeof(lines[0]), "< AREA %d %s >", console.level_area + 1,
		area_names[console.level_area]);
	snprintf(lines[LEVEL_LIVES], sizeof(lines[0]), "< LIVES %s >", console.infinite_lives ? "INFINITE" : "NORMAL");
	snprintf(lines[LEVEL_HEALTH], sizeof(lines[0]), "< HEALTH %s >", console.infinite_health ? "INFINITE" : "NORMAL");
	snprintf(lines[LEVEL_ORIGINAL], sizeof(lines[0]), "< ORIGINAL TURTLES %s >", console.original_turtles ? "ON" : "OFF");
	snprintf(lines[LEVEL_SAME], sizeof(lines[0]), "< SAME TURTLE %s >", console.same_turtle ? "ON" : "OFF");
	snprintf(lines[LEVEL_START], sizeof(lines[0]), "START");
	snprintf(lines[LEVEL_BACK], sizeof(lines[0]), "BACK");
	{
		const char *items[LEVEL_ITEMS] = { lines[0], lines[1], lines[2], lines[3], lines[4], lines[5], lines[6] };

		list_by(items, LEVEL_ITEMS, MENU_Y, LEVEL_STEP);    /* (its seven lines over "(C) KONAMI 1989") */
	}
}

/* Each player's colour and tag where the menus show whose a choice is */
static const uint32_t player_colours[CONSOLE_PLAYERS] = { 0x58A8FFu, 0xFFD840u, 0xC878FFu, 0xFF5868u,
	0x82E400u, 0xD6D6E2u, 0x00E494u, 0xFF80C2u };    /* (MOD: 5P to 8P as their boxes, runtime/src/video.c) */
static const char *const tags[CONSOLE_PLAYERS] = { "1P", "2P", "3P", "4P", "5P", "6P", "7P", "8P" };

/* A continue's turtle change (console.c's turtle_change_frame): a line a player, "1P < MICHELANGELO >" in his colour,
   over the game's lower part */
#define CHANGE_Y            176
#define CHANGE_STEP         12

void turtle_change_overlay(console_picture *frame)
{
	int lines = 0, line = 0;

	if (console.page != PAGE_GAME)
		return;
	for (int player = 0; player < CONSOLE_PLAYERS; player++)
		lines += console.turtle_change[player] != 0;
	if (!lines)
		return;
	draw_shade(frame, PICTURE_FIRST(frame), CHANGE_Y - 6, PICTURE_END(frame) - PICTURE_FIRST(frame),
		lines * CHANGE_STEP + 8, 80);
	for (int player = 0; player < CONSOLE_PLAYERS; player++)
	{
		char text[32];

		if (!console.turtle_change[player])
			continue;
		const int seat = console_slot_of[player] >= 0 ? console_slot_of[player] : player;    /* (MOD: the seat he plays) */

		snprintf(text, sizeof(text), "%s  < %s >", tags[seat], turtle_names[console.turtle_change[player] - 1]);
		draw_game_letters_centred(frame, CHANGE_Y + line++ * CHANGE_STEP, 1, player_colours[seat], text);
	}
}

/* MOD: CHARACTER CHOICE over The Simpsons (simpsons.c's choice_frame): a line a player, "2P < HOMER > 5" in their
   colour, the character it is on and its count, over its picture's lower part, as the turtle change's; with the face
   of its panel beside it (hud.bin's picture of that character, in its seat's colours), as the Japanese set shows the
   choice in the seat's gauge */
static void draw_simpsons_face(console_picture *frame, const mod_hud_data *hud, int x, int y, int seat)
{
	const uint8_t *picture = hud->picture[MOD_HUD_MARGE + seat];
	const int width = picture[2], height = picture[3];

	for (int cell_y = 0; cell_y < height; cell_y++)
		for (int cell_x = 0; cell_x < width; cell_x++)
		{
			const int at = 4 + 2 * (cell_y * width + cell_x);
			const int tile = (picture[at] << 8 | picture[at + 1]) & 0xFFF;

			if (tile >= hud->tiles)
				continue;
			for (int dy = 0; dy < 8; dy++)
				for (int dx = 0; dx < 8; dx++)
				{
					const int pen = hud->cells[64 * tile + 8 * dy + dx] & 15;
					const uint8_t *colour = hud->palette + 3 * (16 * seat + pen);

					if (pen)
						draw_fill(frame, x + 8 * cell_x + dx, y + 8 * cell_y + dy, 1, 1,
							(uint32_t)colour[0] << 16 | (uint32_t)colour[1] << 8 | colour[2]);
				}
		}
}

void simpsons_choice_overlay(console_picture *frame)
{
	static const char *const k_names[MOD_SIMPSONS_SEATS] = { "MARGE", "HOMER", "BART", "LISA" };
	const mod_hud_data *hud = mod_hud();
	const int face_height = hud ? 8 * hud->picture[MOD_HUD_MARGE][3] : 0, face_width = hud ? 8 * hud->picture[MOD_HUD_MARGE][2] : 0;
	const int step = face_height + 4 > CHANGE_STEP ? face_height + 4 : CHANGE_STEP;
	int lines = 0, line = 0, seat = 0, count = 0;

	if (console.page != PAGE_SIMPSONS)
		return;
	for (int player = 0; player < CONSOLE_PLAYERS; player++)
		lines += simpsons_choosing(player, &seat, &count);
	if (!lines)
		return;
	draw_shade(frame, PICTURE_FIRST(frame), CHANGE_Y - 6 - (step - CHANGE_STEP), PICTURE_END(frame) - PICTURE_FIRST(frame),
		lines * step + 8 + (step - CHANGE_STEP), 80);
	for (int player = 0; player < CONSOLE_PLAYERS; player++)
	{
		char text[40];
		int x = 0;
		const int y = CHANGE_Y + line++ * step;

		if (!simpsons_choosing(player, &seat, &count) || seat < 0 || seat >= MOD_SIMPSONS_SEATS)
			continue;
		snprintf(text, sizeof(text), "%s  < %s >  %d", tags[player], k_names[seat], count);
		x = draw_centred_x(frame, draw_game_letters_width(text, 1) + (hud ? face_width + 6 : 0));
		if (hud)
		{
			draw_simpsons_face(frame, hud, x, y + 4 - face_height / 2, seat);
			x += face_width + 6;
		}
		draw_game_letters(frame, x, y, 1, player_colours[player], text);
	}
}

static void choice_overlay(void)
{
	const bool eight = eight_characters();
	const char *heading = console.mode == MODE_SPLINTER_WAY ? "SPLINTER WAY - CHOOSE YOUR TURTLE" : "CHOOSE YOUR TURTLE";
	int in = 0, on[8] = { 0 }, drawn[8] = { 0 };
	char level_heading[48];

	if (eight)
		heading = console.mode == MODE_SPLINTER_WAY ? "SPLINTER WAY - CHOOSE YOUR FIGHTER" : "CHOOSE YOUR FIGHTER";
	if (console.ronin)
		heading = eight ? "RONIN - CHOOSE YOUR FIGHTER" : "RONIN - CHOOSE YOUR TURTLE";
	if (console.boss_rush)
		heading = eight ? "BOSS RUSH - CHOOSE YOUR FIGHTER" : "BOSS RUSH - CHOOSE YOUR TURTLE";
	if (console.level_select)
	{
		snprintf(level_heading, sizeof(level_heading), console.same_turtle ? "AREA %d - EVERYONE THE SAME TURTLE"
			: eight ? "AREA %d - CHOOSE YOUR FIGHTER" : "AREA %d - CHOOSE YOUR TURTLE", console.level_area + 1);
		heading = level_heading;
	}

	if (game_step != ATTRACT_COIN_SCREEN || scene != 1u || scene_step < 4u)
		return;
	for (int player = 0; player < CONSOLE_PLAYERS; player++)
		if (console.choice_turtle[player] >= 0)
		{
			in++;
			on[console.choice_turtle[player]]++;
		}
	/* the coin's screen's Konami logo and (C) KONAMI 1989 off (Sebas: "es ingame ya") */
	draw_fill(target, PICTURE_FIRST(target), KONAMI_LINES_TOP, PICTURE_END(target) - PICTURE_FIRST(target),
		TMNT_VIDEO_HEIGHT - KONAMI_LINES_TOP, 0x000000u);
	if (eight)
	{
		/* (MOD: each portrait kept within its frame: the screen's black around the pictures, past their frames'
		   lines, 2 pixels out; above them up to the heading, under them down to the names, and between them) */
		const int first = PICTURE_FIRST(target), end = PICTURE_END(target);
		const int top = EIGHT_TOP - 2, bottom = EIGHT_TOP + EIGHT_HEIGHT + 2, above = CHOICE_HEADING_Y + 10;

		draw_fill(target, first, above, end - first, top - above, 0x000000u);
		draw_fill(target, first, bottom, end - first, EIGHT_NAME_Y - bottom, 0x000000u);
		for (int turtle = -1; turtle < characters(); turtle++)
		{
			const int from = turtle < 0 ? first : character_x(turtle) + EIGHT_WIDTH + 2;
			const int to = turtle + 1 < characters() ? character_x(turtle + 1) - 2 : end;

			if (to > from)
				draw_fill(target, from, top, to - from, bottom - top, 0x000000u);
		}
	}
	for (int turtle = 0; turtle < characters() && console.page == PAGE_CHOICE; turtle++)
		if (!on[turtle])
		{
			const int out = eight ? 2 : 0;    /* (MOD: the 2 pixels round each portrait kept above, Lisa's hair in them) */

			draw_shade(target, character_x(turtle) - out, character_top() - out, character_width() + 2 * out,
				character_height() + 2 * out, PICTURE_DIMMED);
		}
	draw_game_letters_centred(target, CHOICE_HEADING_Y, 1, GAME_LETTERS_OWN, heading);
	if (eight)
		for (int turtle = 0; turtle < characters(); turtle++)    /* (MOD: every one's short name, a row lower by turns;
			                                                         The Simpsons itself: its four's alone) */
			if (character_offered(turtle))
				draw_game_letters(target, character_x(turtle) + (EIGHT_WIDTH - draw_game_letters_width(short_names[turtle], 1)) / 2,
					EIGHT_NAME_Y + (turtle & 1) * 10, 1, on[turtle] ? CHOSEN_COLOUR : GAME_LETTERS_OWN, short_names[turtle]);
	for (int player = 0; player < CONSOLE_PLAYERS; player++)
	{
		const int turtle = console.choice_turtle[player];
		const int x = turtle >= 0 ? character_x(turtle) : 0;
		uint32_t colour;

		if (turtle < 0)
			continue;
		if (in == 1)
		{
			picture_frame(x, 0, CHOSEN_COLOUR);
			if (!eight)
				draw_game_letters(target, x + (PICTURE_WIDTH - draw_game_letters_width(turtle_names[turtle], 1)) / 2,
					CHOICE_NAME_Y, 1, CHOSEN_COLOUR, turtle_names[turtle]);
			else
				draw_game_letters_centred(target, EIGHT_TAGS_Y, 1, CHOSEN_COLOUR, turtle_names[turtle]);
			continue;
		}
		colour = player_colours[player];
		picture_frame(x, -drawn[turtle], colour);    /* (nested inwards, a pixel apart: clear of the heading) */
		if (console.choice_picked[player] || (console.page_frames & 16) == 0)
		{
			char cpu_tag[3] = { 'C', (char)('0' + console.choice_cpu[player]), 0 };    /* (MOD: a CPU player, its level) */
			char nes_tag[3] = { 'N', (char)('1' + player), 0 };    /* (MOD: a turtle with its NES look) */
			const char *tag = console.choice_cpu[player] && !(console.choice_nes[player] && console.choice_picked[player]
				&& (console.page_frames & 32)) ? cpu_tag
				: console.choice_cpu[player] ? "NE"    /* (MOD: a CPU player's NES look, by turns with its level) */
				: console.choice_nes[player] && console.choice_picked[player] ? nes_tag : tags[player];

			if (!eight)
				draw_game_letters(target, x + (PICTURE_WIDTH - on[turtle] * 24) / 2 + drawn[turtle] * 24 + 4, CHOICE_NAME_Y,
					1, colour, tag);
			else    /* (MOD: two to a row under the names) */
				draw_game_letters(target, x + (EIGHT_WIDTH - (on[turtle] > 1 ? 36 : 16)) / 2 + (drawn[turtle] & 1) * 20,
					EIGHT_TAGS_Y + drawn[turtle] / 2 * EIGHT_TAGS_STEP, 1, colour, tag);
		}
		drawn[turtle]++;
	}
	/* (MOD: START GAME, a button between the heading and the pictures (with four, over the line under them, once
	   lit): dim till every one in has picked, a player among them; then lit, its frame blinking, and START starts the
	   game) */
	const bool ready = console.page == PAGE_CHOICE && choice_ready() && !console.ronin && !console_choice_auto_start;

	if (console.page == PAGE_CHOICE && !console.ronin && !console_choice_auto_start && (eight || ready))
	{
		static const char label[] = "START GAME";
		const int width = draw_game_letters_width(label, 1) + 24, height = GAME_LETTER + 10;
		const int x = draw_centred_x(target, width), y = eight ? START_GAME_Y : CHOICE_JOIN_Y - 5;
		const uint32_t edge = !ready ? 0x505050u : (console.page_frames & 16) ? CHOSEN_COLOUR : 0xFFFFFFu;

		draw_fill(target, x, y, width, height, ready ? 0x203060u : 0x101010u);
		draw_fill(target, x, y, width, 1, edge);
		draw_fill(target, x, y + height - 1, width, 1, edge);
		draw_fill(target, x, y, 1, height, edge);
		draw_fill(target, x + width - 1, y, 1, height, edge);
		draw_game_letters_centred(target, y + 5, 1, ready ? GAME_LETTERS_OWN : 0x606060u, label);
		if (!eight)
			return;    /* (four pictures: the button over the line) */
	}
	/* (MOD: a CPU player being set up: its keys, and by turns the NES look; else, by turns, joining, DOWN's CPU player,
	   the NES look, and with CPU players on the choice the jump that takes them away and UP that sets them up) */
	for (int player = 0; player < CONSOLE_PLAYERS && console.page == PAGE_CHOICE; player++)
		if (console.choice_editing[player] >= 0)
		{
			char line[48];
			const int seat = console.choice_editing[player];

			if (console.choice_start_frames[player] > 0)    /* (START held: the CPU player's NES look coming) */
			{
				draw_game_letters_centred(target, CHOICE_JOIN_Y, 1, player_colours[player], "KEEP HOLDING START: NES LOOK");
				return;
			}
			if (console.choice_turtle[seat] >= 0 && console.choice_turtle[seat] < 4 && mod_nes_available()
				&& (console.page_frames / 48) % 3 == 2)
			{
				draw_game_letters_centred(target, CHOICE_JOIN_Y, 1, player_colours[player], "HOLD START FOR THE NES LOOK");
				return;
			}

			snprintf(line, sizeof(line), "CPU LEVEL %d - UP DOWN, JUMP REMOVES", console.choice_cpu[console.choice_editing[player]]);
			draw_game_letters_centred(target, CHOICE_JOIN_Y, 1, player_colours[player], line);
			return;
		}
	for (int player = 0; player < CONSOLE_PLAYERS && console.page == PAGE_CHOICE; player++)
		if (console.choice_start_frames[player] > 0)    /* (a START held: the NES look coming) */
		{
			draw_game_letters_centred(target, CHOICE_JOIN_Y, 1, player_colours[player], "KEEP HOLDING START: NES LOOK");
			return;
		}
	const bool cpu_on = console.page == PAGE_CHOICE && last_cpu() >= 0;
	const int turns = (cpu_on ? 5 : 3) + (ready ? 1 : 0), turn = (console.page_frames / 32) % turns;

	if (console.page == PAGE_CHOICE && !console.ronin && mod_nes_available() && turn == 2)
		draw_game_letters_centred(target, CHOICE_JOIN_Y, 1, GAME_LETTERS_OWN, "HOLD START FOR THE NES LOOK");
	else if (console.page == PAGE_CHOICE && in < CONSOLE_PLAYERS && !console.ronin && turn == 1
		&& cpu_players_allowed())
		draw_game_letters_centred(target, CHOICE_JOIN_Y, 1, GAME_LETTERS_OWN, "DOWN ADDS A CPU PLAYER");
	else if (turn == 0 && console.page == PAGE_CHOICE && in < CONSOLE_PLAYERS && !console.ronin)
		draw_game_letters_centred(target, CHOICE_JOIN_Y, 1, GAME_LETTERS_OWN,
			console_coins_on() ? "INSERT COIN TO PLAY" : "PRESS START TO JOIN");    /* (COINS: a coin picks) */
	else if (turn == 3 && cpu_on && !console.choice_picked[console.chooser])
		draw_game_letters_centred(target, CHOICE_JOIN_Y, 1, player_colours[console.chooser], "JUMP REMOVES A CPU PLAYER");
	else if (turn == 4 && cpu_on)
		draw_game_letters_centred(target, CHOICE_JOIN_Y, 1, GAME_LETTERS_OWN, "UP CHANGES A CPU PLAYER");
	else if (ready && turn == turns - 1)
		draw_game_letters_centred(target, CHOICE_JOIN_Y, 1, CHOSEN_COLOUR, "PRESS START TO START THE GAME");
}

/* The pause's picture: the frame it stopped at in grey, PAUSE and its lines over it in the game's letters (as
   outrunners-port's) */
void console_pause_overlay(console_picture *frame, int choice)
{
	static const char *const items[CONSOLE_PAUSE_ITEMS] = { "CONTINUE", "RESTART", "QUIT GAME" };
	const int width = TMNT_VIDEO_WIDTH + frame->left + frame->right;    /* (WIDE's sides too: Sebas) */

	for (int y = 0; y < TMNT_VIDEO_HEIGHT; y++)
		for (int x = 0; x < width; x++)
		{
			uint32_t *pixel = &frame->pixels[y * frame->stride + x];
			const uint32_t colour = *pixel;
			const uint32_t level = ((((colour >> 16) & 0xFFu) * 77u + ((colour >> 8) & 0xFFu) * 150u
				+ (colour & 0xFFu) * 29u) >> 8) * 3u / 5u;

			*pixel = level << 16 | level << 8 | level;
		}
	draw_game_letters_centred(frame, PAUSE_Y, 2, GAME_LETTERS_OWN, "PAUSE");
	for (int item = 0; item < CONSOLE_PAUSE_ITEMS; item++)
		draw_game_letters_centred(frame, PAUSE_LINES_Y + item * PAUSE_LINE_STEP, 1,
			item == choice ? CHOSEN_COLOUR : GAME_LETTERS_OWN, items[item]);
}

#define SIMPSONS_COPYRIGHT "@ KONAMI 1991"
static unsigned title_frames;           /* (MOD: the other game's title's frames, its clouds' slide) */

void menu_overlay(console_picture *frame)
{
	target = frame;
	if (game_state != GAME_STATE_ATTRACT)
		return;
	if (simpsons_title())   /* (MOD: the other game's title over the turtles', and its copyright line) */
	{
		draw_simpsons_title(frame, title_frames++);
		draw_simpsons_letters(frame, draw_centred_x(frame, draw_simpsons_letters_width(SIMPSONS_COPYRIGHT, 1)), 200, 1,
			GAME_LETTERS_OWN, SIMPSONS_COPYRIGHT);
	}
	else
		title_frames = 0u;
	switch (console.page)
	{
		case PAGE_MENU:
		case PAGE_SPLINTER_WAY:
			if (!logo_in())
				return;
			if (console.page == PAGE_MENU)
			{
				const char *names[MENU_ITEMS + 1];    /* (MOD: CROSSOVER among them, on the other game's title) */
				const int count = menu_lines();

				for (int line = 0; line < count; line++)
					names[line] = menu_item_at(line) == MENU_CROSSOVER ? "CROSSOVER" : menu_items[menu_item_at(line)];
				list(names, count, MENU_Y);
			}
			else
				list(way_items, WAY_ITEMS, MENU_Y);
			draw_small_letters_centred(frame, SIGNATURE_Y, SIGNATURE);
			break;
		case PAGE_LEVEL_SELECT:
			if (!logo_in())
				return;
			level_select_overlay();
			draw_small_letters_centred(frame, SIGNATURE_Y, SIGNATURE);
			break;
		case PAGE_OPTIONS:
			options_overlay();
			break;
		case PAGE_VIDEO:
			video_overlay();
			break;
		case PAGE_MOD:
			mod_overlay();
			break;
		case PAGE_CHEATS:
			cheats_overlay();
			break;
		case PAGE_JAPANESE:
			japanese_overlay();
			break;
		case PAGE_SOUND_TEST:
			sound_test_options_overlay();
			break;
		case PAGE_CONTROLS:
			controls_overlay();
			break;
		case PAGE_LAN:
			lan_overlay();
			break;
		case PAGE_LAN_NAME:
			lan_name_overlay();
			break;
		case PAGE_LAN_ROOMS:
			lan_rooms_overlay();
			break;
		case PAGE_LAN_ROOM:
			lan_room_overlay();
			break;
		case PAGE_CHOICE:
		case PAGE_STARTING:
			choice_overlay();
			break;
		default:
			break;
	}
}

/* For a LAN game's start (console_power_on): the menus' state as at power-on; with 'lan_game' Splinter Way's turtle
   choice, its first player the host's (the room's first device: player 1), the others coming in with START */
void menu_power_on(bool lan_game)
{
	song = 0u;
	song_frames = 0;
	sound_song = sound_effect = sound_voice = 0;
	controls_player = 0;
	controls_waiting = -1;
	controls_defaults = false;
	controls_settle = 0;
	settings_touched = false;
	forget_code();
	code_choice = 0;
	skip_title = false;
	name_at = 0;
	name_then = -1;
	lan_blink = 0;
	if (!lan_game)
		return;
	console.last_presser = 0;
	choose_turtle(MODE_SPLINTER_WAY);
}

/* MOD: The Simpsons' session over (simpsons.c): back to the menu on ARCADE, or to OPTIONS > MOD from its settings */
void menu_session_over(bool settings)
{
	g_simpsons_choice = false;
	if (settings)
		open_page(PAGE_MOD, MOD_SIMPSONS_SETTINGS);
	else
		open_page(PAGE_MENU, menu_line_of(MENU_ARCADE));
}
