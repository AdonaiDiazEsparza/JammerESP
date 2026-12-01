#include "../App.h"

static constexpr uint8_t SETTINGS_ITEM_COUNT = 6;

static AppManager_t* settings_app_manager = nullptr;
static uint8_t settings_selected = 0;

static const char* contrast_label(uint8_t c) {
    switch (c) {
        case 0: return "Low";
        case 1: return "Med";
        default: return "High";
    }
}

static const char* pa_label(uint8_t p) {
    switch (p) {
        case 0: return "MIN";
        case 1: return "LOW";
        case 2: return "HIGH";
        default: return "MAX";
    }
}

static void draw_settings_screen(void) {
    if (!display_ok) {
        return;
    }

    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);

    display.setCursor(0, 0);
    display.println("--- SETTINGS (NVS) ---");

    const uint8_t y_base = 9;
    const uint8_t step = 8;

    display.setCursor(0, y_base + 0 * step);
    display.printf("%c OLED: %s", settings_selected == 0 ? '>' : ' ', contrast_label(device_settings.oled_contrast));

    display.setCursor(0, y_base + 1 * step);
    display.printf("%c Test PA: %s", settings_selected == 1 ? '>' : ' ', pa_label(device_settings.rf_pa_level));

    display.setCursor(0, y_base + 2 * step);
    display.printf("%c RF Ch: %u (%uM)", settings_selected == 2 ? '>' : ' ', device_settings.default_channel, 2400U + device_settings.default_channel);

    display.setCursor(0, y_base + 3 * step);
    display.printf("%c Spec Smpl: %u", settings_selected == 3 ? '>' : ' ', device_settings.spectrum_samples);

    display.setCursor(0, y_base + 4 * step);
    display.printf("%c Jam PA: %s", settings_selected == 4 ? '>' : ' ', pa_label(device_settings.jam_pa_level));

    display.setCursor(0, y_base + 5 * step);
    display.printf("%c Reset Defaults", settings_selected == 5 ? '>' : ' ');

    display.setCursor(0, 57);
    display.print("<Back  U/D  Edit>");
    display.display();
}

static void settings_button_handler(Button2& btn) {
    uint8_t id = (uint8_t)btn.getID();
    if (id == BUTTON_LEFT && settings_app_manager) {
        settings_app_manager->go_to_app(app_main_menu_id);
        return;
    }

    if (id == BUTTON_UP) {
        settings_selected = (settings_selected == 0) ? (SETTINGS_ITEM_COUNT - 1) : (settings_selected - 1);
        draw_settings_screen();
        return;
    }

    if (id == BUTTON_DOWN) {
        settings_selected = (settings_selected + 1 >= SETTINGS_ITEM_COUNT) ? 0 : (settings_selected + 1);
        draw_settings_screen();
        return;
    }

    if (id == BUTTON_RIGHT) {
        switch (settings_selected) {
            case 0:
                device_settings.oled_contrast = (device_settings.oled_contrast + 1) % 3;
                setDisplayContrast(settingsContrastByte(device_settings.oled_contrast));
                break;
            case 1:
                device_settings.rf_pa_level = (device_settings.rf_pa_level + 1) % 4;
                break;
            case 2:
                device_settings.default_channel = (device_settings.default_channel + 5) % 126;
                break;
            case 3:
                if (device_settings.spectrum_samples == 5) device_settings.spectrum_samples = 10;
                else if (device_settings.spectrum_samples == 10) device_settings.spectrum_samples = 20;
                else if (device_settings.spectrum_samples == 20) device_settings.spectrum_samples = 40;
                else device_settings.spectrum_samples = 5;
                break;
            case 4:
                device_settings.jam_pa_level = (device_settings.jam_pa_level + 1) % 4;
                break;
            case 5:
                settingsReset();
                setDisplayContrast(settingsContrastByte(device_settings.oled_contrast));
                draw_settings_screen();
                return;
        }
        settingsSave();
        draw_settings_screen();
    }
}

void app_settings_init(void* context) {
    app_context_t* app_context = (app_context_t*)context;
    settings_app_manager = app_context->app_manager;
    settings_selected = 0;

    clearButtonHandlers();
    btn_up.setReleasedHandler(settings_button_handler);
    btn_down.setReleasedHandler(settings_button_handler);
    btn_left.setReleasedHandler(settings_button_handler);
    btn_right.setReleasedHandler(settings_button_handler);

    draw_settings_screen();
}

void app_settings_run(void* context) {
    (void)context;
    pollButtons();
}

void app_settings_deinit(void* context) {
    (void)context;
    clearButtonHandlers();
    settings_app_manager = nullptr;
    if (display_ok) {
        display.clearDisplay();
        display.display();
    }
}

bool app_settings_event(void* context, uint32_t event) {
    (void)context;
    (void)event;
    return false;
}
