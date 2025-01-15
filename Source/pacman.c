#include "pacman.h"

#include "CAN/CAN.h"
#include "GLCD/GLCD.h"
#include "music/music.h"

#include <stdio.h> /*for sprintf*/
#include <stdlib.h>
#include <string.h>

#define BK_COLOR Black
#define UPTICKS  1

#define MAX_DIRECTIONS (ROWS * COLS) // Maximum possible directions

uint32_t seed;

static int16_t xBorder = ((WIDTH - CELL * COLS) >> 1);
#ifdef PADDING
static int16_t yBorder = PADDING;
#else
static int16_t yBorder = ((HEIGHT - CELL * ROWS) >> 1);
#endif

static const int8_t moves[d_tot][2] = {
    { 1,  0  },
    { -1, 0  },
    { 0,  1  },
    { 0,  -1 }
};

static const uint8_t WALL       = 'W',
                     EMPTY      = ' ',
                     STAND_PILL = 's',
                     POW_PILL   = 'S',
                     TELEPORT_L = 'L',
                     TELEPORT_R = 'R',
                     GATE       = 'G';

static uint16_t    dirCount = 0;
static direction_t dirs[MAX_DIRECTIONS];

static uint8_t map[ROWS][COLS], n_pp = 0;

static uint32_t t2spawn_pp       = 0,
                lastPP_SpawnTime = 0;
#if MUSIC
music_t sound = m_None;
#endif

static NOTE Intro[] = {
    { NOTE_B4,  time_semicroma        },
    { NOTE_B5,  time_semicroma        },
    { NOTE_FS5, time_semicroma        },
    { NOTE_DS5, time_semicroma        },
    { NOTE_B5,  time_biscroma         },
    { NOTE_FS5, time_semicroma_dotted },
    { NOTE_DS5, time_croma            },
    { NOTE_C5,  time_semicroma        },
    { NOTE_C6,  time_semicroma        },
    { NOTE_G6,  time_semicroma        },
    { NOTE_E6,  time_semicroma        },
    { NOTE_C6,  time_biscroma         },
    { NOTE_G6,  time_semicroma_dotted },
    { NOTE_E6,  time_croma            },
    { NOTE_B4,  time_semicroma        },
    { NOTE_B5,  time_semicroma        },
    { NOTE_FS5, time_semicroma        },
    { NOTE_DS5, time_semicroma        },
    { NOTE_B5,  time_biscroma         },
    { NOTE_FS5, time_semicroma_dotted },
    { NOTE_DS5, time_croma            },
    { NOTE_DS5, time_biscroma         },
    { NOTE_E5,  time_biscroma         },
    { NOTE_F5,  time_biscroma         },
    { NOTE_F5,  time_biscroma         },
    { NOTE_FS5, time_biscroma         },
    { NOTE_G5,  time_biscroma         },
    { NOTE_G5,  time_biscroma         },
    { NOTE_GS5, time_biscroma         },
    { NOTE_A5,  time_semicroma        },
    { NOTE_B5,  time_croma            }
};
static NOTE Chomp[] = {
    { NOTE_D4, time_semicroma }
};
static NOTE Death[] = {
    { NOTE_B4, time_semicroma },
    { NOTE_F5, time_semicroma },
    { NOTE_D5, time_semicroma },
    { NOTE_B4, time_semicroma },
    { NOTE_F4, time_semicroma },
    { NOTE_D4, time_semicroma },
    { NOTE_F3, time_croma     },
    { PAUSE,   time_croma     },
};
static NOTE EatGhost[] = {
    { NOTE_B5, time_semicroma },
    { NOTE_E6, time_semicroma },
    { NOTE_C6, time_semicroma },
    { NOTE_G5, time_semicroma },
    { NOTE_A5, time_semicroma },
    { NOTE_F5, time_semicroma },
    { NOTE_F6, time_semicroma },
    { NOTE_C6, time_semicroma },
};
static NOTE ExtraPac[] = {
    { NOTE_C5, time_semicroma },
    { NOTE_E5, time_semicroma },
    { NOTE_G5, time_semicroma },
    { NOTE_C6, time_semicroma },
};

static const uint8_t sizeMusic[m_total] = {
    sizeof(Intro) / sizeof(Intro[0]),
    sizeof(Chomp) / sizeof(Chomp[0]),
    sizeof(Death) / sizeof(Death[0]),
    sizeof(EatGhost) / sizeof(EatGhost[0]),
    sizeof(ExtraPac) / sizeof(ExtraPac[0]),
};

static NOTE *(Music[m_total]) = {
    Intro,
    Chomp,
    Death,
    EatGhost,
    ExtraPac,
};

uint16_t border_cell(uint8_t cell, uint16_t border) {
    return border + CELL * cell;
}

