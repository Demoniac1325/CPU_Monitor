#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <dlfcn.h>
#include <sys/socket.h>
#include <pthread.h>
#include <unistd.h>
#include <errno.h>

// --- helpers ---
static int env_on(const char *name) {
    const char *s = getenv(name);
    return (s && *s && s[0] != '0'); 
}

// ============ socket ============
int __real_socket(int domain, int type, int protocol);
int __wrap_socket(int domain, int type, int protocol) {
    if (env_on("WRAP_SOCKET_FAIL")) {
        errno = EMFILE;
        return -1;
    }
    return __real_socket(domain, type, protocol);
}

// ============ pthread_create ============
int __real_pthread_create(pthread_t *thread, const pthread_attr_t *attr,
                          void *(*start_routine)(void *), void *arg);
int __wrap_pthread_create(pthread_t *thread, const pthread_attr_t *attr,
                          void *(*start_routine)(void *), void *arg) {
    if (env_on("WRAP_PTHREAD_FAIL")) {
        return EAGAIN; 
    }
    return __real_pthread_create(thread, attr, start_routine, arg);
}

// ============ sendto ============
ssize_t __real_sendto(int sockfd, const void *buf, size_t len, int flags,
                      const struct sockaddr *dest_addr, socklen_t addrlen);
ssize_t __wrap_sendto(int sockfd, const void *buf, size_t len, int flags,
                      const struct sockaddr *dest_addr, socklen_t addrlen) {
    if (env_on("WRAP_SENDTO_FAIL")) {
        errno = ENETDOWN;
        return -1;
    }
    return __real_sendto(sockfd, buf, len, flags, dest_addr, addrlen);
}

// ============ read_cpu_snapshot ============

int __real_read_cpu_snapshot(void *snap);
int __wrap_read_cpu_snapshot(void *snap) {
    if (env_on("WRAP_SNAP_FAIL_INIT")) {
        
        unsetenv("WRAP_SNAP_FAIL_INIT");
        return -1;
    }
    if (env_on("WRAP_SNAP_FAIL_NEXT")) {
        return -1;
    }
    return __real_read_cpu_snapshot(snap);
}
