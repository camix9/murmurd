#define _GNU_SOURCE

#include "config.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int grow(Config *cfg);
static int bsearchwd(const Rule *rules, int len, int target);
static int cmp_rules(const void *a, const void *b);

int cfgload(FILE *fp, Config *cfg)
{
    int status = EXIT_SUCCESS;

    char *line = NULL;
    size_t len = 0;
    ssize_t read = 0;

    while ((read = getline(&line, &len, fp)) != -1) {
        if (grow(cfg) < 0) {
            perror("grow");
            status = EXIT_FAILURE;
            break;
        }

        Rule *r = &cfg->rules[cfg->len];
        memset(r, 0, sizeof *r);

        r->srcdir = strdup(line);
        r->mvdir = strdup(line);
        r->pattern = strdup(line);

        if (!r->srcdir || !r->mvdir || !r->pattern) {
            perror("strdup");

            free(r->srcdir);
            free(r->mvdir);
            free(r->pattern);

            status = EXIT_FAILURE;
            break;
        }

        cfg->len++;
    }

    if (ferror(fp)) {
        perror("getline");
        status = EXIT_FAILURE;
    }

    free(line);
    return status;
}

void cfgfree(Config *cfg)
{
    while (--cfg->len >= 0) {
        free(cfg->rules[cfg->len].mvdir);
        free(cfg->rules[cfg->len].pattern);
        free(cfg->rules[cfg->len].srcdir);

        cfg->rules[cfg->len].srcdir = NULL;
        cfg->rules[cfg->len].pattern = NULL;
        cfg->rules[cfg->len].mvdir = NULL;
    }

    free(cfg->rules);
    cfg->rules = NULL;
}

static int grow(Config *cfg)
{
    if (cfg->len < cfg->cap)
        return 0;

    Rule *tmp = NULL;
    int newcap = cfg->cap ? cfg->cap * 2 : 1;

    tmp = realloc(cfg->rules, newcap * (sizeof(Rule)));

    if (!tmp)
        return -1;

    cfg->rules = tmp;
    cfg->cap = newcap;

    return 0;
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
