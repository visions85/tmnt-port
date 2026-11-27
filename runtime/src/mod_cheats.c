/**
 *    Name:        mod_cheats.c
 *    Description: MOD: the console's OPTIONS > CHEATS that the game's own code asks about (console/menu.c sets them)
 *
 *    ONE-HIT KILLS: a player's blow that lands takes all an enemy's life (src/engine/sprites.c). LIVES INFINITE and
 *    HEALTH INFINITE are the console's own (console/console.c, as the level select's).
 */
#include "game/data.h"

static unsigned g_cheats;

void mod_set_cheats(unsigned cheats)
{
	g_cheats = cheats;
}

unsigned mod_cheats(void)
{
	return g_cheats;
}
