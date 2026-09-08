/**
 * @file log.h
 * @brief Serial logging.
 *
 * The level is fixed at compile time (-D LOG_LEVEL=...) so that suppressed
 * calls, including their format strings, are removed from the binary.
 *
 * ets_printf writes straight to the ROM UART driver: it needs no buffers, no
 * mutex and no initialised Serial object, so it is safe to call from the
 * ESP-NOW callbacks as well as from loop().
 */

#ifndef LOG_H
#define LOG_H

#include <Arduino.h>
#include "esp_rom_sys.h"

#define LOG_LEVEL_OFF   0
#define LOG_LEVEL_ERROR 1
#define LOG_LEVEL_WARN  2
#define LOG_LEVEL_INFO  3
#define LOG_LEVEL_DEBUG 4

#ifndef LOG_LEVEL
#define LOG_LEVEL LOG_LEVEL_INFO
#endif

#define LOG_AT(level, tag, fmt, ...)                                          \
    do {                                                                      \
        if ((level) <= LOG_LEVEL)                                             \
            ets_printf("[%8lu] " tag " " fmt "\n",                            \
                       (unsigned long)millis(), ##__VA_ARGS__);               \
    } while (0)

#define LOGE(fmt, ...) LOG_AT(LOG_LEVEL_ERROR, "ERR ", fmt, ##__VA_ARGS__)
#define LOGW(fmt, ...) LOG_AT(LOG_LEVEL_WARN,  "WARN", fmt, ##__VA_ARGS__)
#define LOGI(fmt, ...) LOG_AT(LOG_LEVEL_INFO,  "INFO", fmt, ##__VA_ARGS__)
#define LOGD(fmt, ...) LOG_AT(LOG_LEVEL_DEBUG, "DBG ", fmt, ##__VA_ARGS__)

#endif // LOG_H
