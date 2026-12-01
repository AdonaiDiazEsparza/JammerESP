#include "../App.h"
#include <Preferences.h>
#include <WiFi.h>
#include <esp_wifi.h>

static constexpr uint8_t SPECTRUM_CHANNELS = 126;
static constexpr uint8_t SPECTRUM_BAR_MAX_H = 42;
static constexpr uint8_t SPECTRUM_BASELINE_Y = 54;

static constexpr uint8_t PEK_WIFI_MAX_CH = 13;
static constexpr int8_t PEK_NOISE_FLOOR = -95;
static constexpr int8_t PEK_MAX_SIGNAL = -25;
static constexpr uint8_t PEK_MAX_SAVED_MACS = 16;

enum spectrum_view_t : uint8_t {
    SPECTRUM_VIEW_BARS = 0,
    SPECTRUM_VIEW_PEK = 1
};

typedef struct {
    uint8_t mac[6];
    uint8_t channel;
    int8_t peak_rssi;
    int8_t last_rssi;
    uint16_t packets;
} pek_mac_record_t;

static AppManager_t* spectrum_app_manager = nullptr;
static uint8_t channel_level[SPECTRUM_CHANNELS];
static uint8_t channel_peak[SPECTRUM_CHANNELS];
static uint8_t spectrum_samples = 20;
static uint8_t spectrum_view = SPECTRUM_VIEW_BARS;
static uint8_t spectrum_requested_view = SPECTRUM_VIEW_BARS;
static bool spectrum_has_requested_view = false;

static portMUX_TYPE pek_mux = portMUX_INITIALIZER_UNLOCKED;
static volatile bool pek_promisc_active = false;
static uint8_t pek_sweep_ch = 1;

static int8_t pek_ch_rssi[PEK_WIFI_MAX_CH + 1];
static int8_t pek_ch_peak[PEK_WIFI_MAX_CH + 1];
static uint8_t pek_ch_mac[PEK_WIFI_MAX_CH + 1][6];
static bool pek_ch_mac_valid[PEK_WIFI_MAX_CH + 1];

static uint8_t pek_peak_channel = 1;
static int8_t pek_peak_rssi = PEK_NOISE_FLOOR;
static int8_t pek_peak_hold_dbm = PEK_NOISE_FLOOR;
static uint16_t pek_peak_freq_mhz = 2412;
static uint8_t pek_peak_latch_timer = 0;

// Latched & stored peak MAC state (persists across sweeps and in NVS)
static uint8_t pek_latched_mac[6] = {0};
static uint8_t pek_latched_ch = 0;
static int8_t pek_latched_rssi = PEK_NOISE_FLOOR;
static bool pek_latched_valid = false;
static bool pek_nvs_dirty = false;
static uint32_t pek_last_nvs_save_ms = 0;

static pek_mac_record_t pek_saved_macs[PEK_MAX_SAVED_MACS];
static uint8_t pek_saved_count = 0;
static uint8_t pek_selected_idx = 0;  // 0 = live peak, 1..pek_saved_count = stored MACs
static bool pek_loaded_from_nvs = false;

static uint16_t pek_channel_to_freq_mhz(uint8_t ch) {
    if (ch == 14) {
        return 2484;
    }
    if (ch >= 1 && ch <= 13) {
        return (uint16_t)(2407 + (uint16_t)ch * 5);
    }
    return 2412;
}

static void pek_load_nvs(void) {
    if (pek_loaded_from_nvs) {
        return;
    }
    pek_loaded_from_nvs = true;

    Preferences prefs;
    if (!prefs.begin("jammeresp", true)) {
        return;
    }
    size_t len = prefs.getBytes("pek_mac", pek_latched_mac, 6);
    uint8_t ch = prefs.getUChar("pek_ch", 0);
    int8_t rssi = prefs.getChar("pek_rssi", PEK_NOISE_FLOOR);
    prefs.end();

    if (len == 6 && ch >= 1 && ch <= PEK_WIFI_MAX_CH) {
        pek_latched_ch = ch;
        pek_latched_rssi = rssi;
        pek_latched_valid = true;

        memcpy(pek_saved_macs[0].mac, pek_latched_mac, 6);
        pek_saved_macs[0].channel = ch;
        pek_saved_macs[0].peak_rssi = rssi;
        pek_saved_macs[0].last_rssi = rssi;
        pek_saved_macs[0].packets = 1;
        pek_saved_count = 1;
    }
}

