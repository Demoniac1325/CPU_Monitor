# CPU Monitor — C UDP Client

Reads CPU load from `/proc/stat` at 1 Hz, computes **total** and **per-core** usage, and sends JSON lines over UDP to `127.0.0.1:1234`.

## Features
- Total CPU usage in percent.
- Per-core usage with automatic core count.
- 1 Hz sampling from `/proc/stat`.
- JSON-over-UDP (one JSON object per line).
- Zero external deps (POSIX + pthread).

## Build
```bash
make
# or:
# gcc -O2 -Wall -Wextra -pthread -o udp_client udp_client.c cpu_stat.c
```

## Run
```bash
./udp_client            # total + per_core
./udp_client --total-only
```

## Quick sniff (no server)
```bash
nc -u -l 1234           # on older netcat: nc -u -l -p 1234
```
Sample packet:
```json
{"ts":1696500000,"total":72.34,"per_core":[66.2,70.5,74.1,78.0]}
```

## Environment (prod)
- Unset any test hooks:
  ```bash
  unset UNIT_TEST_MAX_LOOPS UNIT_TEST_MSLEEP UNIT_TEST_FAIL_SNAPSHOT_AT         WRAP_SOCKET_FAIL WRAP_PTHREAD_FAIL WRAP_SENDTO_FAIL         WRAP_SNAP_FAIL_INIT WRAP_SNAP_FAIL_NEXT WRAP_CALLOC_FAIL WRAP_PCUP_MODE
  ```
- Optional: `PROC_STAT_PATH=/path/file` (override `/proc/stat`, useful for demos).

## Code Map (public API)

### `cpu_stat.h / cpu_stat.c`
- `typedef struct CpuSnapshot { size_t ncores; ... }`
- `int read_cpu_snapshot(CpuSnapshot* out);`
  - Parses `PROC_STAT_PATH` or `/proc/stat`. Returns 0 on success.
- `double cpu_total_usage_percent(const CpuSnapshot* a, const CpuSnapshot* b);`
  - Computes total CPU usage % from two snapshots.
- `int cpu_per_core_usage_percent(const CpuSnapshot* a, const CpuSnapshot* b, double* out, int out_len);`
  - Fills per-core usage %. Returns number of cores or `-1` if `out_len` too small.
- `void free_cpu_snapshot(CpuSnapshot* s);`

### `udp_client.c`
- `int main(int argc, char** argv);`
  - `--total-only` to omit `"per_core"`.
  - Sends one JSON line per second to `127.0.0.1:1234`.

## Tests & Coverage

### Requirements
```bash
sudo apt update
sudo apt install -y build-essential lcov
```

### Run unit tests + HTML coverage
```bash
cd tests
make clean && make coverage
xdg-open out_cov/index.html
```

What it covers:
- `cpu_stat.c`: full parsing/edge cases, total & per-core math.
- `udp_client.c`: main loop, error paths (socket/pthread/sendto), optional paths (total-only, calloc fail, per-core 0/−1), test sleep hooks.

> Tip: We use linker wraps (`--wrap=`) in `test_udp_client_wrap.c` to simulate failures.
