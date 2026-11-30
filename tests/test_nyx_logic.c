
/* Host tests for helpers/nyx_logic.c. No HAL, no toolchain: `sh tests/run.sh`. */
#include "nyx_logic.h"

#include <stdio.h>
#include <string.h>

static int checks;
static int fails;

static void ok(int cond, const char* what, long want, long got) {
    checks++;
    if(!cond) {
        printf("FAIL %s: want %ld got %ld\n", what, want, got);
        fails++;
    }
}

typedef struct {
    NyxPresence latch;
    const uint32_t* values;
    size_t i;
} LatchRun;

static long latch_step(void* ctx) {
    LatchRun* r = ctx;
    const uint32_t v = r->values[r->i++];
    return nyx_presence_update(&r->latch, v, 5u) ? 1 : 0;
}

static void seq(const char* what, const long* want, size_t n, long (*step)(void*), void* ctx) {
    for(size_t i = 0; i < n; i++) {
        const long got = step(ctx);
        checks++;
        if(got != want[i]) {
            printf("FAIL %s[%zu]: want %ld got %ld\n", what, i, want[i], got);
            fails++;
            return;
        }
    }
}

/* One blip never latches; three hits in sixteen windows do, and the latch
 * needs a full sixteen silent windows to let go. */
static void test_presence(void) {
    static const uint32_t inputs[40] = {
        0, 40, 0, 0, 0, 0, 40, 40, 40, 40, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40};
    static const long want[40] = {
        0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1};

    LatchRun r = {.values = inputs};
    seq("presence", want, 40, latch_step, &r);
    ok(r.latch.history == 0x03FF, "presence history bits", 0x3FF, r.latch.history);
}

typedef struct {
    uint8_t value;
    uint8_t raw;
} SmoothRun;

static long smooth_step(void* ctx) {
    SmoothRun* r = ctx;
    r->value = nyx_level_smooth(r->value, r->raw);
    return r->value;
}

static void test_smooth(void) {
    static const long attack[8] = {75, 93, 98, 99, 99, 99, 99, 99};
    static const long decay[8] = {87, 76, 66, 57, 49, 42, 36, 31};

    SmoothRun a = {.value = 0, .raw = 100};
    seq("attack", attack, 8, smooth_step, &a);

    SmoothRun d = {.value = 100, .raw = 0};
    seq("decay", decay, 8, smooth_step, &d);
}

static void test_levels(void) {
    ok(nyx_onboard_raw(0, 400, 0, 100000) == 0, "idle", 0, 0);
    ok(nyx_onboard_raw(20, 400, 0, 100000) == 5, "eps floor high", 5, 0);
    ok(nyx_onboard_raw(60, 1200, 0, 100000) == 5, "eps floor med", 5, 0);
    ok(nyx_onboard_raw(150, 3000, 0, 100000) == 5, "eps floor low", 5, 0);
    ok(nyx_onboard_raw(0, 400, 50000, 100000) == 50, "duty wins", 50, 0);
    ok(nyx_onboard_raw(400, 400, 100000, 100000) == 100, "clamped", 100, 0);

    ok(nyx_probe_level(0, 150) == 0, "probe idle", 0, 0);
    ok(nyx_probe_level(15, 150) == 10, "probe 10 pct", 10, 0);
    ok(nyx_probe_level(75, 150) == 50, "probe 50 pct", 50, 0);
    ok(nyx_probe_level(200, 1500) == 13, "probe 13 pct", 13, 0);
    ok(nyx_probe_level(3000, 1500) == 100, "probe clamped", 100, 0);

    ok(nyx_classify_kind(false, 0, 0) == IrSourceNone, "absent", IrSourceNone, 0);
    ok(nyx_classify_kind(true, 25, 0) == IrSourceSteady, "steady", IrSourceSteady, 0);
    ok(nyx_classify_kind(true, 26, 70) == IrSourceFlicker, "flicker low", IrSourceFlicker, 0);
    ok(nyx_classify_kind(true, 26, 150) == IrSourceFlicker, "flicker high", IrSourceFlicker, 0);
    ok(nyx_classify_kind(true, 26, 69) == IrSourcePulsed, "pulsed low", IrSourcePulsed, 0);
    ok(nyx_classify_kind(true, 26, 151) == IrSourcePulsed, "pulsed high", IrSourcePulsed, 0);
}