static void pek_save_nvs(void) {
    if (!pek_nvs_dirty || !pek_latched_valid) {
        return;
    }
    Preferences prefs;
    if (!prefs.begin("jammeresp", false)) {
        return;
    }
    prefs.putBytes("pek_mac", pek_latched_mac, 6);
    prefs.putUChar("pek_ch", pek_latched_ch);
    prefs.putChar("pek_rssi", pek_latched_rssi);
    prefs.end();
    pek_nvs_dirty = false;
    pek_last_nvs_save_ms = millis();
}

static void pek_store_mac_locked(const uint8_t* mac, uint8_t ch, int8_t rssi) {
    // Reject null or broadcast transmitter addresses
    bool all_zero = true;
    bool all_ff = true;
    for (uint8_t i = 0; i < 6; i++) {
        if (mac[i] != 0x00) all_zero = false;
        if (mac[i] != 0xFF) all_ff = false;
    }
    if (all_zero || all_ff) {
        return;
    }

    // Update or insert in stored MAC table
    int8_t found = -1;
    for (uint8_t i = 0; i < pek_saved_count; i++) {
        if (memcmp(pek_saved_macs[i].mac, mac, 6) == 0) {
            found = (int8_t)i;
            break;
        }
    }

    if (found >= 0) {
        pek_mac_record_t* rec = &pek_saved_macs[found];
        rec->last_rssi = rssi;
        rec->channel = ch;
        if (rec->packets < 0xFFFF) {
            rec->packets++;
        }
        if (rssi > rec->peak_rssi) {
            rec->peak_rssi = rssi;
        }
    } else if (pek_saved_count < PEK_MAX_SAVED_MACS) {
        pek_mac_record_t* rec = &pek_saved_macs[pek_saved_count++];
        memcpy(rec->mac, mac, 6);
        rec->channel = ch;
        rec->peak_rssi = rssi;
        rec->last_rssi = rssi;
        rec->packets = 1;
    } else {
        // Replace weakest stored MAC if new one is stronger
        uint8_t weakest_idx = 0;
        int8_t weakest_rssi = pek_saved_macs[0].peak_rssi;
        for (uint8_t i = 1; i < PEK_MAX_SAVED_MACS; i++) {
            if (pek_saved_macs[i].peak_rssi < weakest_rssi) {
                weakest_rssi = pek_saved_macs[i].peak_rssi;
                weakest_idx = i;
            }
        }
        if (rssi > weakest_rssi) {
            pek_mac_record_t* rec = &pek_saved_macs[weakest_idx];
            memcpy(rec->mac, mac, 6);
            rec->channel = ch;
            rec->peak_rssi = rssi;
            rec->last_rssi = rssi;
            rec->packets = 1;
        }
    }

    // Keep table sorted by peak_rssi descending
    for (uint8_t i = 0; i + 1 < pek_saved_count; i++) {
        for (uint8_t j = 0; j + 1 < pek_saved_count - i; j++) {
            if (pek_saved_macs[j].peak_rssi < pek_saved_macs[j + 1].peak_rssi) {
                pek_mac_record_t tmp = pek_saved_macs[j];
                pek_saved_macs[j] = pek_saved_macs[j + 1];
                pek_saved_macs[j + 1] = tmp;
            }
        }
    }
}

