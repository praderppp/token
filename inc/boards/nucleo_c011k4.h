#pragma once

#include "module/gpio.h"

/* NUCLEO-C011K4 (Nucleo-32, MB1180 reference design per UM1956): user LED
 * LD4 is on PA5, active-high (write 1 to light it). Pin assignment not
 * yet verified against physical hardware — no board of this type on hand. */
#define LED_PORT GPIO_PORT_A
#define LED_PIN  5u
