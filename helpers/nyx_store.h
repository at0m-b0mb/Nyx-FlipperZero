
#pragma once

#include <stdint.h>

/* Settings persistence. The record is the user's choices and nothing else:
 * every field is a uint8_t, including the flags, because this is written to and
 * read back from a card anyone can edit. A _Bool holding anything other than 0
 * or 1 is undefined the moment it is read, so a "normalise on load" step
 * written against one is dead code the compiler may delete. Plain bytes make
 * the clamp real. */
typedef struct NyxSettings {
    uint8_t mode_index; // 0 Auto, 1 Onboard, 2 Probe (IrSenseMode order)
    uint8_t sensitivity_index; // 0 High, 1 Medium, 2 Low
    uint8_t probe_pin_index; // index into ir_sense_probe_pins()
    uint8_t sound;
    uint8_t vibro;
    uint8_t led;
    uint8_t intro; // play the boot animation (off = straight to the menu)
} NyxSettings;

void nyx_store_settings_save(const NyxSettings* s);
void nyx_store_settings_load(NyxSettings* s); // leaves *s untouched if none on disk
