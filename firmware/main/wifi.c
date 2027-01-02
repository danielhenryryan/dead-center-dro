/* The radio is the board's ESP32-C6. esp_wifi calls go to it over SDIO.
 *
 * Every esp_wifi call is made on the task here, since one can take seconds. The
 * app belongs to LVGL's task, so the two only pass messages. Nothing here may
 * log a network's name or its password.
 *
 * The saved network and its password are in the C6's own flash, put there by its
 * Wi-Fi driver. A new one is tried from memory and is saved only once it works. */
#include "wifi.h"

#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#define STACK_BYTES  (6 * 1024)
#define PRIORITY     2    /* below the display's task */
#define RECORDS_MAX  40   /* more than are shown, since one name can repeat */
#define TRIES        3
#define ADDRESS_MS   15000
#define LEAVE_MS     1000
#define RETRY_MIN_MS 5000
#define RETRY_MAX_MS 300000
#define RADIO_MS     30000 /* between tries at starting the radio */

static const char *TAG = "wifi";

typedef enum { MSG_REQUEST, MSG_SEARCHED, MSG_LEFT, MSG_ADDRESS, MSG_ADDRESS_LOST, MSG_JOINED_AP } msg_kind_t;

typedef struct {
    msg_kind_t kind;
    dc_wifi_request_t request;
    uint32_t id;
    int reason; /* MSG_LEFT; MSG_SEARCHED: 0 if it worked */
    dc_wifi_net_t target;
    char pass[DC_WIFI_PASS_MAX + 1];
} msg_t;

typedef enum { ANSWER_FOUND, ANSWER_JOIN, ANSWER_STATUS } answer_kind_t;

typedef struct {
    answer_kind_t kind;
    uint32_t id; /* of the request it answers */
    dc_wifi_net_t *nets; /* ANSWER_FOUND: freed by whoever takes it; NULL if the search failed */
    size_t count;
    dc_wifi_join_t join;
    bool saved, connected;
    char name[DC_WIFI_NAME_MAX + 1];
} answer_t;

static QueueHandle_t s_msgs, s_answers;
/* Erasing must not be lost, even if it is asked for before the radio is up. */
static atomic_bool s_forget;

/* The rest belongs to the Wi-Fi task. */
static wifi_config_t s_saved;
static bool s_have_saved, s_connected, s_searching;
static bool s_joining, s_associated, s_refused; /* s_refused: a try said the password was wrong */
static wifi_config_t s_trying;
static uint32_t s_join_id, s_search_id;
static int s_tries;
static int64_t s_address_by, s_retry_at; /* ms; 0 for none */
static uint32_t s_retry_ms = RETRY_MIN_MS;

static int64_t now_ms(void)
{
    return esp_timer_get_time() / 1000;
}

static bool worked(esp_err_t err, const char *what)
{
    if (err != ESP_OK) ESP_LOGE(TAG, "%s: %s", what, esp_err_to_name(err));
    return err == ESP_OK;
}

/* ---- answers ------------------------------------------------------------ */

static void answer(const answer_t *a)
{
    if (xQueueSend(s_answers, a, pdMS_TO_TICKS(1000)) != pdTRUE) {
        ESP_LOGE(TAG, "An answer was lost");
        free(a->nets);
    }
}

static void say_status(void)
{
    answer_t a = {.kind = ANSWER_STATUS, .saved = s_have_saved, .connected = s_connected};
    memcpy(a.name, s_saved.sta.ssid, DC_WIFI_NAME_MAX); /* the driver's has no end mark at full length */
    answer(&a);
}

static void say_join(dc_wifi_join_t how)
{
    const answer_t a = {.kind = ANSWER_JOIN, .id = s_join_id, .join = how};
    answer(&a);
}

/* ---- joining ------------------------------------------------------------ */

static bool set_config(wifi_config_t *config, wifi_storage_t where)
{
    return worked(esp_wifi_set_storage(where), "Storage not chosen") &&
           worked(esp_wifi_set_config(WIFI_IF_STA, config), "Network not set");
}

/* Leave the network in use, and wait until that has happened. */
static void leave(void)
{
    s_connected = s_associated = false;
    s_address_by = s_retry_at = 0;
    if (esp_wifi_disconnect() != ESP_OK) return;
    const int64_t until = now_ms() + LEAVE_MS;
    wifi_ap_record_t ap;
    while (now_ms() < until && esp_wifi_sta_get_ap_info(&ap) == ESP_OK) vTaskDelay(pdMS_TO_TICKS(50));
}

