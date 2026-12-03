#include QMK_KEYBOARD_H
#include <lib/lib8tion/lib8tion.h>

enum ctrl_keycodes {
    U_T_AUTO = SAFE_RANGE, // USB Extra Port Toggle Auto Detect / Always Active
    U_T_AGCR,              // USB Toggle Automatic GCR control
    DBG_TOG,               // DEBUG Toggle On / Off
    DBG_MTRX,              // DEBUG Toggle Matrix Prints
    DBG_KBD,               // DEBUG Toggle Keyboard Prints
    DBG_MOU,               // DEBUG Toggle Mouse Prints
    MD_BOOT,               // Restart into bootloader after hold timeout
    DLY_DEC,               // Decrease reactive LED feedback delay (down to 1s)
    DLY_INC,               // Increase reactive LED feedback delay (up to 10s)
    RNB_TOG,               // Toggle Solid Color vs Rainbow Clock mode
};

// -----------------------------------------------------------------------------
// Delayed solid/rainbow reactive RGB (1s - 10s wait before light-up)
// -----------------------------------------------------------------------------
#define DELAY_MIN_SEC           1
#define DELAY_MAX_SEC           10
#define DELAY_DEFAULT_SEC       2
#define USER_CONFIG_MAGIC       0xA5
#define DELAY_HISTORY_SIZE      128
#define INDICATOR_DURATION_MS   1200
#define RAINBOW_CLOCK_MS_STEP   40 // ~10.2s for full 0..255 hue cycle
#define NUM_ROW_FIRST_LED_INDEX 17 // Key '1' on Massdrop CTRL (1..0 are LEDs 17..26)

typedef enum {
    INDICATOR_NONE = 0,
    INDICATOR_DELAY,
    INDICATOR_COLOR_MODE,
} indicator_mode_t;

typedef union {
    uint32_t raw;
    struct {
        uint8_t magic;
        uint8_t delay_sec;
        uint8_t rainbow_mode;
    };
} user_config_t;

typedef struct {
    uint32_t press_time;
    uint8_t  led_index;
    uint8_t  hue;
    bool     active;
} delayed_hit_t;

static user_config_t    user_config;
static delayed_hit_t    delayed_hits[DELAY_HISTORY_SIZE];
static uint8_t          delayed_hit_head = 0;
static indicator_mode_t indicator_mode   = INDICATOR_NONE;
static uint32_t         indicator_timer  = 0;

static uint8_t get_rainbow_clock_hue(uint32_t now) {
    return (uint8_t)((now / RAINBOW_CLOCK_MS_STEP) & 0xFF);
}

static void delayed_reactive_record_hit(uint8_t row, uint8_t col) {
    uint8_t led_index = g_led_config.matrix_co[row][col];
    if (led_index == NO_LED || led_index >= RGB_MATRIX_LED_COUNT) {
        return;
    }

    uint32_t now = timer_read32();
    delayed_hits[delayed_hit_head].press_time = now;
    delayed_hits[delayed_hit_head].led_index  = led_index;
    delayed_hits[delayed_hit_head].hue        = get_rainbow_clock_hue(now);
    delayed_hits[delayed_hit_head].active     = true;
    delayed_hit_head                          = (delayed_hit_head + 1) % DELAY_HISTORY_SIZE;
}

static void trigger_indicator(indicator_mode_t mode) {
    indicator_mode  = mode;
    indicator_timer = timer_read32();
}

void eeconfig_init_user(void) {
    user_config.raw          = 0;
    user_config.magic        = USER_CONFIG_MAGIC;
    user_config.delay_sec    = DELAY_DEFAULT_SEC;
    user_config.rainbow_mode = 0;
    eeconfig_update_user(user_config.raw);
}

