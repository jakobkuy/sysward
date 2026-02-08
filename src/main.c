#include "metrics.h"
#include "server.h"
#include "watchdog.h"

#include <errno.h>
#include <getopt.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define VERSION "0.1.0"
#define DEFAULT_PORT 8080
#define DEFAULT_INTERVAL 2

static volatile sig_atomic_t running = 1;

static void signal_handler(int sig)
{
    (void)sig;
    running = 0;
}

static void print_usage(const char *prog)
{
    printf("Usage: %s [OPTIONS]\n", prog);
    printf("\n");
    printf("Lightweight system monitoring daemon for Linux.\n");
    printf("\n");
    printf("Options:\n");
    printf("  -p, --port PORT        HTTP server port (default: %d)\n", DEFAULT_PORT);
    printf("  -i, --interval SECS    Metric collection interval (default: %d)\n", DEFAULT_INTERVAL);
    printf("  --cpu-warn PERCENT     CPU usage warning threshold\n");
    printf("  --mem-warn PERCENT     Memory usage warning threshold\n");
    printf("  --temp-warn CELSIUS    Temperature warning threshold\n");
    printf("  --disk-warn PERCENT    Disk usage warning threshold\n");
    printf("  -h, --help             Show this help message\n");
    printf("  -v, --version          Show version\n");
    printf("\n");
    printf("Endpoints:\n");
    printf("  GET /metrics           Full system metrics as JSON\n");
    printf("  GET /health            Health status with warnings\n");
}

static void print_version(void)
{
    printf("sysward %s\n", VERSION);
}

int main(int argc, char *argv[])
{
    int port = DEFAULT_PORT;
    int interval = DEFAULT_INTERVAL;
    int server_fd = -1;
    watchdog_config_t watchdog;
    system_metrics_t metrics;
    struct pollfd pfd;
    time_t last_collection = 0;
    int opt;

    static struct option long_options[] = {
        {"port",      required_argument, 0, 'p'},
        {"interval",  required_argument, 0, 'i'},
        {"cpu-warn",  required_argument, 0, 'C'},
        {"mem-warn",  required_argument, 0, 'M'},
        {"temp-warn", required_argument, 0, 'T'},
        {"disk-warn", required_argument, 0, 'D'},
        {"help",      no_argument,       0, 'h'},
        {"version",   no_argument,       0, 'v'},
        {0, 0, 0, 0}
    };

    watchdog_init(&watchdog);

    while ((opt = getopt_long(argc, argv, "p:i:hv", long_options, NULL)) != -1) {
        switch (opt) {
        case 'p':
            port = atoi(optarg);
            if (port <= 0 || port > 65535) {
                fprintf(stderr, "sysward: invalid port: %s\n", optarg);
                return 1;
            }
            break;
        case 'i':
            interval = atoi(optarg);
            if (interval <= 0) {
                fprintf(stderr, "sysward: invalid interval: %s\n", optarg);
                return 1;
            }
            break;
        case 'C':
            watchdog.cpu_warn = atof(optarg);
            break;
        case 'M':
            watchdog.mem_warn = atof(optarg);
            break;
        case 'T':
            watchdog.temp_warn = atof(optarg);
            break;
        case 'D':
            watchdog.disk_warn = atof(optarg);
            break;
        case 'h':
            print_usage(argv[0]);
            return 0;
        case 'v':
            print_version();
            return 0;
        default:
            print_usage(argv[0]);
            return 1;
        }
    }

    /* Set up signal handlers */
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    signal(SIGPIPE, SIG_IGN);  /* Ignore broken pipe */

    /* Initialize metrics */
    if (metrics_init(&metrics) < 0) {
        fprintf(stderr, "sysward: failed to initialize metrics\n");
        return 1;
    }

    /* Start server */
    server_fd = server_init(port);
    if (server_fd < 0) {
        return 1;
    }

    printf("sysward: listening on port %d (interval: %ds)\n", port, interval);

    /* Main event loop */
    pfd.fd = server_fd;
    pfd.events = POLLIN;

    while (running) {
        time_t now = time(NULL);
        int timeout_ms = interval * 1000;

        /* Adjust timeout for next collection */
        if (last_collection > 0) {
            int remaining = interval - (int)(now - last_collection);
            if (remaining > 0) {
                timeout_ms = remaining * 1000;
            } else {
                timeout_ms = 0;
            }
        }

        int ready = poll(&pfd, 1, timeout_ms);

        if (ready < 0) {
            if (errno == EINTR) {
                continue;  /* Signal interrupted, check running flag */
            }
            fprintf(stderr, "sysward: poll failed: %s\n", strerror(errno));
            break;
        }

        /* Handle incoming HTTP request */
        if (ready > 0 && (pfd.revents & POLLIN)) {
            server_handle(server_fd, &metrics, &watchdog);
        }

        /* Collect metrics on interval */
        now = time(NULL);
        if (now - last_collection >= interval) {
            metrics_collect(&metrics);
            last_collection = now;

            /* Run watchdog checks (logs warnings to stderr) */
            watchdog_result_t result;
            watchdog_check(&metrics, &watchdog, &result);
        }
    }

    printf("\nsysward: shutting down\n");
    close(server_fd);

    return 0;
}
