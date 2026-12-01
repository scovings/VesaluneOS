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
/*
 * Vela Core
 * Virtual Memory Manager
 *
 * Stage 2: Kernel-owned virtual mappings.
 */

#define PAGE_WRITABLE (1ULL << 1)

static volatile uint64_t *mapping_table;
static bool mapping_initialized;

static void invalidate_page(uint64_t address)
{
    asm volatile(
        "invlpg (%0)"
        :
        : "r"(address)
        : "memory"
    );
}

static bool valid_mapping_address(uint64_t address)
{
    if (address < VMM_REGION_BASE)
        return false;

    if (address - VMM_REGION_BASE >= VMM_REGION_SIZE)
        return false;

    return address % PMM_PAGE_SIZE == 0;
}

bool vmm_mapping_init(void)
{
    if (!initialized || mapping_initialized)
        return false;

    volatile uint64_t *pml4 =
        hhdm_phys_to_virt(root_table);

    if (!pml4)
        return false;

    uint64_t pml4_index =
        (VMM_REGION_BASE >> 39) & 0x1FF;

    uint64_t pdpt_index =
        (VMM_REGION_BASE >> 30) & 0x1FF;

    uint64_t pd_index =
        (VMM_REGION_BASE >> 21) & 0x1FF;

    /*
     * Never overwrite existing bootloader mappings.
     */

    if (pml4[pml4_index] != 0) {
        log_write(LOG_ERROR, "VMM",
                  "Kernel mapping region occupied");

        return false;
    }

    uint64_t frames[3] = {0, 0, 0};
    volatile uint64_t *tables[3] = {
        NULL, NULL, NULL
    };

    /*
     * Allocate three new page-table pages.
     *
     * PDPT, page directory and page table.
     */

    for (unsigned int i = 0; i < 3; i++) {
        frames[i] = pmm_alloc_page();

        if (!frames[i])
            goto failure;

        tables[i] =
            hhdm_phys_to_virt(frames[i]);

        if (!tables[i])
            goto failure;

        for (unsigned int j = 0; j < 512; j++) {
            tables[i][j] = 0;
        }
    }

    /*
     * Build the hierarchy before publishing
     * it in the active PML4.
     */

    tables[1][pd_index] =
        frames[2] | PAGE_PRESENT | PAGE_WRITABLE;

    tables[0][pdpt_index] =
        frames[1] | PAGE_PRESENT | PAGE_WRITABLE;

    asm volatile("" ::: "memory");

    pml4[pml4_index] =
        frames[0] | PAGE_PRESENT | PAGE_WRITABLE;

    mapping_table = tables[2];
    mapping_initialized = true;

    invalidate_page(VMM_REGION_BASE);

    log_write(LOG_INFO, "VMM",
              "Kernel mapping region initialized");

    serial_write("[VMM  ] Region base: ");
    print_hex(VMM_REGION_BASE);
    serial_write("\n");

    log_write(LOG_INFO, "VMM",
              "2 MiB virtual region available");

    return true;

failure:

    for (unsigned int i = 0; i < 3; i++) {
        if (frames[i])
            pmm_free_page(frames[i]);
    }

    return false;
}

bool vmm_map_page(
    uint64_t virtual_address,
    uint64_t physical_address)
{
    if (!mapping_initialized)
        return false;

    if (!valid_mapping_address(virtual_address))
        return false;

    if (!physical_address ||
        physical_address % PMM_PAGE_SIZE)
        return false;

    if (physical_address & ~PAGE_ADDRESS_MASK)
        return false;

    uint64_t index =
        (virtual_address - VMM_REGION_BASE)
        / PMM_PAGE_SIZE;

    /*
     * Refuse to overwrite an existing mapping.
     */

    if (mapping_table[index] != 0)
        return false;

    mapping_table[index] =
        physical_address
        | PAGE_PRESENT
        | PAGE_WRITABLE;

    invalidate_page(virtual_address);

    return true;
}

bool vmm_unmap_page(uint64_t virtual_address)
{
    if (!mapping_initialized)
        return false;

    if (!valid_mapping_address(virtual_address))
        return false;

    uint64_t index =
        (virtual_address - VMM_REGION_BASE)
        / PMM_PAGE_SIZE;

    if (!(mapping_table[index] & PAGE_PRESENT))
        return false;

    mapping_table[index] = 0;

    invalidate_page(virtual_address);

    return true;
}

bool vmm_mapping_self_test(void)
{
    if (!mapping_initialized)
        return false;

    uint64_t before = pmm_free_pages();
    uint64_t physical = pmm_alloc_page();

    if (!physical)
        return false;

    uint64_t address = VMM_REGION_BASE;
    uint64_t translated = 0;

    bool mapped = false;
    bool passed = false;

    volatile uint64_t *direct =
        hhdm_phys_to_virt(physical);

    volatile uint64_t *alias =
        (volatile uint64_t *)(uintptr_t)address;

    if (!direct)
        goto cleanup;

    if (vmm_translate(address, &translated))
        goto cleanup;

    if (!vmm_map_page(address, physical))
        goto cleanup;

    mapped = true;

    if (!vmm_translate(address, &translated))
        goto cleanup;

    if (translated != physical)
        goto cleanup;

    /*
     * Duplicate mappings must be rejected.
     */

    if (vmm_map_page(address, physical))
        goto cleanup;

    /*
     * Write through our new virtual address.
     * Read through the original direct mapping.
     */

    for (uint64_t i = 0; i < 512; i++) {
        alias[i] = 0x56454C4100000000ULL ^ i;
    }

    for (uint64_t i = 0; i < 512; i++) {
        if (direct[i] !=
            (0x56454C4100000000ULL ^ i))
            goto cleanup;
    }

    /*
     * Reverse the direction of the test.
     */

    direct[0] = 0x123456789ABCDEF0ULL;

    if (alias[0] != 0x123456789ABCDEF0ULL)
        goto cleanup;

    log_write(LOG_INFO, "VMM",
              "Virtual mapping read-write test passed");

    passed = true;

cleanup:

    if (mapped) {
        if (!vmm_unmap_page(address))
            return false;
    }

    if (vmm_translate(address, &translated))
        return false;

    if (direct) {
        for (uint64_t i = 0; i < 512; i++)
            direct[i] = 0;
    }

    if (!pmm_free_page(physical))
        return false;

    if (!passed || pmm_free_pages() != before)
        return false;

    log_write(LOG_INFO, "VMM",
              "Page unmapping test passed");

    return true;
}
#define PAGE_WRITE_THROUGH (1ULL << 3)
#define PAGE_CACHE_DISABLE (1ULL << 4)

bool vmm_map_mmio(uint64_t physical_address)
{
    if (!mapping_initialized)
        return false;

    if (!physical_address ||
        physical_address % PMM_PAGE_SIZE)
        return false;

    if (physical_address & ~PAGE_ADDRESS_MASK)
        return false;

    uint64_t index =
        (VMM_MMIO_BASE - VMM_REGION_BASE)
        / PMM_PAGE_SIZE;

    if (mapping_table[index] != 0)
        return false;

    mapping_table[index] =
        physical_address
        | PAGE_PRESENT
        | PAGE_WRITABLE
        | PAGE_WRITE_THROUGH
        | PAGE_CACHE_DISABLE;

    invalidate_page(VMM_MMIO_BASE);

    return true;
}