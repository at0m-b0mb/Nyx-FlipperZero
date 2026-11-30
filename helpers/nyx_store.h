
#pragma once

#include <stdbool.h>
#include <stddef.h>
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

#define NYX_SETTINGS_BYTES 7 // frozen on disk record, v2 and up

/* Decode a raw record. Version 1 is six bytes and predates `intro`; 2 and 3 are
 * seven. Fields arrive as the caller's defaults (notably `intro`) and are
 * clamped before being returned, so a card cannot index an array. Returns false
 * and leaves *out alone on a bad length or an unknown version. */
bool nyx_settings_from_bytes(
    const uint8_t* raw,
    size_t len,
    uint8_t version,
    NyxSettings* out,
    uint8_t pin_count);

void nyx_store_settings_save(const NyxSettings* s);
void nyx_store_settings_load(NyxSettings* s); // leaves *s untouched if none on disk