static void test_stats(void) {
    IrStats st;
    memset(&st, 0xAA, sizeof(st)); // catch a missed field in clear
    nyx_stats_clear(&st);
    ok(st.peak == 0 && st.hits == 0 && st.trace_head == 0, "clear", 0, (long)st.peak);

    nyx_stats_commit(&st, 20, false, 1);
    ok(st.hits == 0, "no hit while absent", 0, (long)st.hits);
    nyx_stats_commit(&st, 30, true, 2);
    nyx_stats_commit(&st, 40, true, 3);
    ok(st.hits == 1, "one hit on the rising edge", 1, (long)st.hits);
    ok(st.peak == 40, "peak tracks the max", 40, (long)st.peak);
    ok(st.present == true, "present", 1, st.present);

    nyx_stats_commit(&st, 10, false, 4);
    nyx_stats_commit(&st, 35, true, 5);
    ok(st.hits == 2, "second rising edge", 2, (long)st.hits);
    ok(st.peak == 40, "peak survives a dip", 40, (long)st.peak);
    ok(st.kind == IrSourceNone, "absent kind", IrSourceNone, st.kind);

    /* Clear must wipe every slot the trend can read, or a stale sample decides
     * the arrow after a reset. */
    IrStats fresh;
    memset(&fresh, 0xFF, sizeof(fresh));
    nyx_stats_clear(&fresh);
    ok(sizeof(fresh.trace) == 4, "trace is four deep", 4, (long)sizeof(fresh.trace));

    /* Trend compares three windows back, not one. */
    IrStats tr;
    nyx_stats_clear(&tr);
    nyx_stats_commit(&tr, 0, false, 1);
    nyx_stats_commit(&tr, 20, false, 2);
    nyx_stats_commit(&tr, 40, false, 3);
    nyx_stats_commit(&tr, 10, false, 4);
    nyx_stats_commit(&tr, 10, false, 5);
    ok(tr.trend == 1, "trend vs three back", 1, tr.trend);
    nyx_stats_commit(&tr, 10, false, 6);
    ok(tr.trend == -1, "trend vs 20", -1, tr.trend);
}

static void test_clamp(void) {
    NyxSettings s = {
        .mode_index = 9,
        .sensitivity_index = 7,
        .probe_pin_index = 5,
        .sound = 0x41,
        .vibro = 0,
        .led = 0x80,
        .intro = 0,
    };
    nyx_settings_clamp(&s, 6);
    ok(s.mode_index == 0, "mode clamped", 0, s.mode_index);
    ok(s.sensitivity_index == 1, "sensitivity clamped", 1, s.sensitivity_index);
    ok(s.probe_pin_index == 5, "pin kept", 5, s.probe_pin_index);
    ok(s.sound == 1 && s.vibro == 0 && s.led == 1, "bool normalised", 1, s.sound);

    s.probe_pin_index = 6;
    nyx_settings_clamp(&s, 6);
    ok(s.probe_pin_index == 0, "pin over count", 0, s.probe_pin_index);

    s.probe_pin_index = 3;
    nyx_settings_clamp(&s, 0);
    ok(s.probe_pin_index == 0, "pin with empty table", 0, s.probe_pin_index);
}

static void test_record(void) {
    NyxSettings d = {
        .mode_index = 0,
        .sensitivity_index = 1,
        .probe_pin_index = 0,
        .sound = 1,
        .vibro = 1,
        .led = 1,
        .intro = 1,
    };

    /* v1 is six bytes with no intro and carries the caller's intro forward. */
    const uint8_t v1[6] = {2, 0, 3, 0, 1, 1};
    NyxSettings out = d;
    ok(nyx_settings_from_bytes(v1, 6, 1, &out, 6) == true, "v1 accepted", 1, 1);
    ok(out.mode_index == 2 && out.probe_pin_index == 3, "v1 carried", 2, out.mode_index);
    ok(out.sound == 0 && out.led == 1, "v1 flags", 0, out.sound);
    ok(out.intro == 1, "v1 keeps the default intro", 1, out.intro);

    /* v2 and v3 are seven bytes. Garbage is clamped, not trusted. */
    const uint8_t v3[7] = {0xFF, 0xFF, 0xFF, 0x41, 0, 0x80, 2};
    out = d;
    ok(nyx_settings_from_bytes(v3, 7, 3, &out, 6) == true, "v3 accepted", 1, 1);
    ok(out.mode_index == 0 && out.sensitivity_index == 1, "v3 clamped", 0, out.mode_index);
    ok(out.probe_pin_index == 0 && out.sound == 1 && out.intro == 1, "v3 bytes", 0, out.probe_pin_index);

    out = d;
    ok(nyx_settings_from_bytes(v3, 5, 3, &out, 6) == false, "short v3 rejected", 0, 0);
    ok(out.sensitivity_index == 1, "rejected leaves output alone", 1, out.sensitivity_index);
    ok(nyx_settings_from_bytes(v1, 6, 9, &out, 6) == false, "unknown version rejected", 0, 0);
}

int main(void) {
    test_record();
    test_presence();
    test_smooth();
    test_levels();
    test_stats();
    test_clamp();

    printf("%d checks, %d failures\n", checks, fails);
    return fails ? 1 : 0;
}
