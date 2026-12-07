/*
 * Elevator controller - heap scheduler
 *
 * A six-floor (0-5) elevator. Floor buttons queue requests; the car serves
 * every request in its current direction before turning around (like the SCAN
 * disk-scheduling algorithm). Upward requests sit in a min-heap (nearest
 * higher floor first), downward requests in a max-heap.
 *
 *   - The display shows the current floor; it blinks while the car is moving.
 *   - A floor's LED lights when it is requested and goes out on arrival.
 *   - The emergency button stops the car where it is; press it again to resume.
 *   - "Seconds" below are busy-wait loops (delay(1) ~ 1e6 iterations), not
 *     calibrated time.
 *
 * Wiring:
 *   Floor buttons 0-5   PTD0-PTD5   to GND, internal pull-ups, falling-edge IRQ
 *   Emergency button    PTA1        to GND, internal pull-up, falling-edge IRQ
 *   Floor LEDs 0-3      PTB0-PTB3   (high = on)
 *   Floor LEDs 4-5      PTB8-PTB9
 *   Seven-segment       a..g, dp = PTC7, PTC0, PTC3, PTC4, PTC5, PTC6, PTC10, PTC11
 *                       common anode, as in examples/04_seven_segment_counter
 */
#include "MKL25Z4.h"
#include <stdbool.h>

// Define the max size for our heaps
#define MAX_HEAP_SIZE 15

// Heap structures and variables
int min_heap[MAX_HEAP_SIZE]; // For up direction requests
int max_heap[MAX_HEAP_SIZE]; // For down direction requests
// Shared with the interrupt handlers, hence volatile.
volatile int size_min = 0;
volatile int size_max = 0;

// Elevator state variables
volatile int curr_floor = 0;
int destination_floor = 0;
volatile int emergency = 0;
volatile int blink_state = 0;
volatile int active_digit = 0;
volatile int blink_display = 0;

// State management enums
typedef enum {
    UP,
    DOWN,
    WAITING
} ElevatorState;

volatile ElevatorState state = WAITING;
volatile ElevatorState prev_state = WAITING;

// Function prototypes
void display(int floor);
void turn_on(int floor);
void turn_off(int floor);
void delay(int t);
void add_floor(int floor);
void init_timer(void);
void init_PORTC(void);
void init_PORTB(void);
void init_pins(void);

// Min heap operations
void swap_min(int *a, int *b) {
    int temp = *a;
    *a = *b;
    *b = temp;
}

void heapify_min(int arr[], int n, int i) {
    int smallest = i;
    int left = 2 * i + 1;
    int right = 2 * i + 2;

    if (left < n && arr[left] < arr[smallest])
        smallest = left;

    if (right < n && arr[right] < arr[smallest])
        smallest = right;

    if (smallest != i) {
        swap_min(&arr[i], &arr[smallest]);
        heapify_min(arr, n, smallest);
    }
}

void insert_min(int arr[], int val) {
    if (size_min >= MAX_HEAP_SIZE)
        return;

    // Insert new value at the end
    arr[size_min] = val;
    size_min++;
    
    // Fix min heap property
    for (int i = size_min / 2 - 1; i >= 0; i--) {
        heapify_min(arr, size_min, i);
    }
}

int pop_min(int arr[]) {
    if (size_min <= 0)
        return -1;
    
    // Store the root and remove it
    int root = arr[0];
    arr[0] = arr[size_min - 1];
    size_min--;
    
    // Fix min heap property
    heapify_min(arr, size_min, 0);
    
    return root;
}

// Max heap operations
void swap_max(int *a, int *b) {
    int temp = *a;
    *a = *b;
    *b = temp;
}

void heapify_max(int arr[], int n, int i) {
    int largest = i;
    int left = 2 * i + 1;
    int right = 2 * i + 2;
    
    if (left < n && arr[left] > arr[largest])
        largest = left;
    
    if (right < n && arr[right] > arr[largest])
        largest = right;
    
    if (largest != i) {
        swap_max(&arr[i], &arr[largest]);
        heapify_max(arr, n, largest);
    }
}

void insert_max(int arr[], int val) {
    if (size_max >= MAX_HEAP_SIZE)
        return;
    
    // Insert new value at the end
    arr[size_max] = val;
    size_max++;
    
    // Fix max heap property
    for (int i = size_max / 2 - 1; i >= 0; i--) {
        heapify_max(arr, size_max, i);
    }
}

