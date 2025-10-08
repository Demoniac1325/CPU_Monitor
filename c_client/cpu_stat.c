#define _GNU_SOURCE
#include "cpu_stat.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

static int parse_cpu_line(const char *line, CpuTimes *t) {
    // Expected tokens: cpu  user nice system idle iowait irq softirq steal guest guest_nice
    // Some fields may be missing on older kernels; treat missing as zero.
    unsigned long long vals[10] = {0};
    int n = 0;
    const char *p = line;
    // skip "cpu" or "cpu%d"
    while (*p && *p!=' ') ++p;
    while (*p==' ') ++p;
    // parse up to 10 numbers
    for (; n < 10 && *p; ++n) {
        char *end = NULL;
        errno = 0;
        unsigned long long v = strtoull(p, &end, 10);
        if (errno!=0) return -1;
        vals[n] = v;
        p = end;
        while (*p==' ') ++p;
        if (*p=='\n' || *p=='\r') break;
    }
    t->user = vals[0];
    t->nice = vals[1];
    t->system = vals[2];
    t->idle = vals[3];
    t->iowait = vals[4];
    t->irq = vals[5];
    t->softirq = vals[6];
    t->steal = vals[7];
    t->guest = vals[8];
    t->guest_nice = vals[9];
    return 0;
}

static int ensure_cores(CpuSnapshot *snap, size_t ncores) {
    if (snap->cores && snap->ncores == ncores) return 0;
    CpuTimes *n = (CpuTimes*)realloc(snap->cores, ncores * sizeof(CpuTimes));
    if (!n) return -1;
    snap->cores = n;
    snap->ncores = ncores;
    return 0;
}

int read_cpu_snapshot(CpuSnapshot *snap) {
    memset(&snap->total, 0, sizeof(snap->total));
    const char *ppath = getenv("PROC_STAT_PATH");
    if (!ppath) ppath = "/proc/stat";
    FILE *f = fopen(ppath, "r");

    if (!f) return -1;

    char *line = NULL;
    size_t cap = 0;
    ssize_t len;
    size_t cores_found = 0;

    while ((len = getline(&line, &cap, f)) != -1) {
        if (strncmp(line, "cpu ", 4) == 0) {
            if (parse_cpu_line(line, &snap->total) != 0) { fclose(f); free(line); return -1; }
        } else if (strncmp(line, "cpu", 3) == 0 && line[3]>='0' && line[3]<='9') {
            ++cores_found;
        } else {
            // other lines ignored
        }
    }
    rewind(f);
    if (ensure_cores(snap, cores_found) != 0) { fclose(f); free(line); return -1; }

    size_t idx = 0;
    while ((len = getline(&line, &cap, f)) != -1) {
        if (strncmp(line, "cpu", 3) == 0 && line[3]>='0' && line[3]<='9') {
            if (idx < snap->ncores) {
                parse_cpu_line(line, &snap->cores[idx]);
                ++idx;
            }
        }
    }

    fclose(f);
    free(line);
    return 0;
}

static inline unsigned long long idle_time(const CpuTimes *t) {
    return t->idle + t->iowait;
}
static inline unsigned long long non_idle_time(const CpuTimes *t) {
    return t->user + t->nice + t->system + t->irq + t->softirq + t->steal;
}
static double usage_between(const CpuTimes *a, const CpuTimes *b) {
    unsigned long long idle_a = idle_time(a);
    unsigned long long idle_b = idle_time(b);
    unsigned long long non_a = non_idle_time(a);
    unsigned long long non_b = non_idle_time(b);
    unsigned long long total_a = idle_a + non_a;
    unsigned long long total_b = idle_b + non_b;

    unsigned long long totald = (total_b - total_a);
    unsigned long long idled  = (idle_b - idle_a);
    if (totald == 0) return 0.0;
    double cpu_percentage = (double)(totald - idled) * 100.0 / (double)totald;
    if (cpu_percentage < 0) cpu_percentage = 0;
    if (cpu_percentage > 100) cpu_percentage = 100;
    return cpu_percentage;
}

double cpu_total_usage_percent(const CpuSnapshot *prev, const CpuSnapshot *cur) {
    return usage_between(&prev->total, &cur->total);
}

int cpu_per_core_usage_percent(const CpuSnapshot *prev, const CpuSnapshot *cur, double *out, size_t out_len) {
    if (!prev || !cur || !out) return -1;
    if (prev->ncores != cur->ncores) return -1;
    size_t n = prev->ncores;
    if (out_len < n) return -1;
    for (size_t i = 0; i < n; ++i) {
        out[i] = usage_between(&prev->cores[i], &cur->cores[i]);
    }
    return (int)n;
}

void free_cpu_snapshot(CpuSnapshot *snap) {
    if (!snap) return;
    free(snap->cores);
    snap->cores = NULL;
    snap->ncores = 0;
}
