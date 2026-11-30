#include <stdint.h>
#include "gdt.h"

/*
 * Vela Core
 * x86-64 Global Descriptor Table
 */

struct gdt_pointer {
    uint16_t limit;
    uint64_t base;
} __attribute__((packed));

static uint64_t gdt[] __attribute__((aligned(16))) = {
    0x0000000000000000ULL, /* Null descriptor */
    0x00AF9B000000FFFFULL, /* Kernel code */
    0x00CF93000000FFFFULL  /* Kernel data */
};

static struct gdt_pointer gdtr;

_Static_assert(sizeof(struct gdt_pointer) == 10,
               "Invalid GDTR structure size");

extern void gdt_load(const struct gdt_pointer *pointer);

/*
 * Assembly routine using the System V AMD64 ABI.
 *
 * RDI contains the address of the GDTR.
 */

__asm__(
    ".text\n"
    ".global gdt_load\n"
    ".type gdt_load, @function\n"

    "gdt_load:\n"
    "    lgdt (%rdi)\n"

    /* Reload the code segment using a far return. */
    "    pushq $0x08\n"
    "    leaq 1f(%rip), %rax\n"
    "    pushq %rax\n"
    "    lretq\n"

    "1:\n"

    /* Reload the data and stack segments. */
    "    movw $0x10, %ax\n"
    "    movw %ax, %ds\n"
    "    movw %ax, %es\n"
    "    movw %ax, %ss\n"
    "    ret\n"

    ".size gdt_load, .-gdt_load\n"
);

void gdt_init(void)
{
    gdtr.limit = sizeof(gdt) - 1;
    gdtr.base = (uint64_t)(uintptr_t)gdt;

    gdt_load(&gdtr);
}

bool gdt_verify(void)
{
    struct gdt_pointer active;

    uint16_t cs;
    uint16_t ds;
    uint16_t ss;

    asm volatile("sgdt %0" : "=m"(active));

    asm volatile("mov %%cs, %0" : "=r"(cs));
    asm volatile("mov %%ds, %0" : "=r"(ds));
    asm volatile("mov %%ss, %0" : "=r"(ss));

    return active.base == gdtr.base
        && active.limit == gdtr.limit
        && cs == GDT_KERNEL_CODE
        && ds == GDT_KERNEL_DATA
        && ss == GDT_KERNEL_DATA;
}