void keyboard_post_init_user(void) {
    user_config.raw = eeconfig_read_user();
    if (user_config.magic != USER_CONFIG_MAGIC || user_config.delay_sec < DELAY_MIN_SEC || user_config.delay_sec > DELAY_MAX_SEC || user_config.rainbow_mode > 1) {
        user_config.raw          = 0;
        user_config.magic        = USER_CONFIG_MAGIC;
        user_config.delay_sec    = DELAY_DEFAULT_SEC;
        user_config.rainbow_mode = 0;
        eeconfig_update_user(user_config.raw);
    }
}

bool delayed_reactive_render(effect_params_t *params) {
    RGB_MATRIX_USE_LIMITS(led_min, led_max);

    uint32_t now      = timer_read32();
    uint32_t delay_ms = (uint32_t)user_config.delay_sec * 1000UL;
    uint8_t  speed_p1 = qadd8(rgb_matrix_config.speed, 1);
    uint16_t max_tick = 65535 / speed_p1;
    uint32_t total_ms = delay_ms + (uint32_t)max_tick;

    // Retire fully faded hits once at the start of each full LED scan frame.
    if (params->iter == 0) {
        for (uint8_t k = 0; k < DELAY_HISTORY_SIZE; k++) {
            if (delayed_hits[k].active) {
                uint32_t elapsed = (uint32_t)(now - delayed_hits[k].press_time);
                if (elapsed >= total_ms) {
                    delayed_hits[k].active = false;
                }
            }
        }
    }

    for (uint8_t i = led_min; i < led_max; i++) {
        RGB_MATRIX_TEST_LED_FLAGS();

        uint16_t best_tick = max_tick;
        uint8_t  best_hue  = rgb_matrix_config.hsv.h;
        for (uint8_t k = 0; k < DELAY_HISTORY_SIZE; k++) {
            if (delayed_hits[k].active && delayed_hits[k].led_index == i) {
                uint32_t elapsed = (uint32_t)(now - delayed_hits[k].press_time);
                if (elapsed >= delay_ms) {
                    uint32_t post_delay = elapsed - delay_ms;
                    if (post_delay < best_tick) {
                        best_tick = (uint16_t)post_delay;
                        best_hue  = delayed_hits[k].hue;
                    }
                }
            }
        }

        if (best_tick >= max_tick) {
            rgb_matrix_set_color(i, 0, 0, 0);
        } else {
            HSV hsv;
            if (user_config.rainbow_mode) {
                // Rainbow clock mode: recorded hue + full saturation; only brightness & fade speed apply.
                hsv.h = best_hue;
                hsv.s = 255;
                hsv.v = rgb_matrix_config.hsv.v;
            } else {
                // Solid color mode: full user HSV (hue, saturation, brightness) & fade speed.
                hsv = rgb_matrix_config.hsv;
            }
            uint16_t offset = scale16by8(best_tick, speed_p1);
            hsv.v           = scale8(255 - offset, hsv.v);
            RGB rgb         = hsv_to_rgb(hsv);
            rgb_matrix_set_color(i, rgb.r, rgb.g, rgb.b);
        }
    }

    return rgb_matrix_check_finished_leds(led_max);
}

bool rgb_matrix_indicators_advanced_user(uint8_t led_min, uint8_t led_max) {
    if (indicator_mode == INDICATOR_NONE) {
        return true;
    }

    if (timer_elapsed32(indicator_timer) >= INDICATOR_DURATION_MS) {
        indicator_mode = INDICATOR_NONE;
        return true;
    }

    uint8_t val = rgb_matrix_config.hsv.v;
    if (val < 64) {
        val = 64;
    }

    uint8_t lit_count = (indicator_mode == INDICATOR_DELAY) ? user_config.delay_sec : DELAY_MAX_SEC;

    // Light up keys '1' through '0' (LEDs 17..26):
    // - INDICATOR_DELAY: 1..delay_sec bar in current color mode (solid or rainbow)
    // - INDICATOR_COLOR_MODE: full 1..0 row in rainbow spectrum (rainbow ON) or solid color (rainbow OFF)
    for (uint8_t step = 0; step < DELAY_MAX_SEC; step++) {
        uint8_t led = NUM_ROW_FIRST_LED_INDEX + step;
        if (step < lit_count) {
            HSV hsv;
            if (user_config.rainbow_mode) {
                hsv.h = (uint8_t)(step * 25);
                hsv.s = 255;
                hsv.v = val;
            } else {
                hsv.h = rgb_matrix_config.hsv.h;
                hsv.s = rgb_matrix_config.hsv.s;
                hsv.v = val;
            }
            RGB rgb = hsv_to_rgb(hsv);
            RGB_MATRIX_INDICATOR_SET_COLOR(led, rgb.r, rgb.g, rgb.b);
        } else {
            RGB_MATRIX_INDICATOR_SET_COLOR(led, 0, 0, 0);
        }
    }

    return true;
}

