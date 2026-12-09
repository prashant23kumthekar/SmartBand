# SmartBand bootloader (`btl`)

Zephyr application that sits at flash 0x0 (192 KB). It writes the
application slot over BLE, hashes it, and jumps to 0x30000.

Sources:

- `src/flash_img.c` — NVMC erase/write/read of slot0, SHA-256 of the image
- `src/ble_dfu.c` — GATT DFU (control, data, version, progress, status)
- `src/jump.c` — disable BLE, set VTOR/MSP, enter the app reset handler
- `src/sha256.c` — compact SHA-256
- `src/main.c` — DFU button or invalid slot keeps the bootloader running

This is not MCUboot. No SMP, no mcumgr, no sysbuild.

## Flash map (nRF52840 1 MB)

| Region | Address | Size |
| --- | --- | --- |
| Bootloader | 0x00000 | 192 KB |
| Application (slot0) | 0x30000 | 800 KB |
| Trailer (end of slot0) | last 256 B | magic, size, version, SHA-256 |
| Storage | 0xF8000 | 32 KB |

## Build artifacts

Every btl build writes all of these under `build-btl/zephyr/` (same folder for ELF, HEX, and UF2):

| File | Use |
| --- | --- |
| `zephyr.elf` | debug, `west debug` |
| `zephyr.hex` | SWD / `west flash` |
| `zephyr.bin` | BLE OTA payload for the **application** is the app `.bin`, not this |
| `zephyr.uf2` | USB drag-and-drop on a Promicro that still has a UF2 drive |

## Build (Promicro)

One directory: `build-btl`. USB UF2, HEX, and ELF all land in `build-btl/zephyr/`.

```
west build -p -b promicro_nrf52840/nrf52840/uf2 -d build-btl btl
```

USB: double-reset until the mass-storage drive appears, then:

```
cp build-btl/zephyr/zephyr.uf2 /media/$USER/<UF2-VOLUME>/
```

SWD: `west flash -d build-btl`. Then build and flash `app`.

nRF52840 DK (same `build-btl` folder, HEX/ELF; UF2 is still produced):

```
west build -p -b nrf52840dk/nrf52840 -d build-btl btl
```

The image is still linked at flash **0x0** (192 KB bootloader). After this lands, Adafruit UF2 is gone; later application updates use BLE DFU, not USB. Recover with SWD if the copy does not take.

## Stay in DFU

The companion **Firmware update** command writes GATT `fb5a0004` (0x01). The
application sets a retained reset flag and reboots. The bootloader sees that
flag and **stays in DFU**, advertising as **SmartBand-DFU**, until the phone
finishes VALIDATE + ACTIVATE.

Hold **P1.13** (Promicro) or **BUTTON1** (DK) to GND through reset only if the
application is missing.

If the slot has no valid trailer/hash, DFU starts without the button.

## GATT (nRF Connect)

UUID base `fb5a00e0-6c4b-4a5a-9f10-b1c2d3e4f500`.

**Control** (`…00e1`) write:

| Opcode | Payload |
| --- | --- |
| 0x01 START | size(le32) + version(le32) + sha256(32) + hw_id(16) `"NRF52840-PM-A"` padded |
| 0x02 ABORT | none |
| 0x03 VALIDATE | none (re-hash slot, write trailer) |
| 0x04 ACTIVATE | none (reboot; bootloader jumps to the app) |

**Data** (`…00e2`) write without response: `offset(le32) + crc16_itu_t(le16) + payload`.

Upload `build/zephyr/zephyr.bin` from the **application** build, not the bootloader.

```
python3 -c "import hashlib,pathlib; p=pathlib.Path('build/zephyr/zephyr.bin'); d=p.read_bytes(); print(len(d), hashlib.sha256(d).hexdigest())"
```

Version is a little-endian uint32 (`0x00040000` for 0.4.0). A lower value than
the last valid image is rejected.

## UART

Promicro: P0.09 TX, P0.10 RX, 115200. DK: J-Link VCOM.
