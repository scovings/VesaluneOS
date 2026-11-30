#include "pmm.h"
#include "../core/log.h"
#include "../arch/x86_64/serial.h"

/*
 * Vela Core - Physical Memory Manager
 *
 * Bitmap-based physical page allocator.
 * Initial physical address limit: 64 GiB.
 */

#define PMM_MAX_MEMORY (64ULL * 1024 * 1024 * 1024)
#define PMM_MAX_PAGES (PMM_MAX_MEMORY / PMM_PAGE_SIZE)
#define PMM_BITMAP_SIZE (PMM_MAX_PAGES / 8)

/*
 * eligible_bitmap identifies pages that may be allocated.
 * used_bitmap identifies currently allocated pages.
 *
 * Keeping these separate prevents reserved pages
 * from accidentally being released into the allocator.
 */

static uint8_t eligible_bitmap[PMM_BITMAP_SIZE];
static uint8_t used_bitmap[PMM_BITMAP_SIZE];

static uint64_t total_pages;
static uint64_t free_pages;
static uint64_t page_limit;
static uint64_t next_hint;

static bool initialized;

static bool bit_get(const uint8_t *bitmap,
                    uint64_t page)
{
    return (bitmap[page / 8]
            & (1U << (page % 8))) != 0;
}

static void bit_set(uint8_t *bitmap,
                    uint64_t page)
{
    bitmap[page / 8] |=
        (uint8_t)(1U << (page % 8));
}

static void bit_clear(uint8_t *bitmap,
                      uint64_t page)
{
    bitmap[page / 8] &=
        (uint8_t)~(1U << (page % 8));
}

static void print_number(uint64_t value)
{
    char buffer[21];
    unsigned int length = 0;

    do {
        buffer[length++] =
            '0' + (value % 10);

        value /= 10;
    } while (value);

    while (length) {
        serial_putchar(buffer[--length]);
    }
}

static void print_stat(const char *name,
                       uint64_t value)
{
    serial_write("[MEM  ] ");
    serial_write(name);
    serial_write(": ");

    print_number(value);

    serial_write("\n");
}

bool pmm_init(struct limine_memmap_response *map)
{
    if (initialized || !map ||
        !map->entries || !map->entry_count)
        return false;

    total_pages = 0;
    free_pages = 0;
    page_limit = 0;
    next_hint = 1;

    bool truncated = false;

    /*
     * Initially no physical pages are eligible
     * for allocation.
     */

    for (uint64_t i = 0; i < PMM_BITMAP_SIZE; i++) {
        eligible_bitmap[i] = 0;
        used_bitmap[i] = 0;
    }

    for (uint64_t i = 0; i < map->entry_count; i++) {
        struct limine_memmap_entry *entry =
            map->entries[i];

        if (!entry ||
            entry->type != LIMINE_MEMMAP_USABLE ||
            !entry->length)
            continue;

        if (entry->base >= PMM_MAX_MEMORY) {
            truncated = true;
            continue;
        }

        uint64_t base = entry->base;
        uint64_t length = entry->length;

        if (length > PMM_MAX_MEMORY - base) {
            length = PMM_MAX_MEMORY - base;
            truncated = true;
        }

        uint64_t end = base + length;

        /*
         * Only complete, aligned physical pages
         * are eligible for allocation.
         */

        uint64_t first =
            (base + PMM_PAGE_SIZE - 1)
            / PMM_PAGE_SIZE;

        uint64_t last =
            end / PMM_PAGE_SIZE;

        /* Physical page zero is never allocated. */
        if (first == 0)
            first = 1;

        for (uint64_t page = first;
             page < last;
             page++) {

            if (!bit_get(eligible_bitmap, page)) {
                bit_set(eligible_bitmap, page);

                total_pages++;
                free_pages++;
            }

            if (page + 1 > page_limit)
                page_limit = page + 1;
        }
    }

    if (!total_pages)
        return false;

    initialized = true;

    log_write(LOG_INFO, "PMM",
              "Physical memory manager initialized");

    if (truncated) {
        log_write(LOG_WARN, "PMM",
                  "Memory above address limit ignored");
    }

    return true;
}

uint64_t pmm_alloc_page(void)
{
    if (!initialized || !free_pages)
        return 0;

    uint64_t page = next_hint;

    for (uint64_t checked = 0;
         checked < page_limit - 1;
         checked++) {

        if (page >= page_limit)
            page = 1;

        if (bit_get(eligible_bitmap, page) &&
            !bit_get(used_bitmap, page)) {

            bit_set(used_bitmap, page);

            free_pages--;
            next_hint = page + 1;

            return page * PMM_PAGE_SIZE;
        }

        page++;
    }

    return 0;
}

bool pmm_free_page(uint64_t address)
{
    if (!initialized || !address ||
        address % PMM_PAGE_SIZE)
        return false;

    uint64_t page = address / PMM_PAGE_SIZE;

    if (page >= page_limit)
        return false;

    if (!bit_get(eligible_bitmap, page))
        return false;

    if (!bit_get(used_bitmap, page))
        return false;

    bit_clear(used_bitmap, page);

    free_pages++;

    if (page < next_hint)
        next_hint = page;

    return true;
}

uint64_t pmm_total_pages(void)
{
    return total_pages;
}

uint64_t pmm_free_pages(void)
{
    return free_pages;
}

uint64_t pmm_used_pages(void)
{
    return total_pages - free_pages;
}

void pmm_print_stats(void)
{
    print_stat("Managed pages", total_pages);
    print_stat("Free pages", free_pages);
    print_stat("Allocated pages",
               pmm_used_pages());

    print_stat("Managed memory MiB",
               total_pages * PMM_PAGE_SIZE
               / (1024 * 1024));

    print_stat("Free memory MiB",
               free_pages * PMM_PAGE_SIZE
               / (1024 * 1024));
}

bool pmm_self_test(void)
{
    uint64_t before = pmm_free_pages();

    if (before < 2)
        return false;

    uint64_t a = pmm_alloc_page();
    uint64_t b = pmm_alloc_page();

    if (!a || !b || a == b)
        return false;

    if (a % PMM_PAGE_SIZE ||
        b % PMM_PAGE_SIZE)
        return false;

    if (pmm_free_pages() != before - 2)
        return false;

    /* Reject invalid and unaligned addresses. */

    if (pmm_free_page(0))
        return false;

    if (pmm_free_page(a + 1))
        return false;

    if (!pmm_free_page(a))
        return false;

    /* Reject double-free attempts. */

    if (pmm_free_page(a))
        return false;

    if (!pmm_free_page(b))
        return false;

    if (pmm_free_pages() != before)
        return false;

    /* Confirm that a released page can be reused. */

    uint64_t c = pmm_alloc_page();

    if (c != a && c != b)
        return false;

    if (!pmm_free_page(c))
        return false;

    return pmm_free_pages() == before;
}