static void IRAM_ATTR spectrum_promiscuous_rx_cb(void* buf, wifi_promiscuous_pkt_type_t type) {
    (void)type;
    if (!pek_promisc_active || buf == nullptr) {
        return;
    }

    const wifi_promiscuous_pkt_t* pkt = (const wifi_promiscuous_pkt_t*)buf;
    int8_t rssi = (int8_t)pkt->rx_ctrl.rssi;
    uint8_t ch = (uint8_t)pkt->rx_ctrl.channel;

    if (ch < 1 || ch > PEK_WIFI_MAX_CH) {
        return;
    }

    bool has_addr2 = (pkt->rx_ctrl.sig_len >= 16 &&
                      ((pkt->payload[0] >> 2) & 0x03) != 1);

    portENTER_CRITICAL_ISR(&pek_mux);
    if (rssi > pek_ch_rssi[ch]) {
        pek_ch_rssi[ch] = rssi;
        if (has_addr2) {
            memcpy(pek_ch_mac[ch], &pkt->payload[10], 6);
            pek_ch_mac_valid[ch] = true;
        }
    } else if (has_addr2 && (!pek_ch_mac_valid[ch] || rssi >= pek_ch_rssi[ch] - 4)) {
        memcpy(pek_ch_mac[ch], &pkt->payload[10], 6);
        pek_ch_mac_valid[ch] = true;
    }

    if (rssi > pek_ch_peak[ch]) {
        pek_ch_peak[ch] = rssi;
    }

    if (has_addr2) {
        pek_store_mac_locked(&pkt->payload[10], ch, rssi);
    }
    portEXIT_CRITICAL_ISR(&pek_mux);
}

static void pek_promisc_start(void) {
    WiFi.mode(WIFI_STA);
    WiFi.disconnect(false, false);
    esp_wifi_set_ps(WIFI_PS_NONE);
    pek_sweep_ch = 1;
    esp_wifi_set_channel(pek_sweep_ch, WIFI_SECOND_CHAN_NONE);

    wifi_promiscuous_filter_t filt = {};
    filt.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT |
                       WIFI_PROMIS_FILTER_MASK_DATA |
                       WIFI_PROMIS_FILTER_MASK_CTRL;
    esp_wifi_set_promiscuous_filter(&filt);
    esp_wifi_set_promiscuous_rx_cb(&spectrum_promiscuous_rx_cb);
    pek_promisc_active = true;
    esp_wifi_set_promiscuous(true);
}

static void pek_promisc_stop(void) {
    pek_promisc_active = false;
    esp_wifi_set_promiscuous(false);
    esp_wifi_set_promiscuous_rx_cb(nullptr);
    WiFi.mode(WIFI_OFF);
}

static void pek_step_sweep_and_evaluate(void) {
    // Advance Wi-Fi channel 1..13
    pek_sweep_ch = (pek_sweep_ch >= PEK_WIFI_MAX_CH) ? 1 : (uint8_t)(pek_sweep_ch + 1);
    esp_wifi_set_channel(pek_sweep_ch, WIFI_SECOND_CHAN_NONE);

    uint8_t best_ch = 0;
    int8_t best_rssi = PEK_NOISE_FLOOR;
    uint8_t best_mac[6] = {0};
    bool best_mac_ok = false;

    portENTER_CRITICAL(&pek_mux);
    for (uint8_t c = 1; c <= PEK_WIFI_MAX_CH; c++) {
        if (pek_ch_rssi[c] > best_rssi) {
            best_rssi = pek_ch_rssi[c];
            best_ch = c;
            if (pek_ch_mac_valid[c]) {
                memcpy(best_mac, pek_ch_mac[c], 6);
                best_mac_ok = true;
            } else {
                best_mac_ok = false;
            }
        }
    }

    if (best_ch > 0 && best_rssi > PEK_NOISE_FLOOR) {
        pek_peak_channel = best_ch;
        pek_peak_rssi = best_rssi;
        pek_peak_freq_mhz = pek_channel_to_freq_mhz(best_ch);
        if (best_rssi > pek_peak_hold_dbm) {
            pek_peak_hold_dbm = best_rssi;
        }
        pek_peak_latch_timer = 25;

        if (best_mac_ok) {
            if (!pek_latched_valid ||
                memcmp(pek_latched_mac, best_mac, 6) != 0 ||
                best_ch != pek_latched_ch) {
                pek_nvs_dirty = true;
            }
            memcpy(pek_latched_mac, best_mac, 6);
            pek_latched_ch = best_ch;
            pek_latched_rssi = best_rssi;
            pek_latched_valid = true;
        }
    } else if (pek_peak_latch_timer > 0) {
        pek_peak_latch_timer--;
        if (pek_peak_latch_timer == 0) {
            pek_peak_rssi = PEK_NOISE_FLOOR;
        }
    } else {
        pek_peak_rssi = PEK_NOISE_FLOOR;
    }

    // Smooth decay towards noise floor (same as Minino rf_spectrum.c)
    for (uint8_t c = 1; c <= PEK_WIFI_MAX_CH; c++) {
        if (pek_ch_rssi[c] > PEK_NOISE_FLOOR) {
            pek_ch_rssi[c]--;
        }
    }
    portEXIT_CRITICAL(&pek_mux);

    // Throttle NVS writes to at most once every 10 seconds during live run
    if (pek_nvs_dirty && (millis() - pek_last_nvs_save_ms >= 10000)) {
        pek_save_nvs();
    }
}

