/*
 * Custom ZMK 128x32 OLED status screen: Fenda404 Cyberpunk HUD Dashboard
 * Top row (y=0..15):  Animated Cyberpunk Glitch "Fenda404" (88x16) + USB/BT status
 * Bottom row (y=17..31): Active Layer [DEF/LOW/RAI/ADJ] + Live WPM + Battery %
 */

#include <stdio.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <lvgl.h>

#include <zmk/display/status_screen.h>
#include <zmk/keymap.h>
#include <zmk/battery.h>
#include <zmk/usb.h>
#include <zmk/ble.h>
#include <zmk/endpoints.h>
#include <zmk/wpm.h>

extern const lv_img_dsc_t *const hud_banners[];
extern const uint8_t hud_banner_count;

/* Calm clean holds punctuated by rapid Cyberpunk glitch bursts (ms) */
static const uint16_t hud_delays_ms[] = { 1400, 90, 90, 1200, 80, 90 };

struct cyberhud_ui {
    lv_obj_t *banner_img;
    lv_obj_t *conn_lbl;
    lv_obj_t *layer_lbl;
    lv_obj_t *wpm_lbl;
    lv_obj_t *bat_lbl;

    uint8_t cur_frame;
    int64_t next_frame_ms;

    char last_conn[12];
    char last_layer[12];
    char last_wpm[10];
    char last_bat[10];
};

static struct cyberhud_ui hud;

static void update_text_if_changed(lv_obj_t *lbl, char *cache, size_t cache_sz, const char *val) {
    if (strncmp(cache, val, cache_sz) != 0) {
        strncpy(cache, val, cache_sz - 1);
        cache[cache_sz - 1] = '\0';
        lv_label_set_text(lbl, cache);
    }
}

static void cyberhud_tick_cb(lv_timer_t *timer) {
    ARG_UNUSED(timer);
    int64_t now = k_uptime_get();

    /* 1. Animate Fenda404 Cyberpunk Glitch header */
    if (now >= hud.next_frame_ms) {
        hud.cur_frame = (hud.cur_frame + 1) % hud_banner_count;
        lv_img_set_src(hud.banner_img, hud_banners[hud.cur_frame]);
        hud.next_frame_ms = now + hud_delays_ms[hud.cur_frame];
    }

    /* 2. Connection status (USB or BT1..BT5 + state) */
    char conn_buf[12] = "";
    struct zmk_endpoint_instance ep = zmk_endpoints_selected();
    if (ep.transport == ZMK_TRANSPORT_USB) {
        snprintf(conn_buf, sizeof(conn_buf), "USB");
    } else {
        int prof = ep.ble.profile_index + 1;
        if (zmk_ble_active_profile_is_connected()) {
            snprintf(conn_buf, sizeof(conn_buf), "BT%d*", prof);
        } else if (zmk_ble_active_profile_is_open()) {
            snprintf(conn_buf, sizeof(conn_buf), "BT%d?", prof);
        } else {
            snprintf(conn_buf, sizeof(conn_buf), "BT%dx", prof);
        }
    }
    update_text_if_changed(hud.conn_lbl, hud.last_conn, sizeof(hud.last_conn), conn_buf);

    /* 3. Active Layer */
    char layer_buf[12] = "";
    zmk_keymap_layer_index_t lidx = zmk_keymap_highest_layer_active();
    const char *lname = zmk_keymap_layer_name(zmk_keymap_layer_index_to_id(lidx));
    if (lname != NULL && lname[0] != '\0') {
        if (strcmp(lname, "default") == 0) {
            snprintf(layer_buf, sizeof(layer_buf), "[DEF]");
        } else if (strcmp(lname, "lower") == 0) {
            snprintf(layer_buf, sizeof(layer_buf), "[LOW]");
        } else if (strcmp(lname, "raise") == 0) {
            snprintf(layer_buf, sizeof(layer_buf), "[RAI]");
        } else if (strcmp(lname, "adjust") == 0) {
            snprintf(layer_buf, sizeof(layer_buf), "[ADJ]");
        } else {
            snprintf(layer_buf, sizeof(layer_buf), "[%.3s]", lname);
        }
    } else {
        snprintf(layer_buf, sizeof(layer_buf), "[L%u]", (unsigned)lidx);
    }
    update_text_if_changed(hud.layer_lbl, hud.last_layer, sizeof(hud.last_layer), layer_buf);

    /* 4. Live WPM */
    char wpm_buf[10] = "";
    uint8_t wpm = zmk_wpm_get_state();
    snprintf(wpm_buf, sizeof(wpm_buf), "%uW", (unsigned)wpm);
    update_text_if_changed(hud.wpm_lbl, hud.last_wpm, sizeof(hud.last_wpm), wpm_buf);

    /* 5. Battery % (+ when charging over USB) */
    char bat_buf[10] = "";
    uint8_t soc = zmk_battery_state_of_charge();
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
    if (zmk_usb_is_powered()) {
        snprintf(bat_buf, sizeof(bat_buf), "%u%%+", (unsigned)soc);
    } else {
        snprintf(bat_buf, sizeof(bat_buf), "%u%%", (unsigned)soc);
    }
#else
    snprintf(bat_buf, sizeof(bat_buf), "%u%%", (unsigned)soc);
#endif
    update_text_if_changed(hud.bat_lbl, hud.last_bat, sizeof(hud.last_bat), bat_buf);
}

