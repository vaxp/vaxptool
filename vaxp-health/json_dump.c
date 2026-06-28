#include "vaxphealth.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/statvfs.h>
#include <mntent.h>

// Helper to escape JSON strings simply
void print_json_string(const char *str) {
    printf("\"");
    while (*str) {
        if (*str == '"' || *str == '\\') {
            printf("\\%c", *str);
        } else if (*str == '\n') {
            printf("\\n");
        } else {
            putchar(*str);
        }
        str++;
    }
    printf("\"");
}

const char* categorize_journal_error(const char* line) {
    if (strstr(line, "pam_unix") || strstr(line, "auth") || strstr(line, "Failed password")) return "Authentication Failure";
    if (strstr(line, "ext4-fs") || strstr(line, "btrfs") || strstr(line, "corruption")) return "Filesystem Error";
    if (strstr(line, "Out of memory") || strstr(line, "oom-killer")) return "Out Of Memory (OOM)";
    if (strstr(line, "I/O error") || strstr(line, "Buffer I/O") || strstr(line, "ata")) return "Disk/IO Error";
    if (strstr(line, "segfault") || strstr(line, "core dumped")) return "Process Crash";
    if (strstr(line, "NetworkManager") || strstr(line, "wpa_supplicant")) return "Network Error";
    if (strstr(line, "usb") || strstr(line, "acpi") || strstr(line, "pci")) return "Hardware/Driver Error";
    return "General Error";
}

const char* get_journal_severity(const char* category) {
    if (strcmp(category, "Filesystem Error") == 0) return "critical";
    if (strcmp(category, "Out Of Memory (OOM)") == 0) return "critical";
    if (strcmp(category, "Disk/IO Error") == 0) return "critical";
    if (strcmp(category, "Process Crash") == 0) return "critical";
    if (strcmp(category, "Authentication Failure") == 0) return "warning";
    if (strcmp(category, "Network Error") == 0) return "warning";
    if (strcmp(category, "Hardware/Driver Error") == 0) return "warning";
    return "warning";
}

typedef struct {
    char raw[512];
    const char *category;
    const char *severity;
} JournalError;

