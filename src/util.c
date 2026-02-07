#include "util.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

int read_file_to_buf(const char *path, char *buf, size_t bufsize)
{
    int fd = -1;
    ssize_t total = 0;
    ssize_t n;

    if (bufsize == 0) {
        return -1;
    }

    fd = open(path, O_RDONLY);
    if (fd < 0) {
        fprintf(stderr, "sysward: failed to open %s: %s\n", path, strerror(errno));
        return -1;
    }

    /* Read until EOF or buffer full (leave room for null terminator) */
    while ((size_t)total < bufsize - 1) {
        n = read(fd, buf + total, bufsize - 1 - (size_t)total);
        if (n < 0) {
            fprintf(stderr, "sysward: failed to read %s: %s\n", path, strerror(errno));
            close(fd);
            return -1;
        }
        if (n == 0) {
            break;  /* EOF */
        }
        total += n;
    }

    buf[total] = '\0';
    close(fd);
    return (int)total;
}

void safe_strncpy(char *dst, const char *src, size_t size)
{
    if (size == 0) {
        return;
    }

    size_t i;
    for (i = 0; i < size - 1 && src[i] != '\0'; i++) {
        dst[i] = src[i];
    }
    dst[i] = '\0';
}

void timestamp_now(char *buf, size_t size)
{
    time_t now = time(NULL);
    struct tm *tm_info = gmtime(&now);

    if (tm_info == NULL || size == 0) {
        if (size > 0) {
            buf[0] = '\0';
        }
        return;
    }

    strftime(buf, size, "%Y-%m-%dT%H:%M:%SZ", tm_info);
}
