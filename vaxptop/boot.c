#include "vaxptop.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>

void init_boot_module(void) {}

void render_boot_module(WINDOW *win, int max_y, int max_x) {
    (void)max_x;
    box(win, 0, 0);
    mvwprintw(win, 0, 2, " [ VAXP-BOOT (Init-Agnostic Boot Monitor) ] ");

    // 1. Universal Boot Time from /proc/uptime
    FILE *fp = fopen("/proc/uptime", "r");
    if (fp) {
        double uptime;
        if (fscanf(fp, "%lf", &uptime) == 1) {
            int hours = (int)(uptime / 3600);
            int minutes = (int)((uptime - hours * 3600) / 60);
            int seconds = (int)(uptime - hours * 3600 - minutes * 60);
            mvwprintw(win, 2, 2, "System Uptime : %02d:%02d:%02d", hours, minutes, seconds);
        }
        fclose(fp);
    }

    // 2. Check Init System
    char init_path[256] = {0};
    ssize_t len = readlink("/sbin/init", init_path, sizeof(init_path) - 1);
    int is_systemd = 0;
    
    mvwprintw(win, 4, 2, "Init System Detection:");
    if (len > 0) {
        init_path[len] = '\0';
        mvwprintw(win, 5, 4, "-> /sbin/init points to: %s", init_path);
        if (strstr(init_path, "systemd")) {
            is_systemd = 1;
        }
    } else {
        mvwprintw(win, 5, 4, "-> Could not read /sbin/init symlink.");
    }

    // 3. Conditional Boot Analysis
    if (is_systemd) {
        mvwprintw(win, 7, 2, "Init is systemd. Fetching slow services (systemd-analyze blame):");
        FILE *cmd = popen("systemd-analyze blame | head -n 10", "r");
        if (cmd) {
            char line[256];
            int row = 8;
            while (fgets(line, sizeof(line), cmd) && row < max_y - 2) {
                line[strcspn(line, "\n")] = 0;
                mvwprintw(win, row++, 4, "%s", line);
            }
            pclose(cmd);
        }
    } else {
        mvwprintw(win, 7, 2, "Init is NOT systemd. Running in agnostic mode.");
        mvwprintw(win, 8, 4, "Boot time data relies strictly on kernel /proc stats.");
    }
}
