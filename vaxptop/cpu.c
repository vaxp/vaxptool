#include "vaxptop.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define MAX_CPUS 256

typedef struct {
    unsigned long long user, nice, system, idle, iowait, irq, softirq, steal;
    unsigned long long total;
    unsigned long long active;
} CpuStats;

static CpuStats prev_stats[MAX_CPUS];
static CpuStats curr_stats[MAX_CPUS];
static int cpu_count = 0;

void init_cpu_module(void) {
    memset(prev_stats, 0, sizeof(prev_stats));
    memset(curr_stats, 0, sizeof(curr_stats));
}

static void read_cpu_stats() {
    FILE *fp = fopen("/proc/stat", "r");
    if (!fp) return;

    char line[256];
    int idx = 0;
    while (fgets(line, sizeof(line), fp)) {
        if (strncmp(line, "cpu", 3) == 0) {
            unsigned long long u, n, s, i, io, irq, sirq, st;
            char name[16];
            sscanf(line, "%s %llu %llu %llu %llu %llu %llu %llu %llu", name, &u, &n, &s, &i, &io, &irq, &sirq, &st);
            
            // "cpu" is total, "cpu0", "cpu1" are individual
            // We'll store total in idx 0, and cpuX in idx X+1
            int store_idx = 0;
            if (strlen(name) > 3) {
                store_idx = atoi(name + 3) + 1;
            }

            if (store_idx < MAX_CPUS) {
                curr_stats[store_idx].user = u;
                curr_stats[store_idx].nice = n;
                curr_stats[store_idx].system = s;
                curr_stats[store_idx].idle = i;
                curr_stats[store_idx].iowait = io;
                curr_stats[store_idx].irq = irq;
                curr_stats[store_idx].softirq = sirq;
                curr_stats[store_idx].steal = st;

                curr_stats[store_idx].active = u + n + s + irq + sirq + st;
                curr_stats[store_idx].total = curr_stats[store_idx].active + i + io;
                
                if (store_idx > cpu_count) cpu_count = store_idx;
            }
        }
    }
    fclose(fp);
}

void render_cpu_module(WINDOW *win, int max_y, int max_x) {
    box(win, 0, 0);
    mvwprintw(win, 0, 2, " [ VAXP-CPU (Processor & Load) ] ");

    read_cpu_stats();

    FILE *fp = fopen("/proc/loadavg", "r");
    if (fp) {
        char load[256];
        if (fgets(load, sizeof(load), fp) != NULL) {
            load[strcspn(load, "\n")] = 0; // remove newline
            mvwprintw(win, 2, 2, "Load Average: %s", load);
        }
        fclose(fp);
    }

    // Print CPU usage percentages
    int row = 4;
    for (int i = 0; i <= cpu_count && row < max_y - 2; i++) {
        unsigned long long diff_total = curr_stats[i].total - prev_stats[i].total;
        unsigned long long diff_active = curr_stats[i].active - prev_stats[i].active;
        
        double usage = 0.0;
        if (diff_total > 0) {
            usage = (diff_active * 100.0) / diff_total;
        }

        if (i == 0) {
            mvwprintw(win, row++, 2, "TOTAL CPU : %6.2f%%", usage);
            row++; // empty line after total
        } else {
            mvwprintw(win, row, 2, "CPU %-3d   : %6.2f%%", i - 1, usage);
            
            // Try to draw a small bar
            int bar_len = (max_x - 30);
            if (bar_len > 0) {
                int fill = (usage / 100.0) * bar_len;
                mvwprintw(win, row, 25, "[");
                for (int b = 0; b < bar_len; b++) {
                    if (b < fill) waddch(win, '|');
                    else waddch(win, ' ');
                }
                waddch(win, ']');
            }
            row++;
        }

        prev_stats[i] = curr_stats[i];
    }
}
