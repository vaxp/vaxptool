#include <ncurses.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include "vaxphealth.h"

bool is_json_mode = false;

int main(int argc, char **argv) {
    if (argc > 1 && strcmp(argv[1], "--json") == 0) {
        is_json_mode = true;
        run_json_dump();
        return 0;
    }

    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    curs_set(0);
    nodelay(stdscr, TRUE);

    if (has_colors()) {
        start_color();
        init_pair(1, COLOR_WHITE, COLOR_RED);   // Header
        init_pair(2, COLOR_WHITE, COLOR_BLACK); // Active Tab
        init_pair(3, COLOR_RED, COLOR_BLACK);   // Normal Text
    }

    init_health_module();
    init_packages_module();
    init_fs_module();

    VaxpHealthTab current_tab = TAB_HEALTH;
    int running = 1;

    while (running) {
        int max_y, max_x;
        getmaxyx(stdscr, max_y, max_x);

        erase();

        // Header
        attron(COLOR_PAIR(1) | A_BOLD);
        mvprintw(0, 0, "   VAXPHEALTH - VAXP-OS System Integrity Monitor");
        for(int i = 50; i < max_x; i++) mvaddch(0, i, ' ');
        attroff(COLOR_PAIR(1) | A_BOLD);

        // Tabs
        const char *tabs[] = {
            " 1:SYSTEM HEALTH ",
            " 2:PACKAGES ",
            " 3:FILESYSTEM "
        };

        int x_pos = 0;
        for (int i = 0; i < TAB_COUNT; i++) {
            if (i == current_tab) attron(COLOR_PAIR(2) | A_BOLD | A_REVERSE);
            else attron(COLOR_PAIR(2));

            mvprintw(1, x_pos, "%s", tabs[i]);
            
            if (i == current_tab) attroff(COLOR_PAIR(2) | A_BOLD | A_REVERSE);
            else attroff(COLOR_PAIR(2));
            
            x_pos += strlen(tabs[i]) + 2;
        }

        mvprintw(1, max_x - 20, "Press 'q' to quit");
        mvwhline(stdscr, 2, 0, ACS_HLINE, max_x);

        // Render current module in a subwindow
        WINDOW *module_win = newwin(max_y - 3, max_x, 3, 0);
        
        refresh();

        switch (current_tab) {
            case TAB_HEALTH: render_health_module(module_win, max_y - 3, max_x); break;
            case TAB_PACKAGES: render_packages_module(module_win, max_y - 3, max_x); break;
            case TAB_FILESYSTEM: render_fs_module(module_win, max_y - 3, max_x); break;
            default: break;
        }
        
        wrefresh(module_win);
        delwin(module_win);

        // Handle Input
        for(int delay = 0; delay < 10; delay++) {
            int ch = getch();
            if (ch != ERR) {
                if (ch == 'q' || ch == 'Q') { running = 0; break; }
                else if (ch == '1') { current_tab = TAB_HEALTH; break; }
                else if (ch == '2') { current_tab = TAB_PACKAGES; break; }
                else if (ch == '3') { current_tab = TAB_FILESYSTEM; break; }
                else if (ch == KEY_RIGHT) { current_tab = (current_tab + 1) % TAB_COUNT; break; }
                else if (ch == KEY_LEFT) { current_tab = (current_tab - 1 + TAB_COUNT) % TAB_COUNT; break; }
                else if (ch == KEY_UP) { 
                    if (current_tab == TAB_PACKAGES) packages_scroll(-1); 
                    break; 
                }
                else if (ch == KEY_DOWN) { 
                    if (current_tab == TAB_PACKAGES) packages_scroll(1); 
                    break; 
                }
            }
            usleep(100000); // 100ms
        }
    }

    endwin();
    return 0;
}
