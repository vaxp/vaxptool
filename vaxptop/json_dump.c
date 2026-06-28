#include "vaxptop.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <dirent.h>
#include <ctype.h>
#include <time.h>
#include <sys/statvfs.h>

extern unsigned long long get_system_cpu_time(void);
extern unsigned long long get_drm_engine_time(int pid);

struct ProcStat {
    int pid;
    unsigned long long total_time;
    unsigned long long gpu_ns;
};

unsigned long long get_system_cpu_idle_time() {
    FILE *fp = fopen("/proc/stat", "r");
    if (!fp) return 0;
    unsigned long long user, nice, system, idle;
    char cpu[16];
    if (fscanf(fp, "%s %llu %llu %llu %llu", cpu, &user, &nice, &system, &idle) == 5) {
        fclose(fp);
        return idle;
    }
    fclose(fp);
    return 0;
}

void get_network_stats(unsigned long long *rx, unsigned long long *tx) {
    *rx = 0; *tx = 0;
    FILE *fp = fopen("/proc/net/dev", "r");
    if (!fp) return;
    char line[256];
    while (fgets(line, sizeof(line), fp)) {
        char iface[32];
        unsigned long long r, t;
        if (sscanf(line, "%31[^:]: %llu %*u %*u %*u %*u %*u %*u %*u %llu", iface, &r, &t) == 3) {
            if (strstr(iface, "lo") == NULL) { // skip loopback
                *rx += r;
                *tx += t;
            }
        }
    }
    fclose(fp);
}

