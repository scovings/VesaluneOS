#include <stdint.h>
#include <stdnoreturn.h>

#include "idt.h"
#include "gdt.h"
#include "serial.h"
#include "../../core/log.h"
#include "../../core/panic.h"

/*
 * Vela Core
 * x86-64 Interrupt Descriptor Table
 * Fatal exception diagnostics
 */

#define IDT_ENTRIES 256
#define IDT_INTERRUPT_GATE 0x8E

struct idt_entry {
    uint16_t offset_low;
    uint16_t selector;
    uint8_t ist;
    uint8_t attributes;
    uint16_t offset_middle;
    uint32_t offset_high;
    uint32_t reserved;
} __attribute__((packed));

struct idt_pointer {
    uint16_t limit;
    uint64_t base;
} __attribute__((packed));

/* Normalized processor exception frame. */

struct exception_frame {
    uint64_t vector;
    uint64_t error_code;
    uint64_t rip;
    uint64_t cs;
    uint64_t rflags;
    uint64_t rsp;
    uint64_t ss;
};

static struct idt_entry idt[IDT_ENTRIES]
    __attribute__((aligned(16)));

static struct idt_pointer idtr;

_Static_assert(sizeof(struct idt_entry) == 16,
               "Invalid IDT entry size");

_Static_assert(sizeof(struct idt_pointer) == 10,
               "Invalid IDTR size");

_Static_assert(sizeof(struct exception_frame) == 56,
               "Invalid exception frame size");

static const char *exception_names[32] = {
    "Division error",
    "Debug exception",
    "Non-maskable interrupt",
    "Breakpoint",
    "Overflow",
    "Bound range exceeded",
    "Invalid opcode",
    "Device not available",
    "Double fault",
    "Coprocessor segment overrun",
    "Invalid TSS",
    "Segment not present",
    "Stack segment fault",
    "General protection fault",
    "Page fault",
    "Reserved exception",
    "Floating point exception",
    "Alignment check",
    "Machine check",
    "SIMD floating point exception",
    "Virtualization exception",
    "Control protection exception",
    "Reserved exception",
    "Reserved exception",
    "Reserved exception",
    "Reserved exception",
    "Reserved exception",
    "Reserved exception",
    "Hypervisor injection exception",
    "VMM communication exception",
    "Security exception",
    "Reserved exception"
};

static void write_hex(uint64_t value)
{
    static const char digits[] =
        "0123456789ABCDEF";

    serial_write("0x");

    for (int shift = 60; shift >= 0; shift -= 4) {
        serial_putchar(
            digits[(value >> shift) & 0xF]
        );
    }
}

static void dump_value(const char *name,
                       uint64_t value)
{
    serial_write("  ");
    serial_write(name);
    serial_write(" = ");
    write_hex(value);
    serial_write("\n");
}

noreturn void exception_dispatch(
    const struct exception_frame *frame)
{
    uint64_t cr2 = 0;

    if (frame->vector == 14) {
        asm volatile("mov %%cr2, %0" : "=r"(cr2));
    }

    log_write(LOG_FATAL, "CPU",
              "Processor exception received");

    serial_write("\n");
    serial_write("VELA CORE - EXCEPTION REPORT\n");
    serial_write("----------------------------\n");

    dump_value("VECTOR", frame->vector);
    dump_value("ERROR ", frame->error_code);
    dump_value("RIP   ", frame->rip);
    dump_value("RSP   ", frame->rsp);
    dump_value("RFLAGS", frame->rflags);
    dump_value("CS    ", frame->cs);
    dump_value("SS    ", frame->ss);

    if (frame->vector == 14) {
        dump_value("CR2   ", cr2);
    }

    serial_write("----------------------------\n");
    serial_write("\n");

    if (frame->vector < 32) {
        kernel_panic(
            exception_names[frame->vector]
        );
    }

    kernel_panic("Unexpected interrupt");
}

/*
 * Some CPU exceptions automatically push an
 * error code. Others do not.
 *
 * Normalize both into the same stack layout.
 */

#define NO_ERROR_LIST(X) \
    X(0)  X(1)  X(2)  X(3)  \
    X(4)  X(5)  X(6)  X(7)  \
    X(9)  X(15) X(16) X(18) \
    X(19) X(20) X(22) X(23) \
    X(24) X(25) X(26) X(27) \
    X(28) X(31)