static void use_saved(void)
{
    s_joining = false;
    memset(&s_trying, 0, sizeof s_trying);
    leave();
    set_config(&s_saved, WIFI_STORAGE_RAM); /* all zeros when there is none */
    s_retry_ms = RETRY_MIN_MS;
    if (s_have_saved) s_retry_at = now_ms();
    say_status();
}

static void join_failed(dc_wifi_join_t how)
{
    ESP_LOGW(TAG, "Joining did not work (%d)", (int)how);
    say_join(how);
    use_saved();
}

static void start_join(const msg_t *m)
{
    s_join_id = m->id;
    memset(&s_trying, 0, sizeof s_trying);
    memcpy(s_trying.sta.ssid, m->target.name, strnlen(m->target.name, sizeof s_trying.sta.ssid));
    s_trying.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;
    s_trying.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
    s_trying.sta.pmf_cfg.capable = true;
    if (m->target.security == DC_WIFI_OPEN) {
        s_trying.sta.threshold.authmode = WIFI_AUTH_OPEN;
    } else {
        /* Never joins an open or older network that has taken the same name. */
        s_trying.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
        s_trying.sta.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;
        memcpy(s_trying.sta.password, m->pass, strnlen(m->pass, sizeof m->pass));
    }
    leave();
    say_status();
    s_joining = true;
    s_refused = false;
    s_tries = 1;
    ESP_LOGI(TAG, "Joining a network");
    if (!set_config(&s_trying, WIFI_STORAGE_RAM) || !worked(esp_wifi_connect(), "Not started")) {
        join_failed(DC_WIFI_NO_ANSWER);
    }
}

static void joined(void)
{
    s_connected = true;
    s_address_by = s_retry_at = 0;
    s_retry_ms = RETRY_MIN_MS;
    ESP_LOGI(TAG, "Connected");
    if (s_joining) {
        s_joining = false;
        s_saved = s_trying;
        s_have_saved = true;
        memset(&s_trying, 0, sizeof s_trying);
        /* It works, so now it may replace the one that was saved. */
        if (!set_config(&s_saved, WIFI_STORAGE_FLASH)) ESP_LOGE(TAG, "The network was not saved");
        say_join(DC_WIFI_JOINED);
    }
    say_status();
}

static dc_wifi_join_t why(int reason)
{
    switch (reason) {
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_MIC_FAILURE:
    case WIFI_REASON_AUTH_FAIL:
        return DC_WIFI_BAD_PASSWORD;
    case WIFI_REASON_NO_AP_FOUND:
    case WIFI_REASON_NO_AP_FOUND_IN_RSSI_THRESHOLD:
        return DC_WIFI_NOT_FOUND;
    case WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY:
    case WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD:
        return DC_WIFI_CANNOT_JOIN;
    default:
        return DC_WIFI_NO_ANSWER;
    }
}

static void left(int reason)
{
    const bool was_connected = s_connected;
    s_connected = s_associated = false;
    s_address_by = 0;
    if (reason == WIFI_REASON_ASSOC_LEAVE && !was_connected) return; /* leave() did it */
    ESP_LOGW(TAG, "Not connected, reason %d", reason);
    if (s_joining) {
        /* A router may say so on one try and only go quiet on the next. */
        if (why(reason) == DC_WIFI_BAD_PASSWORD) s_refused = true;
        if (s_tries < TRIES && esp_wifi_connect() == ESP_OK) s_tries++;
        else join_failed(s_refused ? DC_WIFI_BAD_PASSWORD : why(reason));
        return;
    }
    if (was_connected) say_status();
    if (s_have_saved) {
        s_retry_at = now_ms() + s_retry_ms;
        s_retry_ms = s_retry_ms * 2 > RETRY_MAX_MS ? RETRY_MAX_MS : s_retry_ms * 2;
    }
}

/* ---- searching ---------------------------------------------------------- */

