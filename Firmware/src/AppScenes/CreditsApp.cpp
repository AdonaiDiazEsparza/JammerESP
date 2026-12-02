#include "../App.h"

static AppManager_t* credits_app_manager = nullptr;

// Counter for the credits
uint8_t credits_frame = 0;

// Total of credits frames
#define CREDITS_FRAMES 1


// First credit frame
void credits_frame_0(void) {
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
}




// Handler for the buttons
static void credits_button_handler(Button2& btn) {
    
    if(credits_frame == 0 && btn.getID() == BUTTON_LEFT) {
        credits_app_manager->go_to_app(app_main_menu_id);
        return;
    }

    if(btn.getID() == BUTTON_RIGHT && credits_frame == CREDITS_FRAMES - 1) return;

    if(btn.getID() == BUTTON_LEFT) credits_frame--; 
    if(btn.getID() == BUTTON_RIGHT) credits_frame++;     

    display.clearDisplay();
    
    // Draw the credits frame
    switch(credits_frame) {
        case 0:
            credits_frame_0();
            break;
        case 1:
            break;
        case 2:
            break;
    }

    display.display();
}


// Draw
void app_credits_init(void* context) {
    app_context_t* app_context = (app_context_t*)context;
    credits_app_manager = app_context->app_manager;

    clearButtonHandlers();
    btn_left.setReleasedHandler(credits_button_handler);
    
    display.clearDisplay();
    credits_frame_0();
    display.display();
}

void app_credits_run(void* context) {
    (void)context;
    pollButtons();
}

void app_credits_deinit(void* context) {
    (void)context;
    clearButtonHandlers();
    credits_app_manager = nullptr;
    display.clearDisplay();
    display.display();
}

bool app_credits_event(void* context, uint32_t event) {
    (void)context;
    (void)event;
    return false;
}
