/* MOD: the turtles' NES look's sounds: the NES game TMNT II's own (mod/tools/nes_turtles.py takes them from its sound
   chip as it plays, build_simpsons.py puts them in assets/simpsons/sounds.bin after the other game's: MOD_NES_SWING
   on). A turtle with its NES look (runtime/src/mod_characters.c, mod_player_nes) makes them in place of the turtle
   game's sounds and the voices: its swing as it attacks, its hurt as it is hit or stunned, its fall knocked flying or
   beaten; and its blow landing on an enemy, or beating it, the NES game's sounds of those (with the enemy's own, as
   ever). Eating, and anything without them made, the turtle game's own. */
#include "game.h"

/* whether a player's object's turtle has its NES look */
static bool nes_turtle(uint32_t object)
{
	const unsigned seat = OBJECT(object)->kind & 7u;

	return is_seat_object(object) && mod_player_character[seat] < 4u && mod_player_nes(seat) && mod_nes_sounds();
}

/* a turtle's sound and its character's voice (objects/turtles.c): an NES look's own sound in their place */
void mod_turtle_sound(uint32_t object, uint8_t sound, unsigned voice)
{
	static const uint8_t k_nes[MOD_VOICES] = { MOD_NES_SWING - MOD_NES_SWING, MOD_NES_HURT - MOD_NES_SWING,
		MOD_NES_KNOCKED - MOD_NES_SWING, MOD_NES_KNOCKED - MOD_NES_SWING, MOD_NES_HURT - MOD_NES_SWING,
		MOD_NES_HURT - MOD_NES_SWING };

	if (nes_turtle(object) && voice < MOD_VOICES && voice != MOD_VOICE_EATING)    /* (eating: the turtle game's, as the
		                                                                            NES game's is not taken) */
	{
		mod_sound_play(MOD_NES_SWING + k_nes[voice]);
		return;
	}
	queue_sound(sound);
	mod_voice(OBJECT(object)->kind, voice);
}

/* a player's blow landing on an enemy (engine/sprites.c, check_attacks), 'beaten' when it beat it: an NES look's sound
   of it */
void mod_nes_blow(uint32_t turtle, bool beaten)
{
	if (nes_turtle(turtle))
		mod_sound_play(beaten ? MOD_NES_DEFEAT : MOD_NES_HIT);
}
