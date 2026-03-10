#ifndef CALLBACK_H
#define CALLBACK_H

#include <stdbool.h>

// Function declarations
void process_callbacks(void);

// Global variables for callbacks
extern volatile bool ui_button_released;

#endif // CALLBACK_H