void run_json_dump(void) {
    printf("{\n");

    // --- HEALTH ---
    printf("  \"health\": {\n");
    
    printf("    \"missing_files\": [");
    const char *files_to_check[] = {"/etc/passwd", "/etc/fstab", "/etc/group", "/etc/shadow", "/etc/os-release"};
    int first = 1;
    for (size_t i = 0; i < sizeof(files_to_check)/sizeof(files_to_check[0]); i++) {
        if (access(files_to_check[i], F_OK) != 0) {
            if (!first) printf(", ");
            printf("\"%s\"", files_to_check[i]);
            first = 0;
        }
    }
    printf("],\n");

    printf("    \"failed_units\": [");
    FILE *fp = popen("systemctl --failed --no-pager --no-legend", "r");
    first = 1;
    if (fp) {
        char line[256];
        while (fgets(line, sizeof(line), fp)) {
            if (strlen(line) > 5 && strncmp(line, "0 loaded units", 14) != 0) {
                line[strcspn(line, "\n")] = 0;
                if (!first) printf(", ");
                print_json_string(line);
                first = 0;
            }
        }
        pclose(fp);
    }
    printf("],\n");

    printf("    \"journal\": {\n");
    JournalError j_errs[100];
    int j_count = 0;
    int cat_auth = 0, cat_fs = 0, cat_oom = 0, cat_disk = 0, cat_crash = 0, cat_net = 0, cat_hw = 0, cat_gen = 0;

    fp = popen("journalctl -p 3 -b --no-pager -n 30 2>/dev/null", "r");
    if (fp) {
        char line[512];
        while (fgets(line, sizeof(line), fp) && j_count < 100) {
            if (strlen(line) > 5) {
                line[strcspn(line, "\n")] = 0;
                strncpy(j_errs[j_count].raw, line, 511);
                j_errs[j_count].category = categorize_journal_error(line);
                j_errs[j_count].severity = get_journal_severity(j_errs[j_count].category);

                if (strcmp(j_errs[j_count].category, "Authentication Failure") == 0) cat_auth++;
                else if (strcmp(j_errs[j_count].category, "Filesystem Error") == 0) cat_fs++;
                else if (strcmp(j_errs[j_count].category, "Out Of Memory (OOM)") == 0) cat_oom++;
                else if (strcmp(j_errs[j_count].category, "Disk/IO Error") == 0) cat_disk++;
                else if (strcmp(j_errs[j_count].category, "Process Crash") == 0) cat_crash++;
                else if (strcmp(j_errs[j_count].category, "Network Error") == 0) cat_net++;
                else if (strcmp(j_errs[j_count].category, "Hardware/Driver Error") == 0) cat_hw++;
                else cat_gen++;

                j_count++;
            }
        }
        pclose(fp);
    }

    printf("      \"summary\": {\n");
    printf("        \"Authentication Failure\": %d,\n", cat_auth);
    printf("        \"Filesystem Error\": %d,\n", cat_fs);
    printf("        \"Out Of Memory (OOM)\": %d,\n", cat_oom);
    printf("        \"Disk/IO Error\": %d,\n", cat_disk);
    printf("        \"Process Crash\": %d,\n", cat_crash);
    printf("        \"Network Error\": %d,\n", cat_net);
    printf("        \"Hardware/Driver Error\": %d,\n", cat_hw);
    printf("        \"General Error\": %d\n", cat_gen);
    printf("      },\n");

    printf("      \"details\": [\n");
    for (int i = 0; i < j_count; i++) {
        if (i > 0) printf(",\n");
        printf("        {\n");
        printf("          \"raw\": ");
        print_json_string(j_errs[i].raw);
        printf(",\n          \"category\": \"%s\",\n", j_errs[i].category);
        printf("          \"severity\": \"%s\"\n", j_errs[i].severity);
        printf("        }");
    }
    printf("\n      ]\n    }\n  },\n");

    // --- PACKAGES ---
    printf("  \"packages\": {\n");
    printf("    \"broken\": [");
    fp = popen("dpkg -l | tail -n +6", "r");
    first = 1;
    if (fp) {
        char line[512];
        while (fgets(line, sizeof(line), fp)) {
            if (strlen(line) < 4) continue;
            if (strncmp(line, "ii", 2) == 0 || strncmp(line, "rc", 2) == 0 || strncmp(line, "hi", 2) == 0) continue;
            line[strcspn(line, "\n")] = 0;
            if (!first) printf(", ");
            print_json_string(line);
            first = 0;
        }
        pclose(fp);
    }
    printf("],\n");

    printf("    \"apt_check_errors\": [");
    fp = popen("apt-get check 2>&1", "r");
    first = 1;
    if (fp) {
        char line[256];
        while (fgets(line, sizeof(line), fp)) {
            if (strstr(line, "Reading") || strstr(line, "Building")) continue;
            if (strlen(line) > 5) {
                line[strcspn(line, "\n")] = 0;
                if (!first) printf(", ");
                print_json_string(line);
                first = 0;
            }
        }
        pclose(fp);
    }
    printf("]\n  },\n");

    // --- FILESYSTEM ---
    printf("  \"filesystem\": {\n");
    
    struct statvfs st;
    double inode_usage = 0.0;
    if (statvfs("/", &st) == 0 && st.f_files > 0) {
        inode_usage = 100.0 * (double)(st.f_files - st.f_ffree) / st.f_files;
    }
    printf("    \"inode_usage_percent\": %.2f,\n", inode_usage);

    printf("    \"ro_mounts\": [");
    FILE *mnt = setmntent("/proc/mounts", "r");
    first = 1;
    if (mnt) {
        struct mntent *m;
        while ((m = getmntent(mnt))) {
            if (strncmp(m->mnt_fsname, "/dev/", 5) != 0) continue;
            if (strstr(m->mnt_dir, "/snap/")) continue;
            if (hasmntopt(m, "ro")) {
                if (!first) printf(", ");
                printf("{\"fsname\": \"%s\", \"dir\": \"%s\"}", m->mnt_fsname, m->mnt_dir);
                first = 0;
            }
        }
        endmntent(mnt);
    }
    printf("],\n");

    printf("    \"corruption_indicators\": [");
    fp = popen("dmesg -l err,crit,alert,emerg | grep -iE 'ext4-fs error|btrfs|xfs|corruption|read error|write error'", "r");
    first = 1;
    if (fp) {
        char line[256];
        while (fgets(line, sizeof(line), fp)) {
            line[strcspn(line, "\n")] = 0;
            if (!first) printf(", ");
            print_json_string(line);
            first = 0;
        }
        pclose(fp);
    }
    printf("]\n  }\n");

    printf("}\n");
}
