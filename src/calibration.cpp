/**
 * @file calibration.cpp
 * @brief Per-unit servo trim held in NVS.
 */

#include "calibration.h"

#include "log.h"

#include <nvs.h>
#include <nvs_flash.h>

static const char* NVS_NAMESPACE   = "choke_config";
static const char* KEY_TRIM_OFF    = "pwm_trim_off";  // trim for the released position
static const char* KEY_TRIM_ON     = "pwm_trim_on";   // trim for the engaged position

bool calibration_init(void)
{
    esp_err_t err = nvs_flash_init();

    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        LOGW("NVS unusable, erasing partition");
        err = nvs_flash_erase();
        if (err == ESP_OK)
            err = nvs_flash_init();
    }

    if (err != ESP_OK) {
        LOGE("NVS init failed (%d)", (int)err);
        return false;
    }
    return true;
}

void calibration_load(int16_t* trim_released_us, int16_t* trim_engaged_us)
{
    *trim_released_us = 0;
    *trim_engaged_us  = 0;

    nvs_handle_t h;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &h) != ESP_OK) {
        LOGI("No stored calibration; using zero trim");
        return;
    }

    nvs_get_i16(h, KEY_TRIM_OFF, trim_released_us);
    nvs_get_i16(h, KEY_TRIM_ON, trim_engaged_us);
    nvs_close(h);
}

bool calibration_save(int16_t trim_released_us, int16_t trim_engaged_us)
{
    nvs_handle_t h;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h) != ESP_OK) {
        LOGE("NVS open for write failed");
        return false;
    }

    esp_err_t err = nvs_set_i16(h, KEY_TRIM_OFF, trim_released_us);
    if (err == ESP_OK)
        err = nvs_set_i16(h, KEY_TRIM_ON, trim_engaged_us);
    if (err == ESP_OK)
        err = nvs_commit(h);
    nvs_close(h);

    if (err != ESP_OK) {
        LOGE("Calibration save failed (%d)", (int)err);
        return false;
    }

    LOGI("Calibration saved: released %dus, engaged %dus",
         trim_released_us, trim_engaged_us);
    return true;
}
