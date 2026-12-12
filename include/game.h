/*
 * game.h - falling-block puzzle game (board logic + rendering)
 */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>

#define GAME_COLS 10
#define GAME_ROWS 20

void game_init(void);
void game_poll(void);          /* advance gravity using the HZ tick clock  */
void game_render(void);        /* full redraw of board and panel           */

void game_move_left(void);
void game_move_right(void);
void game_rotate_cw(void);
void game_rotate_ccw(void);
void game_soft_drop(void);
void game_hard_drop(void);
void game_toggle_pause(void);
void game_restart(void);

#endif /* GAME_H */
