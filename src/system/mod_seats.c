/**
 *    Name:        mod_seats.c
 *    Description: MOD: players 5 to 8, what the board does for its four that it cannot do for them
 *
 *    The game is for four players; this mod lets eight play (src/game.h, SEATS). Players 5 to 8 have their places
 *    in the second bank of the work RAM, 4000 above the board's four's (SEAT_BANK): the game's own routines run
 *    for them there where they go through a player's places (the turtles' frame, the joins, the lives). What the
 *    board's hardware and its interrupt do for its four is done here for them: their controls and coins from the
 *    mod's ports (the board has none for them: runtime/include/tmnt/machine.h, players 4 to 7 and coins_2), the
 *    coins counted into credits and the credits into lives, as the board's slots' are, and their controls handed
 *    to their turtles each frame of play, as the game hands the four theirs (update_game_inputs).
 */
#include "game.h"

/* the bank's byte of a player's array (four bytes: one a player) */
#define BANK8(address, seat) RAM8((address) + SEAT_BANK + ((seat) & 3u))

/* every frame, after the board's four's (read_inputs): players 5 to 8's controls and coins, with the same
   histories */
void mod_seats_read_inputs(void)
{
	RAM32(player_inputs_3_frames_ago_ADDRESS + SEAT_BANK) = RAM32(player_inputs_2_frames_ago_ADDRESS + SEAT_BANK);
	RAM32(player_inputs_2_frames_ago_ADDRESS + SEAT_BANK) = (uint32_t)BANK8(player_inputs_last_frame_ADDRESS, 0u) << 24
		| (uint32_t)BANK8(player_inputs_last_frame_ADDRESS, 1u) << 16 | (uint32_t)BANK8(player_inputs_last_frame_ADDRESS, 2u) << 8
		| BANK8(player_inputs_last_frame_ADDRESS, 3u);
	for (unsigned seat = 4; seat < SEATS; seat++)
	{
		const uint8_t inputs = (uint8_t)~tmnt_board.players[seat];

		BANK8(player_inputs_last_frame_ADDRESS, seat) = BANK8(player_inputs_ADDRESS, seat);
		BANK8(player_inputs_ADDRESS, seat) = inputs;
		BANK8(player_presses_ADDRESS, seat) = inputs & (uint8_t)~BANK8(player_inputs_last_frame_ADDRESS, seat);
	}
	RAM8(coin_switches_3_frames_ago_ADDRESS + SEAT_BANK) = RAM8(coin_switches_2_frames_ago_ADDRESS + SEAT_BANK);
	RAM8(coin_switches_2_frames_ago_ADDRESS + SEAT_BANK) = RAM8(coin_switches_last_frame_ADDRESS + SEAT_BANK);
	RAM8(coin_switches_last_frame_ADDRESS + SEAT_BANK) = RAM8(coin_switches_ADDRESS + SEAT_BANK);
	RAM8(coin_switches_ADDRESS + SEAT_BANK) = (uint8_t)~tmnt_board.coins_2;
}

/* every frame, after the board's four's (update_coins, add_credit_lives): a coin in a seat's slot counted, as the
   board's slots count theirs (its coins a credit, its credits a coin, the board's own settings), with the coin's
   sound; a slot's credits its player's lives; and the players with lives */
void mod_seats_credits(void)
{
	/* (a coin switch on this frame and the one before, off the frame before that: as new_coin_presses) */
	const uint8_t now = RAM8(coin_switches_ADDRESS + SEAT_BANK), before = RAM8(coin_switches_last_frame_ADDRESS + SEAT_BANK);
	const uint8_t pressed = (uint8_t)((now & before) & ~RAM8(coin_switches_2_frames_ago_ADDRESS + SEAT_BANK) & 0x0Fu);

	for (unsigned seat = 4; seat < SEATS; seat++)
	{
		const uint32_t slot = COIN_SLOT_ADDRESS(seat & 3u) + SEAT_BANK, player = SEAT_RECORD(seat);

		if (pressed & (1u << (seat & 3u)))
		{
			queue_sound_command(0x86u);
			count_coin(slot);
		}
		while (COIN_SLOT(slot)->credits != 0u)
		{
			uint16_t lives = PLAYER(player)->lives;
			const uint32_t carry = m68k_abcd_cy((uint8_t)lives, lives_per_credit, 0u);

			lives = (uint16_t)((lives & ~0xFFu) | m68k_abcd((uint8_t)lives, lives_per_credit, 0u));
			if (carry)
			{
				lives += 0x100u;
				if (lives >= 0x999u)
					lives = 0x999u;
			}
			PLAYER(player)->lives = lives;
			COIN_SLOT(slot)->credits--;
		}
		if (PLAYER(player)->lives != 0u)
		{
			players_with_lives |= (uint8_t)(1u << seat);
			players_out_of_lives &= (uint8_t)~(1u << seat);
		}
	}
}

/* every frame of play, after the four's (update_game_inputs): players 5 to 8's controls their turtles', with
   the same histories */
