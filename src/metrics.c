#include "metrics.h"
#include "util.h"

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/statvfs.h>
#include <unistd.h>

#define PROC_STAT_PATH      "/proc/stat"
#define PROC_MEMINFO_PATH   "/proc/meminfo"
#define PROC_LOADAVG_PATH   "/proc/loadavg"
#define PROC_UPTIME_PATH    "/proc/uptime"
#define PROC_NET_DEV_PATH   "/proc/net/dev"
#define SYS_THERMAL_PATH    "/sys/class/thermal"
#define BUF_SIZE            4096

int collect_cpu(cpu_metrics_t *cpu)
{
    char buf[BUF_SIZE];
    unsigned long long user, nice, system, idle, iowait, irq, softirq, steal;
    unsigned long long total, idle_total;

    if (read_file_to_buf(PROC_STAT_PATH, buf, sizeof(buf)) < 0) {
        return -1;
    }

    /* Parse first line: cpu  user nice system idle iowait irq softirq steal ... */
    if (sscanf(buf, "cpu %llu %llu %llu %llu %llu %llu %llu %llu",
               &user, &nice, &system, &idle, &iowait, &irq, &softirq, &steal) != 8) {
        fprintf(stderr, "sysward: failed to parse /proc/stat\n");
        return -1;
    }

    /* Calculate total and idle jiffies */
    total = user + nice + system + idle + iowait + irq + softirq + steal;
    idle_total = idle + iowait;

    /* Calculate CPU usage from delta */
    if (cpu->prev_total == 0) {
        /* First reading - no delta available yet */
        cpu->usage_percent = 0.0;
    } else {
        unsigned long long total_delta = total - cpu->prev_total;
        unsigned long long idle_delta = idle_total - cpu->prev_idle;

        if (total_delta > 0) {
            cpu->usage_percent = 100.0 * (1.0 - (double)idle_delta / (double)total_delta);
        }
        /* If total_delta == 0, keep previous usage_percent */
    }

    /* Store current values for next iteration */
    cpu->prev_total = total;
    cpu->prev_idle = idle_total;

    /* Count CPU cores by counting "cpu0", "cpu1", etc. lines */
    cpu->core_count = 0;
    char *line = buf;
    while ((line = strstr(line, "\ncpu")) != NULL) {
        line++;
        if (line[3] >= '0' && line[3] <= '9') {
            cpu->core_count++;
        }
    }

    return 0;
}

int collect_loadavg(cpu_metrics_t *cpu)
{
    char buf[256];

    if (read_file_to_buf(PROC_LOADAVG_PATH, buf, sizeof(buf)) < 0) {
        return -1;
    }

    if (sscanf(buf, "%lf %lf %lf",
               &cpu->load_avg_1m, &cpu->load_avg_5m, &cpu->load_avg_15m) != 3) {
        fprintf(stderr, "sysward: failed to parse /proc/loadavg\n");
        return -1;
    }

    return 0;
}

