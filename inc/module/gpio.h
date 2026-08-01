#pragma once

#include <stdint.h>

typedef enum {
    GPIO_PORT_A,
    GPIO_PORT_B,
} gpio_port_t;

typedef enum {
    GPIO_MODE_INPUT     = 0x0u,
    GPIO_MODE_OUTPUT    = 0x1u,
    GPIO_MODE_ALTERNATE = 0x2u,
    GPIO_MODE_ANALOG    = 0x3u,
} gpio_mode_t;

#define GPIO_OK               0
#define GPIO_ERR_INVALID_PORT -1
#define GPIO_ERR_INVALID_PIN  -2
#define GPIO_ERR_INVALID_MODE -3
#define GPIO_ERR_INVALID_AF   -4

/*
 * Enables the peripheral clock for a GPIO port.
 *
 * port: the GPIO port to enable.
 *
 * Returns GPIO_OK on success, or GPIO_ERR_INVALID_PORT if `port` is not a
 * recognized gpio_port_t value.
 */
int gpio_clock_enable(gpio_port_t port);

/*
 * Sets the mode (input/output/alternate/analog) of a single GPIO pin.
 *
 * port: the GPIO port the pin belongs to.
 * pin:  the pin number within the port (0-15).
 * mode: the mode to configure the pin for.
 *
 * Returns GPIO_OK on success, GPIO_ERR_INVALID_PORT if `port` is invalid,
 * GPIO_ERR_INVALID_PIN if `pin` is out of range, or GPIO_ERR_INVALID_MODE
 * if `mode` is not a recognized gpio_mode_t value.
 */
int gpio_set_mode(gpio_port_t port, uint32_t pin, gpio_mode_t mode);

/*
 * Selects which alternate function a pin is routed to, via AFRL/AFRH.
 *
 * This only chooses the function number; the pin must separately be put in
 * GPIO_MODE_ALTERNATE with gpio_set_mode() for the selection to take effect.
 *
 * port: the GPIO port the pin belongs to.
 * pin:  the pin number within the port (0-15).
 * af:   the alternate function number (0-15), e.g. 1 for USART1 on PA9/PA10.
 *
 * Returns GPIO_OK on success, GPIO_ERR_INVALID_PORT if `port` is invalid,
 * GPIO_ERR_INVALID_PIN if `pin` is out of range, or GPIO_ERR_INVALID_AF if
 * `af` is greater than 15.
 */
int gpio_set_alternate_function(gpio_port_t port, uint32_t pin, uint32_t af);

/*
 * Drives a GPIO pin high (sets its BSRR set bit).
 *
 * port: the GPIO port the pin belongs to.
 * pin:  the pin number within the port (0-15).
 *
 * Returns GPIO_OK on success, GPIO_ERR_INVALID_PORT if `port` is invalid,
 * or GPIO_ERR_INVALID_PIN if `pin` is out of range.
 */
int gpio_set(gpio_port_t port, uint32_t pin);

/*
 * Drives a GPIO pin low (sets its BSRR reset bit).
 *
 * port: the GPIO port the pin belongs to.
 * pin:  the pin number within the port (0-15).
 *
 * Returns GPIO_OK on success, GPIO_ERR_INVALID_PORT if `port` is invalid,
 * or GPIO_ERR_INVALID_PIN if `pin` is out of range.
 */
int gpio_clear(gpio_port_t port, uint32_t pin);
