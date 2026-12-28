/*
 * Custom ZMK 128x32 OLED status screen: Cyberpunk Glitch Animation
 */

#include <lvgl.h>
#include <zmk/display/status_screen.h>

extern const lv_img_dsc_t *const cyberpunk_frames[];
extern const uint8_t cyberpunk_frame_count;

/* Exact frame timing from Giphy OjEBSERNBiVhQvk5yr (in ms) */
static const uint16_t cyberpunk_delays_ms[] = {
    1000, 100, 900, 100, 1000, 100, 800, 200, 100, 1000
};

static uint8_t cur_frame = 0;

static void cyberpunk_anim_cb(lv_timer_t *timer) {
    lv_obj_t *img = (lv_obj_t *)timer->user_data;
    cur_frame = (cur_frame + 1) % cyberpunk_frame_count;
    lv_img_set_src(img, cyberpunk_frames[cur_frame]);
    lv_timer_set_period(timer, cyberpunk_delays_ms[cur_frame]);
}

lv_obj_t *zmk_display_status_screen(void) {
    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(screen, lv_color_black(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);

    lv_obj_t *img = lv_img_create(screen);
    lv_img_set_src(img, cyberpunk_frames[0]);
    lv_obj_align(img, LV_ALIGN_CENTER, 0, 0);

    lv_timer_create(cyberpunk_anim_cb, cyberpunk_delays_ms[0], img);

    return screen;
}
