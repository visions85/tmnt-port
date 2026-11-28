/**
 *    Name:        mod_characters.c
 *    Description: MOD: eight characters to choose from. Each player's character, and the extra characters'
 *                 animations in place of a turtle's
 *
 *    A character is 0-3 (the four turtles) or 4-7 (the extra ones, built by mod/tools/build_simpsons.py into
 *    assets/simpsons/). An extra character plays with a turtle's moves, timing and boxes (character & 3) and
 *    shows its own sprites: its animation set is a copy of that turtle's, at MOD_DATA, whose frames point at
 *    its own sprite lists, so an address in the turtle's set becomes one in the copy by adding a constant.
 *    MOD_DATA starts with a record a character (RECORD bytes): the copy, the turtle's set's start and end in
 *    the program, the character's portrait, a sprite list's address and its count, and its icon (the palette
 *    row in the high word, the code of a sprite of two cells across in the low one), then its combos and its walking
 *    speeds, tables as the game's code reads a turtle's. After the four records, the attract mode's extra profiles:
 *    how many, then a text as the game types one and a still animation, its picture, each.
 */
#include "game/assets.h"
#include "game/data.h"
#include "tmnt/machine.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RECORD 40u
#define PROFILES (MOD_DATA + 4u * RECORD)       /* after the four characters' records */

uint8_t mod_player_character[8] = { 0, 1, 2, 3, 4, 5, 6, 7 };       /* (MOD: eight seats, each a character of its own) */

static uint8_t g_weapon[8], g_weapon_uses[8], g_weapon_using[8];
static uint32_t g_show_next[8];         /* the animation the player's next one is, whatever is asked for (0: none) */

/* the goon holds the player (objects/mod_goon.c): the frame it last said so, plus one (0: it does not). It says
   so every frame it holds, so a goon that goes without letting go holds for no longer */
static uint64_t g_held_by_goon[8];

void mod_set_held_by_goon(uint32_t player, int held)
{
	g_held_by_goon[player & 7u] = held ? tmnt_board.frame + 1u : 0u;
}

static int held_by_goon(uint32_t player)
{
	const uint64_t said = g_held_by_goon[player & 7u];

	return said != 0u && tmnt_board.frame + 1u - said <= 2u;
}

/* whether one of the other game's enemies holds the player now (objects/mod_moves.c: its hold as there) */
int mod_held_by_goon(uint32_t player)
{
	return held_by_goon(player);
}

static uint32_t read32(uint32_t address)
{
	const uint8_t *data = assets_data_at(address);

	return data ? (uint32_t)data[0] << 24 | (uint32_t)data[1] << 16 | (uint32_t)data[2] << 8 | data[3] : 0u;
}

static unsigned mod_data8(uint32_t address)
{
	const uint8_t *data = assets_data_at(address);

	return data ? data[0] : 0u;
}

int mod_characters_available(void)
{
	return assets_data_at(MOD_DATA) != NULL;
}

/* How many characters there are to choose from */
int mod_character_count(void)
{
	return mod_characters_available() ? 8 : 4;
}

void mod_set_player_character(unsigned player, unsigned character)
{
	if (player < 8u && (int)character < mod_character_count())
	{
		mod_player_character[player] = (uint8_t)character;
		g_weapon[player] = 0u;
	}
}

/* ---- the weapon an extra character has picked up (objects/mod_pickups.c): the other game's kind of it (6 the mop,
   7 the hammer, 8 the slingshot; 0 none), and the uses it has left ---- */

/* the team-ups' block: its address after the players' blows' (mod/tools/build_simpsons.py, team_block); 0 without */
uint32_t mod_team_block(void)
{
	return mod_characters_available() ? read32(PROFILES + 4u + 8u * 8u + 8u + 4u * MOD_GOON_TYPES) : 0u;
}

/* the turtles' sets for carrying a thing: its address after the team-ups' (mod/tools/build_simpsons.py,
   turtle_carry_block); 0 without, where their pictures were not made: a turtle carries as it walks */
static uint32_t carry_block(void)
{
	return mod_characters_available() ? read32(PROFILES + 4u + 8u * 8u + 8u + 4u * MOD_GOON_TYPES + 4u) : 0u;
}

/* whether the turtles have their pictures of carrying a thing overhead */
bool mod_turtle_carry_pictures(void)
{
	return carry_block() != 0u;
}

