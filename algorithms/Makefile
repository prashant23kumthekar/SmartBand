CC      ?= gcc
CFLAGS  ?= -O2 -Wall -Wextra -std=c99
LDLIBS  := -lm
BUILD   := build

all: $(BUILD)/test_hr_scenarios $(BUILD)/test_hr_unit $(BUILD)/test_hr_v1_tracker $(BUILD)/test_dsp_ppg_sqi

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/test_hr_scenarios: src/hr/hr_v0.c tests/test_hr_scenarios.c | $(BUILD)
	$(CC) $(CFLAGS) -o $@ $^ $(LDLIBS)

$(BUILD)/test_hr_unit: src/hr/hr_v0.c tests/test_hr_unit.c | $(BUILD)
	$(CC) $(CFLAGS) -o $@ $^ $(LDLIBS)

$(BUILD)/test_hr_v1_tracker: src/hr/hr_v1.c tests/test_hr_v1_tracker.c | $(BUILD)
	$(CC) $(CFLAGS) -o $@ $^ $(LDLIBS)

$(BUILD)/test_dsp_ppg_sqi: src/ppg/dsp_ppg.c src/ppg/alg_sqi.c tests/test_dsp_ppg_sqi.c | $(BUILD)
	$(CC) $(CFLAGS) -o $@ $^ $(LDLIBS)

test: all
	./$(BUILD)/test_dsp_ppg_sqi
	./$(BUILD)/test_hr_unit
	./$(BUILD)/test_hr_v1_tracker
	./$(BUILD)/test_hr_scenarios

python-test:
	python3 python/hr_v0.py
	cd python && python3 hr_v1.py && python3 hr_v2_experiment.py && python3 mobile_algos.py && python3 sleep_algos.py && python3 hrv_algos.py && python3 resp_rhr_algos.py

clean:
	rm -rf $(BUILD)

.PHONY: all test python-test clean
