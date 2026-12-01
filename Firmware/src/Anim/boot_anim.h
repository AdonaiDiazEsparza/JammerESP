#pragma once

#include "generated/anims_data.h"

// Carga la animacion elegida desde NVS (namespace "jammeresp").
// Default: ANIM_RF_VILLAGE.
void boot_anim_begin(void);
uint8_t boot_anim_selected(void);
void boot_anim_set(uint8_t id);

const BootAnimDef* boot_anim_def(uint8_t id);
const uint8_t* boot_anim_frame(uint8_t id, uint8_t frame);
uint16_t boot_anim_delay(uint8_t id, uint8_t frame);
