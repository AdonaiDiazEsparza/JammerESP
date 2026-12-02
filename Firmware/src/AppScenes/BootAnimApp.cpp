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


// Handler for the buttons
static void boot_skip_handler(Button2& btn) {
    (void)btn;
    
    boot_anim_app_manager->go_to_app(app_main_menu_id);
}

// Draw the current frame
static void boot_draw_frame(void) {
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

    const uint8_t id = boot_anim_selected();
    if ((millis() - boot_frame_at) >= boot_anim_delay(id, boot_frame)) {
        const uint8_t n = boot_anim_def(id)->frame_count;
        boot_frame = (uint8_t)((boot_frame + 1) % (n ? n : 1));
        boot_frame_at = millis();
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

    display.clearDisplay();
    display.display();

    return false;
}