/* the turtles' sets with a weapon in hand: its address after the carrying sets' (mod/tools/build_simpsons.py,
   turtle_weapon_block); 0 without, where their pictures were not made */
static uint32_t weapon_block(void)
{
	return mod_characters_available() ? read32(PROFILES + 4u + 8u * 8u + 8u + 4u * MOD_GOON_TYPES + 8u) : 0u;
}

/* the turtles' NES look (the NES game TMNT II's pictures of them): its address after the weapons' (mod/tools/
   build_simpsons.py, nes_turtle_block; each turtle's set's start and end and its copy); 0 without, where their
   pictures were not made (mod/tools/nes_turtles.py) */
static uint32_t nes_block(void)
{
	return mod_characters_available() ? read32(PROFILES + 4u + 8u * 8u + 8u + 4u * MOD_GOON_TYPES + 12u) : 0u;
}

/* the extra characters' own animations as their game shows them: its address after the NES look's (mod/tools/
   build_simpsons.py, own_moves_block); 0 without */
static uint32_t own_block(void)
{
	return mod_characters_available() ? read32(PROFILES + 4u + 8u * 8u + 8u + 4u * MOD_GOON_TYPES + 16u) : 0u;
}

#define OWN_ANIMATIONS 96u      /* (a set's table: the other game's animation numbers 0 to 95) */
#define OWN_SETS (1u + MOD_HELD_KINDS)

/* an extra character's table of its own animations for one of its sets: 0 its set, 1 + a thing in hand less 6 (the
   mop, the hammer, the slingshot, an animal, a thing) its set with that in hand; 0 without */
static uint32_t own_set_table(unsigned character, unsigned set)
{
	const uint32_t block = own_block();

	if (block == 0u || character < 4u || character >= 8u || set >= OWN_SETS)
		return 0u;
	return read32(block + 4u * (OWN_SETS * (character - 4u) + set));
}

/* the character's own animation the turtle's code shows in place of 'animation' (the turtle's, in a slot of its set)
   in a set of the character's, the slot (its routine and state) 'routine_state' first; 0 if none */
static uint32_t own_in_place(unsigned character, unsigned set, uint32_t animation, uint32_t routine_state)
{
	const uint32_t table = own_set_table(character, set);
	uint32_t pairs, count, found = 0u;

	if (table == 0u)
		return 0u;
	pairs = table + 4u * OWN_ANIMATIONS;
	count = read32(pairs);
	for (uint32_t index = 0; index < count && index < 64u; index++)
	{
		const uint32_t at = pairs + 4u + 12u * index;

		if (read32(at + 4u) != animation)
			continue;
		if ((read32(at) >> 16) == (routine_state & 0xFFFFu))
			return read32(at + 8u);
		if (found == 0u)
			found = read32(at + 8u);
	}
	return found;
}

static bool g_nes[8];   /* the seats whose turtle has its NES look (the choice: START held on it) */

void mod_set_player_nes(unsigned player, int on)
{
	g_nes[player & 7u] = on != 0;
}

int mod_player_nes(unsigned player)
{
	return g_nes[player & 7u];
}

/* whether the turtles' NES look was made */
int mod_nes_available(void)
{
	return nes_block() != 0u;
}

/* a turtle's record with the weapon (6 to 8): its set's start and end, its copy, how long into the weapon's use it
   strikes or shoots, its attacks' table (12 of: its attack animation in the program, the use shown in its place);
   0 for a weapon it has no pictures with */
static uint32_t turtle_weapon(unsigned character, unsigned weapon)
{
	uint32_t record;

	if (character >= 4u || weapon < 6u || weapon > 8u || weapon_block() == 0u)
		return 0u;
	record = weapon_block() + 20u * (4u * (weapon - 6u) + character);
	return read32(record + 8u) != 0u ? record : 0u;
}

bool mod_turtle_weapon_pictures(unsigned weapon)
{
	return turtle_weapon(0u, weapon) != 0u;
}

unsigned mod_turtle_weapon_delay(unsigned weapon)
{
	const uint32_t record = turtle_weapon(0u, weapon);

	return record != 0u ? read32(record + 12u) : 0u;
}

