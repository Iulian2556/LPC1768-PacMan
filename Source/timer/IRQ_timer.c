/*********************************************************************************************************
**--------------File Info---------------------------------------------------------------------------------
** File name:           IRQ_timer.c
** Last modified Date:  2014-09-25
** Last Version:        V1.00
** Descriptions:        functions to manage T0 and T1 interrupts
** Correlated files:    timer.h
**--------------------------------------------------------------------------------------------------------
*********************************************************************************************************/
#include "../GLCD/GLCD.h"
#include "../pacman.h"
#include "LPC17xx.h"
#include "music/music.h"
#include "timer.h"

#include <stdlib.h>

extern Game        G;
extern direction_t new_dir;

extern music_t sound;

uint16_t SinTable[NOTE_DIVISOR] = {
    410, 467, 523, 576, 627, 673, 714, 749, 778,
    799, 813, 819, 817, 807, 789, 764, 732, 694,
    650, 602, 550, 495, 438, 381, 324, 270, 217,
    169, 125, 87, 55, 30, 12, 2, 0, 6,
    20, 41, 70, 105, 146, 193, 243, 297, 353
};

/******************************************************************************
** Function name:		Timer0_IRQHandler
**
** Descriptions:		Timer/Counter 0 interrupt handler
**
** parameters:			None
** Returned value:		None
**
******************************************************************************/

void TIMER0_IRQHandler(void) {
    if (G.is_start && G.is_running) {
        PacMan_move(&G, new_dir);
        Ghost_move(&G, (int32_t) LPC_TIM0->MR0);

        Game_generatePowerPill(&G, (GAME_TIMER - G.time) * SEC, POW_PILL_SPAWN_MIN_T, POW_PILL_SPAWN_MAX_T);

        if (! G.num_pill) {
            Game_endHandler(&G, " Victory! ", Green);
        }
#if MUSIC
        Game_palySong(&sound);
#endif
        if (! G.is_start) {
            disable_timer(0);
            disable_timer(1);
        }
    }
    LPC_TIM0->IR = 1; /* clear interrupt flag */
    return;
}

/******************************************************************************
** Function name:		Timer1_IRQHandler
**
** Descriptions:		Timer/Counter 1 interrupt handler
**
** parameters:			None
** Returned value:		None
**
******************************************************************************/

void TIMER1_IRQHandler(void) {
    if (G.is_start) {
#ifdef CAN_ENABLE
        G.time--;
        Game_sendMsg(&G, CAN_TX);
#else
        displayTime(--G.time);
#endif

        if (! G.time) {
            Game_endHandler(&G, " Game Over ", Red);
            disable_timer(0);
            disable_timer(1);
        }
    }

    LPC_TIM1->IR = 1; /* clear interrupt flag */
    return;
}

void TIMER2_IRQHandler(void) {
    static int sineticks = 0;
    /* DAC management */
    static int currentValue;
    currentValue = SinTable[sineticks];
    currentValue -= 410;
    currentValue /= 1;
    currentValue += 410;
    LPC_DAC->DACR = currentValue << 6;

    sineticks++;
    sineticks %= NOTE_DIVISOR;

    LPC_TIM2->IR = 1; /* clear interrupt flag */
    return;
}

void TIMER3_IRQHandler(void) {
    disable_timer(2);
    LPC_TIM3->IR = 1; /* clear interrupt flag */
    return;
}

/******************************************************************************
**                            End Of File
******************************************************************************/
