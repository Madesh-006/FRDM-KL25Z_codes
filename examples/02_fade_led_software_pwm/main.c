/*
 * 02 - Fade an LED with software PWM
 *
 * Fades the blue LED in and out by toggling it from a busy loop and slowly
 * changing the on/off ratio (the duty cycle). Compare with 03, where a timer
 * generates the PWM in hardware and the CPU is free.
 *
 * Pins:   PTD1 -> on-board blue LED (active low)
 * Wiring: none
 */
#include "MKL25Z4.h"

static void delay(int32_t count)
{
    for (int32_t j = 0; j < count; j++) {
        __NOP();
    }
}

int main(void)
{
    SIM_SCGC5 = 0x00003F00;   /* clock gates for PORTA..PORTE */
    PORTD_PCR1 = 0x00000100;  /* PTD1: MUX = 1 (GPIO) */
    GPIOD_PDDR = 0xFFFFFFFF;  /* port D pins are outputs */

    const int32_t period = 5000;  /* one PWM period, in delay() loop counts */

    while (1) {
        /* The LED is active low, so the time spent high is the time it is off. */
        for (int32_t i = period; i > 0; i -= 5) {   /* fade in */
            GPIOD_PDOR = 0xFFFFFFFF;
            delay(i);
            GPIOD_PDOR = 0x00000000;
            delay(period - i);
        }
        for (int32_t i = period; i > 0; i -= 5) {   /* fade out */
            GPIOD_PDOR = 0xFFFFFFFF;
            delay(period - i);
            GPIOD_PDOR = 0x00000000;
            delay(i);
        }
    }
}