#define ERROR_LIST(X) \
    X(8)  X(10) X(11) X(12) \
    X(13) X(14) X(17) X(21) \
    X(29) X(30)

#define EXCEPTION_LIST(X) \
    X(0)  X(1)  X(2)  X(3)  \
    X(4)  X(5)  X(6)  X(7)  \
    X(8)  X(9)  X(10) X(11) \
    X(12) X(13) X(14) X(15) \
    X(16) X(17) X(18) X(19) \
    X(20) X(21) X(22) X(23) \
    X(24) X(25) X(26) X(27) \
    X(28) X(29) X(30) X(31)

#define DECLARE_STUB(n) \
    extern void isr_##n(void);

EXCEPTION_LIST(DECLARE_STUB)
DECLARE_STUB(255)

/* Exceptions without a CPU-provided error code. */

#define DEFINE_NO_ERROR(n)               \
    __asm__(                              \
        ".text\n"                         \
        ".global isr_" #n "\n"            \
        "isr_" #n ":\n"                   \
        "pushq $0\n"                      \
        "pushq $" #n "\n"                 \
        "jmp vela_exception_common\n"    \
    );

/* Exceptions with a CPU-provided error code. */

#define DEFINE_ERROR(n)                  \
    __asm__(                              \
        ".text\n"                         \
        ".global isr_" #n "\n"            \
        "isr_" #n ":\n"                   \
        "pushq $" #n "\n"                 \
        "jmp vela_exception_common\n"    \
    );

NO_ERROR_LIST(DEFINE_NO_ERROR)
ERROR_LIST(DEFINE_ERROR)

DEFINE_NO_ERROR(255)

/* Common fatal exception entry point. */

__asm__(
    ".text\n"
    ".global vela_exception_common\n"

    "vela_exception_common:\n"
    "    cli\n"
    "    cld\n"

    /* Pass the original frame to C. */
    "    movq %rsp, %rdi\n"

    /* Align the stack for the AMD64 ABI. */
    "    andq $-16, %rsp\n"

    "    call exception_dispatch\n"

    /* Emergency fallback if dispatch returns. */
    "1:\n"
    "    hlt\n"
    "    jmp 1b\n"
);

#define STUB_ADDRESS(n) isr_##n,

static void (*const exception_stubs[32])(void) = {
    EXCEPTION_LIST(STUB_ADDRESS)
};

static void idt_set_gate(
    uint8_t vector,
    void (*handler)(void))
{
    uint64_t address =
        (uint64_t)(uintptr_t)handler;

    idt[vector].offset_low = address & 0xFFFF;
    idt[vector].selector = GDT_KERNEL_CODE;
    idt[vector].ist = 0;
    idt[vector].attributes = IDT_INTERRUPT_GATE;

    idt[vector].offset_middle =
        (address >> 16) & 0xFFFF;

    idt[vector].offset_high =
        (address >> 32) & 0xFFFFFFFF;

    idt[vector].reserved = 0;
}

void idt_init(void)
{
    asm volatile("cli" ::: "memory");

    for (unsigned int i = 0; i < IDT_ENTRIES; i++) {
        idt_set_gate((uint8_t)i, isr_255);
    }

    for (unsigned int i = 0; i < 32; i++) {
        idt_set_gate(
            (uint8_t)i,
            exception_stubs[i]
        );
    }
    /* APIC spurious interrupts require no EOI. */
    extern void apic_spurious_entry(void);
    idt_set_gate(255, apic_spurious_entry);
    idtr.limit = sizeof(idt) - 1;
    idtr.base = (uint64_t)(uintptr_t)idt;

    asm volatile(
        "lidt %0"
        :
        : "m"(idtr)
        : "memory"
    );
}

bool idt_verify(void)
{
    struct idt_pointer active;

    asm volatile(
        "sidt %0"
        : "=m"(active)
    );

    return active.base == idtr.base
        && active.limit == idtr.limit;
}
bool idt_register_irq(
    uint8_t vector,
    void (*handler)(void))
{
    if (vector < 32 || vector > 47 || !handler)
        return false;

    if (!idt_verify())
        return false;

    idt_set_gate(vector, handler);

    return true;
}
extern void apic_spurious_entry(void);

__asm__(
    ".text\n"
    ".global apic_spurious_entry\n"
    "apic_spurious_entry:\n"
    "    iretq\n"
);