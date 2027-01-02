/* Choosing a Wi-Fi network and typing its password on the unit.
 *
 * This holds what the screens show and what the operator has typed. It never
 * touches a radio: it leaves a request for the platform (search, join, cancel,
 * forget), which the platform takes, carries out and answers.
 *
 * Network names come from whoever is nearby, so they are untrusted: they are
 * only ever shown as data, with anything the fonts cannot draw replaced. The
 * password is kept in memory only until the network is joined or the operator
 * leaves, and is never part of the settings record. */
#ifndef DC_WIFI_H
#define DC_WIFI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DC_WIFI_NAME_MAX 32 /* bytes, by the Wi-Fi standard */
#define DC_WIFI_PASS_MIN 8
#define DC_WIFI_PASS_MAX 63
#define DC_WIFI_NETS_MAX 20

#define DC_WIFI_KEY_COLS 10
#define DC_WIFI_KEY_ROWS 4
#define DC_WIFI_KEYS     (DC_WIFI_KEY_COLS * DC_WIFI_KEY_ROWS)
#define DC_WIFI_KEY_SETS 3 /* small letters, capitals, symbols; digits are in all three */

#define DC_WIFI_SEARCH_LIMIT_US 20000000u /* no answer for this long counts as a failure */
#define DC_WIFI_JOIN_LIMIT_US   45000000u

typedef enum {
    DC_WIFI_OPEN = 0,
    DC_WIFI_PASSWORD,
    DC_WIFI_UNSUPPORTED, /* needs more than a password, or is too old to be safe */
} dc_wifi_security_t;

typedef struct {
    char name[DC_WIFI_NAME_MAX + 1]; /* as broadcast; not always readable text */
    int8_t rssi;                     /* signal strength, dBm */
    dc_wifi_security_t security;
} dc_wifi_net_t;

typedef enum { DC_WIFI_SEARCH_NONE = 0, DC_WIFI_SEARCHING, DC_WIFI_SEARCH_DONE, DC_WIFI_SEARCH_FAILED } dc_wifi_search_t;

typedef enum {
    DC_WIFI_JOIN_NONE = 0,
    DC_WIFI_JOINING,
    DC_WIFI_JOINED,
    /* Why it did not work. */
    DC_WIFI_BAD_PASSWORD,
    DC_WIFI_NOT_FOUND,
    DC_WIFI_NO_ADDRESS,  /* joined, but the router gave no address */
    DC_WIFI_NO_ANSWER,
    DC_WIFI_CANNOT_JOIN, /* the network is DC_WIFI_UNSUPPORTED */
} dc_wifi_join_t;

typedef enum {
    DC_WIFI_REQ_NONE = 0,
    DC_WIFI_REQ_SEARCH,
    DC_WIFI_REQ_JOIN,   /* `target` with `pass`. Keep it only if it works */
    DC_WIFI_REQ_CANCEL, /* stop trying; go back to the saved network, if any */
    DC_WIFI_REQ_FORGET, /* erase the saved network */
} dc_wifi_request_t;

typedef struct {
    /* What the platform says about the network in use. */
    bool saved;
    bool connected;
    char name[DC_WIFI_NAME_MAX + 1];

    dc_wifi_search_t search;
    dc_wifi_net_t net[DC_WIFI_NETS_MAX]; /* strongest first */
    uint8_t count;
    uint8_t pick;

    dc_wifi_net_t target;
    char pass[DC_WIFI_PASS_MAX + 1];
    uint8_t pass_len;
    uint8_t key_set;
    uint8_t key; /* the highlighted key */

    dc_wifi_join_t join;
    uint64_t since_us; /* when the search or the join began */
    dc_wifi_request_t request;
} dc_wifi_t;

/* ---- for the platform ---- */

/* What to do now, if anything. Each request is given once. */
dc_wifi_request_t dc_wifi_take_request(dc_wifi_t *w);
/* The search is over. `nets` in any order, with repeats; NULL if it failed. */
void dc_wifi_found(dc_wifi_t *w, const dc_wifi_net_t *nets, size_t count);
/* How joining ended. Ignored unless a join is under way. */
void dc_wifi_join_ended(dc_wifi_t *w, dc_wifi_join_t how);
/* The saved network, or NULL for none, and whether it is connected. */
void dc_wifi_status(dc_wifi_t *w, const char *saved_name, bool connected);

/* ---- for dc_app ---- */

void dc_wifi_search(dc_wifi_t *w, uint64_t now_us);
void dc_wifi_pick(dc_wifi_t *w, int detents);
/* Take the highlighted network. Keeps what was typed if it is the same one. */
void dc_wifi_choose(dc_wifi_t *w);
void dc_wifi_move_key(dc_wifi_t *w, int detents); /* goes around the ends */
void dc_wifi_next_keys(dc_wifi_t *w);
void dc_wifi_type(dc_wifi_t *w);
void dc_wifi_delete(dc_wifi_t *w);
void dc_wifi_start_join(dc_wifi_t *w, uint64_t now_us);
void dc_wifi_cancel_join(dc_wifi_t *w);
void dc_wifi_forget(dc_wifi_t *w);
void dc_wifi_clear_password(dc_wifi_t *w);
/* Whether a join that failed may be down to the password. Many routers only go
 * quiet when it is wrong, so no answer counts too. */
bool dc_wifi_check_password(const dc_wifi_t *w);
void dc_wifi_tick(dc_wifi_t *w, uint64_t now_us);

/* ---- for the screens ---- */

char dc_wifi_key_char(int set, int key); /* 0 if out of range */
/* 3 strong, 2 fair, 1 weak */
int dc_wifi_strength(int rssi);
/* A name fit to show: anything that is not plain text becomes a question mark. */
void dc_wifi_show_name(char *out, size_t cap, const char *name);

#ifdef __cplusplus
}
#endif
#endif
