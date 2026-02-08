#include "metrics.h"
#include "util.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define PROC_STAT_PATH      "/proc/stat"
#define PROC_MEMINFO_PATH   "/proc/meminfo"
#define PROC_LOADAVG_PATH   "/proc/loadavg"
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
