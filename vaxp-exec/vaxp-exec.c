#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <libgen.h>

void run_cmd(const char* cmd) {
    printf("[*] Executing: %s\n", cmd);
    int ret = system(cmd);
    if (ret == 0) {
        printf("[+] Success.\n");
    } else {
        printf("[-] Failed with exit code %d.\n", ret);
    }
}

int main(int argc, char **argv) {
    char *prog_name = basename(argv[0]);

    if (strcmp(prog_name, "vaxp-repair-packages") == 0) {
        run_cmd("dpkg --configure -a");
        run_cmd("apt-get install -f -y");
    } 
    else if (strcmp(prog_name, "vaxp-clean-cache") == 0) {
        run_cmd("apt-get clean");
        run_cmd("journalctl --vacuum-time=3d");
        run_cmd("rm -rf ~/.cache/* 2>/dev/null");
        run_cmd("rm -rf /root/.cache/* 2>/dev/null");
    } 
    else if (strcmp(prog_name, "vaxp-rebuild-initramfs") == 0) {
        run_cmd("update-initramfs -u");
    } 
    else if (strcmp(prog_name, "vaxp-reset-service") == 0) {
        if (argc < 2) {
            printf("Usage: vaxp-reset-service <service_name>\n");
            return 1;
        }
        char cmd[256];
        snprintf(cmd, sizeof(cmd), "systemctl restart %s", argv[1]);
        run_cmd(cmd);
    } 
    else if (strcmp(prog_name, "vaxp-repair-boot") == 0) {
        run_cmd("update-grub");
    } 
    else if (strcmp(prog_name, "vaxp-clear-logs") == 0) {
        run_cmd("journalctl --vacuum-time=1s");
        run_cmd("truncate -s 0 /var/log/syslog 2>/dev/null");
        run_cmd("truncate -s 0 /var/log/auth.log 2>/dev/null");
        run_cmd("truncate -s 0 /var/log/kern.log 2>/dev/null");
    } 
    else {
        printf("Unknown execution tool: %s\n", prog_name);
        printf("Available tools (symlink this binary to these names):\n");
        printf("  vaxp-repair-packages\n");
        printf("  vaxp-clean-cache\n");
        printf("  vaxp-rebuild-initramfs\n");
        printf("  vaxp-reset-service\n");
        printf("  vaxp-repair-boot\n");
        printf("  vaxp-clear-logs\n");
        return 1;
    }

    return 0;
}
