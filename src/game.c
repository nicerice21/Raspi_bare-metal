/*
 * game.c - falling-block puzzle game (10x20 board, 7 tetrominoes)
 */
#include <stdint.h>
#include <stdbool.h>
#include "game.h"
#include "gfx.h"
#include "timer.h"
#include "framebuffer.h"
#include "libc.h"

/* ------------------------------------------------------------------ */
/* Layout                                                              */
/* ------------------------------------------------------------------ */

#define CELL      22
#define BOARD_X   20
#define BOARD_Y   20
#define PANEL_X   280

/* ------------------------------------------------------------------ */
/* Colors (32bpp, packed through gfx_rgb)                              */
/* ------------------------------------------------------------------ */

#define COLOR_BG        gfx_rgb(14, 16, 24)
#define COLOR_GRID      gfx_rgb(34, 38, 50)
#define COLOR_BORDER    gfx_rgb(90, 90, 110)
#define COLOR_TEXT      gfx_rgb(230, 230, 235)
#define COLOR_DIM       gfx_rgb(140, 140, 150)

static uint32_t piece_color[8] = {
    0,
    GFX_RGB(0, 210, 255),    /* I  cyan    */
    GFX_RGB(255, 220, 0),    /* O  yellow  */
    GFX_RGB(180, 0, 215),    /* T  purple  */
    GFX_RGB(0, 220, 0),      /* S  green   */
    GFX_RGB(235, 40, 40),    /* Z  red     */
    GFX_RGB(40, 80, 255),    /* J  blue    */
    GFX_RGB(255, 150, 0),    /* L  orange  */
};

/* ------------------------------------------------------------------ */
/* Tetromino shapes: base cells in a 4x4 box (x right, y down)          */
/* ------------------------------------------------------------------ */

typedef struct { int8_t x, y; } coord_t;

static const int8_t SHAPES[8][4][2] = {
    {{0,0},{0,0},{0,0},{0,0}},               /* 0: unused      */
    {{0,1},{1,1},{2,1},{3,1}},               /* 1: I           */
    {{1,0},{2,0},{1,1},{2,1}},               /* 2: O           */
    {{0,1},{1,1},{2,1},{1,0}},               /* 3: T           */
    {{1,0},{2,0},{0,1},{1,1}},               /* 4: S           */
    {{0,0},{1,0},{1,1},{2,1}},               /* 5: Z           */
    {{0,0},{0,1},{1,1},{2,1}},               /* 6: J           */
    {{2,0},{0,1},{1,1},{2,1}},               /* 7: L           */
};

/* ------------------------------------------------------------------ */
/* Game state                                                          */
/* ------------------------------------------------------------------ */

#define STATE_PLAYING   0
#define STATE_PAUSED    1
#define STATE_GAMEOVER  2

static uint8_t board[GAME_ROWS][GAME_COLS];

static int cur_type;      /* 1..7 */
static int cur_rot;       /* 0..3 */
static int cur_x, cur_y;  /* top-left of the 4x4 bounding box, board coords */
static int next_type;

static uint32_t score;
static uint32_t lines;
static uint32_t level;

static int state;
static uint32_t last_us;
static uint32_t gravity_acc;

static uint32_t rng_state;

/* ------------------------------------------------------------------ */
/* RNG (LCG)                                                           */
/* ------------------------------------------------------------------ */

static uint32_t rng_next(void)
{
    rng_state = rng_state * 1664525u + 1013904223u;
    return rng_state >> 8;
}

static int random_piece(void)
{
    return 1 + (int)(rng_next() % 7);
}

/* ------------------------------------------------------------------ */
/* Piece math                                                          */
/* ------------------------------------------------------------------ */

/* Rotate a base cell in the 4x4 box by rot * 90 degrees clockwise. */
static void rotated_cell(int8_t x, int8_t y, int rot, int8_t *ox, int8_t *oy)
{
    int i;
    int8_t nx = x, ny = y;
    for (i = 0; i < rot; i++) {
        int8_t tx = ny;
        int8_t ty = (int8_t)(3 - nx);
        nx = tx;
        ny = ty;
    }
    *ox = nx;
    *oy = ny;
}

