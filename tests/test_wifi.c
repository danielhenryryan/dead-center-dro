#include "dc/dc_wifi.h"
#include "dc_test.h"

#include <string.h>

static dc_wifi_t w;

static void every_password_character_can_be_typed(void)
{
    for (int c = 0x20; c <= 0x7E; c++) {
        int found = 0;
        for (int s = 0; s < DC_WIFI_KEY_SETS; s++)
            for (int k = 0; k < DC_WIFI_KEYS; k++) found += dc_wifi_key_char(s, k) == c;
        CHECK(found >= 1);
    }
    for (int s = 0; s < DC_WIFI_KEY_SETS; s++)
        for (int k = 0; k < DC_WIFI_KEYS; k++) CHECK(dc_wifi_key_char(s, k) != 0);
    CHECK_EQ(dc_wifi_key_char(0, DC_WIFI_KEYS), 0);
    CHECK_EQ(dc_wifi_key_char(-1, 0), 0);
    CHECK_EQ(dc_wifi_key_char(DC_WIFI_KEY_SETS, 0), 0);
}

static void the_list_is_tidied(void)
{
    static const dc_wifi_net_t nets[] = {
        { "Far", -85, DC_WIFI_PASSWORD }, { "Near", -40, DC_WIFI_PASSWORD }, { "", -30, DC_WIFI_OPEN },
        { "Far", -60, DC_WIFI_PASSWORD }, { "Mid", -62, DC_WIFI_OPEN }, { "Near", -90, DC_WIFI_PASSWORD },
    };
    memset(&w, 0, sizeof w);
    dc_wifi_found(&w, nets, 6); /* not asked for */
    CHECK_EQ(w.count, 0);
    dc_wifi_search(&w, 0);
    dc_wifi_found(&w, nets, 6);
    CHECK_EQ(w.count, 3); /* no hidden ones, no repeats, strongest first */
    CHECK(strcmp(w.net[0].name, "Near") == 0 && w.net[0].rssi == -40);
    CHECK(strcmp(w.net[1].name, "Far") == 0 && w.net[1].rssi == -60);
    CHECK(strcmp(w.net[2].name, "Mid") == 0);
    dc_wifi_pick(&w, 9);
    CHECK_EQ(w.pick, 2);
    dc_wifi_pick(&w, -9);
    CHECK_EQ(w.pick, 0);

    /* More than fit, weakest first: the strongest are the ones kept. */
    dc_wifi_net_t many[30];
    memset(many, 0, sizeof many);
    for (int i = 0; i < 30; i++) {
        many[i].name[0] = 'n';
        many[i].name[1] = (char)('A' + i);
        many[i].rssi = (int8_t)(-90 + i);
    }
    dc_wifi_search(&w, 0);
    dc_wifi_found(&w, many, 30);
    CHECK_EQ(w.count, DC_WIFI_NETS_MAX);
    CHECK_EQ(w.net[0].rssi, -61);
    CHECK_EQ(w.net[DC_WIFI_NETS_MAX - 1].rssi, -80);

    dc_wifi_search(&w, 0);
    dc_wifi_found(&w, NULL, 0);
    CHECK_EQ(w.search, DC_WIFI_SEARCH_FAILED);
    dc_wifi_pick(&w, 1);
    CHECK_EQ(w.pick, 0);
    dc_wifi_choose(&w); /* nothing there to choose */
    CHECK_EQ(w.target.name[0], 0);

    /* A name with no end to it is cut at the standard's limit. */
    dc_wifi_net_t bad;
    memset(&bad, 'x', sizeof bad);
    bad.rssi = -50;
    bad.security = DC_WIFI_OPEN;
    dc_wifi_search(&w, 0);
    dc_wifi_found(&w, &bad, 1);
    CHECK_EQ(strlen(w.net[0].name), DC_WIFI_NAME_MAX);
}

static void names_are_made_safe_to_show(void)
{
    char out[DC_WIFI_NAME_MAX + 1];
    dc_wifi_show_name(out, sizeof out, "%s%n shop");
    CHECK(strcmp(out, "%s%n shop") == 0); /* data, shown as it is */
    dc_wifi_show_name(out, sizeof out, "Caf\xC3\xA9\n\x01");
    CHECK(strcmp(out, "Caf???") == 0);
    dc_wifi_show_name(out, 4, "abcdef");
    CHECK(strcmp(out, "abc") == 0);
}

