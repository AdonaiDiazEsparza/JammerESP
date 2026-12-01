#pragma once

#include <stdint.h>

struct NrfJamStatus {
    bool active;
    bool hp_ok;
    bool sp_ok;
    uint8_t hp_ch;
    uint8_t sp_ch;
    uint32_t hops;
};

// Portadora continua de d3vk0Jammer sobre las dos NRF24.
// HP (HSPI) salta al azar por 0..125 y SP (VSPI) queda 63 canales arriba.
void nrf_jam_probe(void);
bool nrf_jam_start(uint8_t pa_level);
void nrf_jam_stop(void);
void nrf_jam_tick(void);
bool nrf_jam_active(void);
NrfJamStatus nrf_jam_status(void);