const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {
    [0] = LAYOUT(
        KC_ESC,  KC_F1,   KC_F2,   KC_F3,   KC_F4,   KC_F5,   KC_F6,   KC_F7,   KC_F8,   KC_F9,   KC_F10,  KC_F11,  KC_F12,             KC_PSCR, KC_SCRL, KC_PAUS,
        KC_GRV,  KC_1,    KC_2,    KC_3,    KC_4,    KC_5,    KC_6,    KC_7,    KC_8,    KC_9,    KC_0,    KC_MINS, KC_EQL,  KC_BSPC,   KC_INS,  KC_HOME, KC_PGUP,
        KC_TAB,  KC_Q,    KC_W,    KC_E,    KC_R,    KC_T,    KC_Y,    KC_U,    KC_I,    KC_O,    KC_P,    KC_LBRC, KC_RBRC, KC_BSLS,   KC_DEL,  KC_END,  KC_PGDN,
        MO(2),   KC_A,    KC_S,    KC_D,    KC_F,    KC_G,    KC_H,    KC_J,    KC_K,    KC_L,    KC_SCLN, KC_QUOT, KC_ENT,
        KC_LSFT, KC_Z,    KC_X,    KC_C,    KC_V,    KC_B,    KC_N,    KC_M,    KC_COMM, KC_DOT,  KC_SLSH, KC_RSFT,                              KC_UP,
        KC_LCTL, KC_LGUI, KC_LALT,                   KC_SPC,                             KC_RALT, MO(1),   KC_APP,  KC_RCTL,            KC_LEFT, KC_DOWN, KC_RGHT
    ),
    [1] = LAYOUT(
        _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______,            KC_MUTE, _______, _______,
        _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, DLY_DEC, DLY_INC, _______,   KC_MPLY, KC_MSTP, KC_VOLU,
        _______, RGB_SPD, RGB_VAI, RGB_SPI, RGB_HUI, RGB_SAI, _______, U_T_AUTO,U_T_AGCR,_______, _______, _______, _______, _______,   KC_MPRV, KC_MNXT, KC_VOLD,
        _______, RGB_RMOD,RGB_VAD, RGB_MOD, RGB_HUD, RGB_SAD, _______, _______, _______, _______, _______, _______, _______,
        _______, RGB_TOG, RNB_TOG, _______, _______, MD_BOOT, NK_TOGG, _______, _______, _______, _______, _______,                              _______,
        _______, _______, _______,                   _______,                            _______, _______, _______, _______,            _______, _______, _______
    ),
    [2] = LAYOUT(
        _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______,            _______, _______, _______,
        _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______,   _______, _______, _______,
        _______, _______, KC_UP,   _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______,   _______, _______, _______,
        _______, KC_LEFT, KC_DOWN, KC_RGHT, _______, _______, _______, _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______, _______, NK_TOGG, _______, _______, _______, _______, _______,                              _______,
        _______, _______, _______,                   _______,                            _______, _______, _______, _______,            _______, _______, _______
    ),
};

