#ifndef LOG_H
#define LOG_H

#include <stdio.h>
#include <stdint.h>

/**
 * @brief 工业分级日志级别
 */
typedef enum {
    LOG_LEVEL_NONE = 0,
    LOG_LEVEL_ERROR,
    LOG_LEVEL_WARN,
    LOG_LEVEL_INFO,
    LOG_LEVEL_DEBUG
} log_level_t;

#ifndef CURRENT_LOG_LEVEL
#define CURRENT_LOG_LEVEL LOG_LEVEL_DEBUG
#endif

#define LOG_COLOR_RED     "\033[31m"
#define LOG_COLOR_YELLOW  "\033[33m"
#define LOG_COLOR_GREEN   "\033[32m"
#define LOG_COLOR_BLUE    "\033[34m"
#define LOG_COLOR_RESET   "\033[0m"

#define LOG_E(tag, fmt, ...) \
    do { if (CURRENT_LOG_LEVEL >= LOG_LEVEL_ERROR) printf(LOG_COLOR_RED    "[E][%s] " fmt LOG_COLOR_RESET "\r\n", tag, ##__VA_ARGS__); } while(0)

#define LOG_W(tag, fmt, ...) \
    do { if (CURRENT_LOG_LEVEL >= LOG_LEVEL_WARN)  printf(LOG_COLOR_YELLOW "[W][%s] " fmt LOG_COLOR_RESET "\r\n", tag, ##__VA_ARGS__); } while(0)

#define LOG_I(tag, fmt, ...) \
    do { if (CURRENT_LOG_LEVEL >= LOG_LEVEL_INFO)  printf(LOG_COLOR_GREEN  "[I][%s] " fmt LOG_COLOR_RESET "\r\n", tag, ##__VA_ARGS__); } while(0)

#define LOG_D(tag, fmt, ...) \
    do { if (CURRENT_LOG_LEVEL >= LOG_LEVEL_DEBUG) printf(LOG_COLOR_BLUE   "[D][%s] " fmt LOG_COLOR_RESET "\r\n", tag, ##__VA_ARGS__); } while(0)

#endif /* LOG_H */
