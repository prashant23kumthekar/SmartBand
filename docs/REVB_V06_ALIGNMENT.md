# Rev B v0.6 alignment (branch revb-v06-alignment)

Plan: SmartBand_Software_Plan_RevB_v0.6.docx (screenless,
nRF52840 + MAX86141 + LSM6DSO, no subscription, accuracy-gated).

## Done on this branch
- Algorithms: HR tracker slew clamp 8 -> 3 bpm/s (§5.4),
  cadence-proximity band 3 -> 6 bpm (§5.3 NLMS guard basis),
  HRV demo yield gate 0.50 -> 0.90 (§5.6). Sleep already 1-min
  Cole-Kripke; HRV default already 90%.
- New pure-C modules: `algorithms/src/common/band_types.h`
  (§3.4 types, f[72], uint16 rmssd/resp), `dsp_ppg` (§5.2),
  `alg_sqi` (§5.5, dual-PD term), host tests.
- MAX86141 driver skeleton `app/drivers/max86141/` (§4.1):
  API, regs, profiles (continuous P1/P3, rollover disabled),
  host-tested tag decode; Rev B overlay fragment (spi3 8 MHz).
- Shared schemas `spec/band_records.yaml`, `spec/band_gatt.yaml` (§7).
- `.gitignore`: build-app/build-*/elf/hex/bin/o/a/map etc.
- Legacy prototype (`app/` MAX30102 + OLED) banner-marked, kept
  working for current hardware.

## Cleanup inventory (not deleted on this branch — see why)
Committed generated/vendored trees on main: `build-app/`,
`build-btl/` (Zephyr build output), `zephyr/` + `modules/`
(vendored west workspace; `app/west.yml` pins revisions).
Deleting them file-by-file through the GitHub API is hundreds of
individual deletions; do it in one local commit instead:
```
git rm -r --cached build-app build-btl
# decide: keep zephyr/ vendored, or git rm -r --cached zephyr modules
# and rely on west update (app/west.yml)
git commit -m "Remove committed build output / vendored workspace"
```
`.gitignore` on this branch prevents re-committing build output.
Kept deliberately: `hardware/` KiCad, `doc/` datasheets/plans,
`btl/` bootloader, `server/`, `mobile/` — ambiguous/product code,
not build artifacts. Questionable, kept: `app/.continue/`
(editor/agent config), `doc/ADPD144RI.pdf` (alternate AFE datasheet).

## Not done (scope)
Full Rev B firmware (sensor_hub, services, BLE records/sync,
storage/DFU), mobile/cloud changes, SpO2 calibration, Phase 0
data collection. Algorithms remain synthetic-validated only;
validation gates are plan §12 (HR MAE <=3/<=5 bpm, RMSSD <=10%
at >=90% yield, sleep TST <=30 min, SpO2 A_rms <=3%).
