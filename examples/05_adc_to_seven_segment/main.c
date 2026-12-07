/*
 * 05 - Show an ADC reading on a seven-segment display
 *
 * Reads PTB0 with the ADC (8-bit, 0-255) and shows reading / 25 as one digit
 * (readings of 225 and above show 9). Turn a potentiometer and the digit follows.
 *
 * Wiring: the display exactly as in 04_seven_segment_counter
 *         (a..g, dp = PTC7, PTC0, PTC3, PTC4, PTC5, PTC6, PTC10, PTC11; common anode)
 *         PTB0 (Arduino header A0, ADC0_SE8) <- potentiometer wiper, 0-3.3 V
 */
#include "MKL25Z4.h"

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
    SIM_SCGC5 |= 0x00003F00;   /* clock gates for PORTA..PORTE */
    SIM_SCGC6 |= 0x08000000;   /* ADC0 clock gate (bit 27) */

    PORTB_PCR0 = 0x00000000;   /* PTB0: MUX = 0 (analog input) */
    ADC0_CFG1 = 0x00000000;    /* 8-bit conversions, bus clock, no divide */

    /* segment pins: MUX = 1 (GPIO) */
    PORTC_PCR0 |= 0x00000100;
    PORTC_PCR3 |= 0x00000100;
    PORTC_PCR4 |= 0x00000100;
    PORTC_PCR5 |= 0x00000100;
    PORTC_PCR6 |= 0x00000100;
    PORTC_PCR7 |= 0x00000100;
    PORTC_PCR10 |= 0x00000100;
    PORTC_PCR11 |= 0x00000100;
    GPIOC_PDDR = 0xFFFFFFFF;

    GPIOC_PDOR = digit_pattern[0];

    while (1) {
        ADC0_SC1A = 0x00000008;              /* start a conversion: channel AD8 = PTB0 */
        while (!(ADC0_SC1A & 0x00000080)) {  /* COCO is set when the conversion completes */
            __NOP();
        }
        uint32_t reading = ADC0_RA;          /* result register, 0-255 */
        uint32_t digit = reading / 25;
        if (digit > 9) {
            digit = 9;
        }
        GPIOC_PDOR = digit_pattern[digit];
        delay(2000000);
    }
}