uint16_t center_cell(uint8_t cell, uint16_t border) {
    return border_cell(cell, border) + (CELL >> 1);
}

uint32_t random_in_range(uint32_t min, uint32_t max) {
    return (rand() % (max - min + 1)) + min;
}

uint8_t isValid(uint8_t row, uint8_t col) {
    return (row < ROWS && col < COLS);
}

uint8_t isBlocked(uint8_t row, uint8_t col) {
    switch (map[row][col]) {
        case WALL:
        case GATE:
            return TRUE;
    }
    return FALSE;
}

uint8_t  drawCell(uint8_t r, uint8_t c);
uint8_t  drawLabyrinth();
uint16_t calculateHValue(uint8_t c_row, uint8_t c_col, uint8_t d_row, uint8_t d_col);
uint8_t  aStar(Ghost *G, PacMan *P);

Game Game_init() {
    const char newMap[ROWS][COLS] = {
        "WWWWWWWWWWWWWWWWWWWWWWWWWWWW",
        "WssssssssssssWWssssssssssssW",
        "WsWWWWsWWWWWsWWsWWWWWsWWWWsW",
        "WsWWWWsWWWWWsWWsWWWWWsWWWWsW",
        "WsWWWWsWWWWWsWWsWWWWWsWWWWsW",
        "WssssssssssssssssssssssssssW",
        "WsWWWWsWWsWWWWWWWWsWWsWWWWsW",
        "WsWWWWsWWsWWWWWWWWsWWsWWWWsW",
        "WssssssWWssssWWssssWWssssssW",
        "WWWWWWsWWWWW WW WWWWWsWWWWWW",
        "     WsWWWWW WW WWWWWsW     ",
        "     WsWW          WWsW     ",
        "     WsWW WWWGGWWW WWsW     ",
        "WWWWWWsWW W      W WWsWWWWWW",
        "R         W      W         L",
        "WWWWWWsWW W      W WWsWWWWWW",
        "     WsWW WWWWWWWW WWsW     ",
        "     WsWW          WWsW     ",
        "     WsWW WWWWWWWW WWsW     ",
        "WWWWWWsWW WWWWWWWW WWsWWWWWW",
        "WssssssssssssWWssssssssssssW",
        "WsWWWWsWWWWWsWWsWWWWWsWWWWsW",
        "WsWWWWsWWWWWsWWsWWWWWsWWWWsW",
        "WsssWWssssss    ssssssWWsssW",
        "WWWsWWsWWsWWWWWWWWsWWsWWsWWW",
        "WWWsWWsWWsWWWWWWWWsWWsWWsWWW",
        "WssssssWWssssWWssssWWssssssW",
        "WsWWWWWWWWWWsWWsWWWWWWWWWWsW",
        "WsWWWWWWWWWWsWWsWWWWWWWWWWsW",
        "WssssssssssssssssssssssssssW",
        "WWWWWWWWWWWWWWWWWWWWWWWWWWWW",
    };
    for (int i = 0; i < ROWS; i++)
        strncpy((char *) map[i], newMap[i], COLS); // Copy each row into the map

    // reset seed and clear screen
    seed = FALSE;
    n_pp = t2spawn_pp = lastPP_SpawnTime = 0;

    LCD_Clear(BK_COLOR);
    // GUI
    GUI_CenterText(WIDTH >> 2, 0, (uint8_t *) "Game Over in:", 13, White, BK_COLOR);
    GUI_CenterText((WIDTH * 3) >> 2, 0, (uint8_t *) "SCORE:", 6, White, BK_COLOR);
    uint8_t num_pills = drawLabyrinth();

    Game G = {
        .points     = START_POINTS,
        .is_start   = FALSE,
        .is_running = FALSE,
        .lives      = LIVES,
        .time       = GAME_TIMER,
        .num_pill   = num_pills,
        .pacman     = PacMan_init((COLS >> 1), 23, d_no_dir),
        .blinky     = Ghost_init(COLS >> 1, (ROWS >> 1) - 1, d_no_dir, gm_Chase, 0, 0),
    };

#ifdef CAN_ENABLE
    Game_sendMsg(&G, CAN_TX);
#else
    displayTime(GAME_TIMER);
    displayScore(START_POINTS);
    displayLives(LIVES);
#endif
    return G;
}

void Game_start(Game *G) {
    if (! G->is_start) {
        if (G->time != GAME_TIMER || G->lives <= 0 || G->num_pill == 0) {
            *G = Game_init();
            return;
        }
        G->is_start = TRUE;
        srand(seed);
#if MUSIC
        sound = m_Intro;
#endif
    }
    if (! G->is_running) {
        G->is_running = TRUE;
        if (G->time != GAME_TIMER) {
            LCD_DrawRect(border_cell(9, xBorder), border_cell(11, yBorder),
                         10 * CELL, 6 * CELL, BK_COLOR, TRUE);
            for (uint8_t i = 11; i <= 17; i++)
                for (uint8_t j = 9; j <= 19; j++)
                    drawCell(i, j);
            PacMan_draw(&(G->pacman), Yellow);
            Ghost_draw(&(G->blinky), FALSE);
        }
    }
}

