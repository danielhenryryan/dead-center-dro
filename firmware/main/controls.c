#include "controls.h"

#include "dc/dc_panel.h"
#include "driver/gpio.h"
#include "driver/pulse_cnt.h"
#include "esp_check.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#include <stdatomic.h>

/* Every switch connects its pin to ground when closed. */
static const gpio_num_t KEY_PIN[] = {
    [DC_IN_MODE] = GPIO_NUM_28, [DC_IN_MATL] = GPIO_NUM_29, [DC_IN_SET] = GPIO_NUM_30,
    [DC_IN_MUTE] = GPIO_NUM_31, [DC_IN_PUSH] = GPIO_NUM_4,
};
#define KEY_COUNT (sizeof KEY_PIN / sizeof KEY_PIN[0])
#define KNOB_A GPIO_NUM_2
#define KNOB_B GPIO_NUM_3

/* Measured on the prototype's knob. Clockwise counts up. */
#define COUNTS_PER_DETENT 4

#define POLL_US 1000
#define QUEUE_LENGTH 32
#define KNOB_LIMIT 1000 /* the counter's own range; the driver carries on past it */

static const char *TAG = "controls";

static QueueHandle_t s_queue;
static pcnt_unit_handle_t s_knob;
static dc_keys_t s_keys;
static dc_detents_t s_detents;
static atomic_uchar s_held;

static uint8_t read_keys(void)
{
    unsigned down = 0;
    for (unsigned i = 0; i < KEY_COUNT; i++) {
        if (gpio_get_level(KEY_PIN[i]) == 0) down |= 1u << i;
    }
    return (uint8_t)down;
}

static void send(dc_input_t in, int detents, uint64_t at_us)
{
    const controls_event_t event = {.in = in, .detents = detents, .at_us = at_us};
    (void)xQueueSend(s_queue, &event, 0); /* full only if the screen has stopped: drop it */
}

static void poll(void *arg)
{
    (void)arg;
    const uint64_t now = (uint64_t)esp_timer_get_time();
    const uint8_t pressed = dc_keys_update(&s_keys, read_keys(), now);
    atomic_store(&s_held, s_keys.held);
    for (unsigned i = 0; i < KEY_COUNT; i++) {
        if (pressed & (1u << i)) send((dc_input_t)i, 0, now);
    }

    int count = 0;
    if (pcnt_unit_get_count(s_knob, &count) != ESP_OK) return;
    const int detents = dc_detents_update(&s_detents, count, COUNTS_PER_DETENT, now);
    if (detents != 0) send(DC_IN_TURN, detents, now);
}

static esp_err_t knob_start(void)
{
    const pcnt_unit_config_t unit = {
        .low_limit = -KNOB_LIMIT,
        .high_limit = KNOB_LIMIT,
        .flags.accum_count = true,
    };
    ESP_RETURN_ON_ERROR(pcnt_new_unit(&unit, &s_knob), TAG, "knob counter");
    const pcnt_glitch_filter_config_t filter = {.max_glitch_ns = 1000};
    ESP_RETURN_ON_ERROR(pcnt_unit_set_glitch_filter(s_knob, &filter), TAG, "knob filter");

    /* Count every edge of both contacts, up one way and down the other. */
    const pcnt_chan_config_t on_a = {.edge_gpio_num = KNOB_A, .level_gpio_num = KNOB_B};
    const pcnt_chan_config_t on_b = {.edge_gpio_num = KNOB_B, .level_gpio_num = KNOB_A};
    pcnt_channel_handle_t a, b;
    ESP_RETURN_ON_ERROR(pcnt_new_channel(s_knob, &on_a, &a), TAG, "knob A");
    ESP_RETURN_ON_ERROR(pcnt_new_channel(s_knob, &on_b, &b), TAG, "knob B");
    ESP_RETURN_ON_ERROR(pcnt_channel_set_edge_action(a, PCNT_CHANNEL_EDGE_ACTION_DECREASE,
                                                     PCNT_CHANNEL_EDGE_ACTION_INCREASE), TAG, "knob A edges");
    ESP_RETURN_ON_ERROR(pcnt_channel_set_level_action(a, PCNT_CHANNEL_LEVEL_ACTION_KEEP,
                                                      PCNT_CHANNEL_LEVEL_ACTION_INVERSE), TAG, "knob A levels");
    ESP_RETURN_ON_ERROR(pcnt_channel_set_edge_action(b, PCNT_CHANNEL_EDGE_ACTION_INCREASE,
                                                     PCNT_CHANNEL_EDGE_ACTION_DECREASE), TAG, "knob B edges");
    ESP_RETURN_ON_ERROR(pcnt_channel_set_level_action(b, PCNT_CHANNEL_LEVEL_ACTION_KEEP,
                                                      PCNT_CHANNEL_LEVEL_ACTION_INVERSE), TAG, "knob B levels");

    /* These two make the driver carry the count past the counter's range. */
    ESP_RETURN_ON_ERROR(pcnt_unit_add_watch_point(s_knob, KNOB_LIMIT), TAG, "knob upper limit");
    ESP_RETURN_ON_ERROR(pcnt_unit_add_watch_point(s_knob, -KNOB_LIMIT), TAG, "knob lower limit");
    ESP_RETURN_ON_ERROR(pcnt_unit_enable(s_knob), TAG, "knob enable");
    ESP_RETURN_ON_ERROR(pcnt_unit_clear_count(s_knob), TAG, "knob clear");
    return pcnt_unit_start(s_knob);
}

esp_err_t controls_start(void)
{
    gpio_config_t pins = {.mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE};
    pins.pin_bit_mask = (1ULL << KNOB_A) | (1ULL << KNOB_B);
    for (unsigned i = 0; i < KEY_COUNT; i++) pins.pin_bit_mask |= 1ULL << KEY_PIN[i];
    ESP_RETURN_ON_ERROR(gpio_config(&pins), TAG, "pins");

    s_queue = xQueueCreate(QUEUE_LENGTH, sizeof(controls_event_t));
    ESP_RETURN_ON_FALSE(s_queue != NULL, ESP_ERR_NO_MEM, TAG, "queue");
    ESP_RETURN_ON_ERROR(knob_start(), TAG, "knob");
    /* The counter's driver sets these pins up again, so ask for the pull-ups last. */
    ESP_RETURN_ON_ERROR(gpio_set_pull_mode(KNOB_A, GPIO_PULLUP_ONLY), TAG, "knob A pull-up");
    ESP_RETURN_ON_ERROR(gpio_set_pull_mode(KNOB_B, GPIO_PULLUP_ONLY), TAG, "knob B pull-up");

    esp_rom_delay_us(1000); /* let the pull-ups raise the wires before the first look */
    const uint64_t now = (uint64_t)esp_timer_get_time();
    int count = 0;
    ESP_RETURN_ON_ERROR(pcnt_unit_get_count(s_knob, &count), TAG, "knob count");
    dc_keys_init(&s_keys, read_keys(), now);
    dc_detents_init(&s_detents, count, now);
    atomic_store(&s_held, s_keys.held);

    const esp_timer_create_args_t timer = {.callback = poll, .name = "controls", .skip_unhandled_events = true};
    esp_timer_handle_t handle;
    ESP_RETURN_ON_ERROR(esp_timer_create(&timer, &handle), TAG, "timer");
    return esp_timer_start_periodic(handle, POLL_US);
}

uint8_t controls_held(void)
{
    return atomic_load(&s_held);
}

bool controls_next(controls_event_t *event)
{
    return xQueueReceive(s_queue, event, 0) == pdTRUE;
}
