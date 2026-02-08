#include "json.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int json_init(json_buf_t *j, size_t initial_capacity)
{
    j->buf = malloc(initial_capacity);
    if (!j->buf) {
        fprintf(stderr, "sysward: failed to allocate JSON buffer\n");
        return -1;
    }
    j->capacity = initial_capacity;
    j->length = 0;
    j->buf[0] = '\0';
    return 0;
}

void json_free(json_buf_t *j)
{
    free(j->buf);
    j->buf = NULL;
    j->capacity = 0;
    j->length = 0;
}

void json_append(json_buf_t *j, const char *fmt, ...)
{
    va_list args;
    int needed;
    size_t remaining;

    remaining = j->capacity - j->length;

    va_start(args, fmt);
    needed = vsnprintf(j->buf + j->length, remaining, fmt, args);
    va_end(args);

    if (needed < 0) {
        return;  /* Encoding error */
    }

    /* Grow buffer if needed */
    if ((size_t)needed >= remaining) {
        size_t new_capacity = j->capacity * 2;
        while (new_capacity < j->length + (size_t)needed + 1) {
            new_capacity *= 2;
        }

        char *new_buf = realloc(j->buf, new_capacity);
        if (!new_buf) {
            fprintf(stderr, "sysward: failed to grow JSON buffer\n");
            return;
        }

        j->buf = new_buf;
        j->capacity = new_capacity;

        /* Retry with larger buffer */
        va_start(args, fmt);
        vsnprintf(j->buf + j->length, j->capacity - j->length, fmt, args);
        va_end(args);
    }

    j->length += (size_t)needed;
}

int json_build_metrics(json_buf_t *j, const system_metrics_t *m)
{
    int i;

    json_append(j, "{\n");
    json_append(j, "  \"timestamp\": %ld,\n", (long)m->timestamp);
    json_append(j, "  \"hostname\": \"%s\",\n", m->hostname);
    json_append(j, "  \"uptime_seconds\": %ld,\n", m->uptime_seconds);

    /* CPU */
    json_append(j, "  \"cpu\": {\n");
    json_append(j, "    \"usage_percent\": %.1f,\n", m->cpu.usage_percent);
    json_append(j, "    \"cores\": %d,\n", m->cpu.core_count);
    json_append(j, "    \"load_avg_1m\": %.2f,\n", m->cpu.load_avg_1m);
    json_append(j, "    \"load_avg_5m\": %.2f,\n", m->cpu.load_avg_5m);
    json_append(j, "    \"load_avg_15m\": %.2f\n", m->cpu.load_avg_15m);
    json_append(j, "  },\n");

    /* Memory */
    json_append(j, "  \"memory\": {\n");
    json_append(j, "    \"total_bytes\": %llu,\n", m->memory.total_bytes);
    json_append(j, "    \"available_bytes\": %llu,\n", m->memory.available_bytes);
    json_append(j, "    \"used_bytes\": %llu,\n", m->memory.used_bytes);
    json_append(j, "    \"usage_percent\": %.1f,\n", m->memory.usage_percent);
    json_append(j, "    \"swap_total_bytes\": %llu,\n", m->memory.swap_total);
    json_append(j, "    \"swap_used_bytes\": %llu\n", m->memory.swap_used);
    json_append(j, "  },\n");

    /* Temperature */
    json_append(j, "  \"temperature\": {\n");
    if (m->temperature.cpu_celsius >= 0) {
        json_append(j, "    \"cpu_celsius\": %.1f\n", m->temperature.cpu_celsius);
    } else {
        json_append(j, "    \"cpu_celsius\": null\n");
    }
    json_append(j, "  },\n");

    /* Disk */
    json_append(j, "  \"disk\": {\n");
    json_append(j, "    \"filesystems\": [\n");
    for (i = 0; i < m->disk_count; i++) {
        json_append(j, "      {\n");
        json_append(j, "        \"mount\": \"%s\",\n", m->disks[i].mount);
        json_append(j, "        \"total_bytes\": %llu,\n", m->disks[i].total_bytes);
        json_append(j, "        \"used_bytes\": %llu,\n", m->disks[i].used_bytes);
        json_append(j, "        \"available_bytes\": %llu,\n", m->disks[i].available_bytes);
        json_append(j, "        \"usage_percent\": %.1f\n", m->disks[i].usage_percent);
        json_append(j, "      }%s\n", (i < m->disk_count - 1) ? "," : "");
    }
    json_append(j, "    ]\n");
    json_append(j, "  },\n");

    /* Network */
    json_append(j, "  \"network\": {\n");
    json_append(j, "    \"interfaces\": [\n");
    for (i = 0; i < m->interface_count; i++) {
        json_append(j, "      {\n");
        json_append(j, "        \"name\": \"%s\",\n", m->interfaces[i].name);
        json_append(j, "        \"rx_bytes\": %llu,\n", m->interfaces[i].rx_bytes);
        json_append(j, "        \"tx_bytes\": %llu,\n", m->interfaces[i].tx_bytes);
        json_append(j, "        \"rx_rate_bytes_sec\": %.0f,\n", m->interfaces[i].rx_rate);
        json_append(j, "        \"tx_rate_bytes_sec\": %.0f\n", m->interfaces[i].tx_rate);
        json_append(j, "      }%s\n", (i < m->interface_count - 1) ? "," : "");
    }
    json_append(j, "    ]\n");
    json_append(j, "  }\n");

    json_append(j, "}\n");

    return 0;
}

int json_build_health(json_buf_t *j, const system_metrics_t *m,
                      const watchdog_result_t *warnings)
{
    int i;
    const char *status = (warnings && warnings->count > 0) ? "warning" : "ok";

    json_append(j, "{\n");
    json_append(j, "  \"status\": \"%s\",\n", status);
    json_append(j, "  \"uptime_seconds\": %ld,\n", m->uptime_seconds);
    json_append(j, "  \"warnings\": [");

    if (warnings && warnings->count > 0) {
        json_append(j, "\n");
        for (i = 0; i < warnings->count; i++) {
            json_append(j, "    \"%s\"%s\n",
                       warnings->messages[i],
                       (i < warnings->count - 1) ? "," : "");
        }
        json_append(j, "  ");
    }

    json_append(j, "]\n");
    json_append(j, "}\n");

    return 0;
}
