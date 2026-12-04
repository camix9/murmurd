#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/epoll.h>
#include <sys/inotify.h>
#include <sys/signalfd.h>
#include <unistd.h>

typedef struct
{
  char *srcdir;
  char *mvdir;
  char *pattern;

  int wd;
} Rule;

typedef struct
{
  int cap; // alloc mem
  int len; // actual size
  Rule *rules;
} Config;

/**
 * preconditions:
 * filename != NULL
 * cnf != NULL
 * cnf is initialized as {0}
 *
 * ALLOCATES MEMORY AND ALWAYS CALLS config_destroy()
 * if a failure happens inside
 */
int config_parse(const char *filename, Config *cnf);
int config_destroy(Config *cnf);

#define CONFIGPATH "config.conf"
#define MAX_EPOLL_EVENTS 2
#define READ_BUFSIZE 4096

int main(void)
{
  int status = EXIT_FAILURE;

  int ifd, sfd, epfd;
  ifd = sfd = epfd = -1;

  if ((ifd = inotify_init1(IN_CLOEXEC)) == -1)
  {
    perror("inotify_init1\n");
    goto cleanup;
  }

  sigset_t sigmask;

  sigemptyset(&sigmask);
  sigaddset(&sigmask, SIGTERM);
  sigaddset(&sigmask, SIGINT);

  sigprocmask(SIG_BLOCK, &sigmask, NULL);

  if ((sfd = signalfd(-1, &sigmask, 0)) == -1)
  {
    perror("signalfd\n");
    goto cleanup;
  }

  if ((epfd = epoll_create1(EPOLL_CLOEXEC)) == -1)
  {
    perror("epoll_create1\n");
    goto cleanup;
  }

  struct epoll_event ev;

  ev.events = EPOLLIN;
  ev.data.fd = ifd;

  if (epoll_ctl(epfd, EPOLL_CTL_ADD, ifd, &ev) == -1)
  {
    perror("epoll_ctl(ifd)\n");
    goto cleanup;
  }

  ev.events = EPOLLIN;
  ev.data.fd = sfd;

  if (epoll_ctl(epfd, EPOLL_CTL_ADD, sfd, &ev) == -1)
  {
    perror("epoll_ctl(sfd)\n");
    goto cleanup;
  }

  ////////
  Config config = {0};

  if (config_parse(CONFIGPATH, &config) == -1)
  {
    perror("parse_config\n");
    goto cleanup;
  }

  Rule trule = {"demo", "demo1", "*", -1};

  uint32_t mask = IN_CLOSE_WRITE | IN_MOVED_TO | IN_ONLYDIR;
  trule.wd = inotify_add_watch(ifd, trule.srcdir, mask);
  //////////

  struct epoll_event events[MAX_EPOLL_EVENTS];

  for (;;)
  {
    int n = epoll_wait(epfd, events, MAX_EPOLL_EVENTS, -1);

    if (n == -1)
    {
      if (errno == EINTR)
        continue;
      perror("epoll_wait\n");
      goto cleanup;
    }

    for (int i = 0; i < n; ++i)
    {
      if (events[i].data.fd == ifd)
      {
        char buf[READ_BUFSIZE]
            __attribute__((aligned(__alignof__(struct inotify_event))));
        ssize_t size = read(events[i].data.fd, buf, sizeof(buf));

        if (size == -1 && errno != EAGAIN)
        {
          perror("read ifd\n");
          goto cleanup;
        }

        const struct inotify_event *event;
        for (char *ptr = buf; ptr < buf + size;
             ptr += sizeof(struct inotify_event) + event->len)
        {
          event = (const struct inotify_event *)ptr;
          printf("%s\n", event->name);
        }
      }
      else if (events[i].data.fd == sfd)
      {
        struct signalfd_siginfo fdsi;
        ssize_t s = read(events[i].data.fd, &fdsi, sizeof(fdsi));

        if (s == sizeof(fdsi))
        {
          switch (fdsi.ssi_signo)
          {
          case SIGINT:
          case SIGTERM:
            status = EXIT_SUCCESS;
            goto cleanup;
            break;
          }
        }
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

int config_parse(const char *filename, Config *cnf)
{
  printf("config_parse\n");
  return 1;
}

int config_destroy(Config *cnf)
{
  printf("config_destroy\n");
  return 1;
}
