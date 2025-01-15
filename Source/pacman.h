#ifndef __PACMAN_H
#define __PACMAN_H

#include "LPC17xx.h"

#define TRUE  1
#define FALSE 0

#define ROWS    31
#define COLS    28
#define WIDTH   MAX_X
#define HEIGHT  280
#define PADDING 40
#define CELL_W  (WIDTH / COLS)
#define CELL_H  (HEIGHT / ROWS)

#ifndef CELL
#    if CELL_W < CELL_H
#        define CELL CELL_W
#    else
#        define CELL CELL_H
#    endif
#endif

#define WALL_THICK 4
#define GATE_THICK 2
#define PACMAN_R   (CELL - (WALL_THICK >> 1) - 2)
#define PILL_R     1

#define START_POINTS 0
#define LIVES        1
#define GAME_TIMER   60
#define NEW_LIVE_PT  1000

#define POINTS_SP    10
#define POINTS_PP    50
#define POINTS_GHOST 100

#define POW_PILL_SPAWN_MIN_T 1 * SEC  // Minimum time in seconds between the spawn of the power pills
#define POW_PILL_SPAWN_MAX_T 10 * SEC // Maximum time in seconds between the spawn of the power pills
#define NUM_POWER_PILL       6

#ifdef SIMULATOR
#    define SPEED 1
#    define SEC   LPC_TIM1->MR0
#else
#    define SPEED 1
#    define SEC   0x017D7840
#    define CAN_ENABLE
#    define CAN_TX 1
#    define CAN_RX 2
#endif

#define FRIGHTENED_TIMER 10 * SEC
#define GHOST_RESPAWN_T  3 * SEC

#define MUSIC TRUE // FALSE

typedef enum {
    d_right,
    d_left,
    d_down,
    d_up,
    d_tot,
    d_no_dir
} direction_t;

typedef struct pacman_t {
    uint16_t    x, y;
    uint8_t     cell_x, cell_y;
    uint8_t     speed;
    direction_t dir;
} PacMan;

typedef enum {
    gm_Chase,
    gm_Frightened
} ghost_mode_t;

typedef struct ghost_t {
    uint16_t     x, y;
    uint8_t      cell_x, cell_y;
    uint8_t      speed;
    direction_t  dir;
    ghost_mode_t mode;
    int32_t      timerF, timerR;
} Ghost;

typedef struct game_t {
    uint8_t  is_start, is_running;
    uint8_t  num_pill, lives, time;
    uint32_t points;
    PacMan   pacman;
    Ghost    blinky;
} Game;

typedef enum {
    m_Intro,
    m_Chomp,
    m_Death,
    m_EatGhost,
    m_ExtraPac,
    m_total,
    m_None,
} music_t;

Game Game_init();

void Game_start(Game *G);
void Game_stop(Game *G, const char *text, uint16_t color);
void Game_endHandler(Game *G, const char *text, uint16_t color);
void Game_generatePowerPill(Game *G, uint32_t time, uint32_t min_t, uint32_t max_t);

void Game_sendMsg(Game *G, uint8_t canId);
void Game_readMsg(uint8_t canId);

uint8_t Game_palySong(music_t *sound);

PacMan PacMan_init(uint16_t cell_x, uint16_t cell_y, direction_t dir);
void   PacMan_draw(PacMan *P, uint16_t color);
void   PacMan_move(Game *G, direction_t new_dir);

Ghost       Ghost_init(uint16_t cell_x, uint16_t cell_y, direction_t dir, ghost_mode_t mode, int32_t timerF, int32_t timerR);
void        Ghost_draw(Ghost *P, uint8_t is_updating);
void        Ghost_move(Game *G, int32_t t);
uint8_t     Ghost_isFree(Ghost *G);
direction_t Ghost_newDir(Ghost *G, PacMan *P);

void displayTime(uint8_t time);
void displayScore(uint32_t score);
void displayLives(int8_t lives);

#endif