uint32_t mod_pickups_block(void)
{
	return mod_characters_available() ? read32(PROFILES + 4u + 8u * 8u + 4u) : 0u;
}

unsigned mod_weapon(uint32_t player)
{
	return g_weapon[player & 7u];
}

void mod_take_weapon(uint32_t player, unsigned weapon)
{
	player &= 7u;
	/* (a turtle takes the slingshot, whose pellet is a thing of its own, a weapon it has pictures with in hand (the
	   mop), and what is carried over the head) */
	if (mod_pickups_block() == 0u || weapon < 6u || weapon > MOD_HELD_OBSTACLE
		|| (mod_player_character[player] < 4u && weapon < 8u && !mod_turtle_weapon_pictures(weapon)))
		return;
	g_weapon[player] = (uint8_t)weapon;
	g_weapon_uses[player] = (uint8_t)read32(mod_pickups_block() + MOD_PICKUPS_WEAPONS + 16u * (weapon - 6u) + 8u);
	g_weapon_using[player] = 0u;
}

void mod_lose_weapon(uint32_t player)
{
	g_weapon[player & 7u] = 0u;
}

/* An attack of the player's starts: the weapon in its hand (0: none) is used. The
   other game counts the slingshot's shots only: the mop and the hammer last until they are thrown away */
unsigned mod_weapon_used(uint32_t player)
{
	player &= 7u;
	if (g_weapon[player] == 0u)
		return 0u;
	g_weapon_using[player] = 1u;
	if (g_weapon[player] == 8u && g_weapon_uses[player] != 0u)
		g_weapon_uses[player]--;
	return g_weapon[player];
}

unsigned mod_weapon_uses(uint32_t player)
{
	return g_weapon_uses[player & 7u];
}

/* The next animation the player starts is this one (mod_animation) */
void mod_show_next(uint32_t player, uint32_t animation)
{
	g_show_next[player & 7u] = animation;
}

/* The turtle whose moves the player's character has */
uint32_t mod_turtle_of(uint32_t player)
{
	return mod_player_character[player & 7u] & 3u;
}

/* The animation a player's character shows where its turtle would show 'animation', in its slot 'routine_state' (the
   object's routine and state) */
