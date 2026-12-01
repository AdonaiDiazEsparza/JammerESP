// Generado por tools/gen_anims.py - no editar a mano.
#pragma once

#include <stdint.h>

#define BOOT_ANIM_WIDTH 128
#define BOOT_ANIM_HEIGHT 64
#define BOOT_ANIM_FRAME_BYTES 1024
#define BOOT_ANIM_COUNT 2

struct BootAnimDef {
  const char *title;
  uint8_t frame_count;
  const uint8_t *frames;
  const uint16_t *delays_ms;
};

extern const BootAnimDef BOOT_ANIMS[BOOT_ANIM_COUNT];

enum BootAnimId : uint8_t {
  ANIM_RF_VILLAGE = 0,
  ANIM_APTVILLAGE = 1
};

