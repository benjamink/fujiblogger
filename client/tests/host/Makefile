# Host tests: build every test_*.c with gcc against the machine-independent code and run it.
# fake/platform.h stands in for a machine's platform.h (the Model 4's layout, '?' for non-ASCII).
INC = -I../../src/shared -Ifake
CC = gcc
CFLAGS = -std=c89 -Wall -Werror -g $(INC)

TESTS := $(patsubst %.c,%,$(wildcard test_*.c))

# Each test links the sources it needs; doc.c is the only one so far.
SRC_DIR = ../../src/shared
SRCS = $(SRC_DIR)/doc.c
HDRS = $(SRC_DIR)/doc.h fake/platform.h

.PHONY: all test clean
all: test

test: $(TESTS)
	@set -e; for t in $(TESTS); do ./$$t; done

%: %.c tap.h $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) -o $@ $< $(SRCS)

clean:
	rm -f $(TESTS)