static void spectrum_button_handler(Button2& btn) {
    uint8_t id = (uint8_t)btn.getID();
    if (id == BUTTON_LEFT && spectrum_app_manager) {
        spectrum_app_manager->go_to_app(app_main_menu_id);
    } else if (id == BUTTON_RIGHT) {
        spectrum_view = (spectrum_view == SPECTRUM_VIEW_BARS)
                            ? SPECTRUM_VIEW_PEK
                            : SPECTRUM_VIEW_BARS;
    } else if (id == BUTTON_UP) {
        if (spectrum_view == SPECTRUM_VIEW_PEK) {
            portENTER_CRITICAL(&pek_mux);
            uint8_t total_views = (uint8_t)(pek_saved_count + 1);
            pek_selected_idx = (pek_selected_idx == 0)
                                   ? (uint8_t)(total_views - 1)
                                   : (uint8_t)(pek_selected_idx - 1);
            portEXIT_CRITICAL(&pek_mux);
        } else if (spectrum_samples < 40) {
            spectrum_samples = (spectrum_samples < 10) ? 10 : (spectrum_samples < 20 ? 20 : 40);
        }
    } else if (id == BUTTON_DOWN) {
        if (spectrum_view == SPECTRUM_VIEW_PEK) {
            portENTER_CRITICAL(&pek_mux);
            uint8_t total_views = (uint8_t)(pek_saved_count + 1);
            pek_selected_idx = (uint8_t)((pek_selected_idx + 1) % total_views);
            portEXIT_CRITICAL(&pek_mux);
        } else if (spectrum_samples > 5) {
            spectrum_samples = (spectrum_samples > 20) ? 20 : (spectrum_samples > 10 ? 10 : 5);
        }
    }
}

static void configure_rx_scanner(RF24& r) {
    r.stopConstCarrier();
    r.powerUp();
    delay(2);
    r.setAutoAck(false);
    r.setDataRate(RF24_1MBPS);
    r.setCRCLength(RF24_CRC_DISABLED);
    r.startListening();
    r.stopListening();
}

static uint8_t sample_channel_rpd(RF24& r, uint8_t ch, uint8_t samples) {
    r.setChannel(ch);
    r.startListening();
    delayMicroseconds(130);
    uint8_t hits = 0;
    for (uint8_t s = 0; s < samples; s++) {
        if (r.testRPD()) {
            hits++;
        }
    }
    r.stopListening();
    return hits;
}

static void render_spectrum_bars_view(uint8_t max_ch) {
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(0, 0);
    display.printf("2.4G %s S:%u P:%uM",
                   (radio_hspi_ok && radio_vspi_ok) ? "2R" : ((radio_hspi_ok || radio_vspi_ok) ? "1R" : "WF"),
                   spectrum_samples,
                   2400U + max_ch);

    display.drawFastHLine(0, SPECTRUM_BASELINE_Y + 1, 128, SSD1306_WHITE);

    for (uint8_t ch = 0; ch < SPECTRUM_CHANNELS; ch++) {
        uint8_t x = ch + 1;
        if (channel_level[ch] > 0) {
            display.drawFastVLine(x, SPECTRUM_BASELINE_Y - channel_level[ch], channel_level[ch], SSD1306_WHITE);
        }
        if (channel_peak[ch] > 0) {
            display.drawPixel(x, SPECTRUM_BASELINE_Y - channel_peak[ch], SSD1306_WHITE);
        }
    }

    uint8_t mac_copy[6];
    uint8_t mac_ch = 0;
    bool has_mac = false;

    portENTER_CRITICAL(&pek_mux);
    if (pek_latched_valid) {
        memcpy(mac_copy, pek_latched_mac, 6);
        mac_ch = pek_latched_ch;
        has_mac = true;
    } else if (pek_saved_count > 0) {
        memcpy(mac_copy, pek_saved_macs[0].mac, 6);
        mac_ch = pek_saved_macs[0].channel;
        has_mac = true;
    }
    portEXIT_CRITICAL(&pek_mux);

    display.setCursor(0, 56);
    if (has_mac) {
        // 21 chars = 126px <= 128px: shows stored/peak MAC & channel directly on Spectrum 2.4
        display.printf("%02X:%02X:%02X:%02X:%02X:%02X C%02u",
                       mac_copy[0], mac_copy[1], mac_copy[2],
                       mac_copy[3], mac_copy[4], mac_copy[5],
                       mac_ch);
    } else {
        display.print("2.40");
        display.setCursor(48, 56);
        display.print("2.46");
        display.setCursor(98, 56);
        display.print("2.52G");
    }

    display.display();
}

