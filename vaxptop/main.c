#include <stdio.h>
#include <stdlib.h>
#include <ncurses.h>
#include <unistd.h>
#include "vaxptop.h"

#include <string.h>

int main(int argc, char **argv) {
    if (argc > 1 && strcmp(argv[1], "--json") == 0) {
        run_json_dump();
        return 0;
    }

    initscr();
    cbreak();
    noecho();
    nodelay(stdscr, TRUE);
    keypad(stdscr, TRUE);
    curs_set(0);

    if (has_colors()) {
        start_color();
        init_pair(1, COLOR_WHITE, COLOR_BLUE);  // Header
        init_pair(2, COLOR_GREEN, COLOR_BLACK); // Active Tab
        init_pair(3, COLOR_WHITE, COLOR_BLACK); // Normal Text
    }

    VaxpTab current_tab = TAB_CPU;
    int max_y, max_x;

    // Init modules
    init_cpu_module();
    init_mem_module();
    init_disk_module();
    init_boot_module();
    init_proc_module();
    init_net_module();

    int running = 1;
    while (running) {
        getmaxyx(stdscr, max_y, max_x);
        erase();

        // Draw Header
        attron(COLOR_PAIR(1));
        mvhline(0, 0, ' ', max_x);
        mvprintw(0, 2, " VAXPTOP - VAXP-OS System Monitor ");
        attroff(COLOR_PAIR(1));

        // Draw Tabs
        const char *tabs[] = {" 1:CPU ", " 2:MEMORY ", " 3:DISK ", " 4:BOOT ", " 5:PROCESS ", " 6:NETWORK "};
        int current_x = 2;
        for (int i = 0; i < TAB_COUNT; i++) {
            if (i == current_tab) attron(COLOR_PAIR(2) | A_BOLD);
            else attron(COLOR_PAIR(3));
            mvprintw(1, current_x, "%s", tabs[i]);
            current_x += 12;
            if (i == current_tab) attroff(COLOR_PAIR(2) | A_BOLD);
            else attroff(COLOR_PAIR(3));
        }
        
        attron(COLOR_PAIR(3));
        mvprintw(1, max_x - 15, "Press 'q' to quit");
        attroff(COLOR_PAIR(3));

        // Draw Separator
        mvhline(2, 0, ACS_HLINE, max_x);

        // Render current module in a subwindow
        WINDOW *module_win = newwin(max_y - 3, max_x, 3, 0);
        switch (current_tab) {
            case TAB_CPU: render_cpu_module(module_win, max_y - 3, max_x); break;
            case TAB_MEMORY: render_mem_module(module_win, max_y - 3, max_x); break;
            case TAB_DISK: render_disk_module(module_win, max_y - 3, max_x); break;
            case TAB_BOOT: render_boot_module(module_win, max_y - 3, max_x); break;
            case TAB_PROCESS: render_proc_module(module_win, max_y - 3, max_x); break;
            case TAB_NETWORK: render_net_module(module_win, max_y - 3, max_x); break;
            default: break;
        }
        
        refresh();
        wrefresh(module_win);
        delwin(module_win);

        // Handle Input
        // We use a small loop with delay to achieve responsive input but update stats every second
        for(int delay = 0; delay < 10; delay++) {
            int ch = getch();
            if (ch != ERR) {
                if (ch == 'q' || ch == 'Q') { running = 0; break; }
                else if (ch == '1') { current_tab = TAB_CPU; break; }
                else if (ch == '2') { current_tab = TAB_MEMORY; break; }
                else if (ch == '3') { current_tab = TAB_DISK; break; }
                else if (ch == '4') { current_tab = TAB_BOOT; break; }
                else if (ch == '5') { current_tab = TAB_PROCESS; break; }
                else if (ch == '6') { current_tab = TAB_NETWORK; break; }
                else if (ch == KEY_RIGHT) { current_tab = (current_tab + 1) % TAB_COUNT; break; }
                else if (ch == KEY_LEFT) { current_tab = (current_tab - 1 + TAB_COUNT) % TAB_COUNT; break; }
                else if (ch == KEY_UP) { 
                    if (current_tab == TAB_PROCESS) proc_scroll(-1); 
                    break; 
                }
                else if (ch == KEY_DOWN) { 
                    if (current_tab == TAB_PROCESS) proc_scroll(1); 
                    break; 
                }
            }
            usleep(100000); // 100ms
        }
    }

    endwin();
    return 0;
}
