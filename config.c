#define _GNU_SOURCE

#include "config.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int cfgload(FILE *fp, Config *cfg)
{
    char *line = NULL;
    size_t len = 0;
    ssize_t read = 0;

    int srcnline = 0;

    while ((read = getline(&line, &len, fp)) != -1) {
        if (config_grow(cfg) < 0) {
            perror("config_grow");
            break;
        }

        Rule *r = &cfg->rules[cfg->rulen];
        memset(r, 0, sizeof *r);

        r->srcline = ++srcnline;
        r->srcdir = strdup(line);
        r->mvdir = strdup(line);
        r->pattern = strdup(line);

        if (!r->srcdir || !r->mvdir || !r->pattern) {
            perror("strdup");

            free(r->srcdir);
            free(r->mvdir);
            free(r->pattern);

            break;
        }

        cfg->rulen++;
    }

    free(line);

    return srcnline;
}

void cfgfree(Config *cfg)
{
    while (--cfg->rulen >= 0) {
        free(cfg->rules[cfg->rulen].mvdir);
        free(cfg->rules[cfg->rulen].pattern);
        free(cfg->rules[cfg->rulen].srcdir);

        cfg->rules[cfg->rulen].srcdir = NULL;
        cfg->rules[cfg->rulen].pattern = NULL;
        cfg->rules[cfg->rulen].mvdir = NULL;
    }

    free(cfg->rules);
    cfg->rules = NULL;

    free(cfg->by_wd);
    cfg->by_wd = NULL;
}

static int config_grow(Config *cfg)
{
    if (cfg->rulen < cfg->rucap)
        return 0;

    Rule *tmp = NULL;
    int newcap = cfg->rucap ? cfg->rucap * 2 : 1;

    tmp = realloc(cfg->rules, newcap * (sizeof(Rule)));

    if (!tmp)
        return -1;

    cfg->rules = tmp;
    cfg->rucap = newcap;

    return 0;
}
