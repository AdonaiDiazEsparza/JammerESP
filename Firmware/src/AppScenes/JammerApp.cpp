#include "../App.h"
#include "../Radio/nrf_jam.h"

/*
    Jammer menu
*/

static const char* jammer_menu_items[] = {
    "Start Jammer",
    "Test Radios"
};

static const uint16_t jammer_menu_items_count = sizeof(jammer_menu_items) / sizeof(jammer_menu_items[0]);

static void jammer_menu_callback(void* context, uint32_t index) {
    app_context_t* app_context = (app_context_t*)context;
    AppManager_t* app_manager = app_context->app_manager;

    switch (index) {
        case 0:
            app_manager->go_to_app(app_jammer_attacker_id);
            break;
        case 1:
            app_manager->go_to_app(app_test_radios_id);
            break;
    }
}

static void jammer_menu_callback_back(void* context) {
    app_context_t* app_context = (app_context_t*)context;
    app_context->app_manager->go_to_app(app_main_menu_id);
}

bool app_jammer_menu_event(void* context, uint32_t event) {
    (void)context;
    (void)event;
    return false;
}

void app_jammer_menu_init(void* context) {
    app_context_t* app_context = (app_context_t*)context;
    Menus_t* menus = (Menus_t*)app_context->menus;
    menus->setButtons(&btn_up, &btn_down, &btn_left, &btn_right);
    menus->setItems(jammer_menu_items, jammer_menu_items_count, jammer_menu_callback, jammer_menu_callback_back, app_context);
}

void app_jammer_menu_run(void* context) {
    app_context_t* app_context = (app_context_t*)context;
    app_context->menus->run();
}

void app_jammer_menu_deinit(void* context) {
    app_context_t* app_context = (app_context_t*)context;
    app_context->menus->reset();
}


/*
    Jammer attacker (motor d3vk0Jammer)

    Portadora continua en las dos NRF24. No hay modos: RIGHT arranca o para el
    unico motor integrado (HP salta al azar, SP 63 canales arriba). El PA sale
    de Settings; por defecto es MAX, igual que d3vk0.
*/

static AppManager_t* attacker_app_manager = nullptr;
static uint32_t jammer_last_draw_ms = 0;
static bool jammer_autostart = false;

void app_jammer_request_start(void) {
    jammer_autostart = true;
}

static const char* jammer_pa_label(uint8_t level) {
    switch (level) {
        case 0: return "MIN";
        case 1: return "LOW";
        case 2: return "HIGH";
        default: return "MAX";
    }
}

static void jammer_draw(void) {
    if (!display_ok) {
        return;
    }

    const NrfJamStatus st = nrf_jam_status();
    const bool running = nrf_jam_active();

    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);

    display.setCursor(0, 0);
    display.print(running ? ">> JAMMING 2.4G <<" : ">> JAMMER READY <<");

    display.setCursor(0, 12);
    display.printf("HP:%s SP:%s", st.hp_ok ? "OK" : "--",
                   st.sp_ok ? "OK" : "--");

    display.setCursor(0, 24);
    display.printf("PA:%s  CH:hopping", jammer_pa_label(device_settings.jam_pa_level));

    display.setCursor(0, 36);
    display.printf("HP ch:%u  SP ch:%u", st.hp_ch, st.sp_ch);

    display.setCursor(0, 48);
    display.printf("Hops:%lu", (unsigned long)st.hops);

    display.setCursor(0, 56);
    display.print(running ? "R:Stop  L:Stop" : "R:Start L:Back");

    display.display();
}

static void attacker_button_handler(Button2& btn) {
    const uint8_t id = (uint8_t)btn.getID();

    if (id == BUTTON_LEFT) {
        if (nrf_jam_active()) {
            nrf_jam_stop();
            Serial.println("Jammer stopped");
            jammer_draw();
        } else if (attacker_app_manager != nullptr) {
            attacker_app_manager->go_to_app(app_jammer_menu_id);
        }
        return;
    }

    if (id == BUTTON_RIGHT) {
        if (nrf_jam_active()) {
            nrf_jam_stop();
            Serial.println("Jammer stopped");
        } else {
            nrf_jam_start(device_settings.jam_pa_level);
        }
        jammer_draw();
    }
}

bool app_jammer_attacker_event(void* context, uint32_t event) {
    (void)context;
    (void)event;
    return false;
}

void app_jammer_attacker_init(void* context) {
    app_context_t* app_context = (app_context_t*)context;
    attacker_app_manager = app_context->app_manager;

    radiosPowerDown();
    nrf_jam_probe();
    jammer_last_draw_ms = millis();

    clearButtonHandlers();
    btn_left.setReleasedHandler(attacker_button_handler);
    btn_right.setReleasedHandler(attacker_button_handler);

    if (jammer_autostart) {
        jammer_autostart = false;
        nrf_jam_start(device_settings.jam_pa_level);
    }

    jammer_draw();
}

