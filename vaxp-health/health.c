#include "vaxphealth.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

void init_health_module(void) {}

void render_health_module(WINDOW *win, int max_y, int max_x) {
    box(win, 0, 0);
    mvwprintw(win, 0, 2, " [ VAXP-HEALTH (System Integrity) ] ");

    int row = 2;

    // 1. Check core system files
    mvwprintw(win, row++, 2, "[ Core System Files ]");
    const char *files_to_check[] = {
        "/etc/passwd",
        "/etc/fstab",
        "/etc/group",
        "/etc/shadow",
        "/etc/os-release"
    };
    int missing_files = 0;
    for (size_t i = 0; i < sizeof(files_to_check)/sizeof(files_to_check[0]); i++) {
        if (access(files_to_check[i], F_OK) != 0) {
            mvwprintw(win, row++, 4, "MISSING: %s", files_to_check[i]);
            missing_files++;
        }
    }
    if (missing_files == 0) {
        mvwprintw(win, row++, 4, "OK: All core files present.");
    }

    row++;

    // 2. Failed Systemd Units
    mvwprintw(win, row++, 2, "[ Failed Systemd Units ]");
    FILE *fp = popen("systemctl --failed --no-pager --no-legend", "r");
    int failed_units = 0;
    if (fp) {
        char line[256];
        while (fgets(line, sizeof(line), fp)) {
            if (strlen(line) > 5 && strncmp(line, "0 loaded units listed", 20) != 0) {
                // Truncate to fit screen
                line[max_x - 6] = '\0';
                mvwprintw(win, row++, 4, "FAILED: %s", line);
                failed_units++;
                if (row >= max_y - 12) break; // Leave room for journal
            }
        }
        pclose(fp);
    }
    if (failed_units == 0) {
        mvwprintw(win, row++, 4, "OK: No failed units.");
    }

    row++;

    // 3. Journal Errors (recent)
    mvwprintw(win, row++, 2, "[ Recent Journal Errors (p=3) ]");
    fp = popen("journalctl -p 3 -b --no-pager -n 5 2>/dev/null", "r");
    int journal_errors = 0;
    if (fp) {
        char line[512];
        while (fgets(line, sizeof(line), fp)) {
            if (strlen(line) > 5) {
                // Remove newline
                line[strcspn(line, "\n")] = 0;
                // Truncate
                if (strlen(line) > (size_t)(max_x - 6)) line[max_x - 6] = '\0';
                mvwprintw(win, row++, 4, "ERR: %s", line);
                journal_errors++;
                if (row >= max_y - 2) break;
            }
        }
        pclose(fp);
    }
    if (journal_errors == 0) {
        mvwprintw(win, row++, 4, "OK: No critical journal errors in current boot.");
    }
}
