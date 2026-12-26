# Host tests: build every test_*.c with gcc against the machine-independent code and run it.
# fake/platform.h stands in for a machine's platform.h (the Model 4's layout, '?' for non-ASCII);
# fake/fn_raw_fake.c for fujinet-nio-lib's fn_raw_call, whose headers come from the Model 4
# build's checkout (make model4 fetches it) unless NIO_INC is given.
# The DOS platform's pure code (keys, glyphs, video mode choice, list moves) builds against the real msdos/
# headers instead of fake/, and needs no NIO_INC.
NIO_INC ?= ../../_cache/model4/fujinet-nio-lib/include
INC = -I../../src/shared -Ifake -I$(NIO_INC)
CC = gcc
CFLAGS = -std=c89 -Wall -Werror -g $(INC)

# test_nio_net_f5: nio_net.c as the DOS FUJINET.SYS build has it (support/msdos/build.sh)
TESTS := $(patsubst %.c,%,$(wildcard test_*.c)) test_nio_net_f5

# The sources each test links
SRC_DIR = ../../src/shared
DOS_DIR = ../../src/msdos
SRCS_test_doc = $(SRC_DIR)/doc.c
SRCS_test_nio_net = $(SRC_DIR)/nio_net.c fake/fn_raw_fake.c
SRCS_test_settings = $(SRC_DIR)/settings.c $(SRC_DIR)/nio_net.c fake/fn_raw_fake.c
SRCS_test_keys = $(DOS_DIR)/keys.c
SRCS_test_glyph = $(DOS_DIR)/glyph.c
SRCS_test_vmode = $(DOS_DIR)/vmode.c
SRCS_test_list = $(DOS_DIR)/widgets.c
SRCS_test_fujinet_net = $(DOS_DIR)/fujinet/net.c $(SRC_DIR)/settings.c fake/fn_lib_fake.c
HDRS = $(wildcard $(SRC_DIR)/*.h fake/*.h $(DOS_DIR)/*.h)

test_keys test_glyph test_vmode test_list: INC = -I../../src/shared -I$(DOS_DIR)
# msdos/fujinet/net.c over a scripted fujinet-lib, whose headers are fake too
test_fujinet_net: INC = -I../../src/shared -I$(DOS_DIR)/fujinet -Ifake/fnlib -Ifake
# Only list_key: the drawing needs the DOS console
test_list: CFLAGS += -DLIST_LOGIC_ONLY

.PHONY: all test clean nio_inc
all: test

test: $(TESTS)
	@set -e; for t in $(TESTS); do ./$$t; done

test_nio_net_f5: test_nio_net.c tap.h $(SRCS_test_nio_net) $(HDRS) | nio_inc
	$(CC) $(CFLAGS) -DNIO_CHUNK=496 -DFAKE_LINK_LOST -o $@ $< $(SRCS_test_nio_net)

# A clear message rather than the compiler's "No such file"
test_nio_net test_settings: | nio_inc
nio_inc:
	@test -f $(NIO_INC)/fujinet-nio.h || { \
	    echo "fujinet-nio-lib headers not found: run make model4 from client/ or set NIO_INC="; exit 1; }

.SECONDEXPANSION:
%: %.c tap.h $$(SRCS_$$@) $(HDRS)
	$(CC) $(CFLAGS) -o $@ $< $(SRCS_$@)

clean:
	rm -f $(TESTS)