void app_jammer_attacker_run(void* context) {
    (void)context;
    pollButtons();

    if (jammer_autostart) {
        jammer_autostart = false;
        nrf_jam_start(device_settings.jam_pa_level);
    }

    if (nrf_jam_active()) {
        nrf_jam_tick();
    }

    const uint32_t now = millis();
    if (now - jammer_last_draw_ms >= 250) {
        jammer_last_draw_ms = now;
        jammer_draw();
    }
}

void app_jammer_attacker_deinit(void* context) {
    (void)context;
    nrf_jam_stop();
    radiosPowerDown();
    clearButtonHandlers();
    attacker_app_manager = nullptr;
    if (display_ok) {
        display.clearDisplay();
        display.display();
    }
}


/*
    Test radios & RF loopback diagnostic app
*/

static AppManager_t* test_radios_app_manager = nullptr;
static bool test_radios_run_loopback = false;
static rf_loopback_result_t last_loopback_res = {};
static bool has_loopback_res = false;
static nrf_ping_result_t last_ping_res = {};
static bool has_ping_res = false;

static void draw_radio_test_screen(void) {
    if (!display_ok) {
        return;
    }

    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(2, 0);
    display.println("--- RADIO TEST ---");

    display.setCursor(2, 11);
    display.printf("HSPI: %s", radio_hspi_ok ? (radio_hspi_plus ? "OK (+)" : "OK") : "FAIL");
    display.setCursor(2, 21);
    display.printf("VSPI: %s", radio_vspi_ok ? (radio_vspi_plus ? "OK (+)" : "OK") : "FAIL");

    display.setCursor(2, 31);
    if (has_loopback_res) {
        uint8_t per = 0;
        if (last_loopback_res.packets_sent > 0) {
            uint8_t lost = last_loopback_res.packets_sent - last_loopback_res.packets_received;
            per = (uint8_t)((lost * 100U) / last_loopback_res.packets_sent);
        }
        display.printf("RX:%u/%u PER:%u%% C%u",
                       last_loopback_res.packets_received,
                       last_loopback_res.packets_sent,
                       per,
                       last_loopback_res.channel);
    } else if (radio_hspi_ok && radio_vspi_ok) {
        display.println("RIGHT: loopback+ping");
    } else {
        display.println("Need 2 radios for RF");
    }

    display.setCursor(2, 41);
    if (has_ping_res) {
        display.printf("PING:%s ack%d rx%d",
                       nrfPingLabel(last_ping_res.status),
                       last_ping_res.acked ? 1 : 0,
                       last_ping_res.received ? 1 : 0);
    } else {
        display.println("PING: --");
    }

    display.setCursor(2, 54);
    display.println("< Back   Test >");
    display.display();
}

static void test_radios_button_handler(Button2& btn) {
    if (btn.getID() == BUTTON_LEFT && test_radios_app_manager) {
        test_radios_app_manager->go_to_app(app_main_menu_id);
    } else if (btn.getID() == BUTTON_RIGHT) {
        test_radios_run_loopback = true;
    }
}

bool app_test_radios_event(void* context, uint32_t event) {
    (void)context;
    (void)event;
    return false;
}

void app_test_radios_init(void* context) {
    app_context_t* app_context = (app_context_t*)context;
    test_radios_app_manager = app_context->app_manager;
    test_radios_run_loopback = false;
    has_loopback_res = false;
    has_ping_res = false;

    clearButtonHandlers();
    btn_left.setReleasedHandler(test_radios_button_handler);
    btn_right.setReleasedHandler(test_radios_button_handler);

    radio_hspi_ok = radio.isChipConnected();
    radio_vspi_ok = radio1.isChipConnected();
    radio_hspi_plus = radio_hspi_ok ? radio.isPVariant() : false;
    radio_vspi_plus = radio_vspi_ok ? radio1.isPVariant() : false;

    draw_radio_test_screen();
}

void app_test_radios_run(void* context) {
    (void)context;
    btn_left.loop();
    btn_right.loop();

    if (test_radios_run_loopback) {
        test_radios_run_loopback = false;
        if (display_ok) {
            display.clearDisplay();
            display.setTextSize(1);
            display.setTextColor(SSD1306_WHITE);
            display.setCursor(10, 26);
            display.println("Testing RF + ping...");
            display.display();
        }
        last_loopback_res = runRfLoopbackTest(20, device_settings.default_channel);
        has_loopback_res = true;
        last_ping_res = runNrfLabPing();
        has_ping_res = true;
        draw_radio_test_screen();
    }
}

void app_test_radios_deinit(void* context) {
    (void)context;
    radiosPowerDown();
    clearButtonHandlers();
    test_radios_app_manager = nullptr;
    if (display_ok) {
        display.clearDisplay();
        display.display();
    }
}
