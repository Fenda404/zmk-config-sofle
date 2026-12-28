/*
 * Custom ZMK 128x32 OLED status screen:
 * Left half (64x32): Bongo Cat alternating left/right paw taps on every keypress
 * Right half (62x32): Top = active layer name, Bottom = live typed text!
 */

#include <stdio.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <lvgl.h>

#include <zmk/display/status_screen.h>
#include <zmk/event_manager.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/keymap.h>

extern const lv_img_dsc_t bongo_idle;
extern const lv_img_dsc_t bongo_tap_left;
extern const lv_img_dsc_t bongo_tap_right;

#define MAX_TYPED_CHARS 6
#define IDLE_TIMEOUT_MS 220

static char typed_buf[MAX_TYPED_CHARS + 1] = "READY";
static uint8_t typed_len = 0;
static volatile uint32_t tap_seq = 0;
static volatile uint8_t paw_side = 0;
static volatile int64_t last_tap_ms = 0;

static void append_char(char ch) {
    if (typed_len == 0) {
        typed_buf[0] = ch;
        typed_buf[1] = '\0';
        typed_len = 1;
        return;
    }
    if (typed_len < MAX_TYPED_CHARS) {
        typed_buf[typed_len++] = ch;
        typed_buf[typed_len] = '\0';
    } else {
        memmove(typed_buf, typed_buf + 1, MAX_TYPED_CHARS - 1);
        typed_buf[MAX_TYPED_CHARS - 1] = ch;
        typed_buf[MAX_TYPED_CHARS] = '\0';
    }
}

static void set_short_tag(const char *tag) {
    strncpy(typed_buf, tag, MAX_TYPED_CHARS);
    typed_buf[MAX_TYPED_CHARS] = '\0';
    typed_len = 0; /* Next normal char starts fresh */
}

