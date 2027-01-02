#include "dc/dc_wifi.h"

#include <string.h>

/* Laid out like a computer keyboard. Between them the three sets hold every
 * character a Wi-Fi password may use; test_wifi checks that. */
static const char KEYS[DC_WIFI_KEY_SETS][DC_WIFI_KEYS + 1] = {
    "1234567890" "qwertyuiop" "asdfghjkl-" "zxcvbnm._ ",
    "1234567890" "QWERTYUIOP" "ASDFGHJKL-" "ZXCVBNM._ ",
    "1234567890" "!@#$%^&*()" "+=/\\|~`'\";" ":,?<>[]{} ",
};

char dc_wifi_key_char(int set, int key)
{
    if (set < 0 || set >= DC_WIFI_KEY_SETS || key < 0 || key >= DC_WIFI_KEYS) return 0;
    return KEYS[set][key];
}

int dc_wifi_strength(int rssi)
{
    return rssi >= -60 ? 3 : rssi >= -75 ? 2 : 1;
}

void dc_wifi_show_name(char *out, size_t cap, const char *name)
{
    size_t n = 0;
    if (!cap) return;
    for (; *name && n + 1 < cap; name++) {
        unsigned char c = (unsigned char)*name;
        if ((c & 0xC0u) == 0x80u) continue; /* the rest of a longer character */
        out[n++] = c >= 0x20 && c <= 0x7E ? (char)c : '?';
    }
    out[n] = 0;
}

static void copy_name(char *to, const char *from)
{
    size_t n = 0;
    while (n < DC_WIFI_NAME_MAX && from[n]) n++;
    memmove(to, from, n);
    memset(to + n, 0, DC_WIFI_NAME_MAX + 1 - n);
}

void dc_wifi_clear_password(dc_wifi_t *w)
{
    /* Through a volatile pointer, so the compiler cannot leave it out. */
    volatile char *p = w->pass;
    for (size_t i = 0; i < sizeof w->pass; i++) p[i] = 0;
    w->pass_len = 0;
}

/* ---- the platform's side --------------------------------------------- */

dc_wifi_request_t dc_wifi_take_request(dc_wifi_t *w)
{
    dc_wifi_request_t r = w->request;
    w->request = DC_WIFI_REQ_NONE;
    return r;
}

void dc_wifi_found(dc_wifi_t *w, const dc_wifi_net_t *nets, size_t count)
{
    if (w->search != DC_WIFI_SEARCHING) return;
    w->count = 0;
    w->pick = 0;
    if (!nets) {
        w->search = DC_WIFI_SEARCH_FAILED;
        return;
    }
    w->search = DC_WIFI_SEARCH_DONE;
    for (size_t i = 0; i < count; i++) {
        dc_wifi_net_t n = nets[i];
        copy_name(n.name, nets[i].name);
        if (!n.name[0]) continue; /* hidden: it has no name to show */

        /* One router often answers on several channels: keep its strongest. */
        int at = 0;
        while (at < w->count && strcmp(w->net[at].name, n.name) != 0) at++;
        if (at < w->count) {
            if (w->net[at].rssi >= n.rssi) continue;
        } else if (w->count < DC_WIFI_NETS_MAX) {
            w->count++;
        } else {
            at = DC_WIFI_NETS_MAX - 1; /* full: push out the weakest */
            if (w->net[at].rssi >= n.rssi) continue;
        }
        while (at > 0 && w->net[at - 1].rssi < n.rssi) {
            w->net[at] = w->net[at - 1];
            at--;
        }
        w->net[at] = n;
    }
}

void dc_wifi_join_ended(dc_wifi_t *w, dc_wifi_join_t how)
{
    if (w->join != DC_WIFI_JOINING || how == DC_WIFI_JOIN_NONE || how == DC_WIFI_JOINING) return;
    w->join = how;
    if (how == DC_WIFI_JOINED) {
        dc_wifi_clear_password(w);
        dc_wifi_status(w, w->target.name, true);
    }
}

