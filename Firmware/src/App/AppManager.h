#pragma once

#include "Arduino.h"

typedef void (*app_init_t)(void* context);
typedef void (*app_run_t)(void* context);
typedef void (*app_deinit_t)(void* context);
typedef bool (*app_event_t)(void* context, uint32_t event);

typedef struct {
    app_init_t init;
    app_run_t run;
    app_deinit_t deinit;
    app_event_t event;
} app_t;

class AppManager_t {
    public:
        AppManager_t(void);
        AppManager_t(void* context_user, const app_t* app, uint32_t total_apps);

        void setManager(const app_t* app, uint32_t total_apps, void* context);
        void setContext(void* context);
        void loop(void);
        bool event(uint32_t event);
        void go_to_app(uint32_t app_number);
        uint32_t getCurrentApp(void) const;

    private:
        void* context;
        const app_t* apps;
        uint32_t total_apps;
        uint32_t next_app;
        uint32_t current_app;

        bool start_app;
        bool stop_app;
        bool run_app;
};
