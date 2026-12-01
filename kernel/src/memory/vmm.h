#ifndef VELA_VMM_H
#define VELA_VMM_H

#include <stdint.h>
#include <stdbool.h>

#define VMM_REGION_BASE 0xFFFFC00000000000ULL
#define VMM_REGION_SIZE 0x200000ULL

#define VMM_MMIO_BASE \
    (VMM_REGION_BASE + VMM_REGION_SIZE - 4096ULL)

#define VMM_HEAP_SIZE \
    (VMM_REGION_SIZE - 4096ULL)

bool vmm_init(void);

uint64_t vmm_root_table(void);

bool vmm_translate(
    uint64_t virtual_address,
    uint64_t *physical_address
);

bool vmm_self_test(void);

bool vmm_mapping_init(void);

bool vmm_map_page(
    uint64_t virtual_address,
    uint64_t physical_address
);

bool vmm_unmap_page(
    uint64_t virtual_address
);

bool vmm_mapping_self_test(void);

bool vmm_map_mmio(uint64_t physical_address);

#endif
