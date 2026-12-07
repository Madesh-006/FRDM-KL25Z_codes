# FRDM-KL25Z bare-metal C examples

Register-level C programs for the NXP [FRDM-KL25Z](https://www.nxp.com/design/development-boards/freedom-development-boards/freedom-development-platform-for-kinetis-kl2x-mcus:FRDM-KL25Z)
board (Kinetis KL25Z, Arm Cortex-M0+). No SDK or drivers: every program sets
the clock gates, pin multiplexers and peripheral registers itself, so you can
follow each step in the KL25 reference manual.

The examples build up from blinking an LED to ADC, UART, timers and interrupts.
Two complete elevator controllers bring them together.

## Programs

Each folder is one program with a single `main.c`, i.e. one IDE project.

| # | Program | Peripherals | What you see | Extra hardware |
|---|---|---|---|---|
| 01 | [`blink_led`](examples/01_blink_led/main.c) | GPIO | Green LED blinks | none |
| 02 | [`fade_led_software_pwm`](examples/02_fade_led_software_pwm/main.c) | GPIO | Blue LED fades in and out (CPU-timed) | none |
| 03 | [`fade_led_tpm_pwm`](examples/03_fade_led_tpm_pwm/main.c) | TPM PWM, timer interrupt | Red LED breathes, CPU idle | none |
| 04 | [`seven_segment_counter`](examples/04_seven_segment_counter/main.c) | GPIO | Display counts 0-9 | 1-digit 7-segment |
| 05 | [`adc_to_seven_segment`](examples/05_adc_to_seven_segment/main.c) | ADC, GPIO | Digit follows a potentiometer | 7-segment, pot |
| 06 | [`adc_to_two_digit_display`](examples/06_adc_to_two_digit_display/main.c) | ADC, GPIO multiplexing | 00-85 follows a potentiometer | 2-digit 7-segment, pot |
| 07 | [`uart_transmit`](examples/07_uart_transmit/main.c) | UART | `hehehe...` on the serial port / scope | none |
| 08 | [`adc_to_uart_polling`](examples/08_adc_to_uart_polling/main.c) | ADC, UART | Raw ADC bytes on the serial port | pot |
| 09 | [`adc_to_uart_interrupt`](examples/09_adc_to_uart_interrupt/main.c) | ADC, UART interrupt | Raw ADC bytes, sent from the ISR | pot (on A1) |
| 10 | [`adc_to_uart_timer`](examples/10_adc_to_uart_timer/main.c) | ADC, UART, TPM interrupt | ADC value as text, 50 lines/s | pot |
| - | [`elevator/heap_scheduler`](elevator/heap_scheduler/main.c) | GPIO interrupts, TPM, 7-segment | Six-floor elevator | 7 buttons, 6 LEDs, 7-segment |
| - | [`elevator/sorted_queue_scheduler`](elevator/sorted_queue_scheduler/main.c) | GPIO interrupts, TPM, 7-segment | Same elevator, different data structure | 7 buttons, 6 LEDs, 7-segment, direction display |

Every `main.c` starts with a comment giving its exact pins and wiring.

## Board pins used

| Pin | Use | Notes |
|---|---|---|
| PTB18 / PTB19 / PTD1 | On-board red / green / blue LED | Active low: write 0 to light |
| PTB0 (header **A0**) | ADC0_SE8 | Potentiometer wiper, 0-3.3 V only |
| PTB1 (header **A1**) | ADC0_SE9 | Used by example 09 |
| PTA1 / PTA2 | UART0 RX / TX | Wired to the USB serial port on the board |
| PTC0-PTC16 | Seven-segment segments; floor LEDs in the sorted-queue elevator | See each program's header |
| PTD0-PTD5, PTA1 | Elevator floor and emergency buttons | Button to GND, internal pull-ups. PTA1 is also UART0 RX, so the elevators and the UART examples are separate setups |

**Seven-segment wiring (04, 05, heap elevator).** Common-anode display, segment
on when its pin is low, with a ~330 Ω resistor per segment:

| Segment | a | b | c | d | e | f | g | dp |
|---|---|---|---|---|---|---|---|---|
| Pin | PTC7 | PTC0 | PTC3 | PTC4 | PTC5 | PTC6 | PTC10 | PTC11 |

## Building and flashing

The programs were written in **Keil µVision** (MDK-Arm). Its KL25Z device
header provides both register styles used here: macros like `GPIOB_PDOR` and
CMSIS structs like `GPIOB->PDOR`.

1. **Project → New µVision Project**, select device **MKL25Z128xxx4**.
2. In *Manage Run-Time Environment* tick **CMSIS → CORE** and **Device → Startup**.
3. Add the example's `main.c` to *Source Group 1*. Use one project per example:
   each file has its own `main()`.
4. *Options for Target → Debug*: select **CMSIS-DAP** (or the P&E OpenSDA
   driver, depending on the board's OpenSDA firmware).
5. Plug the board in via the **OpenSDA** USB port. **Build** (F7), then
   **Download** (F8), then press the board's reset button.

Using **MCUXpresso IDE** or another GCC toolchain: create a bare-metal KL25Z
project and replace its `main.c`. If the device header there lacks the legacy
macros (`SIM_SCGC5`, `GPIOB_PDOR`, ...), rewrite them in struct form
(`SIM->SCGC5`, `GPIOB->PDOR`); examples 10 and the heap elevator already use it.

### Clock assumption

The UART baud rates and timer rates assume the clocks are left at their
**reset default: the FLL at about 20.97 MHz**. If your startup code switches to
48 MHz, the serial output is garbled and timers run about 2.3× faster. Check
this first if the serial port shows nonsense.

## Watching the serial output (07-10)

The board's OpenSDA USB connection also provides a serial port: `/dev/ttyACM0`
on Linux, `/dev/tty.usbmodem*` on macOS, a `COMx` port on Windows (see Device
Manager). Settings: **9600 baud, 8 data bits, no parity, 1 stop bit**.

```bash
python -m serial.tools.miniterm /dev/ttyACM0 9600    # pip install pyserial
```

Examples 08 and 09 send each reading as **one raw byte** (0-255), which a
terminal shows as odd characters: read them in hex mode or from a script.
Example 10 sends text lines, so it also works with the Arduino IDE's serial plotter.

## The elevator controllers

Both implement a six-floor elevator with the same behaviour:

- Floor buttons queue requests; their LEDs stay lit until the car arrives.
- The car serves every request in its current direction before reversing,
  like the SCAN disk-scheduling algorithm.
- The display shows the current floor and blinks (or toggles an indicator) while moving.
- The emergency button stops the car; pressing it again resumes.

They differ in how pending floors are stored. The
**[heap scheduler](elevator/heap_scheduler/main.c)** keeps a min-heap for
upward stops and a max-heap for downward ones. The
**[sorted-queue scheduler](elevator/sorted_queue_scheduler/main.c)** keeps two
sorted arrays and adds a direction display.

Known limitations:
- Movement and door times are busy-wait loops, not calibrated seconds.
- The buttons are not debounced in software, so add RC debouncing or expect
  occasional double presses. A duplicate press in the heap version adds a
  duplicate stop.
- The heap version's main loop updates the request heaps without disabling
  interrupts, so a button press at exactly the wrong moment can be lost.

## Checking the code without a board

```bash
tools/check.sh                         # every program
tools/check.sh examples/07_uart_transmit/main.c
```

The script runs `gcc -fsyntax-only -Wall -Wextra` on each program against the
KL25Z headers, which it downloads once into `.cache/`. It catches typos,
unknown registers and duplicate definitions; it does **not** link or test
behaviour on hardware.

## References

- *KL25 Sub-Family Reference Manual* (KL25P80M48SF0RM): register descriptions
  (SIM, PORT, GPIO, ADC, UART0, TPM)
- *FRDM-KL25Z User's Manual*: board schematic and header pinout

## License

[MIT](LICENSE)
