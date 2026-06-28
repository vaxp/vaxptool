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
    
    // 1. Failed Logins
    char failed_logins[10][256];
    int failed_count = 0;
    FILE *fp = popen("journalctl -u ssh --no-pager -n 100 2>/dev/null | grep 'Failed password' | tail -n 5", "r");
    if (fp) {
        char line[256];
        while (fgets(line, sizeof(line), fp) && failed_count < 10) {
            line[strcspn(line, "\n")] = 0;
            strncpy(failed_logins[failed_count++], line, 255);
        }
        pclose(fp);
    }
    
    // 2. Open Ports
    char open_ports[20][256];
    int port_count = 0;
    fp = popen("ss -tln | tail -n +2 | awk '{print $4}'", "r");
    if (fp) {
        char line[256];
        while (fgets(line, sizeof(line), fp) && port_count < 20) {
            line[strcspn(line, "\n")] = 0;
            strncpy(open_ports[port_count++], line, 255);
        }
        pclose(fp);
    }
    
    // 3. Firewall
    char firewall_status[256] = "Unknown";
    fp = popen("ufw status 2>/dev/null", "r");
    if (fp) {
        char line[256];
        if (fgets(line, sizeof(line), fp)) {
            line[strcspn(line, "\n")] = 0;
            strncpy(firewall_status, line, 255);
        }
        pclose(fp);
    } else {
        strcpy(firewall_status, "ufw not found");
    }
    
    // 4. Sudo Users
    char sudo_users[256] = "";
    fp = popen("getent group sudo | cut -d: -f4", "r");
    if (fp) {
        if (fgets(sudo_users, sizeof(sudo_users), fp)) {
            sudo_users[strcspn(sudo_users, "\n")] = 0;
        }
        pclose(fp);
    }
    
    if (json_mode) {
        printf("{\n");
        printf("  \"firewall_status\": ");
        print_json_string(firewall_status);
        printf(",\n  \"sudo_users\": ");
        print_json_string(sudo_users);
        printf(",\n  \"failed_ssh_logins\": [\n");
        for (int i = 0; i < failed_count; i++) {
            printf("    ");
            print_json_string(failed_logins[i]);
            printf("%s\n", (i == failed_count - 1) ? "" : ",");
        }
        printf("  ],\n");
        printf("  \"listening_ports\": [\n");
        for (int i = 0; i < port_count; i++) {
            printf("    ");
            print_json_string(open_ports[i]);
            printf("%s\n", (i == port_count - 1) ? "" : ",");
        }
        printf("  ]\n}\n");
    } else {
        printf("=== VAXP SECURITY AUDIT ===\n\n");
        printf("[ Firewall Status ]\n%s\n\n", firewall_status);
        printf("[ Sudo Users ]\n%s\n\n", sudo_users);
        
        printf("[ Failed SSH Logins (Last 5) ]\n");
        if (failed_count == 0) printf("No failed logins detected.\n");
        else {
            for(int i=0; i<failed_count; i++) printf("- %s\n", failed_logins[i]);
        }
        
        printf("\n[ Listening TCP Ports ]\n");
        if (port_count == 0) printf("No open ports detected.\n");
        else {
            for(int i=0; i<port_count; i++) printf("- %s\n", open_ports[i]);
        }
    }
    
    return 0;
}
