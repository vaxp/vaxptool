#include "vaxptop.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

typedef struct {
    char name[32];
    unsigned long long rx_bytes;
    unsigned long long tx_bytes;
    unsigned long long rx_drop;
    unsigned long long tx_drop;
} NetIface;

static NetIface prev_ifaces[32];
static NetIface curr_ifaces[32];
static int iface_count = 0;

void init_net_module(void) {
    memset(prev_ifaces, 0, sizeof(prev_ifaces));
    memset(curr_ifaces, 0, sizeof(curr_ifaces));
}

void render_net_module(WINDOW *win, int max_y, int max_x) {
    box(win, 0, 0);
    mvwprintw(win, 0, 2, " [ VAXP-NETWORK (Traffic & Routing) ] ");

    FILE *fp = fopen("/proc/net/dev", "r");
    if (fp) {
        char line[256];
        iface_count = 0;
        // Skip first two header lines
        fgets(line, sizeof(line), fp);
        fgets(line, sizeof(line), fp);

        while (fgets(line, sizeof(line), fp) && iface_count < 32) {
            char *colon = strchr(line, ':');
            if (!colon) continue;
            *colon = ' '; // Replace colon with space to simplify sscanf

            unsigned long long rx_b, rx_p, rx_err, rx_drop, rx_fifo, rx_frame, rx_comp, rx_mcast;
            unsigned long long tx_b, tx_p, tx_err, tx_drop, tx_fifo, tx_colls, tx_carrier, tx_comp;
            char name[32];

            if (sscanf(line, "%31s %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu",
                       name, &rx_b, &rx_p, &rx_err, &rx_drop, &rx_fifo, &rx_frame, &rx_comp, &rx_mcast,
                       &tx_b, &tx_p, &tx_err, &tx_drop, &tx_fifo, &tx_colls, &tx_carrier, &tx_comp) >= 11) {
                
                strncpy(curr_ifaces[iface_count].name, name, 31);
                curr_ifaces[iface_count].rx_bytes = rx_b;
                curr_ifaces[iface_count].tx_bytes = tx_b;
                curr_ifaces[iface_count].rx_drop = rx_drop;
                curr_ifaces[iface_count].tx_drop = tx_drop;
                iface_count++;
            }
        }
        fclose(fp);
    }

    mvwprintw(win, 2, 2, "Network Interfaces & Bandwidth:");
    mvwprintw(win, 3, 2, "%-15s %-15s %-15s %-10s", "INTERFACE", "RX (KB/s)", "TX (KB/s)", "DROPS");
    mvwhline(win, 4, 2, ACS_HLINE, max_x - 4);

    int row = 5;
    for (int i = 0; i < iface_count && row < max_y - 6; i++) {
        // Find matching prev_iface to calculate diff
        unsigned long long rx_diff = 0, tx_diff = 0;
        for (int j = 0; j < 32; j++) {
            if (strcmp(curr_ifaces[i].name, prev_ifaces[j].name) == 0) {
                rx_diff = curr_ifaces[i].rx_bytes - prev_ifaces[j].rx_bytes;
                tx_diff = curr_ifaces[i].tx_bytes - prev_ifaces[j].tx_bytes;
                break;
            }
        }

        mvwprintw(win, row++, 2, "%-15s %-15.2f %-15.2f %llu", 
            curr_ifaces[i].name, 
            rx_diff / 1024.0, 
            tx_diff / 1024.0, 
            curr_ifaces[i].rx_drop + curr_ifaces[i].tx_drop);
    }

    // Save curr to prev
    memcpy(prev_ifaces, curr_ifaces, sizeof(curr_ifaces));

    // Print DNS
    row++;
    mvwprintw(win, row++, 2, "DNS Servers (/etc/resolv.conf):");
    fp = fopen("/etc/resolv.conf", "r");
    if (fp) {
        char line[256];
        while (fgets(line, sizeof(line), fp) && row < max_y - 2) {
            if (strncmp(line, "nameserver", 10) == 0) {
                line[strcspn(line, "\n")] = 0;
                mvwprintw(win, row++, 4, "%s", line);
            }
        }
        fclose(fp);
    }
}
