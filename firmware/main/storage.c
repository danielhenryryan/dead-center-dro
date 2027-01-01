#include "storage.h"

#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"

#define NAMESPACE "dead-center"
#define KEY       "settings"

static const char *TAG = "storage";

static size_t load(void *ctx, uint8_t *buf, size_t cap)
{
    (void)ctx;
    nvs_handle_t nvs;
    size_t len = cap;
    esp_err_t err = nvs_open(NAMESPACE, NVS_READONLY, &nvs);
    if (err == ESP_OK) {
        err = nvs_get_blob(nvs, KEY, buf, &len); /* refuses one longer than cap */
        nvs_close(nvs);
    }
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGI(TAG, "Nothing saved yet");
        return 0;
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Settings not read: %s", esp_err_to_name(err));
        return 0;
    }
    return len;
}

static bool save(void *ctx, const uint8_t *buf, size_t len)
{
    (void)ctx;
    nvs_handle_t nvs;
    esp_err_t err = nvs_open(NAMESPACE, NVS_READWRITE, &nvs);
    if (err == ESP_OK) {
        err = nvs_set_blob(nvs, KEY, buf, len); /* writes nothing if unchanged */
        if (err == ESP_OK) err = nvs_commit(nvs);
        nvs_close(nvs);
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Settings not saved: %s", esp_err_to_name(err));
        return false;
    }
    ESP_LOGI(TAG, "Settings saved");
    return true;
}

const dc_store_t *storage_open(void)
{
    static const dc_store_t store = {.ctx = NULL, .load = load, .save = save};

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        /* Nothing can be saved in a layout this build cannot use. */
        ESP_LOGW(TAG, "Storage is not usable as it is (%s): erasing it", esp_err_to_name(err));
        err = nvs_flash_erase();
        if (err == ESP_OK) err = nvs_flash_init();
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Storage did not open: %s. Nothing will be saved", esp_err_to_name(err));
        return NULL;
    }
    return &store;
}