void Game_stop(Game *G, const char *text, uint16_t color) {
    G->is_running = FALSE;
    GUI_CenterText((WIDTH >> 1), (HEIGHT >> 1), (uint8_t *) text, strlen(text), color, BK_COLOR);
}

void Game_endHandler(Game *G, const char *text, uint16_t color) {
    Game_stop(G, text, color);
    G->is_start   = FALSE;
    G->is_running = FALSE;
    G->pacman.dir = d_tot;
    PacMan_draw(&(G->pacman), BK_COLOR);
    Ghost_draw(&(G->blinky), TRUE);
}

uint8_t PowerPill_set(Game *G) {
    if (! G->num_pill) // pills not available
        return FALSE;

    // Generate a random starting position
    uint8_t start_r = rand() % ROWS,
            start_c = rand() % COLS;

    // Scroll through the map to find a valid position
    for (uint16_t cnt = 0; cnt < COLS * ROWS; cnt++) {
        uint8_t cur_r = (start_r + (cnt / COLS)) % ROWS,
                cur_c = (start_c + (cnt % COLS)) % COLS;

        // Check if the new position is valid
        if (map[cur_r][cur_c] == STAND_PILL) {
            // Found a valid position
            map[cur_r][cur_c] = POW_PILL;
            drawCell(cur_r, cur_c);
            return TRUE;
        }
    }
    return FALSE;
}

void Game_generatePowerPill(Game *G, uint32_t time, uint32_t min_t, uint32_t max_t) {
    if (G->is_running && n_pp < NUM_POWER_PILL && time - lastPP_SpawnTime >= t2spawn_pp) {
        n_pp += PowerPill_set(G);
        lastPP_SpawnTime = time;
        t2spawn_pp       = random_in_range(min_t, max_t);
    }
}

void Game_sendMsg(Game *G, uint8_t canId) {
    CAN_TxMsg.data[0] = G->time;
    CAN_TxMsg.data[1] = G->lives;
    CAN_TxMsg.data[2] = ((uint16_t) G->points & 0xFF00) >> 8;
    CAN_TxMsg.data[3] = (uint16_t) G->points & 0xFF;
    CAN_TxMsg.len     = 4;
    CAN_TxMsg.id      = 1;
    CAN_TxMsg.format  = STANDARD_FORMAT;
    CAN_TxMsg.type    = DATA_FRAME;

    CAN_wrMsg(canId, &CAN_TxMsg); // send msg from CAN1 to CAN2
}

void Game_readMsg(uint8_t canId) {
    uint8_t  time, lives;
    uint16_t score;

    CAN_rdMsg(canId, &CAN_RxMsg); /* Read the message */

    LPC_CAN_TypeDef *pCAN = (canId == 1) ? LPC_CAN1 : LPC_CAN2;
    pCAN->CMR             = (1 << 2); /* Release receive buffer */

    time  = CAN_RxMsg.data[0];
    lives = CAN_RxMsg.data[1];
    score = (((uint16_t) CAN_RxMsg.data[2]) << 8) | CAN_RxMsg.data[3];

    displayTime(time);
    displayScore(score);
    displayLives(lives);
}

uint8_t Game_palySong(music_t *sound) {
    static uint8_t currentNote = 0;
    static uint8_t ticks       = 0;

    if (*sound == m_None)
        return FALSE;

    NOTE note = Music[*sound][currentNote];
    if (! isNotePlaying()) {
        ++ticks;
        if (ticks == UPTICKS) {
            ticks = 0;
            playNote(note);
            currentNote++;
        }
    }

    if (currentNote == sizeMusic[*sound]) {
        *sound      = m_None;
        currentNote = 0;
        return TRUE;
    }
    return FALSE;
}

PacMan PacMan_init(uint16_t cell_x, uint16_t cell_y, direction_t dir) {
    PacMan P = {
        .x      = border_cell(cell_x, xBorder),
        .y      = center_cell(cell_y, yBorder),
        .cell_x = cell_x,
        .cell_y = cell_y,
        .dir    = dir,
        .speed  = SPEED,
    };

    PacMan_draw(&P, Yellow);
    return P;
}

void PacMan_draw(PacMan *P, uint16_t color) {
    LCD_DrawCircle(P->x, P->y, PACMAN_R, color, TRUE);
}

