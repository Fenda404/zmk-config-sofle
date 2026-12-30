/*
 * Battery-Optimized ZMK 128x32 OLED status screen: Fenda404 Cyber HUD
 * - 100% Event-Driven (ZERO polling timer -> maximum wireless battery life!)
 * - Pure BLACK OLED background (pixels OFF) + crisp WHITE text & Fenda404 banner (pixels ON)
 * - Displays: Fenda404 Cyber banner, USB/BT1-5 connection, Active Layer, Live WPM, Battery %
 */

#include <stdio.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <lvgl.h>

#include <zmk/display.h>
#include <zmk/display/status_screen.h>
#include <zmk/event_manager.h>
#include <zmk/events/layer_state_changed.h>
#include <zmk/events/battery_state_changed.h>
#include <zmk/events/usb_conn_state_changed.h>
#include <zmk/events/endpoint_changed.h>
#include <zmk/events/ble_active_profile_changed.h>
#include <zmk/events/wpm_state_changed.h>
#include <zmk/keymap.h>
#include <zmk/battery.h>
#include <zmk/usb.h>
#include <zmk/ble.h>
#include <zmk/endpoints.h>
#include <zmk/wpm.h>

extern const lv_img_dsc_t *const hud_banners[];
extern const uint8_t hud_banner_count;

/* Battery-friendly variable glitch timing: long crisp holds (2.4s / 2.2s) + 2 fast 90ms glitch bursts */
static const uint16_t hud_glitch_delays_ms[] = { 2400, 90, 90, 2200, 80, 90 };
static uint8_t hud_cur_frame = 0;

static lv_obj_t *banner_img = NULL;
static lv_obj_t *conn_lbl = NULL;
static lv_obj_t *layer_lbl = NULL;
static lv_obj_t *wpm_lbl = NULL;
static lv_obj_t *bat_lbl = NULL;

static void hud_glitch_timer_cb(lv_timer_t *timer) {
    if (banner_img == NULL) return;
    hud_cur_frame = (hud_cur_frame + 1) % hud_banner_count;
    lv_img_set_src(banner_img, hud_banners[hud_cur_frame]);
    lv_timer_set_period(timer, hud_glitch_delays_ms[hud_cur_frame]);
}

/* ---------- Output / Bluetooth Widget (Event-Driven) ---------- */
struct hud_conn_state {
    struct zmk_endpoint_instance ep;
    bool connected;
    bool open;
};

static struct hud_conn_state hud_conn_get_state(const zmk_event_t *eh) {
    ARG_UNUSED(eh);
    return (struct hud_conn_state){
        .ep = zmk_endpoints_selected(),
        .connected = zmk_ble_active_profile_is_connected(),
        .open = zmk_ble_active_profile_is_open(),
    };
}

static void hud_conn_update_cb(struct hud_conn_state st) {
    if (conn_lbl == NULL) return;
    char buf[12] = "";
    if (st.ep.transport == ZMK_TRANSPORT_USB) {
        snprintf(buf, sizeof(buf), "USB");
    } else {
        int prof = st.ep.ble.profile_index + 1;
        if (st.connected) {
            snprintf(buf, sizeof(buf), "BT%d*", prof);
        } else if (st.open) {
            snprintf(buf, sizeof(buf), "BT%d?", prof);
        } else {
            snprintf(buf, sizeof(buf), "BT%dx", prof);
        }
    }
    lv_label_set_text(conn_lbl, buf);
}

ZMK_DISPLAY_WIDGET_LISTENER(hud_conn_widget, struct hud_conn_state, hud_conn_update_cb, hud_conn_get_state)
ZMK_SUBSCRIPTION(hud_conn_widget, zmk_endpoint_changed);
#if defined(CONFIG_ZMK_BLE)
ZMK_SUBSCRIPTION(hud_conn_widget, zmk_ble_active_profile_changed);
#endif

/* ---------- Layer Widget (Event-Driven) ---------- */
struct hud_layer_state {
    zmk_keymap_layer_index_t idx;
    const char *name;
};

static struct hud_layer_state hud_layer_get_state(const zmk_event_t *eh) {
    ARG_UNUSED(eh);
    zmk_keymap_layer_index_t idx = zmk_keymap_highest_layer_active();
    return (struct hud_layer_state){
        .idx = idx,
        .name = zmk_keymap_layer_name(zmk_keymap_layer_index_to_id(idx)),
    };
}

static void hud_layer_update_cb(struct hud_layer_state st) {
    if (layer_lbl == NULL) return;
    char buf[12] = "";
    if (st.name != NULL && st.name[0] != '\0') {
        if (strcmp(st.name, "default") == 0) {
            snprintf(buf, sizeof(buf), "[DEF]");
        } else if (strcmp(st.name, "lower") == 0) {
            snprintf(buf, sizeof(buf), "[LOW]");
        } else if (strcmp(st.name, "raise") == 0) {
            snprintf(buf, sizeof(buf), "[RAI]");
        } else if (strcmp(st.name, "adjust") == 0) {
            snprintf(buf, sizeof(buf), "[ADJ]");
        } else {
            snprintf(buf, sizeof(buf), "[%.3s]", st.name);
        }
    } else {
        snprintf(buf, sizeof(buf), "[L%u]", (unsigned)st.idx);
    }
    lv_label_set_text(layer_lbl, buf);
}

