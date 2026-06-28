#include "vaxphealth.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/statvfs.h>
#include <mntent.h>

void init_fs_module(void) {}

void render_fs_module(WINDOW *win, int max_y, int max_x) {
    box(win, 0, 0);
    mvwprintw(win, 0, 2, " [ VAXP-FILESYSTEM (Inodes, Mounts, Corruption) ] ");

    int row = 2;

    // 1. Inode Usage
    mvwprintw(win, row++, 2, "[ Inode Usage (/) ]");
    struct statvfs st;
    if (statvfs("/", &st) == 0) {
        unsigned long long total_inodes = st.f_files;
        unsigned long long free_inodes = st.f_ffree;
        unsigned long long used_inodes = total_inodes - free_inodes;
        double usage = total_inodes > 0 ? (double)used_inodes / total_inodes * 100.0 : 0;
        
        mvwprintw(win, row++, 4, "Total: %llu  Used: %llu (%.1f%%)  Free: %llu", 
            total_inodes, used_inodes, usage, free_inodes);
        
        if (usage > 90.0) {
            mvwprintw(win, row++, 4, "WARNING: Inode usage is critically high!");
        } else {
            mvwprintw(win, row++, 4, "OK: Inode usage is healthy.");
        }
    } else {
        mvwprintw(win, row++, 4, "ERR: Could not read statvfs for /");
    }

    row++;

    // 2. Read-Only Mounts / Mount Errors
    mvwprintw(win, row++, 2, "[ Read-Only & Problematic Mounts ]");
    FILE *mnt = setmntent("/proc/mounts", "r");
    int ro_issues = 0;
    if (mnt) {
        struct mntent *m;
        while ((m = getmntent(mnt))) {
            // Ignore virtual filesystems and snaps
            if (strncmp(m->mnt_fsname, "/dev/", 5) != 0) continue;
            if (strstr(m->mnt_dir, "/snap/")) continue;

            if (hasmntopt(m, "ro")) {
                mvwprintw(win, row++, 4, "WARN: %s mounted as Read-Only (ro) on %s", m->mnt_fsname, m->mnt_dir);
                ro_issues++;
            }
        }
        endmntent(mnt);
    }
    if (ro_issues == 0) {
        mvwprintw(win, row++, 4, "OK: All physical filesystems are mounted rw.");
    }

    row++;

    // 3. Filesystem Corruption Indicators (dmesg)
    mvwprintw(win, row++, 2, "[ Filesystem Corruption Indicators ]");
    FILE *fp = popen("dmesg -l err,crit,alert,emerg | grep -iE 'ext4-fs error|btrfs|xfs|corruption|read error|write error'", "r");
    int fs_errors = 0;
    if (fp) {
        char line[256];
        while (fgets(line, sizeof(line), fp)) {
            line[strcspn(line, "\n")] = 0;
            if (strlen(line) > (size_t)(max_x - 6)) line[max_x - 6] = '\0';
            mvwprintw(win, row++, 4, "ERR: %s", line);
            fs_errors++;
            if (row >= max_y - 2) break;
        }
        pclose(fp);
    }
    if (fs_errors == 0) {
        mvwprintw(win, row++, 4, "OK: No filesystem corruption indicators in dmesg.");
    }
}
