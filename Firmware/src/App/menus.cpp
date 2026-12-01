#include "menus.h"
#include "../Global/hardwarelib.h"

static inline uint16_t menu_color(uint8_t c)
{
    return c ? SSD1306_WHITE : SSD1306_BLACK;
}

Menus_t::Menus_t(Adafruit_SSD1306* display, uint16_t total_items, const char** items, menu_callback_t callback, menu_callback_back_t callback_back, void* context)
    : display_oled(display),
      items(items),
      context(context),
      total_items(total_items),
      current_item(0),
      items_pivot(0),
      callback(callback),
      callback_back(callback_back),
      btn_up(nullptr),
      btn_down(nullptr),
      btn_left(nullptr),
      btn_right(nullptr)
{
}

Menus_t::Menus_t(Adafruit_SSD1306* display)
    : display_oled(display),
      items(nullptr),
      context(nullptr),
      total_items(0),
      current_item(0),
      items_pivot(0),
      callback(nullptr),
      callback_back(nullptr),
      btn_up(nullptr),
      btn_down(nullptr),
      btn_left(nullptr),
      btn_right(nullptr)
{
}

void Menus_t::setItems(const char** items, uint16_t total_items, menu_callback_t callback, menu_callback_back_t callback_back, void* context)
{
    if (total_items == 0 || items == nullptr) {
        return;
    }

    this->items = items;
    this->total_items = total_items;
    this->callback = callback;
    this->callback_back = callback_back;
    this->context = context;
    this->current_item = 0;
    this->items_pivot = 0;
    this->showMenu();
}

void Menus_t::setContext(void* context)
{
    this->context = context;
}

void Menus_t::setButtons(Button2* btn_up, Button2* btn_down, Button2* btn_left, Button2* btn_right)
{
    this->btn_up = btn_up;
    this->btn_down = btn_down;
    this->btn_left = btn_left;
    this->btn_right = btn_right;

    auto handler = [this](Button2& btn) { this->onButtonReleased(btn); };
    if (this->btn_up)    this->btn_up->setReleasedHandler(handler);
    if (this->btn_down)  this->btn_down->setReleasedHandler(handler);
    if (this->btn_left)  this->btn_left->setReleasedHandler(handler);
    if (this->btn_right) this->btn_right->setReleasedHandler(handler);
}

void Menus_t::setSelectedItem(uint16_t item)
{
    if (this->total_items == 0 || item >= this->total_items) {
        return;
    }
    this->current_item = item;
    this->showMenu();
}

void Menus_t::reset(void)
{
    if (this->btn_up)    this->btn_up->setReleasedHandler(nullptr);
    if (this->btn_down)  this->btn_down->setReleasedHandler(nullptr);
    if (this->btn_left)  this->btn_left->setReleasedHandler(nullptr);
    if (this->btn_right) this->btn_right->setReleasedHandler(nullptr);

    this->clearMenu();

    this->current_item = 0;
    this->items_pivot = 0;
    this->items = nullptr;
    this->total_items = 0;
    this->callback = nullptr;
    this->callback_back = nullptr;
    this->context = nullptr;
}

void Menus_t::run(void)
{
    if (this->btn_up == nullptr || this->btn_down == nullptr ||
        this->btn_left == nullptr || this->btn_right == nullptr) {
        return;
    }

    this->btn_up->loop();
    this->btn_down->loop();
    this->btn_left->loop();
    this->btn_right->loop();
}

void Menus_t::showMenu(void)
{
    this->drawMenu();
}

void Menus_t::clearMenu(void)
{
    if (this->display_oled == nullptr || !display_ok) {
        return;
    }

    this->display_oled->clearDisplay();
    this->display_oled->display();
}

void Menus_t::drawMenu(void)
{
    if (this->display_oled == nullptr || !display_ok) {
        return;
    }

    this->display_oled->clearDisplay();
    this->drawMenuItems();
    this->drawScrollBar();
    this->display_oled->display();
}

void Menus_t::drawScrollBar(void)
{
    if (this->total_items <= 3 || this->display_oled == nullptr) {
        return;
    }

    const int track_x = 126;
    const int track_y = 4;
    const int track_h = 56;
    this->display_oled->drawFastVLine(track_x, track_y, track_h, menu_color(1));

    int thumb_h = track_h / this->total_items;
    if (thumb_h < 6) {
        thumb_h = 6;
    }
    int max_y = track_h - thumb_h;
    int thumb_y = track_y + ((this->current_item * max_y) / (this->total_items - 1));
    this->display_oled->fillRect(track_x - 1, thumb_y, 3, thumb_h, menu_color(1));
}

void Menus_t::drawMenuBox(uint8_t pos)
{
    if (this->display_oled == nullptr) {
        return;
    }

    if (pos > 2) {
        pos = 2;
    }

    int x = 0;
    int y = 4 + (pos * 20);
    int width = (this->total_items > 3) ? 122 : 124;
    int height = 18;

    this->display_oled->drawRoundRect(x, y, width, height, 2, menu_color(1));
}

void Menus_t::drawMenuItems(void)
{
    if (this->display_oled == nullptr || this->total_items == 0 || this->items == nullptr) {
        return;
    }

    uint8_t items_to_show = (this->total_items < 3) ? this->total_items : 3;

    if (this->total_items <= 3) {
        this->items_pivot = 0;
    } else {
        uint16_t desired_pivot = (this->current_item > 0) ? (this->current_item - 1) : 0;
        if (desired_pivot + 3 > this->total_items) {
            desired_pivot = this->total_items - 3;
        }
        this->items_pivot = desired_pivot;
    }

    if (this->items_pivot + items_to_show > this->total_items) {
        this->items_pivot = (this->total_items >= items_to_show) ? (this->total_items - items_to_show) : 0;
    }

    this->display_oled->setTextSize(1);
    this->display_oled->setTextColor(menu_color(1));

    for (uint8_t i = 0; i < items_to_show; i++) {
        uint8_t y = 9 + (i * 20);
        uint16_t item_index = this->items_pivot + i;
        if (item_index < this->total_items) {
            this->display_oled->setCursor(5, y);
            this->display_oled->print(this->items[item_index]);
        }
    }

    uint8_t selected_item = 0;
    if (this->current_item >= this->items_pivot && this->current_item < this->items_pivot + items_to_show) {
        selected_item = (uint8_t)(this->current_item - this->items_pivot);
    } else if (this->current_item >= this->items_pivot + items_to_show) {
        selected_item = items_to_show - 1;
    }

    this->drawMenuBox(selected_item);
}

void Menus_t::onButtonReleased(Button2& btn)
{
    this->menuButtonCallback((uint8_t)btn.getID(), BUTTON_PRESS_UP);
}

void Menus_t::menuButtonCallback(uint8_t button, uint8_t event)
{
    (void)event;

    if (this->total_items == 0) {
        return;
    }

    if (button == BUTTON_LEFT) {
        if (this->callback_back != nullptr) {
            this->callback_back(this->context);
        }
        return;
    }

    if (button == BUTTON_RIGHT) {
        if (this->callback != nullptr) {
            this->callback(this->context, this->current_item);
        }
        return;
    }

    if (button == BUTTON_UP) {
        if (this->current_item == 0) {
            this->current_item = this->total_items - 1;
        } else {
            this->current_item--;
        }
        this->showMenu();
    } else if (button == BUTTON_DOWN) {
        this->current_item++;
        if (this->current_item >= this->total_items) {
            this->current_item = 0;
        }
        this->showMenu();
    }
}
