#ifndef VELA_VMM_H
#define VELA_VMM_H

#include <stdint.h>
#include <stdbool.h>

bool vmm_init(void);

uint64_t vmm_root_table(void);

bool vmm_translate(
    uint64_t virtual_address,
    uint64_t *physical_address
);

bool vmm_self_test(void);

#endif