static dc_wifi_security_t security(wifi_auth_mode_t mode)
{
    switch (mode) {
    case WIFI_AUTH_OPEN:
        return DC_WIFI_OPEN;
    case WIFI_AUTH_WPA2_PSK:
    case WIFI_AUTH_WPA_WPA2_PSK:
    case WIFI_AUTH_WPA3_PSK:
    case WIFI_AUTH_WPA2_WPA3_PSK:
        return DC_WIFI_PASSWORD;
    default:
        return DC_WIFI_UNSUPPORTED;
    }
}

static void searched(bool ok)
{
    if (!s_searching) return;
    s_searching = false;
    answer_t a = {.kind = ANSWER_FOUND, .id = s_search_id};
    uint16_t count = RECORDS_MAX;
    wifi_ap_record_t *records = calloc(RECORDS_MAX, sizeof *records);
    a.nets = calloc(RECORDS_MAX, sizeof *a.nets);
    if (ok && records && a.nets &&
        worked(esp_wifi_scan_get_ap_records(&count, records), "Search not read")) {
        for (int i = 0; i < count && i < RECORDS_MAX; i++) {
            dc_wifi_net_t *n = &a.nets[a.count++];
            memcpy(n->name, records[i].ssid, DC_WIFI_NAME_MAX);
            n->rssi = records[i].rssi;
            n->security = security(records[i].authmode);
        }
        ESP_LOGI(TAG, "Search found %u", (unsigned)a.count);
    } else {
        free(a.nets);
        a.nets = NULL;
    }
    free(records);
    answer(&a);
    if (s_have_saved && !s_connected && !s_joining) s_retry_at = now_ms() + RETRY_MAX_MS / 10;
}

static void start_search(uint32_t id)
{
    s_search_id = id;
    if (s_searching) return; /* the one under way will answer */
    /* The radio cannot search while it is trying to connect. */
    if (!s_connected) leave();
    s_searching = true;
    const wifi_scan_config_t all = {0};
    if (!worked(esp_wifi_scan_start(&all, false), "Search not started")) searched(false);
}

/* ---- the task ----------------------------------------------------------- */

static void forget(void)
{
    wifi_config_t none = {0}, kept;
    s_joining = false;
    leave();
    if (!set_config(&none, WIFI_STORAGE_FLASH) || esp_wifi_get_config(WIFI_IF_STA, &kept) != ESP_OK ||
        kept.sta.ssid[0] || kept.sta.password[0]) {
        ESP_LOGE(TAG, "The network was not erased");
        say_status(); /* still saved, and the screen says so */
        return;
    }
    memset(&s_saved, 0, sizeof s_saved);
    s_have_saved = false;
    ESP_LOGI(TAG, "No network is saved");
    say_status();
}

static void on_event(void *ctx, esp_event_base_t base, int32_t event, void *data)
{
    (void)ctx;
    msg_t m = {0};
    if (base == IP_EVENT && event == IP_EVENT_STA_GOT_IP) {
        m.kind = MSG_ADDRESS;
    } else if (base == IP_EVENT && event == IP_EVENT_STA_LOST_IP) {
        m.kind = MSG_ADDRESS_LOST;
    } else if (base == WIFI_EVENT && event == WIFI_EVENT_STA_CONNECTED) {
        m.kind = MSG_JOINED_AP;
    } else if (base == WIFI_EVENT && event == WIFI_EVENT_STA_DISCONNECTED) {
        m.kind = MSG_LEFT;
        m.reason = ((const wifi_event_sta_disconnected_t *)data)->reason;
    } else if (base == WIFI_EVENT && event == WIFI_EVENT_SCAN_DONE) {
        m.kind = MSG_SEARCHED;
        m.reason = (int)((const wifi_event_sta_scan_done_t *)data)->status;
    } else {
        return;
    }
    if (xQueueSend(s_msgs, &m, pdMS_TO_TICKS(1000)) != pdTRUE) ESP_LOGE(TAG, "An event was lost");
}

static bool radio_up(void)
{
    static bool ready;
    const wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    if (!ready && !worked(esp_wifi_init(&config), "The radio did not start")) return false;
    ready = true;
    if (!worked(esp_wifi_set_mode(WIFI_MODE_STA), "Mode not set") ||
        !worked(esp_wifi_start(), "Radio not started") ||
        !worked(esp_wifi_get_config(WIFI_IF_STA, &s_saved), "Saved network not read")) {
        return false;
    }
    s_have_saved = s_saved.sta.ssid[0] != 0;
    return true;
}

