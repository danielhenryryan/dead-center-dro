/* Dead Center firmware: bring-up step 2.
 *
 * Prints what the chip is and why it last reset, then starts the display and
 * shows a test picture. See firmware/README.md for the steps that follow. */
#include "bsp/esp-bsp.h"
#include "esp_app_desc.h"
#include "esp_chip_info.h"
#include "esp_log.h"
#include "esp_psram.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"

#include "test_screen.h"

static const char *TAG = "dead-center";

static const char *reset_reason_text(esp_reset_reason_t reason)
{
    switch (reason) {
    case ESP_RST_UNKNOWN:    return "unknown";
    case ESP_RST_POWERON:    return "power-on";
    case ESP_RST_EXT:        return "reset pin";
    case ESP_RST_SW:         return "software restart";
    case ESP_RST_PANIC:      return "crash";
    case ESP_RST_INT_WDT:    return "interrupt watchdog";
    case ESP_RST_TASK_WDT:   return "task watchdog";
    case ESP_RST_WDT:        return "other watchdog";
    case ESP_RST_DEEPSLEEP:  return "wake from deep sleep";
    case ESP_RST_BROWNOUT:   return "supply voltage dropped";
    case ESP_RST_SDIO:       return "SDIO";
    case ESP_RST_USB:        return "USB";
    case ESP_RST_JTAG:       return "JTAG";
    case ESP_RST_EFUSE:      return "eFuse error";
    case ESP_RST_PWR_GLITCH: return "power glitch";
    case ESP_RST_CPU_LOCKUP: return "processor lock-up";
    }
    return "not recognized";
}

/* Runs on LVGL's own task each time a frame has been drawn. */
static void frame_drawn(lv_event_t *event)
{
    xTaskNotifyGive((TaskHandle_t)lv_event_get_user_data(event));
}

void app_main(void)
{
    esp_chip_info_t chip;
    esp_chip_info(&chip);
    const esp_reset_reason_t reason = esp_reset_reason();

    ESP_LOGI(TAG, "Dead Center %s", esp_app_get_description()->version);
    /* The revision is major * 100 + minor: 302 is v3.2. */
    ESP_LOGI(TAG, "Chip: %s revision v%u.%u, %u cores", CONFIG_IDF_TARGET,
             chip.revision / 100U, chip.revision % 100U, (unsigned)chip.cores);
    ESP_LOGI(TAG, "Reset reason: %s (%d)", reset_reason_text(reason), (int)reason);
    ESP_LOGI(TAG, "External memory: %u MB", (unsigned)(esp_psram_get_size() / (1024U * 1024U)));

    lv_display_t *display = bsp_display_start();
    if (display == NULL) {
        ESP_LOGE(TAG, "The display did not start");
        return;
    }
    ESP_LOGI(TAG, "Display: %d x %d, LVGL %d.%d.%d",
             (int)lv_display_get_horizontal_resolution(display),
             (int)lv_display_get_vertical_resolution(display), lv_version_major(),
             lv_version_minor(), lv_version_patch());

    /* Only LVGL's task draws: this one's stack is too small for it. Light the
     * panel once the first frame is done, so no stray picture is seen. */
    if (!bsp_display_lock(-1)) {
        ESP_LOGE(TAG, "The display lock was not given");
        return;
    }
    test_screen_show();
    lv_display_add_event_cb(display, frame_drawn, LV_EVENT_REFR_READY, xTaskGetCurrentTaskHandle());
    bsp_display_unlock();

    const bool drawn = ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(2000)) != 0;

    /* This task ends when app_main returns, so nothing may notify it after. */
    if (!bsp_display_lock(-1)) {
        ESP_LOGE(TAG, "The display lock was not given");
        return;
    }
    lv_display_remove_event_cb_with_user_data(display, frame_drawn, xTaskGetCurrentTaskHandle());
    bsp_display_unlock();

    if (!drawn) {
        ESP_LOGE(TAG, "No frame was drawn within 2 seconds; the backlight stays off");
        return;
    }
    ESP_ERROR_CHECK(bsp_display_backlight_on());
    ESP_LOGI(TAG, "Test screen is up");
}
