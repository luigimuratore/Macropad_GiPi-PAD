#include QMK_KEYBOARD_H
#include "analog.h"
#include "ws2812.h"
#include "i2c_master.h"
#include "via.h"
#include "dynamic_keymap.h"

// Four palette indices, LED brightness, OLED animation/speed/contrast and
// slider options fit in the existing 32-bit user EEPROM field. VIA's dynamic
// keymap and macro addresses remain unchanged.
#define SETTINGS_MAGIC 0xA0000000UL
#define SETTINGS_MAGIC_MASK 0xF0000000UL
#define FIELD_MASK(bits) ((1UL << (bits)) - 1UL)
static uint32_t settings;
// The existing fixed-size keyboard EEPROM field holds per-layer icons and
// layer-cycle migration and per-layer slider modes, without moving VIA's keymap.
#define ICON_SETTINGS_MAGIC 0xC0000000UL
#define LEGACY_ICON_SETTINGS_MAGIC 0xB0000000UL
#define ICON_SETTINGS_MASK 0xF0000000UL
static uint32_t icon_settings;

static uint8_t led_needs_refresh = 1;
static uint8_t contrast_needs_refresh = 1;
// Four 4-bit icon IDs at bits 0..15 and four 3-bit slider modes at 16..27.
// This continues using the fixed keyboard EEPROM field, not VIA keymap memory.
static uint8_t slider_mode(uint8_t layer) {
    return (icon_settings >> (16 + layer * 3)) & 7;
}
static void slider_mode_set(uint8_t layer, uint8_t value) {
    uint8_t shift = 16 + layer * 3;
    icon_settings = (icon_settings & ~(7UL << shift)) | (((uint32_t)value & 7UL) << shift);
}
static uint32_t upgrade_legacy_icon_settings(uint32_t old) {
    uint32_t result = ICON_SETTINGS_MAGIC;
    for (uint8_t layer = 0; layer < 4; ++layer) {
        uint32_t icon = (old >> (layer * 4)) & 7;
        uint32_t mode = ((old >> (17 + layer * 2)) & 3) | (((old >> (3 + layer * 4)) & 1) << 2);
        result |= icon << (layer * 4);
        result |= mode << (16 + layer * 3);
    }
    return result;
}

static uint8_t get_field(uint8_t shift, uint8_t bits) {
    return (settings >> shift) & FIELD_MASK(bits);
}
static void set_field(uint8_t shift, uint8_t bits, uint8_t value) {
    uint32_t mask = FIELD_MASK(bits) << shift;
    settings = (settings & ~mask) | (((uint32_t)value << shift) & mask);
}
static uint32_t default_settings(void) {
    return SETTINGS_MAGIC | (0UL << 0) | (1UL << 4) | (2UL << 8) | (3UL << 12)
           | (6UL << 16) | (0UL << 20) | (1UL << 22) | (2UL << 24);
}
// Channel 0 is reserved for keyboard-specific settings; IDs match via.json.
void via_custom_value_command_kb(uint8_t *data, uint8_t length) {
    if (length < 4 || data[1] != 0) { data[0] = id_unhandled; return; }
    if (data[0] == id_custom_save) {
        eeconfig_update_user(settings);
        eeconfig_update_kb(icon_settings);
        return;
    }
    if (data[0] != id_custom_get_value && data[0] != id_custom_set_value) {
        data[0] = id_unhandled; return;
    }
    if (data[2] >= 16 && data[2] <= 19) {
        uint8_t layer = data[2] - 16;
        if (data[0] == id_custom_set_value) slider_mode_set(layer, data[3] <= 4 ? data[3] : 4);
        else data[3] = slider_mode(layer);
        return;
    }
    if (data[2] >= 11 && data[2] <= 14) {
        uint8_t shift = (data[2] - 11) * 4;
        uint32_t mask = 15UL;
        if (data[0] == id_custom_set_value) {
            uint8_t icon = data[3] < 10 ? data[3] : 0;
            icon_settings = (icon_settings & ~(mask << shift)) | ((uint32_t)icon << shift);
        } else data[3] = (icon_settings >> shift) & mask;
        return;
    }
    uint8_t shift, bits;
    switch (data[2]) {
        case 1: case 2: case 3: case 4: shift = (data[2] - 1) * 4; bits = 4; break;
        case 5: shift = 16; bits = 4; break;
        case 6: shift = 20; bits = 2; break;
        case 7: shift = 22; bits = 2; break;
        case 8: shift = 24; bits = 2; break;
        case 9: shift = 26; bits = 1; break;
        case 10: shift = 27; bits = 1; break;
        default: data[0] = id_unhandled; return;
    }
    if (data[0] == id_custom_set_value) {
        set_field(shift, bits, data[3]);
        led_needs_refresh = 1;
        contrast_needs_refresh = 1;
    } else data[3] = get_field(shift, bits);
}

