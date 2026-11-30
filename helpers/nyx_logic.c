
#include "nyx_logic.h"

#include <string.h>

#ifndef UNUSED
#define UNUSED(x) (void)(x)
#endif

/* ---------------- presence ---------------- */

bool nyx_presence_update(NyxPresence* l, uint32_t value, uint32_t rise) {
    l->history = (uint16_t)((l->history << 1) | (value >= rise ? 1u : 0u));
    const uint8_t hits = (uint8_t)__builtin_popcount(l->history);

    if(hits >= NYX_PRESENCE_ASSERT_HITS) {
        l->asserted = true;
    } else if(hits == 0) {
        l->asserted = false; // only true silence clears it
    }
    return l->asserted;
}

/* Fast attack, slow release. A symmetric EMA collapses the meter between
 * bursts, so the ring empties while you are still pointing at the source. */
uint8_t nyx_level_smooth(uint8_t prev, uint8_t raw) {
    if(raw > prev) return (uint8_t)((prev + 3u * raw) / 4u);
    return (uint8_t)((prev * 7u + raw) / 8u);
}

/* Full-scale is a percentage of the sensitivity's scale. A receiver holding its
 * output asserted is a strong reading even with few edges, so take whichever of
 * edge rate or asserted time says louder. */
uint8_t nyx_onboard_raw(
    uint32_t edges_per_sec,
    uint32_t full_scale_eps,
    uint32_t mark_us,
    uint32_t window_us) {
    uint32_t activity = (edges_per_sec * 100u) / full_scale_eps;
    if(activity > 100u) activity = 100u;

    uint32_t duty = (mark_us * 100u) / window_us;
    if(duty > 100u) duty = 100u;

    return (uint8_t)(activity > duty ? activity : duty);
}

uint8_t nyx_probe_level(uint32_t excess_mv, uint32_t full_scale_mv) {
    uint32_t level = (excess_mv * 100u) / full_scale_mv;
    return (uint8_t)(level > 100u ? 100u : level);
}

/* Flat DC is the night-vision signature, mains ripple is a lamp, anything else
 * that modulated fast enough to clear the floor is pulsed. */
IrSourceKind nyx_classify_kind(bool present, uint16_t ripple_mv, uint16_t freq_hz) {
    if(!present) return IrSourceNone;
    if(ripple_mv <= NYX_RIPPLE_FLOOR_MV) return IrSourceSteady;
    if(freq_hz >= 70u && freq_hz <= 150u) return IrSourceFlicker;
    return IrSourcePulsed;
}

/* ---------------- stats ---------------- */

void nyx_stats_clear(IrStats* st) {
    st->present = false;
    st->level = 0;
    st->peak = 0;
    st->trend = 0;
    st->kind = IrSourceNone;
    st->hits = 0;
    st->raw_mv = 0;
    st->ripple_mv = 0;
    st->freq_hz = 0;
    st->edges_per_sec = 0;
    st->trace_head = 0;
    memset(st->trace, 0, sizeof(st->trace));
}

/* Push one level sample and derive peak, trend and hit count. The caller holds
 * the mutex. The reference is the level NYX_TREND_LAG windows back, which is
 * what makes the "getting warmer" arrow mean something while you pan. */
void nyx_stats_commit(IrStats* st, uint8_t level, bool present, uint32_t now_tick) {
    const uint8_t prev_head = st->trace_head;
    const uint8_t ref_idx =
        (uint8_t)((prev_head + NYX_TRACE_LEN - NYX_TREND_LAG) % NYX_TRACE_LEN);
    const uint8_t ref = st->trace[ref_idx];

    st->level = level;
    if(level > st->peak) st->peak = level;

    if(level > ref + 3) {
        st->trend = 1;
    } else if(ref > level + 3) {
        st->trend = -1;
    } else {
        st->trend = 0;
    }

    if(present) {
        UNUSED(now_tick);
        if(!st->present) st->hits++;
    }
    st->present = present;

    st->trace_head = (uint8_t)((st->trace_head + 1u) % NYX_TRACE_LEN);
    st->trace[st->trace_head] = level;
}

/* ---------------- settings ---------------- */

/* Never trust a file to index an array or drive a HAL enum. */
void nyx_settings_clamp(NyxSettings* s, uint8_t pin_count) {
    if(s->mode_index > IrSenseModeProbe) s->mode_index = IrSenseModeAuto;
    if(s->sensitivity_index > 2) s->sensitivity_index = 1;
    if(pin_count == 0 || s->probe_pin_index >= pin_count) s->probe_pin_index = 0;
    s->sound = !!s->sound;
    s->vibro = !!s->vibro;
    s->led = !!s->led;
    s->intro = !!s->intro;
}

bool nyx_settings_from_bytes(
    const uint8_t* raw,
    size_t len,
    uint8_t version,
    NyxSettings* out,
    uint8_t pin_count) {
    if(!raw || !out) return false;

    NyxSettings s = *out;
    if(version == 2 || version == 3) {
        if(len != NYX_SETTINGS_BYTES) return false;
        s.mode_index = raw[0];
        s.sensitivity_index = raw[1];
        s.probe_pin_index = raw[2];
        s.sound = raw[3];
        s.vibro = raw[4];
        s.led = raw[5];
        s.intro = raw[6];
    } else if(version == 1) {
        if(len != NYX_SETTINGS_BYTES - 1) return false;
        s.mode_index = raw[0];
        s.sensitivity_index = raw[1];
        s.probe_pin_index = raw[2];
        s.sound = raw[3];
        s.vibro = raw[4];
        s.led = raw[5];
    } else {
        return false;
    }

    nyx_settings_clamp(&s, pin_count);
    *out = s;
    return true;
}