/* Fill out[4] with the board coordinates of the piece cells. */
static void piece_cells(int type, int rot, int px, int py, coord_t out[4])
{
    int i;
    for (i = 0; i < 4; i++) {
        int8_t ox, oy;
        rotated_cell(SHAPES[type][i][0], SHAPES[type][i][1], rot, &ox, &oy);
        out[i].x = (int8_t)(px + ox);
        out[i].y = (int8_t)(py + oy);
    }
}

static int collides(int type, int rot, int px, int py)
{
    coord_t cells[4];
    int i;
    piece_cells(type, rot, px, py, cells);
    for (i = 0; i < 4; i++) {
        int x = cells[i].x;
        int y = cells[i].y;
        if (x < 0 || x >= GAME_COLS) {
            return 1;
        }
        if (y >= GAME_ROWS) {
            return 1;
        }
        if (y >= 0 && board[y][x] != 0) {
            return 1;
        }
    }
    return 0;
}

static int try_move(int dx, int dy)
{
    if (!collides(cur_type, cur_rot, cur_x + dx, cur_y + dy)) {
        cur_x += dx;
        cur_y += dy;
        return 1;
    }
    return 0;
}

static int try_rotate(int new_rot)
{
    static const int kicks[4] = { -1, 1, -2, 2 };
    int i;

    if (!collides(cur_type, new_rot, cur_x, cur_y)) {
        cur_rot = new_rot;
        return 1;
    }
    for (i = 0; i < 4; i++) {
        if (!collides(cur_type, new_rot, cur_x + kicks[i], cur_y)) {
            cur_x += kicks[i];
            cur_rot = new_rot;
            return 1;
        }
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* Board / scoring                                                     */
/* ------------------------------------------------------------------ */

static uint32_t level_interval_ms(void)
{
    uint32_t iv;
    uint32_t lvl = level < 1 ? 1 : level;
    iv = 800u - (lvl - 1) * 60u;
    if (iv < 100u) {
        iv = 100u;
    }
    return iv;
}

static void clear_lines(void)
{
    static const uint32_t scoring[5] = { 0, 100, 300, 500, 800 };
    int cleared = 0;
    int y;

    for (y = GAME_ROWS - 1; y >= 0; y--) {
        int full = 1;
        int x;
        for (x = 0; x < GAME_COLS; x++) {
            if (board[y][x] == 0) {
                full = 0;
                break;
            }
        }
        if (full) {
            int yy;
            for (yy = y; yy > 0; yy--) {
                for (x = 0; x < GAME_COLS; x++) {
                    board[yy][x] = board[yy - 1][x];
                }
            }
            for (x = 0; x < GAME_COLS; x++) {
                board[0][x] = 0;
            }
            cleared++;
            y++;    /* re-check the same row after shifting down */
        }
    }

    if (cleared > 0) {
        score += scoring[cleared] * level;
        lines += (uint32_t)cleared;
        level = lines / 10 + 1;
        if (level < 1) {
            level = 1;
        }
    }
}

static void lock_piece(void)
{
    coord_t cells[4];
    int i;
    piece_cells(cur_type, cur_rot, cur_x, cur_y, cells);
    for (i = 0; i < 4; i++) {
        int x = cells[i].x;
        int y = cells[i].y;
        if (y >= 0 && y < GAME_ROWS && x >= 0 && x < GAME_COLS) {
            board[y][x] = (uint8_t)cur_type;
        }
    }

    clear_lines();

    /* Spawn the next piece. */
    cur_type = next_type;
    next_type = random_piece();
    cur_rot = 0;
    cur_x = GAME_COLS / 2 - 2;
    cur_y = 0;

    if (collides(cur_type, cur_rot, cur_x, cur_y)) {
        state = STATE_GAMEOVER;
    }
}

/* ------------------------------------------------------------------ */
/* Rendering                                                           */
/* ------------------------------------------------------------------ */

static void draw_cell(int bx, int by, uint32_t color, int hollow)
{
    int px = BOARD_X + bx * CELL;
    int py = BOARD_Y + by * CELL;
    if (hollow) {
        gfx_fill_rect(px, py, CELL, CELL, color);
        gfx_fill_rect(px + 2, py + 2, CELL - 4, CELL - 4, COLOR_BG);
    } else {
        gfx_fill_rect(px, py, CELL, CELL, color);
    }
}

static void draw_centered(int y, const char *s, uint32_t color, int scale)
{
    int w = gfx_text_width(s, scale);
    uint32_t fw = framebuffer_width();
    gfx_draw_text((int)((fw - (uint32_t)w) / 2), y, s, color, scale);
}

void game_render(void)
{
    int x, y;

    /* Background. */
    gfx_fill_screen(COLOR_BG);

    /* Board border and grid. */
    gfx_fill_rect(BOARD_X - 2, BOARD_Y - 2, GAME_COLS * CELL + 4,
                  GAME_ROWS * CELL + 4, COLOR_BORDER);
    gfx_fill_rect(BOARD_X, BOARD_Y, GAME_COLS * CELL, GAME_ROWS * CELL, COLOR_BG);
    for (y = 0; y < GAME_ROWS; y++) {
        for (x = 0; x < GAME_COLS; x++) {
            gfx_fill_rect(BOARD_X + x * CELL, BOARD_Y + y * CELL,
                          CELL, CELL, COLOR_GRID);
        }
    }
    for (y = 0; y < GAME_ROWS; y++) {
        for (x = 0; x < GAME_COLS; x++) {
            /* Shrink the grid fill to leave a 1px dark gap. */
            if (board[y][x] == 0) {
                gfx_fill_rect(BOARD_X + x * CELL + 1, BOARD_Y + y * CELL + 1,
                              CELL - 2, CELL - 2, COLOR_BG);
            }
        }
    }
    /* Locked cells. */
    for (y = 0; y < GAME_ROWS; y++) {
        for (x = 0; x < GAME_COLS; x++) {
            if (board[y][x] != 0) {
                draw_cell(x, y, piece_color[board[y][x]], 0);
            }
        }
    }

    if (state != STATE_GAMEOVER) {
        /* Ghost (hard-drop preview). */
        int ghost_y = cur_y;
        while (!collides(cur_type, cur_rot, cur_x, ghost_y + 1)) {
            ghost_y++;
        }
        if (ghost_y != cur_y) {
            coord_t cells[4];
            int i;
            piece_cells(cur_type, cur_rot, cur_x, ghost_y, cells);
            for (i = 0; i < 4; i++) {
                if (cells[i].y >= 0) {
                    uint32_t c = (piece_color[cur_type] & 0x00FFFFFFu) | 0x40000000u;
                    draw_cell(cells[i].x, cells[i].y, c, 1);
                }
            }
        }

        /* Active piece. */
        coord_t cells[4];
        int i;
        piece_cells(cur_type, cur_rot, cur_x, cur_y, cells);
        for (i = 0; i < 4; i++) {
            if (cells[i].y >= 0) {
                draw_cell(cells[i].x, cells[i].y, piece_color[cur_type], 0);
            }
        }
    }
    /* Panel. */
    gfx_draw_text(PANEL_X, 16, "NEXT", COLOR_TEXT, 2);

    /* Next-piece preview in a 4x4 box. */
    {
        int px = PANEL_X;
        int py = 40;
        int s = 16;
        gfx_fill_rect(px, py, 4 * s, 4 * s, COLOR_BG);
        for (int i = 0; i < 4; i++) {
            int bx = SHAPES[next_type][i][0];
            int by = SHAPES[next_type][i][1];
            gfx_fill_rect(px + bx * s + 1, py + by * s + 1, s - 2, s - 2,
                          piece_color[next_type]);
        }
    }

    char buf[32];

    gfx_draw_text(PANEL_X, 120, "SCORE", COLOR_DIM, 2);
    snprintf(buf, sizeof buf, "%u", score);
    gfx_draw_text(PANEL_X, 142, buf, COLOR_TEXT, 2);

    gfx_draw_text(PANEL_X, 190, "LINES", COLOR_DIM, 2);
    snprintf(buf, sizeof buf, "%u", lines);
    gfx_draw_text(PANEL_X, 212, buf, COLOR_TEXT, 2);

    gfx_draw_text(PANEL_X, 260, "LEVEL", COLOR_DIM, 2);
    snprintf(buf, sizeof buf, "%u", level);
    gfx_draw_text(PANEL_X, 282, buf, COLOR_TEXT, 2);

    gfx_draw_text(PANEL_X, 360, "LEFT/RIGHT move", COLOR_DIM, 1);
    gfx_draw_text(PANEL_X, 372, "DOWN: soft drop", COLOR_DIM, 1);
    gfx_draw_text(PANEL_X, 384, "SPACE: hard drop", COLOR_DIM, 1);
    gfx_draw_text(PANEL_X, 396, "UP/Z/X: rotate", COLOR_DIM, 1);
    gfx_draw_text(PANEL_X, 408, "P: pause  R: restart", COLOR_DIM, 1);

    /* Overlays. */
    if (state == STATE_PAUSED) {
        draw_centered(180, "PAUSED", COLOR_TEXT, 3);
        draw_centered(230, "Press P to resume", COLOR_DIM, 2);
    } else if (state == STATE_GAMEOVER) {
        draw_centered(180, "GAME OVER", COLOR_TEXT, 3);
        draw_centered(230, "Press R to restart", COLOR_DIM, 2);
        snprintf(buf, sizeof buf, "Score %u", score);
        draw_centered(260, buf, COLOR_TEXT, 2);
    }
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

void game_init(void)
{
    memset(board, 0, sizeof board);
    rng_state = systimer_us() ^ 0xA5A5A5A5u;
    score = 0;
    lines = 0;
    level = 1;
    state = STATE_PLAYING;
    last_us = 0;
    gravity_acc = 0;

    cur_type = random_piece();
    next_type = random_piece();
    cur_rot = 0;
    cur_x = GAME_COLS / 2 - 2;
    cur_y = 0;

    game_render();
}

void game_poll(void)
{
    /* Gravity is driven by the free-running system timer (polled), so the
     * game does not depend on an interrupt. Times are in microseconds. */
    uint32_t now = systimer_us();

    if (last_us == 0) {
        last_us = now;
        return;
    }

    uint32_t dt = now - last_us;
    last_us = now;

    if (state != STATE_PLAYING) {
        return;
    }

    gravity_acc += dt;
    bool changed = false;
    while (gravity_acc >= level_interval_ms() * 1000u) {
        gravity_acc -= level_interval_ms() * 1000u;
        if (try_move(0, 1)) {
            changed = true;
        } else {
            lock_piece();
            changed = true;
            break;
        }
    }

    if (changed) {
        game_render();
    }
}

void game_move_left(void)
{
    if (state != STATE_PLAYING) {
        return;
    }
    if (try_move(-1, 0)) {
        game_render();
    }
}

void game_move_right(void)
{
    if (state != STATE_PLAYING) {
        return;
    }
    if (try_move(1, 0)) {
        game_render();
    }
}

void game_rotate_cw(void)
{
    if (state != STATE_PLAYING) {
        return;
    }
    if (try_rotate((cur_rot + 1) & 3)) {
        game_render();
    }
}

void game_rotate_ccw(void)
{
    if (state != STATE_PLAYING) {
        return;
    }
    if (try_rotate((cur_rot + 3) & 3)) {
        game_render();
    }
}

void game_soft_drop(void)
{
    if (state != STATE_PLAYING) {
        return;
    }
    if (try_move(0, 1)) {
        score += 1;
        game_render();
    }
}

void game_hard_drop(void)
{
    int n = 0;
    if (state != STATE_PLAYING) {
        return;
    }
    while (try_move(0, 1)) {
        n++;
    }
    score += (uint32_t)(n * 2);
    lock_piece();
    gravity_acc = 0;
    game_render();
}

void game_toggle_pause(void)
{
    if (state == STATE_PLAYING) {
        state = STATE_PAUSED;
    } else if (state == STATE_PAUSED) {
        state = STATE_PLAYING;
        /* reset the gravity clock so the piece doesn't drop while paused */
        gravity_acc = 0;
        last_us = 0;
    }
    game_render();
}

void game_restart(void)
{
    game_init();
}
