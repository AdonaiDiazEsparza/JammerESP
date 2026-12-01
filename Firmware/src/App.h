#pragma once

#include "Global/app_adder_functions.h"
#include "Global/hardwarelib.h"
#include "Global/settings.h"
#include "Global/serial_cli.h"
#include "App/menus.h"
#include "icons/icons.h"

typedef struct {
    AppManager_t* app_manager;
    Menus_t* menus;
} app_context_t;
