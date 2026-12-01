#ifndef VESA_PANIC_H
#define VESA_PANIC_H

#include <stdnoreturn.h>

noreturn void kernel_halt(void);
noreturn void kernel_panic(const char *reason);

#endif
