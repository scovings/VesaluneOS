#ifndef VESA_HHDM_H
#define VESA_HHDM_H

#include <stdint.h>
#include <stdbool.h>
#include <limine.h>

bool hhdm_init(struct limine_hhdm_response *response);

uint64_t hhdm_offset(void);

void *hhdm_phys_to_virt(uint64_t physical);

bool hhdm_self_test(void);

#endif
