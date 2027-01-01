/* A plain picture that shows whether the panel is set up right: a border on
 * the outermost pixels, each corner named, the color order, and a count that
 * moves. It goes away when the real screens arrive in step 3. */
#include "test_screen.h"

#include "lvgl.h"

static lv_obj_t *s_count;

static lv_obj_t *label(const char *text, const lv_font_t *font, lv_align_t align, int x, int y)
{
    lv_obj_t *l = lv_label_create(lv_screen_active());
    lv_label_set_text(l, text);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_white(), 0);
    lv_obj_align(l, align, x, y);
    return l;
}

static void count_up(lv_timer_t *timer)
{
    (void)timer;
    static unsigned seconds;
    lv_label_set_text_fmt(s_count, "%u seconds", ++seconds);
}

void test_screen_show(void)
{
    lv_obj_t *screen = lv_screen_active();
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(screen, lv_color_white(), 0);
    lv_obj_set_style_border_width(screen, 2, 0);

    label("TOP LEFT", &lv_font_montserrat_28, LV_ALIGN_TOP_LEFT, 12, 10);
    label("TOP RIGHT", &lv_font_montserrat_28, LV_ALIGN_TOP_RIGHT, -12, 10);
    label("BOTTOM LEFT", &lv_font_montserrat_28, LV_ALIGN_BOTTOM_LEFT, 12, -10);
    label("BOTTOM RIGHT", &lv_font_montserrat_28, LV_ALIGN_BOTTOM_RIGHT, -12, -10);
    label("Dead Center: screen test", &lv_font_montserrat_40, LV_ALIGN_CENTER, 0, -130);

    static const struct {
        const char *name;
        uint32_t color;
    } bars[] = {{"RED", 0xFF0000}, {"GREEN", 0x00FF00}, {"BLUE", 0x0000FF}, {"GRAY", 0x808080}};
    for (int i = 0; i < 4; i++) {
        const int x = -300 + 200 * i;
        lv_obj_t *bar = lv_obj_create(screen);
        lv_obj_remove_style_all(bar);
        lv_obj_set_size(bar, 180, 90);
        lv_obj_set_style_bg_color(bar, lv_color_hex(bars[i].color), 0);
        lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
        lv_obj_align(bar, LV_ALIGN_CENTER, x, 0);
        label(bars[i].name, &lv_font_montserrat_28, LV_ALIGN_CENTER, x, 70);
    }

    s_count = label("0 seconds", &lv_font_montserrat_40, LV_ALIGN_CENTER, 0, 150);
    lv_timer_create(count_up, 1000, NULL);
}
