#ifndef VELA_HEAP_H
#define VELA_HEAP_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

bool heap_init(void);

void *kmalloc(size_t size);
void *kcalloc(size_t count, size_t size);
bool kfree(void *pointer);

size_t heap_capacity(void);
size_t heap_used(void);

void heap_print_stats(void);
bool heap_self_test(void);

#endif