void updateLives(Game *G) {
#ifdef CAN_ENABLE
    if (! (G->points % NEW_LIVE_PT)) {
        G->lives++;
#    if MUSIC
        sound = m_Chomp;
#    endif
    }
    Game_sendMsg(G, CAN_TX);
#else
    // Simualtor is slow so update when necessary
    if (! (G->points % NEW_LIVE_PT)) {
        displayLives(++G->lives);
#    if MUSIC
        sound = m_ExtraPac;
#    endif
    }
    displayScore(G->points);
#endif
}

void PacMan_move(Game *G, direction_t new_dir) {
    if (! G->is_start || ! G->is_running || new_dir == d_no_dir)
        return; // Exit if the game is not started or running

    PacMan *P = &(G->pacman);
    Ghost  *B = &(G->blinky);

    if (P->dir != d_no_dir) { // check if pacman is in the initial direction
        // Check if Pac-Man is at the center
        if (P->x != center_cell(P->cell_x, xBorder) || P->y != center_cell(P->cell_y, yBorder)) {
            PacMan_draw(P, BK_COLOR); // Clear previous position
            // update the position
            P->x += P->speed * moves[P->dir][0];
            P->y += P->speed * moves[P->dir][1];
            // Redraw Pac-Man in its new position after moving
            PacMan_draw(P, Yellow);
            return;
        }
        switch (map[P->cell_y][P->cell_x]) {
            case WALL:
            case GATE:
                return;
            case POW_PILL:
                B->mode   = gm_Frightened;
                B->timerF = FRIGHTENED_TIMER;
                if (Ghost_isFree(B) && B->dir < d_tot) {
                    if (B->x != center_cell(B->cell_x, xBorder) || B->y != center_cell(B->cell_y, yBorder)) {
                        B->cell_x -= moves[B->dir][0];
                        B->cell_y -= moves[B->dir][1];
                    }
                    B->dir ^= 1;
                }
                Ghost_draw(B, FALSE);
                // NOTE needs to go in the STAND_PILL case to handle points once
            case STAND_PILL:
                G->num_pill--;
                G->points += map[P->cell_y][P->cell_x] == STAND_PILL ? POINTS_SP : POINTS_PP;
                updateLives(G);
#if MUSIC
                sound = m_Chomp;
#endif
                map[P->cell_y][P->cell_x] = EMPTY; // Remove the pill from the map
                break;
            case TELEPORT_L:
            case TELEPORT_R:
                PacMan_draw(P, BK_COLOR);
                *P = PacMan_init(map[P->cell_y][P->cell_x] == TELEPORT_L
                                     ? 0
                                     : COLS - 1,
                                 (ROWS >> 1) - 1,
                                 P->dir);
                break;
        }
    }
    // Calculate target cell based on new direction
    uint8_t t_cx = P->cell_x + moves[new_dir][0],
            t_cy = P->cell_y + moves[new_dir][1];

    if (! isValid(t_cy, t_cx) || isBlocked(t_cy, t_cx))
        return;

    // update the direction if necessary
    if (P->dir != new_dir)
        P->dir = new_dir;
    // update the cell if necessary
    if (P->cell_x != t_cx)
        P->cell_x = t_cx;
    if (P->cell_y != t_cy)
        P->cell_y = t_cy;
}

Ghost Ghost_init(uint16_t cell_x, uint16_t cell_y, direction_t dir, ghost_mode_t mode, int32_t timerF, int32_t timerR) {
    Ghost G = {
        .x      = center_cell(cell_x, xBorder),
        .y      = center_cell(cell_y, yBorder),
        .cell_x = cell_x,
        .cell_y = cell_y,
        .dir    = dir,
        .speed  = SPEED,
        .mode   = mode,
        .timerF = timerF,
        .timerR = timerR,
    };

    Ghost_draw(&G, FALSE);
    return G;
}

void Ghost_draw(Ghost *G, uint8_t is_updating) {
    if (is_updating) {
        LCD_DrawCircle(G->x, G->y, PACMAN_R, BK_COLOR, TRUE);
        return;
    }
    if (G->timerR <= 0)
        LCD_DrawCircle(G->x, G->y, PACMAN_R, G->mode == gm_Chase ? Red : Blue, TRUE);
}

