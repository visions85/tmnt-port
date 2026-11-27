/**
 *    Name:        mod_cheats.c
 *    Description: MOD: the console's OPTIONS > CHEATS that the game's own code asks about (console/menu.c sets them)
 *
 *    ONE-HIT KILLS: a player's blow that lands takes all an enemy's life (src/engine/sprites.c), and all of a boss's
 *    own count of it (src/objects/mod_goon.c's blow_takes). LIVES INFINITE and HEALTH INFINITE are the console's own
 *    (console/console.c, as the level select's). For tests, in TMNT Arcade too, TMNT_CHEATS=one_hit turns ONE-HIT
 *    KILLS on whatever the console's page says.
 */
#include "game/data.h"

#include <stdlib.h>
#include <string.h>

static unsigned g_cheats;

void mod_set_cheats(unsigned cheats)
{
	g_cheats = cheats;
}

unsigned mod_cheats(void)
{
	static int from_environment = -1;

	if (from_environment < 0)
	{
		const char *text = getenv("TMNT_CHEATS");

		from_environment = text && strstr(text, "one_hit") ? MOD_CHEAT_ONE_HIT : 0;
	}
	return g_cheats | (unsigned)from_environment;
}
