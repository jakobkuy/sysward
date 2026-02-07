#ifndef SYSWARD_METRICS_H
#define SYSWARD_METRICS_H

#include <time.h>

/*
 * CPU metrics from /proc/stat
 * Tracks previous readings for delta-based usage calculation
 */
typedef struct {
    double usage_percent;
    int core_count;
    double load_avg_1m;
    double load_avg_5m;
    double load_avg_15m;
    /* Internal: previous jiffies for delta calculation */
    unsigned long long prev_total;
    unsigned long long prev_idle;
} cpu_metrics_t;

/*
 * Memory metrics from /proc/meminfo
 */
typedef struct {
    unsigned long long total_bytes;
    unsigned long long available_bytes;
    unsigned long long used_bytes;
    double usage_percent;
    unsigned long long swap_total;
    unsigned long long swap_used;
} mem_metrics_t;

/*
 * Temperature from /sys/class/thermal/thermal_zone*
 */
typedef struct {
    double cpu_celsius;  /* -1 if unavailable */
} temp_metrics_t;

/*
 * Disk usage via statvfs()
 */
typedef struct {
    char mount[256];
    unsigned long long total_bytes;
    unsigned long long used_bytes;
    unsigned long long available_bytes;
    double usage_percent;
} disk_metrics_t;

/*
 * Network interface stats from /proc/net/dev
 * Tracks previous readings for rate calculation
 */
typedef struct {
    char name[32];
    unsigned long long rx_bytes;
    unsigned long long tx_bytes;
    double rx_rate;   /* bytes/sec */
    double tx_rate;   /* bytes/sec */
    /* Internal: previous values for rate calculation */
    unsigned long long prev_rx;
    unsigned long long prev_tx;
} net_metrics_t;

#define MAX_DISKS 16
#define MAX_INTERFACES 8

/*
 * Complete system metrics snapshot
 */
typedef struct {
    time_t timestamp;
    char hostname[256];
    long uptime_seconds;
    cpu_metrics_t cpu;
    mem_metrics_t memory;
    temp_metrics_t temperature;
    disk_metrics_t disks[MAX_DISKS];
    int disk_count;
    net_metrics_t interfaces[MAX_INTERFACES];
    int interface_count;
    /* Internal: time of last collection for rate calculations */
    time_t last_collection;
} system_metrics_t;

/*
 * Initialize metrics struct and take first baseline readings.
 * Must be called before metrics_collect().
 * Returns 0 on success, -1 on fatal error.
 */
int metrics_init(system_metrics_t *m);

/*
 * Collect all current metrics.
 * Computes deltas from previous readings for CPU usage and network rates.
 * Returns 0 on success, -1 on fatal error.
 * Individual metric failures are non-fatal (values set to -1 or 0).
 */
int metrics_collect(system_metrics_t *m);

/* Individual collectors (called by metrics_collect) */
int collect_cpu(cpu_metrics_t *cpu);
int collect_memory(mem_metrics_t *mem);
int collect_loadavg(cpu_metrics_t *cpu);
int collect_temperature(temp_metrics_t *temp);
int collect_disks(disk_metrics_t *disks, int *count);
int collect_network(net_metrics_t *interfaces, int *count, time_t elapsed);
int collect_uptime(long *uptime_seconds);
int collect_hostname(char *buf, size_t len);

#endif /* SYSWARD_METRICS_H */
