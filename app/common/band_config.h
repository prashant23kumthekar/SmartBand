/* Compile-time configuration (Rev B v0.6). */
#ifndef BAND_CONFIG_H
#define BAND_CONFIG_H
#define BAND_FW_VERSION_MAJOR 0
#define BAND_FW_VERSION_MINOR 6
#define BAND_HW_REV_B 1
/* MAX86141 on spi3 @ 8 MHz, separate from I2C sensors (v0.6). */
#define BAND_PPG_SPI_HZ 8000000
/* External QSPI NOR: 4 MB (32 Mbit) standardised size (v0.6). */
#define BAND_EXT_FLASH_BYTES (4u*1024u*1024u)
#define BAND_EXT_FLASH_SECTOR 4096u
/* HRV validity gate: 90% valid beats everywhere (v0.6). */
#define BAND_HRV_MIN_VALID_PCT 90
/* Continuous P1 green / P3 sleep sensing (v0.6, no duty-cycled HR claim). */
#define BAND_P1_GREEN_SPS 50
#define BAND_P3_SPS 50
#endif
