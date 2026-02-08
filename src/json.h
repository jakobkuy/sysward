#ifndef SYSWARD_JSON_H
#define SYSWARD_JSON_H

#include "metrics.h"
#include "watchdog.h"
#include <stddef.h>

/*
 * Growable JSON string buffer
 */
typedef struct {
    char *buf;
    size_t capacity;
    size_t length;
} json_buf_t;

/*
 * Initialize JSON buffer with given capacity.
 * Returns 0 on success, -1 on allocation failure.
 */
int json_init(json_buf_t *j, size_t initial_capacity);

/*
 * Free JSON buffer memory.
 */
void json_free(json_buf_t *j);

/*
 * Append formatted string to JSON buffer.
 * Automatically grows buffer if needed.
 */
void json_append(json_buf_t *j, const char *fmt, ...);

/*
 * Build complete metrics JSON response.
 * Returns 0 on success, -1 on error.
 */
int json_build_metrics(json_buf_t *j, const system_metrics_t *m);

/*
 * Build health status JSON response.
 * Returns 0 on success, -1 on error.
 */
int json_build_health(json_buf_t *j, const system_metrics_t *m,
                      const watchdog_result_t *warnings);

#endif /* SYSWARD_JSON_H */