// VIA exposes CUSTOM(0) as "Cambia layer" on any assignable key or encoder
// push switch. A key release is consumed without generating a second change.
bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    if (keycode == QK_KB_0) {
        if (record->event.pressed) {
            uint8_t current = get_highest_layer(layer_state | default_layer_state);
            layer_move((current + 1) % 4);
        }
        return false;
    }
    return true;
}

// LAYOUT is arranged as seen from the outside of the finished panel.
const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {
    [0] = LAYOUT(QK_KB_0, KC_MPLY,
        KC_NO, KC_F1, KC_F2, KC_F3,
        KC_F4, KC_F5, KC_F6, KC_F7,
        KC_F8, KC_F9, KC_F10, KC_F11,
        KC_F12, KC_F13, KC_F14, KC_F15),
    [1] = LAYOUT(QK_KB_0, KC_MPLY,
        KC_NO, C(KC_F1), C(KC_F2), C(KC_F3),
        C(KC_F4), C(KC_F5), C(KC_F6), C(KC_F7),
        C(KC_F8), C(KC_F9), C(KC_F10), C(KC_F11),
        C(KC_F12), C(KC_F13), C(KC_F14), C(KC_F15)),
    [2] = LAYOUT(QK_KB_0, KC_TRNS,
        KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS,
        KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS,
        KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS,
        KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS),
    [3] = LAYOUT(QK_KB_0, KC_TRNS,
        KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS,
        KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS,
        KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS,
        KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS)
};

const uint16_t PROGMEM encoder_map[][NUM_ENCODERS][NUM_DIRECTIONS] = {
    [0] = { ENCODER_CCW_CW(KC_VOLD, KC_VOLU), ENCODER_CCW_CW(KC_VOLD, KC_VOLU) },
    [1] = { ENCODER_CCW_CW(KC_VOLD, KC_VOLU), ENCODER_CCW_CW(KC_VOLD, KC_VOLU) },
    [2] = { ENCODER_CCW_CW(KC_VOLD, KC_VOLU), ENCODER_CCW_CW(KC_VOLD, KC_VOLU) },
    [3] = { ENCODER_CCW_CW(KC_LEFT, KC_RGHT), ENCODER_CCW_CW(KC_VOLD, KC_VOLU) }
};

