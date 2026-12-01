#include "../App.h"
#include "../Anim/boot_anim.h"

/*
    Boot animation

    Reproduce la animacion elegida (frames 128x64 en PROGMEM) al encender.
    Termina a los 4 s o al soltar cualquier boton, y pasa a la pantalla de
    estado (StartApp). Si no hay OLED, salta directo al estado.
*/

static constexpr uint32_t BOOT_ANIM_PLAY_MS = 4000;

static AppManager_t* boot_anim_app_manager = nullptr;
static uint8_t boot_frame = 0;
static uint32_t boot_frame_at = 0;
static uint32_t boot_started_at = 0;
static bool boot_skip = false;

static void boot_skip_handler(Button2& btn) {
    (void)btn;
    boot_skip = true;
}

static void boot_draw_frame(void) {
    if (!display_ok) {
        return;
    }
    const uint8_t id = boot_anim_selected();
    display.clearDisplay();
    display.drawBitmap(0, 0, boot_anim_frame(id, boot_frame),
                      BOOT_ANIM_WIDTH, BOOT_ANIM_HEIGHT, SSD1306_WHITE);
    display.display();
}

void app_boot_anim_init(void* context) {
    app_context_t* app_context = (app_context_t*)context;
    boot_anim_app_manager = app_context->app_manager;

    boot_anim_begin();
    boot_frame = 0;
    boot_frame_at = millis();
    boot_started_at = millis();
    boot_skip = false;

    clearButtonHandlers();
    btn_up.setReleasedHandler(boot_skip_handler);
    btn_down.setReleasedHandler(boot_skip_handler);
    btn_left.setReleasedHandler(boot_skip_handler);
    btn_right.setReleasedHandler(boot_skip_handler);

    boot_draw_frame();
}

void app_boot_anim_run(void* context) {
    (void)context;
    pollButtons();

    const uint32_t now = millis();

    if (!display_ok || boot_skip || (now - boot_started_at) >= BOOT_ANIM_PLAY_MS) {
        if (boot_anim_app_manager) {
            boot_anim_app_manager->go_to_app(app_start_app_id);
        }
        return;
    }

    const uint8_t id = boot_anim_selected();
    if ((now - boot_frame_at) >= boot_anim_delay(id, boot_frame)) {
        const uint8_t n = boot_anim_def(id)->frame_count;
        boot_frame = (uint8_t)((boot_frame + 1) % (n ? n : 1));
        boot_frame_at = now;
        boot_draw_frame();
    }
}

void app_boot_anim_deinit(void* context) {
    (void)context;
    clearButtonHandlers();
    boot_anim_app_manager = nullptr;
}

bool app_boot_anim_event(void* context, uint32_t event) {
    (void)context;
    (void)event;
    return false;
}


/*
    Animation picker

    UP/DOWN cambia la animacion de boot (se guarda en NVS). LEFT/RIGHT vuelve
    al menu principal.
*/

static AppManager_t* anim_picker_app_manager = nullptr;
static uint8_t anim_pick = ANIM_RF_VILLAGE;
static uint8_t pick_frame = 0;
static uint32_t pick_frame_at = 0;

static void anim_picker_draw(void) {
    if (!display_ok) {
        return;
    }
    display.clearDisplay();
    display.drawBitmap(0, 0, boot_anim_frame(anim_pick, pick_frame),
                      BOOT_ANIM_WIDTH, BOOT_ANIM_HEIGHT, SSD1306_WHITE);
    display.fillRect(0, 56, SCREEN_WIDTH, 8, SSD1306_BLACK);
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(0, 56);
    if (anim_pick == boot_anim_selected()) {
        display.print('*');
    }
    display.print(boot_anim_def(anim_pick)->title);
    display.setCursor(92, 56);
    display.print("L ok");
    display.display();
}

static void anim_picker_button_handler(Button2& btn) {
    const uint8_t id = (uint8_t)btn.getID();
    if (id == BUTTON_LEFT || id == BUTTON_RIGHT) {
        if (anim_picker_app_manager) {
            anim_picker_app_manager->go_to_app(app_main_menu_id);
        }
        return;
    }
    if (id == BUTTON_UP) {
        anim_pick = (anim_pick == 0) ? (uint8_t)(BOOT_ANIM_COUNT - 1)
                                     : (uint8_t)(anim_pick - 1);
    } else if (id == BUTTON_DOWN) {
        anim_pick = (uint8_t)((anim_pick + 1) % BOOT_ANIM_COUNT);
    } else {
        return;
    }
    boot_anim_set(anim_pick);
    pick_frame = 0;
    pick_frame_at = millis();
    anim_picker_draw();
}

void app_anim_picker_init(void* context) {
    app_context_t* app_context = (app_context_t*)context;
    anim_picker_app_manager = app_context->app_manager;

    boot_anim_begin();
    anim_pick = boot_anim_selected();
    pick_frame = 0;
    pick_frame_at = millis();

    radiosPowerDown();
    clearButtonHandlers();
    btn_up.setReleasedHandler(anim_picker_button_handler);
    btn_down.setReleasedHandler(anim_picker_button_handler);
    btn_left.setReleasedHandler(anim_picker_button_handler);
    btn_right.setReleasedHandler(anim_picker_button_handler);

    anim_picker_draw();
}

void app_anim_picker_run(void* context) {
    (void)context;
    pollButtons();

    const uint32_t now = millis();
    if ((now - pick_frame_at) >= boot_anim_delay(anim_pick, pick_frame)) {
        const uint8_t n = boot_anim_def(anim_pick)->frame_count;
        pick_frame = (uint8_t)((pick_frame + 1) % (n ? n : 1));
        pick_frame_at = now;
        anim_picker_draw();
    }
}

void app_anim_picker_deinit(void* context) {
    (void)context;
    clearButtonHandlers();
    anim_picker_app_manager = nullptr;
    if (display_ok) {
        display.clearDisplay();
        display.display();
    }
}

bool app_anim_picker_event(void* context, uint32_t event) {
    (void)context;
    (void)event;
    return false;
}
