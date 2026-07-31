#pragma once

#include "module/gpio.h"

/* STM32C0116-DK: user LED LD3 is on PB6, active-low (write 0 to light it). */
#define LED_PORT GPIO_PORT_B
#define LED_PIN  6u
