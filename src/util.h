#ifndef SYSWARD_UTIL_H
#define SYSWARD_UTIL_H

#include <stddef.h>

/*
 * Read entire file into buffer, null-terminate.
 * Returns bytes read (excluding null terminator) or -1 on error.
 */
int read_file_to_buf(const char *path, char *buf, size_t bufsize);

/*
 * Safe string copy with guaranteed null-termination.
 * Always null-terminates dst if size > 0.
 */
void safe_strncpy(char *dst, const char *src, size_t size);

/*
 * Get current time as ISO 8601 string (YYYY-MM-DDTHH:MM:SSZ).
 */
void timestamp_now(char *buf, size_t size);

#endif /* SYSWARD_UTIL_H */
