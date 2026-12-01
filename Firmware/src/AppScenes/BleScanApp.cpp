#include "../App.h"
#include <BLEDevice.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>

static constexpr uint8_t BLE_MAX_RESULTS = 16;

typedef struct {
    char label[14];
    int rssi;
} ble_dev_entry_t;

static AppManager_t* ble_app_manager = nullptr;
static ble_dev_entry_t ble_entries[BLE_MAX_RESULTS];
static uint8_t ble_count = 0;
static uint8_t ble_selected = 0;
static bool ble_rescan_requested = false;

static void draw_ble_scan_screen(void) {
    if (!display_ok) {
        return;
    }

    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);

    display.setCursor(0, 0);
    display.printf("BLE:%u  (R:Scan)", ble_count);
    display.drawFastHLine(0, 9, 128, SSD1306_WHITE);

    if (ble_count == 0) {
        display.setCursor(10, 28);
        display.println("No BLE devices");
    } else {
        uint8_t pivot = 0;
        if (ble_count > 4) {
            pivot = (ble_selected > 1) ? (ble_selected - 1) : 0;
            if (pivot + 4 > ble_count) {
                pivot = ble_count - 4;
            }
        }
        uint8_t visible = (ble_count < 4) ? ble_count : 4;
        for (uint8_t i = 0; i < visible; i++) {
            uint8_t idx = pivot + i;
            uint8_t y = 12 + (i * 11);
            display.setCursor(0, y);
            display.print((idx == ble_selected) ? ">" : " ");
            display.printf("%-13.13s %3d", ble_entries[idx].label, ble_entries[idx].rssi);
        }
    }

    display.setCursor(0, 56);
    display.print("<Back  U/D  Scan>");
    display.display();
}

static void perform_ble_scan(void) {
    if (display_ok) {
        display.clearDisplay();
        display.setTextSize(1);
        display.setTextColor(SSD1306_WHITE);
        display.setCursor(14, 26);
        display.println("Scanning BLE (3s)");
        display.display();
    }

    if (!BLEDevice::getInitialized()) {
        BLEDevice::init("JammerESP");
    }
    BLEDevice::setPower(ESP_PWR_LVL_P9, ESP_BLE_PWR_TYPE_SCAN);

    BLEScan* scan = BLEDevice::getScan();
    scan->setActiveScan(false); // Passive scan only
    scan->setInterval(100);
    scan->setWindow(99);

    BLEScanResults* results = scan->start(3, false);
    ble_count = 0;
    ble_selected = 0;

    if (results != nullptr) {
        int total = results->getCount();
        uint8_t limit = (total > BLE_MAX_RESULTS) ? BLE_MAX_RESULTS : (uint8_t)total;
        for (uint8_t i = 0; i < limit; i++) {
            BLEAdvertisedDevice dev = results->getDevice(i);
            String name = dev.getName();
            if (name.length() > 0) {
                strncpy(ble_entries[i].label, name.c_str(), sizeof(ble_entries[i].label) - 1);
            } else {
                String addr = dev.getAddress().toString();
                // Show last 11 chars of MAC (XX:XX:XX:XX) for readability
                if (addr.length() >= 11) {
                    strncpy(ble_entries[i].label, addr.c_str() + (addr.length() - 11), sizeof(ble_entries[i].label) - 1);
                } else {
                    strncpy(ble_entries[i].label, addr.c_str(), sizeof(ble_entries[i].label) - 1);
                }
            }
            ble_entries[i].label[sizeof(ble_entries[i].label) - 1] = '\0';
            ble_entries[i].rssi = dev.getRSSI();
            ble_count++;
        }
        scan->clearResults();
    }

    draw_ble_scan_screen();
}

static void ble_button_handler(Button2& btn) {
    uint8_t id = (uint8_t)btn.getID();
    if (id == BUTTON_LEFT && ble_app_manager) {
        ble_app_manager->go_to_app(app_main_menu_id);
    } else if (id == BUTTON_RIGHT) {
        ble_rescan_requested = true;
    } else if (id == BUTTON_UP && ble_count > 0) {
        ble_selected = (ble_selected == 0) ? (ble_count - 1) : (ble_selected - 1);
        draw_ble_scan_screen();
    } else if (id == BUTTON_DOWN && ble_count > 0) {
        ble_selected = (ble_selected + 1 >= ble_count) ? 0 : (ble_selected + 1);
        draw_ble_scan_screen();
    }
}

void app_ble_scanner_init(void* context) {
    app_context_t* app_context = (app_context_t*)context;
    ble_app_manager = app_context->app_manager;
    ble_rescan_requested = false;

    radiosPowerDown();
    clearButtonHandlers();
    btn_up.setReleasedHandler(ble_button_handler);
    btn_down.setReleasedHandler(ble_button_handler);
    btn_left.setReleasedHandler(ble_button_handler);
    btn_right.setReleasedHandler(ble_button_handler);

    perform_ble_scan();
}

void app_ble_scanner_run(void* context) {
    (void)context;
    pollButtons();
    if (ble_rescan_requested) {
        ble_rescan_requested = false;
        perform_ble_scan();
    }
}

void app_ble_scanner_deinit(void* context) {
    (void)context;
    clearButtonHandlers();
    ble_app_manager = nullptr;
    if (display_ok) {
        display.clearDisplay();
        display.display();
    }
}

bool app_ble_scanner_event(void* context, uint32_t event) {
    (void)context;
    (void)event;
    return false;
}
