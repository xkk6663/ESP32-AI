#ifndef HEADFILE_H
#define HEADFILE_H

#include <stdint.h>
#include <stdbool.h>

// Global variables declarations (extern)
extern volatile int led1_state;
extern volatile int led2_state;
extern volatile int button_event;
extern volatile int button2_event;
extern volatile bool ui_button_released;

#endif // HEADFILE_H