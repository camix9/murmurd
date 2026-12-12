#define _GNU_SOURCE
// #define _POSIX_C_SOURCE 200809L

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

static int cmp_rules(const void *a, const void *b);
static int bsearchwd(const Rule *rules, int len, int target);
static int sighandler(int fd);

#define CONFIGPATH "testo"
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

    ifd = sfd = epfd = -1;
    if ((ifd = inotify_init1(IN_CLOEXEC)) == -1) {
        perror("inotify_init1\n");
        goto cleanup;
    }

    if ((sfd = signalfd(-1, &sigmask, 0)) == -1) {
        perror("signalfd\n");
        goto cleanup;
    }

    if ((epfd = epoll_create1(EPOLL_CLOEXEC)) == -1) {
        perror("epoll_create1\n");
        goto cleanup;
    }

    struct epoll_event ev;

    ev.events = EPOLLIN;
    ev.data.fd = ifd;

    if (epoll_ctl(epfd, EPOLL_CTL_ADD, ifd, &ev) == -1) {
        perror("epoll_ctl(ifd)\n");
        goto cleanup;
    }

    ev.events = EPOLLIN;
    ev.data.fd = sfd;

    if (epoll_ctl(epfd, EPOLL_CTL_ADD, sfd, &ev) == -1) {
        perror("epoll_ctl(sfd)\n");
        goto cleanup;
    }

    // set up configuration
    Config config = {0};
    FILE *fp = fopen(CONFIGPATH, "r");
    if (!fp) {
        perror("no config exists");
        goto cleanup;
    }

    if (cfgload(fp, &config) == -1) {
        perror("parse_config\n");
        goto cleanup;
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

    qsort(config.rules, config.len, sizeof(Rule), cmp_rules);

    struct epoll_event events[MAX_EPOLL_EVENTS];

    // doing the job
    for (;;) {
        int n = epoll_wait(epfd, events, MAX_EPOLL_EVENTS, -1);

        if (n == -1) {
            if (errno == EINTR)
                continue;
            perror("epoll_wait\n");
            goto cleanup;
        }

        for (int i = 0; i < n; ++i) {
            if (events[i].data.fd == ifd) {
                char buf[READ_BUFSIZE]
                    __attribute__((aligned(__alignof__(struct inotify_event))));
                ssize_t size = read(events[i].data.fd, buf, sizeof(buf));

                if (size == -1 && errno != EAGAIN) {
                    perror("read ifd\n");
                    goto cleanup;
                }

                const struct inotify_event *event;
                for (char *ptr = buf; ptr < buf + size;
                     ptr += sizeof(struct inotify_event) + event->len) {
                    event = (const struct inotify_event *)ptr;
                    // it does not work.
                    // BUG: double renameat2
                    // it works correct only w/ simple text file
                    // pdf, all images may get corrupted during copying
                    // like 16/18 times
                    // guess smt wrong w/ flags
                    Rule *rules = config.rules;
                    int target_i = bsearchwd(rules, config.len, event->wd);

                    for (int j = target_i; rules[j].wd == event->wd; j++) {
                        if (fnmatch(rules->pattern, event->name,
                                    FNM_PATHNAME) == 0) {
                            int srcdirfd =
                                open(rules->srcdir, O_DIRECTORY | O_NONBLOCK);
                            if (srcdirfd == -1) {
                                perror("open srcdir");
                                continue;
                            }
                            int mvdirfd =
                                open(rules->mvdir, O_DIRECTORY | O_NONBLOCK);
                            if (mvdirfd == -1) {
                                close(srcdirfd);
                                perror("open mvdir");
                                continue;
                            }

                            renameat2(srcdirfd, event->name, mvdirfd,
                                      event->name, RENAME_NOREPLACE);

                            close(srcdirfd);
                            close(mvdirfd);
                        }
                        printf("srcdir: %s, pattern: %s, mvdir: %s\n",
                               rules->srcdir, rules->pattern, rules->mvdir);
                    }
                }
            } else if (events[i].data.fd == sfd) {
                status = sighandler(events[i].data.fd);
                if (status == EXIT_SUCCESS)
                    goto cleanup;
            }
        }
    }

cleanup:
    if (ifd != -1)
        close(ifd);
    if (sfd != -1)
        close(sfd);
    if (epfd != -1)
        close(epfd);

    cfgfree(&config);

    return status;
}

static int sighandler(int fd)
{
    int result = EXIT_FAILURE;

    struct signalfd_siginfo fdsi;
    ssize_t s = read(fd, &fdsi, sizeof(fdsi));

    if (s >= 0 && s == sizeof(fdsi)) {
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

static int cmp_rules(const void *a, const void *b)
{
    const Rule *x = (const Rule *)a;
    const Rule *y = (const Rule *)b;

    if (x->wd > y->wd)
        return 1;
    if (x->wd < y->wd)
        return -1;

    if (strlen(x->pattern) < strlen(y->pattern))
        return 1;
    if (strlen(x->pattern) > strlen(y->pattern))
        return -1;

    return 0;
}

static int bsearchwd(const Rule *rules, int len, int target)
{
    if (len <= 0)
        return -1;

    int l = 0;
    int r = len - 1;

    while (l < r) {
        int mid = l + (r - l) / 2;
        if (rules[mid].wd < target)
            l = mid + 1;
        else
            r = mid;
    }

    if (rules[l].wd == target)
        return l;
    return -1;
}