uint8_t Ghost_isFree(Ghost *G) {
    uint8_t cx = (COLS >> 1) - 1,
            cy = (ROWS >> 1) - 1;

    uint8_t in_spawn = G->cell_x >= cx - 3 && G->cell_x <= cx + 4
                       && G->cell_y >= cy - 2 && G->cell_y <= cy + 2;

    if (in_spawn) {
        if (map[cy - 2][cx] == GATE) {
            // open the gate
            LCD_DrawThickOrthogonalLine(border_cell(cx, xBorder), center_cell(cy - 2, yBorder),
                                        center_cell(cx + 1, xBorder) + CELL - 1, center_cell(cy - 2, yBorder),
                                        BK_COLOR, GATE_THICK);
            map[cy - 2][cx]     = EMPTY;
            map[cy - 2][cx + 1] = EMPTY;
        }
        return FALSE;
    }
    if (map[cy - 2][cx] == EMPTY) {
        // close the gate
        LCD_DrawThickOrthogonalLine(border_cell(cx, xBorder), center_cell(cy - 2, yBorder),
                                    center_cell(cx + 1, xBorder) + CELL - 1, center_cell(cy - 2, yBorder),
                                    Cyan, GATE_THICK);
        map[cy - 2][cx]     = GATE;
        map[cy - 2][cx + 1] = GATE;
    }
    return TRUE;
}

void Ghost_move(Game *G, int32_t t) {
    if (! G->is_start || ! G->is_running)
        return; // Exit if the game is not started or running

    Ghost  *B = &(G->blinky);
    PacMan *P = &(G->pacman);

    if (B->timerF > 0) { // decrease timer if present
        B->timerF -= t;
        if (B->timerF <= 0) { // reset original values only if timer is 0
            B->timerF = 0;
            B->mode   = gm_Chase;
            Ghost_draw(B, FALSE);
        }
    }
    if (B->timerR > 0) { // decrease timer if present
        B->timerR -= t;
        if (B->timerR <= 0) { // show ghost if timer is 0
            B->timerR = 0;
            Ghost_draw(B, FALSE);
        }
        return;
    }

    if (B->dir != d_no_dir) { // check if pacman is in the initial direction
        // Check if Ghost is at the center
        uint16_t tgt_x = center_cell(B->cell_x, xBorder);
        uint16_t tgt_y = center_cell(B->cell_y, yBorder);
        if (B->x != tgt_x || B->y != tgt_y) {
            Ghost_draw(B, TRUE); // Clear previous position
            // update the position
            B->x += B->speed * moves[B->dir][0];
            B->y += B->speed * moves[B->dir][1];

            uint8_t prev_cx = B->cell_x - moves[B->dir][0];
            uint8_t prev_cy = B->cell_y - moves[B->dir][1];
            if (isValid(prev_cy, prev_cx))
                drawCell(prev_cy, prev_cx);
            drawCell(B->cell_y, B->cell_x);
            // Redraw Ghost in its new position after moving
            Ghost_draw(B, FALSE);
            return;
        }
        switch (map[B->cell_y][B->cell_x]) {
            case WALL:
            case GATE:
                return;
            case TELEPORT_L:
            case TELEPORT_R:
                Ghost_draw(B, TRUE);
                *B = Ghost_init(map[B->cell_y][B->cell_x] == TELEPORT_L
                                    ? 0
                                    : COLS - 1,
                                (ROWS >> 1) - 1,
                                B->dir, B->mode, B->timerF, B->timerR);
                break;
        }
        if (P->cell_x == B->cell_x && P->cell_y == B->cell_y) {
            switch (B->mode) {
                case gm_Chase:
                    if (G->lives > 0)
                        G->lives--;
#ifdef CAN_ENABLE
                    Game_sendMsg(G, CAN_TX);
#else
                    displayLives(G->lives);
#endif
                    if (G->lives <= 0) {
                        Game_endHandler(G, " Game Over ", Red);
#if MUSIC
                        sound = m_Death;
#endif
                        return;
                    }
                    PacMan_draw(P, BK_COLOR);
                    G->is_running = FALSE;

                    *P = PacMan_init((COLS >> 1), 23, d_no_dir);
                    *B = Ghost_init(COLS >> 1, (ROWS >> 1) - 1, d_no_dir, gm_Chase, 0, 0);
                    break;
                case gm_Frightened:
                    G->points += POINTS_GHOST;
                    updateLives(G);
                    Ghost_draw(B, TRUE);
                    drawCell(B->cell_y, B->cell_x);
                    *B = Ghost_init(COLS >> 1, (ROWS >> 1) - 1, d_no_dir, gm_Chase, 0, GHOST_RESPAWN_T);
#if MUSIC
                    sound = m_EatGhost;
#endif
                    break;
            }
        }
    }

    direction_t newG_dir = Ghost_isFree(B)
                               ? Ghost_newDir(B, P)
                               : d_up;
    if (newG_dir == d_no_dir)
        return;
    // Calculate target cell based on new direction
    uint8_t t_cx = B->cell_x + moves[newG_dir][0],
            t_cy = B->cell_y + moves[newG_dir][1];

    if (! isValid(t_cy, t_cx) || isBlocked(t_cy, t_cx))
        return;

    // update the direction if necessary
    if (B->dir != newG_dir)
        B->dir = newG_dir;
    // update the cell if necessary
    if (B->cell_x != t_cx)
        B->cell_x = t_cx;
    if (B->cell_y != t_cy)
        B->cell_y = t_cy;
}