static void password_limits(void)
{
    static const dc_wifi_net_t nets[] = { { "A", -40, DC_WIFI_PASSWORD }, { "B", -50, DC_WIFI_PASSWORD } };
    memset(&w, 0, sizeof w);
    dc_wifi_search(&w, 0);
    dc_wifi_found(&w, nets, 2);
    dc_wifi_choose(&w);
    dc_wifi_delete(&w); /* nothing to delete */
    CHECK_EQ(w.pass_len, 0);
    for (int i = 0; i < 100; i++) dc_wifi_type(&w);
    CHECK_EQ(w.pass_len, DC_WIFI_PASS_MAX);
    CHECK_EQ(strlen(w.pass), DC_WIFI_PASS_MAX);
    dc_wifi_delete(&w);
    CHECK_EQ(strlen(w.pass), DC_WIFI_PASS_MAX - 1);

    /* The knob goes around both ends of the keys. */
    w.key = 0;
    dc_wifi_move_key(&w, -1);
    CHECK_EQ(w.key, DC_WIFI_KEYS - 1);
    dc_wifi_move_key(&w, 1 + 3 * DC_WIFI_KEYS);
    CHECK_EQ(w.key, 0);
    dc_wifi_move_key(&w, -3 * DC_WIFI_KEYS - 2);
    CHECK_EQ(w.key, DC_WIFI_KEYS - 2);

    /* One network's password is never offered to another. */
    dc_wifi_pick(&w, 1);
    dc_wifi_choose(&w);
    CHECK_EQ(w.pass_len, 0);
    for (size_t i = 0; i < sizeof w.pass; i++) CHECK_EQ(w.pass[i], 0);
}

static void no_answer_may_be_the_password(void)
{
    memset(&w, 0, sizeof w);
    w.target.security = DC_WIFI_PASSWORD;
    CHECK(!dc_wifi_check_password(&w));
    w.join = DC_WIFI_BAD_PASSWORD;
    CHECK(dc_wifi_check_password(&w));
    w.join = DC_WIFI_NO_ANSWER;
    CHECK(dc_wifi_check_password(&w));
    w.join = DC_WIFI_NOT_FOUND;
    CHECK(!dc_wifi_check_password(&w));
    w.join = DC_WIFI_NO_ANSWER;
    w.target.security = DC_WIFI_OPEN; /* it has no password to check */
    CHECK(!dc_wifi_check_password(&w));
}

static void joining_cannot_hang(void)
{
    memset(&w, 0, sizeof w);
    dc_wifi_start_join(&w, 1000);
    CHECK_EQ(dc_wifi_take_request(&w), DC_WIFI_REQ_JOIN);
    CHECK_EQ(dc_wifi_take_request(&w), DC_WIFI_REQ_NONE); /* given once */
    dc_wifi_tick(&w, 1000 + DC_WIFI_JOIN_LIMIT_US - 1);
    CHECK_EQ(w.join, DC_WIFI_JOINING);
    dc_wifi_tick(&w, 1000 + DC_WIFI_JOIN_LIMIT_US);
    CHECK_EQ(w.join, DC_WIFI_NO_ANSWER);
    CHECK_EQ(dc_wifi_take_request(&w), DC_WIFI_REQ_CANCEL);

    dc_wifi_status(&w, "Shop", true);
    CHECK(w.saved && w.connected);
    dc_wifi_status(&w, NULL, true); /* connected to nothing is not connected */
    CHECK(!w.saved && !w.connected);
}

int main(void)
{
    every_password_character_can_be_typed();
    the_list_is_tidied();
    names_are_made_safe_to_show();
    password_limits();
    no_answer_may_be_the_password();
    joining_cannot_hang();
    CHECK_EQ(dc_wifi_strength(-50), 3);
    CHECK_EQ(dc_wifi_strength(-70), 2);
    CHECK_EQ(dc_wifi_strength(-85), 1);
    TEST_END();
}
