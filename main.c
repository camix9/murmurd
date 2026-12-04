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

int main(void)
{
  int status = EXIT_FAILURE;

  Config config = {0};

  if (config_parse(CONFIGPATH, &config) == -1)
  {
    perror("parse_config\n");
    return EXIT_FAILURE;
  }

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

  // sigprocmask(SIG_BLOCK, &sigmask, NULL);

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

  printf("ABSOLUTE UPPIES\n");

  status = EXIT_SUCCESS;
  goto cleanup;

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
