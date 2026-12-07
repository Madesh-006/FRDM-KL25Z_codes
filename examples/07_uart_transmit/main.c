/*
 * 07 - Transmit over UART0 (view on an oscilloscope or a serial terminal)
 *
 * Sends the characters "he" over and over at 9600 baud, 8N1. Probe PTA2 with
 * an oscilloscope to see the frames, or open the board's USB serial port.
 *
 * Pins:   PTA2 -> UART0_TX (ALT2), PTA1 <- UART0_RX (ALT2). Both are wired to
 *         the OpenSDA USB virtual COM port, so no extra wiring is needed.
 * Clock:  UART0 clock = MCGFLLCLK, about 20.97 MHz after reset.
 *         SBR = 137 (0x89) -> 20971520 / (16 * 137) = 9567 baud, within 0.4% of 9600.
 */
#include "MKL25Z4.h"

static void uart0_send_char(char c)
{
    while (!(UART0_S1 & 0x80)) {  /* wait for TDRE: the transmit buffer is empty */
        __NOP();
    }
    UART0_D = (uint8_t)c;
}

int main(void)
{
    const char message[2] = {'h', 'e'};

    SIM_SOPT5 = 0x00000000;    /* UART0 TX/RX on their pins, no modulation */
    SIM_SOPT2 |= 0x04000000;   /* UART0SRC = 01: MCGFLLCLK */
    SIM_SCGC5 |= 0x00000600;   /* PORTA and PORTB clock gates */
    SIM_SCGC4 |= 0x00000400;   /* UART0 clock gate */

    PORTA_PCR2 = 0x00000200;   /* PTA2: MUX = 2 (UART0_TX) */
    PORTA_PCR1 = 0x00000200;   /* PTA1: MUX = 2 (UART0_RX) */

    UART0_BDH = 0x00;          /* one stop bit, SBR[12:8] = 0 */
    UART0_BDL = 0x89;          /* SBR[7:0] = 137 */
    UART0_C2 = 0x0C;           /* TE and RE: transmitter and receiver on, no interrupts */

    while (1) {
        for (int k = 0; k < 2; k++) {
            uart0_send_char(message[k]);
        }
    }
}
