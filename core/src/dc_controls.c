#include "dc/dc_controls.h"

#include <stddef.h>

/* ---- Housing geometry, in hundredths of a millimeter -----------------------
 * Taken from the housing's button panel and bezel. X is measured from the
 * middle of the head, + to the viewer's right. Change these if the housing
 * changes; test_controls checks the resulting pixel positions. */
#define LIT_CENTER_X   (-180)  /* middle of the screen's lit area              */
#define LIT_WIDTH      15458   /* lit area width: 154.58 mm for 1024 pixels    */
#define KEY_FIRST_X    (-6700) /* MODE key center                              */
#define KEY_PITCH      2750
#define KEY_WIDTH      2400
#define KNOB_X         5800

static int16_t px_from_x(int32_t x)
{
    int32_t n = (x - LIT_CENTER_X) * DC_SCREEN_W;
    n += n >= 0 ? LIT_WIDTH / 2 : -(LIT_WIDTH / 2);
    return (int16_t)(DC_SCREEN_W / 2 + n / LIT_WIDTH);
}

dc_cell_t dc_control_cell(dc_control_t c)
{
    dc_cell_t cell = { 0, 0 };
    if (c < DC_CTL_KNOB) {
        cell.center_px = px_from_x(KEY_FIRST_X + (int32_t)c * KEY_PITCH);
        cell.width_px = (int16_t)((int32_t)KEY_WIDTH * DC_SCREEN_W / LIT_WIDTH);
        if (cell.center_px - cell.width_px / 2 < 0) cell.width_px = (int16_t)(cell.center_px * 2);
    } else if (c == DC_CTL_KNOB) {
        cell.center_px = px_from_x(KNOB_X);
        cell.width_px = (int16_t)((DC_SCREEN_W - cell.center_px) * 2 - 4); /* out to the right edge */
    }
    return cell;
}

/* ---- What each control does, by situation --------------------------------- */

#define MUTE_KEY "\x01" /* replaced by Mute or Unmute */

static const dc_softkeys_t TABLE[DC_CTX_COUNT] = {
    [DC_CTX_BOOT]                = { { NULL, NULL, NULL, NULL }, NULL, NULL },
    [DC_CTX_RESET]               = { { NULL, NULL, NULL, NULL }, NULL, NULL },
    [DC_CTX_SETUP_WELCOME]       = { { NULL, NULL, NULL, NULL }, NULL, "start" },
    [DC_CTX_SETUP_CONTROLS]      = { { "Press", "Press", "Press", "Press" }, "turn", "push" },
    [DC_CTX_SETUP_CONTROLS_DONE] = { { "Back", NULL, NULL, NULL }, NULL, "next" },
    [DC_CTX_SETUP_WIFI]          = { { "Back", NULL, NULL, NULL }, "choose", "select" },
    [DC_CTX_WIFI_SEARCHING]      = { { "Back", NULL, NULL, NULL }, NULL, NULL },
    [DC_CTX_WIFI_NONE]           = { { "Back", NULL, "Search again", NULL }, NULL, NULL },
    [DC_CTX_WIFI_LIST]           = { { "Back", NULL, "Search again", NULL }, "choose", "select" },
    [DC_CTX_WIFI_PASS_EMPTY]     = { { "Back", "More keys", NULL, NULL }, "move", "type it" },
    [DC_CTX_WIFI_PASS_SHORT]     = { { "Back", "More keys", NULL, "Delete" }, "move", "type it" },
    [DC_CTX_WIFI_PASS]           = { { "Back", "More keys", "Connect", "Delete" }, "move", "type it" },
    [DC_CTX_WIFI_JOINING]        = { { "Cancel", NULL, NULL, NULL }, NULL, NULL },
    [DC_CTX_WIFI_FAILED]         = { { "Back", NULL, NULL, NULL }, NULL, "try again" },
    [DC_CTX_WIFI_REFUSED]        = { { "Back", NULL, NULL, NULL }, NULL, NULL },
    [DC_CTX_WIFI_JOINED]         = { { NULL, NULL, NULL, NULL }, NULL, "continue" },
    [DC_CTX_SETUP_PICKUP]        = { { "Back", NULL, "Skip for now", NULL }, "magnets", NULL },
    [DC_CTX_SETUP_PICKUP_REDO]   = { { "Cancel", NULL, "Forget pickup", NULL }, "magnets", NULL },
    [DC_CTX_SETUP_PICKUP_OK]     = { { "Back", NULL, NULL, NULL }, NULL, "next" },
    [DC_CTX_SETUP_DONE]          = { { "Back", NULL, NULL, NULL }, NULL, "finish" },
    [DC_CTX_SPINDLE]             = { { "Next screen", "Feed chart", "Target \xC2\xB7 Dia", MUTE_KEY }, NULL, "set target" },
    [DC_CTX_SPINDLE_LOST]        = { { "Next screen", "Feed chart", "Target \xC2\xB7 Dia", MUTE_KEY }, NULL, "dismiss" },
    [DC_CTX_SPINDLE_FOUND]       = { { "Not now", NULL, NULL, MUTE_KEY }, NULL, "set it up" },
    [DC_CTX_SPINDLE_PLAIN]       = { { "Next screen", NULL, "Target \xC2\xB7 Dia", MUTE_KEY }, NULL, "set target" },
    [DC_CTX_SPINDLE_PLAIN_LOST]  = { { "Next screen", NULL, "Target \xC2\xB7 Dia", MUTE_KEY }, NULL, "dismiss" },
    [DC_CTX_EDIT_TARGET]         = { { "Cancel", NULL, "Next: Dia", MUTE_KEY }, "change", "save" },
    [DC_CTX_EDIT_DIA]            = { { "Cancel", NULL, "Done", MUTE_KEY }, "change", "save" },
    [DC_CTX_FEEDS]               = { { "Next screen", NULL, "Show threads", MUTE_KEY }, "choose", NULL },
    [DC_CTX_THREADS]             = { { "Next screen", NULL, "Show feeds", MUTE_KEY }, "choose", NULL },
    [DC_CTX_SYSTEM]              = { { "Next screen", NULL, NULL, MUTE_KEY }, "choose", "select" },
};

dc_softkeys_t dc_softkeys(dc_context_t ctx, bool muted)
{
    dc_softkeys_t k = TABLE[ctx < DC_CTX_COUNT ? ctx : DC_CTX_BOOT];
    for (int i = 0; i < 4; i++) {
        if (k.key[i] && k.key[i][0] == MUTE_KEY[0]) k.key[i] = muted ? "Unmute" : "Mute";
    }
    return k;
}

bool dc_input_active(dc_context_t ctx, dc_input_t in)
{
    const dc_softkeys_t *k = &TABLE[ctx < DC_CTX_COUNT ? ctx : DC_CTX_BOOT];
    switch (in) {
    case DC_IN_MODE: return k->key[0] != NULL;
    case DC_IN_MATL: return k->key[1] != NULL;
    case DC_IN_SET:  return k->key[2] != NULL;
    case DC_IN_MUTE: return k->key[3] != NULL;
    case DC_IN_PUSH: return k->push != NULL;
    case DC_IN_TURN: return k->turn != NULL;
    }
    return false;
}