static void handle(const msg_t *m)
{
    switch (m->kind) {
    case MSG_REQUEST:
        if (m->request == DC_WIFI_REQ_SEARCH) start_search(m->id);
        else if (m->request == DC_WIFI_REQ_JOIN) start_join(m);
        else if (m->request == DC_WIFI_REQ_CANCEL) use_saved();
        break;
    case MSG_SEARCHED: searched(m->reason == 0); break;
    case MSG_JOINED_AP:
        s_associated = true;
        s_address_by = now_ms() + ADDRESS_MS;
        break;
    case MSG_ADDRESS:
        if (s_associated) joined();
        break;
    case MSG_ADDRESS_LOST:
        s_connected = false;
        say_status();
        break;
    case MSG_LEFT: left(m->reason); break;
    }
}

static void run(void *arg)
{
    (void)arg;
    msg_t m;
    while (!radio_up()) vTaskDelay(pdMS_TO_TICKS(RADIO_MS));
    ESP_LOGI(TAG, "Radio is up. Saved network: %s", s_have_saved ? "yes" : "none");
    if (s_have_saved) s_retry_at = now_ms();
    say_status();

    for (;;) {
        if (atomic_exchange(&s_forget, false)) forget();
        if (xQueueReceive(s_msgs, &m, pdMS_TO_TICKS(250)) == pdTRUE) {
            handle(&m);
            memset(&m, 0, sizeof m);
        }
        const int64_t now = now_ms();
        if (s_address_by && now >= s_address_by) {
            s_address_by = 0;
            if (s_joining) join_failed(DC_WIFI_NO_ADDRESS);
        }
        if (s_retry_at && now >= s_retry_at && !s_searching && !s_joining) {
            s_retry_at = 0;
            if (!worked(esp_wifi_connect(), "Not started")) s_retry_at = now + RETRY_MAX_MS / 10;
        }
    }
}

void wifi_start(void)
{
    /* This part of the library prints the network's name when it reads it back. */
    esp_log_level_set("rpc_utils", ESP_LOG_NONE);

    s_msgs = xQueueCreate(12, sizeof(msg_t));
    s_answers = xQueueCreate(8, sizeof(answer_t));
    if (!s_msgs || !s_answers || !worked(esp_netif_init(), "Network not started")) return;
    const esp_err_t err = esp_event_loop_create_default();
    if (err != ESP_ERR_INVALID_STATE && !worked(err, "Events not started")) return; /* that one: already there */
    if (!esp_netif_create_default_wifi_sta() ||
        !worked(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL), "No Wi-Fi events") ||
        !worked(esp_event_handler_register(IP_EVENT, ESP_EVENT_ANY_ID, on_event, NULL), "No address events")) {
        return;
    }
    if (xTaskCreate(run, "wifi", STACK_BYTES, NULL, PRIORITY, NULL) != pdPASS) ESP_LOGE(TAG, "No task");
}

void wifi_frame(dc_wifi_t *w)
{
    static uint32_t id;
    if (!s_msgs || !s_answers) return;

    msg_t m = {.kind = MSG_REQUEST, .request = dc_wifi_take_request(w)};
    if (m.request == DC_WIFI_REQ_FORGET) {
        atomic_store(&s_forget, true);
    } else if (m.request != DC_WIFI_REQ_NONE) {
        m.id = ++id; /* answers to anything older are dropped */
        if (m.request == DC_WIFI_REQ_JOIN) {
            m.target = w->target;
            memcpy(m.pass, w->pass, sizeof m.pass);
        }
        /* If there is no room, dc_wifi gives up on the answer by itself. */
        if (xQueueSend(s_msgs, &m, 0) != pdTRUE) ESP_LOGE(TAG, "A request was lost");
        memset(&m, 0, sizeof m);
    }

    answer_t a;
    while (xQueueReceive(s_answers, &a, 0) == pdTRUE) {
        if (a.kind == ANSWER_STATUS) dc_wifi_status(w, a.saved ? a.name : NULL, a.connected);
        else if (a.id != id) ESP_LOGI(TAG, "A late answer was dropped");
        else if (a.kind == ANSWER_JOIN) dc_wifi_join_ended(w, a.join);
        else dc_wifi_found(w, a.nets, a.count);
        free(a.nets);
    }
}
