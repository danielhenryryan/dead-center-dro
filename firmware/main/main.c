/* Dead Center firmware: bring-up step 1.
 *
 * Prints what the chip is and why it last reset, and does nothing else. No pin
 * is touched. See firmware/README.md for the steps that follow. */
#include "esp_app_desc.h"
#include "esp_chip_info.h"
#include "esp_log.h"
#include "esp_system.h"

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
}
