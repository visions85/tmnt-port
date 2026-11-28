/**
 *    Name:        game/mod_simpsons_api.h
 *    Description: MOD: what this game sees of the other game's library  (runtime/src/mod_simpsons_game.c): its
 *                 controls, its status, its restart, its EEPROM and, for tests, its own control scripts and frame
 *                 hashes
 *
 *    The library includes it with that game's own headers, and this game's runtime (mod_attract.c) with its own:
 *    standard types only, so that neither game's headers meet the other's (they have names in common).
 */
#ifndef MOD_SIMPSONS_API_H
#define MOD_SIMPSONS_API_H

#include <stddef.h>
#include <stdint.h>

#define MOD_SIMPSONS_SEATS        4     /* its cabinet's four places: 0 Marge, 1 Homer, 2 Bart, 3 Lisa (the Japanese
	                                   set's cabinet two, each its player's pick of the four) */
#define MOD_SIMPSONS_EEPROM_SIZE  128   /* its ER5911's cells, as its board keeps them (SIMPSONS_EEPROM_SIZE) */

/* its sets, each its own library (runtime/src/mod_attract.c): MAME's simpsons (4 Players World) and simpsons2pj
   (2 Players Japan) */
enum { MOD_SIMPSONS_WORLD, MOD_SIMPSONS_JAPAN, MOD_SIMPSONS_VERSIONS };

/* MOD: the Japanese set's features its World set can take (OPTIONS > MOD > JAPANESE FEATURES), each a bit, as the World
   decompilation's game/japanese.h has them (JAPANESE_*: its library takes them, mod_simpsons_set_features); its
   program takes them before a game, never during one. CHARACTER CHOICE is the console's alone (console/simpsons.c) */
enum
{
	MOD_SIMPSONS_JAPANESE_SCORES = 1u << 0, MOD_SIMPSONS_JAPANESE_LIFE_REFILL = 1u << 1,
	MOD_SIMPSONS_JAPANESE_LIFE_BONUS = 1u << 2, MOD_SIMPSONS_JAPANESE_BONUS_GAMES = 1u << 3,
	MOD_SIMPSONS_JAPANESE_LIFE_OVER_FULL = 1u << 4, MOD_SIMPSONS_JAPANESE_FOOD_BY_BUTTON = 1u << 5,
	MOD_SIMPSONS_JAPANESE_WEAPONS_IN_AIR = 1u << 6, MOD_SIMPSONS_JAPANESE_WEAPON_DAMAGE = 1u << 7,
	MOD_SIMPSONS_JAPANESE_HAT_THROWERS = 1u << 8, MOD_SIMPSONS_JAPANESE_BOSSES = 1u << 9,
	MOD_SIMPSONS_JAPANESE_ITEM_BOXES = 1u << 10, MOD_SIMPSONS_JAPANESE_ATOMIC_BOMBS = 1u << 11,
	MOD_SIMPSONS_JAPANESE_STRONGBOX = 1u << 12, MOD_SIMPSONS_JAPANESE_OBSTACLES = 1u << 13,
	MOD_SIMPSONS_JAPANESE_SMITHERS_FRUIT = 1u << 14, MOD_SIMPSONS_JAPANESE_CHARACTER_CHOICE = 1u << 15,
	MOD_SIMPSONS_JAPANESE_ENDING_CAST = 1u << 16, MOD_SIMPSONS_JAPANESE_ENEMIES = 1u << 17,
	MOD_SIMPSONS_JAPANESE_FOOD_VALUES = 1u << 18, MOD_SIMPSONS_JAPANESE_PLAYER_MOVES = 1u << 19,
	MOD_SIMPSONS_JAPANESE_GAME_ENDS = 1u << 20,
	MOD_SIMPSONS_JAPANESE_COUNT = 21,
	MOD_SIMPSONS_JAPANESE_ALL = (1u << 21) - 1u
};

/* a seat's controls, active high (its board's are active low) */
enum
{
	MOD_SIMPSONS_LEFT = 0x01, MOD_SIMPSONS_RIGHT = 0x02, MOD_SIMPSONS_UP = 0x04, MOD_SIMPSONS_DOWN = 0x08,
	MOD_SIMPSONS_ATTACK = 0x10, MOD_SIMPSONS_JUMP = 0x20, MOD_SIMPSONS_START = 0x80
};

typedef struct
{
	uint8_t players[MOD_SIMPSONS_SEATS];    /* each seat's controls held (MOD_SIMPSONS_*) */
	uint8_t coins;                          /* bit n: seat n's coin slot */
	uint8_t service;                        /* its test mode's switch held */
} mod_simpsons_controls;

typedef struct
{
	uint64_t frame;              /* its frames since its last power-on */
	uint8_t seats;               /* its cabinet's seats: 4 (the World set's), 2 (the Japanese set's) */
	uint8_t game_mode;           /* its 4800: 0 the test mode, 1 the attract, 2 a game (3 and 4 the test mode's) */
	uint8_t in_attract;          /* its 4811 */
	uint8_t players_playing;     /* bit n, seat n in the game (the World set's 4850, the Japanese set's 4853) */
	uint8_t characters;          /* its 4850: bit n, character n in the game (0 Marge, 1 Homer, 2 Bart, 3 Lisa) */
	uint8_t choosing;            /* bit n, seat n choosing its character (the Japanese set's own choice) */
	uint16_t credits;            /* its 4837 */
} mod_simpsons_status;

#endif
