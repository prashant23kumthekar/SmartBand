# Plan implementation map (branch plan-implementation)
Implements HLD/LLD plan Rev B v0.6 (MAX86141, spi3 8MHz, 19-bit counts,
f[72], HRV 90% gate, 4MB QSPI NOR, continuous P1/P3) as host-verifiable code.
Existing prototype (app/src, app/ble) untouched; new tree alongside it.

| Plan layer | Path | Status |
|---|---|---|
| common | app/common/ band_types/err/config/clock | implemented |
| drivers | app/drivers/{max86141,lsm6dso,haptic,pmic,fuelgauge,button,led,skin_temp}/ | logic+decode host-tested; HW access Zephyr-guarded, host = BAND_ENODEV |
| algorithms | app/algo/ 14 modules dsp_*/alg_* | implemented pure C, synthetic-tested |
| platform | app/platform/ 16 modules (evt_bus, store_*, ble_*, sec_keys, sensor_hub, pwr_mgr, time_sync, diag/fault/factory) | implemented host logic; QSPI/NVS/BLE stack binding pending target |
| services | app/services/ 17 svc_* | implemented thin real logic |
| application | app/application/ app_main, band_fsm, meas_scheduler, ui_feedback | implemented logic |
| spec | app/spec/band_records.yaml, band_gatt.yaml | matches C + Dart record layouts, CRC16-CCITT-FALSE |
| mobile | mobile/lib/{data,sync,domain}/ + tests | implemented Dart, not run (no Flutter SDK here) |
| server | consent/records/raw-strips APIs + tests | implemented, pytest green |

Host tests: `make -C app/tests/host run` (gcc -Wall -Wextra -Werror).
Not implementable without hardware/validation: MAX86141/LSM6DSO register
verification on silicon (PART_ID, SR codes, STATUS bits flagged in code),
ST MLC/FSM programs, SpO2 calibration coefficients, BLE bonding/ANCS on
real stacks, accuracy gates (synthetic only), OIDC + ML registry (product
decisions), registered BLE UUID base (placeholder ba9d...).
