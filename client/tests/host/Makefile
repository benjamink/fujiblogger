# Host tests: build every test_*.c with gcc against the machine-independent code and run it.
INC ?= -I../../src/model4
CC ?= gcc
CFLAGS = -std=c89 -Wall -Werror -g $(INC)

TESTS := $(patsubst %.c,%,$(wildcard test_*.c))

# Each test links the sources it needs; doc.c is the only one so far.
SRC_DIR ?= ../../src/model4
SRCS = $(SRC_DIR)/doc.c

.PHONY: all test clean
all: test

test: $(TESTS)
	@set -e; for t in $(TESTS); do ./$$t; done

%: %.c tap.h $(SRCS)
	$(CC) $(CFLAGS) -o $@ $< $(SRCS)

clean:
	rm -f $(TESTS)