int collect_memory(mem_metrics_t *mem)
{
    char buf[BUF_SIZE];
    char *line;
    unsigned long long mem_total = 0, mem_available = 0, mem_free = 0;
    unsigned long long buffers = 0, cached = 0;
    unsigned long long swap_total = 0, swap_free = 0;

    if (read_file_to_buf(PROC_MEMINFO_PATH, buf, sizeof(buf)) < 0) {
        return -1;
    }

    /* Parse key: value pairs line by line */
    line = buf;
    while (*line) {
        if (strncmp(line, "MemTotal:", 9) == 0) {
            sscanf(line + 9, "%llu", &mem_total);
        } else if (strncmp(line, "MemAvailable:", 13) == 0) {
            sscanf(line + 13, "%llu", &mem_available);
        } else if (strncmp(line, "MemFree:", 8) == 0) {
            sscanf(line + 8, "%llu", &mem_free);
        } else if (strncmp(line, "Buffers:", 8) == 0) {
            sscanf(line + 8, "%llu", &buffers);
        } else if (strncmp(line, "Cached:", 7) == 0) {
            /* Avoid matching "SwapCached:" */
            if (line == buf || *(line - 1) == '\n') {
                sscanf(line + 7, "%llu", &cached);
            }
        } else if (strncmp(line, "SwapTotal:", 10) == 0) {
            sscanf(line + 10, "%llu", &swap_total);
        } else if (strncmp(line, "SwapFree:", 9) == 0) {
            sscanf(line + 9, "%llu", &swap_free);
        }

        /* Move to next line */
        while (*line && *line != '\n') line++;
        if (*line) line++;
    }

    /* Values in /proc/meminfo are in kB, convert to bytes */
    mem->total_bytes = mem_total * 1024;
    mem->swap_total = swap_total * 1024;
    mem->swap_used = (swap_total - swap_free) * 1024;

    /*
     * MemAvailable is the best estimate of available memory.
     * If not present (older kernels), fall back to Free + Buffers + Cached.
     */
    if (mem_available > 0) {
        mem->available_bytes = mem_available * 1024;
    } else {
        mem->available_bytes = (mem_free + buffers + cached) * 1024;
    }

    mem->used_bytes = mem->total_bytes - mem->available_bytes;

    if (mem->total_bytes > 0) {
        mem->usage_percent = 100.0 * (double)mem->used_bytes / (double)mem->total_bytes;
    } else {
        mem->usage_percent = 0.0;
    }

    return 0;
}

int collect_temperature(temp_metrics_t *temp)
{
    DIR *dir = NULL;
    struct dirent *entry;
    char path[512];
    char buf[64];
    int found = 0;
    long millidegrees;

    temp->cpu_celsius = -1.0;  /* Default: unavailable */

    dir = opendir(SYS_THERMAL_PATH);
    if (!dir) {
        /* Thermal zone not available - non-fatal */
        return 0;
    }

    while ((entry = readdir(dir)) != NULL) {
        if (strncmp(entry->d_name, "thermal_zone", 12) != 0) {
            continue;
        }

        snprintf(path, sizeof(path), "%s/%s/temp", SYS_THERMAL_PATH, entry->d_name);

        if (read_file_to_buf(path, buf, sizeof(buf)) > 0) {
            if (sscanf(buf, "%ld", &millidegrees) == 1) {
                temp->cpu_celsius = (double)millidegrees / 1000.0;
                found = 1;
                break;  /* Use first thermal zone */
            }
        }
    }

    closedir(dir);
    (void)found;  /* Suppress unused warning */
    return 0;
}

int collect_disks(disk_metrics_t *disks, int *count)
{
    struct statvfs stat;

    *count = 0;

    /* For simplicity, just monitor root filesystem */
    if (statvfs("/", &stat) == 0) {
        safe_strncpy(disks[0].mount, "/", sizeof(disks[0].mount));

        unsigned long long block_size = stat.f_frsize;
        disks[0].total_bytes = stat.f_blocks * block_size;
        disks[0].available_bytes = stat.f_bavail * block_size;
        disks[0].used_bytes = disks[0].total_bytes - (stat.f_bfree * block_size);

        if (disks[0].total_bytes > 0) {
            disks[0].usage_percent = 100.0 * (double)disks[0].used_bytes /
                                     (double)disks[0].total_bytes;
        } else {
            disks[0].usage_percent = 0.0;
        }

        *count = 1;
    }

    return 0;
}

