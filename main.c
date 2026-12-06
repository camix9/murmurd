#define _GNU_SOURCE
// #define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <fcntl.h>
#include <fnmatch.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/epoll.h>
#include <sys/inotify.h>
#include <sys/signalfd.h>
#include <sys/stat.h>
#include <unistd.h>

typedef struct {
    char *srcdir;
    char *mvdir;
    char *pattern;

    int wd;
} Rule;

typedef struct {
    int cap; // alloc mem
    int len; // actual size
    Rule *rules;
} Config;

static int config_parse(const char *filename, Config *cnf);
static int config_destroy(Config *cnf);
static int sighandler(int fd);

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

    if (config_parse(CONFIGPATH, &config) == -1) {
        perror("parse_config\n");
        goto cleanup;
    }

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
                    // it may be good to use here hash table
                    // todo: worth check how much higher the perfomance will be
                    /* it works, just waiting for config
                    for (int j = 0; j < config_demo.len; j++)
                    {
                      Rule *rules = config_demo.rules;

                      if (rules->wd == event->wd)
                      {
                        if (fnmatch(rules->pattern, event->name, FNM_PATHNAME)
                    == 0)
                        {
                          int srcdirfd = open(rules->srcdir, O_DIRECTORY |
                    O_NONBLOCK); if (srcdirfd == -1)
                          {
                            perror("open srcdir");
                            continue;
                          }
                          int mvdirfd = open(rules->mvdir, O_DIRECTORY |
                    O_NONBLOCK); if (mvdirfd == -1)
                          {
                            close(srcdirfd);
                            perror("open mvdir");
                            continue;
                          }

                          renameat2(srcdirfd, event->name, mvdirfd, event->name,
                                    RENAME_NOREPLACE);

                          close(srcdirfd);
                          close(mvdirfd);
                        }
                        printf("srcdir: %s, pattern: %s, mvdir: %s\n",
                    rules->srcdir, rules->pattern, rules->mvdir);
                      }
                    } */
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

    config_destroy(&config);

    return status;
}

static int config_parse(const char *filename, Config *cnf)
{
    printf("config_parse\n");
    return 1;
}

static int config_destroy(Config *cnf)
{
    printf("config_destroy\n");
    return 1;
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