void mod_seats_game_inputs(void)
{
	RAM32(turtle_inputs_3_frames_ago_ADDRESS + SEAT_BANK) = RAM32(turtle_inputs_2_frames_ago_ADDRESS + SEAT_BANK);
	RAM32(turtle_inputs_2_frames_ago_ADDRESS + SEAT_BANK) = RAM32(turtle_inputs_last_frame_ADDRESS + SEAT_BANK);
	RAM32(turtle_inputs_last_frame_ADDRESS + SEAT_BANK) = (uint32_t)BANK8(turtle_inputs_ADDRESS, 0u) << 24
		| (uint32_t)BANK8(turtle_inputs_ADDRESS, 1u) << 16 | (uint32_t)BANK8(turtle_inputs_ADDRESS, 2u) << 8 | BANK8(turtle_inputs_ADDRESS, 3u);
	for (unsigned seat = 4; seat < SEATS; seat++)
	{
		BANK8(turtle_inputs_ADDRESS, seat) = game_on != 0u ? BANK8(player_inputs_ADDRESS, seat) : 0u;
		BANK8(turtle_presses_ADDRESS, seat) = game_on != 0u ? BANK8(player_presses_ADDRESS, seat) : 0u;
	}
}

/* a player 5 to 8's place at the start: the place of the board's player of the same column (placed already),
   16 further on and 12 deeper, so that the two are not one over the other */
void mod_seat_place(uint32_t object)
{
	OBJECT(object)->x += 16u << 8;
	OBJECT(object)->y += 12u << 8;
	OBJECT(object)->screen_x = (uint16_t)(OBJECT(object)->x >> 8);
	OBJECT(object)->screen_y = (uint16_t)(OBJECT(object)->y >> 8);
}

/* ---- players 5 to 8's markers ---- */

/* Over a player 5 to 8 when it comes in, a 5UP to 8UP marker blinking for a while, as the four's 1UP to 4UP: the
   1UP marker with its number made the seat's (mod/tools/build_simpsons.py, player_markers), its animation the
   game's markers' (runtime/src/mod_characters.c, mod_seat_marker). Its object is the one of the second bank where
   the four's markers are in the first (objects 40 to 43), and its time too (marker_times); the game's routines
   for the four's are done here for it: started with the turtle (turtle_start_marker), kept on it while its time
   lasts (update_players), shown when the area's entry is over (run_area_entry), into the draw list
   (build_draw_list). Without the converted marker, none. */
#define SEAT_MARKER(seat) (OBJECT_ADDRESS(40u + ((seat) & 3u)) + SEAT_BANK)
#define SEAT_MARKER_TIME(seat) (marker_times_ADDRESS + SEAT_BANK + ((seat) & 3u))

uint32_t mod_seat_marker_object(unsigned seat)
{
	return SEAT_MARKER(seat);
}

/* a seat 4 to 7's marker started at its turtle's place (turtle_start_marker) */
void mod_seat_start_marker(unsigned seat, uint32_t turtle)
{
	const uint32_t marker = SEAT_MARKER(seat), animation = mod_seat_marker(seat);

	if (seat < 4u || animation == 0u)
		return;
	RAM8(SEAT_MARKER_TIME(seat)) = 0x80u;
	for (uint32_t at = 0; at < 0x50u; at += 4u)
		RAM32(marker + at) = 0u;
	OBJECT(marker)->flags = 1u;
	OBJECT(marker)->contacts = 0u;
	OBJECT(marker)->screen_x = OBJECT(turtle)->screen_x;
	OBJECT(marker)->screen_y = OBJECT(turtle)->screen_y;
	OBJECT(marker)->height = OBJECT(turtle)->height;
	OBJECT(marker)->x = OBJECT(turtle)->x;
	OBJECT(marker)->y = OBJECT(turtle)->y;
	OBJECT(marker)->colour = 0xFFu;
	OBJECT(marker)->animation_delay = 0u;
	set_animation(0u, marker, animation);
}

/* every frame of play (update_players): the markers kept on their turtles while they last, gone when it is out,
   and the turtles' bars kept in their records */
void mod_seat_markers(void)
{
	for (unsigned seat = 4; seat < SEATS; seat++)
	{
		const uint32_t marker = SEAT_MARKER(seat), turtle = SEAT_OBJECT(seat);
		const uint8_t frames = RAM8(SEAT_MARKER_TIME(seat));

		if (frames != 0u)
		{
			OBJECT(marker)->screen_x = OBJECT(turtle)->screen_x;
			OBJECT(marker)->screen_y = OBJECT(turtle)->screen_y;
			OBJECT(marker)->height = OBJECT(turtle)->height;
			OBJECT(marker)->x = (OBJECT(marker)->x & 0xFFFFu) | (OBJECT(turtle)->x & 0xFFFF0000u);
			RAM8(SEAT_MARKER_TIME(seat)) = (uint8_t)(frames - 1u);
			if (frames == 1u)
				OBJECT(marker)->flags = 0u;
		}
		PLAYER(SEAT_RECORD(seat))->health_bars = OBJECT(turtle)->health_bars;
	}
}

