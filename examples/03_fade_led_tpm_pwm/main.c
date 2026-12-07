/*
 * 03 - Fade an LED with hardware PWM and a timer interrupt
 *
 * TPM2 channel 0 generates PWM on the red LED in hardware. TPM0 overflows
 * periodically; its interrupt nudges the PWM duty cycle up or down, so the LED
 * breathes while main() does nothing.
 *
 * Pins:   PTB18 -> on-board red LED (TPM2_CH0, pin function ALT3, active low)
 * Wiring: none
 * Clock:  TPM clock = MCGFLLCLK (SIM_SOPT2 TPMSRC = 01), about 20.97 MHz after reset.
 *         TPM0: prescaler /32, MOD 3750 -> about 175 duty-cycle steps per second.
 */
#include "MKL25Z4.h"

static volatile int brightness = 0;  /* 0..255 */
static volatile int direction = 1;   /* +1 brightening, -1 dimming */

static void init_pwm(void)
{
    PORTB_PCR18 = 0x00000300;  /* PTB18: MUX = 3 (TPM2_CH0) */

    TPM2_SC = 0;               /* stop the counter while configuring */
    TPM2_MOD = 255;            /* PWM period: 256 counts */
    TPM2_C0SC = 0x28;          /* MSB = 1, ELSB = 1: edge-aligned PWM, high-true pulses */
    TPM2_C0V = 255;            /* initial compare value */
    TPM2_SC = 0x08;            /* CMOD = 01: count on the TPM clock, prescaler /1 */
}

static void init_timer(void)
{
    SIM_SCGC6 |= 0x01000000;   /* TPM0 clock gate */

    TPM0_SC = 0x0D;            /* CMOD = 01, PS = 101 (/32) */
    TPM0_MOD = 3750;
    TPM0_SC |= 0x40;           /* TOIE: interrupt on overflow */
    NVIC_EnableIRQ(TPM0_IRQn);
}

int main(void)
{
    SIM_SCGC5 |= 0x00000400;   /* PORTB clock gate */
    SIM_SCGC6 |= 0x04000000;   /* TPM2 clock gate */
    SIM_SOPT2 |= 0x01000000;   /* TPMSRC = 01: MCGFLLCLK (or MCGPLLCLK/2) */

    init_pwm();
    init_timer();

    while (1) {
        /* all the work happens in TPM0_IRQHandler */
    }
}

void TPM0_IRQHandler(void)
{
    TPM0_SC |= 0x80;           /* TOF is write-1-to-clear */

    brightness += direction;
    if (brightness >= 255 || brightness <= 0) {
        direction = -direction;
    }
    TPM2_C0V = 255 - brightness;  /* LED is active low */
}
