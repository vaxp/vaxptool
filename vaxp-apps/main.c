#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void print_json_string(const char *str) {
    printf("\"");
    while (*str) {
        if (*str == '"') printf("\\\"");
        else if (*str == '\\') printf("\\\\");
        else if (*str == '\n') printf("\\n");
        else if (*str == '\r') printf("\\r");
        else if (*str == '\t') printf("\\t");
        else printf("%c", *str);
        str++;
    }
    printf("\"");
}

int main(int argc, char **argv) {
    int json_mode = (argc > 1 && strcmp(argv[1], "--json") == 0);
    
    // 1. Docker
    char docker_apps[20][256];
    int docker_count = 0;
    FILE *fp = popen("docker ps -a --format \"{{.Names}} [{{.Status}}]\" 2>/dev/null", "r");
    if (fp) {
        char line[256];
        while (fgets(line, sizeof(line), fp) && docker_count < 20) {
            line[strcspn(line, "\n")] = 0;
            strncpy(docker_apps[docker_count++], line, 255);
        }
        pclose(fp);
    }
    
    // 2. Flatpak
    char flatpak_apps[20][256];
    int flatpak_count = 0;
    fp = popen("flatpak list --app --columns=application 2>/dev/null", "r");
    if (fp) {
        char line[256];
        while (fgets(line, sizeof(line), fp) && flatpak_count < 20) {
            line[strcspn(line, "\n")] = 0;
            if (strlen(line) > 3) strncpy(flatpak_apps[flatpak_count++], line, 255);
        }
        pclose(fp);
    }
    
    // 3. Snap
    char snap_apps[20][256];
    int snap_count = 0;
    fp = popen("snap list 2>/dev/null | tail -n +2 | awk '{print $1 \" [\" $3 \"]\"}'", "r");
    if (fp) {
        char line[256];
        while (fgets(line, sizeof(line), fp) && snap_count < 20) {
            line[strcspn(line, "\n")] = 0;
            if (strlen(line) > 2) strncpy(snap_apps[snap_count++], line, 255);
        }
        pclose(fp);
    }
    
    // 4. APT Updates
    int pending_updates = 0;
    fp = popen("apt-get -s upgrade 2>/dev/null | grep 'upgraded,'", "r");
    if (fp) {
        char line[256];
        if (fgets(line, sizeof(line), fp)) {
            sscanf(line, "%d", &pending_updates);
        }
        pclose(fp);
    }
    
    if (json_mode) {
        printf("{\n");
        printf("  \"pending_apt_updates\": %d,\n", pending_updates);
        printf("  \"docker_containers\": [\n");
        for (int i = 0; i < docker_count; i++) {
            printf("    ");
            print_json_string(docker_apps[i]);
            printf("%s\n", (i == docker_count - 1) ? "" : ",");
        }
        printf("  ],\n  \"flatpak_apps\": [\n");
        for (int i = 0; i < flatpak_count; i++) {
            printf("    ");
            print_json_string(flatpak_apps[i]);
            printf("%s\n", (i == flatpak_count - 1) ? "" : ",");
        }
        printf("  ],\n  \"snap_apps\": [\n");
        for (int i = 0; i < snap_count; i++) {
            printf("    ");
            print_json_string(snap_apps[i]);
            printf("%s\n", (i == snap_count - 1) ? "" : ",");
        }
        printf("  ]\n}\n");
    } else {
        printf("=== VAXP APPS & CONTAINERS ===\n\n");
        printf("[ Pending APT Updates ]: %d packages\n\n", pending_updates);
        
        printf("[ Docker Containers ]\n");
        if (docker_count == 0) printf("No Docker containers found.\n");
        else {
            for(int i=0; i<docker_count; i++) printf("- %s\n", docker_apps[i]);
        }
        
        printf("\n[ Flatpak Applications ]\n");
        if (flatpak_count == 0) printf("No Flatpak apps found.\n");
        else {
            for(int i=0; i<flatpak_count; i++) printf("- %s\n", flatpak_apps[i]);
        }
        
        printf("\n[ Snap Applications ]\n");
        if (snap_count == 0) printf("No Snap apps found.\n");
        else {
            for(int i=0; i<snap_count; i++) printf("- %s\n", snap_apps[i]);
        }
    }
    
    return 0;
}
