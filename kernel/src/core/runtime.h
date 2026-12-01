#ifndef VESA_RUNTIME_H
#define VESA_RUNTIME_H

#include <stdbool.h>
#include <stdnoreturn.h>

noreturn void runtime_start(bool serial_ok);

#endif