static void render_minino_pek_view(void) {
    char buf[32];
    uint8_t pk_ch = 1;
    int8_t rssi = PEK_NOISE_FLOOR;
    int8_t peak = PEK_NOISE_FLOOR;
    uint16_t freq = 2412;
    bool active = false;
    bool has_mac = false;
    uint8_t mac[6] = {0};
    uint8_t sel_idx = 0;
    uint8_t saved_total = 0;

    portENTER_CRITICAL(&pek_mux);
    saved_total = pek_saved_count;
    if (pek_selected_idx > saved_total) {
        pek_selected_idx = 0;
    }
    sel_idx = pek_selected_idx;

    if (sel_idx > 0 && sel_idx <= saved_total) {
        // Stored MAC entry selected via UP/DOWN
        const pek_mac_record_t* rec = &pek_saved_macs[sel_idx - 1];
        pk_ch = rec->channel;
        rssi = rec->last_rssi;
        peak = rec->peak_rssi;
        freq = pek_channel_to_freq_mhz(pk_ch);
        active = true;
        has_mac = true;
        memcpy(mac, rec->mac, 6);
    } else {
        // Live Minino PEK tracker mode with latched MAC retention
        pk_ch = pek_peak_channel;
        rssi = pek_peak_rssi;
        peak = pek_peak_hold_dbm;
        freq = pek_peak_freq_mhz;
        active = (rssi > PEK_NOISE_FLOOR || pek_peak_latch_timer > 0 || pek_latched_valid);

        if (pek_ch_mac_valid[pk_ch]) {
            memcpy(mac, pek_ch_mac[pk_ch], 6);
            has_mac = true;
        } else if (pek_latched_valid) {
            memcpy(mac, pek_latched_mac, 6);
            has_mac = true;
            if (rssi <= PEK_NOISE_FLOOR && pek_peak_latch_timer == 0) {
                pk_ch = pek_latched_ch;
                rssi = pek_latched_rssi;
                freq = pek_channel_to_freq_mhz(pk_ch);
            }
        }
    }
    portEXIT_CRITICAL(&pek_mux);

    if (peak < PEK_NOISE_FLOOR) {
        peak = PEK_NOISE_FLOOR;
    }
    if (freq == 0) {
        freq = pek_channel_to_freq_mhz(pk_ch);
    }

    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);

    // 1. CHANNEL (2x large scale, 16px tall, centered at y=2)
    if (active) {
        snprintf(buf, sizeof(buf), "C%02u", pk_ch);
    } else {
        snprintf(buf, sizeof(buf), "C--");
    }
    int ch_w = (int)strlen(buf) * 12;
    display.setTextSize(2);
    display.setCursor((128 - ch_w) / 2, 2);
    display.print(buf);

    // Corner mode identifier & stored count
    display.setTextSize(1);
    if (sel_idx > 0) {
        display.setCursor(2, 2);
        display.printf("M%u/%u", sel_idx, saved_total);
    } else if (saved_total > 0) {
        display.setCursor(2, 2);
        display.printf("N:%u", saved_total);
    }
    display.setCursor(104, 2);
    display.print("PEK");

    // 2. FREQUENCY (Centered at y=20 with horizontal accent lines at y=23)
    if (active) {
        snprintf(buf, sizeof(buf), "%u MHz", freq);
    } else {
        snprintf(buf, sizeof(buf), "SEARCHING");
    }
    int f_w = (int)strlen(buf) * 6;
    int f_x = (128 - f_w) / 2;
    display.setCursor(f_x, 20);
    display.print(buf);
    if (f_x > 14) {
        display.drawFastHLine(8, 23, f_x - 12, SSD1306_WHITE);
        display.drawFastHLine(f_x + f_w + 4, 23, 120 - (f_x + f_w + 4), SSD1306_WHITE);
    }

    // 3. POWER / DBM (2x large scale, 16px tall, centered at y=30)
    if (active) {
        int8_t show_rssi = (rssi > PEK_NOISE_FLOOR) ? rssi : PEK_NOISE_FLOOR;
        snprintf(buf, sizeof(buf), "%ddBm", show_rssi);
    } else {
        snprintf(buf, sizeof(buf), "---dBm");
    }
    int dbm_w = (int)strlen(buf) * 12;
    display.setTextSize(2);
    display.setCursor((128 - dbm_w) / 2, 30);
    display.print(buf);

    // 4. COMPACT TRACK BAR (x=14, y=48, w=100, h=5)
    const int bar_x = 14;
    const int bar_y = 48;
    const int bar_w = 100;
    const int bar_h = 5;
    const int inner_w = bar_w - 2;

    display.drawRect(bar_x, bar_y, bar_w, bar_h, SSD1306_WHITE);

    if (rssi > PEK_NOISE_FLOOR) {
        int prox = (int)(rssi - PEK_NOISE_FLOOR) * 100 / (PEK_MAX_SIGNAL - PEK_NOISE_FLOOR);
        if (prox < 0) prox = 0;
        if (prox > 100) prox = 100;
        int fill_w = prox * inner_w / 100;
        if (fill_w > inner_w) fill_w = inner_w;
        if (fill_w > 0) {
            display.fillRect(bar_x + 1, bar_y + 1, fill_w, bar_h - 2, SSD1306_WHITE);
        }
    }

    // Peak hold vertical marker
    if (peak > PEK_NOISE_FLOOR) {
        int peak_prox = (int)(peak - PEK_NOISE_FLOOR) * 100 / (PEK_MAX_SIGNAL - PEK_NOISE_FLOOR);
        if (peak_prox > 100) peak_prox = 100;
        int peak_x = bar_x + 1 + (peak_prox * inner_w / 100);
        if (peak_x >= bar_x + 1 && peak_x <= bar_x + bar_w - 2) {
            display.drawFastVLine(peak_x, bar_y - 1, bar_h + 2, SSD1306_WHITE);
        }
    }

    // 5. CLEAN WINDOW FOOTER (Stored/latched MAC or peak readout at y=56)
    display.setTextSize(1);
    if (has_mac) {
        snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X",
                 mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
        int a_w = (int)strlen(buf) * 6;
        display.setCursor((128 - a_w) / 2, 56);
        display.print(buf);
    } else {
        display.setCursor(4, 56);
        display.print(">PEK");
        if (peak > PEK_NOISE_FLOOR) {
            snprintf(buf, sizeof(buf), "MAX:%3ddB", peak);
            display.setCursor(64, 56);
            display.print(buf);
        }
    }

    display.display();
}