uint32_t mod_animation(uint32_t player, uint32_t animation, uint32_t routine_state)
{
	const unsigned character = mod_player_character[player & 7u];
	uint32_t record, copy, start, end, armed, own;
	unsigned set_number = 0u;

	/* a turtle with its NES look: its own set's copy with the NES game's pictures (mod/tools/build_simpsons.py,
	   nes_turtle_block), whatever it holds; held by one of the goons, its flinch, (4, 0), with nothing else drawn */
	if (character < 4u && g_nes[player & 7u] && nes_block() != 0u)
	{
		const uint32_t own = nes_block() + 12u * character;

		start = read32(own);
		end = read32(own + 4u);
		if (held_by_goon(player) && mod_goon_block() != 0u)
			animation = read32(read32(start + 16u));
		return animation >= start && animation < end ? animation - start + read32(own + 8u) : animation;
	}

	/* a player the goon holds: for the turtle's animation held by a Foot soldier, who is drawn in it, a turtle shows
	   it without him, and an extra character, whom the goon's own animation shows held, one with nothing to see
	   (the goon's block has the three for each turtle, after its animations, its behaviour and 8 bytes more) */
	if (held_by_goon(player) && mod_goon_block() != 0u)
	{
		const uint32_t held = mod_goon_block() + 4u + 4u * read32(mod_goon_block()) + 96u;

		for (unsigned turtle = 0; turtle < 4u; turtle++)
			if (read32(held + 12u * turtle) == animation)
				return read32(held + 12u * turtle + (character < 4u ? 4u : 8u));
	}
	/* a turtle carrying a thing overhead (objects/mod_pickups.c): its own set's copy with its pictures of carrying it,
	   standing, walking and throwing (mod/tools/build_simpsons.py, turtle_carry_block), where they were made */
	if (character < 4u && g_weapon[player & 7u] >= MOD_HELD_ANIMAL && carry_block() != 0u)
	{
		const uint32_t own = carry_block() + 12u * character;

		start = read32(own);
		end = read32(own + 4u);
		return animation >= start && animation < end ? animation - start + read32(own + 8u) : animation;
	}
	/* a turtle with a weapon in hand that it has pictures with: its own set's copy with them, standing, walking and
	   jumping with it and every attack the weapon's use (mod/tools/build_simpsons.py, turtle_weapon_block) */
	if ((armed = turtle_weapon(character, g_weapon[player & 7u])) != 0u)
	{
		for (unsigned move = 0; move < 12u; move++)    /* (an attack: the weapon's use) */
			if (read32(read32(armed + 16u) + 8u * move) == animation && animation != 0u)
				return read32(read32(armed + 16u) + 8u * move + 4u);
		start = read32(armed);
		end = read32(armed + 4u);
		return animation >= start && animation < end ? animation - start + read32(armed + 8u) : animation;
	}
	if (character < 4u || !mod_characters_available())
		return animation;
	record = MOD_DATA + RECORD * (character - 4u);
	copy = read32(record);
	/* an animation of the character's shown once in place of the one asked for: its taking of a thing, its throwing
	   one away (objects/mod_pickups.c) */
	if (g_show_next[player & 7u] != 0u)
	{
		const uint32_t shown = g_show_next[player & 7u];

		g_show_next[player & 7u] = 0u;
		return shown;
	}
	/* with a weapon in hand, the character's set with that weapon. The slingshot's last shot is shown with it; the
	   animation after that one is without it, and it is gone */
	if (g_weapon[player & 7u] != 0u && character >= 4u)
	{
		const uint32_t set = mod_pickups_block() + MOD_PICKUPS_SETS
			+ MOD_PICKUPS_SET * (MOD_HELD_KINDS * (character - 4u) + (g_weapon[player & 7u] - 6u));

		if (!g_weapon_using[player & 7u] && g_weapon[player & 7u] == 8u && g_weapon_uses[player & 7u] == 0u)
			g_weapon[player & 7u] = 0u;
		else
		{
			copy = read32(set);
			set_number = 1u + (g_weapon[player & 7u] - 6u);
		}
		g_weapon_using[player & 7u] = 0u;
	}
	/* (its own animation, as its game shows it, where it has one for the slot: standing, walking, its attacks) */
	if ((own = own_in_place(character, set_number, animation, routine_state)) != 0u)
		return own;
	start = read32(record + 4u);
	end = read32(record + 8u);
	return animation >= start && animation < end ? animation - start + copy : animation;
}

/* An extra character's own animation 'number' (the other game's animation number: mod/tools/mapping.py, OWN_MOVES and
   OWN_ARMED), with the thing in its hand where it has its own with it; 0 for a turtle or one not made */
uint32_t mod_own_animation(uint32_t player, unsigned number)
{
	const unsigned character = mod_player_character[player & 7u];
	const unsigned held = g_weapon[player & 7u];
	uint32_t table, at = 0u;

	if (character < 4u || number >= OWN_ANIMATIONS)
		return 0u;
	if (held >= 6u && held <= MOD_HELD_OBSTACLE && (table = own_set_table(character, 1u + (held - 6u))) != 0u)
		at = read32(table + 4u * number);
	if (at == 0u && (table = own_set_table(character, 0u)) != 0u)
		at = read32(table + 4u * number);
	return at;
}

/* An extra character's own animation of the turtle's slot 'routine_state' (an attack: 0300 and its move), with the
   thing in its hand; 0 for a turtle or none */
uint32_t mod_own_slot_animation(uint32_t player, uint32_t routine_state)
{
	const unsigned character = mod_player_character[player & 7u];
	const unsigned held = g_weapon[player & 7u];
	const uint32_t table = own_set_table(character, held >= 6u && held <= MOD_HELD_OBSTACLE ? 1u + (held - 6u) : 0u);
	uint32_t pairs, count;

	if (character < 4u || table == 0u)
		return 0u;
	pairs = table + 4u * OWN_ANIMATIONS;
	count = read32(pairs);
	for (uint32_t index = 0; index < count && index < 64u; index++)
		if ((read32(pairs + 4u + 12u * index) >> 16) == (routine_state & 0xFFFFu))
			return read32(pairs + 4u + 12u * index + 8u);
	return 0u;
}

/* An extra character's portrait: its sprite list (entries as the game's, from the middle of the picture's bottom
   edge) and how many sprites it has; 0 for a turtle */