int pop_max(int arr[]) {
    if (size_max <= 0)
        return -1;
    
    // Store the root and remove it
    int root = arr[0];
    arr[0] = arr[size_max - 1];
    size_max--;
    
    // Fix max heap property
    heapify_max(arr, size_max, 0);
    
    return root;
}

// Display function for 7-segment display
void display(int floor) {
    static const uint32_t patterns[] = {
        0x00000C00, // 0
        0x00000CF0, // 1
        0x00000848, // 2
        0x00000B66, // 3
        0x000008B0, // 4
        0x00000821  // 5
    };

    blink_display=0;
    if (floor >= 0 && floor < 6)
        GPIOC->PDOR = patterns[floor];
    else
        GPIOC->PDOR = 0xFFFFFFFF;
}

// Display with blinking effect for moving elevator
void display_moving(int floor) {
    active_digit=floor;
		blink_display=1;
}

// LED control functions
void turn_on(int floor) {
    if (floor >= 0 && floor <= 3) {
        GPIOB->PDOR |= (1 << floor);
    } else if (floor >= 4 && floor <= 5) {
        GPIOB->PDOR |= (1 << (floor + 4));
    }
}

void turn_off(int floor) {
    if (floor >= 0 && floor <= 3) {
        GPIOB->PDOR &= ~(1 << floor);
    } else if (floor >= 4 && floor <= 5) {
        GPIOB->PDOR &= ~(1 << (floor + 4));
    }
}

// Delay function
void delay(int t) {
    for (volatile int i = 0; i < t * 1000000; i++) {
        __NOP();
    }
}

// Idle function - wait until state changes from WAITING
void idle(void) {
    while (state == WAITING) {
        __NOP();
    }
}

// Add floor request to appropriate heap
void add_floor(int floor) {
    // Don't add if it's the current floor
    if (floor == curr_floor) {
        return;
    }
    
    // Add floor to appropriate heap based on direction
    if (state == UP) {
        if (floor > curr_floor) {
            insert_min(min_heap, floor);
        } else {
            insert_max(max_heap, floor);
        }
    } else if (state == DOWN) {
        if (floor < curr_floor) {
            insert_max(max_heap, floor);
        } else {
            insert_min(min_heap, floor);
        }
    } else { // WAITING state
        if (floor > curr_floor) {
            insert_min(min_heap, floor);
            state = UP;
        } else {
            insert_max(max_heap, floor);
            state = DOWN;
        }
    }
}

// Initializations
void init_timer(void) {
    SIM->SCGC6 |= SIM_SCGC6_TPM0_MASK;
    SIM->SOPT2 |= SIM_SOPT2_TPMSRC(1);

    TPM0->SC = 0;
    TPM0->MOD = 30000;
    TPM0->SC = TPM_SC_PS(7) | TPM_SC_TOIE_MASK | TPM_SC_CMOD(1);

    NVIC_EnableIRQ(TPM0_IRQn);
}

void init_PORTC(void) {
    SIM->SCGC5 |= SIM_SCGC5_PORTC_MASK;

    PORTC->PCR[0] = PORT_PCR_MUX(1);
    PORTC->PCR[3] = PORT_PCR_MUX(1);
    PORTC->PCR[4] = PORT_PCR_MUX(1);
    PORTC->PCR[5] = PORT_PCR_MUX(1);
    PORTC->PCR[6] = PORT_PCR_MUX(1);
    PORTC->PCR[7] = PORT_PCR_MUX(1);
    PORTC->PCR[10] = PORT_PCR_MUX(1);
    PORTC->PCR[11] = PORT_PCR_MUX(1);

    GPIOC->PDDR = 0xFFFFFFFF; // Set all as output
}

void init_PORTB(void) {
    SIM->SCGC5 |= SIM_SCGC5_PORTB_MASK;

    PORTB->PCR[0] = PORT_PCR_MUX(1);
    PORTB->PCR[1] = PORT_PCR_MUX(1);
    PORTB->PCR[2] = PORT_PCR_MUX(1);
    PORTB->PCR[3] = PORT_PCR_MUX(1);
    PORTB->PCR[8] = PORT_PCR_MUX(1);
    PORTB->PCR[9] = PORT_PCR_MUX(1);
    PORTB->PCR[10] = PORT_PCR_MUX(1);

    GPIOB->PDDR |= 0x070F; // Set pins as output
}

