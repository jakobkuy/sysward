# sysward

Lightweight system monitoring daemon for Linux. Zero dependencies.
Reads directly from `/proc` and `/sys`. Serves metrics over HTTP as JSON.

## Quick Start

```bash
$ make
$ ./sysward
$ curl localhost:8080/metrics | jq .
```

## Why

Modern monitoring stacks (Prometheus, Grafana, etc.) are powerful but heavy. For edge devices, Raspberry Pis, and headless servers where you just need basic metrics without installing a full stack, sysward provides a lightweight alternative.

- **Single binary** - no runtime dependencies
- **~50KB compiled** - runs on anything
- **Zero configuration** - sensible defaults, optional CLI flags
- **Direct kernel access** - reads `/proc` and `/sys` like `htop` and `vmstat`

## What It Monitors

| Metric         | Source                              | Description                    |
|----------------|-------------------------------------|--------------------------------|
| CPU usage      | `/proc/stat`                        | Percentage across all cores    |
| Memory         | `/proc/meminfo`                     | Total, available, swap         |
| Temperature    | `/sys/class/thermal/thermal_zone*/` | CPU temperature in °C          |
| Disk           | `statvfs()`                         | Space usage per mount point    |
| Network        | `/proc/net/dev`                     | Bytes in/out, rates per iface  |
| Load average   | `/proc/loadavg`                     | 1, 5, 15 minute load           |
| Uptime         | `/proc/uptime`                      | System uptime in seconds       |

## API

### `GET /metrics`

Returns full system metrics:

```json
{
  "timestamp": 1707300000,
  "hostname": "edge-node-01",
  "uptime_seconds": 12345,
  "cpu": {
    "usage_percent": 23.4,
    "cores": 4,
    "load_avg_1m": 0.52,
    "load_avg_5m": 0.47,
    "load_avg_15m": 0.39
  },
  "memory": {
    "total_bytes": 16777216000,
    "available_bytes": 8388608000,
    "used_bytes": 8388608000,
    "usage_percent": 50.0,
    "swap_total_bytes": 2147483648,
    "swap_used_bytes": 1073741824
  },
  "temperature": {
    "cpu_celsius": 52.0
  },
  "disk": {
    "filesystems": [
      {
        "mount": "/",
        "total_bytes": 107374182400,
        "used_bytes": 53687091200,
        "available_bytes": 53687091200,
        "usage_percent": 50.0
      }
    ]
  },
  "network": {
    "interfaces": [
      {
        "name": "eth0",
        "rx_bytes": 1234567,
        "tx_bytes": 7654321,
        "rx_rate_bytes_sec": 1024,
        "tx_rate_bytes_sec": 512
      }
    ]
  }
}
```

### `GET /health`

Returns health status with optional watchdog warnings:

```json
{
  "status": "ok",
  "uptime_seconds": 12345,
  "warnings": []
}
```

Or with warnings:

```json
{
  "status": "warning",
  "uptime_seconds": 12345,
  "warnings": [
    "CPU temperature 85.0°C exceeds threshold 80°C",
    "Memory usage 94.0% exceeds threshold 90%"
  ]
}
```

## Configuration

```
Usage: sysward [OPTIONS]

Options:
  -p, --port PORT        HTTP server port (default: 8080)
  -i, --interval SECS    Metric collection interval (default: 2)
  --cpu-warn PERCENT     CPU usage warning threshold
  --mem-warn PERCENT     Memory usage warning threshold
  --temp-warn CELSIUS    Temperature warning threshold
  --disk-warn PERCENT    Disk usage warning threshold
  -h, --help             Show help message
  -v, --version          Show version
```

Examples:

```bash
# Start on custom port
./sysward -p 9090

# Collect metrics every 5 seconds
./sysward -i 5

# Enable watchdog alerts
./sysward --cpu-warn 80 --mem-warn 90 --temp-warn 75 --disk-warn 85
```

## Architecture

```
┌─────────────────────────────────────────────────────────────┐
│                        sysward                              │
│                                                             │
│  ┌─────────────┐    ┌──────────────┐    ┌────────────────┐ │
│  │   Metrics   │    │  HTTP Server │    │   Watchdog     │ │
│  │   Collector │───►│  (port 8080) │    │   (optional)   │ │
│  │             │    │              │    │                │ │
│  │ Reads:      │    │ Endpoints:   │    │ Checks:        │ │
│  │ /proc/stat  │    │ GET /metrics │    │ CPU temp > N   │ │
│  │ /proc/meminfo│   │ GET /health  │    │ RAM usage > N% │ │
│  │ /proc/loadavg│   │              │    │ Disk usage > N%│ │
│  │ /proc/net/dev│   │ Returns JSON │    │                │ │
│  │ /sys/class/ │    │              │    │ Action:        │ │
│  │  thermal/   │    └──────────────┘    │ Log warning    │ │
│  └─────────────┘                        └────────────────┘ │
│                                                             │
│  Single-threaded event loop with poll()                     │
└─────────────────────────────────────────────────────────────┘
```

The daemon runs a single-threaded event loop:
1. `poll()` waits for HTTP connections or interval timeout
2. On connection: parse request, route to handler, respond
3. On timeout: collect metrics, run watchdog checks
4. Clean shutdown on SIGINT/SIGTERM

**Delta-based metrics:** CPU usage and network rates require comparing two readings. The daemon stores previous values and computes the change between collection intervals.

## Technical Decisions

- **Why C:** Minimal footprint, no runtime dependencies, compiles for any Linux target with just `gcc`.

- **Why zero dependencies:** Cross-compiles trivially. No package manager needed on target device. Ideal for embedded systems.

- **Why `/proc` and `/sys`:** These are the kernel's native interfaces for exposing system state. This is how professional tools like `htop`, `vmstat`, and `sar` work.

- **Why HTTP/1.0:** Simplicity. No keep-alive state to manage. The server handles one request at a time, which is sufficient for a monitoring endpoint polled every few seconds.

- **`goto cleanup` pattern:** Idiomatic C resource cleanup, used extensively in the Linux kernel source. Not spaghetti code—structured error handling for functions with multiple resources.

## Building

```bash
make          # Build with optimizations
make clean    # Clean build artifacts
make test     # Run tests (Linux only)
```

Requires: `gcc` or `clang`, Linux, `make`. Nothing else.

Compiles with strict warnings: `-Wall -Wextra -Werror -pedantic`

## Limitations

- **Linux only** - reads from `/proc` and `/sys` which are Linux-specific
- **Single-threaded** - sufficient for monitoring workloads
- **No TLS** - intended for trusted LANs; use a reverse proxy for HTTPS
- **No authentication** - same as above
- **No historical storage** - returns current snapshot only

## License

MIT License. See [LICENSE](LICENSE).

## Author

Jakob Kuylenstierna ([github.com/jakobkuy](https://github.com/jakobkuy))
