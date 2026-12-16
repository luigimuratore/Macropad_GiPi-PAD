#include "quantum.h"
#include "wait.h"

// Numbers below are MCU pin names, not the Arduino labels.
static const pin_t rows[4] = {D4, C6, D7, B5}; // Arduino 4, 5, 6, 9
static const pin_t cols[4] = {E6, B4, B6, B2}; // Arduino 7, 8, 10, 16
static const pin_t buttons[2] = {F6, F5}; // A1: encoder 1; A2: encoder 2

void matrix_init_custom(void) {
    for (uint8_t r = 0; r < 4; ++r) gpio_set_pin_input(rows[r]);
    for (uint8_t c = 0; c < 4; ++c) gpio_set_pin_input_high(cols[c]);
    for (uint8_t i = 0; i < 2; ++i) gpio_set_pin_input_high(buttons[i]);
}

bool matrix_scan_custom(matrix_row_t current_matrix[]) {
    bool changed = false;
    for (uint8_t r = 0; r < 4; ++r) {
        matrix_row_t sample = 0;
        gpio_write_pin_low(rows[r]);
        gpio_set_pin_output(rows[r]);
        wait_us(30);
        for (uint8_t c = 0; c < 4; ++c) {
            if (!gpio_read_pin(cols[c])) sample |= (matrix_row_t)1 << c;
        }
        gpio_set_pin_input(rows[r]);
        if (sample != current_matrix[r]) { current_matrix[r] = sample; changed = true; }
    }
    matrix_row_t sample = 0;
    for (uint8_t i = 0; i < 2; ++i) {
        if (!gpio_read_pin(buttons[i])) sample |= (matrix_row_t)1 << i;
    }
    if (sample != current_matrix[4]) { current_matrix[4] = sample; changed = true; }
    return changed;
}
