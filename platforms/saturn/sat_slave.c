/* The second SH-2 (D-S5-33). See sat_slave.h. */

#include "sat_slave.h"

#include <yaul.h>

/* YAUL's slave stack (IP_SLAVE_STACK_ADDR) is small and shares low memory
 * with the BIOS, so a job runs on this one instead. */
#define STACK_WORDS 4096u /* 16 KB */
#define STACK_FILL  0x5A5AA5A5u

static uint32_t g_stack[STACK_WORDS] __aligned(16);
static void (*volatile g_job)(void) __uncached;
static volatile uint32_t g_done __uncached;
static bool g_timer_ready; /* second CPU only */

/* Call fn with the stack pointer at `top`, then back to the old stack. The
 * old stack pointer is kept on the new stack; fn keeps r8..r15 as the ABI
 * says, and everything it may change is listed. */
static void call_on_stack(void (*fn)(void), uint32_t *top)
{
    register void (*r4)(void) __asm__("r4") = fn;
    register uint32_t *r5 __asm__("r5") = top;

    __asm__ volatile("mov r15, r6\n\t"
                     "mov r5, r15\n\t"
                     "mov.l r6, @-r15\n\t"
                     "jsr @r4\n\t"
                     "nop\n\t"
                     "mov.l @r15, r15\n\t"
                     : "+r"(r4), "+r"(r5)
                     :
                     : "r0", "r1", "r2", "r3", "r6", "r7", "pr", "t", "mach",
                       "macl", "memory");
}

/* On the second CPU, for every notification. */
static void slave_entry(void)
{
    cpu_cache_purge(); /* what the first CPU wrote since the last job */
    if (!g_timer_ready) {
        /* YAUL starts this CPU's timer at clock/8; sat_time.h needs /32. */
        cpu_frt_init(CPU_FRT_CLOCK_DIV_32);
        g_timer_ready = true;
    }
    call_on_stack(g_job, &g_stack[STACK_WORDS]);
    g_done = 1;
}

void sat_slave_init(void)
{
    uint32_t i;

    for (i = 0; i < STACK_WORDS; i++) {
        g_stack[i] = STACK_FILL;
    }
    g_job = NULL;
    g_done = 1;
    cpu_dual_comm_mode_set(CPU_DUAL_ENTRY_POLLING);
    cpu_dual_slave_set(slave_entry);
}

/* Keeps the compiler from moving ordinary loads and stores across. */
#define COMPILER_BARRIER() __asm__ volatile("" ::: "memory")

void sat_slave_start(void (*job)(void))
{
    COMPILER_BARRIER(); /* the job's data is in memory before it starts */
    g_job = job;
    g_done = 0;
    cpu_dual_slave_notify();
}

void sat_slave_wait(void)
{
    while (g_done == 0) {
    }
    COMPILER_BARRIER(); /* nothing the job wrote is read before this */
}

uint32_t sat_slave_stack_used(void)
{
    uint32_t i;

    cpu_cache_area_purge(g_stack, sizeof g_stack);
    for (i = 0; i < STACK_WORDS && g_stack[i] == STACK_FILL; i++) {
    }
    return (STACK_WORDS - i) * 4u;
}
