/*
 * 10 - Send ADC readings over UART as text, paced by a timer interrupt
 *
 * TPM0 overflows every 20 ms (50 Hz). Each overflow interrupt raises a flag;
 * main() waits for it, converts PTB0 and prints the result as a decimal line
 * ("137\n"). Open the board's USB serial port in any terminal (9600 baud, 8N1)
 * or a serial plotter to watch the input.
 *
 * Pins:   PTB0 (Arduino header A0, ADC0_SE8) <- analog input, 0-3.3 V
 *         PTA2 -> UART0_TX, on the OpenSDA USB virtual COM port
 * Clock:  UART0 and TPM clock = MCGFLLCLK, about 20.97 MHz after reset.
 *         UART: SBR = 137 -> 9567 baud. TPM0: /8 prescaler, MOD 52427 -> 50.0 Hz.
 */
#include <stdio.h>
#include "MKL25Z4.h"

#define TPM_CLOCK_HZ 20971520u
#define SAMPLE_RATE_HZ 50u

static volatile int sample_due = 0;

static void uart0_send_char(char c)
{
    while (!(UART0->S1 & 0x80)) {  /* TDRE */
    }
    UART0->D = (uint8_t)c;
}

static void uart0_send_string(const char *str)
{
    while (*str) {
        uart0_send_char(*str++);
    }
}

void TPM0_IRQHandler(void)
{
    TPM0->SC |= TPM_SC_TOF_MASK;   /* TOF is write-1-to-clear */
    sample_due = 1;
}

static void timer_init(void)
{
    SIM->SCGC6 |= SIM_SCGC6_TPM0_MASK;
    SIM->SOPT2 |= SIM_SOPT2_TPMSRC(1);       /* MCGFLLCLK */

    TPM0->SC = 0;                            /* stop the counter while configuring */
    /* MOD is a 16-bit register: 20971520 / 8 / 50 = 52428 counts per period fits. */
    TPM0->MOD = TPM_CLOCK_HZ / 8u / SAMPLE_RATE_HZ - 1u;
    TPM0->SC = TPM_SC_TOIE_MASK | TPM_SC_CMOD(1) | TPM_SC_PS(3);  /* overflow IRQ, /8 */

    NVIC_EnableIRQ(TPM0_IRQn);
}

int main(void)
{
    char buffer[12];

    SIM->SOPT2 = SIM_SOPT2_UART0SRC(1);      /* UART0 clock = MCGFLLCLK */
    SIM->SOPT5 = 0x00000000;
    SIM->SCGC4 |= SIM_SCGC4_UART0_MASK;
    SIM->SCGC5 |= 0x00003F00;                /* clock gates for PORTA..PORTE */
    SIM->SCGC6 |= SIM_SCGC6_ADC0_MASK;

    PORTB->PCR[0] = PORT_PCR_MUX(0);         /* PTB0: analog */
    ADC0->CFG1 = 0x00000000;                 /* 8-bit conversions */
    PORTA->PCR[1] = PORT_PCR_MUX(2);         /* PTA1: UART0_RX */
    PORTA->PCR[2] = PORT_PCR_MUX(2);         /* PTA2: UART0_TX */

    UART0->BDH = 0x00;
    UART0->BDL = 0x89;                       /* SBR = 137 */
    UART0->C2 = 0x0C;                        /* TE and RE */

    timer_init();
    __enable_irq();

    while (1) {
        while (!sample_due) {                /* set by TPM0_IRQHandler every 20 ms */
        }
        sample_due = 0;

        ADC0->SC1[0] = 0x00000008;           /* start a conversion on AD8 (PTB0) */
        while (!(ADC0->SC1[0] & ADC_SC1_COCO_MASK)) {
        }
        uint32_t reading = ADC0->R[0];

        snprintf(buffer, sizeof buffer, "%lu\n", (unsigned long)reading);
        uart0_send_string(buffer);
    }
}
