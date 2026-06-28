#include "vaxptop.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <dirent.h>
#include <ctype.h>
#include <unistd.h>
#include <time.h>

#define MAX_PROCS 4096

struct ProcInfo {
    int pid;
    char name[64];
    long vm_rss; // in KB
    char state;
    double cpu_usage;
    double gpu_usage;
};

typedef struct {
    int pid;
    unsigned long long total_time;
    unsigned long long total_gpu_ns;
} ProcTime;

static ProcTime prev_proc_times[MAX_PROCS];
static int prev_proc_count = 0;
static unsigned long long prev_sys_time = 0;
static struct timespec prev_time = {0, 0};

static int proc_scroll_offset = 0;

void init_proc_module(void) {
    memset(prev_proc_times, 0, sizeof(prev_proc_times));
    prev_proc_count = 0;
    prev_sys_time = 0;
    clock_gettime(CLOCK_MONOTONIC, &prev_time);
}

void proc_scroll(int delta) {
    proc_scroll_offset += delta;
    if (proc_scroll_offset < 0) proc_scroll_offset = 0;
}

int compare_proc(const void *a, const void *b) {
    const struct ProcInfo *pa = (const struct ProcInfo *)a;
    const struct ProcInfo *pb = (const struct ProcInfo *)b;
    if (pa->vm_rss < pb->vm_rss) return 1;
    if (pa->vm_rss > pb->vm_rss) return -1;
    return 0;
}

unsigned long long get_system_cpu_time() {
    FILE *fp = fopen("/proc/stat", "r");
    if (!fp) return 0;
    unsigned long long user, nice, system, idle, iowait, irq, softirq, steal;
    char cpu[16];
    if (fscanf(fp, "%s %llu %llu %llu %llu %llu %llu %llu %llu", cpu, &user, &nice, &system, &idle, &iowait, &irq, &softirq, &steal) != 9) {
        fclose(fp);
        return 0;
    }
    fclose(fp);
    return user + nice + system + idle + iowait + irq + softirq + steal;
}

// Generic Linux DRM parser for GPU usage (works for Intel, AMD, and open Nvidia drivers)
unsigned long long get_drm_engine_time(int pid) {
    unsigned long long total_ns = 0;
    char fd_path[256];
    snprintf(fd_path, sizeof(fd_path), "/proc/%d/fd", pid);
    DIR *dir = opendir(fd_path);
    if (!dir) return 0;
    
    struct dirent *ent;
    while ((ent = readdir(dir)) != NULL) {
        if (!isdigit(ent->d_name[0])) continue;
        
        char link_path[512], target_path[512];
        snprintf(link_path, sizeof(link_path), "/proc/%d/fd/%s", pid, ent->d_name);
        ssize_t len = readlink(link_path, target_path, sizeof(target_path) - 1);
        if (len > 0) {
            target_path[len] = '\0';
            if (strstr(target_path, "/dev/dri/")) {
                char fdinfo_path[512];
                snprintf(fdinfo_path, sizeof(fdinfo_path), "/proc/%d/fdinfo/%s", pid, ent->d_name);
                FILE *fp = fopen(fdinfo_path, "r");
                if (fp) {
                    char line[256];
                    while (fgets(line, sizeof(line), fp)) {
                        // All DRM-compliant drivers expose engine time like this
                        if (strncmp(line, "drm-engine-", 11) == 0) {
                            char *colon = strchr(line, ':');
                            if (colon) {
                                unsigned long long ns = 0;
                                sscanf(colon + 1, "%llu", &ns);
                                total_ns += ns;
                            }
                        }
                    }
                    fclose(fp);
                }
            }
        }
    }
    closedir(dir);
    return total_ns;
}