static int bongo_keycode_listener(const zmk_event_t *eh) {
    const struct zmk_keycode_state_changed *ev = as_zmk_keycode_state_changed(eh);
    if (ev == NULL || !ev->state) {
        return ZMK_EV_EVENT_BUBBLE;
    }

    paw_side ^= 1;
    last_tap_ms = k_uptime_get();

    if (ev->usage_page == 0x07) {
        uint32_t kc = ev->keycode;
        if (kc >= 0x04 && kc <= 0x1D) {
            append_char((char)('A' + (kc - 0x04)));
        } else if (kc >= 0x1E && kc <= 0x26) {
            append_char((char)('1' + (kc - 0x1E)));
        } else if (kc == 0x27) {
            append_char('0');
        } else if (kc == 0x2C) {
            append_char(' ');
        } else if (kc == 0x2A) {
            if (typed_len > 0) {
                typed_buf[--typed_len] = '\0';
                if (typed_len == 0) {
                    strcpy(typed_buf, "_");
                }
            } else {
                set_short_tag("BSPC");
            }
        } else if (kc == 0x28) {
            set_short_tag("ENTER");
        } else if (kc == 0x29) {
            set_short_tag("ESC");
        } else if (kc == 0x2B) {
            set_short_tag("TAB");
        } else if (kc == 0x2D) {
            append_char('-');
        } else if (kc == 0x2E) {
            append_char('=');
        } else if (kc == 0x2F) {
            append_char('[');
        } else if (kc == 0x30) {
            append_char(']');
        } else if (kc == 0x31) {
            append_char('\\');
        } else if (kc == 0x33) {
            append_char(';');
        } else if (kc == 0x34) {
            append_char('\'');
        } else if (kc == 0x35) {
            append_char('`');
        } else if (kc == 0x36) {
            append_char(',');
        } else if (kc == 0x37) {
            append_char('.');
        } else if (kc == 0x38) {
            append_char('/');
        } else if (kc >= 0x3A && kc <= 0x45) {
            char fbuf[6];
            snprintf(fbuf, sizeof(fbuf), "F%u", (unsigned)(kc - 0x3A + 1));
            set_short_tag(fbuf);
        } else if (kc == 0x4C) {
            set_short_tag("DEL");
        } else if (kc == 0x4F) {
            set_short_tag("RIGHT");
        } else if (kc == 0x50) {
            set_short_tag("LEFT");
        } else if (kc == 0x51) {
            set_short_tag("DOWN");
        } else if (kc == 0x52) {
            set_short_tag("UP");
        }
    }

    tap_seq++;
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(bongo_cat_listener, bongo_keycode_listener);
ZMK_SUBSCRIPTION(bongo_cat_listener, zmk_keycode_state_changed);

struct bongo_ui {
    lv_obj_t *cat_img;
    lv_obj_t *layer_lbl;
    lv_obj_t *text_lbl;
    uint32_t last_seq;
    uint8_t cur_state; /* 0 = idle, 1 = left, 2 = right */
    zmk_keymap_layer_index_t last_layer;
};

static struct bongo_ui ui;

static void bongo_refresh_cb(lv_timer_t *timer) {
    ARG_UNUSED(timer);

    uint32_t seq = tap_seq;
    int64_t now = k_uptime_get();
    uint8_t desired_state = 0;

    if (last_tap_ms > 0 && (now - last_tap_ms) < IDLE_TIMEOUT_MS) {
        desired_state = paw_side ? 2 : 1;
    }

    if (desired_state != ui.cur_state) {
        ui.cur_state = desired_state;
        if (desired_state == 1) {
            lv_img_set_src(ui.cat_img, &bongo_tap_left);
        } else if (desired_state == 2) {
            lv_img_set_src(ui.cat_img, &bongo_tap_right);
        } else {
            lv_img_set_src(ui.cat_img, &bongo_idle);
        }
    }

    if (seq != ui.last_seq) {
        ui.last_seq = seq;
        lv_label_set_text(ui.text_lbl, typed_buf);
    }

    zmk_keymap_layer_index_t layer = zmk_keymap_highest_layer_active();
    if (layer != ui.last_layer) {
        ui.last_layer = layer;
        const char *name = zmk_keymap_layer_name(zmk_keymap_layer_index_to_id(layer));
        if (name != NULL && name[0] != '\0') {
            lv_label_set_text(ui.layer_lbl, name);
        } else {
            char lbuf[8];
            snprintf(lbuf, sizeof(lbuf), "L%u", (unsigned)layer);
            lv_label_set_text(ui.layer_lbl, lbuf);
        }
    }
}

lv_obj_t *zmk_display_status_screen(void) {
    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(screen, lv_color_black(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);

    ui.cat_img = lv_img_create(screen);
    lv_img_set_src(ui.cat_img, &bongo_idle);
    lv_obj_align(ui.cat_img, LV_ALIGN_TOP_LEFT, 0, 0);

    ui.layer_lbl = lv_label_create(screen);
    lv_obj_set_style_text_color(ui.layer_lbl, lv_color_white(), LV_PART_MAIN);
    lv_obj_set_style_text_font(ui.layer_lbl, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_label_set_text(ui.layer_lbl, "default");
    lv_obj_align(ui.layer_lbl, LV_ALIGN_TOP_LEFT, 66, 0);

    ui.text_lbl = lv_label_create(screen);
    lv_obj_set_style_text_color(ui.text_lbl, lv_color_white(), LV_PART_MAIN);
    lv_obj_set_style_text_font(ui.text_lbl, &lv_font_montserrat_16, LV_PART_MAIN);
    lv_label_set_text(ui.text_lbl, typed_buf);
    lv_obj_align(ui.text_lbl, LV_ALIGN_BOTTOM_LEFT, 66, 0);

    ui.last_seq = tap_seq;
    ui.cur_state = 0;
    ui.last_layer = 0;

    lv_timer_create(bongo_refresh_cb, 40, NULL);
    return screen;
}
