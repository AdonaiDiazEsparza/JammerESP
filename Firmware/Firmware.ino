#include "src/App.h"

app_context_t app_context;
AppManager_t appManager(nullptr, apps, app_total_count);
Menus_t MenusManager(&display);

void setup() {
    initHardware();
    serialCliInit();

    app_context.app_manager = &appManager;
    app_context.menus = &MenusManager;

    appManager.setContext(&app_context);
}

void loop() {
    appManager.loop();
    serialCliLoop(&app_context);
}