direction_t Ghost_newDir(Ghost *G, PacMan *P) {
    if (aStar(G, P) && dirCount > 0) {
        dirCount--;
        return dirs[dirCount];
    }

    // Fallback: continue in current direction if unblocked
    if (G->dir < d_tot) {
        uint8_t nr = G->cell_y + moves[G->dir][1];
        uint8_t nc = G->cell_x + moves[G->dir][0];
        if (isValid(nr, nc) && ! isBlocked(nr, nc))
            return G->dir;
    }
    // Turn into any open neighbor (prefer not reversing)
    direction_t reverseDir = (G->dir < d_tot) ? (direction_t) (G->dir ^ 1) : d_no_dir;
    for (direction_t d = 0; d < d_tot; d++) {
        if (d == reverseDir)
            continue;
        uint8_t nr = G->cell_y + moves[d][1];
        uint8_t nc = G->cell_x + moves[d][0];
        if (isValid(nr, nc) && ! isBlocked(nr, nc))
            return d;
    }
    for (direction_t d = 0; d < d_tot; d++) {
        uint8_t nr = G->cell_y + moves[d][1];
        uint8_t nc = G->cell_x + moves[d][0];
        if (isValid(nr, nc) && ! isBlocked(nr, nc))
            return d;
    }

    dirCount = 0;
    return d_no_dir;
}

void displayTime(uint8_t time) {
    char text[16] = "";
    sprintf(text, "%2d", time);
    uint8_t s_len = strlen(text);
    LCD_DrawRect((WIDTH >> 2) - (s_len >> 1), PADDING >> 1, s_len * TEXT_WIDTH, TEXT_HEIGHT, BK_COLOR, TRUE);
    GUI_CenterText(WIDTH >> 2, PADDING >> 1, (uint8_t *) text, s_len, White, BK_COLOR);
}

void displayScore(uint32_t score) {
    char text[16] = "";
    sprintf(text, "%d", score);
    GUI_CenterText((WIDTH * 3) >> 2, PADDING >> 1, (uint8_t *) text, strlen(text), White, BK_COLOR);
}

void displayLives(int8_t lives) {
    uint8_t  sep = 3;
    uint16_t y   = yBorder + CELL * ROWS + PACMAN_R + sep;
    uint16_t x   = xBorder;

    LCD_DrawRect(x, y, WIDTH,
                 TEXT_HEIGHT < (PACMAN_R << 1)
                     ? (PACMAN_R << 1)
                     : TEXT_HEIGHT,
                 BK_COLOR, TRUE);
    GUI_Text(x, y, (uint8_t *) "Lives: ", White, BK_COLOR);

    // Align the pacman lives after text
    x += 7 * TEXT_WIDTH;
    y += TEXT_HEIGHT >> 1;
    for (uint8_t i = 0; i < lives; i++) {
        x += (i ? (PACMAN_R << 1) + sep : PACMAN_R);
        LCD_DrawCircle(x, y, PACMAN_R, Yellow, TRUE);
    }
}

uint8_t drawCell(uint8_t r, uint8_t c) {
    uint16_t x = center_cell(c, xBorder),
             y = center_cell(r, yBorder);
    int8_t nr, nc;
    switch (map[r][c]) {
        case WALL:
            for (direction_t i = 0; i < d_tot; i += 2) {
                nr = r + moves[i][1];
                nc = c + moves[i][0];
                if (nr < 0 || nr >= ROWS || nc < 0 || nc >= COLS)
                    continue;
                switch (map[nr][nc]) {
                    case GATE:
                        LCD_DrawThickOrthogonalLine(x, y,
                                                    border_cell(nc, xBorder) - 1, center_cell(nr, yBorder),
                                                    Blue, WALL_THICK);
                        break;
                    case WALL:
                        LCD_DrawThickOrthogonalLine(x, y,
                                                    center_cell(nc, xBorder), center_cell(nr, yBorder),
                                                    Blue, WALL_THICK);
                        break;
                }
            }
            break;
        case STAND_PILL:
            LCD_DrawCircle(x, y, PILL_R, Yellow, TRUE);
            break;
        case POW_PILL:
            LCD_DrawCircle(x, y, PILL_R * 2, Yellow, TRUE);
            break;
        case GATE:
            LCD_DrawThickOrthogonalLine(border_cell(c, xBorder), y, x + CELL - 1, y, Cyan, GATE_THICK);
            break;
        default: break;
    }
    return map[r][c];
}

uint8_t drawLabyrinth() {
    uint8_t num_pills = 0;
    for (uint16_t i = 0; i < ROWS; i++) {
        for (uint16_t j = 0; j < COLS; j++) {
            uint8_t cell = drawCell(i, j);
            if (cell == STAND_PILL || cell == POW_PILL)
                num_pills++;
        }
    }
    return num_pills;
}

