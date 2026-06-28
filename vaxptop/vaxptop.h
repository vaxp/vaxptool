#ifndef VAXPTOP_H
#define VAXPTOP_H

#include <ncurses.h>

typedef enum {
    TAB_CPU,
    TAB_MEMORY,
    TAB_DISK,
    TAB_BOOT,
    TAB_PROCESS,
    TAB_NETWORK,
    TAB_COUNT
} VaxpTab;

// CPU Module
void init_cpu_module(void);
void render_cpu_module(WINDOW *win, int max_y, int max_x);

// Mem Module
void init_mem_module(void);
void render_mem_module(WINDOW *win, int max_y, int max_x);

// Disk Module
void init_disk_module(void);
void render_disk_module(WINDOW *win, int max_y, int max_x);

// Boot Module
void init_boot_module(void);
void render_boot_module(WINDOW *win, int max_y, int max_x);

// Process Module
void init_proc_module(void);
void render_proc_module(WINDOW *win, int max_y, int max_x);
void proc_scroll(int delta);

// Network Module
void init_net_module(void);
void render_net_module(WINDOW *win, int max_y, int max_x);

// JSON dump mode
void run_json_dump(void);

#endif // VAXPTOP_H
