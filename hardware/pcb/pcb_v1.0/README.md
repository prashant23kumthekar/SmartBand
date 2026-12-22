# SmartBand pcb_v1.0 — schematic fixes vs Rev A (pcb_v0.0)

Rev A original preserved unchanged in `../pcb_v0.0/`. This folder is the fixed
revision (title blocks rev 1.0, 2026-12-22). Stale Rev A PDF removed; regenerate
from KiCad. **Not fab-ready until ERC + netlist check in KiCad GUI** (see
Validation). New parts were added as labelled blocks; the VSYS/CELL net renames
below must be confirmed when the netlist is imported to layout.

## Charger choice
Kept MCP73831 (100 mA, R1 10k) + load-disconnect instead of BQ24075/nPM1100:
smaller change, same footprint/cost, termination fixed by Q2/D5. Revisit
nPM1100-class PMIC at Rev B redraw (power-path + ship mode in one part).

## Review issue -> fix
| Issue | Fix in v1.0 |
|---|---|
| No battery protection | U8 DW01A + Q3 FS8205A in cell negative lead (CELL_P/CELL_N raw cell), F1 PTC 0.5 A hold in cell+ to VBAT. Verify DW01A CS sense network vs datasheet before fab. |
| No ESD / unkeyed battery | D3 PESD5V0S1BA TVS on charge pads, D7 PESD3V3S1BA on button; J1 -> keyed JST-PH 2.00 mm footprint. |
| Charge termination vs load | Q2 AO3401A load-disconnect + D5 SS14 OR: charging -> load on VCHG via D5, Q2 off, charger terminates on cell alone. VSYS = load side; rename load-side VBAT nets to VSYS at netlist check. |
| D1 SS14 headroom drop | D1 marked DNP/removed; reverse protection now keyed pads + TVS + protection IC. |
| REGOUT0 1.8 V erased default | No HW-safe default on MDBT50Q; production test must program UICR.REGOUT0=3.3 V before load power-on; TP4 VDD/TP5 VBAT/TP6 GND (+TP1-3 power sheet) to verify. Noted on mcu sheet. |
| L1 unspecified | L1 = Murata LQH3NPN100MM0L 10 uH, Isat 1.3 A, DCR 120 mOhm, 1210 footprint. C5/C7 = 10 uF 10 V X5R specified. |
| Q1 2N7002 marginal | Q1 = AO3400A logic-level; C20 100 nF motor brush cap added. |
| QSPI CS float, flash size | R13 10k CS pull-up to VDD; U4 = MX25R3235F 4 MB (plan partition math), DFN-8 footprint (verify pin-compat/land pattern vs datasheet). |
| Crystal CL unspecified | Y1 = ABS07-32.768kHz-7-T (CL 7 pF); C9/C10 = 10 pF C0G (2*(7-2 pF stray)). |
| MAX30102 VLED/sequencing | Sheet note: firmware gates PPG off < VBAT 3.2 V, sequence V1V8 before LED enable. Hardware fix is Rev B MAX86141 + VLED boost (deferred). |
| I2C rise time | R4/R5 4.7k -> 2.2k for 400 kHz. |
| LSM6DSO shared decoupling | C18 100 nF separate VDDIO decoupling added (place at pin). |
| MAX17048 CELL filtering | R14 100R + C19 100 nF RC on FG_CELL (CELL pin reroutes to FG_CELL). |
| SWD footprint mismatch | J3 = TC2030-IDC-NL, footprint TagConnect:TC2030-IDC-NL (custom lib to create/verify). |
| No status LED | D6 green LED + R12 1k, STATUS_LED net (assign P0.13, verify free). |
| OLED vs screenless | J4 marked DNP, value SSD1306_I2C_DNP_screenless. |
| U3 footprint missing | Assigned RF_Module:Raytac_MDBT50Q-P1MV2 (custom lib from Raytac datasheet; antenna keepout per datasheet, no copper under antenna). |
| Power flags only on power sheet | PWR_FLAG added on mcu (VDD/VBAT/GND) and sensors (VDD/VBAT/GND/V1V8) sheets. |
| Button debounce/ESD | C21 100 nF + D7 TVS. |

## Deferred to Rev B redraw (explicitly NOT in v1.0)
- MAX86141 AFE + external green/red/IR LEDs + photodiodes + optical
  window/shielding + VLED boost (replaces MAX30102 + TLV70018 chain, SPI not I2C).
- LRA + DRV2605-class haptic driver (ERM + AO3400A retained in v1.0).
- Skin-temp sensor, PMIC (nPM1100-class), bare nRF52840 vs module cost-down.
- Pin-map overlay for this board (schematic I2C P0.26/27 etc. != promicro build).
- Custom footprint libraries: Raytac module, TagConnect, flash DFN-8 land check.

## Validation
- Balanced s-expressions, no duplicate refdes, every new part has
  value+footprint, nets labelled (script-checked).
- kicad-cli not available in this environment: **ERC not run.** Run ERC +
  netlist import in KiCad before layout; confirm VSYS/CELL_P/CELL_N/FG_CELL
  reroutes and DW01A sense network.