/* when the area's entry is over (run_area_entry): the markers that wait shown */
void mod_seat_markers_shown(void)
{
	for (unsigned seat = 4; seat < SEATS; seat++)
		if ((OBJECT(SEAT_MARKER(seat))->flags & 1u) != 0u)
			OBJECT(SEAT_MARKER(seat))->flags = 0x81u;
}

/* ---- players 5 to 8's boxes ---- */

/* Under the four's boxes, a row of four more for players 5 to 8 once any of them has lives or plays (the choice
   of characters before a game too, and until the game is over): the game's own boxes, drawn by its own routines
   for the player of the four of the same column, while that player's record and bits are players 5 to 8's and
   the fixed layer's writes go 6 rows down (runtime/src/machine.c, mod_tile_shift), whatever the seat's character.
   They are out of sight: while they are there, the boxes on the screen are the compact row of eight, made of
   their pieces and the four's (system/mod_select.c, compact_boxes). Its label's number is the seat's, written in
   the tall digits the lives are drawn in (the game has pictures of 1UP to 4UP only), which the video draws as the
   label's own number (runtime/src/video.c, label_digit). */
enum { BOX_SHIFT = 6, BOX_FIRST_ROW = 2, BOX_ROWS = 6, BOX_COLUMN = 14, BOX_COLUMNS = 9 };
static bool g_second_row;

/* whether the second row of boxes is there */
bool mod_seats_second_row(void)
{
	return g_second_row;
}

static void swap_bit(uint32_t address, unsigned seat)
{
	const uint8_t byte = RAM8(address), low = (byte >> (seat & 3u)) & 1u, high = (byte >> seat) & 1u;

	RAM8(address) = (uint8_t)((byte & ~((1u << (seat & 3u)) | (1u << seat))) | (high << (seat & 3u)) | (low << seat));
}

/* the record and the bits of a player of the four and of the seat 4 on swapped (twice: as they were) */
static void swap_seat(unsigned seat)
{
	for (unsigned at = 0; at < 8u; at++)
	{
		const uint8_t byte = RAM8(PLAYER_ADDRESS(seat & 3u) + at);

		RAM8(PLAYER_ADDRESS(seat & 3u) + at) = RAM8(SEAT_RECORD(seat) + at);
		RAM8(SEAT_RECORD(seat) + at) = byte;
	}
	swap_bit(players_in_play_ADDRESS, seat);
	swap_bit(players_joining_ADDRESS, seat);
	swap_bit(players_knocked_out_ADDRESS, seat);
	swap_bit(players_out_of_lives_ADDRESS, seat);
	swap_bit(players_with_lives_ADDRESS, seat);
}

/* a box's cells of the second row blank */
static void clear_box(unsigned seat)
{
	for (unsigned row = 0; row < BOX_ROWS; row++)
		for (unsigned column = 0; column < BOX_COLUMNS; column++)
		{
			const uint32_t index = (BOX_FIRST_ROW + BOX_SHIFT + row) * 64u + BOX_COLUMN + BOX_COLUMNS * (seat & 3u) + column;

			tmnt_board.tile_ram[index] = 0u;
			tmnt_board.tile_ram[0x2000u + index] = 0x10u;
			tmnt_board.tile_ram[0x4000u + index] = 0u;
		}
}

void mod_seat_boxes(void)
{
	bool wanted = false;

	/* (from when one of them has lives, the choice of characters before a game too, until the game is over) */
	for (unsigned seat = 4; seat < SEATS; seat++)
		if (PLAYER(SEAT_RECORD(seat))->lives != 0u || ((players_in_play | players_out_of_lives) & (1u << seat)) != 0u)
			wanted = true;
	if (g_second_row && game_on != 0u)
		wanted = true;
	if (!wanted)
	{
		if (g_second_row)
			for (unsigned seat = 4; seat < SEATS; seat++)
				clear_box(seat);
		g_second_row = false;
		return;
	}
	g_second_row = true;
	for (unsigned seat = 4; seat < SEATS; seat++)
	{
		uint32_t drawn = 0, box_offset = 0;
		const unsigned column_player = seat & 3u;

		/* (every seat's, whatever its character: the compact row is made of its pieces; and its message, which
		   keeps something: its GAME OVER's end takes the seat's out-of-lives bit off, and the game ends when nobody
		   has one) */
		swap_seat(seat);
		tmnt_board.mod_tile_shift = BOX_SHIFT;
		draw_player_box((uint16_t)column_player, 0x70u, &drawn, &box_offset);
		draw_scores((uint8_t)(1u << column_player));
		update_player_message((uint8_t)column_player, 0u);
		{
			/* (the label's number: the seat's, in the tall digits the lives are drawn in; its UP is the game's) */
			const uint32_t label_place = BOX_PART_PLACE(player_box_places_ADDRESS + 16u * column_player + 4u);

			io_write8(label_place + 1u, lives_digit_top[2u * (seat + 1u)]);
			io_write8(label_place + 0x81u, lives_digit_bottom[2u * (seat + 1u)]);
		}
		tmnt_board.mod_tile_shift = 0u;
		swap_seat(seat);
	}
}
