#include "serial_cli.h"
#include "../App.h"
#include "../Anim/boot_anim.h"
#include "../Radio/nrf_jam.h"
#include <WiFi.h>

static char cli_buf[64];
static size_t cli_len = 0;

void app_bluetooth_spoofing_request_start(uint8_t mode);
void app_bluetooth_spoofing_print_status(void);
void app_jammer_request_start(void);
void app_deauther_request_start(uint8_t index);
void app_deauther_stop(void);
void app_spectrum_request_view(uint8_t view_mode);
void app_spectrum_print_saved_macs(void);

static void cli_print_help(void) {
    Serial.println("Commands:");
    Serial.println("  help      - Show commands");
    Serial.println("  status    - Hardware, radios, memory & settings");
    Serial.println("  app [n]   - Show or switch to app id n");
    Serial.println("  pek       - Open Spectrum 2.4G in Minino PEK mode & dump stored MACs");
    Serial.println("  spoof [m] - Open BlueSpoof and start mode m (0-5)");
    Serial.println("  jam [on|off] - Start/stop the d3vk0 nRF jammer");
    Serial.println("  deauth [n|off] - Open Deauther, scan, optional start index 0-15");
    Serial.println("  anim [n]  - Show or set boot animation (0-1)");
    Serial.println("  test      - Run 20-packet loopback + nRF ESB lab ping");
    Serial.println("  wifi      - Passive 2.4GHz WiFi scan");
    Serial.println("  reset_cfg - Reset NVS settings to defaults");
}

static void cli_switch_app(void* context, const char* arg) {
    app_context_t* app_context = (app_context_t*)context;
    if (app_context == nullptr || app_context->app_manager == nullptr) {
        return;
    }
    if (arg == nullptr || arg[0] == '\0') {
        Serial.printf("Current App ID: %lu\n",
                      (unsigned long)app_context->app_manager->getCurrentApp());
        return;
    }
    char* end = nullptr;
    long id = strtol(arg, &end, 10);
    if (end == arg || *end != '\0' || id < 0 || id >= app_total_count) {
        Serial.printf("Invalid app id (0-%u).\n", (unsigned)app_total_count - 1);
        return;
    }
    app_context->app_manager->go_to_app((uint32_t)id);
    Serial.printf("Switching to app %ld\n", id);
}

static void cli_start_spoof(void* context, const char* arg) {
    app_context_t* app_context = (app_context_t*)context;
    if (app_context == nullptr || app_context->app_manager == nullptr) {
        return;
    }
    uint8_t mode = 0;
    if (arg != nullptr && arg[0] != '\0') {
        char* end = nullptr;
        long m = strtol(arg, &end, 10);
        if (end == arg || *end != '\0' || m < 0 || m > 5) {
            Serial.println("Invalid BlueSpoof mode (0-5).");
            return;
        }
        mode = (uint8_t)m;
    }
    app_bluetooth_spoofing_request_start(mode);
    app_context->app_manager->go_to_app(app_bluetooth_spoofing_id);
    Serial.printf("BlueSpoof mode %u starting\n", mode);
}

static void cli_jammer(void* context, const char* arg) {
    app_context_t* app_context = (app_context_t*)context;
    if (arg != nullptr && strcmp(arg, "off") == 0) {
        nrf_jam_stop();
        Serial.println("Jammer stopped");
        return;
    }
    if (arg != nullptr && arg[0] != '\0' && strcmp(arg, "on") != 0) {
        Serial.println("Usage: jam [on|off]");
        return;
    }
    if (app_context == nullptr || app_context->app_manager == nullptr) {
        return;
    }
    app_jammer_request_start();
    app_context->app_manager->go_to_app(app_jammer_attacker_id);
    Serial.println("Jammer starting (d3vk0)");
}

static void cli_deauth(void* context, const char* arg) {
    app_context_t* app_context = (app_context_t*)context;
    if (app_context == nullptr || app_context->app_manager == nullptr) {
        return;
    }

    if (arg != nullptr && strcmp(arg, "off") == 0) {
        app_deauther_stop();
        Serial.println("Deauther stopped");
        return;
    }

    int idx = -1;
    if (arg != nullptr && arg[0] != '\0') {
        char* end = nullptr;
        long n = strtol(arg, &end, 10);
        if (end == arg || *end != '\0' || n < 0 || n > 15) {
            Serial.println("Usage: deauth [0-15|off]");
            return;
        }
        idx = (int)n;
    }

    if (idx >= 0) {
        app_deauther_request_start((uint8_t)idx);
    }
    app_context->app_manager->go_to_app(app_deauther_id);
    Serial.printf("Deauther: scanning APs%s\n",
                  idx >= 0 ? " and starting selected" : "");
}

static void cli_print_status(void* context) {
    app_context_t* app_context = (app_context_t*)context;
    Serial.println("=== JammerESP Diagnostic Status ===");
    Serial.printf("OLED: %s\n", display_ok ? "OK" : "FAIL");
    Serial.printf("HSPI NRF24: %s (P-variant: %s)\n",
                  radio_hspi_ok ? "OK" : "FAIL",
                  radio_hspi_plus ? "yes" : "no");
    Serial.printf("VSPI NRF24: %s (P-variant: %s)\n",
                  radio_vspi_ok ? "OK" : "FAIL",
                  radio_vspi_plus ? "yes" : "no");
    Serial.printf("Free Heap: %lu bytes\n", (unsigned long)ESP.getFreeHeap());
    if (app_context && app_context->app_manager) {
        Serial.printf("Current App ID: %lu\n", (unsigned long)app_context->app_manager->getCurrentApp());
    }
    Serial.printf("Settings: contrast=%u pa=%u ch=%u samples=%u\n",
                  device_settings.oled_contrast,
                  device_settings.rf_pa_level,
                  device_settings.default_channel,
                  device_settings.spectrum_samples);
    Serial.printf("Jammer: d3vk0 pa=%u run=%d  BlueSpoof: mode=%u\n",
                  device_settings.jam_pa_level,
                  nrf_jam_active() ? 1 : 0,
                  device_settings.ble_mode);
    Serial.printf("Boot anim: %u (%s)\n", boot_anim_selected(),
                  boot_anim_def(boot_anim_selected())->title);
    app_bluetooth_spoofing_print_status();
}

