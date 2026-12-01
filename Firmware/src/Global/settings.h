#pragma once

#include <Arduino.h>
#include <RF24.h>

typedef struct {
    uint8_t oled_contrast;     // 0 = Low, 1 = Med, 2 = High
    uint8_t rf_pa_level;       // 0 = MIN, 1 = LOW, 2 = HIGH, 3 = MAX (loopback tests)
    uint8_t default_channel;   // 0..125
    uint8_t spectrum_samples;  // 5, 10, 20, 40
    uint8_t jam_pa_level;      // 0 = MIN, 1 = LOW, 2 = HIGH, 3 = MAX (jammer d3vk0)
    uint8_t ble_mode;          // 0..5 modo BlueSpoof (Apple/Android/Windows/Samsung/ALL/Matter)
} device_settings_t;

extern device_settings_t device_settings;

void settingsLoad(void);
void settingsSave(void);
void settingsReset(void);
uint8_t settingsContrastByte(uint8_t level);
rf24_pa_dbm_e settingsPaLevelEnum(uint8_t level);
