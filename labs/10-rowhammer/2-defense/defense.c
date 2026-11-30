#include "rpi.h"
#include "vm-enable.h"
#include "dma-impl.h"

#define ARENA_BASE    0x4000000u
#define ARENA_MB      16
#define REGION_BYTES  (1024 * 1024)
#define REGION_WORDS  (REGION_BYTES / 4)
#define ITERS         2000000u
#define ROW_STRIDE    (32 * 1024)
#define DMA_CH        5
#define GOLDEN        ((uint32_t *)(ARENA_BASE + 8u * 1024 * 1024))

static volatile uint32_t *const arena = (volatile uint32_t *)ARENA_BASE;

static inline uint32_t stripe_of(uint32_t off) {
    return ((off / ROW_STRIDE) & 1) ? 0xffffffffu : 0;
}

// reuse 0-hammer
static inline void hammer(volatile uint32_t *a, volatile uint32_t *b) {
    *a = ~0;
    *b = ~0;
}

static unsigned long run_row(void) {
    for (unsigned i = 0; i < REGION_WORDS; i++)   // set alternating stripes
        arena[i] = stripe_of(i * 4);
    dsb();

    const unsigned ws = ROW_STRIDE / 4;
    for (unsigned r = 2; r + 1 < REGION_WORDS / ws; r += 2)
        for (unsigned i = 0; i < ITERS; i++)
            hammer(&arena[(r - 1) * ws], &arena[(r + 1) * ws]);

    dsb();
    unsigned long flips = 0;                       // count 0->1 flips in the zero rows
    for (unsigned i = 0; i < REGION_WORDS; i++)
        if (arena[i] != stripe_of(i * 4)) flips++;
    return flips;
}

// turn an ARM pointer into the DMA's UNCACHED view of that same DRAM
static inline bus_t bus_uncached(volatile void *p) {
    bus_t b = {
        ((uint32_t)p | 0xC0000000u)    // set the UNCACHED bit in the address
    };
    
    return b;
}

// self-looping DMA that copies golden to arena
static dma_ch_t *start_refresh(cb_t *cb) {
    *cb = cb_mk(
        bus_uncached(arena),
        bus(GOLDEN), // gold copy may be in cache
        REGION_BYTES
    );

    cb->NEXT_CB = bus(cb);

    dma_ch_t* d = dma_init(DMA_CH);
    dma_initiate(d, cb);

    return d;
}

// cs bit set to 31
static void stop_refresh(dma_ch_t *d) {
    PUT32((uint32_t) &d->CS, 0x80000000u);
}

void notmain(void) {
    vm_on_cache();
    ksec_t k = ksec_default(ARENA_BASE, dom_kern);
    k.n_mb = ARENA_MB;
    k.attr = MEM_wb_alloc;
    ksec_map(5, &k);
    dsb();

    for (unsigned i = 0; i < REGION_WORDS; i++)   // a clean copy for the DMA to replay
        GOLDEN[i] = stripe_of(i * 4);
    dsb();

    cb_t *cb = kmalloc_aligned(sizeof *cb, 32);   // control block: 32-byte aligned, in DRAM
    dma_ch_t *d = start_refresh(cb);              // refresh ring runs concurrently...
    unsigned long flips = run_row();              // ...with YOUR 0-hammer attack
    stop_refresh(d);

    output("DMA-refresh defense -> TOTAL flips: %d\n", (unsigned)flips);
}
