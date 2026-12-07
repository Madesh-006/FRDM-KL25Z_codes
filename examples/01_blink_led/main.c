/*
 * 01 - Blink the on-board LED (GPIO)
 *
 * Blinks the green LED of the FRDM-KL25Z's RGB LED with a busy-wait delay.
 *
 * Pins:   PTB19 -> on-board green LED (active low: writing 0 turns it on)
 * Wiring: none, the LED is on the board
 *
 * Steps shown: enable the port clock (SIM_SCGC5), select the GPIO function for
 * the pin (PORTx_PCRn MUX = 1), make it an output (GPIOx_PDDR), drive it (GPIOx_PDOR).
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
    SIM_SCGC5 = 0x00003F00;    /* clock gates for PORTA..PORTE */
    PORTB_PCR19 = 0x00000100;  /* PTB19: MUX = 1 (GPIO) */
    GPIOB_PDDR = 0xFFFFFFFF;   /* every port B pin is an output (only PTB19 is muxed to GPIO) */

    while (1) {
        GPIOB_PDOR = 0xFFFFFFFF;   /* high: LED off */
        delay(1000000);
        GPIOB_PDOR = 0x00000000;   /* low: LED on */
        delay(1000000);
    }
}