void run_json_dump(void) {
    printf("{\n");

    // Pre-sleep Data Collection
    unsigned long long prev_sys_time = get_system_cpu_time();
    unsigned long long prev_idle_time = get_system_cpu_idle_time();
    unsigned long long prev_rx = 0, prev_tx = 0;
    get_network_stats(&prev_rx, &prev_tx);
    
    struct timespec prev_time, curr_time;
    clock_gettime(CLOCK_MONOTONIC, &prev_time);

    int max_procs = 4096;
    struct ProcStat *prev_procs = malloc(sizeof(struct ProcStat) * max_procs);
    int prev_count = 0;

    DIR *dir = opendir("/proc");
    if (dir) {
        struct dirent *ent;
        while ((ent = readdir(dir)) != NULL && prev_count < max_procs) {
            if (!isdigit(ent->d_name[0])) continue;
            int pid = atoi(ent->d_name);
            
            char path_stat[256];
            snprintf(path_stat, sizeof(path_stat), "/proc/%d/stat", pid);
            FILE *stat_fp = fopen(path_stat, "r");
            unsigned long long utime = 0, stime = 0;
            if (stat_fp) {
                char stat_buf[1024];
                if (fgets(stat_buf, sizeof(stat_buf), stat_fp)) {
                    char *rparen = strrchr(stat_buf, ')');
                    if (rparen) {
                        sscanf(rparen + 2, "%*c %*d %*d %*d %*d %*d %*u %*lu %*lu %*lu %*lu %llu %llu", &utime, &stime);
                    }
                }
                fclose(stat_fp);
            }
            prev_procs[prev_count].pid = pid;
            prev_procs[prev_count].total_time = utime + stime;
            prev_procs[prev_count].gpu_ns = get_drm_engine_time(pid);
            prev_count++;
        }
        closedir(dir);
    }

    // Sleep to calculate usage deltas
    usleep(500000); 

    // Post-sleep Data Collection
    unsigned long long curr_sys_time = get_system_cpu_time();
    unsigned long long curr_idle_time = get_system_cpu_idle_time();
    unsigned long long curr_rx = 0, curr_tx = 0;
    get_network_stats(&curr_rx, &curr_tx);
    clock_gettime(CLOCK_MONOTONIC, &curr_time);

    unsigned long long sys_time_diff = curr_sys_time - prev_sys_time;
    unsigned long long idle_time_diff = curr_idle_time - prev_idle_time;
    double global_cpu_usage = 0.0;
    if (sys_time_diff > 0) {
        global_cpu_usage = 100.0 * (1.0 - (double)idle_time_diff / (double)sys_time_diff);
    }

    unsigned long long elapsed_ns = (curr_time.tv_sec - prev_time.tv_sec) * 1000000000ULL + (curr_time.tv_nsec - prev_time.tv_nsec);
    double elapsed_sec = elapsed_ns / 1000000000.0;
    int n_cpus = sysconf(_SC_NPROCESSORS_ONLN);
    if (n_cpus < 1) n_cpus = 1;

    // --- CPU Section ---
    FILE *load_fp = fopen("/proc/loadavg", "r");
    double load1 = 0, load5 = 0, load15 = 0;
    if (load_fp) {
        fscanf(load_fp, "%lf %lf %lf", &load1, &load5, &load15);
        fclose(load_fp);
    }
    printf("  \"cpu\": {\n");
    printf("    \"usage\": \"%.2f%%\",\n", global_cpu_usage);
    printf("    \"cores\": %d,\n", n_cpus);
    printf("    \"load_avg\": [%.2f, %.2f, %.2f]\n", load1, load5, load15);
    printf("  },\n");

    // --- Memory Section ---
    FILE *fp = fopen("/proc/meminfo", "r");
    unsigned long mem_total = 0, mem_available = 0, swap_total = 0, swap_free = 0;
    if (fp) {
        char line[256];
        while (fgets(line, sizeof(line), fp)) {
            char key[64];
            unsigned long val;
            if (sscanf(line, "%63[^:]: %lu", key, &val) == 2) {
                if (strcmp(key, "MemTotal") == 0) mem_total = val;
                else if (strcmp(key, "MemAvailable") == 0) mem_available = val;
                else if (strcmp(key, "SwapTotal") == 0) swap_total = val;
                else if (strcmp(key, "SwapFree") == 0) swap_free = val;
            }
        }
        fclose(fp);
    }
    unsigned long mem_used = mem_total - mem_available;
    double mem_usage = mem_total > 0 ? (double)mem_used / mem_total * 100.0 : 0.0;
    unsigned long swap_used = swap_total - swap_free;
    double swap_usage = swap_total > 0 ? (double)swap_used / swap_total * 100.0 : 0.0;
    
    printf("  \"memory\": {\n");
    printf("    \"total\": \"%.1f MB\",\n", mem_total / 1024.0);
    printf("    \"used\": \"%.1f MB\",\n", mem_used / 1024.0);
    printf("    \"usage\": \"%.2f%%\",\n", mem_usage);
    printf("    \"swap_usage\": \"%.2f%%\"\n", swap_usage);
    printf("  },\n");

    // --- Disk Section ---
    struct statvfs st;
    unsigned long long total_disk = 0, used_disk = 0;
    double disk_usage = 0.0;
    if (statvfs("/", &st) == 0) {
        total_disk = (unsigned long long)st.f_blocks * st.f_frsize;
        unsigned long long free_disk = (unsigned long long)st.f_bfree * st.f_frsize;
        used_disk = total_disk - free_disk;
        if (total_disk > 0) disk_usage = 100.0 * (double)used_disk / (double)total_disk;
    }
    printf("  \"disk\": {\n");
    printf("    \"total\": \"%.1f GB\",\n", total_disk / (1024.0 * 1024.0 * 1024.0));
    printf("    \"used\": \"%.1f GB\",\n", used_disk / (1024.0 * 1024.0 * 1024.0));
    printf("    \"usage\": \"%.2f%%\"\n", disk_usage);
    printf("  },\n");

    // --- Network Section ---
    double rx_speed = (curr_rx - prev_rx) / elapsed_sec; // Bytes per sec
    double tx_speed = (curr_tx - prev_tx) / elapsed_sec;
    printf("  \"network\": {\n");
    printf("    \"rx_speed\": \"%.2f KB/s\",\n", rx_speed / 1024.0);
    printf("    \"tx_speed\": \"%.2f KB/s\"\n", tx_speed / 1024.0);
    printf("  },\n");

    // --- Boot Section ---
    FILE *up = fopen("/proc/uptime", "r");
    double uptime = 0;
    if (up) {
        fscanf(up, "%lf", &uptime);
        fclose(up);
    }
    int up_hours = (int)(uptime / 3600);
    int up_mins = (int)((uptime - up_hours * 3600) / 60);
    printf("  \"boot\": {\n");
    printf("    \"uptime\": \"%dh %dm\"\n", up_hours, up_mins);
    printf("  },\n");

    // --- Processes Section ---
    printf("  \"processes\": [\n");

    dir = opendir("/proc");
    if (dir) {
        struct dirent *ent;
        int first_proc = 1;
        while ((ent = readdir(dir)) != NULL) {
            if (!isdigit(ent->d_name[0])) continue;
            int pid = atoi(ent->d_name);
            
            char path_status[256], path_stat[256];
            snprintf(path_status, sizeof(path_status), "/proc/%d/status", pid);
            snprintf(path_stat, sizeof(path_stat), "/proc/%d/stat", pid);
            
            FILE *fp_stat = fopen(path_status, "r");
            if (!fp_stat) continue;
            
            char name[64] = "Unknown";
            long vm_rss = 0;
            char line[256];
            while (fgets(line, sizeof(line), fp_stat)) {
                if (strncmp(line, "Name:", 5) == 0) sscanf(line, "Name:\t%63s", name);
                else if (strncmp(line, "VmRSS:", 6) == 0) sscanf(line, "VmRSS:\t%ld", &vm_rss);
            }
            fclose(fp_stat);

            if (vm_rss < 10240) continue; // Skip tiny processes < 10MB to save JSON size

            FILE *stat_fp = fopen(path_stat, "r");
            unsigned long long utime = 0, stime = 0;
            if (stat_fp) {
                char stat_buf[1024];
                if (fgets(stat_buf, sizeof(stat_buf), stat_fp)) {
                    char *rparen = strrchr(stat_buf, ')');
                    if (rparen) {
                        sscanf(rparen + 2, "%*c %*d %*d %*d %*d %*d %*u %*lu %*lu %*lu %*lu %llu %llu", &utime, &stime);
                    }
                }
                fclose(stat_fp);
            }
            unsigned long long total_time = utime + stime;
            unsigned long long gpu_ns = get_drm_engine_time(pid);

            double cpu_usage = 0.0;
            double gpu_usage = 0.0;
            
            for (int j = 0; j < prev_count; j++) {
                if (prev_procs[j].pid == pid) {
                    if (sys_time_diff > 0) {
                        unsigned long long time_diff = total_time - prev_procs[j].total_time;
                        cpu_usage = 100.0 * n_cpus * ((double)time_diff / (double)sys_time_diff);
                    }
                    if (gpu_ns >= prev_procs[j].gpu_ns && elapsed_ns > 0) {
                        unsigned long long gpu_diff = gpu_ns - prev_procs[j].gpu_ns;
                        gpu_usage = 100.0 * ((double)gpu_diff / (double)elapsed_ns);
                    }
                    break;
                }
            }

            if (!first_proc) printf(",\n");
            first_proc = 0;
            
            printf("    {\n");
            printf("      \"pid\": %d,\n", pid);
            printf("      \"name\": \"%s\",\n", name);
            printf("      \"ram\": \"%.1f MB\",\n", vm_rss / 1024.0);
            printf("      \"cpu\": \"%.1f%%\",\n", cpu_usage);
            printf("      \"gpu\": \"%.1f%%\"\n", gpu_usage);
            printf("    }");
        }
        closedir(dir);
    }
    free(prev_procs);

    printf("\n  ]\n");
    printf("}\n");
}
