/**
 * @file config_nvm.h
 * @brief NVS Configuration Storage Interface
 *
 * Manages non-volatile storage under namespace "choke_config".
 * Keys: node_role, master_mac, slave_mac, pwm_trim_off, pwm_trim_on,
 *       failsafe_timeout_ms, debug_level.
 * Auto-initializes defaults on first boot or corruption.
 */

#ifndef CONFIG_NVM_H
#define CONFIG_NVM_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#define NVS_NAMESPACE "choke_config"

// NVS key names
#define NVS_KEY_NODE_ROLE           "node_role"
#define NVS_KEY_MASTER_MAC          "master_mac"
#define NVS_KEY_SLAVE_MAC           "slave_mac"
#define NVS_KEY_PWM_TRIM_OFF        "pwm_trim_off"
#define NVS_KEY_PWM_TRIM_ON         "pwm_trim_on"
#define NVS_KEY_FAILSAFE_TIMEOUT_MS "failsafe_timeout_ms"
#define NVS_KEY_DEBUG_LEVEL         "debug_level"

// Default values
#define NVS_DEFAULT_NODE_ROLE           2    // SLAVE
#define NVS_DEFAULT_PWM_TRIM_OFF        0    // µs trim adjustment (0 = no adjustment)
#define NVS_DEFAULT_PWM_TRIM_ON         0    // µs trim adjustment (0 = no adjustment)
#define NVS_DEFAULT_FAILSAFE_TIMEOUT_MS 2000 // ms
#define NVS_DEFAULT_DEBUG_LEVEL         4    // DEBUG (max verbosity for development)

bool nvm_init(void);
uint8_t nvm_read_u8(const char* key, uint8_t default_val);
uint16_t nvm_read_u16(const char* key, uint16_t default_val);
uint32_t nvm_read_u32(const char* key, uint32_t default_val);
bool nvm_read_blob(const char* key, uint8_t* out, size_t len, const uint8_t* default_val);
bool nvm_write_u8(const char* key, uint8_t value);
bool nvm_write_u16(const char* key, uint16_t value);
bool nvm_write_u32(const char* key, uint32_t value);
bool nvm_write_blob(const char* key, const uint8_t* data, size_t len);

#endif // CONFIG_NVM_H