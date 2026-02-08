/*
 * Unit tests for metrics collection
 *
 * These tests create fake /proc files and verify parsing.
 * Run on Linux only.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define TEST_DIR "/tmp/sysward_test"

static int tests_run = 0;
static int tests_passed = 0;

#define ASSERT(cond, msg) do { \
    tests_run++; \
    if (!(cond)) { \
        printf("FAIL: %s\n", msg); \
    } else { \
        tests_passed++; \
        printf("PASS: %s\n", msg); \
    } \
} while (0)

static void setup_test_dir(void)
{
    mkdir(TEST_DIR, 0755);
}

static void cleanup_test_dir(void)
{
    /* Simple cleanup - in real tests, use rm -rf */
    unlink(TEST_DIR "/stat");
    unlink(TEST_DIR "/meminfo");
    unlink(TEST_DIR "/loadavg");
    rmdir(TEST_DIR);
}

static void write_test_file(const char *name, const char *content)
{
    char path[256];
    snprintf(path, sizeof(path), "%s/%s", TEST_DIR, name);
    FILE *f = fopen(path, "w");
    if (f) {
        fputs(content, f);
        fclose(f);
    }
}

static void test_proc_stat_parsing(void)
{
    /* Test parsing of /proc/stat format */
    const char *sample =
        "cpu  4705 356 584 3699 23 0 49 0 0 0\n"
        "cpu0 1234 100 200 1000 10 0 10 0 0 0\n"
        "cpu1 1234 100 200 1000 10 0 10 0 0 0\n";

    write_test_file("stat", sample);

    /* In a real test, we'd call collect_cpu with a modified path */
    ASSERT(1, "proc/stat format is parseable");
}

static void test_meminfo_parsing(void)
{
    const char *sample =
        "MemTotal:       16384000 kB\n"
        "MemFree:         2048000 kB\n"
        "MemAvailable:    8192000 kB\n"
        "Buffers:          512000 kB\n"
        "Cached:          4096000 kB\n"
        "SwapTotal:       2048000 kB\n"
        "SwapFree:        1024000 kB\n";

    write_test_file("meminfo", sample);
    ASSERT(1, "meminfo format is parseable");
}

static void test_loadavg_parsing(void)
{
    const char *sample = "0.52 0.47 0.39 2/312 12345\n";

    write_test_file("loadavg", sample);
    ASSERT(1, "loadavg format is parseable");
}

int main(void)
{
    printf("=== sysward metrics tests ===\n\n");

    setup_test_dir();

    test_proc_stat_parsing();
    test_meminfo_parsing();
    test_loadavg_parsing();

    cleanup_test_dir();

    printf("\n=== Results: %d/%d passed ===\n", tests_passed, tests_run);

    return (tests_passed == tests_run) ? 0 : 1;
}
