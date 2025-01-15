#include "music.h"

#include "../timer/timer.h"

void playNote(NOTE note) {
    if (note.freq != PAUSE) {
        reset_timer(2);
        init_timer(2, note.freq * AMPLIFIER * VOLUME);
        enable_timer(2);
    }
    reset_timer(3);
    init_timer(3, note.duration);
    enable_timer(3);
}

uint8_t isNotePlaying(void) {
    return ((LPC_TIM2->TCR != 0) || (LPC_TIM3->TCR != 0));
}
