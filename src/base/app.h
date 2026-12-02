#pragma once

typedef struct App *AppRef; // opaque: struct is only defined in app.cpp

// Starts the board (M5Unified) and draws the initial screen. Owns every other module.
// Create only one; app_init returns NULL if a module fails to start or allocation fails.
// Owned by the sketch (animal.ino): setup() creates it, and it lives as long as the board runs.
AppRef app_init(void);

// Call from main_loop. Drives modules that need time. No-op for NULL.
void app_loop(AppRef app);

void app_deinit(AppRef app);
