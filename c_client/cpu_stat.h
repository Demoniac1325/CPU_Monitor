#ifndef CPU_STAT_H
#define CPU_STAT_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    unsigned long long user;
    unsigned long long nice;
    unsigned long long system;
    unsigned long long idle;
    unsigned long long iowait;
    unsigned long long irq;
    unsigned long long softirq;
    unsigned long long steal;
    unsigned long long guest;
    unsigned long long guest_nice;
} CpuTimes;

typedef struct {
    CpuTimes total;
    CpuTimes *cores;   // array of size ncores
    size_t ncores;
} CpuSnapshot;

// Read /proc/stat and fill snapshot (allocates cores array as needed).
// Returns 0 on success, -1 on error.
int read_cpu_snapshot(CpuSnapshot *snap);

// Compute utilization percentage between two snapshots for total CPU.
// Returns value in [0,100].
double cpu_total_usage_percent(const CpuSnapshot *prev, const CpuSnapshot *cur);

// Compute per-core utilization percentages. out must have space for at least prev->ncores (==cur->ncores).
// Returns number of cores written, or -1 on mismatch.
int cpu_per_core_usage_percent(const CpuSnapshot *prev, const CpuSnapshot *cur, double *out, size_t out_len);

// Free dynamic memory inside snapshot.
void free_cpu_snapshot(CpuSnapshot *snap);

#ifdef __cplusplus
}
#endif

#endif
