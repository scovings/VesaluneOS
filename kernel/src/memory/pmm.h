#ifndef VESA_PMM_H
#define VESA_PMM_H

#include <stdint.h>
#include <stdbool.h>
#include <limine.h>

#define PMM_PAGE_SIZE 4096ULL
#define VMM_MMIO_BASE (VMM_REGION_BASE + VMM_REGION_SIZE - 4096ULL)
#define VMM_HEAP_SIZE (VMM_REGION_SIZE - 4096ULL)

bool vmm_map_mmio(uint64_t physical_address);
bool pmm_init(struct limine_memmap_response *map);

uint64_t pmm_alloc_page(void);
bool pmm_free_page(uint64_t address);

uint64_t pmm_total_pages(void);
uint64_t pmm_free_pages(void);
uint64_t pmm_used_pages(void);

void pmm_print_stats(void);
bool pmm_self_test(void);

#endif