void app_spectrum_request_view(uint8_t view_mode) {
    spectrum_requested_view = (view_mode == SPECTRUM_VIEW_PEK)
                                  ? SPECTRUM_VIEW_PEK
                                  : SPECTRUM_VIEW_BARS;
    spectrum_view = spectrum_requested_view;
    spectrum_has_requested_view = true;
}

void app_spectrum_print_saved_macs(void) {
    pek_load_nvs();
    portENTER_CRITICAL(&pek_mux);
    uint8_t count = pek_saved_count;
    pek_mac_record_t copy[PEK_MAX_SAVED_MACS];
    if (count > 0) {
        memcpy(copy, pek_saved_macs, count * sizeof(pek_mac_record_t));
    }
    uint8_t latched_mac[6];
    memcpy(latched_mac, pek_latched_mac, 6);
    uint8_t latched_ch = pek_latched_ch;
    int8_t latched_rssi = pek_latched_rssi;
    bool latched_ok = pek_latched_valid;
    portEXIT_CRITICAL(&pek_mux);

    Serial.printf("=== Spectrum PEK Stored MACs (%u) ===\n", count);
    if (latched_ok) {
        Serial.printf("Latched Peak: %02X:%02X:%02X:%02X:%02X:%02X C%02u (%u MHz) %d dBm\n",
                      latched_mac[0], latched_mac[1], latched_mac[2],
                      latched_mac[3], latched_mac[4], latched_mac[5],
                      latched_ch, pek_channel_to_freq_mhz(latched_ch), latched_rssi);
    }
    for (uint8_t i = 0; i < count; i++) {
        Serial.printf("  %2u) %02X:%02X:%02X:%02X:%02X:%02X  C%02u  peak=%3d dBm  last=%3d dBm  pkts=%u\n",
                      i + 1,
                      copy[i].mac[0], copy[i].mac[1], copy[i].mac[2],
                      copy[i].mac[3], copy[i].mac[4], copy[i].mac[5],
                      copy[i].channel, copy[i].peak_rssi, copy[i].last_rssi,
                      copy[i].packets);
    }
}

