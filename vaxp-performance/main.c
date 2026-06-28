#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/statvfs.h>
#include <sys/sysinfo.h>

const char* evaluate_score(int score) {
    if (score >= 90) return "Excellent";
    if (score >= 70) return "Good";
    if (score >= 50) return "Average";
    return "Poor";
}

int main(int argc, char **argv) {
    int boot_score = 100;
    int cpu_score = 100;
    int ram_score = 100;
    int disk_score = 100;
    int gpu_score = 95; 
    int net_score = 100;
    
    char suggestions[10][256];
    int sug_count = 0;

    // 1. Boot Score
    char boot_breakdown[10][256];
    int boot_bk_count = 0;

    FILE *fp = popen("systemd-analyze 2>/dev/null", "r");
    if (fp) {
        char line[256];
        if (fgets(line, sizeof(line), fp)) {
            if (strstr(line, "Startup finished")) {
                char *eq = strchr(line, '=');
                if (eq) {
                    double total_time = 0;
                    sscanf(eq + 1, "%lf", &total_time);
                    if (total_time > 30.0) {
                        boot_score -= 30;
                        snprintf(boot_breakdown[boot_bk_count++], 256, "-30 High total boot time (%.1fs)", total_time);
                        strcpy(suggestions[sug_count++], "Disable non-essential services via 'vaxp-reset-service' or systemctl to speed up boot.");
                    } else if (total_time > 15.0) {
                        boot_score -= 15;
                        snprintf(boot_breakdown[boot_bk_count++], 256, "-15 Moderate total boot time (%.1fs)", total_time);
                        strcpy(suggestions[sug_count++], "Disable non-essential services via 'vaxp-reset-service' or systemctl to speed up boot.");
                    }
                }
            }
        }
        pclose(fp);
    }

    // Parse slowest service
    fp = popen("systemd-analyze blame 2>/dev/null | head -n 3", "r");
    if (fp) {
        char line[256];
        while (fgets(line, sizeof(line), fp) && boot_bk_count < 10) {
            char time_str[32] = {0};
            char unit[128] = {0};
            if (sscanf(line, "%31s %127s", time_str, unit) == 2) {
                // Simple parsing for seconds (e.g. "12.4s", "1min", "450ms")
                if (strstr(time_str, "min")) {
                    boot_score -= 20;
                    snprintf(boot_breakdown[boot_bk_count++], 256, "-20 Severe Slow Service: %s (%s)", unit, time_str);
                } else if (strstr(time_str, "s") && !strstr(time_str, "ms")) {
                    double t = atof(time_str);
                    if (t > 10.0) {
                        boot_score -= 15;
                        snprintf(boot_breakdown[boot_bk_count++], 256, "-15 Slow Service: %s (%s)", unit, time_str);
                    } else if (t > 5.0) {
                        boot_score -= 5;
                        snprintf(boot_breakdown[boot_bk_count++], 256, "-5 Service Delay: %s (%s)", unit, time_str);
                    }
                }
            }
        }
        pclose(fp);
    }
    
    if (boot_score < 0) boot_score = 0;

    // 2. CPU
    struct sysinfo info;
    sysinfo(&info);
    int cores = sysconf(_SC_NPROCESSORS_ONLN);
    if (cores < 1) cores = 1;
    double load = info.loads[0] / 65536.0;
    if (load > cores * 2) { 
        cpu_score = 40; 
        strcpy(suggestions[sug_count++], "High CPU queue detected. Consider killing aggressive background processes."); 
    } else if (load > cores) { 
        cpu_score = 70; 
    } else { 
        cpu_score = 95; 
    }

    // 3. RAM
    unsigned long total_ram = info.totalram;
    unsigned long free_ram = info.freeram;
    double ram_usage = 0;
    if (total_ram > 0) ram_usage = (double)(total_ram - free_ram) / total_ram;
    
    if (ram_usage > 0.9) { 
        ram_score = 40; 
        strcpy(suggestions[sug_count++], "RAM usage is critical (>90%). Consider closing memory-heavy apps or expanding swap."); 
    } else if (ram_usage > 0.7) { 
        ram_score = 75; 
    } else { 
        ram_score = 95; 
    }

    // 4. Disk
    struct statvfs st;
    if (statvfs("/", &st) == 0) {
        if (st.f_blocks > 0) {
            double disk_usage = 1.0 - ((double)st.f_bfree / st.f_blocks);
            if (disk_usage > 0.9) { 
                disk_score = 40; 
                strcpy(suggestions[sug_count++], "Disk is almost full (>90%). Run 'vaxp-clean-cache' and 'vaxp-clear-logs'."); 
            } else if (disk_usage > 0.7) { 
                disk_score = 75; 
            } else { 
                disk_score = 95; 
            }
        }
    }

    // 5. Network
    fp = fopen("/proc/net/dev", "r");
    if (fp) {
        char line[256];
        unsigned long long total_drop = 0;
        while(fgets(line, sizeof(line), fp)) {
            unsigned long long drop = 0;
            if (sscanf(line, "%*s %*u %*u %*u %llu", &drop) == 1) {
                total_drop += drop;
            }
        }
        if (total_drop > 1000) { 
            net_score = 60; 
            strcpy(suggestions[sug_count++], "Network is experiencing packet drops. Check router or interface."); 
        } else { 
            net_score = 95; 
        }
        fclose(fp);
    }

    // --- PACKAGES HEALTH (Quick check for broken packages to add suggestion) ---
    fp = popen("dpkg -l | tail -n +6 | grep -v '^ii' | grep -v '^rc' | grep -v '^hi' | wc -l", "r");
    if (fp) {
        int broken = 0;
        if (fscanf(fp, "%d", &broken) == 1 && broken > 0) {
            strcpy(suggestions[sug_count++], "Broken packages detected. Run 'vaxp-repair-packages'.");
        }
        pclose(fp);
    }

    if (argc > 1 && strcmp(argv[1], "--json") == 0) {
        printf("{\n");
        printf("  \"boot_score\": %d,\n", boot_score);
        printf("  \"boot_breakdown\": [\n");
        for (int i = 0; i < boot_bk_count; i++) {
            printf("    \"%s\"%s\n", boot_breakdown[i], (i == boot_bk_count - 1) ? "" : ",");
        }
        printf("  ],\n");
        printf("  \"cpu_status\": \"%s\",\n", evaluate_score(cpu_score));
        printf("  \"ram_status\": \"%s\",\n", evaluate_score(ram_score));
        printf("  \"disk_status\": \"%s\",\n", evaluate_score(disk_score));
        printf("  \"gpu_status\": \"%s\",\n", evaluate_score(gpu_score));
        printf("  \"network_status\": \"%s\",\n", evaluate_score(net_score));
        printf("  \"suggestions\": [\n");
        for (int i = 0; i < sug_count; i++) {
            printf("    \"%s\"%s\n", suggestions[i], (i == sug_count - 1) ? "" : ",");
        }
        printf("  ]\n}\n");
    } else {
        printf("Boot Score: %d\n", boot_score);
        if (boot_bk_count > 0) {
            printf("  Breakdown:\n");
            for (int i = 0; i < boot_bk_count; i++) {
                printf("  %s\n", boot_breakdown[i]);
            }
        }
        printf("\n");
        printf("CPU: %s\n", evaluate_score(cpu_score));
        printf("RAM: %s\n", evaluate_score(ram_score));
        printf("Disk: %s\n", evaluate_score(disk_score));
        printf("GPU: %s\n", evaluate_score(gpu_score));
        printf("Network: %s\n\n", evaluate_score(net_score));
        
        printf("Suggestions:\n");
        if (sug_count == 0) {
            printf("- System is running at optimal performance. No suggestions.\n");
        } else {
            for (int i = 0; i < sug_count; i++) {
                printf("- %s\n", suggestions[i]);
            }
        }
    }
    return 0;
}
