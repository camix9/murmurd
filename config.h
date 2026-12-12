#ifndef CONFIG_H
#define CONFIG_H

#include <stdio.h>
#include <stddef.h>

typedef struct {
    char *srcdir;
    char *mvdir;
    char *pattern;

    // int srcline; // line num based sort
    int wd;
} Rule;

typedef struct {
    int cap;
    int len;

    Rule *rules;
} Config;

// WdIndex 'd be unnecessary premature optimization
// no one will use it w/ 10^9 rules

int cfgload(FILE *fp, Config *cfg);
void cfgfree(Config *cfg);

#endif
