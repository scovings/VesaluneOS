#include <stddef.h>

#include "hhdm.h"
#include "pmm.h"

#include "../core/log.h"

static uint64_t direct_map_offset;
static bool initialized;

bool hhdm_init(struct limine_hhdm_response *response)
{
    if (initialized || !response)
        return false;

    direct_map_offset = response->offset;
    initialized = true;

    log_write(LOG_INFO, "HHDM",
              "Direct memory map initialized");

    return true;
}

uint64_t hhdm_offset(void)
{
    return direct_map_offset;
}

void *hhdm_phys_to_virt(uint64_t physical)
{
    if (!initialized)
        return NULL;

    if (physical > UINT64_MAX - direct_map_offset)
        return NULL;

    return (void *)(uintptr_t)
        (physical + direct_map_offset);
}

bool hhdm_self_test(void)
{
    if (!initialized)
        return false;

    uint64_t before = pmm_free_pages();

    uint64_t physical_a = pmm_alloc_page();

    if (!physical_a)
        return false;

    uint64_t physical_b = pmm_alloc_page();

    if (!physical_b) {
        pmm_free_page(physical_a);
        return false;
    }

    volatile uint64_t *a =
        hhdm_phys_to_virt(physical_a);

    volatile uint64_t *b =
        hhdm_phys_to_virt(physical_b);

    bool passed = a && b && a != b;

    uint64_t words =
        PMM_PAGE_SIZE / sizeof(uint64_t);

    if (passed) {
        for (uint64_t i = 0; i < words; i++) {
            a[i] = 0x56454C4100000000ULL ^ i;
            b[i] = 0xA5A5A5A500000000ULL ^ i;
        }

        for (uint64_t i = 0; i < words; i++) {
            if (a[i] !=
                (0x56454C4100000000ULL ^ i)) {
                passed = false;
                break;
            }

            if (b[i] !=
                (0xA5A5A5A500000000ULL ^ i)) {
                passed = false;
                break;
            }
        }

        /* Clear both test pages before releasing. */

        for (uint64_t i = 0; i < words; i++) {
            a[i] = 0;
            b[i] = 0;
        }
    }

    bool freed_a = pmm_free_page(physical_a);
    bool freed_b = pmm_free_page(physical_b);

    return passed
        && freed_a
        && freed_b
        && pmm_free_pages() == before;
}