static const uint8_t layer_icons[10][32] PROGMEM = {
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    {0x00, 0xc0, 0x70, 0x48, 0xe4, 0x5c, 0x46, 0x42, 0x42, 0x46, 0x5c, 0xe4, 0x48, 0x70, 0xc0, 0x00, 0x00, 0x03, 0x0e, 0x12, 0x27, 0x3a, 0x62, 0x42, 0x42, 0x62, 0x3a, 0x27, 0x12, 0x0e, 0x03, 0x00},
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xf8, 0xf8, 0x08, 0x0c, 0x04, 0x04, 0xfe, 0xfe, 0x00, 0x00, 0x00, 0x00, 0x18, 0x3c, 0x3c, 0x3c, 0x1f, 0x0f, 0x06, 0x0f, 0x0f, 0x0f, 0x07, 0x03, 0x00},
    {0x00, 0xf8, 0x04, 0x04, 0x24, 0x44, 0x84, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0xf8, 0x00, 0x00, 0x1f, 0x20, 0x20, 0x22, 0x21, 0x20, 0x20, 0x24, 0x24, 0x24, 0x24, 0x20, 0x20, 0x1f, 0x00},
    {0x00, 0xf0, 0x08, 0x08, 0x08, 0x08, 0xe8, 0xc8, 0xc8, 0x88, 0x88, 0x08, 0x08, 0x08, 0xf0, 0x00, 0x00, 0x0f, 0x10, 0x10, 0x10, 0x10, 0x17, 0x13, 0x11, 0x11, 0x10, 0x10, 0x10, 0x10, 0x0f, 0x00},
    {0x00, 0xc0, 0x20, 0x10, 0xd0, 0x10, 0x10, 0x10, 0x10, 0x10, 0x90, 0x10, 0x10, 0x20, 0xc0, 0x00, 0x00, 0x07, 0x09, 0x11, 0x17, 0x11, 0x11, 0x10, 0x10, 0x10, 0x10, 0x10, 0x12, 0x08, 0x07, 0x00},
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x40, 0x20, 0x10, 0x28, 0x50, 0xa0, 0x40, 0x00, 0x00, 0x00, 0x00, 0x78, 0x64, 0x62, 0x41, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01, 0x00, 0x00, 0x00, 0x00},
    {0x00, 0xf8, 0x04, 0x04, 0x24, 0x24, 0x24, 0x24, 0x24, 0x24, 0x24, 0x24, 0x04, 0x04, 0xf8, 0x00, 0x00, 0x07, 0x08, 0x08, 0x79, 0x29, 0x19, 0x09, 0x09, 0x09, 0x08, 0x08, 0x08, 0x08, 0x07, 0x00},
    {0xfc, 0x02, 0x01, 0x01, 0x01, 0x01, 0x99, 0x3d, 0xfd, 0xb9, 0x01, 0x01, 0x01, 0x01, 0x02, 0xfc, 0x3f, 0x40, 0x8c, 0x9e, 0x9f, 0x8f, 0x87, 0x80, 0x80, 0x87, 0x8f, 0x9f, 0x9e, 0x8c, 0x40, 0x3f},
    {0xfc, 0x02, 0x01, 0x01, 0xf9, 0xf9, 0xf9, 0xb9, 0xb9, 0xb9, 0xb9, 0x39, 0x39, 0x01, 0x02, 0xfc, 0x3f, 0x40, 0x80, 0x80, 0x9f, 0x9f, 0x9f, 0x83, 0x83, 0x83, 0x83, 0x80, 0x80, 0x80, 0x40, 0x3f},
};

static const uint8_t layer_digits[4][45] PROGMEM = {
    {0xf8, 0xf8, 0xf8, 0xff, 0xff, 0xff, 0x07, 0x07, 0x07, 0xff, 0xff, 0xff, 0xf8, 0xf8, 0xf8, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x03, 0x03, 0x03, 0x1f, 0x1f, 0x1f, 0x1c, 0x1c, 0x1c, 0x1f, 0x1f, 0x1f, 0x03, 0x03, 0x03},
    {0x00, 0x00, 0x00, 0x38, 0x38, 0x38, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1c, 0x1c, 0x1c, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x1c, 0x1c, 0x1c},
    {0x38, 0x38, 0x38, 0x3f, 0x3f, 0x3f, 0x07, 0x07, 0x07, 0xff, 0xff, 0xff, 0xf8, 0xf8, 0xf8, 0x80, 0x80, 0x80, 0xf0, 0xf0, 0xf0, 0x7e, 0x7e, 0x7e, 0x0f, 0x0f, 0x0f, 0x01, 0x01, 0x01, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x1c, 0x1c, 0x1c, 0x1c, 0x1c, 0x1c, 0x1c, 0x1c, 0x1c},
    {0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0xff, 0xff, 0xff, 0xf8, 0xf8, 0xf8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0e, 0x0e, 0x0e, 0xff, 0xff, 0xff, 0xf1, 0xf1, 0xf1, 0x1c, 0x1c, 0x1c, 0x1c, 0x1c, 0x1c, 0x1c, 0x1c, 0x1c, 0x1f, 0x1f, 0x1f, 0x03, 0x03, 0x03},
};