static void cli_run_test(void) {
    Serial.printf("Running RF loopback test on ch %u...\n", device_settings.default_channel);
    rf_loopback_result_t r = runRfLoopbackTest(20, device_settings.default_channel);
    Serial.printf("HSPI=%s VSPI=%s TX=%u RX=%u\n",
                  r.hspi_connected ? "OK" : "FAIL",
                  r.vspi_connected ? "OK" : "FAIL",
                  r.packets_sent,
                  r.packets_received);
    nrf_ping_result_t p = runNrfLabPing();
    Serial.printf("PING: %s ack=%d rx=%d ok=%d\n",
                  nrfPingLabel(p.status),
                  p.acked ? 1 : 0,
                  p.received ? 1 : 0,
                  p.ok ? 1 : 0);
}

static void cli_run_wifi(void) {
    Serial.println("Scanning WiFi (passive)...");
    WiFi.mode(WIFI_STA);
    WiFi.disconnect(false, false);
    int n = WiFi.scanNetworks(false, true);
    Serial.printf("Found %d networks:\n", n);
    for (int i = 0; i < n; i++) {
        Serial.printf("  %2d) %-24s ch=%2ld rssi=%3ld dBm\n",
                      i + 1,
                      WiFi.SSID(i).c_str(),
                      (long)WiFi.channel(i),
                      (long)WiFi.RSSI(i));
    }
    WiFi.scanDelete();
    WiFi.mode(WIFI_OFF);
}

static void cli_boot_anim(const char* arg) {
    if (arg == nullptr || arg[0] == '\0') {
        Serial.printf("Boot anim: %u (%s)\n", boot_anim_selected(),
                      boot_anim_def(boot_anim_selected())->title);
        return;
    }
    char* end = nullptr;
    long n = strtol(arg, &end, 10);
    if (end == arg || *end != '\0' || n < 0 || n >= BOOT_ANIM_COUNT) {
        Serial.printf("Invalid animation (0-%u).\n", (unsigned)BOOT_ANIM_COUNT - 1);
        return;
    }
    boot_anim_set((uint8_t)n);
    Serial.printf("Boot anim %ld: %s\n", n, boot_anim_def((uint8_t)n)->title);
}

static void cli_execute(const char* cmd, void* context) {
    if (strcmp(cmd, "help") == 0) {
        cli_print_help();
    } else if (strcmp(cmd, "status") == 0) {
        cli_print_status(context);
    } else if (strncmp(cmd, "app", 3) == 0 && (cmd[3] == '\0' || cmd[3] == ' ')) {
        cli_switch_app(context, cmd[3] == ' ' ? cmd + 4 : nullptr);
    } else if (strcmp(cmd, "pek") == 0) {
        app_context_t* app_context = (app_context_t*)context;
        app_spectrum_request_view(1);
        if (app_context && app_context->app_manager &&
            app_context->app_manager->getCurrentApp() != app_spectrum_analyzer_id) {
            app_context->app_manager->go_to_app(app_spectrum_analyzer_id);
        }
        app_spectrum_print_saved_macs();
    } else if (strncmp(cmd, "spoof", 5) == 0 && (cmd[5] == '\0' || cmd[5] == ' ')) {
        cli_start_spoof(context, cmd[5] == ' ' ? cmd + 6 : nullptr);
    } else if (strncmp(cmd, "jam", 3) == 0 && (cmd[3] == '\0' || cmd[3] == ' ')) {
        cli_jammer(context, cmd[3] == ' ' ? cmd + 4 : nullptr);
    } else if (strncmp(cmd, "deauth", 6) == 0 && (cmd[6] == '\0' || cmd[6] == ' ')) {
        cli_deauth(context, cmd[6] == ' ' ? cmd + 7 : nullptr);
    } else if (strcmp(cmd, "test") == 0) {
        cli_run_test();
    } else if (strncmp(cmd, "anim", 4) == 0 && (cmd[4] == '\0' || cmd[4] == ' ')) {
        cli_boot_anim(cmd[4] == ' ' ? cmd + 5 : nullptr);
    } else if (strcmp(cmd, "wifi") == 0) {
        cli_run_wifi();
    } else if (strcmp(cmd, "reset_cfg") == 0) {
        settingsReset();
        setDisplayContrast(settingsContrastByte(device_settings.oled_contrast));
        Serial.println("Settings reset to defaults.");
    } else if (cmd[0] != '\0') {
        Serial.printf("Unknown command: '%s' (type 'help')\n", cmd);
    }
}

void serialCliInit(void) {
    cli_len = 0;
    Serial.println("Serial CLI ready. Type 'help'.");
}

void serialCliLoop(void* context) {
    while (Serial.available() > 0) {
        char c = (char)Serial.read();
        if (c == '\r' || c == '\n') {
            if (cli_len > 0) {
                cli_buf[cli_len] = '\0';
                cli_execute(cli_buf, context);
                cli_len = 0;
            }
        } else if (cli_len < sizeof(cli_buf) - 1) {
            cli_buf[cli_len++] = c;
        }
    }
}
