#include "rp2350.h"
#include "bit-support.h"
#include "rv32i.h"
#include "demand.h"

#define NELEM(x) (sizeof(x) / sizeof(x)[0])

typedef void (*int_fp)(void);

static volatile unsigned cnt = 0;

// p302 rp2350 -> mcycle off by default, needs to be turned on (see p290)
static inline void cycle_cnt_init(void) {
    // Clear bit 0
    asm volatile("csrci mcountinhibit, 1");
}

unsigned long get_cycles(void) {
    // Only get the low 32 bites since we're subtracting
    uint32_t cycles;
    asm volatile("csrr %0, mcycle" : "=r" (cycles));
    return cycles;
}

// fake little "interrupt" handlers: useful just for measurement
// @joshdelg gcc was inlining them, which is unrealistic for an interrupt handler registered at runtime
__attribute__((noinline)) void int_0() { cnt++; }
__attribute__((noinline)) void int_1() { cnt++; }
__attribute__((noinline)) void int_2() { cnt++; }
__attribute__((noinline)) void int_3() { cnt++; }
__attribute__((noinline)) void int_4() { cnt++; }
__attribute__((noinline)) void int_5() { cnt++; }
__attribute__((noinline)) void int_6() { cnt++; }
__attribute__((noinline)) void int_7() { cnt++; }

void generic_call_int(int_fp *intv, unsigned n) {
    for (unsigned i = 0; i < n; i++)
        intv[i]();
}

// you will generate this dynamically
void specialized_call_int(void) {
    int_0();
    int_1();
    int_2();
    int_3();
    int_4();
    int_5();
    int_6();
    int_7();
}

void int_compile(int_fp *intv) {
    static uint32_t code[48];

    code[0] = riscv_addi(2, 2, -16); // Move sp down 16
    code[1] = riscv_sw(1, 2, 12); // Save ra at 12(sp)
    // for (unsigned i = 0; i < 8; i++) {
    //     code[2 + i] = riscv_jal(1, (uint32_t) &code[2 + i], (uint32_t) intv[i]); // Jump to intv[i]
    // }
    // code[10] = riscv_lw(1, 2, 12); // Restore ra from 12(sp)
    // code[11] = riscv_addi(2, 2, 16); // Move sp back up 16
    // code[12] = riscv_jalr(0, 1, 0); // Return to caller

    // Try a tail call
    for (unsigned i = 0; i < 7; i++) {
        code[2 + i] = riscv_jal(1, (uint32_t) &code[2 + i], (uint32_t) intv[i]); // Jump to intv[i]
    }
    code[2 + 7] = riscv_lw(1, 2, 12); // Restore ra from 12(sp)
    code[2 + 8] = riscv_addi(2, 2, 16); // Move sp back up 16
    code[2 + 9] = riscv_jal(0, (uint32_t) &code[2 + 9], (uint32_t) intv[7]); // tail call
    code[2 + 10] = riscv_jalr(0, 1, 0); // Return to caller

    // Time 10 calls
    unsigned long start = get_cycles();
    ((void (*)(void)) code)();
    ((void (*)(void)) code)();
    ((void (*)(void)) code)();
    ((void (*)(void)) code)();
    ((void (*)(void)) code)();
    ((void (*)(void)) code)();
    ((void (*)(void)) code)();
    ((void (*)(void)) code)();
    ((void (*)(void)) code)();
    ((void (*)(void)) code)();
    unsigned long end = get_cycles();
    unsigned long dif = end - start;
    printk("int_compile (x10) = %d\n", dif);
}

void notmain(void) {
    while (!(resets->reset_done & RESET_UART0));
    uart_init(uart0, 115200, 150'000'000);

    printk("interrupt handling!\n");

    int_fp intv[] = {
        int_0,
        int_1,
        int_2,
        int_3,
        int_4,
        int_5,
        int_6,
        int_7
    };

    cycle_cnt_init();
    unsigned n = NELEM(intv);
    printk("n = %d\n", n);
    unsigned long cycles = get_cycles();
    printk("cycles = %x\n", cycles);

    cnt = 0;
    unsigned long start = get_cycles();
    generic_call_int(intv, n);
    generic_call_int(intv, n);
    generic_call_int(intv, n);
    generic_call_int(intv, n);
    generic_call_int(intv, n);
    generic_call_int(intv, n);
    generic_call_int(intv, n);
    generic_call_int(intv, n);
    generic_call_int(intv, n);
    generic_call_int(intv, n);
    unsigned long end = get_cycles();
    demand(cnt == n*10, "cnt=%d, expected=%d\n", cnt, n*10);
    unsigned long dif = end - start;
    printk("generic (x10) = %d\n", dif);

    cnt = 0;
    start = get_cycles();
    specialized_call_int();
    specialized_call_int();
    specialized_call_int();
    specialized_call_int();
    specialized_call_int();
    specialized_call_int();
    specialized_call_int();
    specialized_call_int();
    specialized_call_int();
    specialized_call_int();
    end = get_cycles();
    demand(cnt == n*10, "cnt=%d, expected=%d\n", cnt, n*10);
    dif = end - start;
    printk("specialized (x10) = %d\n", dif);

    cnt = 0;
    int_compile(intv);
    demand(cnt == n*10, "cnt=%d, expected=%d\n", cnt, n*10);

    pico2_reboot();
}