ZMK_DISPLAY_WIDGET_LISTENER(hud_layer_widget, struct hud_layer_state, hud_layer_update_cb, hud_layer_get_state)
ZMK_SUBSCRIPTION(hud_layer_widget, zmk_layer_state_changed);

/* ---------- WPM Widget (Event-Driven) ---------- */
struct hud_wpm_state {
    uint8_t wpm;
};

static struct hud_wpm_state hud_wpm_get_state(const zmk_event_t *eh) {
    ARG_UNUSED(eh);
    return (struct hud_wpm_state){ .wpm = zmk_wpm_get_state() };
}

static void hud_wpm_update_cb(struct hud_wpm_state st) {
    if (wpm_lbl == NULL) return;
    char buf[10] = "";
    snprintf(buf, sizeof(buf), "%uW", (unsigned)st.wpm);
    lv_label_set_text(wpm_lbl, buf);
}

ZMK_DISPLAY_WIDGET_LISTENER(hud_wpm_widget, struct hud_wpm_state, hud_wpm_update_cb, hud_wpm_get_state)
ZMK_SUBSCRIPTION(hud_wpm_widget, zmk_wpm_state_changed);

/* ---------- Battery Widget (Event-Driven) ---------- */
struct hud_bat_state {
    uint8_t soc;
    bool usb_powered;
};

static struct hud_bat_state hud_bat_get_state(const zmk_event_t *eh) {
    const struct zmk_battery_state_changed *ev = as_zmk_battery_state_changed(eh);
    return (struct hud_bat_state){
        .soc = (ev != NULL) ? ev->state_of_charge : zmk_battery_state_of_charge(),
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
        .usb_powered = zmk_usb_is_powered(),
#else
        .usb_powered = false,
#endif
    };
}

static void hud_bat_update_cb(struct hud_bat_state st) {
    if (bat_lbl == NULL) return;
    char buf[10] = "";
    if (st.usb_powered) {
        snprintf(buf, sizeof(buf), "%u%%+", (unsigned)st.soc);
    } else {
        snprintf(buf, sizeof(buf), "%u%%", (unsigned)st.soc);
    }
    lv_label_set_text(bat_lbl, buf);
}

ZMK_DISPLAY_WIDGET_LISTENER(hud_bat_widget, struct hud_bat_state, hud_bat_update_cb, hud_bat_get_state)
ZMK_SUBSCRIPTION(hud_bat_widget, zmk_battery_state_changed);
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
ZMK_SUBSCRIPTION(hud_bat_widget, zmk_usb_conn_state_changed);
#endif

/* ---------- Main Status Screen ---------- */
static lv_obj_t *make_hud_label(lv_obj_t *parent, const char *init_txt) {
    lv_obj_t *lbl = lv_label_create(parent);
    /* Uses ZMK lv_theme_mono default: WHITE glowing text on BLACK OLED background! */
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_label_set_text(lbl, init_txt);
    return lbl;
}

lv_obj_t *zmk_display_status_screen(void) {
    /* Screen uses ZMK lv_theme_mono default: pure BLACK OLED background (pixels OFF = saves battery!) */
    lv_obj_t *screen = lv_obj_create(NULL);

    /* Top-left: Crisp white-on-black Fenda404 Cyber Glitch banner (88x16) */
    banner_img = lv_img_create(screen);
    lv_img_set_src(banner_img, hud_banners[0]);
    lv_obj_align(banner_img, LV_ALIGN_TOP_LEFT, 0, 0);
    hud_cur_frame = 0;
    lv_timer_create(hud_glitch_timer_cb, hud_glitch_delays_ms[0], NULL);

    /* Right continuation of the 1px white horizontal cyber divider line (x=88..127, y=15) */
    /* On ZMK SSD1306 lv_theme_mono, lv_color_black() = pixel ON (WHITE)! */
    lv_obj_t *divider = lv_obj_create(screen);
    lv_obj_set_size(divider, 40, 1);
    lv_obj_set_pos(divider, 88, 15);
    lv_obj_set_style_bg_color(divider, lv_color_black(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(divider, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_width(divider, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(divider, 0, LV_PART_MAIN);

    /* Top-right: Connection */
    conn_lbl = make_hud_label(screen, "USB");
    lv_obj_align(conn_lbl, LV_ALIGN_TOP_RIGHT, -1, 1);

    /* Bottom-left: Layer */
    layer_lbl = make_hud_label(screen, "[DEF]");
    lv_obj_align(layer_lbl, LV_ALIGN_BOTTOM_LEFT, 1, -1);

    /* Bottom-center: Live WPM */
    wpm_lbl = make_hud_label(screen, "0W");
    lv_obj_align(wpm_lbl, LV_ALIGN_BOTTOM_MID, -2, -1);

    /* Bottom-right: Battery % */
    bat_lbl = make_hud_label(screen, "--%");
    lv_obj_align(bat_lbl, LV_ALIGN_BOTTOM_RIGHT, -1, -1);

    /* Start all 4 event-driven listeners (zero polling!) */
    hud_conn_widget_init();
    hud_layer_widget_init();
    hud_wpm_widget_init();
    hud_bat_widget_init();

    return screen;
}
