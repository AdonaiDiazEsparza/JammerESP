#include "nrf_jam.h"
#include "../Global/hardwarelib.h"

// Portado de nrf_radio.cpp de d3vk0Jammer. No hay tramas: cada radio emite
// portadora continua (CW) con 2 Mbps y CRC desactivado. HP salta al azar por
// todo el rango y SP se mantiene 63 canales arriba para cubrir dos zonas a la
// vez. El PA sale de Settings (por defecto 3 = PA_MAX, igual que d3vk0).

static constexpr uint8_t NRF_JAM_CH_SPAN = 126;   // RF24: canales 0..125
static constexpr uint8_t NRF_JAM_CH_INIT = 45;
static constexpr uint8_t NRF_JAM_CH_OFFSET = 63;
static constexpr uint8_t NRF_JAM_HOP_BURST = 4;
static constexpr uint8_t NRF_JAM_LAB_CH = 76;

static bool s_jam = false;
static bool s_seeded = false;
static NrfJamStatus s_status = {};

static bool configure_jam(RF24& radioModule, rf24_pa_dbm_e pa) {
    radioModule.setAutoAck(false);
    radioModule.stopListening();
    radioModule.setRetries(0, 0);
    radioModule.setPALevel(pa, true);
    radioModule.setDataRate(RF24_2MBPS);
    radioModule.setCRCLength(RF24_CRC_DISABLED);
    return radioModule.isChipConnected();
}

// Deja la radio como la espera runNrfLabPing() al salir del jammer.
static void restore_lab(RF24& radioModule) {
    radio.powerUp();
    radioModule.stopListening();
    radioModule.setAutoAck(true);
    radioModule.setRetries(5, 15);
    radioModule.setPALevel(RF24_PA_MAX, true);
    radioModule.setDataRate(RF24_1MBPS);
    radioModule.setCRCLength(RF24_CRC_16);
    radioModule.setChannel(NRF_JAM_LAB_CH);
    radioModule.setPayloadSize(4);
}

void nrf_jam_probe(void) {
    s_status.hp_ok = radio_hspi_ok && radio.isChipConnected();
    s_status.sp_ok = radio_vspi_ok && radio1.isChipConnected();
    s_status.active = s_jam;
}

bool nrf_jam_start(uint8_t pa_level) {
    if (s_jam) {
        return true;
    }
    if (!s_seeded) {
        randomSeed(micros());
        s_seeded = true;
    }

    const rf24_pa_dbm_e pa = settingsPaLevelEnum(pa_level);
    nrf_jam_probe();
    if (!s_status.hp_ok && !s_status.sp_ok) {
        Serial.println("nRF jam: no radios");
        return false;
    }

    if (s_status.hp_ok) {
        radio.powerUp();
        s_status.hp_ok = configure_jam(radio, pa);
        if (s_status.hp_ok) {
            radio.startConstCarrier(pa, NRF_JAM_CH_INIT);
            s_status.hp_ch = NRF_JAM_CH_INIT;
        } else {
            radio.powerDown();
        }
    }

    if (s_status.sp_ok) {
        radio1.powerUp();
        s_status.sp_ok = configure_jam(radio1, pa);
        if (s_status.sp_ok) {
            radio1.startConstCarrier(pa, NRF_JAM_CH_INIT);
            s_status.sp_ch = NRF_JAM_CH_INIT;
        } else {
            radio1.powerDown();
        }
    }

    s_jam = s_status.hp_ok || s_status.sp_ok;
    s_status.active = s_jam;
    s_status.hops = 0;
    Serial.printf("nRF jam %s hp=%d sp=%d pa=%u\n",
                  s_jam ? "ON" : "FAIL", s_status.hp_ok, s_status.sp_ok,
                  pa_level);
    return s_jam;
}

void nrf_jam_stop(void) {
    if (!s_jam) {
        s_status.active = false;
        return;
    }

    if (s_status.hp_ok) {
        radio.stopConstCarrier();
        restore_lab(radio);
    }
    if (s_status.sp_ok) {
        radio1.stopConstCarrier();
        restore_lab(radio1);
    }

    s_jam = false;
    s_status.active = false;
    Serial.println("nRF jam OFF");
}

void nrf_jam_tick(void) {
    if (!s_jam) {
        return;
    }

    for (uint8_t i = 0; i < NRF_JAM_HOP_BURST; i++) {
        const uint8_t base = (uint8_t)random(NRF_JAM_CH_SPAN);
        if (s_status.hp_ok) {
            radio.setChannel(base);
            s_status.hp_ch = base;
        }
        if (s_status.sp_ok) {
            const uint8_t sp =
                (uint8_t)((base + NRF_JAM_CH_OFFSET) % NRF_JAM_CH_SPAN);
            radio1.setChannel(sp);
            s_status.sp_ch = sp;
        }
        s_status.hops++;
    }
}

bool nrf_jam_active(void) {
    return s_jam;
}

NrfJamStatus nrf_jam_status(void) {
    return s_status;
}
