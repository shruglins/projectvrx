#ifndef SAT_LWRAM_H
#define SAT_LWRAM_H

/* The Saturn's 1 MB of low work RAM at 0x00200000 (D-SCN-4), which neither
 * YAUL nor the program itself uses. Slower than the high work RAM, and SCU DMA
 * must never touch it (the machine locks up): only for tables the CPUs read
 * now and then. sat_low.x places the two sections; sat_lwram_init clears
 * them, as the start code only knows .bss. Code goes there too: sat_low.h.
 *
 * "@nobits!": no contents in the file; the "!" starts a comment in the
 * assembler and hides the flags GCC adds itself. */
#define VRX_SLOW_RAM __attribute__((section("sat_lwram,\"aw\",@nobits!")))

/* Code there (sat_low.h). Not inlined into faster code. */
#define VRX_SLOW_CODE __attribute__((section(".low.text.code"), noinline))

/* The same memory past the cache, for what both CPUs share. */
#define SAT_LWRAM_UNCACHED \
    __attribute__((section("sat_lwram_uncached,\"aw\",@nobits!")))

/* Before anything else in user_init. */
void sat_lwram_init(void);

#endif /* SAT_LWRAM_H */
