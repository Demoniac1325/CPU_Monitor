#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../cpu_stat.h"


static const char *snap1 =
"cpu  0 0 0 10000 0 0 0 0 0 0\n"
"cpu0 0 0 0 5000 0 0 0 0 0 0\n"
"cpu1 0 0 0 5000 0 0 0 0 0 0\n";

static const char *snap2 =
"cpu  800 0 0 10200 0 0 0 0 0 0\n"
"cpu0 400 0 0 5100 0 0 0 0 0 0\n"
"cpu1 200 0 0 5300 0 0 0 0 0 0\n";


static const char *snap_same =
"cpu  1 2 3 4 5 6 7 8 9 10\n"
"cpu0 1 0 0 1 0 0 0 0 0 0\n";


static const char *snap_only_total =
"cpu  100 0 0 9900 0 0 0 0 0 0\n";


static const char *snap_with_garbage =
"cpu  100 0 0 9900 0 0 0 0 0 0\n"
"garbage whatever this is\n"
"cpu0  50 0 0 4950 0 0 0 0 0 0\n";


static const char *snap_weird_ws =
"cpu\t100\t0 0\t9900 0 0 0 0 0 0\n"
"cpu0 50\t0\t0 4950 0 0 0 0 0 0\n";


static const char *snap_many_cores_1 =
"cpu 0 0 0 1000 0 0 0 0 0 0\n"
"cpu0 10 0 0 240 0 0 0 0 0 0\n"
"cpu1 20 0 0 230 0 0 0 0 0 0\n"
"cpu2 30 0 0 220 0 0 0 0 0 0\n"
"cpu3 40 0 0 210 0 0 0 0 0 0\n";

static const char *snap_many_cores_2 =
"cpu 100 0 0 1100 0 0 0 0 0 0\n"
"cpu0 110 0 0 240 0 0 0 0 0 0\n"
"cpu1 120 0 0 230 0 0 0 0 0 0\n"
"cpu2 130 0 0 220 0 0 0 0 0 0\n"
"cpu3 140 0 0 210 0 0 0 0 0 0\n";

static int write_tmp(const char *path, const char *text) {
    FILE *f = fopen(path, "w");
    if (!f) { perror("fopen"); return -1; }
    fputs(text, f);
    fclose(f);
    return 0;
}

int main(void) {

    write_tmp("/tmp/proc_stat_1.txt", snap1);
    setenv("PROC_STAT_PATH", "/tmp/proc_stat_1.txt", 1);
    CpuSnapshot s1 = {0};
    if (read_cpu_snapshot(&s1) != 0) { puts("read s1 failed"); return 2; }

    write_tmp("/tmp/proc_stat_2.txt", snap2);
    setenv("PROC_STAT_PATH", "/tmp/proc_stat_2.txt", 1);
    CpuSnapshot s2 = {0};
    if (read_cpu_snapshot(&s2) != 0) { puts("read s2 failed"); return 4; }

    double total = cpu_total_usage_percent(&s1, &s2);
    if (total < 79.9 || total > 80.1) { printf("total=%.2f\n", total); return 5; }

    double out[8]={0};
    int n = cpu_per_core_usage_percent(&s1, &s2, out, 8);
    if (n != 2) { printf("n=%d\n", n); return 6; }
    if (out[0] < 79.9 || out[0] > 80.1) { printf("c0=%.2f\n", out[0]); return 7; }
    if (out[1] < 39.9 || out[1] > 40.1) { printf("c1=%.2f\n", out[1]); return 8; }


    double small[1];
    if (cpu_per_core_usage_percent(&s1, &s2, small, 1) != -1) return 9;

    free_cpu_snapshot(&s1);
    free_cpu_snapshot(&s2);


    write_tmp("/tmp/proc_stat_same.txt", snap_same);
    setenv("PROC_STAT_PATH", "/tmp/proc_stat_same.txt", 1);
    CpuSnapshot a={0}, b={0};
    if (read_cpu_snapshot(&a)!=0 || read_cpu_snapshot(&b)!=0) { puts("read same failed"); return 11; }
    double t0 = cpu_total_usage_percent(&a,&b);
    if (t0 != 0.0) { printf("t0=%.2f\n", t0); return 12; }
    double per0[4]={1,1,1,1};
    int cores = cpu_per_core_usage_percent(&a,&b,per0,4);
    if (cores != 1) return 13;
    if (per0[0] != 0.0) { printf("per0=%.2f\n", per0[0]); return 14; }
    free_cpu_snapshot(&a);
    free_cpu_snapshot(&b);


    write_tmp("/tmp/proc_stat_only_total.txt", snap_only_total);
    setenv("PROC_STAT_PATH", "/tmp/proc_stat_only_total.txt", 1);
    CpuSnapshot ot={0};
    if (read_cpu_snapshot(&ot)!=0) return 15;
    if (ot.ncores != 0) { printf("ncores=%zu\n", ot.ncores); return 16; }
    free_cpu_snapshot(&ot);


    write_tmp("/tmp/proc_stat_garbage.txt", snap_with_garbage);
    setenv("PROC_STAT_PATH", "/tmp/proc_stat_garbage.txt", 1);
    CpuSnapshot gr={0};
    if (read_cpu_snapshot(&gr)!=0) return 17;
    if (gr.ncores != 1) { printf("ncores(gr)=%zu\n", gr.ncores); return 18; }
    free_cpu_snapshot(&gr);


    write_tmp("/tmp/proc_stat_ws.txt", snap_weird_ws);
    setenv("PROC_STAT_PATH", "/tmp/proc_stat_ws.txt", 1);
    CpuSnapshot ws={0};
    if (read_cpu_snapshot(&ws)!=0) return 19;
    if (ws.ncores != 1) { printf("ncores(ws)=%zu\n", ws.ncores); return 20; }
    free_cpu_snapshot(&ws);


    write_tmp("/tmp/proc_stat_many1.txt", snap_many_cores_1);
    setenv("PROC_STAT_PATH", "/tmp/proc_stat_many1.txt", 1);
    CpuSnapshot m1={0}; if (read_cpu_snapshot(&m1)!=0) return 21;
    write_tmp("/tmp/proc_stat_many2.txt", snap_many_cores_2);
    setenv("PROC_STAT_PATH", "/tmp/proc_stat_many2.txt", 1);
    CpuSnapshot m2={0}; if (read_cpu_snapshot(&m2)!=0) return 22;

    double pc[4]={0};
    int n2 = cpu_per_core_usage_percent(&m1,&m2,pc,4);
    if (n2 != 4) { printf("n2=%d\n", n2); return 23; }

    for (int i=0;i<4;++i) if (pc[i] < 0 || pc[i] > 100) { printf("pc[%d]=%.2f\n", i, pc[i]); return 24; }


    setenv("PROC_STAT_PATH", "/no/such/file", 1);
    CpuSnapshot bad={0};
    if (read_cpu_snapshot(&bad) == 0) { puts("expected fail open"); return 25; }

    puts("OK test_cpu_stat");
    return 0;
}
