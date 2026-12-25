/*
 * Lets the real gina-console, unchanged, meet a Gramma that doesn't exist.
 * Loaded with LD_PRELOAD, it turns the console's Bluetooth socket into a
 * local one to pretend_gramma (its path in $GRAMMA_SOCKET). Everything above
 * the socket is the console's own.
 *
 * Connecting is not done until pretend_gramma sends one byte: a scale that
 * sleeps, or is out of range, doesn't answer. As on the air, an attempt with
 * the wrong kind of address (hers is random) never gets an answer.
 */

#define _GNU_SOURCE
#include <bluetooth/bluetooth.h>
#include <bluetooth/l2cap.h>
#include <dlfcn.h>
#include <errno.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#define MOST 1024
static char ours[MOST];    /* a Bluetooth socket of the console's */
static char waiting[MOST]; /* connecting, not answered yet */

int socket(int _domain, int _type, int _protocol)
{
    static int (*real)(int, int, int);
    if (!real)
    {
        real = (int (*)(int, int, int))dlsym(RTLD_NEXT, "socket");
    }
    if (_domain != AF_BLUETOOTH)
    {
        return real(_domain, _type, _protocol);
    }
    if (_protocol != BTPROTO_L2CAP)
    {
        errno = EPROTONOSUPPORT; /* no controller to scan with */
        return -1;
    }
    const int fd = real(AF_UNIX, _type, 0);
    if (fd >= 0 && fd < MOST)
    {
        ours[fd] = 1;
        waiting[fd] = 0;
    }
    return fd;
}

int bind(int _fd, const struct sockaddr *_a, socklen_t _n)
{
    static int (*real)(int, const struct sockaddr *, socklen_t);
    if (!real)
    {
        real = (int (*)(int, const struct sockaddr *, socklen_t))dlsym(RTLD_NEXT, "bind");
    }
    return _fd >= 0 && _fd < MOST && ours[_fd] ? 0 : real(_fd, _a, _n);
}

int connect(int _fd, const struct sockaddr *_a, socklen_t _n)
{
    static int (*real)(int, const struct sockaddr *, socklen_t);
    if (!real)
    {
        real = (int (*)(int, const struct sockaddr *, socklen_t))dlsym(RTLD_NEXT, "connect");
    }
    if (_fd < 0 || _fd >= MOST || !ours[_fd])
    {
        return real(_fd, _a, _n);
    }
    waiting[_fd] = 1;
    if (((const struct sockaddr_l2 *)_a)->l2_bdaddr_type == BDADDR_LE_RANDOM)
    {
        struct sockaddr_un to;
        memset(&to, 0, sizeof to);
        to.sun_family = AF_UNIX;
        strncpy(to.sun_path, getenv("GRAMMA_SOCKET"), sizeof to.sun_path - 1);
        if (real(_fd, (struct sockaddr *)&to, sizeof to) < 0)
        {
            return -1;
        }
    }
    else
    {
        waiting[_fd] = 2; /* nobody by that address */
    }
    errno = EINPROGRESS;
    return -1;
}

int poll(struct pollfd *_p, nfds_t _n, int _ms)
{
    static int (*real)(struct pollfd *, nfds_t, int);
    if (!real)
    {
        real = (int (*)(struct pollfd *, nfds_t, int))dlsym(RTLD_NEXT, "poll");
    }
    if (_n != 1 || _p->fd < 0 || _p->fd >= MOST || !ours[_p->fd] || !waiting[_p->fd])
    {
        return real(_p, _n, _ms);
    }
    _p->revents = 0;
    if (waiting[_p->fd] == 2)
    {
        usleep((useconds_t)_ms * 1000);
        return 0;
    }
    struct pollfd in = {_p->fd, POLLIN, 0};
    if (real(&in, 1, _ms) <= 0)
    {
        return 0;
    }
    char answered;
    if (recv(_p->fd, &answered, 1, 0) != 1)
    {
        return 0;
    }
    waiting[_p->fd] = 0;
    _p->revents = POLLOUT;
    return 1;
}

int close(int _fd)
{
    static int (*real)(int);
    if (!real)
    {
        real = (int (*)(int))dlsym(RTLD_NEXT, "close");
    }
    if (_fd >= 0 && _fd < MOST)
    {
        ours[_fd] = waiting[_fd] = 0;
    }
    return real(_fd);
}
