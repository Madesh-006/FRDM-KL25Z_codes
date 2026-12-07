/*
 * 04 - Count 0-9 on a seven-segment display
 *
 * Shows the digits 0 to 9 in turn on one common-anode seven-segment display.
 *
 * Wiring (common anode: a segment lights when its pin is driven LOW;
 * use a series resistor, e.g. 330 ohm, on every segment):
 *
 *      segment   a     b     c     d     e     f     g     dp
 *      pin       PTC7  PTC0  PTC3  PTC4  PTC5  PTC6  PTC10 PTC11
 *
 * The same wiring is used by 05_adc_to_seven_segment and the heap elevator.
 */
#include "MKL25Z4.h"

/* PTC output values for 0-9 with the wiring above (dp stays off). */
static const uint32_t digit_pattern[10] = {
    0x00000C00, 0x00000CF0, 0x00000848, 0x00000B66, 0x000008B0,
    0x00000821, 0x00000801, 0x00000C70, 0x00000800, 0x00000820,
};

static void delay(int32_t count)
{
    for (int32_t j = 0; j < count; j++) {
        __NOP();
    }
}

int main(void)
{
    SIM_SCGC5 = 0x00000800;  /* PORTC clock gate */

    /* segment pins: MUX = 1 (GPIO) */
    PORTC_PCR0 = 0x00000100;
    PORTC_PCR3 = 0x00000100;
    PORTC_PCR4 = 0x00000100;
    PORTC_PCR5 = 0x00000100;
    PORTC_PCR6 = 0x00000100;
    PORTC_PCR7 = 0x00000100;
    PORTC_PCR10 = 0x00000100;
    PORTC_PCR11 = 0x00000100;
    GPIOC_PDDR = 0xFFFFFFFF;

    while (1) {
        for (int d = 0; d < 10; d++) {
            GPIOC_PDOR = digit_pattern[d];
            delay(2000000);
        }
    }
}
