#include "server.h"
#include "json.h"

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define REQUEST_BUF_SIZE 4096
#define INITIAL_JSON_SIZE 4096

static void send_response(int client_fd, int status_code, const char *status_text,
                          const char *content_type, const char *body, size_t body_len)
{
    char header[512];
    int header_len;

    header_len = snprintf(header, sizeof(header),
        "HTTP/1.0 %d %s\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %zu\r\n"
        "Connection: close\r\n"
        "\r\n",
        status_code, status_text, content_type, body_len);

    /* Send header */
    if (send(client_fd, header, (size_t)header_len, 0) < 0) {
        fprintf(stderr, "sysward: failed to send response header: %s\n", strerror(errno));
        return;
    }

    /* Send body */
    if (body_len > 0 && body != NULL) {
        if (send(client_fd, body, body_len, 0) < 0) {
            fprintf(stderr, "sysward: failed to send response body: %s\n", strerror(errno));
        }
    }
}

static void send_json(int client_fd, json_buf_t *json)
{
    send_response(client_fd, 200, "OK", "application/json", json->buf, json->length);
}

static void send_not_found(int client_fd)
{
    const char *body = "{\"error\": \"Not Found\"}\n";
    send_response(client_fd, 404, "Not Found", "application/json", body, strlen(body));
}

static void handle_metrics(int client_fd, system_metrics_t *metrics)
{
    json_buf_t json;

    if (json_init(&json, INITIAL_JSON_SIZE) < 0) {
        return;
    }

    json_build_metrics(&json, metrics);
    send_json(client_fd, &json);
    json_free(&json);
}

static void handle_health(int client_fd, system_metrics_t *metrics,
                          watchdog_config_t *watchdog)
{
    json_buf_t json;
    watchdog_result_t warnings = {0};

    if (json_init(&json, INITIAL_JSON_SIZE) < 0) {
        return;
    }

    if (watchdog) {
        watchdog_check(metrics, watchdog, &warnings);
    }

    json_build_health(&json, metrics, &warnings);
    send_json(client_fd, &json);
    json_free(&json);
}

int server_init(int port)
{
    int server_fd;
    int opt = 1;
    struct sockaddr_in addr;

    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        fprintf(stderr, "sysward: failed to create socket: %s\n", strerror(errno));
        return -1;
    }

    /* Allow port reuse */
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        fprintf(stderr, "sysward: failed to set SO_REUSEADDR: %s\n", strerror(errno));
        close(server_fd);
        return -1;
    }

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons((uint16_t)port);

    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        fprintf(stderr, "sysward: failed to bind to port %d: %s\n", port, strerror(errno));
        close(server_fd);
        return -1;
    }

    if (listen(server_fd, 5) < 0) {
        fprintf(stderr, "sysward: failed to listen: %s\n", strerror(errno));
        close(server_fd);
        return -1;
    }

    return server_fd;
}

void server_handle(int server_fd, system_metrics_t *metrics,
                   watchdog_config_t *watchdog)
{
    int client_fd;
    struct sockaddr_in client_addr;
    socklen_t client_len = sizeof(client_addr);
    char buf[REQUEST_BUF_SIZE];
    ssize_t received;

    client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &client_len);
    if (client_fd < 0) {
        if (errno != EINTR) {
            fprintf(stderr, "sysward: accept failed: %s\n", strerror(errno));
        }
        return;
    }

    received = recv(client_fd, buf, sizeof(buf) - 1, 0);
    if (received <= 0) {
        close(client_fd);
        return;
    }
    buf[received] = '\0';

    /* Simple request routing - check for GET /metrics or GET /health */
    if (strncmp(buf, "GET /metrics", 12) == 0) {
        handle_metrics(client_fd, metrics);
    } else if (strncmp(buf, "GET /health", 11) == 0) {
        handle_health(client_fd, metrics, watchdog);
    } else {
        send_not_found(client_fd);
    }

    close(client_fd);
}