#define MODS_SHIFT  (get_mods() & MOD_MASK_SHIFT)
#define MODS_CTRL   (get_mods() & MOD_MASK_CTRL)
#define MODS_ALT    (get_mods() & MOD_MASK_ALT)

bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    static uint32_t key_timer;

    if (record->event.pressed && keycode != DLY_DEC && keycode != DLY_INC && keycode != RNB_TOG) {
        delayed_reactive_record_hit(record->event.key.row, record->event.key.col);
    }

    switch (keycode) {
        case DLY_DEC:
            if (record->event.pressed) {
                if (user_config.delay_sec > DELAY_MIN_SEC) {
                    user_config.delay_sec--;
                    eeconfig_update_user(user_config.raw);
                }
                trigger_indicator(INDICATOR_DELAY);
            }
            return false;
        case DLY_INC:
            if (record->event.pressed) {
                if (user_config.delay_sec < DELAY_MAX_SEC) {
                    user_config.delay_sec++;
                    eeconfig_update_user(user_config.raw);
                }
                trigger_indicator(INDICATOR_DELAY);
            }
            return false;
        case RNB_TOG:
            if (record->event.pressed) {
                user_config.rainbow_mode = user_config.rainbow_mode ? 0 : 1;
                eeconfig_update_user(user_config.raw);
                trigger_indicator(INDICATOR_COLOR_MODE);
            }
            return false;
        case U_T_AUTO:
            if (record->event.pressed && MODS_SHIFT && MODS_CTRL) {
                TOGGLE_FLAG_AND_PRINT(usb_extra_manual, "USB extra port manual mode");
            }
            return false;
        case U_T_AGCR:
            if (record->event.pressed && MODS_SHIFT && MODS_CTRL) {
                TOGGLE_FLAG_AND_PRINT(usb_gcr_auto, "USB GCR auto mode");
            }
            return false;
        case DBG_TOG:
            if (record->event.pressed) {
                TOGGLE_FLAG_AND_PRINT(debug_enable, "Debug mode");
            }
            return false;
        case DBG_MTRX:
            if (record->event.pressed) {
                TOGGLE_FLAG_AND_PRINT(debug_matrix, "Debug matrix");
            }
            return false;
        case DBG_KBD:
            if (record->event.pressed) {
                TOGGLE_FLAG_AND_PRINT(debug_keyboard, "Debug keyboard");
            }
            return false;
        case DBG_MOU:
            if (record->event.pressed) {
                TOGGLE_FLAG_AND_PRINT(debug_mouse, "Debug mouse");
            }
            return false;
        case MD_BOOT:
            if (record->event.pressed) {
                key_timer = timer_read32();
            } else {
                if (timer_elapsed32(key_timer) >= 500) {
                    reset_keyboard();
                }
            }
            return false;
        case RGB_TOG:
            if (record->event.pressed) {
              switch (rgb_matrix_get_flags()) {
                case LED_FLAG_ALL: {
                    rgb_matrix_set_flags(LED_FLAG_KEYLIGHT | LED_FLAG_MODIFIER | LED_FLAG_INDICATOR);
                    rgb_matrix_set_color_all(0, 0, 0);
                  }
                  break;
                case (LED_FLAG_KEYLIGHT | LED_FLAG_MODIFIER | LED_FLAG_INDICATOR): {
                    rgb_matrix_set_flags(LED_FLAG_UNDERGLOW);
                    rgb_matrix_set_color_all(0, 0, 0);
                  }
                  break;
                case LED_FLAG_UNDERGLOW: {
                    rgb_matrix_set_flags(LED_FLAG_NONE);
                    rgb_matrix_disable_noeeprom();
                  }
                  break;
                default: {
                    rgb_matrix_set_flags(LED_FLAG_ALL);
                    rgb_matrix_enable_noeeprom();
                  }
                  break;
              }
            }
            return false;
        default:
            return true; // Process all other keycodes normally
    }
}