uint32_t mod_portrait(unsigned character, unsigned *count)
{
	*count = 0;
	if (character < 4u || character >= 8u || !mod_characters_available())
		return 0u;
	*count = read32(MOD_DATA + RECORD * (character - 4u) + 16u);
	return read32(MOD_DATA + RECORD * (character - 4u) + 12u);
}

/* An extra character's icon for its player's box: the code of its two cells and their palette row; 0 for a turtle */
uint32_t mod_icon(unsigned character, unsigned *row)
{
	uint32_t icon;

	*row = 0;
	if (character < 4u || character >= 8u || !mod_characters_available())
		return 0u;
	icon = read32(MOD_DATA + RECORD * (character - 4u) + 20u);
	*row = icon >> 16;
	return icon & 0xFFFFu;
}

/* An extra character's table in place of its turtle's: 'at' is where its address is in the character's record */
static uint32_t own_table(uint32_t player, uint32_t at, uint32_t turtles)
{
	const unsigned character = mod_player_character[player & 7u];

	if (character < 4u || !mod_characters_available())
		return turtles;
	return read32(MOD_DATA + RECORD * (character - 4u) + at);
}

/* The combos a player's character has, where its turtle has 'table' */
uint32_t mod_combos(uint32_t player, uint32_t table)
{
	return own_table(player, 24u, table);
}

/* An extra character's walking speeds (0 for a turtle: its own, by its kind) */
uint32_t mod_walk_speeds(uint32_t player)
{
	return own_table(player, 28u, 0u);
}

/* The combo a player's attack starts, where a turtle takes one of four at random ('random'): an extra character
   takes its combos in turn, the third one ending on its last move, and starts over when a swing misses */
static uint8_t g_rounds[8];

uint32_t mod_combo_choice(uint32_t player, uint32_t random)
{
	if (mod_player_character[player & 7u] < 4u || !mod_characters_available())
		return random;
	return g_rounds[player & 7u]++ % 3u;
}

void mod_combo_missed(uint32_t player)
{
	g_rounds[player & 7u] = 0u;
}

/* Whether a player's character has its own moves (an extra character, its assets there) */
int mod_own_moves(uint32_t player)
{
	return mod_player_character[player & 7u] >= 4u && mod_characters_available();
}

/* How fast a jump's speed changes a frame in an attack in the air: the turtles' 0x40, an extra character's as there:
   the jump kick's 0x60 (the turtle game's move 8), the attack from high 0x40 and from low 0x30
   (player_jump_attack_settings) */
uint32_t mod_air_gravity(uint32_t player, uint32_t move)
{
	if (!mod_own_moves(player))
		return 0x40u;
	return move == 8u ? 0x60u : move == 0xBu ? 0x30u : 0x40u;
}

/* The quick presses of the stick: every frame, with whether the player pressed a direction on it. A press within
   12 frames of the one before is a quick one, up to four */
static uint8_t g_since_press[8] = { 14, 14, 14, 14, 14, 14, 14, 14 }, g_quick_presses[8], g_flurries[8];
static uint8_t g_flurried[8];   /* the player's attack on the ground is the one after four quick presses */

void mod_track_presses(uint32_t player, uint32_t pressed)
{
	player &= 7u;
	if (g_since_press[player] < 14u)
		g_since_press[player]++;
	if (pressed)
	{
		if (g_since_press[player] <= 12u && g_quick_presses[player] < 4u)
			g_quick_presses[player]++;
		g_since_press[player] = 0u;
	}
}

/* An attack starts on the ground: 0, or the move an extra character goes straight to after four quick presses, the
   last of them under 8 frames ago (its combo's third move; every eighth time its last) */
uint32_t mod_flurry_move(uint32_t player)
{
	player &= 7u;
	g_flurried[player] = 0u;
	if (!mod_own_moves(player) || g_since_press[player] >= 8u || g_quick_presses[player] < 4u)
		return 0u;
	g_flurried[player] = 1u;
	g_quick_presses[player] = 0u;
	if (++g_flurries[player] >= 8u)
	{
		g_flurries[player] = 0u;
		return 4u;
	}
	return 2u;
}

