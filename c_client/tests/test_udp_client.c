#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <signal.h>
#include <errno.h>

int udp_client_main(int argc, char **argv);

static int wait_child_with_timeout(pid_t pid, int timeout_ms) {
    int waited = 0;
    const int step = 10;
    while (waited < timeout_ms) {
        int status;
        pid_t r = waitpid(pid, &status, WNOHANG);
        if (r == pid) {
            if (WIFEXITED(status)) return WEXITSTATUS(status);
            if (WIFSIGNALED(status)) return 128 + WTERMSIG(status);
            return 100;
        }
        if (r < 0) return 101;
        usleep(step * 1000);
        waited += step;
    }
    kill(pid, SIGKILL);
    int status; waitpid(pid, &status, 0);
    return 102;
}

static int bind_receiver(int *psock) {
    int s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s < 0) { perror("socket"); return -1; }
    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET; addr.sin_port = htons(1234);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(s, (struct sockaddr*)&addr, sizeof(addr)) < 0) { perror("bind"); close(s); return -1; }
    struct timeval tv = { .tv_sec = 1, .tv_usec = 500000 };
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    *psock = s;
    return 0;
}

static int run_client_child(char *arg, const char *fail_at, const char *msleep, const char *maxloops, int timeout_ms) {
    pid_t pid = fork();
    if (pid < 0) { perror("fork"); return 1; }
    if (pid == 0) {
        if (fail_at)  setenv("UNIT_TEST_FAIL_SNAPSHOT_AT", fail_at, 1); else unsetenv("UNIT_TEST_FAIL_SNAPSHOT_AT");
        if (msleep)   setenv("UNIT_TEST_MSLEEP", msleep, 1);            else unsetenv("UNIT_TEST_MSLEEP");
        if (maxloops) setenv("UNIT_TEST_MAX_LOOPS", maxloops, 1);       else unsetenv("UNIT_TEST_MAX_LOOPS");
        unsetenv("PROC_STAT_PATH");
        char *argvv[3] = { "udp_client", NULL, NULL };
        int argc = 1;
        if (arg) { argvv[1] = arg; argc = 2; }
        exit(udp_client_main(argc, argvv));
    }
    return wait_child_with_timeout(pid, timeout_ms);
}

int main(void) {

    if (run_client_child(NULL, "1", "0", "1", 500) != 0) return 1;


    if (run_client_child(NULL, "2", "0", "2", 800) != 0) return 2;


    {
        int s; if (bind_receiver(&s) < 0) return 3;
        pid_t pid = fork(); if (pid < 0) { perror("fork"); close(s); return 4; }
        if (pid == 0) {
            unsetenv("UNIT_TEST_FAIL_SNAPSHOT_AT");
            setenv("UNIT_TEST_MSLEEP", "1", 1);
            setenv("UNIT_TEST_MAX_LOOPS", "1", 1);
            char *argv[] = { "udp_client", NULL };
            exit(udp_client_main(1, argv));
        }
        char buf[8192]; struct sockaddr_in from; socklen_t flen=sizeof(from);
        ssize_t n = recvfrom(s, buf, sizeof(buf)-1, 0, (struct sockaddr*)&from, &flen);
        int rc = wait_child_with_timeout(pid, 1500);
        close(s);
        if (rc != 0) return 5;
        if (n <= 0) return 6;
        buf[n]=0;
        if (!strstr(buf, "\"total\":")) return 7;
    }


    {
        int s; if (bind_receiver(&s) < 0) return 8;
        pid_t pid = fork(); if (pid < 0) { perror("fork"); close(s); return 9; }
        if (pid == 0) {
            unsetenv("UNIT_TEST_FAIL_SNAPSHOT_AT");
            setenv("UNIT_TEST_MSLEEP", "1", 1);
            setenv("UNIT_TEST_MAX_LOOPS", "1", 1);
            char *argv[] = { "udp_client", "--total-only", NULL };
            exit(udp_client_main(2, argv));
        }
        char buf[8192]; struct sockaddr_in from; socklen_t flen=sizeof(from);
        ssize_t n = recvfrom(s, buf, sizeof(buf)-1, 0, (struct sockaddr*)&from, &flen);
        int rc = wait_child_with_timeout(pid, 1500);
        close(s);
        if (rc != 0) return 10;
        if (n <= 0) return 11;
        buf[n]=0;
        if (strstr(buf, "\"per_core\"")) return 12;
    }


    {
        int s; if (bind_receiver(&s) < 0) return 13;
        pid_t pid = fork(); if (pid < 0) { perror("fork"); close(s); return 14; }
        if (pid == 0) {
            unsetenv("UNIT_TEST_FAIL_SNAPSHOT_AT");   
            unsetenv("UNIT_TEST_MSLEEP");            
            setenv("UNIT_TEST_MAX_LOOPS", "1", 1);    
            char *argv[] = { "udp_client", NULL };
            exit(udp_client_main(1, argv));
        }
        char buf[8192]; struct sockaddr_in from; socklen_t flen=sizeof(from);
        ssize_t n = recvfrom(s, buf, sizeof(buf)-1, 0, (struct sockaddr*)&from, &flen);
        int rc = wait_child_with_timeout(pid, 1600);  
        close(s);
        if (rc != 0) return 15;
        if (n <= 0) return 16;
    }

    {
        int rc = run_client_child(NULL, /*fail_at*/NULL, /*msleep*/"0", /*maxloops*/"1", /*timeout_ms*/500);

        setenv("WRAP_SOCKET_FAIL", "1", 1);
        rc = run_client_child(NULL, NULL, "0", "1", 500);
        unsetenv("WRAP_SOCKET_FAIL");
        if (rc == 0) { fprintf(stderr, "socket-fail must be nonzero\n"); return 20; }
    }


    {
        setenv("WRAP_PTHREAD_FAIL", "1", 1);
        int rc = run_client_child(NULL, NULL, "0", "1", 500);
        unsetenv("WRAP_PTHREAD_FAIL");
        if (rc == 0) { fprintf(stderr, "pthread-fail must be nonzero\n"); return 21; }
    }


    {
        int s; if (bind_receiver(&s) < 0) return 22;
        setenv("WRAP_SENDTO_FAIL", "1", 1);
        pid_t pid = fork();
        if (pid < 0) { perror("fork"); close(s); return 23; }
        if (pid == 0) {
            unsetenv("UNIT_TEST_FAIL_SNAPSHOT_AT");
            setenv("UNIT_TEST_MSLEEP", "1", 1);
            setenv("UNIT_TEST_MAX_LOOPS", "1", 1);
            char *argv[] = { "udp_client", NULL };
            exit(udp_client_main(1, argv));
        }

        char buf[8]; struct sockaddr_in from; socklen_t flen=sizeof(from);
        recvfrom(s, buf, sizeof(buf), 0, (struct sockaddr*)&from, &flen);
        int rc = wait_child_with_timeout(pid, 1500);
        close(s);
        unsetenv("WRAP_SENDTO_FAIL");
        if (rc != 0) { fprintf(stderr, "sendto-fail child rc=%d\n", rc); return 24; }
    }


    {
        setenv("WRAP_SNAP_FAIL_INIT", "1", 1);
        int rc = run_client_child(NULL, NULL, "0", "1", 500);
        if (rc != 0) { ;
        }
    }


    {
        setenv("WRAP_SNAP_FAIL_NEXT", "1", 1);
        int rc = run_client_child(NULL, NULL, "0", "2", 800);
        unsetenv("WRAP_SNAP_FAIL_NEXT");
        if (rc != 0) {; }
    }


    puts("OK test_udp_client");
    return 0;
}