static const uint8_t gigipad_header[96] PROGMEM = {
    0xf0, 0x08, 0x08, 0x88, 0x98, 0x00, 0x00, 0x20, 0xe8, 0x00, 0x00, 0x00,
    0xf8, 0x48, 0x48, 0x48, 0x30, 0x00, 0x00, 0x20, 0xe8, 0x00, 0x00, 0x00,
    0x40, 0x40, 0x40, 0x40, 0x40, 0x00, 0xf8, 0x48, 0x48, 0x48, 0x30, 0x00,
    0xe0, 0x90, 0x88, 0x90, 0xe0, 0x00, 0xf8, 0x08, 0x08, 0x08, 0xf0, 0x00,
    0x01, 0x02, 0x02, 0x02, 0x03, 0x00, 0x00, 0x02, 0x03, 0x02, 0x00, 0x00,
    0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x03, 0x02, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x03, 0x00, 0x00, 0x00, 0x03, 0x00, 0x03, 0x02, 0x02, 0x02, 0x01, 0x00,

};

// Render a page-formatted monochrome bitmap at a sub-page vertical offset.
static void oled_shifted_icon(const uint8_t *bitmap, uint8_t width, uint8_t source_pages, uint8_t shift, uint8_t x_start) {
    for (uint8_t page = 0; page < 3; ++page) {
        for (uint8_t x = 0; x < width; ++x) {
            uint8_t current = page < source_pages ? pgm_read_byte(bitmap + page * width + x) : 0;
            uint8_t previous = page && page - 1 < source_pages ? pgm_read_byte(bitmap + (page - 1) * width + x) : 0;
            uint8_t pixels = (uint8_t)(current << shift) | (previous >> (8 - shift));
            oled_write_raw_byte(pixels, (uint16_t)(page + 2) * 128 + x_start + x);
        }
    }
}

bool oled_task_user(void) {
    uint8_t layer = get_highest_layer(layer_state | default_layer_state);
    uint8_t current = layer < 4 ? layer : 0;
    uint8_t icon = (icon_settings >> (current * 4)) & 15;
    if (icon >= 10) icon = 0;
    static const uint16_t speed_ms[4] PROGMEM = {350, 180, 100, 60};
    uint16_t interval = pgm_read_word(&speed_ms[get_field(22, 2)]);
    uint8_t frame = (timer_read32() / interval) % 20;
    uint8_t position = frame < 10 ? frame : 19 - frame;

    // Header and fine dividers, drawn into the OLED buffer.
    for (uint8_t x = 0; x < 128; ++x) {
        bool header = x >= 40 && x < 88;
        uint8_t upper = header ? pgm_read_byte(&gigipad_header[x - 40]) : 0;
        uint8_t lower = header ? pgm_read_byte(&gigipad_header[48 + x - 40]) : 0;
        oled_write_raw_byte(upper, x);
        oled_write_raw_byte(lower | 0x40, 128 + x);
        oled_write_raw_byte(0x40, 640 + x);
    }

    // Center 16x16 icon and 15x21 digit in the 30-pixel central area.
    oled_shifted_icon(&layer_icons[icon][0], 16, 2, 6, 24);
    oled_shifted_icon(&layer_digits[current][0], 15, 3, 3, 89);
    // A slim, vertically centered separator.
    oled_write_raw_byte(0xF0, 2 * 128 + 64);
    oled_write_raw_byte(0xFF, 3 * 128 + 64);
    oled_write_raw_byte(0xFF, 4 * 128 + 64);

    // Center the animation across the final two OLED pages.
    uint8_t animation = get_field(20, 2);
    for (uint8_t x = 0; x < 128; ++x) {
        uint8_t pixels = 0;
        uint8_t lower_pixels = 0;
        if (x >= 12 && x < 116) {
            uint8_t pos = x - 12;
            pixels = 0x80;  // fine track at y=55
            if (animation == 0 && pos >= position * 10 && pos < position * 10 + 5)
                pixels = 0xC0, lower_pixels = 0x01;
            else if (animation == 1 && pos <= position * 10 + 4)
                pixels = 0xC0, lower_pixels = 0x01;
            else if (animation == 2 && ((pos + frame * 5) % 24) < 7)
                pixels = 0xC0, lower_pixels = 0x01;
        }
        oled_write_raw_byte(pixels, 768 + x);
        oled_write_raw_byte(lower_pixels, 896 + x);
    }
    return false;
}

