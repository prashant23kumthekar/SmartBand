CC      ?= gcc
CFLAGS  ?= -O2 -Wall -Wextra -std=c99
LDLIBS  := -lm
BUILD   := build

all: $(BUILD)/test_hr_scenarios $(BUILD)/test_hr_unit

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/test_hr_scenarios: src/hr/hr_v0.c tests/test_hr_scenarios.c | $(BUILD)
	$(CC) $(CFLAGS) -o $@ $^ $(LDLIBS)

$(BUILD)/test_hr_unit: src/hr/hr_v0.c tests/test_hr_unit.c | $(BUILD)
	$(CC) $(CFLAGS) -o $@ $^ $(LDLIBS)

test: all
	./$(BUILD)/test_hr_unit
	./$(BUILD)/test_hr_scenarios

python-test:
	python3 python/hr_v0.py

clean:
	rm -rf $(BUILD)

.PHONY: all test python-test clean
