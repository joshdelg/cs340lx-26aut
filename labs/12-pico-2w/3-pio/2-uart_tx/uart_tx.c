#include "rp2350.h"
#include "pio.h"

#define PIO_TX_PIN 0

// 8N1 uart tx at 8 cycles/bit (1 optional side-set pin)
//   0: pull block  side 1 [7]  ; idle / stop bit
//   1: set x, 7    side 0 [7]  ; start bit
//   2: out pins, 1             ; 1 data bit (LSB first)
//   3: jmp x--, 2         [6]  ; 8 bits total
static const uint16_t uart_tx_program_instructions[] = {
    0x9fa0,
    0xf727,
    0x6001,
    0x0642,
};

static inline void masked_write(volatile uint32_t *reg, uint32_t value, uint32_t mask) {
    *reg = (*reg & ~mask) | (value & mask);
}

static void uart_tx_program_init(pio_hw_t *pio, unsigned int sm, unsigned int pin, unsigned int baud) {
    pio_sm_init(pio, sm);

    // TODO: pre-drive pin high as output before muxing to PIO0, then configure
    // execctrl (optional side-set + wrap), shiftctrl, pinctrl, and clkdiv (PIO_CLK_HZ),
    // restart sm + clkdiv, jump to 0, and enable sm
    pio->sm[sm].instr = 0xe001;
    pio->sm[sm].instr = 0xe081;
    gpio_set_function(pin, 6);

    masked_write(&pio->sm[sm].execctrl, (1 << 30) | (3 << 12), (0b11 << 29) | (0b1111111111 << 7));

    // pinctrl
    masked_write(&pio->sm[sm].pinctrl, (2 << 29) | (1 << 26) | (1 << 20) | (pin << 10) | (pin << 5) | pin,
                                        (0b111 << 29) | (0b111<< 26) | (0b111111<< 20) | (0b11111 << 10) | (0b11111 << 5) | 0b11111);

    // Calculate clock
    uint32_t clkdiv = PIO_CLK_HZ / (8 * baud);
    uint32_t clkdiv_frac = (PIO_CLK_HZ % (8 * baud)) * 256 / (8 * baud);
    masked_write(&pio->sm[sm].clkdiv, (clkdiv << 16) | (clkdiv_frac << 8), (0xffff << 16) | (0xff << 8));

    // Restart sm + clkdiv
    masked_write(&pio->ctrl, (1u << (8 + sm)) | (1u << (4 + sm)), (1u << (8 + sm)) | (1u << (4 + sm)));

    // Force PC to 0
    pio->sm[sm].instr = 0;

    pio_sm_enable(pio, sm);
}

static void uart_tx_putc(pio_hw_t *pio, unsigned int sm, char ch) {
    pio_sm_put(pio, sm, (uint32_t)ch);
}

static void uart_tx_puts(pio_hw_t *pio, unsigned int sm, const char *str) {
    while (*str)
        uart_tx_putc(pio, sm, *str++);
}

static void uart_tx_flush(pio_hw_t *pio, unsigned int sm) {
    // wait for FSTAT.TXEMPTY [27:24]
    while (!(pio->fstat & (1u << (24 + sm))))
        ;
    // wait for last frame to shift out
    for (volatile unsigned int delay = 0; delay < 50'000; delay++)
        ;
}

void notmain(void) {
    resets->reset &= ~RESET_PIO0;
    while (!(resets->reset_done & RESET_PIO0))
        ;

    pio_hw_t *pio = pio0;
    unsigned int sm = 0;

    pio_load_program(pio, uart_tx_program_instructions, 4);
    uart_tx_program_init(pio, sm, PIO_TX_PIN, 115200);

    for (unsigned int line = 0; line < 5; line++) {
        uart_tx_puts(pio, sm, "Hello, world! (from PIO!)\r\n");
    }
    uart_tx_puts(pio, sm, "\r\nDone. Rebooting.\r\nDONE!!!\r\n");
    uart_tx_flush(pio, sm);

    pico2_reboot_immediate();
}