// Slider on Arduino A0 / F7. Volume is relative HID, not an absolute OS value.
// Seed on startup to avoid changing volume just by connecting the pad.
void keyboard_post_init_user(void) {
    settings = eeconfig_read_user();
    if ((settings & SETTINGS_MAGIC_MASK) != SETTINGS_MAGIC) {
        settings = default_settings();
        eeconfig_update_user(settings);
    }
    uint32_t stored_icons = eeconfig_read_kb();
    bool migrate_keymap = false;
    bool store_new_icons = false;
    if ((stored_icons & ICON_SETTINGS_MASK) == ICON_SETTINGS_MAGIC) {
        icon_settings = stored_icons;
    } else if ((stored_icons & ICON_SETTINGS_MASK) == LEGACY_ICON_SETTINGS_MAGIC) {
        icon_settings = upgrade_legacy_icon_settings(stored_icons);
        migrate_keymap = !(stored_icons & (1UL << 26));
        store_new_icons = true;
    } else {
        // Browser, music, code, video; volume on all layers.
        icon_settings = ICON_SETTINGS_MAGIC | 1UL | (2UL << 4) | (3UL << 8) | (4UL << 12);
        migrate_keymap = true;
        store_new_icons = true;
    }
    // One-time migration: move layer cycling to the left encoder push.
    // Free the original switch only if it still has the old default TG(1).
    if (migrate_keymap) {
        for (uint8_t layer = 0; layer < 4; ++layer) {
            if (dynamic_keymap_get_keycode(layer, 0, 0) == TG(1))
                dynamic_keymap_set_keycode(layer, 0, 0, KC_NO);
            dynamic_keymap_set_keycode(layer, 4, 0, QK_KB_0);
        }
        if (dynamic_keymap_get_encoder(3, 0, false) == KC_VOLD &&
            dynamic_keymap_get_encoder(3, 0, true) == KC_VOLU) {
            dynamic_keymap_set_encoder(3, 0, false, KC_LEFT);
            dynamic_keymap_set_encoder(3, 0, true, KC_RGHT);
        }
    }
    // Persist the new format after keymap migration, so interrupted upgrades
    // retry rather than silently skipping the requested changes.
    if (store_new_icons) eeconfig_update_kb(icon_settings);
    ws2812_init();
}

