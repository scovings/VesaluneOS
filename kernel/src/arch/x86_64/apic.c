#include <stdint.h>
#include "apic.h"
#include "../../memory/vmm.h"
#include "../../core/log.h"

#define IA32_APIC_BASE 0x1B

#define APIC_ENABLE (1ULL << 11)
#define APIC_X2_MODE (1ULL << 10)

#define APIC_TPR   0x080
#define APIC_SVR   0x0F0
#define APIC_LINT0 0x350

#define APIC_EXTINT (7U << 8)

static volatile uint32_t *registers;

static uint64_t read_msr(uint32_t msr)
{
    uint32_t low;
    uint32_t high;

    asm volatile(
        "rdmsr"
        : "=a"(low), "=d"(high)
        : "c"(msr)
    );

    return ((uint64_t)high << 32) | low;
}

static uint32_t apic_read(uint32_t offset)
{
    return registers[offset / 4];
}

static void apic_write(
    uint32_t offset,
    uint32_t value)
{
    registers[offset / 4] = value;
}

static bool cpu_has_apic(void)
{
    uint32_t a, b, c, d;

    asm volatile(
        "cpuid"
        : "=a"(a), "=b"(b),
          "=c"(c), "=d"(d)
        : "a"(1), "c"(0)
    );

    return (d & (1U << 9)) != 0;
}

bool apic_init_virtual_wire(void)
{
    if (!cpu_has_apic()) {
        log_write(LOG_INFO, "APIC",
                  "Legacy PIC mode detected");

        return true;
    }

    uint64_t base = read_msr(IA32_APIC_BASE);

    if (!(base & APIC_ENABLE)) {
        log_write(LOG_ERROR, "APIC",
                  "Local APIC is disabled");

        return false;
    }

    if (base & APIC_X2_MODE) {
        log_write(LOG_ERROR, "APIC",
                  "x2APIC mode not supported yet");

        return false;
    }

    uint64_t physical =
        base & 0x000FFFFFFFFFF000ULL;

    if (!vmm_map_mmio(physical))
        return false;

    registers =
        (volatile uint32_t *)(uintptr_t)
        VMM_MMIO_BASE;

    log_write(LOG_INFO, "APIC",
              "Local APIC registers mapped");

    /* Allow interrupts of all priorities. */

    apic_write(APIC_TPR, 0);

    /* Enable the local APIC. */

    uint32_t svr = apic_read(APIC_SVR);

    apic_write(APIC_SVR,
               (svr & ~0xFFU) | 0x1FFU);

    /* Route legacy PIC interrupts through LINT0. */

    apic_write(APIC_LINT0, APIC_EXTINT);

    if ((apic_read(APIC_LINT0) & 0x10700U)
        != APIC_EXTINT)
        return false;

    log_write(LOG_INFO, "APIC",
              "Virtual wire mode enabled");

    return true;
}
