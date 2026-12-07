/*
 * 06 - Show an ADC reading on a two-digit multiplexed seven-segment display
 *
 * Reads PTB0 with the ADC (8-bit, 0-255), divides by 3 (0-85) and shows the
 * result on two digits that share their segment lines. The digits are lit one
 * at a time, fast enough that both appear steady (multiplexing).
 *
 * Wiring (common-anode digits: a segment lights when its pin is LOW):
 *
 *      segment   a     b     c     d     e     f     g
 *      pin       PTC1  PTC3  PTC5  PTC7  PTC9  PTC11 PTC13
 *
 *      PTA1 high -> tens digit on      PTA2 high -> ones digit on
 *      (drive each digit's common anode through a transistor)
 *
 *      PTB0 (Arduino header A0, ADC0_SE8) <- potentiometer wiper, 0-3.3 V
 *
 * PTC15 and PTC16 are also outputs. The patterns below keep PTC16 high and
 * drive PTC15 low for the digits 3 and 4 only.
 */
#include "MKL25Z4.h"

/* PTC output values for 0-9 with the wiring above. */
static const uint32_t digit_pattern[10] = {
    0x1A000, 0x1AA82, 0x18820, 0x10A00, 0x10282,
    0x18208, 0x18008, 0x1AA80, 0x18000, 0x18280,
};

static const int32_t switch_time = 100;  /* delay() counts each digit stays lit */

static void delay(int32_t count)
{
    for (int32_t j = 0; j < count; j++) {
        __NOP();
    }
}

static void segments_off(void) { GPIOC_PDOR = 0xFFFFFF; }
static void select_tens(void)  { GPIOA_PDOR = 0x2; }   /* PTA1 */
static void select_ones(void)  { GPIOA_PDOR = 0x4; }   /* PTA2 */

static void show_digit(int digit)
{
    if (digit >= 0 && digit <= 9) {
        GPIOC_PDOR = digit_pattern[digit];
    }
}

static void show_two_digits(int value)
{
    select_tens();
    segments_off();          /* blank first, so the old digit does not ghost */
    show_digit(value / 10);
    delay(switch_time);

    select_ones();
    segments_off();
    show_digit(value % 10);
    delay(switch_time);
}

int main(void)
{
    SIM_SCGC5 |= 0x00000E00;   /* PORTA, PORTB, PORTC clock gates */
    SIM_SCGC6 |= 0x08000000;   /* ADC0 clock gate */
    ADC0_CFG1 = 0x00000000;    /* 8-bit conversions, bus clock, no divide */

    PORTB_PCR0 = 0x00000000;   /* PTB0: MUX = 0 (analog) */

    /* segment and digit-select pins: MUX = 1 (GPIO) */
    PORTC_PCR1 |= 0x00000100;
    PORTC_PCR3 |= 0x00000100;
    PORTC_PCR5 |= 0x00000100;
    PORTC_PCR7 |= 0x00000100;
    PORTC_PCR9 |= 0x00000100;
    PORTC_PCR11 |= 0x00000100;
    PORTC_PCR13 |= 0x00000100;
    PORTC_PCR15 |= 0x00000100;
    PORTC_PCR16 |= 0x00000100;
    PORTA_PCR1 |= 0x00000100;
    PORTA_PCR2 |= 0x00000100;
    GPIOC_PDDR = 0xFFFFFFFF;
    GPIOA_PDDR = 0xFFFFFFFF;

    while (1) {
        ADC0_SC1A = 0x00000008;            /* start a conversion on channel 8 (PTB0) */
        while (!(ADC0_SC1A & 0x00000080)) { /* wait for COCO */
            __NOP();
        }
        uint32_t reading = ADC0_RA;        /* 0-255 */
        show_two_digits((int)(reading / 3));
    }
}
