#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <pthread.h>
#include <time.h>
#include "cpu_stat.h"

#ifdef UNIT_TEST_WRAPPER
#define main udp_client_main
#endif

// ---- TEST HOOKS (do not affect prod) ----
static int test_max_loops(void) {
    const char *s = getenv("UNIT_TEST_MAX_LOOPS"); // e.g. "2"
    return s ? atoi(s) : -1; // -1 = infinite (prod)
}
static int test_fail_snapshot_on_nth_call(void) {
    const char *s = getenv("UNIT_TEST_FAIL_SNAPSHOT_AT"); // "1".."N"
    return s ? atoi(s) : 0;
}
static int test_speed_msleep(void) {
    const char *s = getenv("UNIT_TEST_MSLEEP"); // "0" to skip real sleep, "N" to sleep N ms
    return s ? atoi(s) : -1; // -1 = real
}
static int snapshot_call_counter = 0;

typedef struct {
    int sock;
    struct sockaddr_in addr;
    int per_core; // 0 = total only, 1 = include per-core
} SenderArgs;

static void msleep(int ms) {
    int t = test_speed_msleep();
    if (t >= 0) { // test mode
        if (t > 0) usleep((useconds_t)t * 1000);
        return;
    }
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}

static void* sender_thread(void *arg) {
    SenderArgs *s = (SenderArgs*)arg;

    CpuSnapshot prev = (CpuSnapshot){0};
    CpuSnapshot cur  = (CpuSnapshot){0};


    if (++snapshot_call_counter == test_fail_snapshot_on_nth_call()) {
        fprintf(stderr, "[TEST] fail initial snapshot\n");
        return NULL;
    }

    if (read_cpu_snapshot(&prev) != 0) {
        fprintf(stderr, "Failed to read initial /proc/stat\n");
        return NULL;
    }

#ifdef UNIT_TEST_WRAPPER
    
    snapshot_call_counter = 0;
#endif

    int loops = 0;
    while (1) {

        int maxloops = test_max_loops();
        if (maxloops >= 0 && (loops++ >= maxloops)) {
            break;
        }

        msleep(1000); // 1 Hz


        if (++snapshot_call_counter == test_fail_snapshot_on_nth_call()) {
            fprintf(stderr, "[TEST] fail later snapshot\n");
            int maxloops_now = test_max_loops();
            if (maxloops_now >= 0 && loops >= maxloops_now) {
                break;
            }
            continue; 
        }

        if (read_cpu_snapshot(&cur) != 0) {
            fprintf(stderr, "Failed to read /proc/stat\n");
            continue;
        }

        double total = cpu_total_usage_percent(&prev, &cur);


        char buf[8192];
        time_t tnow = time(NULL);
        int off = 0;
        off += snprintf(buf + off, sizeof(buf) - off,
                        "{\"ts\":%ld,\"total\":%.2f",
                        (long)tnow, total);

        if (s->per_core) {
            double *arr = (double*)calloc((size_t)cur.ncores, sizeof(double));
            if (arr) {
                int n = cpu_per_core_usage_percent(&prev, &cur, arr, cur.ncores);
                if (n > 0) {
                    off += snprintf(buf + off, sizeof(buf) - off, ",\"per_core\":[");
                    for (int i = 0; i < n; ++i) {
                        off += snprintf(buf + off, sizeof(buf) - off, "%s%.2f", (i ? "," : ""), arr[i]);
                    }
                    off += snprintf(buf + off, sizeof(buf) - off, "]");
                }
                free(arr);
            }
        }
        off += snprintf(buf + off, sizeof(buf) - off, "}\n");


        sendto(s->sock, buf, (size_t)off, 0, (struct sockaddr*)&s->addr, sizeof(s->addr));


        CpuSnapshot tmp = prev; prev = cur; cur = tmp;
    }

    free_cpu_snapshot(&prev);
    free_cpu_snapshot(&cur);
    return NULL;
}

int main(int argc, char **argv) {
#ifdef UNIT_TEST_WRAPPER

    snapshot_call_counter = 0;
#endif

    int per_core = 1;
    if (argc > 1 && strcmp(argv[1], "--total-only") == 0)
        per_core = 0;

    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) {
        perror("socket");
        return 1;
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(1234);
    inet_aton("127.0.0.1", &addr.sin_addr);

    SenderArgs args = { .sock = sock, .addr = addr, .per_core = per_core };

    pthread_t th;
    if (pthread_create(&th, NULL, sender_thread, &args) != 0) {
        perror("pthread_create");
        close(sock);
        return 1;
    }

    pthread_join(th, NULL);
    close(sock);
    return 0;
}
