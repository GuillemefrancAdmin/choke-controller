/**
 * @file debug.h
 * @brief Debug logging infrastructure for Choke Controller
 *
 * Provides LOGE, LOGW, LOGI, LOGD macros.
 * Uses ets_printf for USB-Serial-JTAG output on ESP32-C3.
 */

#ifndef DEBUG_H
#define DEBUG_H

#include <Arduino.h>
#include "esp_rom_sys.h"

#define LOG_LEVEL_OFF   0
#define LOG_LEVEL_ERROR 1
#define LOG_LEVEL_WARN  2
#define LOG_LEVEL_INFO  3
#define LOG_LEVEL_DEBUG 4

#ifndef DEFAULT_LOG_LEVEL
#define DEFAULT_LOG_LEVEL LOG_LEVEL_INFO
#endif

extern uint8_t g_debug_level;

static inline void init_debug_serial() {}

static inline bool log_level_enabled(uint8_t level)
{
    return level <= g_debug_level;
}

#define LOGE(fmt, ...)                                         \
    do {                                                       \
        if (log_level_enabled(LOG_LEVEL_ERROR))                \
            ets_printf("[%lu] [ERROR] " fmt "\n",             \
                       millis(), ##__VA_ARGS__);               \
    } while (0)

#define LOGW(fmt, ...)                                         \
    do {                                                       \
        if (log_level_enabled(LOG_LEVEL_WARN))                 \
            ets_printf("[%lu] [WARN] " fmt "\n",              \
                       millis(), ##__VA_ARGS__);               \
    } while (0)

#define LOGI(fmt, ...)                                         \
    do {                                                       \
        if (log_level_enabled(LOG_LEVEL_INFO))                 \
            ets_printf("[%lu] [INFO] " fmt "\n",              \
                       millis(), ##__VA_ARGS__);               \
    } while (0)

#define LOGD(fmt, ...)                                         \
    do {                                                       \
        if (log_level_enabled(LOG_LEVEL_DEBUG))                \
            ets_printf("[%lu] [DEBUG] " fmt "\n",             \
                       millis(), ##__VA_ARGS__);               \
    } while (0)

#endif // DEBUG_H