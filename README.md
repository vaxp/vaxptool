# VAXP-OS Tool Suite (vaxptool)

A high-performance, modular system diagnostic, auditing, and execution suite written in C. It is designed both for human system administrators (via fast interactive TUIs) and AI Agents (via structured JSON APIs) to maintain, repair, and evaluate system health seamlessly.

## 🛠️ Modules Overview

The suite is divided into four main pillars:

### 1. `vaxptop` (System & Process Monitor)
A resource monitoring tool built with `ncurses` that provides live telemetry of the system.
- **Features:** CPU, RAM, Disk, Network, GPU, and process monitoring. Supports real-time sorting and keyboard scrolling.
- **Human Usage:** `sudo ./vaxptop/vaxptop` (Use arrow keys to navigate tabs).
- **AI Usage:** `sudo ./vaxptop/vaxptop --json`
- **Output Sample (JSON):**
  ```json
  {
    "cpu": { "cores": 4, "usage_percent": 12.5 },
    "ram": { "total_GB": 15.6, "used_GB": 4.2 },
    "processes": [
      {"pid": 1, "cmd": "systemd", "cpu_percent": 0.1, "mem_percent": 0.2}
    ]
  }
  ```

### 2. `vaxp-health` (System Auditor & Diagnostics)
A deep-scanning tool that inspects the OS for silent errors, missing dependencies, and filesystem corruption.
- **Features:** Checks critical system files, scans `dpkg`/`apt` for broken packages, evaluates `statvfs` for inode limits, and categorizes `journalctl` & `dmesg` errors by severity (warning/critical).
- **Human Usage:** `sudo ./vaxp-health/vaxphealth`
- **AI Usage:** `sudo ./vaxp-health/vaxphealth --json`
- **Output Sample (JSON):**
  ```json
  {
    "health": {
      "journal": {
        "summary": { "Authentication Failure": 10, "Process Crash": 0 },
        "details": [
          { "raw": "pam_unix(sudo:auth): conversation failed", "category": "Authentication Failure", "severity": "warning" }
        ]
      }
    },
    "packages": { "broken": [], "apt_check_errors": [] }
  }
  ```

### 3. `vaxp-performance` (AI Grading & Bottleneck Analyzer)
Evaluates system bottlenecks and assigns performance scores (Excellent, Good, Average, Poor) with actionable suggestions.
- **Features:** Boot time breakdown, CPU load vs. core count analysis, RAM/Swap pressure checks, Disk space limits, and Network drops. 
- **Human Usage:** `./vaxp-performance/vaxp-performance`
- **AI Usage:** `./vaxp-performance/vaxp-performance --json`
- **Output Sample (JSON):**
  ```json
  {
    "boot_score": 55,
    "boot_breakdown": [
      "-30 High total boot time (37.1s)",
      "-5 Service Delay: NetworkManager-wait-online.service (8.6s)"
    ],
    "cpu_status": "Excellent",
    "suggestions": [
      "Disable non-essential services via 'vaxp-reset-service' or systemctl to speed up boot."
    ]
  }
  ```

### 4. `vaxp-exec` (Execution & Surgical Repair Suite)
A unified multi-call binary (like BusyBox) mapped via symlinks to provide one-touch fixes for issues detected by the other tools.
- **Features:** Avoids messy shell scripts by using a centralized C dispatcher.
- **Available Commands:**
  - `vaxp-repair-packages` (Fixes broken dpkg/apt states)
  - `vaxp-clean-cache` (Cleans apt caches and journalctl vacuums)
  - `vaxp-rebuild-initramfs` (Updates initramfs image)
  - `vaxp-reset-service <service_name>` (Restarts a problematic service)
  - `vaxp-repair-boot` (Updates GRUB loader)
  - `vaxp-clear-logs` (Truncates heavy log files safely)
- **Usage:**
  ```bash
  sudo ./vaxp-exec/vaxp-clean-cache
  ```

### 5. `vaxp-security` (Security & Firewall Shield)
A critical auditing tool to monitor the attack surface and potential breaches.
- **Features:** Detects failed SSH logins, lists listening TCP ports, checks UFW firewall status, and audits `sudo` group members.
- **Human Usage:** `sudo ./vaxp-security/vaxp-security`
- **AI Usage:** `sudo ./vaxp-security/vaxp-security --json`

### 6. `vaxp-network` (Network Connectivity & Topology)
A deep network diagnostics tool.
- **Features:** Performs active ping checks (8.8.8.8), reads default gateway, resolves DNS configurations, and maps local ARP devices.
- **Human Usage:** `./vaxp-network/vaxp-network`
- **AI Usage:** `./vaxp-network/vaxp-network --json`

### 7. `vaxp-apps` (Application & Container Monitor)
Keeps track of high-level packages and containers.
- **Features:** Lists Docker/Podman containers, Flatpak applications, Snap applications, and counts pending APT security updates.
- **Human Usage:** `./vaxp-apps/vaxp-apps`
- **AI Usage:** `./vaxp-apps/vaxp-apps --json`

---
## 🚀 Installation & Compilation
All tools are written in standard C and use minimal dependencies (`ncurses`).

1. Compile each tool inside its directory using:
   ```bash
   make
   # Or manually:
   gcc -Wall -O2 main.c -lncurses -o <tool_name>
   ```
2. The `vaxp-exec` suite requires symlinks to function. Run inside `vaxp-exec/`:
   ```bash
   ln -s vaxp-exec vaxp-clean-cache
   ln -s vaxp-exec vaxp-repair-packages
   # ... etc
   ```

*Designed exclusively for VAXP-OS.*
# vaxptool