void app_spectrum_analyzer_init(void* context) {
    app_context_t* app_context = (app_context_t*)context;
    spectrum_app_manager = app_context->app_manager;
    spectrum_samples = device_settings.spectrum_samples;

    if (spectrum_has_requested_view) {
        spectrum_view = spectrum_requested_view;
        spectrum_has_requested_view = false;
    } else {
        spectrum_view = SPECTRUM_VIEW_BARS;
    }

    memset(channel_level, 0, sizeof(channel_level));
    memset(channel_peak, 0, sizeof(channel_peak));

    pek_load_nvs();

    portENTER_CRITICAL(&pek_mux);
    for (uint8_t c = 1; c <= PEK_WIFI_MAX_CH; c++) {
        pek_ch_rssi[c] = PEK_NOISE_FLOOR;
        pek_ch_peak[c] = PEK_NOISE_FLOOR;
        pek_ch_mac_valid[c] = false;
    }
    pek_peak_channel = pek_latched_valid ? pek_latched_ch : 1;
    pek_peak_rssi = PEK_NOISE_FLOOR;
    pek_peak_hold_dbm = pek_latched_valid ? pek_latched_rssi : PEK_NOISE_FLOOR;
    pek_peak_freq_mhz = pek_channel_to_freq_mhz(pek_peak_channel);
    pek_peak_latch_timer = 0;
    pek_selected_idx = 0;
    portEXIT_CRITICAL(&pek_mux);

    clearButtonHandlers();
    btn_up.setReleasedHandler(spectrum_button_handler);
    btn_down.setReleasedHandler(spectrum_button_handler);
    btn_left.setReleasedHandler(spectrum_button_handler);
    btn_right.setReleasedHandler(spectrum_button_handler);

    if (radio_hspi_ok) {
        configure_rx_scanner(radio);
    }
    if (radio_vspi_ok) {
        configure_rx_scanner(radio1);
    }

    pek_promisc_start();
}

