#include "../App.h"
#include <WiFi.h>

static constexpr uint8_t WIFI_MAX_RESULTS = 20;

typedef struct {
    char ssid[16];
    int32_t rssi;
    int32_t channel;
    char auth;
} wifi_net_entry_t;

static AppManager_t* wifi_app_manager = nullptr;
static wifi_net_entry_t wifi_entries[WIFI_MAX_RESULTS];
static uint8_t wifi_count = 0;
static uint8_t wifi_selected = 0;
static bool wifi_rescan_requested = false;

static char wifi_auth_char(wifi_auth_mode_t mode) {
    switch (mode) {
        case WIFI_AUTH_OPEN: return 'O';
        case WIFI_AUTH_WEP: return 'W';
        case WIFI_AUTH_WPA_PSK:
        case WIFI_AUTH_WPA2_PSK:
        case WIFI_AUTH_WPA_WPA2_PSK: return '2';
        case WIFI_AUTH_WPA3_PSK:
        case WIFI_AUTH_WPA2_WPA3_PSK: return '3';
        default: return 'E';
    }
}

static void draw_wifi_scan_screen(void) {
    if (!display_ok) {
        return;
    }

    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);

    display.setCursor(0, 0);
    display.printf("WiFi:%u  (R:Scan)", wifi_count);
    display.drawFastHLine(0, 9, 128, SSD1306_WHITE);

    if (wifi_count == 0) {
        display.setCursor(8, 28);
        display.println("No networks found");
    } else {
        uint8_t pivot = 0;
        if (wifi_count > 4) {
            pivot = (wifi_selected > 1) ? (wifi_selected - 1) : 0;
            if (pivot + 4 > wifi_count) {
                pivot = wifi_count - 4;
            }
        }
        uint8_t visible = (wifi_count < 4) ? wifi_count : 4;
        for (uint8_t i = 0; i < visible; i++) {
            uint8_t idx = pivot + i;
            uint8_t y = 12 + (i * 11);
            display.setCursor(0, y);
            display.print((idx == wifi_selected) ? ">" : " ");
            display.printf("%-9.9s C%-2ld %3ld%c",
                           wifi_entries[idx].ssid,
                           (long)wifi_entries[idx].channel,
                           (long)wifi_entries[idx].rssi,
                           wifi_entries[idx].auth);
        }
    }

    display.setCursor(0, 56);
    display.print("<Back  U/D  Scan>");
    display.display();
}

static void perform_wifi_scan(void) {
    if (display_ok) {
        display.clearDisplay();
        display.setTextSize(1);
        display.setTextColor(SSD1306_WHITE);
        display.setCursor(16, 26);
        display.println("Scanning WiFi...");
        display.display();
    }

    WiFi.mode(WIFI_STA);
    WiFi.disconnect(false, false);
    delay(50);

    int found = WiFi.scanNetworks(false, true);
    wifi_count = 0;
    wifi_selected = 0;

    if (found > 0) {
        uint8_t limit = (found > WIFI_MAX_RESULTS) ? WIFI_MAX_RESULTS : (uint8_t)found;
        for (uint8_t i = 0; i < limit; i++) {
            String s = WiFi.SSID(i);
            if (s.length() == 0) {
                strncpy(wifi_entries[i].ssid, "<hidden>", sizeof(wifi_entries[i].ssid) - 1);
            } else {
                strncpy(wifi_entries[i].ssid, s.c_str(), sizeof(wifi_entries[i].ssid) - 1);
            }
            wifi_entries[i].ssid[sizeof(wifi_entries[i].ssid) - 1] = '\0';
            wifi_entries[i].rssi = WiFi.RSSI(i);
            wifi_entries[i].channel = WiFi.channel(i);
            wifi_entries[i].auth = wifi_auth_char(WiFi.encryptionType(i));
            wifi_count++;
        }
    }

    WiFi.scanDelete();
    draw_wifi_scan_screen();
}

static void wifi_button_handler(Button2& btn) {
    uint8_t id = (uint8_t)btn.getID();
    if (id == BUTTON_LEFT && wifi_app_manager) {
        wifi_app_manager->go_to_app(app_main_menu_id);
    } else if (id == BUTTON_RIGHT) {
        wifi_rescan_requested = true;
    } else if (id == BUTTON_UP && wifi_count > 0) {
        wifi_selected = (wifi_selected == 0) ? (wifi_count - 1) : (wifi_selected - 1);
        draw_wifi_scan_screen();
    } else if (id == BUTTON_DOWN && wifi_count > 0) {
        wifi_selected = (wifi_selected + 1 >= wifi_count) ? 0 : (wifi_selected + 1);
        draw_wifi_scan_screen();
    }
}

void app_wifi_scanner_init(void* context) {
    app_context_t* app_context = (app_context_t*)context;
    wifi_app_manager = app_context->app_manager;
    wifi_rescan_requested = false;

    radiosPowerDown();
    clearButtonHandlers();
    btn_up.setReleasedHandler(wifi_button_handler);
    btn_down.setReleasedHandler(wifi_button_handler);
    btn_left.setReleasedHandler(wifi_button_handler);
    btn_right.setReleasedHandler(wifi_button_handler);

    perform_wifi_scan();
}

void app_wifi_scanner_run(void* context) {
    (void)context;
    pollButtons();
    if (wifi_rescan_requested) {
        wifi_rescan_requested = false;
        perform_wifi_scan();
    }
}

void app_wifi_scanner_deinit(void* context) {
    (void)context;
    clearButtonHandlers();
    WiFi.scanDelete();
    WiFi.mode(WIFI_OFF);
    wifi_app_manager = nullptr;
    if (display_ok) {
        display.clearDisplay();
        display.display();
    }
}

bool app_wifi_scanner_event(void* context, uint32_t event) {
    (void)context;
    (void)event;
    return false;
}
