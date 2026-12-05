#include "../App.h"

static const char* main_menu_items[] = {
    "Spectrum 2.4G",
    "WiFi Scanner",
    "BLE Scanner",
    "Radio Test",
    "Jammer",
    "BlueSpoof",
    "Deauther",
    "Animacion",
    "Settings",
    "Credits"
};

static const uint16_t main_menu_count = sizeof(main_menu_items) / sizeof(main_menu_items[0]);

uint32_t main_menu_selected_at = 0;

static void main_menu_callback(void* context, uint32_t index) {
    app_context_t* app_context = (app_context_t*)context;
    AppManager_t* app_manager = app_context->app_manager;

    main_menu_selected_at = index;

    switch (index) {
        case 0:
            app_manager->go_to_app(app_spectrum_analyzer_id);
            break;
        case 1:
            app_manager->go_to_app(app_wifi_scanner_id);
            break;
        case 2:
            app_manager->go_to_app(app_ble_scanner_id);
            break;
        case 3:
            app_manager->go_to_app(app_test_radios_id);
            break;
        case 4:
            app_manager->go_to_app(app_jammer_menu_id);
            break;
        case 5:
            app_manager->go_to_app(app_bluetooth_spoofing_id);
            break;
        case 6:
            app_manager->go_to_app(app_deauther_id);
            break;
        case 7:
            app_manager->go_to_app(app_anim_picker_id);
            break;
        case 8:
            app_manager->go_to_app(app_settings_id);
            break;
        case 9:
            app_manager->go_to_app(app_credits_id);
            break;
    }
}

static void main_menu_callback_back(void* context) {
    app_context_t* app_context = (app_context_t*)context;
    main_menu_selected_at = 0;
    app_context->app_manager->go_to_app(app_boot_anim_id);
}

void app_main_menu_init(void* context) {
    app_context_t* app_context = (app_context_t*)context;
    app_context->menus->setButtons(&btn_up, &btn_down, &btn_left, &btn_right);
    app_context->menus->setItems(main_menu_items, main_menu_count, main_menu_callback, main_menu_callback_back, context);
    
    app_context->menus->setSelectedItem(main_menu_selected_at);
    app_context->menus->showMenu();
}

void app_main_menu_run(void* context) {
    app_context_t* app_context = (app_context_t*)context;
    app_context->menus->run();
}

void app_main_menu_deinit(void* context) {
    app_context_t* app_context = (app_context_t*)context;
    app_context->menus->reset();
}

bool app_main_menu_event(void* context, uint32_t event) {
    (void)context;
    (void)event;
    return false;
}
