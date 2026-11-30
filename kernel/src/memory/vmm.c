#include <stddef.h>

#include "vmm.h"
#include "pmm.h"
#include "hhdm.h"

#include "../core/log.h"
#include "../arch/x86_64/serial.h"

/*
 * Vela Core
 * Virtual Memory Manager
 *
 * Stage 1: Active page table inspection.
 */

#define PAGE_PRESENT (1ULL << 0)
#define PAGE_LARGE   (1ULL << 7)

#define PAGE_ADDRESS_MASK 0x000FFFFFFFFFF000ULL
#define CR4_LA57 (1ULL << 12)

static uint64_t root_table;
static bool initialized;

static uint64_t read_cr3(void)
{
    uint64_t value;

    asm volatile("mov %%cr3, %0"
                 : "=r"(value));

    return value;
}

static uint64_t read_cr4(void)
{
    uint64_t value;

    asm volatile("mov %%cr4, %0"
                 : "=r"(value));

    return value;
}

static bool is_canonical(uint64_t address)
{
    uint64_t upper = address >> 48;

    if (address & (1ULL << 47))
        return upper == 0xFFFF;

    return upper == 0;
}

static void print_hex(uint64_t value)
{
    static const char digits[] =
        "0123456789ABCDEF";

    serial_write("0x");

    for (int shift = 60;
         shift >= 0;
         shift -= 4) {

        serial_putchar(
            digits[(value >> shift) & 0xF]
        );
    }
}

bool vmm_init(void)
{
    if (initialized)
        return false;

    /*
     * Five-level paging is not supported
     * by this initial implementation.
     */

    if (read_cr4() & CR4_LA57) {
        log_write(LOG_ERROR, "VMM",
                  "Five-level paging unsupported");

        return false;
    }

    root_table =
        read_cr3() & PAGE_ADDRESS_MASK;

    if (!root_table)
        return false;

    initialized = true;

    log_write(LOG_INFO, "VMM",
              "Four-level paging detected");

    serial_write("[VMM  ] Root page table: ");
    print_hex(root_table);
    serial_write("\n");

    return true;
}

uint64_t vmm_root_table(void)
{
    return root_table;
}

bool vmm_translate(
    uint64_t virtual_address,
    uint64_t *physical_address)
{
    if (!initialized || !physical_address)
        return false;

    if (!is_canonical(virtual_address))
        return false;

    uint64_t table_physical = root_table;

    /*
     * Walk from PML4 down to the final
     * page table.
     */

    for (int level = 4;
         level >= 1;
         level--) {

        volatile const uint64_t *table =
            hhdm_phys_to_virt(table_physical);

        if (!table)
            return false;

        unsigned int shift =
            12 + (level - 1) * 9;

        uint64_t index =
            (virtual_address >> shift) & 0x1FF;

        uint64_t entry = table[index];

        if (!(entry & PAGE_PRESENT))
            return false;

        /*
         * A level 3 large-page entry maps
         * a complete 1 GiB region.
         */

        if (level == 3 && (entry & PAGE_LARGE)) {
            const uint64_t mask =
                (1ULL << 30) - 1;

            uint64_t base =
                entry & PAGE_ADDRESS_MASK & ~mask;

            *physical_address =
                base | (virtual_address & mask);

            return true;
        }

        /*
         * A level 2 large-page entry maps
         * a complete 2 MiB region.
         */

        if (level == 2 && (entry & PAGE_LARGE)) {
            const uint64_t mask =
                (1ULL << 21) - 1;

            uint64_t base =
                entry & PAGE_ADDRESS_MASK & ~mask;

            *physical_address =
                base | (virtual_address & mask);

            return true;
        }

        /*
         * Level 1 entries map 4 KiB pages.
         */

        if (level == 1) {
            *physical_address =
                (entry & PAGE_ADDRESS_MASK)
                | (virtual_address & 0xFFF);

            return true;
        }

        table_physical =
            entry & PAGE_ADDRESS_MASK;
    }

    return false;
}

bool vmm_self_test(void)
{
    if (!initialized)
        return false;

    uint64_t before = pmm_free_pages();

    uint64_t physical = pmm_alloc_page();

    if (!physical)
        return false;

    void *mapped =
        hhdm_phys_to_virt(physical);

    uint64_t virtual_address =
        (uint64_t)(uintptr_t)mapped;

    uint64_t translated = 0;

    bool passed = mapped != NULL;

    if (passed) {
        passed =
            vmm_translate(
                virtual_address,
                &translated
            ) && translated == physical;
    }

    /*
     * Verify translation inside the page,
     * not just its aligned base address.
     */

    if (passed) {
        passed =
            vmm_translate(
                virtual_address + 123,
                &translated
            ) && translated == physical + 123;
    }

    /*
     * Reject a non-canonical virtual address.
     */

    if (vmm_translate(
            0x0000800000000000ULL,
            &translated)) {

        passed = false;
    }

    serial_write("[VMM  ] Test physical page: ");
    print_hex(physical);
    serial_write("\n");

    serial_write("[VMM  ] Test virtual address: ");
    print_hex(virtual_address);
    serial_write("\n");

    bool released = pmm_free_page(physical);

    return passed
        && released
        && pmm_free_pages() == before;
}
