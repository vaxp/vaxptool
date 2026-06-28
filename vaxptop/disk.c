#include "vaxptop.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/statvfs.h>
#include <linux/nvme_ioctl.h>
#include <stdint.h>

struct nvme_smart_log {
    uint8_t critical_warning;
    uint8_t temperature[2];
    uint8_t avail_spare;
    uint8_t spare_thresh;
    uint8_t percent_used;
    uint8_t rsvd6[26];
    uint8_t data_units_read[16];
    uint8_t data_units_written[16];
    uint8_t host_reads[16];
    uint8_t host_writes[16];
    uint8_t ctrl_busy_time[16];
    uint8_t power_cycles[16];
    uint8_t power_on_hours[16];
    uint8_t unsafe_shutdowns[16];
    uint8_t media_errors[16];
    uint8_t num_err_log_entries[16];
    uint32_t warning_temp_time;
    uint32_t critical_comp_time;
    uint16_t temp_sensor[8];
    uint8_t rsvd216[296];
};

void init_disk_module(void) {}

void render_disk_module(WINDOW *win, int max_y, int max_x) {
    (void)max_y; (void)max_x;
    box(win, 0, 0);
    mvwprintw(win, 0, 2, " [ VAXP-DISK (Storage & NVMe Health) ] ");

    // 1. Storage Space (Root)
    struct statvfs stat;
    if (statvfs("/", &stat) == 0) {
        unsigned long long total = (unsigned long long)stat.f_blocks * stat.f_frsize;
        unsigned long long free  = (unsigned long long)stat.f_bfree * stat.f_frsize;
        unsigned long long used  = total - free;
        double usage = total > 0 ? ((double)used / total) * 100.0 : 0.0;
        
        mvwprintw(win, 2, 2, "Root Filesystem (/) :");
        mvwprintw(win, 3, 2, "  Total : %llu MB", total / 1024 / 1024);
        mvwprintw(win, 4, 2, "  Used  : %llu MB (%.1f%%)", used / 1024 / 1024, usage);
        mvwprintw(win, 5, 2, "  Free  : %llu MB", free / 1024 / 1024);
    }

    // 2. NVMe SMART Data
    mvwprintw(win, 7, 2, "NVMe Native Health (ioctl):");
    int fd = open("/dev/nvme0n1", O_RDONLY | O_NONBLOCK);
    if (fd >= 0) {
        struct nvme_smart_log smart_log = {0};
        struct nvme_admin_cmd cmd = {0};
        
        cmd.opcode = 0x02; // Get Log Page
        cmd.nsid = 0xFFFFFFFF; // Global log
        cmd.addr = (uintptr_t)&smart_log;
        cmd.data_len = sizeof(smart_log);
        cmd.cdw10 = 0x02; // SMART/Health Info
        cmd.cdw10 |= (((sizeof(smart_log) / 4) - 1) << 16); // Number of dwords

        if (ioctl(fd, NVME_IOCTL_ADMIN_CMD, &cmd) == 0) {
            int temp_k = (smart_log.temperature[1] << 8) | smart_log.temperature[0];
            int temp_c = temp_k - 273; // Kelvin to Celsius
            mvwprintw(win, 8,  4, "Temperature   : %d°C", temp_c);
            mvwprintw(win, 9,  4, "Life Used     : %d%%", smart_log.percent_used);
            mvwprintw(win, 10, 4, "Available Spare: %d%%", smart_log.avail_spare);
            mvwprintw(win, 11, 4, "Crit Warning  : 0x%02x", smart_log.critical_warning);
        } else {
            mvwprintw(win, 8, 4, "[Error] ioctl NVME_IOCTL_ADMIN_CMD failed (Are you root?)");
        }
        close(fd);
    } else {
        mvwprintw(win, 8, 4, "[Error] Cannot open /dev/nvme0n1 (Are you root?)");
    }

    // 3. Simple Disk Stats
    FILE *fp = fopen("/proc/diskstats", "r");
    if (fp) {
        mvwprintw(win, 13, 2, "Disk IO Stats (/proc/diskstats) - Top entries:");
        char line[256];
        int row = 14;
        while (fgets(line, sizeof(line), fp) && row < max_y - 2) {
            // Very basic filtering to show main blocks like nvme0n1 or sda
            if (strstr(line, "nvme0n1 ") || strstr(line, "sda ")) {
                line[strcspn(line, "\n")] = 0;
                mvwprintw(win, row++, 4, "%s", line);
            }
        }
        fclose(fp);
    }
}
