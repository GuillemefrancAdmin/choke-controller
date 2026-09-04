/**
 * @file debug.h
 * @brief Debug logging infrastructure for Choke Controller
 *
 * Provides LOGE (error), LOGW (warning), LOGI (info), LOGD (debug) macros.
 * Serial initialized at 115200 baud.
 */

#ifndef DEBUG_H
#define DEBUG_H

#include <Arduino.h>

// Log level definitions (stored in NVS as debug_level)
#define LOG_LEVEL_OFF   0
#define LOG_LEVEL_ERROR 1
#define LOG_LEVEL_WARN  2
#define LOG_LEVEL_INFO  3
#define LOG_LEVEL_DEBUG 4

// Default log level (used until NVS is read)
#ifndef DEFAULT_LOG_LEVEL
#define DEFAULT_LOG_LEVEL LOG_LEVEL_INFO
#endif

// Current runtime log level (cached from NVS)
extern uint8_t g_debug_level;

/**
 * @brief Initialize serial debug output at 115200 baud
 */
static inline void init_debug_serial()
{
    Serial.begin(115200);
    Serial.setDebugOutput(true);
    // Wait for serial to connect (USB CDC)
    delay(100);
}

/**
 * @brief Check if current log level allows the given level
 */
static inline bool log_level_enabled(uint8_t level)
{
    return level <= g_debug_level;
}

// Logging macros
#define LOGE(fmt, ...)                                         \
    do                                                         \
    {                                                          \
        if (log_level_enabled(LOG_LEVEL_ERROR))                \
        {                                                      \
            Serial.printf("[%lu] [ERROR] " fmt "\r\n",         \
                          millis(), ##__VA_ARGS__);            \
        }                                                      \
    } while (0)

#define LOGW(fmt, ...)                                         \
    do                                                         \
    {                                                          \
        if (log_level_enabled(LOG_LEVEL_WARN))                 \
        {                                                      \
            Serial.printf("[%lu] [WARN] " fmt "\r\n",          \
                          millis(), ##__VA_ARGS__);            \
        }                                                      \
    } while (0)

#define LOGI(fmt, ...)                                         \
    do                                                         \
    {                                                          \
        if (log_level_enabled(LOG_LEVEL_INFO))                 \
        {                                                      \
            Serial.printf("[%lu] [INFO] " fmt "\r\n",          \
                          millis(), ##__VA_ARGS__);            \
        }                                                      \
    } while (0)

#define LOGD(fmt, ...)                                         \
    do                                                         \
    {                                                          \
        if (log_level_enabled(LOG_LEVEL_DEBUG))                \
        {                                                      \
            Serial.printf("[%lu] [DEBUG] " fmt "\r\n",         \
                          millis(), ##__VA_ARGS__);            \
        }                                                      \
    } while (0)

#endif // DEBUG_H