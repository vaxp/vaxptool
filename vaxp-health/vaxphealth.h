#ifndef VAXPHEALTH_H
#define VAXPHEALTH_H

#include <ncurses.h>
#include <stdbool.h>

typedef enum {
    TAB_HEALTH = 0,
    TAB_PACKAGES,
    TAB_FILESYSTEM,
    TAB_COUNT
} VaxpHealthTab;

extern bool is_json_mode;

// Health Module
void init_health_module(void);
void render_health_module(WINDOW *win, int max_y, int max_x);

// Packages Module
void init_packages_module(void);
void render_packages_module(WINDOW *win, int max_y, int max_x);
void packages_scroll(int delta);

// Filesystem Module
void init_fs_module(void);
void render_fs_module(WINDOW *win, int max_y, int max_x);

// JSON Export
void run_json_dump(void);

#endif // VAXPHEALTH_H