/* What an extra character's blow is in its own game, for that game's enemies here: what it takes of an enemy's life
   there (the high byte) and its kind (the low: 11 and 12 ordinary, 13 sends flying, 14 knocks down), by the turtle
   game's move it is (0, 1, 2 and 4 its combo's four; 8 the jump kick; 9 and 10 an attack from high in a jump, 11
   from low). 0 for a turtle's, which is of no kind of that game's. The combo's and the jump attacks' are that
   program's tables' (the block mod/tools/build_simpsons.py writes after the enemies'); the others its code's. */
#define MOD_BLOWS_SLOT (MOD_GOON_TYPES - 1u)     /* (after the enemies' blocks' addresses: mod_goon_block_of) */
/* ... and what a move of the turtle game's is as that game's blow, whoever makes it (a turtle's on the other game's
   stages, where every player's blow is as there: src/objects/mod_goon.c, player_blow): its combo's, its jump kick and
   its jump attacks, without an extra character's weapon or flurry. 0 without the table. */
uint32_t mod_blow_of_move(uint32_t move)
{
	static const uint8_t k_combo[5] = { 0, 1, 2, 2, 3 };
	const uint32_t blows = mod_characters_available() ? read32(PROFILES + 4u + 8u * 8u + 8u + 4u * MOD_BLOWS_SLOT) : 0u;
	unsigned which;

	if (!blows)
		return 0u;
	if (move == 8u)
		return 0x0C13u;
	which = move == 9u || move == 10u ? 4u : move == 11u ? 5u : move < 5u ? k_combo[move] : 0u;
	return ((uint32_t)mod_data8(blows + 2u * which) << 8) | mod_data8(blows + 2u * which + 1u);
}

uint32_t mod_blow(uint32_t player, uint32_t move)
{
	static const uint8_t k_combo[5] = { 0, 1, 2, 2, 3 };    /* (the turtle's move behind it, 3, as the third) */
	const uint32_t blows = mod_characters_available() ? read32(PROFILES + 4u + 8u * 8u + 8u + 4u * MOD_BLOWS_SLOT) : 0u;
	unsigned which;

	player &= 7u;
	if (!mod_own_moves(player) || !blows)
		return 0u;
	if (g_weapon[player] == 6u || g_weapon[player] == 7u)      /* (a swing; harder in the Japanese set: WEAPON DAMAGE) */
		return mod_japanese(MOD_SIMPSONS_JAPANESE_WEAPON_DAMAGE) ? 0x0C13u : 0x0813u;
	if (move == 8u)
		return 0x0C13u;
	if (move < 5u && g_flurried[player])
		return 0x0414u;
	which = move == 9u || move == 10u ? 4u : move == 11u ? 5u : move < 5u ? k_combo[move] : 0u;
	return ((uint32_t)mod_data8(blows + 2u * which) << 8) | mod_data8(blows + 2u * which + 1u);
}

/* The other game's program's step for a zoom (10 to FF; 40 the sprite's own size), in 256ths: how far from a zoomed
   object's place the middle of one of its sprites goes for each pixel it is from it at its own size. From that
   program's table (after the blows, in their block); without it, what the zoom makes of a pixel. */
uint32_t mod_zoom_step(unsigned zoom)
{
	const uint32_t blows = mod_characters_available() ? read32(PROFILES + 4u + 8u * 8u + 8u + 4u * MOD_BLOWS_SLOT) : 0u;

	zoom = zoom < 0x10u ? 0x10u : zoom > 0xFFu ? 0xFFu : zoom;
	if (!blows)
		return 0x4000u / zoom;
	return ((uint32_t)mod_data8(blows + 12u + 2u * (zoom - 0x10u)) << 8) | mod_data8(blows + 12u + 2u * (zoom - 0x10u) + 1u);
}

/* Players 5 to 8's markers (5UP to 8UP, made by the converter from the 1UP marker): the animation of seat 4 to 7's,
   after the zoom steps in the blows' block; 0 without it (assets converted before it was there) */
uint32_t mod_seat_marker(unsigned seat)
{
	const uint32_t blows = mod_characters_available() ? read32(PROFILES + 4u + 8u * 8u + 8u + 4u * MOD_BLOWS_SLOT) : 0u;
	uint32_t animation;

	if (!blows || seat < 4u || seat >= 8u)
		return 0u;
	animation = read32(blows + 12u + 480u + 4u * (seat - 4u));
	if (animation != blows + 12u + 480u + 16u + 34u * (seat - 4u))
		return 0u;
	return animation;
}

