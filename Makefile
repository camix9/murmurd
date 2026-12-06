CC=gcc
SRCS=main.c config.c
HDRS=config.h

CFLAGS=-std=c11 -Wall -Wextra -Wpedantic -Wshadow -Wconversion \
			-Wcast-align -Wdouble-promotion -Wstrict-prototypes \
			-Wmissing-prototypes -Wundef

APP_FLAGS=-g -O1 -fno-omit-frame-pointer -fanalyzer \
		-fsanitize=address,undefined -fno-sanitize-recover=all
DBG_FLAGS=-g3 -O0

LDLIBS=-lm

CPPCHECK=cppcheck
CPPCHECK_FLAGS=--enable=all --inconclusive --std=c11 --language=c \
			--check-level=exhaustive --suppress=missingIncludeSystem
			--error-exitcode=1 \ 
			--template='{file}:{line} :: {severity}: {id}: {message}'

VALGRIND=valgrind
VALGRIND_FLAGS=--leak-check=full --show-leak-kinds=all --track-origins=yes \
			--error-exitcode=1
ARGS ?=

.PHONY: all check memcheck clean

all: app

app: $(SRCS) $(HDRS)
	$(CC) -std=c11 -O2 $(SRCS) -o $@
	
dev: $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) $(APP_FLAGS) $(SRCS) -o $@ $(LDLIBS)

debug: $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) $(DBG_FLAGS) $(SRCS) -o $@ $(LDLIBS)

check: $(SRCS)
	$(CPPCHECK) $(CPPCHECK_FLAGS) $^

memcheck: debug
	$(VALGRIND) $(VALGRIND_FLAGS) ./debug $(ARGS)
	
clean:
	rm -f *.o app dev debug

