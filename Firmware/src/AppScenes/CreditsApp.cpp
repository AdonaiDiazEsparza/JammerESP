#include "../App.h"

static AppManager_t* credits_app_manager = nullptr;

// Counter for the credits
uint8_t credits_frame = 0;

// Total of credits frames
#define CREDITS_FRAMES 5

static void credits_print_centered(int16_t y, const char* text) {
    int16_t x1, y1;
    uint16_t w, h;
    display.getTextBounds(text, 0, y, &x1, &y1, &w, &h);
    int16_t x = ((int16_t)SCREEN_WIDTH - (int16_t)w) / 2;
    if (x < 0) {
        x = 0;
    }
    display.setCursor(x, y);
    display.print(text);
}

// First credit frame
void credits_frame_0(void) {
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(20, 6);
    display.println("JammerESP");
    display.setCursor(10, 22);
    display.println("Version v" FW_VERSION);
    display.setCursor(10, 36);
    display.println("RF Education Lab");


    display.setCursor(0, 52);
    display.println("<Ret");

    display.setCursor(96, 52);
    display.println("Next>");

}

// Second credit frame
void credits_frame_1(void) {
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);

    display.setCursor(20, 1);
    display.println("Repo in:");

    display.setCursor(20, 10);
    display.drawBitmap(39, 10, jammer_page, 50, 50, SSD1306_WHITE);

    display.setCursor(0, 52);
    display.println("<Back");

    display.setCursor(96, 52);
    display.println("Next>");
}

void credits_frame_2(void)
{
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    credits_print_centered(1, "Created by Donus Diaz");
    display.drawBitmap(39, 12, adonai_github, 50, 50, SSD1306_WHITE);

    display.setCursor(0, 52);
    display.println("<Back");

    display.setCursor(96, 52);
    display.println("Next>");
}


void credits_frame_3(void)
{
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    credits_print_centered(1, "Thanks to Devko");
    display.drawBitmap(39, 12, devko, 50, 50, SSD1306_WHITE);

    display.setCursor(0, 52);
    display.println("<Back");

    display.setCursor(96, 52);
    display.println("Next>");
}

void credits_frame_4(void)
{
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    // No cabe en una sola linea a size 1
    credits_print_centered(0, "Thanks to");
    credits_print_centered(9, "Omar Olivetti");
    display.drawBitmap(39, 18, omar_olivetti, 50, 50, SSD1306_WHITE);

    display.setCursor(0, 52);
    display.println("<Back");

    display.setCursor(96, 52);
    display.println("Next>");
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
            credits_frame_1();
            break;
        case 2:
            credits_frame_2();
            break;
        case 3:
            credits_frame_3();
            break;
        case 4:
            credits_frame_4();
            break;
    }

    display.display();
}


// Draw
void app_credits_init(void* context) {
    app_context_t* app_context = (app_context_t*)context;
    credits_app_manager = app_context->app_manager;

    clearButtonHandlers();
    credits_frame = 0;
    btn_left.setReleasedHandler(credits_button_handler);
    btn_right.setReleasedHandler(credits_button_handler);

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