/* The attract mode's profiles: the game's six, then the extra characters'. How many there are; an extra one's
   text or animation (what: 0 or 1) by the profile's number, from 6 */
uint32_t mod_profile_count(void)
{
	return mod_characters_available() ? 6u + read32(PROFILES) : 6u;
}

uint32_t mod_profile(uint32_t number, uint32_t what)
{
	return read32(PROFILES + 4u + 8u * (number - 6u) + 4u * (what & 1u));
}

/* For tests: the profile the attract mode shows next, from the environment (TMNT_PROFILE=9); else the one it would */
uint32_t mod_profile_forced(uint32_t number)
{
	const char *text = getenv("TMNT_PROFILE");
	const uint32_t forced = text ? (uint32_t)strtoul(text, NULL, 10) : number;

	return forced < mod_profile_count() ? forced : number;
}

/* An extra character's small head whole, for the title: its sprite list (from the middle of its foot) and how many
   sprites it has; 0 for a turtle */
uint32_t mod_head(unsigned character, unsigned *count)
{
	*count = 0;
	if (character < 4u || character >= 8u || !mod_characters_available())
		return 0u;
	*count = read32(MOD_DATA + RECORD * (character - 4u) + 36u);
	return read32(MOD_DATA + RECORD * (character - 4u) + 32u);
}

/* The goon's block (mod/tools/build_simpsons.py, goon_block): its animations and the other game's behaviour record;
   0 when the assets have none */
uint32_t mod_goon_block(void)
{
	return mod_characters_available() ? read32(PROFILES + 4u + 8u * 8u) : 0u;
}

/* The block of a goon of another type (1 the one with a hat, 2 with an umbrella, 3 with a shovel, 4 with bombs, 5 the fat one, 6 to 8 the fat ones that grab, strike, grab and jump, 9 the zombie, 10 the lumberjack, 11 the gorilla, 12 the
   one-eared rabbit, 13 to 15 the ninjas), after the
   pickups' block's address; 0 when the data has none */
uint32_t mod_goon_block_of(unsigned type)
{
	if (type == 0u)
		return mod_goon_block();
	if (type >= MOD_JAPANESE_TYPES)         /* (the Japanese features' pictures: runtime/src/mod_japanese.c) */
		return mod_japanese_block(type - MOD_JAPANESE_TYPES);
	return mod_characters_available() && type < MOD_GOON_TYPES ? read32(PROFILES + 4u + 8u * 8u + 8u + 4u * (type - 1u)) : 0u;
}

/* ---- the show's colours, or that game's (data.h, mod_set_show_colours) ---- */
static uint8_t *g_twins_file;
static uint16_t *g_twin_of;             /* (a cell's twin's number among the file's, and 1; 0 none) */
static const uint8_t *g_twin_cells;
static const uint8_t *g_off_rows;       /* (page, row, 32 bytes, each) */
static unsigned g_off_count;
static uint8_t *g_on_rows;              /* (... and those rows as palette.bin has them) */
static int g_show_colours = 1;

static void apply_rows(void)
{
	const bool on = mod_show_colours() != 0;

	for (unsigned each = 0; each < g_off_count; each++)
	{
		const uint8_t *entry = g_off_rows + 34u * each;
		const size_t at = (size_t)(16u * entry[0] + entry[1]) * 32u;

		if (at + 32u <= sizeof(mod_palette))
			memcpy(mod_palette + at, on ? g_on_rows + 32u * each : entry + 2, 32u);
	}
}