void app_spectrum_analyzer_run(void* context) {
    (void)context;
    pollButtons();

    pek_step_sweep_and_evaluate();

    if (spectrum_view == SPECTRUM_VIEW_PEK) {
        delay(12);
        if (display_ok) {
            render_minino_pek_view();
        }
        return;
    }

    uint8_t max_ch = 0;
    uint8_t max_val = 0;

    if (radio_hspi_ok && radio_vspi_ok) {
        // Dual-radio parallel sweep: HSPI scans 0..62, VSPI scans 63..125
        for (uint8_t i = 0; i < 63; i++) {
            uint8_t ch_lo = i;
            uint8_t ch_hi = i + 63;

            radio.setChannel(ch_lo);
            radio1.setChannel(ch_hi);
            radio.startListening();
            radio1.startListening();
            delayMicroseconds(130);

            uint8_t hits_lo = 0;
            uint8_t hits_hi = 0;
            for (uint8_t s = 0; s < spectrum_samples; s++) {
                if (radio.testRPD()) hits_lo++;
                if (radio1.testRPD()) hits_hi++;
            }
            radio.stopListening();
            radio1.stopListening();

            uint8_t h_lo = (uint8_t)((hits_lo * SPECTRUM_BAR_MAX_H) / spectrum_samples);
            uint8_t h_hi = (uint8_t)((hits_hi * SPECTRUM_BAR_MAX_H) / spectrum_samples);

            channel_level[ch_lo] = h_lo;
            channel_level[ch_hi] = h_hi;

            if (h_lo > channel_peak[ch_lo]) channel_peak[ch_lo] = h_lo;
            else if (channel_peak[ch_lo] > 0) channel_peak[ch_lo]--;

            if (h_hi > channel_peak[ch_hi]) channel_peak[ch_hi] = h_hi;
            else if (channel_peak[ch_hi] > 0) channel_peak[ch_hi]--;

            if (channel_peak[ch_lo] > max_val) { max_val = channel_peak[ch_lo]; max_ch = ch_lo; }
            if (channel_peak[ch_hi] > max_val) { max_val = channel_peak[ch_hi]; max_ch = ch_hi; }

            if ((i & 0x0F) == 0) {
                pollButtons();
            }
        }
    } else if (radio_hspi_ok || radio_vspi_ok) {
        RF24& active_radio = radio_hspi_ok ? radio : radio1;
        for (uint8_t ch = 0; ch < SPECTRUM_CHANNELS; ch++) {
            uint8_t hits = sample_channel_rpd(active_radio, ch, spectrum_samples);
            uint8_t h = (uint8_t)((hits * SPECTRUM_BAR_MAX_H) / spectrum_samples);
            channel_level[ch] = h;

            if (h > channel_peak[ch]) channel_peak[ch] = h;
            else if (channel_peak[ch] > 0) channel_peak[ch]--;

            if (channel_peak[ch] > max_val) { max_val = channel_peak[ch]; max_ch = ch; }

            if ((ch & 0x1F) == 0) {
                pollButtons();
            }
        }
    } else {
        // Fallback if no NRF24 is detected: project Wi-Fi promiscuous RSSI onto 2.4GHz channels
        memset(channel_level, 0, sizeof(channel_level));
        portENTER_CRITICAL(&pek_mux);
        for (uint8_t c = 1; c <= PEK_WIFI_MAX_CH; c++) {
            int8_t rssi = pek_ch_rssi[c];
            uint8_t rf_ch = (uint8_t)(12 + (c - 1) * 5);
            uint8_t h = 0;
            if (rssi > PEK_NOISE_FLOOR) {
                int scaled = (int)(rssi - PEK_NOISE_FLOOR) * SPECTRUM_BAR_MAX_H /
                             (PEK_MAX_SIGNAL - PEK_NOISE_FLOOR);
                if (scaled < 1) scaled = 1;
                if (scaled > SPECTRUM_BAR_MAX_H) scaled = SPECTRUM_BAR_MAX_H;
                h = (uint8_t)scaled;
            }
            for (int8_t d = -2; d <= 2; d++) {
                int idx = (int)rf_ch + d;
                if (idx >= 0 && idx < SPECTRUM_CHANNELS) {
                    uint8_t sub_h = (d == 0) ? h : (uint8_t)((h * 2) / 3);
                    if (sub_h > channel_level[idx]) {
                        channel_level[idx] = sub_h;
                    }
                    if (sub_h > channel_peak[idx]) {
                        channel_peak[idx] = sub_h;
                    }
                }
            }
            if (channel_peak[rf_ch] > max_val) {
                max_val = channel_peak[rf_ch];
                max_ch = rf_ch;
            }
        }
        portEXIT_CRITICAL(&pek_mux);
        delay(12);
    }

    if (max_val == 0 && pek_latched_valid) {
        max_ch = (uint8_t)(pek_channel_to_freq_mhz(pek_latched_ch) - 2400U);
    }

    if (display_ok) {
        render_spectrum_bars_view(max_ch);
    }
}

void app_spectrum_analyzer_deinit(void* context) {
    (void)context;
    pek_promisc_stop();
    pek_save_nvs();
    radiosPowerDown();
    clearButtonHandlers();
    spectrum_app_manager = nullptr;
    if (display_ok) {
        display.clearDisplay();
        display.display();
    }
}

bool app_spectrum_analyzer_event(void* context, uint32_t event) {
    (void)context;
    (void)event;
    return false;
}