void housekeeping_task_user(void) {
    // Red signals an OLED I2C device that has failed three consecutive probes.
    // This does not claim to detect faults in the controller, slider, or LED.
    static uint16_t last_oled_probe;
    static uint8_t failures;
    static bool oled_fault;
    static uint8_t last_led_state = 0xff;
    if (timer_elapsed(last_oled_probe) >= 1000) {
        last_oled_probe = timer_read();
        if (i2c_ping_address(0x3c << 1, 10) == I2C_STATUS_SUCCESS) {
            failures = 0;
            oled_fault = false;
        } else {
            if (failures < 3) ++failures;
            if (failures >= 3) oled_fault = true;
        }
    }
    uint8_t layer = get_highest_layer(layer_state | default_layer_state);
    uint8_t led_state = oled_fault ? 4 : (layer < 4 ? layer : 3);
    if (led_state != last_led_state || led_needs_refresh) {
        // Palette excludes red: red remains reserved for the OLED error.
        static const uint8_t palette[16][3] PROGMEM = {
            {0, 192, 255}, {255, 85, 0}, {192, 0, 255}, {0, 255, 0},
            {0, 0, 255}, {0, 100, 255}, {0, 255, 160}, {0, 255, 255},
            {100, 0, 255}, {255, 0, 150}, {255, 70, 180}, {255, 160, 0},
            {255, 255, 0}, {140, 255, 0}, {255, 255, 255}, {0, 0, 0}
        };
        if (oled_fault) {
            ws2812_set_color(0, 24, 0, 0);
        } else {
            uint8_t color = get_field(led_state * 4, 4);
            uint8_t brightness = get_field(16, 4) * 4;
            uint8_t red = ((uint16_t)pgm_read_byte(&palette[color][0]) * brightness) / 255;
            uint8_t green = ((uint16_t)pgm_read_byte(&palette[color][1]) * brightness) / 255;
            uint8_t blue = ((uint16_t)pgm_read_byte(&palette[color][2]) * brightness) / 255;
            ws2812_set_color(0, red, green, blue);
        }
        ws2812_flush();
        last_led_state = led_state;
        led_needs_refresh = 0;
    }
    if (contrast_needs_refresh) {
        static const uint8_t contrast[4] PROGMEM = {32, 96, 160, 255};
        oled_set_brightness(pgm_read_byte(&contrast[get_field(24, 2)]));
        contrast_needs_refresh = 0;
    }
    enum { SLIDER_STEP = 64, SLIDER_HYSTERESIS = 8, SAMPLE_MS = 20, SEND_MS = 45 };
    static uint16_t last_sample, last_send;
    static int16_t anchor = -1;
    static int32_t filtered;
    static uint8_t previous_layer = 0xff, previous_mode = 0xff;
    if (timer_elapsed(last_sample) < SAMPLE_MS) return;
    last_sample = timer_read();
    int16_t reading = analogReadPin(F7);
    uint8_t slider_layer = layer < 4 ? layer : 0;
    uint8_t mode = slider_mode(slider_layer);
    if (anchor < 0 || previous_layer != slider_layer || previous_mode != mode) {
        anchor = reading;
        filtered = (int32_t)reading * 4;
        previous_layer = slider_layer;
        previous_mode = mode;
        return;
    }
    if (get_field(27, 1) || mode == 4) {
        // Re-seed while disabled, preventing a volume jump when re-enabled.
        anchor = reading;
        filtered = (int32_t)reading * 4;
        return;
    }
    // Quarter-step low-pass filter, with extra hysteresis around each step.
    filtered += reading - filtered / 4;
    int16_t position = filtered / 4;
    if (timer_elapsed(last_send) < SEND_MS) return;
    int8_t delta = position >= anchor + SLIDER_STEP + SLIDER_HYSTERESIS ? 1 :
                   position <= anchor - SLIDER_STEP - SLIDER_HYSTERESIS ? -1 : 0;
    if (!delta) return;
    anchor += delta * SLIDER_STEP;
    bool up = (delta > 0) != (get_field(26, 1) != 0);
    switch (mode) {
        case 0: tap_code(up ? KC_VOLU : KC_VOLD); break;
        case 1: tap_code(up ? KC_PGUP : KC_PGDN); break;
        case 2: tap_code(up ? KC_RGHT : KC_LEFT); break;
        case 3: tap_code16(up ? G(KC_EQL) : G(KC_MINS)); break;
        default: break;
    }
    last_send = timer_read();
}
