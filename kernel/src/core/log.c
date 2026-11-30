#include "log.h"
#include "../arch/x86_64/serial.h"

static const char *level_name(log_level_t level)
{
    switch (level) {
        case LOG_DEBUG: return "DEBUG";
        case LOG_INFO:  return "INFO ";
        case LOG_WARN:  return "WARN ";
        case LOG_ERROR: return "ERROR";
        case LOG_FATAL: return "FATAL";
        default:        return "?????";
    }
}

void log_write(log_level_t level,
               const char *module,
               const char *message)
{
    serial_write("[");
    serial_write(level_name(level));
    serial_write("] [");
    serial_write(module ? module : "Kernel");
    serial_write("] ");
    serial_write(message ? message : "");
    serial_write("\n");
}
