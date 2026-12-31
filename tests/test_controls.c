#include "dc/dc_controls.h"
#include "dc_test.h"

#include <string.h>

int main(void)
{
    /* Footer cells sit over the real keys and knob.
     * Keys are at -67, -39.5, -12 and +15.5 mm and the knob at +58 mm from the
     * middle of the head; the lit screen is 154.58 mm wide, centered at -1.8 mm. */
    CHECK_NEAR(dc_control_cell(DC_CTL_MODE).center_px, 80, 1);
    CHECK_NEAR(dc_control_cell(DC_CTL_MATL).center_px, 262, 1);
    CHECK_NEAR(dc_control_cell(DC_CTL_SET).center_px, 444, 1);
    CHECK_NEAR(dc_control_cell(DC_CTL_MUTE).center_px, 627, 1);
    CHECK_NEAR(dc_control_cell(DC_CTL_KNOB).center_px, 908, 1);

    /* Cells are in order, on the screen, and never overlap. */
    int edge = 0;
    for (int c = 0; c < DC_CTL_COUNT; c++) {
        dc_cell_t cell = dc_control_cell((dc_control_t)c);
        int left = cell.center_px - cell.width_px / 2;
        int right = cell.center_px + cell.width_px / 2;
        CHECK(cell.width_px >= 150);
        CHECK(left >= edge);
        CHECK(right <= DC_SCREEN_W);
        edge = right;
    }

    for (int ctx = 0; ctx < DC_CTX_COUNT; ctx++) {
        dc_softkeys_t k = dc_softkeys((dc_context_t)ctx, false);
        /* A label exists exactly when the control does something. */
        CHECK_EQ(k.key[0] != NULL, dc_input_active((dc_context_t)ctx, DC_IN_MODE));
        CHECK_EQ(k.key[1] != NULL, dc_input_active((dc_context_t)ctx, DC_IN_MATL));
        CHECK_EQ(k.key[2] != NULL, dc_input_active((dc_context_t)ctx, DC_IN_SET));
        CHECK_EQ(k.key[3] != NULL, dc_input_active((dc_context_t)ctx, DC_IN_MUTE));
        CHECK_EQ(k.turn != NULL, dc_input_active((dc_context_t)ctx, DC_IN_TURN));
        CHECK_EQ(k.push != NULL, dc_input_active((dc_context_t)ctx, DC_IN_PUSH));
        /* Labels are short enough for their cells and never blank. */
        for (int i = 0; i < 4; i++) {
            if (!k.key[i]) continue;
            CHECK(strlen(k.key[i]) >= 3);
            CHECK(strlen(k.key[i]) <= 14);
        }
        /* The knob's cell is narrower: its two prompts must be short. */
        if (k.turn) CHECK(strlen(k.turn) <= 10);
        if (k.push) CHECK(strlen(k.push) <= 10);
        /* Except at start-up, there is always a way forward or out. */
        if (ctx != DC_CTX_BOOT && ctx != DC_CTX_RESET) { /* the way out of a reset is to let go */
            CHECK(k.key[0] || k.key[2] || k.push);
        }
    }

    /* The MUTE label says what pressing it will do. */
    CHECK(strcmp(dc_softkeys(DC_CTX_SPINDLE, false).key[3], "Mute") == 0);
    CHECK(strcmp(dc_softkeys(DC_CTX_SPINDLE, true).key[3], "Unmute") == 0);

    /* Turning the knob on the spindle screen does nothing: no accidental changes. */
    CHECK(!dc_input_active(DC_CTX_SPINDLE, DC_IN_TURN));
    CHECK(dc_input_active(DC_CTX_EDIT_TARGET, DC_IN_TURN));
    TEST_END();
}
