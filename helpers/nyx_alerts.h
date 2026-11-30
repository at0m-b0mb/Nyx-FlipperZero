#pragma once

/* Notification feedback for the sweep, each gated by its own setting. The
 * sequences live here rather than in nyx.c so the lifecycle file stays
 * lifecycle only. */

typedef struct NyxApp NyxApp;

void nyx_notify_found(NyxApp* app); // an emitter just appeared
void nyx_notify_gone(NyxApp* app); // it dropped out
void nyx_notify_click(NyxApp* app); // single geiger tick
void nyx_notify_present_led(NyxApp* app); // steady "locked" blink
