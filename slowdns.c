// Small library to be loaded with LD_PRELOAD to test hostname resolution timeouts
// This will slow down the resolution by $SLOWDNS_MS ms
#define _GNU_SOURCE
#include <stdlib.h>
#include <netdb.h>
#include <dlfcn.h>
#include <unistd.h>

int getnameinfo(const struct sockaddr *sa, socklen_t salen, char *host, socklen_t hostlen, char *serv, socklen_t servlen, int flags) {
    static int (*original)(const struct sockaddr *sa, socklen_t salen, char *host, socklen_t hostlen, char *serv, socklen_t servlen, int flags);
    if (!original) {
        original = dlsym(RTLD_NEXT, "getnameinfo");
    }

    const char *delay = getenv("SLOWDNS_MS");
    usleep((delay ? atoi(delay) : 5000) * 1000);
    return original(sa, salen, host, hostlen, serv, servlen, flags);
}
