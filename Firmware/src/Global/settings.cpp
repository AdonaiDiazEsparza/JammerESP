#include "settings.h"
#include <Preferences.h>

static const char* NVS_NAMESPACE = "jammeresp";

device_settings_t device_settings = {
    2,   // High contrast
    1,   // RF24_PA_LOW for safe default test power
    45,  // Default channel 45 (2445 MHz)
    20,  // 20 RPD samples per channel
    3,   // Jammer PA_MAX
    0    // BLE spoof Apple mode
};

void settingsLoad(void) {
    Preferences prefs;
    if (!prefs.begin(NVS_NAMESPACE, true)) {
        return;
    }

    device_settings.oled_contrast = prefs.getUChar("contrast", 2);
    if (device_settings.oled_contrast > 2) {
        device_settings.oled_contrast = 2;
    }

    device_settings.rf_pa_level = prefs.getUChar("pa_lvl", 1);
    if (device_settings.rf_pa_level > 3) {
        device_settings.rf_pa_level = 1;
    }

    device_settings.default_channel = prefs.getUChar("def_ch", 45);
    if (device_settings.default_channel > 125) {
        device_settings.default_channel = 45;
    }

    uint8_t samples = prefs.getUChar("spec_smp", 20);
    if (samples != 5 && samples != 10 && samples != 20 && samples != 40) {
        samples = 20;
    }
    device_settings.spectrum_samples = samples;

    device_settings.jam_pa_level = prefs.getUChar("jam_pa", 3);
    if (device_settings.jam_pa_level > 3) {
        device_settings.jam_pa_level = 3;
    }

    device_settings.ble_mode = prefs.getUChar("ble_mode", 0);
    if (device_settings.ble_mode > 5) {
        device_settings.ble_mode = 0;
    }

    prefs.end();
}

void settingsSave(void) {
    Preferences prefs;
    if (!prefs.begin(NVS_NAMESPACE, false)) {
        return;
    }

    prefs.putUChar("contrast", device_settings.oled_contrast);
    prefs.putUChar("pa_lvl", device_settings.rf_pa_level);
    prefs.putUChar("def_ch", device_settings.default_channel);
    prefs.putUChar("spec_smp", device_settings.spectrum_samples);
    prefs.putUChar("jam_pa", device_settings.jam_pa_level);
    prefs.putUChar("ble_mode", device_settings.ble_mode);
    prefs.end();
}

void settingsReset(void) {
    device_settings.oled_contrast = 2;
    device_settings.rf_pa_level = 1;
    device_settings.default_channel = 45;
    device_settings.spectrum_samples = 20;
    device_settings.jam_pa_level = 3;
    device_settings.ble_mode = 0;
    settingsSave();
}

uint8_t settingsContrastByte(uint8_t level) {
    switch (level) {
        case 0: return 0x20;
        case 1: return 0x80;
        default: return 0xFF;
    }
}

rf24_pa_dbm_e settingsPaLevelEnum(uint8_t level) {
    switch (level) {
        case 0: return RF24_PA_MIN;
        case 1: return RF24_PA_LOW;
        case 2: return RF24_PA_HIGH;
        default: return RF24_PA_MAX;
    }
}
