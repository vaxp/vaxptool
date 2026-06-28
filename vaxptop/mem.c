#include "vaxptop.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

void init_mem_module(void) {}

void render_mem_module(WINDOW *win, int max_y, int max_x) {
    (void)max_y; (void)max_x;
    box(win, 0, 0);
    mvwprintw(win, 0, 2, " [ VAXP-MEMORY (RAM & Swap) ] ");

    FILE *fp = fopen("/proc/meminfo", "r");
    if (!fp) return;

    unsigned long mem_total = 0, mem_free = 0, mem_available = 0, buffers = 0, cached = 0;
    unsigned long swap_total = 0, swap_free = 0;
    unsigned long slab = 0, page_tables = 0, vmalloc_used = 0;
    unsigned long hugepages_total = 0, hugepages_free = 0, hugepagesize = 0;
    
    char line[256];
    while (fgets(line, sizeof(line), fp)) {
        char key[64];
        unsigned long val;
        if (sscanf(line, "%63[^:]: %lu", key, &val) == 2) {
            if (strcmp(key, "MemTotal") == 0) mem_total = val;
            else if (strcmp(key, "MemFree") == 0) mem_free = val;
            else if (strcmp(key, "MemAvailable") == 0) mem_available = val;
            else if (strcmp(key, "Buffers") == 0) buffers = val;
            else if (strcmp(key, "Cached") == 0) cached = val;
            else if (strcmp(key, "SwapTotal") == 0) swap_total = val;
            else if (strcmp(key, "SwapFree") == 0) swap_free = val;
            else if (strcmp(key, "Slab") == 0) slab = val;
            else if (strcmp(key, "PageTables") == 0) page_tables = val;
            else if (strcmp(key, "VmallocUsed") == 0) vmalloc_used = val;
            else if (strcmp(key, "HugePages_Total") == 0) hugepages_total = val;
            else if (strcmp(key, "HugePages_Free") == 0) hugepages_free = val;
            else if (strcmp(key, "Hugepagesize") == 0) hugepagesize = val;
        }
    }
    fclose(fp);

    unsigned long mem_used = mem_total - mem_available; // rough estimation like htop
    unsigned long swap_used = swap_total - swap_free;

    double mem_usage = mem_total > 0 ? (double)mem_used / mem_total * 100.0 : 0.0;
    double swap_usage = swap_total > 0 ? (double)swap_used / swap_total * 100.0 : 0.0;

    mvwprintw(win, 2, 2, "RAM  : %8lu MB / %8lu MB (%.1f%%)", mem_used / 1024, mem_total / 1024, mem_usage);
    mvwprintw(win, 3, 2, "SWAP : %8lu MB / %8lu MB (%.1f%%)", swap_used / 1024, swap_total / 1024, swap_usage);
    
    mvwprintw(win, 5, 2, "Buffers      : %8lu MB", buffers / 1024);
    mvwprintw(win, 6, 2, "Cached       : %8lu MB", cached / 1024);
    mvwprintw(win, 7, 2, "Slab         : %8lu MB", slab / 1024);
    mvwprintw(win, 8, 2, "PageTables   : %8lu MB", page_tables / 1024);
    mvwprintw(win, 9, 2, "VmallocUsed  : %8lu MB", vmalloc_used / 1024);

    mvwprintw(win, 11, 2, "HugePages    : %lu total / %lu free (Size: %lu kB)", hugepages_total, hugepages_free, hugepagesize);

    // Read Memory Pressure
    fp = fopen("/proc/pressure/memory", "r");
    if (fp) {
        char p_line[256];
        mvwprintw(win, 13, 2, "Memory Pressure (PSI):");
        int r = 14;
        while (fgets(p_line, sizeof(p_line), fp) && r < max_y - 2) {
            p_line[strcspn(p_line, "\n")] = 0;
            mvwprintw(win, r++, 4, "%s", p_line);
        }
        fclose(fp);
    }
}
