#ifndef SYSWARD_SERVER_H
#define SYSWARD_SERVER_H

#include "metrics.h"
#include "watchdog.h"

/*
 * Create and bind server socket.
 * Returns file descriptor on success, -1 on error.
 */
int server_init(int port);

/*
 * Handle one incoming HTTP connection.
 * Reads request, routes to handler, sends response, closes connection.
 */
void server_handle(int server_fd, system_metrics_t *metrics,
                   watchdog_config_t *watchdog);

#endif /* SYSWARD_SERVER_H */
