#include "../nyx_i.h"

/* The setup screen keeps its own ADC handle — the sweep worker is stopped
 * whenever this scene is on top, so there is no contention. */
void nyx_scene_probe_on_enter(void* context) {
    NyxApp* app = context;

    app->probe_tick = 0;
    app->probe_meter = NULL;
    app->probe_detected = ir_sense_probe_detect(app->settings.probe_pin_index);
    app->probe_meter = ir_probe_meter_alloc(app->settings.probe_pin_index);
    probe_view_reset(app->probe_view); // page 1, no peak carried over

    /* Seed the pin labels immediately. The reset blanks them, and the first
     * tick is a whole frame away, so without this the wiring page opens
     * showing a pin that does not exist ("E      p0"). */
    if(ir_sense_probe_pin_count() == 0) {
        view_dispatcher_switch_to_view(app->view_dispatcher, NyxViewProbe);
        return;
    }
    const IrProbePin* pins = ir_sense_probe_pins();
    uint8_t idx = app->settings.probe_pin_index;
    if(idx >= ir_sense_probe_pin_count()) idx = 0;
    probe_view_update(
        app->probe_view, pins[idx].name, pins[idx].header_number, app->probe_detected, 0);

    view_dispatcher_switch_to_view(app->view_dispatcher, NyxViewProbe);
}

bool nyx_scene_probe_on_event(void* context, SceneManagerEvent event) {
    NyxApp* app = context;
    bool consumed = false;

    if(event.type == SceneManagerEventTypeTick) {
        app->probe_tick++;

        /* Re-run the pull-up test about once a second, so the screen follows
         * along while you are actually wiring the thing up. It briefly takes
         * the pin out of analog mode, which is why it is not on every tick. */
        if(app->probe_tick % 10u == 0u) {
            app->probe_detected = ir_sense_probe_detect(app->settings.probe_pin_index);
        }

        const IrProbePin* pins = ir_sense_probe_pins();
        uint8_t idx = app->settings.probe_pin_index;
        if(idx >= ir_sense_probe_pin_count()) idx = 0;

        probe_view_update(
            app->probe_view,
            pins[idx].name,
            pins[idx].header_number,
            app->probe_detected,
            app->probe_meter ? ir_probe_meter_read_mv(app->probe_meter) : 0);
        probe_view_tick(app->probe_view);
        consumed = true;
    }
    return consumed;
}

void nyx_scene_probe_on_exit(void* context) {
    NyxApp* app = context;
    if(app->probe_meter) {
        ir_probe_meter_free(app->probe_meter);
        app->probe_meter = NULL;
    }
}
