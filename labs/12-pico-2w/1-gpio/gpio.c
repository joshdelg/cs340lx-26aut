#include "rp2350.h"

enum {
    IO_FUNCSEL_SIO = 5
};

static void check_pin(pin_t pin) {
    if (pin > 29)
        panic("illegal pin: %d", pin);
}

// I wrote this helper because I hate rmw's :/
static inline void masked_write(volatile uint32_t *addr, uint32_t value, uint32_t mask) {
    uint32_t reg = *(volatile uint32_t *)addr;
    reg = (reg & ~mask) | (value & mask);
    *(volatile uint32_t *)addr = reg;
}

static inline uint32_t masked_read(volatile uint32_t *addr, uint32_t mask) {
    uint32_t reg = *(volatile uint32_t *)addr;
    return reg & mask;
}

void gpio_set_function(pin_t pin, io_funcsel_t funcsel) {
    if (pin > 29 || funcsel >= 0x20) {
        panic("illegal pin: %d or funcsel: %d", pin, funcsel);
    }

    // Bits 4:0 = fsel
    masked_write(&io_bank0->pins[pin].ctrl, funcsel, 0x1F);
    // Disable bit 8 to remove isolation and turn input enable on (bit 6)
    // we always want this on and its SIO->OE that controls input v output??
    masked_write(&pads_bank0->pins[pin], 1 << 6, (1 << 8) | (1 << 6));
}

void gpio_set_output(pin_t pin) {
    check_pin(pin);
    gpio_set_function(pin, IO_FUNCSEL_SIO);
    masked_write(&sio->gpio_oe, 0x1 << pin, 0x1 << pin); // 1 for output
}

void gpio_set_input(pin_t pin) {
    check_pin(pin);
    gpio_set_function(pin, IO_FUNCSEL_SIO);
    // Could use OE_SET I suppose too? Maybe better for multiple
    masked_write(&sio->gpio_oe, 0x0, 0x1 << pin); // 0for input
}

unsigned gpio_read(pin_t pin) {
    check_pin(pin);
    return (masked_read(&sio->gpio_in, 0x1 << pin) >> pin);
}

void gpio_set_on(pin_t pin) {
    check_pin(pin);
    // Could use OUT_SET for multiple
    masked_write(&sio->gpio_out, 0x1 << pin, 0x1 << pin); // 1 for on
}

void gpio_set_off(pin_t pin) {
    check_pin(pin);
    // Could use OUT_CLR for multiple
    masked_write(&sio->gpio_out, 0x0, 0x1 << pin); // 0 for off
}

void gpio_write(pin_t pin, bool level) {
    if (level) {
        gpio_set_on(pin);
    } else {
        gpio_set_off(pin);
    }
}

void gpio_toggle(pin_t pin) {
    check_pin(pin);
    // ^ 1 -> toggle
    masked_write(&sio->gpio_out_xor, 0x1 << pin, 0x1 << pin);
}

void gpio_set_dir(pin_t pin, bool out) {
    check_pin(pin);
    if (out) {
        gpio_set_output(pin);
    } else {
        gpio_set_input(pin);
    }
}