void init_pins(void) {
    SIM->SCGC5 |= SIM_SCGC5_PORTA_MASK;
    SIM->SCGC5 |= SIM_SCGC5_PORTD_MASK;

    // Emergency button on PORTA1 - input with interrupt
    PORTA->PCR[1] = PORT_PCR_MUX(1) | PORT_PCR_IRQC(0xA) | PORT_PCR_PE_MASK | PORT_PCR_PS_MASK;
    GPIOA->PDDR &= ~(1 << 1); // Input
    
    // Floor buttons on PORTD0-5
    for (int i = 0; i <= 5; i++) {
        PORTD->PCR[i] = PORT_PCR_MUX(1) | PORT_PCR_IRQC(0xA) | PORT_PCR_PE_MASK | PORT_PCR_PS_MASK;
    }
    GPIOD->PDDR &= ~0x3F; // Set D0-D5 as input
}

// Interrupt Handlers

// Emergency button handler
void PORTA_IRQHandler(void) {
    if (PORTA->ISFR & (1 << 1)) {
        if (emergency == 1) {
            emergency = 0;
            state = prev_state;
        } else {
            emergency = 1;
            prev_state = state;
            state = WAITING;
            display(curr_floor);
        }
        PORTA->ISFR = (1 << 1); // Clear interrupt flag
    }
}
// Floor button handler
void PORTD_IRQHandler(void) {
    for (int i = 0; i <= 5; i++) {
        if (PORTD->ISFR & (1 << i)) {
            add_floor(i);
            turn_on(i);
            PORTD->ISFR = (1 << i); // Clear interrupt flag
        }
    }
}

// Timer interrupt for blinking display
void TPM0_IRQHandler(void) {
     
			
			 if(state!=WAITING ){
					if (blink_state == 0) {
							GPIOC->PDOR = 0xFFFFFFFF; // Turn off display
							blink_state = 1;
					} else {
							display(active_digit); // Show current floor
							blink_state = 0;
					}
				}
		TPM0->SC |= TPM_SC_TOF_MASK;// Clear timer overflow flag
}

// Main function
int main(void) {
    // Initialize all peripherals
    init_PORTC();
    init_PORTB();
    init_pins();
    init_timer();
    
    // Enable interrupts
    NVIC_EnableIRQ(PORTD_IRQn);
    NVIC_EnableIRQ(PORTA_IRQn);
    
    // Initial display
    display(curr_floor);
    
    while (1) {
				
        // Emergency: hold the car until the button is pressed again
        // (PORTA_IRQHandler clears `emergency` and restores the direction).
        if (emergency) {
            display(curr_floor);
            continue;
        }
        
        // If waiting, check if there are pending requests
        if (state == WAITING) {
						display(curr_floor);
            if (size_min > 0) {
                state = UP;
            } else if (size_max > 0) {
                state = DOWN;
            } else {
                idle(); // Wait for input
                continue;
            }
        }
        
        // Update destination based on current direction
        if (state == UP) {
						
            if (size_min > 0) {
                destination_floor = min_heap[0];
            } else if (size_max > 0) {
                state = DOWN;
                destination_floor = max_heap[0];
            } else {
                state = WAITING;
                continue;
            }
        } else if (state == DOWN) {
						
            if (size_max > 0) {
                destination_floor = max_heap[0];
            } else if (size_min > 0) {
                state = UP;
                destination_floor = min_heap[0];
            } else {
                state = WAITING;
                continue;
            }
        }
        
        // Display movement indication
        
        // Move elevator based on current state
        if (state == UP) {
            if (curr_floor < destination_floor) {
                delay(6); // Simulate movement time
                curr_floor++;
                display_moving(curr_floor);
            } else if (curr_floor == destination_floor) {
                // Arrived at destination
								
                state=WAITING;
                display(curr_floor);
								delay(5);	
								state=UP;
                turn_off(curr_floor);
                pop_min(min_heap); // Remove current destination
                //delay(5); // Wait at floor
                
                // Check if we should change direction
                if (size_min == 0) {
                    if (size_max > 0) {
                        state = DOWN;
                    } else {
                        state = WAITING;
                    }
                }
            }
        } else if (state == DOWN) {
            if (curr_floor > destination_floor) {
                delay(6); // Simulate movement time
                curr_floor--;
                display_moving(curr_floor);
            } else if (curr_floor == destination_floor) {
                // Arrived at destination
								
								state=WAITING;
                display(curr_floor);
								delay(5);	
								state=DOWN;
                turn_off(curr_floor);
                pop_max(max_heap); // Remove current destination
                 // Wait at floor
                
                // Check if we should change direction
                if (size_max == 0) {
                    if (size_min > 0) {
                        state = UP;
                    } else {
                        state = WAITING;
                    }
                }
            }
        }
    }
}
