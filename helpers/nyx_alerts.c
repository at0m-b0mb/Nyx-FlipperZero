#include "nyx_alerts.h"
#include "../nyx_i.h"

/* The RGB LED only exposes full-on / full-off per channel, so "violet" is
 * red+blue (magenta), the closest the hardware can get to Nyx's night theme. */
static const NotificationSequence seq_led_violet = {
    &message_red_255,
    &message_blue_255,
    &message_delay_100,
    &message_red_0,
    &message_blue_0,
    NULL,
};
static const NotificationSequence seq_led_violet_blink = {
    &message_red_255,
    &message_blue_255,
    &message_delay_10,
    &message_red_0,
    &message_blue_0,
    NULL,
};
static const NotificationSequence seq_led_green_blip = {
    &message_green_255,
    &message_delay_50,
    &message_green_0,
    NULL,
};
static const NotificationSequence seq_vibro_short = {
    &message_vibro_on,
    &message_delay_50,
    &message_vibro_off,
    NULL,
};
static const NotificationSequence seq_snd_found = {
    &message_note_c5,
    &message_delay_50,
    &message_note_e5,
    &message_delay_50,
    &message_note_g5,
    &message_delay_50,
    &message_sound_off,
    NULL,
};
static const NotificationSequence seq_snd_gone = {
    &message_note_g4,
    &message_delay_50,
    &message_sound_off,
    NULL,
};
static const NotificationSequence seq_snd_click = {
    &message_note_c7,
    &message_delay_10,
    &message_sound_off,
    NULL,
};

void nyx_notify_found(NyxApp* app) {
    furi_assert(app);
    if(app->settings.led) notification_message(app->notifications, &seq_led_violet);
    if(app->settings.vibro) notification_message(app->notifications, &seq_vibro_short);
    if(app->settings.sound) notification_message(app->notifications, &seq_snd_found);
}

void nyx_notify_gone(NyxApp* app) {
    furi_assert(app);
    if(app->settings.led) notification_message(app->notifications, &seq_led_green_blip);
    if(app->settings.sound) notification_message(app->notifications, &seq_snd_gone);
}

void nyx_notify_click(NyxApp* app) {
    furi_assert(app);
    if(app->settings.sound) notification_message(app->notifications, &seq_snd_click);
}

void nyx_notify_present_led(NyxApp* app) {
    furi_assert(app);
    if(app->settings.led) notification_message(app->notifications, &seq_led_violet_blink);
}
