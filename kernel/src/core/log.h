#ifndef VESA_LOG_H
#define VESA_LOG_H

typedef enum {
    LOG_DEBUG,
    LOG_INFO,
    LOG_WARN,
    LOG_ERROR,
    LOG_FATAL
} log_level_t;

void log_write(log_level_t level,
               const char *module,
               const char *message);

#endif
