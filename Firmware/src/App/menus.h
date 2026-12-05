#pragma once

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Button2.h>

enum {
    BUTTON_UP = 0,
    BUTTON_DOWN,
    BUTTON_LEFT,
    BUTTON_RIGHT,
};

enum {
    BUTTON_PRESS_DOWN = 0,
    BUTTON_PRESS_UP,
};

typedef void (*menu_callback_t)(void* args, uint32_t index);
typedef void (*menu_callback_back_t)(void* args);

class Menus_t {
    public:
        Menus_t(Adafruit_SSD1306* display, uint16_t total_items, const char** items, menu_callback_t callback, menu_callback_back_t callback_back, void* context);
        Menus_t(Adafruit_SSD1306* display);
        void setItems(const char** items, uint16_t total_items, menu_callback_t callback, menu_callback_back_t callback_back, void* context);
        void setContext(void* context);
        void setButtons(Button2* btn_up, Button2* btn_down, Button2* btn_left, Button2* btn_right);
        void setSelectedItem(uint32_t item);
        void reset(void);
        void showMenu(void);
        void run(void);

    private:
        void clearMenu(void);
        void drawMenuBox(uint8_t pos);
        void drawScrollBar(void);
        void drawMenuItems(void);
        void drawMenu(void);

        void menuButtonCallback(uint8_t button, uint8_t event);
        void onButtonReleased(Button2& btn);

        Adafruit_SSD1306* display_oled;

        const char** items;
        void* context;
        uint16_t total_items;
        uint16_t current_item;
        uint16_t items_pivot;

        menu_callback_t callback;
        menu_callback_back_t callback_back;

        Button2* btn_up;
        Button2* btn_down;
        Button2* btn_left;
        Button2* btn_right;
};
