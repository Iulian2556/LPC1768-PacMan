/****************************************Copyright (c)****************************************************
**
**                                 http://www.powermcu.com
**
**--------------File Info---------------------------------------------------------------------------------
** File name:               main.c
** Descriptions:            The GLCD application function
**
**--------------------------------------------------------------------------------------------------------
** Created by:              AVRman
** Created date:            2010-11-7
** Version:                 v1.0
** Descriptions:            The original version
**
**--------------------------------------------------------------------------------------------------------
** Modified by:             Paolo Bernardi
** Modified date:           03/01/2020
** Version:                 v2.0
** Descriptions:            basic program for LCD and Touch Panel teaching
**
*********************************************************************************************************/

/* Includes ------------------------------------------------------------------*/
#include "CAN/CAN.h"
#include "GLCD/GLCD.h"
#include "LPC17xx.h"
#include "RIT/RIT.h"
#include "button_EXINT/button.h"
#include "joystick/joystick.h"
#include "pacman.h"
#include "timer/timer.h"

#ifdef SIMULATOR
extern uint8_t ScaleFlag; // <- ScaleFlag needs to visible in order for the emulator to find the symbol
                          // (can be placed also inside system_LPC17xx.h but since it is RO, it needs more work)
#endif

Game G;

int main(void) {
    SystemInit(); /* System Initialization (i.e., PLL)  */

    LCD_Initialization();
    BUTTON_init();
    joystick_init();
    init_RIT(0x004C4B40); // 50ms * 100MHz
    CAN_Init();

    // Timer initialize to get a seed for the random time
    init_timer(0, 0x59682F00); // 60s * 25MHz
    LPC_TIM0->MCR = 2;         // no interrupt temporally
    init_timer(1, 0x017D7840); // 1s * 25MHz
    LPC_TIM1->MCR = 2;         // no interrupt temporally

    // Timer values after the start of the game
    // init_timer(0, 0x0004C4B4); // 25ms * 25MHz
    // init_timer(1, 0x017D7840); // 1s * 25MHz

    G = Game_init();

    enable_RIT();
    enable_timer(0);
    enable_timer(1);

    LPC_SC->PCON |= 0x1; /* power-down	mode*/
    LPC_SC->PCON &= ~(0x2);

    /* Configure P0.26 as AOUT (DAC output): PINSEL1[21:20] = 01 */
    LPC_PINCON->PINSEL1 |= (1 << 20);
    LPC_PINCON->PINSEL1 &= ~(1 << 21);
    LPC_GPIO0->FIODIR   |= (1 << 26);

    while (1) {
        __ASM("wfi");
    }
}

/*********************************************************************************************************
      END FILE
*********************************************************************************************************/
