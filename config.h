#ifndef CONFIG_H
#define CONFIG_H

#include <stdio.h>

typedef struct {
    char *srcdir;
    char *mvdir;
    char *pattern;

    int srcline;
    int wd;
} Rule;

typedef struct {
    int first;
    int count;
} WdIndex;

typedef struct {
    int rucap;
    int rulen;
    Rule *rules;

    WdIndex *by_wd;
    int wdlen;
} Config;

int cfgload(FILE *fp, Config *cfg);
void cfgfree(Config *cfg);

static int config_fill_rule();
static int config_grow(Config *cfg);

#endif