typedef struct {
    int16_t index;
    int16_t prio;
} heapItem;

typedef struct indexPQ {
    heapItem A[MAX_DIRECTIONS];
    int16_t  qp[MAX_DIRECTIONS];
    uint16_t size;
} IPQ, *PQ;

// A structure to hold the necessary parameters
typedef struct {
    uint8_t parent_r, parent_c;
    int16_t f, g, h;
} Astart_Cell;

#define A_MAX       0x7fff
#define INDEX(i, j) (i * COLS + j)
#define LEFT(i)     (i * 2 + 1)
#define RIGHT(i)    (i * 2 + 2)
#define PARENT(i)   ((i - 1) / 2)

static int16_t pervDist = -1;

static Astart_Cell cellDetails[ROWS][COLS] = {};
static uint8_t     closedList[ROWS][COLS]  = {};

static IPQ pq = {};

void PQ_initIP(PQ pq) {
    for (uint16_t i = 0; i < MAX_DIRECTIONS; i++)
        pq->A[i].index = pq->qp[i] = -1;
    pq->size = 0;
}

void PQ_insertIP(PQ pq, uint16_t index, uint16_t prio) {
    uint16_t i = pq->size++;
    while (i >= 1 && pq->A[PARENT(i)].prio > prio) {
        pq->A[i]               = pq->A[PARENT(i)];
        pq->qp[pq->A[i].index] = i;
        i                      = PARENT(i);
    }
    pq->A[i].index = index;
    pq->A[i].prio  = prio;
    pq->qp[index]  = i;
}

void SwapIP(PQ pq, uint16_t pos1, uint16_t pos2) {
    heapItem temp;
    uint16_t index1, index2;
    temp        = pq->A[pos1];
    pq->A[pos1] = pq->A[pos2];
    pq->A[pos2] = temp;
    // update correspondence index-pos
    index1         = pq->A[pos1].index;
    index2         = pq->A[pos2].index;
    pq->qp[index1] = pos1;
    pq->qp[index2] = pos2;
}

void HEAP_ifyIP(PQ pq, uint16_t i) {
    uint16_t l, r, smallest;
    l = LEFT(i);
    r = RIGHT(i);
    if (l < pq->size && (pq->A[l].prio < pq->A[i].prio))
        smallest = l;
    else
        smallest = i;
    if (r < pq->size && (pq->A[r].prio < pq->A[smallest].prio))
        smallest = r;
    if (smallest != i) {
        SwapIP(pq, i, smallest);
        HEAP_ifyIP(pq, smallest);
    }
}

uint16_t PQ_extract(PQ pq) {
    SwapIP(pq, 0, pq->size - 1);
    uint16_t res = pq->A[pq->size - 1].index;
    pq->qp[res]  = -1;

    pq->A[pq->size].index = -1;
    pq->size--;
    HEAP_ifyIP(pq, 0);
    return res;
}

void PQ_changeIP(PQ pq, int index, int prio) { // O(log n)
    int      pos  = pq->qp[index];
    heapItem temp = pq->A[pos];
    temp.prio     = prio; // new prio
    while (pos >= 1 && pq->A[PARENT(pos)].prio > prio) {
        pq->A[pos]               = pq->A[PARENT(pos)];
        pq->qp[pq->A[pos].index] = pos;
        pos                      = PARENT(pos);
    }
    pq->A[pos]    = temp;
    pq->qp[index] = pos;
    HEAP_ifyIP(pq, pos);
}

uint8_t isDestination(int c_row, int c_col, int d_row, int d_col) {
    return c_row == d_row && c_col == d_col;
}

// Heuristic function to calculate the 'h' value
uint16_t calculateHValue(uint8_t c_row, uint8_t c_col, uint8_t d_row, uint8_t d_col) {
    return abs(c_row - d_row) + abs(c_col - d_col);
}

// Reset cell details for reuse in A* search
void resetCellDetails() {
    for (int i = 0; i < ROWS; i++) {
        for (int j = 0; j < COLS; j++) {
            cellDetails[i][j].f        = A_MAX;
            cellDetails[i][j].g        = A_MAX;
            cellDetails[i][j].h        = A_MAX;
            cellDetails[i][j].parent_r = -1;
            cellDetails[i][j].parent_c = -1;

            closedList[i][j] = FALSE;
        }
    }
}

direction_t findDir(uint8_t c_row, uint8_t c_col, uint8_t d_row, uint8_t d_col) {
    int8_t dr = c_row - d_row,
           dc = c_col - d_col;
    for (direction_t k = 0; k < d_tot; k++)
        if (dc == moves[k][0] && dr == moves[k][1])
            return k;
    return d_no_dir;
}

