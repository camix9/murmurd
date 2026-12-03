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

struct Rule
{
  char *to_watch;
  char *to_mv;
  uint32_t mask;
};

struct Config
{
  struct Rule *rules;
  size_t size;
  size_t capacity;
};

struct Observation
{
  int wd;
  int rule_id;
};

/**
 * preconditions:
 * filename != NULL
 * cnf != NULL
 * cnf is initialized as {0}
 *
 * ALLOCATES MEMORY AND ALWAYS CALLS config_destroy()
 * if a failure happens inside
 */
int config_parse(const char *filename, struct Config *cnf);
int config_destroy(struct Config *cnf);

#define CONFIGPATH "config.conf"

int main(void)
{
  struct Config config = {0};

  if (config_parse(CONFIGPATH, &config) == -1)
  {
    perror("parse_config\n");
    return EXIT_FAILURE;
  }

  int ifd, sfd;

  if ((ifd = inotify_init1(IN_CLOEXEC)) == -1)
  {
    perror("failed to init inotify\n");
    config_destroy(&config);

    return EXIT_FAILURE;
  }

  sigset_t sigmask;

  sigemptyset(&sigmask);
  sigaddset(&sigmask, SIGTERM);
  sigaddset(&sigmask, SIGINT);

  if ((sfd = signalfd(-1, &sigmask, 0)) == -1)
  {

    perror("failed to init singnalfd");

    close(ifd);
    config_destroy(&config);

    return EXIT_FAILURE;
  }

  // ABSOLUTE
  // UPPIES

  close(ifd);
  close(sfd);

  return EXIT_SUCCESS;
}

int config_parse(const char *filename, struct Config *cnf)
{
  printf("config_parse\n");
  return 1;
}

int config_destroy(struct Config *cnf)
{

  printf("config_destroy\n");
  return 1;
}
