#ifndef SAT_IRQ_H
#define SAT_IRQ_H

/* The BIOS calls the SCU's interrupt handlers (blanks, end of a plot) and
 * keeps R0..R7, PR and GBR for them, but not MACH and MACL, and GCC does not
 * know that a handler is one. A handler that multiplies then changes the
 * product of whatever it interrupted (D-OPT-3). So every handler that may
 * multiply goes through here.
 *
 * `body` must be SAT_IRQ_BODY: inlined, its multiplications could move out
 * from between the two. */
#define SAT_IRQ_BODY __attribute__((noinline, noclone))

static inline void sat_irq_run(void (*body)(void))
{
    unsigned long high, low;

    __asm__ volatile("sts mach, %0\n\tsts macl, %1"
                     : "=r"(high), "=r"(low) : : "memory");
    body();
    __asm__ volatile("lds %0, mach\n\tlds %1, macl"
                     : : "r"(high), "r"(low) : "mach", "macl", "memory");
}

#endif /* SAT_IRQ_H */