// Function to find the farthest corner position from Pac-Man's position
void findFarthestCorner(PacMan *P, uint8_t *fRow, uint8_t *fCol) {
    // Define walkable corners inside perimeter walls
    const uint8_t corners[4][2] = {
        { 1,        1        },
        { 1,        COLS - 2 },
        { ROWS - 2, 1        },
        { ROWS - 2, COLS - 2 }
    };
    uint16_t maxDist = 0;
    *fRow = corners[0][0];
    *fCol = corners[0][1];
    for (uint8_t i = 0; i < 4; i++) {
        uint8_t corR = corners[i][0],
                corC = corners[i][1];
        // Calculate distance
        uint16_t dist = calculateHValue(corR, corC, P->cell_y, P->cell_x);
        if (dist > maxDist) {
            maxDist = dist;
            *fRow   = corR;
            *fCol   = corC;
        }
    }
}

// A* Algorithm for Ghost chasing or fleeing from Pac-Man.
uint8_t aStar(Ghost *G, PacMan *P) {
    uint8_t destR, destC; // Destination: Pac-Man in Chase mode, Farthest Corner in Frightened mode
    if (G->mode == gm_Chase) {
        destR = P->cell_y;
        destC = P->cell_x;
    } else {
        findFarthestCorner(P, &destR, &destC);
    }

    // check if either ghost or destination is valid
    if (! (isValid(G->cell_y, G->cell_x) && isValid(destR, destC)))
        return FALSE;

    // check if ghost or destination is blocked
    if (isBlocked(G->cell_y, G->cell_x) || isBlocked(destR, destC))
        return FALSE;

    // If the destination cell is the same as source cell
    if (isDestination(G->cell_y, G->cell_x, destR, destC))
        return FALSE;

    resetCellDetails();

    // Initializing the parameters of the starting node (Blinky).
    cellDetails[G->cell_y][G->cell_x].f        = 0;
    cellDetails[G->cell_y][G->cell_x].g        = 0;
    cellDetails[G->cell_y][G->cell_x].h        = 0;
    cellDetails[G->cell_y][G->cell_x].parent_r = -1;
    cellDetails[G->cell_y][G->cell_x].parent_c = -1;

    PQ_initIP(&pq);
    // Put Blinky's starting position on the priority queue and set its 'f' as 0.
    PQ_insertIP(&pq, INDEX(G->cell_y, G->cell_x), 0);

    while (pq.size > 0) {
        uint16_t curIndex = PQ_extract(&pq);

        uint8_t curRow = curIndex / COLS,
                curCol = curIndex % COLS,
                newRow, newCol;

        closedList[curRow][curCol] = TRUE;

        for (direction_t d = 0; d < d_tot; d++) {
            newRow = curRow + moves[d][1];
            newCol = curCol + moves[d][0];

            // Only process this cell if this is a valid one
            if (! isValid(newRow, newCol))
                continue;
            // If the destination cell is the same as the current successor
            if (isDestination(newRow, newCol, destR, destC)) {
                // Reconstruct path into directions array.
                dirs[0]  = findDir(destR, destC, curRow, curCol);
                dirCount = 1;
                while (curRow != G->cell_y || curCol != G->cell_x) {
                    uint8_t pR = cellDetails[curRow][curCol].parent_r;
                    uint8_t pC = cellDetails[curRow][curCol].parent_c;
                    if (pR == (uint8_t) -1 || pC == (uint8_t) -1)
                        break;
                    dirs[dirCount++] = findDir(curRow, curCol, pR, pC);
                    curRow = pR;
                    curCol = pC;
                }
                return TRUE;
            }

            // In Frightened mode, treat Pac-Man's tile as an obstacle so Blinky routes around Pac-Man
            uint8_t isPacTile = (G->mode == gm_Frightened && newRow == P->cell_y && newCol == P->cell_x);
            if (! (closedList[newRow][newCol] || isBlocked(newRow, newCol) || isPacTile)) {
                int16_t gNew = cellDetails[curRow][curCol].g + 1;
                int16_t hNew = calculateHValue(newRow, newCol, destR, destC);
                int16_t fNew = gNew + hNew;

                if (cellDetails[newRow][newCol].f == A_MAX || cellDetails[newRow][newCol].f > fNew) {
                    PQ_insertIP(&pq, INDEX(newRow, newCol), fNew);
                    // Update the details of this cell
                    cellDetails[newRow][newCol].f        = fNew;
                    cellDetails[newRow][newCol].g        = gNew;
                    cellDetails[newRow][newCol].h        = hNew;
                    cellDetails[newRow][newCol].parent_r = curRow;
                    cellDetails[newRow][newCol].parent_c = curCol;
                }
            }
        }
    }

    return FALSE;
}
