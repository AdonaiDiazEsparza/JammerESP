#include "boot_anim.h"

#include <Preferences.h>
#include <pgmspace.h>

static const char* BOOT_ANIM_NAMESPACE = "jammeresp";
static Preferences s_prefs;
static uint8_t s_sel = ANIM_RF_VILLAGE;
static bool s_open = false;

static void ensure_open(bool read_write) {
    if (!s_open) {
        s_prefs.begin(BOOT_ANIM_NAMESPACE, read_write);
        s_open = true;
    }
}

void boot_anim_begin(void) {
    ensure_open(false);
    uint8_t v = s_prefs.getUChar("anim", ANIM_RF_VILLAGE);
    if (v >= BOOT_ANIM_COUNT) {
        v = ANIM_RF_VILLAGE;
    }
    s_sel = v;
}

uint8_t boot_anim_selected(void) {
    return s_sel;
}

void boot_anim_set(uint8_t id) {
    if (id >= BOOT_ANIM_COUNT) {
        return;
    }
    s_sel = id;
    ensure_open(false);
    s_prefs.putUChar("anim", id);
}

const BootAnimDef* boot_anim_def(uint8_t id) {
    if (id >= BOOT_ANIM_COUNT) {
        id = ANIM_RF_VILLAGE;
    }
    return &BOOT_ANIMS[id];
}

const uint8_t* boot_anim_frame(uint8_t id, uint8_t frame) {
    const BootAnimDef* d = boot_anim_def(id);
    if (frame >= d->frame_count) {
        frame = 0;
    }
    return d->frames + ((uint16_t)frame * BOOT_ANIM_FRAME_BYTES);
}

uint16_t boot_anim_delay(uint8_t id, uint8_t frame) {
    const BootAnimDef* d = boot_anim_def(id);
    if (frame >= d->frame_count) {
        frame = 0;
    }
    return pgm_read_word(d->delays_ms + frame);
}
