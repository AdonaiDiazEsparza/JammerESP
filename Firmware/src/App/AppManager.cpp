#include "AppManager.h"

AppManager_t::AppManager_t(void* context_user, const app_t* app, uint32_t total_apps)
    : context(context_user),
      apps(app),
      total_apps(total_apps),
      next_app(0),
      current_app(0),
      start_app(app != nullptr && total_apps > 0),
      stop_app(false),
      run_app(false)
{
}

AppManager_t::AppManager_t(void)
    : context(nullptr),
      apps(nullptr),
      total_apps(0),
      next_app(0),
      current_app(0),
      start_app(false),
      stop_app(false),
      run_app(false)
{
}

void AppManager_t::setManager(const app_t* app, uint32_t total_apps, void* context)
{
    this->apps = app;
    this->total_apps = total_apps;
    this->context = context;
    this->current_app = 0;
    this->next_app = 0;
    this->start_app = (app != nullptr && total_apps > 0);
    this->run_app = false;
    this->stop_app = false;
}

void AppManager_t::setContext(void* context)
{
    this->context = context;
}

void AppManager_t::go_to_app(uint32_t app_number)
{
    if (this->apps == nullptr || app_number >= this->total_apps) {
        return;
    }

    this->next_app = app_number;
    this->stop_app = true;
}

uint32_t AppManager_t::getCurrentApp(void) const
{
    return this->current_app;
}

bool AppManager_t::event(uint32_t event)
{
    if (this->apps == nullptr || this->current_app >= this->total_apps) {
        return false;
    }
    if (this->apps[this->current_app].event != nullptr) {
        return this->apps[this->current_app].event(this->context, event);
    }
    return false;
}

void AppManager_t::loop(void)
{
    if (this->apps == nullptr || this->total_apps == 0) {
        return;
    }

    if (this->start_app) {
        this->start_app = false;
        this->run_app = true;
        if (this->apps[this->current_app].init != nullptr) {
            this->apps[this->current_app].init(this->context);
        }
    }

    if (this->run_app && !this->stop_app) {
        if (this->apps[this->current_app].run != nullptr) {
            this->apps[this->current_app].run(this->context);
        }
    }

    if (this->stop_app) {
        this->stop_app = false;
        this->run_app = false;
        if (this->apps[this->current_app].deinit != nullptr) {
            this->apps[this->current_app].deinit(this->context);
        }
        this->current_app = this->next_app;
        this->start_app = true;
    }
}
