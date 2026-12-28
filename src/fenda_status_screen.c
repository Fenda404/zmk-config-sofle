/*
 * Custom ZMK 128x32 OLED status screen: Fenda404 Cyberpunk Glitch Animation
 */

#include <lvgl.h>
#include <zmk/display/status_screen.h>

extern const lv_img_dsc_t *const fenda_frames[];
extern const uint8_t fenda_frame_count;

/* Crisp clean holds punctuated by rapid Cyberpunk glitch bursts (in ms) */
static const uint16_t fenda_delays_ms[] = {
    1100, 90, 90, 900, 80, 80, 1000, 90, 80, 800
};

static uint8_t cur_frame = 0;

static void fenda_anim_cb(lv_timer_t *timer) {
    lv_obj_t *img = (lv_obj_t *)timer->user_data;
    cur_frame = (cur_frame + 1) % fenda_frame_count;
    lv_img_set_src(img, fenda_frames[cur_frame]);
    lv_timer_set_period(timer, fenda_delays_ms[cur_frame]);
}

lv_obj_t *zmk_display_status_screen(void) {
    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(screen, lv_color_black(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);

    lv_obj_t *img = lv_img_create(screen);
    lv_img_set_src(img, fenda_frames[0]);
    lv_obj_align(img, LV_ALIGN_CENTER, 0, 0);

    lv_timer_create(fenda_anim_cb, fenda_delays_ms[0], img);

    return screen;
}
