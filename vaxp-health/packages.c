#include "vaxphealth.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>

#define MAX_PKG_LINES 1024

static char pkg_lines[MAX_PKG_LINES][256];
static int pkg_count = 0;
static int pkg_scroll_offset = 0;

void init_packages_module(void) {
    pkg_scroll_offset = 0;
}

void packages_scroll(int delta) {
    pkg_scroll_offset += delta;
    if (pkg_scroll_offset < 0) pkg_scroll_offset = 0;
}

void render_packages_module(WINDOW *win, int max_y, int max_x) {
    box(win, 0, 0);
    mvwprintw(win, 0, 2, " [ VAXP-PACKAGES (Broken/Half-installed/Deps) ] ");

    // We only want to run the heavy commands every 5 seconds or just once per tab switch.
    // For simplicity in this tool, we run it on render, but apt-get check is slow.
    // Let's use a static timer or just run dpkg -l which is fast.
    static time_t last_check = 0;
    time_t now = time(NULL);

    if (now - last_check > 5 || pkg_count == 0) {
        last_check = now;
        pkg_count = 0;

        // 1. Dependency checks (apt-get check)
        FILE *fp = popen("apt-get check 2>&1", "r");
        if (fp) {
            char line[256];
            while (fgets(line, sizeof(line), fp)) {
                if (strstr(line, "Reading") || strstr(line, "Building")) continue;
                if (strlen(line) > 5 && pkg_count < MAX_PKG_LINES) {
                    line[strcspn(line, "\n")] = 0;
                    snprintf(pkg_lines[pkg_count++], 256, "APT-CHECK: %s", line);
                }
            }
            pclose(fp);
        }

        // 2. Broken/Half-installed (dpkg -l | grep ^[a-z][A-Z])
        // "ii" is normal, "rc" is removed-config, "hc" is hold.
        // We look for anything starting with 'i' but not 'ii' or 'h' but not 'hi' or 'r' but not 'rc'.
        // Actually, just look for ^iU, ^iF, ^hU, ^hF, ^p, ^u
        fp = popen("dpkg -l | tail -n +6", "r");
        if (fp) {
            char line[512];
            while (fgets(line, sizeof(line), fp)) {
                if (strlen(line) < 4) continue;
                if (strncmp(line, "ii", 2) == 0) continue; // installed ok
                if (strncmp(line, "rc", 2) == 0) continue; // removed ok
                if (strncmp(line, "hi", 2) == 0) continue; // hold ok

                line[strcspn(line, "\n")] = 0;
                if (pkg_count < MAX_PKG_LINES) {
                    snprintf(pkg_lines[pkg_count++], 256, "DPKG-WARN: %s", line);
                }
            }
            pclose(fp);
        }
    }

    int row = 2;
    if (pkg_count == 0) {
        mvwprintw(win, row++, 4, "OK: No broken packages, conflicts, or missing dependencies.");
    } else {
        mvwprintw(win, row++, 4, "WARNING: Found %d issues.", pkg_count);
        row++;

        int max_display_rows = max_y - 5;
        if (pkg_scroll_offset > pkg_count - max_display_rows) {
            pkg_scroll_offset = pkg_count - max_display_rows;
        }
        if (pkg_scroll_offset < 0) pkg_scroll_offset = 0;

        for (int i = pkg_scroll_offset; i < pkg_count && row < max_y - 1; i++) {
            char display_str[256];
            strncpy(display_str, pkg_lines[i], max_x - 6);
            display_str[max_x - 6] = '\0';
            mvwprintw(win, row++, 4, "%s", display_str);
        }

        if (pkg_count > max_display_rows) {
            mvwprintw(win, max_y - 1, max_x - 20, "[ Scroll: %d/%d ]", pkg_scroll_offset, pkg_count - max_display_rows);
        }
    }
}
