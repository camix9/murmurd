CC=gcc

CFLAGSWARN= -Wall -Wextra -Wpedantic -Wshadow -Wconversion \
			-Wcast-align -Wdouble-promotion -Wstrict-prototypes \
			-Wmissing-prototypes -Wundef
CFLAGSBASE= -std=c11 $(CFLAGSWARN) -fanalyzer

CSANFLAGS=  $(CFLAGSBASE) -g -O1 -fno-omit-frame-pointer \
			-fsanitize=address,undefined -fno-sanitize-recover=all
VALFLAGS=   $(CFLAGSBASE) -g -O0
GDBFLAGS=   $(CFLAGSBASE) -g3 -O0

CH=cppcheck
CHFLAGS=--enable=all --inconclusive --std=c11 --language=c --check-level=exhaustive --suppress=missingIncludeSystem
CHTMPLT=--template='{file}:{line} :: {severity}: {id}: {message}'

LDFLAGS=-lm

check: main.c
	$(CH) $(CHFLAGS) $(CHTMPLT) $^

yeti: main.c
	$(CC) $(CSANFLAGS) $^ -o $@ $(LDFLAGS)

valg: main.c
	$(CC) $(VALFLAGS) $^ -o $@ $(LDFLAGS)

gdb: main.c
	$(CC) $(GDBFLAGS) $^ -o $@ $(LDFLAGS)

clean:
	rm -f *.o yeti valg gdb

.PHONY: check clean yeti valg gdb
