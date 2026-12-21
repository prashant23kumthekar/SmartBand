/* MAX86141 register addresses/masks only, no logic. Rev B v0.6 §4.1.1.
 * Verify against the datasheet revision in use before board bring-up. */
#ifndef MAX86141_REGS_H
#define MAX86141_REGS_H
#define MAX86_REG_STATUS1     0x00
#define MAX86_REG_STATUS2     0x01
#define MAX86_REG_INT_EN      0x02
#define MAX86_REG_OVF_COUNTER 0x06
#define MAX86_REG_FIFO_COUNT  0x07
#define MAX86_REG_FIFO_DATA   0x08
#define MAX86_REG_A_FULL      0x09
#define MAX86_REG_FIFO_CFG    0x0A /* rollover DISABLED in all profiles */
#define MAX86_REG_MODE        0x0D /* RESET / SHDN / LP_MODE */
#define MAX86_REG_TIMESTAMP   0x10 /* bit7 TIME_STAMP_EN, mandatory */
#define MAX86_REG_TINT_RANGES 0x11
#define MAX86_REG_RATE_AVG    0x12
#define MAX86_REG_LED_SETTLE  0x13 /* common 0x40: 6 us settling */
#define MAX86_REG_PROX_THRESH 0x14
#define MAX86_REG_PD_BIAS     0x15
#define MAX86_REG_PICKET      0x16 /* common 0x83 */
#define MAX86_REG_LED_SEQ1    0x20
#define MAX86_REG_LED_SEQ2    0x21
#define MAX86_REG_LED_SEQ3    0x22
#define MAX86_REG_PILOT_PA    0x29
#define MAX86_REG_LED_RANGES  0x2A
#define MAX86_REG_TEMP_EN     0x40
#define MAX86_REG_TEMP_INT    0x41
#define MAX86_REG_TEMP_FRAC   0x42
#define MAX86_REG_PART_ID     0xFF
#define MAX86_MODE_RESET      0x01
#define MAX86_MODE_SHDN       0x02
#define MAX86_MODE_LP_RUN     0x04
#define MAX86_INT_EN_DEFAULT  0xA8 /* A_FULL | ALC_OVF | LED_COMPB */
#define MAX86_INT_PROX        0x10 /* bit4 PROX_INT */
#define MAX86_FIFO_DEPTH      128
#define MAX86_SPI_WRITE       0x00 /* confirm vs datasheet figures */
#define MAX86_SPI_READ        0xFF
#endif
