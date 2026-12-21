# drv_max86141 (Rev B skeleton)

Implements the host-testable parts of Rev B v0.6 plan §4.1:
`max86141.h` (API/types), `max86141_regs.h`, `max86141_profiles.c`
(continuous P1/P3, timestamp words mandatory, FIFO rollover
disabled), `max86141_decode.c` (tag decode + frame assembly,
per-exposure/picket-fence/gap handling).

Not yet done, deliberately: Zephyr SPI glue (`max86141.c`,
`max86141_spi.c`), Kconfig/devicetree binding, sensor_hub
integration, AGC actuation. Nothing here is board-tested; register
values must be verified against the datasheet revision in use and
on Rev B hardware. Board overlay fragment:
`app/boards/band_rev_b.overlay` (spi3, 8 MHz).

Host test:
```
gcc -std=c99 -Wall -Wextra -I. tests/test_decode.c \
  max86141_decode.c max86141_profiles.c -o /tmp/test_decode && /tmp/test_decode
```