void mod_twins_load(const char *path)
{
	FILE *file = fopen(path, "rb");
	long size;
	uint32_t count;

	free(g_twins_file);
	free(g_twin_of);
	free(g_on_rows);
	g_twins_file = NULL;
	g_twin_of = NULL;
	g_on_rows = NULL;
	g_off_count = 0;
	if (!file)
		return;
	if (fseek(file, 0, SEEK_END) != 0 || (size = ftell(file)) < 8 || fseek(file, 0, SEEK_SET) != 0
		|| !(g_twins_file = malloc((size_t)size)) || fread(g_twins_file, 1, (size_t)size, file) != (size_t)size
		|| memcmp(g_twins_file, "TWN1", 4) != 0)
	{
		fclose(file);
		free(g_twins_file);
		g_twins_file = NULL;
		return;
	}
	fclose(file);
	count = (uint32_t)g_twins_file[4] << 24 | (uint32_t)g_twins_file[5] << 16 | (uint32_t)g_twins_file[6] << 8 | g_twins_file[7];
	if ((long)(8u + 130u * count + 6u) > size || !(g_twin_of = calloc(3u * GAME_SPRITES_SIZE / 128u, sizeof(uint16_t))))
		return;
	g_twin_cells = g_twins_file + 8;
	for (uint32_t each = 0; each < count && each < 0xFFFFu; each++)
	{
		const unsigned cell = (unsigned)g_twin_cells[130u * each] << 8 | g_twin_cells[130u * each + 1];

		if (cell < 3u * GAME_SPRITES_SIZE / 128u)
			g_twin_of[cell] = (uint16_t)(each + 1u);
	}
	{
		const uint8_t *rows = g_twins_file + 8u + 130u * count;

		if (memcmp(rows, "OFF1", 4) == 0)
		{
			g_off_count = (unsigned)rows[4] << 8 | rows[5];
			if ((long)(rows + 6 - g_twins_file) + 34L * g_off_count > size || !(g_on_rows = malloc(32u * g_off_count + 1u)))
				g_off_count = 0;
			g_off_rows = rows + 6;
			for (unsigned each = 0; each < g_off_count; each++)
			{
				const size_t at = (size_t)(16u * g_off_rows[34u * each] + g_off_rows[34u * each + 1]) * 32u;

				if (at + 32u <= sizeof(mod_palette))
					memcpy(g_on_rows + 32u * each, mod_palette + at, 32u);
			}
		}
	}
	apply_rows();
}

void mod_set_show_colours(int on)
{
	g_show_colours = on != 0;
	apply_rows();
	mod_stage_show_colours();
}

int mod_show_colours(void)
{
	const char *text = getenv("TMNT_COLORS");

	if (text && *text)
		return strcmp(text, "original") != 0;
	return g_show_colours;
}

const uint8_t *mod_cell_pixels(int cell)
{
	if (g_twin_of && cell >= 0 && cell < 3 * GAME_SPRITES_SIZE / 128 && g_twin_of[cell] && !mod_show_colours())
		return g_twin_cells + 130u * (g_twin_of[cell] - 1u) + 2u;
	return &mod_sprites[(size_t)cell * 128u];
}

/* The other game's enemies on the turtles' stages and the Foot soldiers on the other game's: the console version's
   OPTIONS > MOD > CROSS-GAME ENEMIES (mod_set_cross_enemies: 1 on, 0 off), -1 till it says (TMNT Arcade: the
   other game's enemies off, the Foot soldiers on, as before the console had the switch). The environment still
   forces either, for tests: TMNT_GOONS=1 or 0, TMNT_NO_FOOT=1 */
static int g_cross_enemies = -1;

void mod_set_cross_enemies(int on)
{
	g_cross_enemies = on != 0;
}

/* Whether the other game's enemies come in on the turtles' stages (objects/mod_goon.c) */
int mod_goons_wanted(void)
{
	const char *text = getenv("TMNT_GOONS");

	if (text && *text)
		return *text != '0';
	return g_cross_enemies > 0;
}

/* Whether Foot soldiers come in on the other game's stages (objects/mod_goon.c, foot_arrivals) */
int mod_foot_wanted(void)
{
	return !getenv("TMNT_NO_FOOT") && g_cross_enemies != 0;
}

/* The characters the players start with, from the environment (TMNT_CHARACTERS=4,5,6,7): for tests */
void mod_characters_from_environment(void)
{
	const char *text = getenv("TMNT_CHARACTERS");

	for (unsigned player = 0; text && *text && player < 8u; player++)
	{
		mod_set_player_character(player, (unsigned)strtoul(text, (char **)&text, 10));
		if (*text == ',')
			text++;
	}
	/* (... and the seats whose turtle has its NES look, TMNT_NES=1,3: seats 1 to 8) */
	for (text = getenv("TMNT_NES"); text && *text; )
	{
		const unsigned long seat = strtoul(text, (char **)&text, 10);

		if (seat >= 1u && seat <= 8u)
			g_nes[seat - 1u] = true;
		if (*text != ',')
			break;
		text++;
	}
}
