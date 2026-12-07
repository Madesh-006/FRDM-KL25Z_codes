/*
 * 09 - Send ADC readings over UART (interrupt driven)
 *
 * The UART0 "transmit buffer empty" interrupt drives everything: each time it
 * fires, the handler sends the latest ADC result (ONE RAW BYTE, 0-255) and
 * starts the next conversion. main() only sets things up and then idles.
 *
 * Pins:   PTB1 (Arduino header A1, ADC0_SE9) <- analog input, 0-3.3 V
 *         PTA2 -> UART0_TX, on the OpenSDA USB virtual COM port (9600 baud, 8N1)
 * Clock:  UART0 clock = MCGFLLCLK, about 20.97 MHz after reset.
 */
#include "MKL25Z4.h"

int main(void)
{
    SIM_SOPT2 |= (1 << 26);              /* UART0SRC = 01: MCGFLLCLK */
    SIM_SCGC6 |= (1 << 27);              /* ADC0 clock gate */
    SIM_SCGC4 |= (1 << 10);              /* UART0 clock gate */
    SIM_SCGC5 |= (1 << 9) | (1 << 10);   /* PORTA and PORTB clock gates */

    PORTA_PCR2 = PORT_PCR_MUX(2);        /* PTA2: UART0_TX */
    PORTB_PCR1 = PORT_PCR_MUX(0);        /* PTB1: analog */

    uint16_t sbr = (uint16_t)(20971520 / (16 * 9600));  /* = 136 */
    UART0_BDH = (sbr >> 8) & 0x1F;
    UART0_BDL = sbr & 0xFF;

    ADC0_CFG1 = 0x0;                     /* 8-bit conversions */
    ADC0_SC1A = 0x09;                    /* first conversion on AD9 (PTB1) */

    UART0_C2 |= UART_C2_TE_MASK | UART_C2_TIE_MASK;  /* transmitter + TDRE interrupt */
    NVIC_EnableIRQ(UART0_IRQn);

    while (1) {
        /* all the work happens in UART0_IRQHandler */
    }
}

void UART0_IRQHandler(void)
{
    UART0_D = (uint8_t)ADC0_RA;          /* writing D clears TDRE until the byte moves out */
    ADC0_SC1A = 0x09;                    /* start the next conversion on AD9 (PTB1) */
}
