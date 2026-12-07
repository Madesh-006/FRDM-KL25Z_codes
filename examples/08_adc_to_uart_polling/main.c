/*
 * 08 - Send ADC readings over UART (polling)
 *
 * Converts PTB0 (8-bit, 0-255) and sends each result as ONE RAW BYTE over
 * UART0 at 9600 baud, 8N1. A text terminal will show odd characters; use a
 * terminal in hex mode, or read the port from a script.
 *
 * Pins:   PTB0 (Arduino header A0, ADC0_SE8) <- analog input, 0-3.3 V
 *         PTA2 -> UART0_TX, on the OpenSDA USB virtual COM port
 * Clock:  UART0 clock = MCGFLLCLK, about 20.97 MHz after reset.
 */
#include "MKL25Z4.h"

static void delay(int32_t count)
{
    for (int32_t j = 0; j < count; j++) {
        __NOP();
    }
}

static void wait_tx_empty(void)
{
    while (!(UART0_S1 & 0x80)) {  /* TDRE */
        __NOP();
    }
}

int main(void)
{
    SIM_SCGC5 |= 0x00000600;   /* PORTA and PORTB clock gates */
    SIM_SCGC6 |= 0x08000000;   /* ADC0 clock gate */
    ADC0_CFG1 = 0x00000000;    /* 8-bit conversions, bus clock, no divide */
    PORTB_PCR0 = 0x00000000;   /* PTB0: analog */

    PORTA_PCR2 |= 0x00000200;  /* PTA2: MUX = 2 (UART0_TX) */
    SIM_SCGC4 |= 0x00000400;   /* UART0 clock gate */
    SIM_SOPT2 = 0x04000000;    /* UART0SRC = 01: MCGFLLCLK */
    SIM_SOPT5 = 0x00000000;    /* UART0 TX on its pin, no modulation */

    UART0_C2 = 0x00;           /* transmitter off while the baud rate is set */
    uint16_t sbr = (uint16_t)(20971520 / (16 * 9600));  /* = 136 */
    UART0_BDH = (sbr >> 8) & 0x1F;  /* SBR is 13 bits: 5 here ... */
    UART0_BDL = sbr & 0xFF;         /* ... and 8 here */
    UART0_C2 = 0x08;           /* TE: transmitter on */

    while (1) {
        ADC0_SC1A = 0x00000008;              /* start a conversion on AD8 (PTB0) */
        while (!(ADC0_SC1A & 0x00000080)) {  /* COCO */
            __NOP();
        }
        uint32_t reading = ADC0_RA;

        wait_tx_empty();
        UART0_D = (uint8_t)reading;
        delay(100000);
    }
}
