#include "../App.h"

AppManager_t* appManagerInstanceStartApp = nullptr;

void startAppButtons(Button2& btn)
{

    Serial.println("Button pressed: " + String(btn.getID()));

    switch (btn.getID()) {
        case BUTTON_UP:
        case BUTTON_DOWN:
        case BUTTON_RIGHT:
            Serial.println("Going to main menu");
            appManagerInstanceStartApp->go_to_app(app_main_menu_id);
            break;
    }
}


void app_start_app_init(void* context) {
    // Initialize the start app

    app_context_t* app_context = (app_context_t*)context;
    
    appManagerInstanceStartApp = app_context->app_manager;

    // Set the buttons actions
    btn_up.setReleasedHandler(startAppButtons);
    btn_down.setReleasedHandler(startAppButtons);
    btn_left.setReleasedHandler(startAppButtons);
    btn_right.setReleasedHandler(startAppButtons);

    // Draw the initial icon
    display.clearDisplay();
    display.drawBitmap(0, 0, init_icon, 64, 64, SSD1306_WHITE);
    display.display();
}

void app_start_app_run(void* context) {
    // Run the start app
    btn_up.loop();
    btn_down.loop();
    btn_left.loop();
    btn_right.loop();
}

void app_start_app_deinit(void* context) {
    // Deinitialize the start app
    appManagerInstanceStartApp = nullptr;
}

bool app_start_app_event(void* context, uint32_t event) {
    // Handle the event
    return false;
}