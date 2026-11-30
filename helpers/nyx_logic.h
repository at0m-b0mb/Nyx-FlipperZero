
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nyx_store.h"

/* Nyx's decision logic, split out of ir_sense.c so a host can test it with no
 * HAL, no toolchain and no device: `sh tests/run.sh`. Nothing here touches a
 * peripheral; every function depends on its arguments alone.
 *
 * The two paths, briefly. The onboard receiver is a demodulating part: a 38 kHz
 * band-pass plus AGC, built to pull remote codes out of a sunlit room. That
 * filter throws steady light away, so onboard mode sees PULSED sources only and
 * a clean zero there is not a clean room. Probe mode is a bare phototransistor
 * on an ADC pin: no filter and no AGC, so it reads steady light and can tell a
 * DC illuminator from a mains-flickering lamp by its ripple. Both are
 * listen-only. */

/* Trend history: the live sample plus the three the arrow compares against.
 * This was a 64 sample ring left over from a sparkline that no longer exists,
 * so 60 bytes rode in every IrStats copy, ten times a second, for history
 * nothing read. */
#define NYX_TRACE_LEN 4u
#define NYX_TREND_LAG 3u

/* Ripple below this is indistinguishable from ADC noise, so we call it steady. */
#define NYX_RIPPLE_FLOOR_MV 25u

/* Presence needs persistence, not one loud window.
 *
 * Thresholding a single window is wrong in both directions. Measured over 15 s
 * with a dome camera's illuminator in front of the receiver: 143 of 155 windows
 * read exactly zero and four read 10 to 15 percent of full scale, and a
 * per-window threshold turns those four blips into four separate alarms. One
 * bit per window in a shift register; assert once ASSERT_HITS of the last
 * HISTORY_BITS cleared the floor, release only when the whole window is silent.
 * Hysteretic by construction, no timer to tune, no clock in it to wrap. */
#define NYX_PRESENCE_HISTORY_BITS 16u
#define NYX_PRESENCE_ASSERT_HITS  3u

typedef enum {
    IrSenseModeAuto, // probe if one is plugged in, else onboard
    IrSenseModeOnboard,
    IrSenseModeProbe,
} IrSenseMode;

typedef enum {
    IrSenseErrorNone,
    IrSenseErrorIrBusy, // another IR app holds the receiver
    IrSenseErrorNoProbe, // probe mode forced, but nothing is on the pin
    IrSenseErrorAdcBusy, // could not take the ADC
} IrSenseError;

/* What the emitter looks like, once we can see it well enough to say. */
typedef enum {
    IrSourceNone,
    IrSourceSteady, /**< flat DC light, the night-vision illuminator signature */
    IrSourceFlicker, /**< ~100/120 Hz, mains-driven lamp, almost never a camera */
    IrSourcePulsed, /**< fast modulation, remote, beacon or a PWM'd illuminator */
} IrSourceKind;

typedef struct {
    uint16_t history; // one bit per window, newest in bit 0
    bool asserted;
} NyxPresence;

typedef struct {
    bool armed;
    IrSenseError error;
    IrSenseMode active_mode; // never Auto, what Auto actually resolved to
    bool probe_present; // a probe was detected on the pin

    bool present; // something is emitting IR right now
    uint8_t level; // 0..100 smoothed signal strength
    uint8_t peak; // 0..100 strongest since reset
    int8_t trend; // -1 falling, 0 flat, +1 rising, the "getting warmer" cue
    IrSourceKind kind;
    uint32_t hits; // distinct detections since reset

    /* Probe telemetry (0 in onboard mode) */
    uint16_t baseline_mv; // ambient null point captured when the sweep armed
    uint16_t raw_mv; // what the pin reads right now
    uint16_t ripple_mv; // peak-to-peak within the last window
    uint16_t freq_hz; // dominant ripple frequency, when there is one

    /* Onboard telemetry (0 in probe mode) */
    uint32_t edges_per_sec; // receiver output transitions, the activity metric

    uint8_t trace[NYX_TRACE_LEN]; // ring buffer of recent level
    uint8_t trace_head; // index of the newest sample
} IrStats;

bool nyx_presence_update(NyxPresence* l, uint32_t value, uint32_t rise);
uint8_t nyx_level_smooth(uint8_t prev, uint8_t raw);
uint8_t nyx_onboard_raw(
    uint32_t edges_per_sec,
    uint32_t full_scale_eps,
    uint32_t mark_us,
    uint32_t window_us);
uint8_t nyx_probe_level(uint32_t excess_mv, uint32_t full_scale_mv);
IrSourceKind nyx_classify_kind(bool present, uint16_t ripple_mv, uint16_t freq_hz);
void nyx_stats_clear(IrStats* st);
void nyx_stats_commit(IrStats* st, uint8_t level, bool present, uint32_t now_tick);
void nyx_settings_clamp(NyxSettings* s, uint8_t pin_count);
