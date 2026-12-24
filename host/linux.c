#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/kd.h>
#include <linux/vt.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t leaving, entering;
static int pool_fd = -1;
static void *pool_ptr = NULL;
static uint64_t pool_size = 0;

static void on_leave(int n) { (void)n; leaving = 1; }
static void on_enter(int n) { (void)n; entering = 1; }

static int catch(int n, void (*f)(int)) {
    struct sigaction a;
    memset(&a, 0, sizeof a);
    a.sa_handler = f;
    return sigaction(n, &a, NULL);
}

int32_t lull_put(int32_t fd, const uint32_t *p, size_t n, uint64_t at) {
    size_t bytes = n * 4;
    if (fd == pool_fd && pool_ptr && at + bytes <= pool_size) {
        memcpy((char *)pool_ptr + at, p, bytes);
        return 0;
    }
    const char *from = (const char *)p;
    size_t left = bytes;
    while (left) {
        ssize_t did = pwrite(fd, from, left, (off_t)at);
        if (did < 0 && errno == EINTR) continue;
        if (did <= 0) return -1;
        from += did;
        at += (uint64_t)did;
        left -= (size_t)did;
    }
    return 0;
}

int32_t lull_wait(int32_t fd, int32_t ms) {
    struct pollfd p = { fd, POLLIN, 0 };
    int n = poll(&p, 1, ms);
    if (n < 0) return errno == EINTR ? 0 : -1;
    return n > 0;
}

int32_t lull_glass(void) { return open("/dev/fb0", O_WRONLY | O_CLOEXEC); }

int32_t lull_wake(int32_t fd) { return ioctl(fd, FBIOBLANK, FB_BLANK_UNBLANK); }

int32_t lull_console(void) {
    struct termios t;
    if (tcgetattr(0, &t)) return -1;
    t.c_lflag &= ~(tcflag_t)(ICANON | ECHO);
    t.c_cc[VMIN] = 0;
    t.c_cc[VTIME] = 0;
    if (tcsetattr(0, TCSAFLUSH, &t)) return -1;
    if (catch(SIGUSR1, on_leave) || catch(SIGUSR2, on_enter)) return -1;
    struct vt_mode m = { VT_PROCESS, 0, SIGUSR1, SIGUSR2, 0 };
    if (ioctl(0, VT_SETMODE, &m)) return -1;
    int fd = open("/dev/stdin", O_WRONLY | O_CLOEXEC);
    if (fd >= 0) {
        if (write(fd, "\033[?25l\033[2J", 10) < 0) errno = 0;
        close(fd);
    }
    return 0;
}

void lull_courtesy(void) {
    if (leaving) {
        leaving = 0;
        ioctl(0, VT_RELDISP, 1);
    }
    if (entering) {
        entering = 0;
        ioctl(0, VT_RELDISP, VT_ACKACQ);
    }
}

void lull_picture(int32_t on) { ioctl(0, KDSETMODE, on ? KD_GRAPHICS : KD_TEXT); }

void lull_activate(int32_t vt) { ioctl(0, VT_ACTIVATE, vt); }

int64_t lull_quiet(int32_t vt) {
    char path[32];
    struct stat s;
    snprintf(path, sizeof path, "/dev/tty%d", vt);
    if (stat(path, &s)) return 0;
    time_t last = s.st_atime > s.st_mtime ? s.st_atime : s.st_mtime;
    return (int64_t)(time(NULL) - last);
}

int32_t lull_key(int32_t ms) {
    char keys[64];
    if (lull_wait(0, ms) != 1) return 0;
    if (read(0, keys, sizeof keys) > 0) return 1;
    struct timespec nap = { 0, 200000000 };
    nanosleep(&nap, NULL);
    return 0;
}

int32_t lull_pool(uint64_t size) {
    if (pool_ptr) {
        munmap(pool_ptr, (size_t)pool_size);
        pool_ptr = NULL;
        pool_fd = -1;
        pool_size = 0;
    }
    int fd = memfd_create("lull", MFD_CLOEXEC);
    if (fd < 0) return -1;
    if (ftruncate(fd, (off_t)size)) {
        close(fd);
        return -1;
    }
    void *m = mmap(NULL, (size_t)size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (m != MAP_FAILED) {
        pool_fd = fd;
        pool_ptr = m;
        pool_size = size;
    }
    return fd;
}

int32_t lull_connect(const char *path) {
    struct sockaddr_un a;
    memset(&a, 0, sizeof a);
    a.sun_family = AF_UNIX;
    if (strlen(path) >= sizeof a.sun_path) {
        errno = ENAMETOOLONG;
        return -1;
    }
    strcpy(a.sun_path, path);
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) return -1;
    if (connect(fd, (struct sockaddr *)&a, sizeof a)) {
        close(fd);
        return -1;
    }
    return fd;
}

int32_t lull_send(int32_t sock, const uint32_t *p, size_t n, int32_t gift) {
    const char *from = (const char *)p;
    size_t left = n * 4;
    while (left) {
        struct iovec v = { (void *)from, left };
        char room[CMSG_SPACE(sizeof(int))];
        struct msghdr m;
        memset(&m, 0, sizeof m);
        memset(room, 0, sizeof room);
        m.msg_iov = &v;
        m.msg_iovlen = 1;
        if (gift >= 0) {
            m.msg_control = room;
            m.msg_controllen = sizeof room;
            struct cmsghdr *c = CMSG_FIRSTHDR(&m);
            c->cmsg_level = SOL_SOCKET;
            c->cmsg_type = SCM_RIGHTS;
            c->cmsg_len = CMSG_LEN(sizeof(int));
            memcpy(CMSG_DATA(c), &gift, sizeof(int));
        }
        ssize_t did = sendmsg(sock, &m, MSG_NOSIGNAL);
        if (did < 0 && errno == EINTR) continue;
        if (did <= 0) return -1;
        gift = -1;
        from += did;
        left -= (size_t)did;
    }
    return 0;
}

int64_t lull_receive(int32_t sock, uint8_t *into, size_t n) {
    ssize_t got = recv(sock, into, n, MSG_DONTWAIT);
    if (got < 0 && (errno == EAGAIN || errno == EINTR)) return 0;
    if (got == 0) {
        errno = ECONNRESET;
        return -1;
    }
    return got;
}
