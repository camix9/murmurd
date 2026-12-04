#define _POSIX_C_SOURCE 200809L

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
  Rule *rules;
  int cap; // alloc mem
  int len; // actual size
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

int main(void)
{
  Config config = {0};

  if (config_parse(CONFIGPATH, &config) == -1)
  {
    perror("parse_config\n");
    return EXIT_FAILURE;
  }

  int ifd, sfd;

  if ((ifd = inotify_init1(IN_CLOEXEC)) == -1)
  {
    perror("inotify_init1\n");
    config_destroy(&config);

    return EXIT_FAILURE;
  }

  sigset_t sigmask;

  sigemptyset(&sigmask);
  sigaddset(&sigmask, SIGTERM);
  sigaddset(&sigmask, SIGINT);

  // sigprocmask(SIG_BLOCK, &sigmask, NULL);

  if ((sfd = signalfd(-1, &sigmask, 0)) == -1)
  {

    perror("signalfd\n");

    close(ifd);
    config_destroy(&config);

    return EXIT_FAILURE;
  }

  int epfd;

  if ((epfd = epoll_create1(EPOLL_CLOEXEC)) == -1)
  {
    perror("epoll_create1\n");

    close(ifd);
    close(sfd);
    config_destroy(&config);

    return EXIT_FAILURE;
  }

  // ABSOLUTE
  // UPPIES

  close(ifd);
  close(sfd);
  close(epfd);

  return EXIT_SUCCESS;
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
