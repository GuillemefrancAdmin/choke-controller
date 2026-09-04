/**
 * @file config_nvm.cpp
 * @brief NVS Configuration Storage Implementation
 *
 * Implements NVS read/write accessors under "choke_config" namespace.
 * Auto-initializes defaults on first boot or corruption.
 */

#include "config_nvm.h"
#include "config.h"
#include "debug.h"
#include <Arduino.h>
#include <nvs.h>
#include <nvs_flash.h>

// ==========================================================================
// NVS Initialization
// ==========================================================================
bool nvm_init(void)
{
    esp_err_t err;

    // Initialize NVS flash partition
    err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES ||
        err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        // NVS partition needs erase
        LOGW("NVS: Partition needs erase, reinitializing...");
        err = nvs_flash_erase();
        if (err != ESP_OK) {
            LOGE("NVS: Failed to erase partition (%d)", err);
            return false;
        }
        err = nvs_flash_init();
    }
    if (err != ESP_OK) {
        LOGE("NVS: Init failed (%d)", err);
        return false;
    }

    LOGI("NVS initialized successfully");
    return true;
}

// ==========================================================================
// Internal: open NVS handle
// ==========================================================================
static nvs_handle_t open_nvs(void)
{
    nvs_handle_t handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK) {
        LOGE("NVS: Failed to open namespace '%s' (%d)", NVS_NAMESPACE, err);
        return 0;
    }
    return handle;
}

// ==========================================================================
// Read Functions (with defaults)
// ==========================================================================
uint8_t nvm_read_u8(const char* key, uint8_t default_val)
{
    nvs_handle_t h = open_nvs();
    if (!h) return default_val;

    uint8_t value;
    esp_err_t err = nvs_get_u8(h, key, &value);
    nvs_close(h);

    if (err != ESP_OK) {
        LOGD("NVS: '%s' not found, using default %d", key, default_val);
        return default_val;
    }
    return value;
}

uint16_t nvm_read_u16(const char* key, uint16_t default_val)
{
    nvs_handle_t h = open_nvs();
    if (!h) return default_val;

    uint16_t value;
    esp_err_t err = nvs_get_u16(h, key, &value);
    nvs_close(h);

    if (err != ESP_OK) {
        LOGD("NVS: '%s' not found, using default %u", key, default_val);
        return default_val;
    }
    return value;
}

uint32_t nvm_read_u32(const char* key, uint32_t default_val)
{
    nvs_handle_t h = open_nvs();
    if (!h) return default_val;

    uint32_t value;
    esp_err_t err = nvs_get_u32(h, key, &value);
    nvs_close(h);

    if (err != ESP_OK) {
        LOGD("NVS: '%s' not found, using default %lu", key, (unsigned long)default_val);
        return default_val;
    }
    return value;
}

bool nvm_read_blob(const char* key, uint8_t* out, size_t len, const uint8_t* default_val)
{
    nvs_handle_t h = open_nvs();
    if (!h) {
        memcpy(out, default_val, len);
        return false;
    }

    size_t read_len = len;
    esp_err_t err = nvs_get_blob(h, key, out, &read_len);
    nvs_close(h);

    if (err != ESP_OK) {
        LOGD("NVS: '%s' not found, using default", key);
        memcpy(out, default_val, len);
        return false;
    }
    return true;
}

// ==========================================================================
// Write Functions
// ==========================================================================
bool nvm_write_u8(const char* key, uint8_t value)
{
    nvs_handle_t h = open_nvs();
    if (!h) return false;

    esp_err_t err = nvs_set_u8(h, key, value);
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);

    if (err != ESP_OK) {
        LOGE("NVS: Write '%s' failed (%d)", key, err);
        return false;
    }
    LOGD("NVS: '%s' = %d", key, value);
    return true;
}

bool nvm_write_u16(const char* key, uint16_t value)
{
    nvs_handle_t h = open_nvs();
    if (!h) return false;

    esp_err_t err = nvs_set_u16(h, key, value);
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);

    if (err != ESP_OK) {
        LOGE("NVS: Write '%s' failed (%d)", key, err);
        return false;
    }
    LOGD("NVS: '%s' = %u", key, value);
    return true;
}

bool nvm_write_u32(const char* key, uint32_t value)
{
    nvs_handle_t h = open_nvs();
    if (!h) return false;

    esp_err_t err = nvs_set_u32(h, key, value);
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);

    if (err != ESP_OK) {
        LOGE("NVS: Write '%s' failed (%d)", key, err);
        return false;
    }
    LOGD("NVS: '%s' = %lu", key, (unsigned long)value);
    return true;
}

bool nvm_write_blob(const char* key, const uint8_t* data, size_t len)
{
    nvs_handle_t h = open_nvs();
    if (!h) return false;

    esp_err_t err = nvs_set_blob(h, key, data, len);
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);

    if (err != ESP_OK) {
        LOGE("NVS: Write blob '%s' failed (%d)", key, err);
        return false;
    }
    LOGD("NVS: '%s' blob (%d bytes)", key, len);
    return true;
}