void dc_wifi_status(dc_wifi_t *w, const char *saved_name, bool connected)
{
    w->saved = saved_name && saved_name[0];
    w->connected = w->saved && connected;
    copy_name(w->name, w->saved ? saved_name : "");
}

/* ---- the operator's side --------------------------------------------- */

void dc_wifi_search(dc_wifi_t *w, uint64_t now_us)
{
    w->search = DC_WIFI_SEARCHING;
    w->count = 0;
    w->pick = 0;
    w->since_us = now_us;
    w->request = DC_WIFI_REQ_SEARCH;
}

void dc_wifi_pick(dc_wifi_t *w, int detents)
{
    int i = (int)w->pick + detents;
    if (i > (int)w->count - 1) i = (int)w->count - 1;
    w->pick = (uint8_t)(i < 0 ? 0 : i);
}

void dc_wifi_choose(dc_wifi_t *w)
{
    if (w->pick >= w->count) return;
    if (strcmp(w->target.name, w->net[w->pick].name) != 0) {
        dc_wifi_clear_password(w);
        w->key_set = 0;
        w->key = DC_WIFI_KEY_COLS; /* the first letter */
    }
    w->target = w->net[w->pick];
    w->join = w->target.security == DC_WIFI_UNSUPPORTED ? DC_WIFI_CANNOT_JOIN : DC_WIFI_JOIN_NONE;
}

void dc_wifi_move_key(dc_wifi_t *w, int detents)
{
    int k = ((int)w->key + detents) % DC_WIFI_KEYS;
    w->key = (uint8_t)(k < 0 ? k + DC_WIFI_KEYS : k);
}

void dc_wifi_next_keys(dc_wifi_t *w)
{
    w->key_set = (uint8_t)((w->key_set + 1) % DC_WIFI_KEY_SETS);
}

void dc_wifi_type(dc_wifi_t *w)
{
    char c = dc_wifi_key_char(w->key_set, w->key);
    if (!c || w->pass_len >= DC_WIFI_PASS_MAX) return;
    w->pass[w->pass_len++] = c;
}

void dc_wifi_delete(dc_wifi_t *w)
{
    if (w->pass_len) w->pass[--w->pass_len] = 0;
}

void dc_wifi_start_join(dc_wifi_t *w, uint64_t now_us)
{
    w->join = DC_WIFI_JOINING;
    w->since_us = now_us;
    w->request = DC_WIFI_REQ_JOIN;
}

void dc_wifi_cancel_join(dc_wifi_t *w)
{
    w->join = DC_WIFI_JOIN_NONE;
    w->request = DC_WIFI_REQ_CANCEL;
}

void dc_wifi_forget(dc_wifi_t *w)
{
    dc_wifi_clear_password(w);
    dc_wifi_status(w, NULL, false);
    memset(&w->target, 0, sizeof w->target);
    w->join = DC_WIFI_JOIN_NONE;
    w->request = DC_WIFI_REQ_FORGET;
}

bool dc_wifi_check_password(const dc_wifi_t *w)
{
    return w->target.security == DC_WIFI_PASSWORD &&
           (w->join == DC_WIFI_BAD_PASSWORD || w->join == DC_WIFI_NO_ANSWER);
}

void dc_wifi_tick(dc_wifi_t *w, uint64_t now_us)
{
    if (w->search == DC_WIFI_SEARCHING && now_us - w->since_us >= DC_WIFI_SEARCH_LIMIT_US) {
        w->search = DC_WIFI_SEARCH_FAILED;
    }
    if (w->join == DC_WIFI_JOINING && now_us - w->since_us >= DC_WIFI_JOIN_LIMIT_US) {
        dc_wifi_cancel_join(w);
        w->join = DC_WIFI_NO_ANSWER;
    }
}
