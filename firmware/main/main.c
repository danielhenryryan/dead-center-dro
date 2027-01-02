/* Dead Center firmware: bring-up, with Wi-Fi.
 *
 * Runs the same core/ and ui/ as the simulator, on the board, with its keys and
 * knob, and keeps its settings in flash. There is no pickup yet. See
 * firmware/README.md for the steps that follow. */
#include <stdatomic.h>

#include "bsp/esp-bsp.h"
#include "esp_app_desc.h"
#include "esp_chip_info.h"
#include "esp_log.h"
#include "esp_psram.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"

#include "controls.h"
#include "dc_ui.h"
#include "storage.h"
#include "wifi.h"

#define FRAME_MS 16
#define DISPLAY_STACK_BYTES (16 * 1024)

static const char *TAG = "dead-center";

/* Only LVGL's task touches the app once it is running. */
static dc_app_t s_app;
static atomic_bool s_lit; /* the backlight has been turned on */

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

static uint64_t now_us(void)
{
    return (uint64_t)esp_timer_get_time();
}

/* Runs on LVGL's own task, as touches do. */
static void run_frame(lv_timer_t *timer)
{
    (void)timer;
    controls_event_t event;
    dc_app_keys_held(&s_app, controls_held(), now_us());
    while (controls_next(&event)) dc_app_input(&s_app, event.in, event.detents, event.at_us);
    wifi_frame(&s_app.wifi);
    /* No pickup is wired, so whether one is plugged in is unknown. */
    dc_app_tick(&s_app, now_us(), DC_PRESENT_UNKNOWN);
    dc_ui_update();
}

/* Runs on LVGL's own task each time a frame has been drawn. The first one lights
 * the panel, so no stray picture is seen. Done here because another task may
 * never get its turn while the screen is busy, which leaves the panel dark. */
static void frame_drawn(lv_event_t *event)
{
    (void)event;
    if (atomic_load(&s_lit)) return;
    const esp_err_t err = bsp_display_backlight_on();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "The backlight did not turn on: %s", esp_err_to_name(err));
        return; /* tried again after the next frame */
    }
    atomic_store(&s_lit, true);
    ESP_LOGI(TAG, "Screens are running");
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

    /* Before the display, so that MODE and MUTE held at power-on are seen. */
    ESP_ERROR_CHECK(controls_start());

    const dc_machine_t *machine = dc_machine_find(DC_MACHINE);
    if (machine == NULL) {
        ESP_LOGE(TAG, "There is no machine called %s in this build", DC_MACHINE);
        return;
    }
    ESP_LOGI(TAG, "Machine: %s", machine->name);

    /* The board package's own defaults, apart from two things. Its 8 KB stack
     * leaves too little to spare for our screens. And it flips touches both
     * ways, which on this panel puts every one in the opposite corner. */
    bsp_display_cfg_t config = {
        .lv_adapter_cfg = ESP_LV_ADAPTER_DEFAULT_CONFIG(),
        .rotation = ESP_LV_ADAPTER_ROTATE_180,
        .tear_avoid_mode = ESP_LV_ADAPTER_TEAR_AVOID_MODE_TRIPLE_PARTIAL,
        .touch_flags = {.swap_xy = 0, .mirror_x = 0, .mirror_y = 0},
    };
    config.lv_adapter_cfg.task_stack_size = DISPLAY_STACK_BYTES;
    lv_display_t *display = bsp_display_start_with_config(&config);
    if (display == NULL) {
        ESP_LOGE(TAG, "The display did not start");
        return;
    }
    ESP_LOGI(TAG, "Display: %d x %d, LVGL %d.%d.%d",
             (int)lv_display_get_horizontal_resolution(display),
             (int)lv_display_get_vertical_resolution(display), lv_version_major(),
             lv_version_minor(), lv_version_patch());

    const dc_store_t *store = storage_open();

    /* Only LVGL's task draws: this one's stack is too small for it. */
    if (!bsp_display_lock(-1)) {
        ESP_LOGE(TAG, "The display lock was not given");
        return;
    }
    dc_app_init(&s_app, machine, store, now_us());
    ESP_LOGI(TAG, "First-time setup: %s", s_app.settings.setup_done ? "done before" : "needed");
    dc_app_keys_held(&s_app, controls_held(), now_us());
    dc_ui_init(&s_app, now_us);
    lv_timer_create(run_frame, FRAME_MS, NULL);
    lv_display_add_event_cb(display, frame_drawn, LV_EVENT_REFR_READY, NULL);
    bsp_display_unlock();

    wifi_start(); /* after the screens, which never wait for it */

    vTaskDelay(pdMS_TO_TICKS(2000));
    if (!atomic_load(&s_lit)) ESP_LOGE(TAG, "The backlight is still off after 2 seconds");
}
