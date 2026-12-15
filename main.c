#define _GNU_SOURCE

#include "config.h"
#include <errno.h>
#include <fcntl.h>
#include <fnmatch.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/inotify.h>
#include <sys/signalfd.h>
#include <sys/stat.h>
#include <unistd.h>

static int sighandler(int fd);
static void handle_event(const Config *cfg, const struct inotify_event *ev);

#define CONFIGPATH "config.conf"
#define MAX_EPOLL_EVENTS 2
#define READ_BUFSIZE 4096

int main(void)
{
    // block all handly-catched signals
    sigset_t sigmask;

    sigemptyset(&sigmask);

    sigaddset(&sigmask, SIGTERM);
    sigaddset(&sigmask, SIGINT);

    sigprocmask(SIG_BLOCK, &sigmask, NULL);

    //
    int status = EXIT_FAILURE;
    int ifd, sfd, epfd;

    sfd = epfd = -1;
    if ((ifd = inotify_init1(IN_CLOEXEC)) == -1) {
        perror("inotify_init1");
        goto out;
    }

    if ((sfd = signalfd(-1, &sigmask, 0)) == -1) {
        perror("signalfd");
        goto cleanup_ifd;
    }

    if ((epfd = epoll_create1(EPOLL_CLOEXEC)) == -1) {
        perror("epoll_create1");
        goto cleanup_sfd;
    }

    struct epoll_event ev;

    ev.events = EPOLLIN;
    ev.data.fd = ifd;

    if (epoll_ctl(epfd, EPOLL_CTL_ADD, ifd, &ev) == -1) {
        perror("epoll_ctl(ifd)");
        goto cleanup_epfd;
    }

    ev.events = EPOLLIN;
    ev.data.fd = sfd;

    if (epoll_ctl(epfd, EPOLL_CTL_ADD, sfd, &ev) == -1) {
        perror("epoll_ctl(sfd)");
        goto cleanup_epfd;
    }

    // set up configuration
    Config config = {0};
    FILE *fp = fopen(CONFIGPATH, "r");
    if (!fp) {
        perror("no config exists");
        goto cleanup_epfd;
    }

    if (cfgload(fp, &config) != EXIT_SUCCESS) {
        perror("parse_config");
        goto cleanup_cfg;
    }

    for (int i = 0; i < config.len; i++) {
        Rule *r = &config.rules[i];
        r->wd = inotify_add_watch(ifd, r->srcdir,
                                  IN_CLOSE_WRITE | IN_MOVED_TO | IN_ONLYDIR);
        if (r->wd < 0) {
            perror("inotify_add_watch");
            continue;
        }
    }

    struct epoll_event events[MAX_EPOLL_EVENTS];

    // doing the job
    for (;;) {
        int n = epoll_wait(epfd, events, MAX_EPOLL_EVENTS, -1);

        if (n == -1) {
            if (errno == EINTR)
                continue;
            perror("epoll_wait\n");
            goto cleanup_cfg;
        }

        for (int i = 0; i < n; ++i) {
            if (events[i].data.fd == ifd) {
                char buf[READ_BUFSIZE]
                    __attribute__((aligned(__alignof__(struct inotify_event))));
                ssize_t size = read(events[i].data.fd, buf, sizeof(buf));

                if (size == -1 && errno != EAGAIN) {
                    perror("read ifd\n");
                    goto cleanup_cfg;
                }

                const struct inotify_event *event;
                for (char *ptr = buf; ptr < buf + size;
                     ptr += sizeof(struct inotify_event) + event->len) {
                    event = (const struct inotify_event *)ptr;
                    handle_event(&config, event);
                }
            } else if (events[i].data.fd == sfd) {
                status = sighandler(events[i].data.fd);
                if (status == EXIT_SUCCESS)
                    goto cleanup_cfg;
            }
        }
    }

cleanup_cfg:
    cfgfree(&config);
    fclose(fp);
cleanup_epfd:
    close(epfd);
cleanup_sfd:
    close(sfd);
cleanup_ifd:
    close(ifd);
out:
    return status;
}

static int sighandler(int fd)
{
    int result = EXIT_FAILURE;

    struct signalfd_siginfo fdsi;
    ssize_t s = read(fd, &fdsi, sizeof(fdsi));

    if (s == sizeof(fdsi)) {
        switch (fdsi.ssi_signo) {
        case SIGINT:
        case SIGTERM:
            result = EXIT_SUCCESS;
            break;
        default:
            // other signals don't change status
            break;
        }
    }

    return result;
}

static void handle_event(const Config *cfg, const struct inotify_event *ev)
{
    if (ev->len == 0 || (ev->mask & IN_ISDIR))
        return;

    for (int i = 0; i < cfg->len; i++) {
        Rule *r = &cfg->rules[i];

        if (r->wd != ev->wd)
            continue;

        if (r->wd != ev->wd ||
            fnmatch(r->pattern, ev->name, FNM_PERIOD | FNM_PATHNAME) != 0)
            continue;

        int mask = O_DIRECTORY | O_NONBLOCK;

        printf("%s %s %s\n", r->srcdir, r->pattern, r->mvdir);

        int srcdirfd = open(r->srcdir, mask);

        if (srcdirfd == -1) {
            perror("open srcdir");
            continue;
        }

        struct stat st;
        if (fstatat(srcdirfd, ev->name, &st, AT_SYMLINK_NOFOLLOW) == -1 ||
            !S_ISREG(st.st_mode) || st.st_size == 0) {
            close(srcdirfd);
            continue;
        }

        int mvdirfd = open(r->mvdir, mask);

        if (mvdirfd == -1) {
            close(srcdirfd);
            perror("open mvdir");
            continue;
        }

        if (renameat2(srcdirfd, ev->name, mvdirfd, ev->name,
                      RENAME_NOREPLACE) == -1) {
            fprintf(stderr, "move %s/%s -> %s\n", r->srcdir, r->pattern,
                    r->mvdir);
        }

        close(srcdirfd);
        close(mvdirfd);

        break;
    }
}
