# Host tests: pure-C modules only, no Zephyr/toolchain needed.
CC ?= gcc
CFLAGS ?= -std=c99 -Wall -Wextra -Werror -O2
ROOT := ../..
INC := -I$(ROOT)/common -I$(ROOT)/algo -I$(ROOT)/platform -I$(ROOT)/services \
       -I$(ROOT)/application $(wildcard -I$(ROOT)/drivers/*)
COMMON := $(ROOT)/common/band_clock.c
TESTS := test_drivers test_algo test_platform
all: $(TESTS)
test_drivers: test_drivers.c $(wildcard $(ROOT)/drivers/*/*.c) $(COMMON)
	$(CC) $(CFLAGS) $(INC) $^ -lm -o $@
test_algo: test_algo.c $(wildcard $(ROOT)/algo/*.c) $(COMMON)
	$(CC) $(CFLAGS) $(INC) $^ -lm -o $@
test_platform: test_platform.c $(wildcard $(ROOT)/platform/*.c) \
               $(wildcard $(ROOT)/services/*.c) $(wildcard $(ROOT)/application/*.c) \
               $(wildcard $(ROOT)/algo/*.c) $(COMMON)
	$(CC) $(CFLAGS) $(INC) $^ -lm -o $@
run: all
	./test_drivers && ./test_algo && ./test_platform
clean:
	rm -f $(TESTS)
.PHONY: all run clean
