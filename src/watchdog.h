#ifndef SYSWARD_WATCHDOG_H
#define SYSWARD_WATCHDOG_H

#include "metrics.h"

#define MAX_WARNINGS 8

typedef struct {
    double cpu_warn;    /* -1 = disabled */
    double mem_warn;    /* -1 = disabled */
    double temp_warn;   /* -1 = disabled */
    double disk_warn;   /* -1 = disabled */
} watchdog_config_t;

typedef struct {
    char messages[MAX_WARNINGS][256];
    int count;
} watchdog_result_t;

/*
 * Check metrics against thresholds, populate warnings.
 * Logs warnings to stderr with timestamps.
 */
void watchdog_check(const system_metrics_t *m, const watchdog_config_t *cfg,
                    watchdog_result_t *result);

/*
 * Initialize watchdog config with all thresholds disabled.
 */
void watchdog_init(watchdog_config_t *cfg);

#endif /* SYSWARD_WATCHDOG_H */
