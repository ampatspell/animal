#pragma once

typedef struct App *AppRef; // opaque: struct is only defined in app.cpp

// Starts the board (M5Unified) and draws the initial screen. Owns every other module.
// Only one app can exist; app_init returns NULL if one already does or allocation fails.
AppRef app_init(void);

// Call from main_loop. Drives modules that need time. No-op for NULL.
void app_loop(AppRef app);

void app_deinit(AppRef app);
