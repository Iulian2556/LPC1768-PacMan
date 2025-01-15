/*********************************************************************************************************
**--------------File Info---------------------------------------------------------------------------------
** File name:           IRQ_RIT.c
** Last modified Date:  2014-09-25
** Last Version:        V1.00
** Descriptions:        functions to manage T0 and T1 interrupts
** Correlated files:    RIT.h
**--------------------------------------------------------------------------------------------------------
*********************************************************************************************************/
#include "GLCD/GLCD.h"
#include "LPC17xx.h"
#include "RIT.h"
#include "pacman.h"
#include "timer/timer.h"

/******************************************************************************
** Function name:		RIT_IRQHandler
**
** Descriptions:		REPETITIVE INTERRUPT TIMER handler
**
** parameters:			None
** Returned value:		None
**
******************************************************************************/

extern Game     G;
extern music_t  sound;
extern uint32_t seed;

uint8_t     bt_down = 0;
direction_t new_dir = d_tot;

void RIT_IRQHandler(void) {
    static uint8_t right = 0, left = 0, down = 0, up = 0;

    if ((LPC_GPIO1->FIOPIN & (1 << 26)) == 0) {
        /* Joytick DOWN pressed */
        down++;
        switch (down) {
            case 1:
                new_dir = d_down;
                break;
            default: break;
        }
    } else
        down = 0;

    if ((LPC_GPIO1->FIOPIN & (1 << 27)) == 0) {
        /* Joytick LEFT pressed */
        left++;
        switch (left) {
            case 1:
                new_dir = d_left;
                break;
            default:
                break;
        }
    } else
        left = 0;

    if ((LPC_GPIO1->FIOPIN & (1 << 28)) == 0) {
        /* Joytick RIGHT pressed */
        right++;
        switch (right) {
            case 1:
                new_dir = d_right;
                break;
            default:
                break;
        }
    } else
        right = 0;

    if ((LPC_GPIO1->FIOPIN & (1 << 29)) == 0) {
        /* Joytick UP pressed */
        up++;
        switch (up) {
            case 1:
                new_dir = d_up;
                break;
            default:
                break;
        }
    } else
        up = 0;

    /* button management */
    if (bt_down >= 1) {
        if ((LPC_GPIO2->FIOPIN & (1 << 10)) == 0) { /* KEY0 pressed */
            switch (bt_down) {
                case 2: /* pay attention here: please see slides 19_ to understand value 2 */
                    if (! G.is_start) {
                        new_dir = d_no_dir;
                        // disable the timer for the seed
                        disable_timer(0);
                        disable_timer(1);
                        // set the seed with the random values for the timers and RIT
                        seed = LPC_TIM0->TC ^ (LPC_TIM1->TC << 13) ^ (LPC_RIT->RICOUNTER << 7);
                        // initialize and start the game timer
                        init_timer(0, 0x0004C4B4); // 25ms * 25MHz
                        init_timer(1, 0x017D7840); // 1s * 25MHz
                        reset_timer(0), reset_timer(1);
                        enable_timer(0), enable_timer(1);
                        Game_start(&G);
                        break;
                    }
                    if (G.is_running) {
                        // the game needs to stop
                        Game_stop(&G, " PAUSE ", White);
                        disable_timer(0);
                        disable_timer(1);
                    } else {
                        // the game is in the "pause" start so needs to start
                        Game_start(&G);
                        enable_timer(0);
                        enable_timer(1);
                    }
                    // game_paused++;
                    break;
                default:
                    break;
            }
            bt_down++;
        } else { /* button released */
            bt_down = 0;
            NVIC_EnableIRQ(EINT0_IRQn);       /* enable Button interrupts			*/
            LPC_PINCON->PINSEL4 |= (1 << 20); /* External interrupt 0 pin selection */
        }
    }

    reset_RIT();

#if MUSIC
    static uint8_t song_played = FALSE;
    song_played                = Game_palySong(&sound);
#endif
    LPC_RIT->RICTRL |= 0x1; /* clear interrupt flag */
    return;
}

/******************************************************************************
**                            End Of File
******************************************************************************/