void render_proc_module(WINDOW *win, int max_y, int max_x) {
    box(win, 0, 0);
    mvwprintw(win, 0, 2, " [ VAXP-PROCESS (All Consumers & States) ] ");

    DIR *dir = opendir("/proc");
    if (!dir) return;

    unsigned long long curr_sys_time = get_system_cpu_time();
    unsigned long long sys_time_diff = curr_sys_time - prev_sys_time;
    
    struct timespec curr_time;
    clock_gettime(CLOCK_MONOTONIC, &curr_time);
    unsigned long long elapsed_ns = (curr_time.tv_sec - prev_time.tv_sec) * 1000000000ULL + (curr_time.tv_nsec - prev_time.tv_nsec);

    struct dirent *ent;
    int total_procs = 0;
    int zombie_count = 0;
    int d_state_count = 0;
    
    struct ProcInfo *procs = malloc(sizeof(struct ProcInfo) * MAX_PROCS);
    ProcTime *curr_proc_times = malloc(sizeof(ProcTime) * MAX_PROCS);
    
    if (!procs || !curr_proc_times) {
        if (procs) free(procs);
        if (curr_proc_times) free(curr_proc_times);
        closedir(dir);
        return;
    }

    int n_cpus = sysconf(_SC_NPROCESSORS_ONLN);
    if (n_cpus < 1) n_cpus = 1;

    while ((ent = readdir(dir)) != NULL && total_procs < MAX_PROCS) {
        if (!isdigit(ent->d_name[0])) continue;
        
        int pid = atoi(ent->d_name);
        char path_status[256], path_stat[256];
        snprintf(path_status, sizeof(path_status), "/proc/%d/status", pid);
        snprintf(path_stat, sizeof(path_stat), "/proc/%d/stat", pid);
        
        FILE *fp = fopen(path_status, "r");
        if (!fp) continue;

        char name[64] = "Unknown";
        char state = 'S';
        long vm_rss = 0;

        char line[256];
        while (fgets(line, sizeof(line), fp)) {
            if (strncmp(line, "Name:", 5) == 0) {
                sscanf(line, "Name:\t%63s", name);
            } else if (strncmp(line, "State:", 6) == 0) {
                sscanf(line, "State:\t%c", &state);
                if (state == 'Z') zombie_count++;
                if (state == 'D') d_state_count++;
            } else if (strncmp(line, "VmRSS:", 6) == 0) {
                sscanf(line, "VmRSS:\t%ld", &vm_rss);
            }
        }
        fclose(fp);

        unsigned long long utime = 0, stime = 0;
        FILE *stat_fp = fopen(path_stat, "r");
        if (stat_fp) {
            char stat_buf[1024];
            if (fgets(stat_buf, sizeof(stat_buf), stat_fp)) {
                char *rparen = strrchr(stat_buf, ')');
                if (rparen) {
                    char dummy_state;
                    int ppid, pgrp, session, tty_nr, tpgid;
                    unsigned int flags;
                    unsigned long minflt, cminflt, majflt, cmajflt;
                    sscanf(rparen + 2, "%c %d %d %d %d %d %u %lu %lu %lu %lu %llu %llu",
                           &dummy_state, &ppid, &pgrp, &session, &tty_nr, &tpgid,
                           &flags, &minflt, &cminflt, &majflt, &cmajflt, &utime, &stime);
                }
            }
            fclose(stat_fp);
        }
        
        unsigned long long total_time = utime + stime;
        unsigned long long gpu_ns = get_drm_engine_time(pid);
        
        curr_proc_times[total_procs].pid = pid;
        curr_proc_times[total_procs].total_time = total_time;
        curr_proc_times[total_procs].total_gpu_ns = gpu_ns;

        double cpu_usage = 0.0;
        double gpu_usage = 0.0;
        for (int j = 0; j < prev_proc_count; j++) {
            if (prev_proc_times[j].pid == pid) {
                // CPU
                unsigned long long time_diff = total_time - prev_proc_times[j].total_time;
                if (sys_time_diff > 0) {
                    cpu_usage = 100.0 * n_cpus * ((double)time_diff / (double)sys_time_diff);
                }
                
                // GPU
                if (gpu_ns >= prev_proc_times[j].total_gpu_ns && elapsed_ns > 0) {
                    unsigned long long gpu_diff = gpu_ns - prev_proc_times[j].total_gpu_ns;
                    gpu_usage = 100.0 * ((double)gpu_diff / (double)elapsed_ns);
                }
                break;
            }
        }

        procs[total_procs].pid = pid;
        strncpy(procs[total_procs].name, name, 63);
        procs[total_procs].name[63] = '\0';
        procs[total_procs].vm_rss = vm_rss;
        procs[total_procs].state = state;
        procs[total_procs].cpu_usage = cpu_usage;
        procs[total_procs].gpu_usage = gpu_usage;
        total_procs++;
    }
    closedir(dir);

    // Save state
    memcpy(prev_proc_times, curr_proc_times, total_procs * sizeof(ProcTime));
    prev_proc_count = total_procs;
    prev_sys_time = curr_sys_time;
    prev_time = curr_time;

    // Sort
    qsort(procs, total_procs, sizeof(struct ProcInfo), compare_proc);

    mvwprintw(win, 2, 2, "Total Processes : %d", total_procs);
    mvwprintw(win, 3, 2, "Zombie Processes: %d (Z State)", zombie_count);
    mvwprintw(win, 4, 2, "Disk Sleep Proc : %d (D State)", d_state_count);

    mvwprintw(win, 6, 2, "Processes sorted by Memory (RSS):");
    mvwprintw(win, 7, 2, "%-8s %-18s %-12s %-8s %-8s %-5s", "PID", "NAME", "RAM", "CPU", "GPU", "STATE");
    mvwhline(win, 8, 2, ACS_HLINE, max_x - 4);

    int max_display_rows = max_y - 10;
    if (max_display_rows < 1) max_display_rows = 1;

    if (proc_scroll_offset > total_procs - max_display_rows) {
        proc_scroll_offset = total_procs - max_display_rows;
    }
    if (proc_scroll_offset < 0) proc_scroll_offset = 0;

    int row = 9;
    for (int i = proc_scroll_offset; i < total_procs && row < max_y - 1; i++) {
        char ram_str[32], cpu_str[32], gpu_str[32];
        snprintf(ram_str, sizeof(ram_str), "%.1f MB", procs[i].vm_rss / 1024.0);
        snprintf(cpu_str, sizeof(cpu_str), "%.1f%%", procs[i].cpu_usage);
        snprintf(gpu_str, sizeof(gpu_str), "%.1f%%", procs[i].gpu_usage);

        mvwprintw(win, row++, 2, "%-8d %-18.18s %-12s %-8s %-8s %c", 
            procs[i].pid, 
            procs[i].name, 
            ram_str, 
            cpu_str,
            gpu_str,
            procs[i].state);
    }
    
    if (total_procs > max_display_rows) {
        mvwprintw(win, 6, max_x - 25, "[ Scroll: %d/%d ]", proc_scroll_offset, total_procs - max_display_rows);
    }

    free(procs);
    free(curr_proc_times);
}
