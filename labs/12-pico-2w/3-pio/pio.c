#include "rp2350.h"
#include "pio.h"

static inline void masked_write(volatile uint32_t *reg, uint32_t value, uint32_t mask) {
    *reg = (*reg & ~mask) | (value & mask);
}

void pio_load_program(pio_hw_t *pio, const uint16_t *instrs, unsigned int length) {
    // Poor man's memcpy
    for (unsigned int i = 0; i < length; i++) {
        pio->instr_mem[i] = instrs[i];
    }
}

void pio_sm_enable(pio_hw_t *pio, unsigned int sm) {
    masked_write(&pio->ctrl, 1u << sm, 1u << sm);
}

void pio_sm_disable(pio_hw_t *pio, unsigned int sm) {
    masked_write(&pio->ctrl, 0, 1u << sm);
}

void pio_sm_init(pio_hw_t *pio, unsigned int sm) {
    // disable sm, reset sm regs to clean defaults, flush fifos
    // (toggle FJOIN_RX twice), clear FDEBUG, restart sm + clkdiv, force PC to 0
    
    pio_sm_disable(pio, sm);
    pio->sm[sm].clkdiv = 0x00010000;
    pio->sm[sm].execctrl = 0x0001f000;
    pio->sm[sm].shiftctrl = 0x000c0000;
    pio->sm[sm].pinctrl = 0x14000000;

    // Flush fifos
    pio->sm[sm].shiftctrl ^= 1u << 31;
    pio->sm[sm].shiftctrl ^= 1u << 31;

    // Clear FDEBUG
    pio->fdebug = (1u << (24 + sm)) | (1u << (16 + sm)) | (1u << (8 + sm)) | (1u << sm);

    // Restart sm + clkdiv
    masked_write(&pio->ctrl, (1u << (8 + sm)) | (1u << (4 + sm)), (1u << (8 + sm)) | (1u << (4 + sm)));

    // Force PC to 0
    pio->sm[sm].instr = 0;
}

void pio_sm_put(pio_hw_t *pio, unsigned int sm, uint32_t data) {
    while((pio->fstat >> (16 + sm)) & 1) {}
    pio->txf[sm] = data;
}

uint32_t pio_sm_get(pio_hw_t *pio, unsigned int sm) {
    while((pio->fstat >> (8 + sm)) & 1) {}
    return pio->rxf[sm];
}
