#include "watchdog.h"
#include "util.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

void watchdog_init(watchdog_config_t *cfg)
{
    cfg->cpu_warn = -1.0;
    cfg->mem_warn = -1.0;
    cfg->temp_warn = -1.0;
    cfg->disk_warn = -1.0;
}

static void add_warning(watchdog_result_t *result, const char *fmt, ...)
{
    if (result->count >= MAX_WARNINGS) {
        return;
    }

    va_list args;
    va_start(args, fmt);
    vsnprintf(result->messages[result->count], sizeof(result->messages[0]), fmt, args);
    va_end(args);

    /* Log to stderr with timestamp */
    char ts[32];
    timestamp_now(ts, sizeof(ts));
    fprintf(stderr, "[%s] WARNING: %s\n", ts, result->messages[result->count]);

    result->count++;
}

void watchdog_check(const system_metrics_t *m, const watchdog_config_t *cfg,
                    watchdog_result_t *result)
{
    int i;

    memset(result, 0, sizeof(*result));

    /* CPU usage check */
    if (cfg->cpu_warn >= 0 && m->cpu.usage_percent > cfg->cpu_warn) {
        add_warning(result, "CPU usage %.1f%% exceeds threshold %.0f%%",
                   m->cpu.usage_percent, cfg->cpu_warn);
    }

    /* Memory usage check */
    if (cfg->mem_warn >= 0 && m->memory.usage_percent > cfg->mem_warn) {
        add_warning(result, "Memory usage %.1f%% exceeds threshold %.0f%%",
                   m->memory.usage_percent, cfg->mem_warn);
    }

    /* Temperature check */
    if (cfg->temp_warn >= 0 && m->temperature.cpu_celsius >= 0 &&
        m->temperature.cpu_celsius > cfg->temp_warn) {
        add_warning(result, "CPU temperature %.1f°C exceeds threshold %.0f°C",
                   m->temperature.cpu_celsius, cfg->temp_warn);
    }

    /* Disk usage check (all filesystems) */
    if (cfg->disk_warn >= 0) {
        for (i = 0; i < m->disk_count; i++) {
            if (m->disks[i].usage_percent > cfg->disk_warn) {
                add_warning(result, "Disk %s usage %.1f%% exceeds threshold %.0f%%",
                           m->disks[i].mount, m->disks[i].usage_percent, cfg->disk_warn);
            }
        }
    }
}