int collect_network(net_metrics_t *interfaces, int *count, time_t elapsed)
{
    char buf[BUF_SIZE];
    char *line;
    int idx = 0;

    *count = 0;

    if (read_file_to_buf(PROC_NET_DEV_PATH, buf, sizeof(buf)) < 0) {
        return -1;
    }

    line = buf;

    /* Skip first two header lines */
    for (int i = 0; i < 2 && *line; i++) {
        while (*line && *line != '\n') line++;
        if (*line) line++;
    }

    /* Parse each interface line */
    while (*line && idx < MAX_INTERFACES) {
        char name[32];
        unsigned long long rx_bytes, tx_bytes;
        unsigned long long rx_packets, rx_errs, rx_drop, rx_fifo, rx_frame, rx_comp, rx_multi;
        unsigned long long tx_packets, tx_errs, tx_drop, tx_fifo, tx_colls, tx_carrier, tx_comp;

        /* Skip leading whitespace */
        while (*line == ' ') line++;

        /* Parse interface name */
        char *colon = strchr(line, ':');
        if (!colon) break;

        size_t name_len = (size_t)(colon - line);
        if (name_len >= sizeof(name)) name_len = sizeof(name) - 1;
        memcpy(name, line, name_len);
        name[name_len] = '\0';

        line = colon + 1;

        /* Parse values */
        if (sscanf(line, "%llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu %llu",
                   &rx_bytes, &rx_packets, &rx_errs, &rx_drop, &rx_fifo, &rx_frame, &rx_comp, &rx_multi,
                   &tx_bytes, &tx_packets, &tx_errs, &tx_drop, &tx_fifo, &tx_colls, &tx_carrier, &tx_comp) != 16) {
            /* Move to next line */
            while (*line && *line != '\n') line++;
            if (*line) line++;
            continue;
        }

        /* Skip loopback */
        if (strcmp(name, "lo") == 0) {
            while (*line && *line != '\n') line++;
            if (*line) line++;
            continue;
        }

        safe_strncpy(interfaces[idx].name, name, sizeof(interfaces[idx].name));
        interfaces[idx].rx_bytes = rx_bytes;
        interfaces[idx].tx_bytes = tx_bytes;

        /* Calculate rates */
        if (interfaces[idx].prev_rx > 0 && elapsed > 0) {
            interfaces[idx].rx_rate = (double)(rx_bytes - interfaces[idx].prev_rx) / (double)elapsed;
            interfaces[idx].tx_rate = (double)(tx_bytes - interfaces[idx].prev_tx) / (double)elapsed;
        } else {
            interfaces[idx].rx_rate = 0.0;
            interfaces[idx].tx_rate = 0.0;
        }

        interfaces[idx].prev_rx = rx_bytes;
        interfaces[idx].prev_tx = tx_bytes;

        idx++;

        /* Move to next line */
        while (*line && *line != '\n') line++;
        if (*line) line++;
    }

    *count = idx;
    return 0;
}

int collect_uptime(long *uptime_seconds)
{
    char buf[128];
    double uptime;

    if (read_file_to_buf(PROC_UPTIME_PATH, buf, sizeof(buf)) < 0) {
        return -1;
    }

    if (sscanf(buf, "%lf", &uptime) != 1) {
        fprintf(stderr, "sysward: failed to parse /proc/uptime\n");
        return -1;
    }

    *uptime_seconds = (long)uptime;
    return 0;
}

int collect_hostname(char *buf, size_t len)
{
    if (gethostname(buf, len) != 0) {
        safe_strncpy(buf, "unknown", len);
        return -1;
    }
    buf[len - 1] = '\0';  /* Ensure null termination */
    return 0;
}

int metrics_init(system_metrics_t *m)
{
    memset(m, 0, sizeof(*m));
    m->temperature.cpu_celsius = -1.0;

    /* Take initial readings for delta calculations */
    collect_cpu(&m->cpu);
    collect_network(m->interfaces, &m->interface_count, 0);

    m->last_collection = time(NULL);
    return 0;
}

int metrics_collect(system_metrics_t *m)
{
    time_t now = time(NULL);
    time_t elapsed = now - m->last_collection;

    m->timestamp = now;
    m->last_collection = now;

    /* Collect all metrics - failures are non-fatal */
    collect_hostname(m->hostname, sizeof(m->hostname));
    collect_uptime(&m->uptime_seconds);
    collect_cpu(&m->cpu);
    collect_loadavg(&m->cpu);
    collect_memory(&m->memory);
    collect_temperature(&m->temperature);
    collect_disks(m->disks, &m->disk_count);
    collect_network(m->interfaces, &m->interface_count, elapsed);

    return 0;
}
