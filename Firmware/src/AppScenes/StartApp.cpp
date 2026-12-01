#include "../App.h"

static AppManager_t* start_app_manager = nullptr;

static void startAppButtons(Button2& btn) {
    (void)btn;
    if (start_app_manager) {
        start_app_manager->go_to_app(app_main_menu_id);
    }
}

void app_start_app_init(void* context) {
    app_context_t* app_context = (app_context_t*)context;
    start_app_manager = app_context->app_manager;

    radiosPowerDown();

    btn_up.setReleasedHandler(startAppButtons);
    btn_down.setReleasedHandler(startAppButtons);
    btn_left.setReleasedHandler(startAppButtons);
    btn_right.setReleasedHandler(startAppButtons);

    if (display_ok) {
        display.clearDisplay();
        display.drawBitmap(0, 0, init_icon, 64, 64, SSD1306_WHITE);
        display.setTextSize(1);
        display.setTextColor(SSD1306_WHITE);
        display.setCursor(68, 12);
        display.println("RF Tool");
        display.setCursor(68, 26);
        display.printf("H:%s V:%s", radio_hspi_ok ? "OK" : "--", radio_vspi_ok ? "OK" : "--");
        display.setCursor(68, 46);
        display.println("Press key");
        display.display();
    }
}

void app_start_app_run(void* context) {
    (void)context;
    pollButtons();
}

void app_start_app_deinit(void* context) {
    (void)context;
    clearButtonHandlers();
    start_app_manager = nullptr;
}

bool app_start_app_event(void* context, uint32_t event) {
    (void)context;
    (void)event;
    return false;
}
