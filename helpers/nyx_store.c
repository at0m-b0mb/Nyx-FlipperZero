#include "nyx_store.h"
#include "nyx_logic.h"
#include "ir_sense.h"

#include <furi.h>
#include <storage/storage.h>
#include <toolbox/saved_struct.h>

#define NYX_SETTINGS_PATH    APP_DATA_PATH("settings.bin")
#define NYX_SETTINGS_MAGIC   0x4E // 'N'
#define NYX_SETTINGS_VERSION 3 // 3: explicit record, so the runtime struct may grow again

/* The record is its own layout on purpose. v1.2 wrote the live struct, so
 * adding `intro` changed the size, saved_struct rejected every v1.1 file and
 * every setting silently reset. The decoder now names each field, which means
 * the runtime struct can gain a field without touching the file at all. */

static void nyx_store_ensure_dir(void) {
    Storage* storage = furi_record_open(RECORD_STORAGE);
    storage_common_mkdir(storage, STORAGE_APP_DATA_PATH_PREFIX);
    furi_record_close(RECORD_STORAGE);
}

void nyx_store_settings_save(const NyxSettings* s) {
    furi_assert(s);
    const uint8_t raw[NYX_SETTINGS_BYTES] = {
        s->mode_index,
        s->sensitivity_index,
        s->probe_pin_index,
        s->sound,
        s->vibro,
        s->led,
        s->intro,
    };
    nyx_store_ensure_dir();
    saved_struct_save(
        NYX_SETTINGS_PATH, raw, sizeof(raw), NYX_SETTINGS_MAGIC, NYX_SETTINGS_VERSION);
}

void nyx_store_settings_load(NyxSettings* s) {
    furi_assert(s);

    uint8_t raw[NYX_SETTINGS_BYTES];
    const uint8_t pin_count = ir_sense_probe_pin_count();

    if(saved_struct_load(NYX_SETTINGS_PATH, raw, sizeof(raw), NYX_SETTINGS_MAGIC, 3) &&
       nyx_settings_from_bytes(raw, sizeof(raw), 3, s, pin_count)) {
        return;
    }
    if(saved_struct_load(NYX_SETTINGS_PATH, raw, sizeof(raw), NYX_SETTINGS_MAGIC, 2) &&
       nyx_settings_from_bytes(raw, sizeof(raw), 2, s, pin_count)) {
        return;
    }

    uint8_t v1[NYX_SETTINGS_BYTES - 1];
    if(saved_struct_load(NYX_SETTINGS_PATH, v1, sizeof(v1), NYX_SETTINGS_MAGIC, 1)) {
        nyx_settings_from_bytes(v1, sizeof(v1), 1, s, pin_count);
    }
}
