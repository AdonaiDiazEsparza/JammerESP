#include "../App.h"

static AppManager_t* credits_app_manager = nullptr;

static void credits_button_handler(Button2& btn) {
    if (btn.getID() == BUTTON_LEFT && credits_app_manager) {
        credits_app_manager->go_to_app(app_main_menu_id);
    }
}

void app_credits_init(void* context) {
    app_context_t* app_context = (app_context_t*)context;
    credits_app_manager = app_context->app_manager;

    clearButtonHandlers();
    btn_left.setReleasedHandler(credits_button_handler);

    if (display_ok) {
        display.clearDisplay();
        display.setTextSize(1);
        display.setTextColor(SSD1306_WHITE);
        display.setCursor(15, 6);
        display.println("JammerESP v2.0");
        display.setCursor(10, 22);
        display.println("By: Donuts Diaz");
        display.setCursor(10, 36);
        display.println("RF Education Lab");
        display.setCursor(5, 52);
        display.println("< Press LEFT to back");
        display.display();
    }
}

void app_credits_run(void* context) {
    (void)context;
    btn_left.loop();
}

void app_credits_deinit(void* context) {
    (void)context;
    clearButtonHandlers();
    credits_app_manager = nullptr;
    if (display_ok) {
        display.clearDisplay();
        display.display();
    }
}

bool app_credits_event(void* context, uint32_t event) {
    (void)context;
    (void)event;
    return false;
}
