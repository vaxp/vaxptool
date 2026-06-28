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
    
    // 1. DNS Servers
    char dns_servers[5][128];
    int dns_count = 0;
    FILE *fp = fopen("/etc/resolv.conf", "r");
    if (fp) {
        char line[256];
        while (fgets(line, sizeof(line), fp) && dns_count < 5) {
            if (strncmp(line, "nameserver", 10) == 0) {
                line[strcspn(line, "\n")] = 0;
                char *ip = line + 11;
                while(*ip == ' ') ip++;
                strncpy(dns_servers[dns_count++], ip, 127);
            }
        }
        fclose(fp);
    }
    
    // 2. Default Gateway
    char gateway[128] = "None";
    fp = popen("ip route show default | awk '{print $3}' | head -n 1", "r");
    if (fp) {
        if (fgets(gateway, sizeof(gateway), fp)) {
            gateway[strcspn(gateway, "\n")] = 0;
        }
        pclose(fp);
    }
    
    // 3. ARP Devices
    char arp_devices[20][256];
    int arp_count = 0;
    fp = popen("ip neighbor show | awk '{print $1, $5}'", "r");
    if (fp) {
        char line[256];
        while (fgets(line, sizeof(line), fp) && arp_count < 20) {
            line[strcspn(line, "\n")] = 0;
            if (strlen(line) > 5) {
                strncpy(arp_devices[arp_count++], line, 255);
            }
        }
        pclose(fp);
    }
    
    // 4. Connectivity Test
    int is_online = (system("ping -c 1 -W 2 8.8.8.8 >/dev/null 2>&1") == 0);
    
    if (json_mode) {
        printf("{\n");
        printf("  \"internet_connected\": %s,\n", is_online ? "true" : "false");
        printf("  \"default_gateway\": ");
        print_json_string(gateway);
        printf(",\n  \"dns_servers\": [\n");
        for (int i = 0; i < dns_count; i++) {
            printf("    ");
            print_json_string(dns_servers[i]);
            printf("%s\n", (i == dns_count - 1) ? "" : ",");
        }
        printf("  ],\n  \"arp_devices\": [\n");
        for (int i = 0; i < arp_count; i++) {
            printf("    ");
            print_json_string(arp_devices[i]);
            printf("%s\n", (i == arp_count - 1) ? "" : ",");
        }
        printf("  ]\n}\n");
    } else {
        printf("=== VAXP NETWORK DIAGNOSTICS ===\n\n");
        printf("[ Internet Connectivity ]\n%s\n\n", is_online ? "ONLINE" : "OFFLINE");
        printf("[ Default Gateway ]\n%s\n\n", gateway);
        
        printf("[ DNS Servers ]\n");
        if (dns_count == 0) printf("No DNS configured.\n");
        else {
            for(int i=0; i<dns_count; i++) printf("- %s\n", dns_servers[i]);
        }
        
        printf("\n[ Local Network Devices (ARP) ]\n");
        if (arp_count == 0) printf("No local devices found.\n");
        else {
            for(int i=0; i<arp_count; i++) printf("- %s\n", arp_devices[i]);
        }
    }
    
    return 0;
}