static lv_obj_t *make_hud_label(lv_obj_t *parent, const char *init_txt) {
    lv_obj_t *lbl = lv_label_create(parent);
    lv_obj_set_style_text_color(lbl, lv_color_white(), LV_PART_MAIN);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_label_set_text(lbl, init_txt);
    return lbl;
}

lv_obj_t *zmk_display_status_screen(void) {
    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(screen, lv_color_black(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);

    /* Top-left: Animated Fenda404 Cyberpunk Glitch banner (88x16) */
    hud.banner_img = lv_img_create(screen);
    lv_img_set_src(hud.banner_img, hud_banners[0]);
    lv_obj_align(hud.banner_img, LV_ALIGN_TOP_LEFT, 0, 0);

    /* Right continuation of the 1px horizontal cyber divider line (x=88..127, y=15) */
    lv_obj_t *divider = lv_obj_create(screen);
    lv_obj_set_size(divider, 40, 1);
    lv_obj_set_pos(divider, 88, 15);
    lv_obj_set_style_bg_color(divider, lv_color_white(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(divider, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_width(divider, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(divider, 0, LV_PART_MAIN);

    /* Top-right: Connection (USB / BT1*) */
    hud.conn_lbl = make_hud_label(screen, "BT1");
    lv_obj_align(hud.conn_lbl, LV_ALIGN_TOP_RIGHT, -1, 1);

    /* Bottom-left: Layer ([DEF]) */
    hud.layer_lbl = make_hud_label(screen, "[DEF]");
    lv_obj_align(hud.layer_lbl, LV_ALIGN_BOTTOM_LEFT, 1, -1);

    /* Bottom-center: Live WPM */
    hud.wpm_lbl = make_hud_label(screen, "0W");
    lv_obj_align(hud.wpm_lbl, LV_ALIGN_BOTTOM_MID, -2, -1);

    /* Bottom-right: Battery % */
    hud.bat_lbl = make_hud_label(screen, "100%");
    lv_obj_align(hud.bat_lbl, LV_ALIGN_BOTTOM_RIGHT, -1, -1);

    hud.cur_frame = 0;
    hud.next_frame_ms = k_uptime_get() + hud_delays_ms[0];
    hud.last_conn[0] = '\0';
    hud.last_layer[0] = '\0';
    hud.last_wpm[0] = '\0';
    hud.last_bat[0] = '\0';

    /* Refresh every 80ms for snappy layer switches & glitch frames */
    lv_timer_create(cyberhud_tick_cb, 80, NULL);
    return screen;
}
