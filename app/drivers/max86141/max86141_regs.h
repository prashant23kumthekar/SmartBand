/* MAX86141 register map (plan ch.34, Rev B). Values from the plan's
 * register table; verify against the current Analog Devices datasheet
 * before freezing (plan ch.41 open items, e.g. PART_ID value). */
#ifndef MAX86141_REGS_H
#define MAX86141_REGS_H

#define MAX86_REG_STATUS1        0x00u /* A_FULL/ALC_OVF/LED_COMPB/PROX/PWR_RDY */
#define MAX86_REG_STATUS2        0x01u
#define MAX86_REG_INT_EN         0x02u
#define MAX86_REG_OVF_COUNTER    0x06u
#define MAX86_REG_FIFO_COUNT     0x07u
#define MAX86_REG_FIFO_DATA      0x08u /* burst read, no address increment */
#define MAX86_REG_FIFO_CFG1      0x09u /* A_FULL threshold (free words) */
#define MAX86_REG_FIFO_CFG2      0x0Au /* rollover / A_FULL once */
#define MAX86_REG_MODE           0x0Du /* RESET/SHDN/LP_MODE */
#define MAX86_REG_TIMESTAMP      0x10u /* bit7 TIME_STAMP_EN */
#define MAX86_REG_PPG_CFG1       0x11u /* TINT + ADC ranges */
#define MAX86_REG_PPG_CFG2       0x12u /* PPG_SR + SMP_AVE */
#define MAX86_REG_PPG_CFG3       0x13u /* LED settling / burst */
#define MAX86_REG_PROX_THRESH    0x14u /* unit: 2048 counts */
#define MAX86_REG_PD_BIAS        0x15u
#define MAX86_REG_PICKET_FENCE   0x16u
#define MAX86_REG_LED_SEQ1       0x20u /* LEDC2:LEDC1 nibbles */
#define MAX86_REG_LED_SEQ2       0x21u /* LEDC4:LEDC3 */
#define MAX86_REG_LED_SEQ3       0x22u /* LEDC6:LEDC5 */
#define MAX86_REG_LED1_PA        0x23u
#define MAX86_REG_LED2_PA        0x24u
#define MAX86_REG_LED3_PA        0x25u
#define MAX86_REG_PILOT_PA       0x29u
#define MAX86_REG_LED_RANGE      0x2Au
#define MAX86_REG_TEMP_CFG       0x40u /* bit0 TEMP_EN */
#define MAX86_REG_TEMP_INT       0x41u
#define MAX86_REG_TEMP_FRAC      0x42u /* 0.0625 C steps */
#define MAX86_REG_PART_ID        0xFFu

/* STATUS1 / INT_EN bits (plan ch.34: 0x02 = 0xA8 enables A_FULL,
 * ALC_OVF, LED_COMPB; PROX_INT is bit4). */
#define MAX86_ST_PWR_RDY         (1u << 0)
#define MAX86_ST_PROX_INT        (1u << 4)
#define MAX86_ST_ALC_OVF         (1u << 5)
#define MAX86_ST_LED_COMPB       (1u << 7)
#define MAX86_ST_A_FULL          (1u << 7) /* shared enable position in 0xA8 */
#define MAX86_INT_EN_DEFAULT     0xA8u

/* MODE (0x0D) values from the plan init sequence. */
#define MAX86_MODE_RESET         0x01u
#define MAX86_MODE_SHDN          0x02u
#define MAX86_MODE_LP_RUN        0x04u /* LP_MODE on, SHDN off */

#define MAX86_FIFO_WORDS         128u
#define MAX86_FIFO_WORD_BYTES    3u
#define MAX86_SPI_HZ             8000000u /* spi3, plan Rev B v0.6 */
#define MAX86_SPI_CMD_WRITE      0x00u
#define MAX86_SPI_CMD_READ       0xFFu

/* FIFO word tags (plan ch.34 step 4). */
#define MAX86_TAG_PD1_FIRST      1u   /* 1..6:  PD1 exposure 0..5 */
#define MAX86_TAG_PD2_FIRST      7u   /* 7..12: PD2 exposure 0..5 */
#define MAX86_TAG_PF1_FIRST      13u  /* 13..15: PD1 exp 0..2 picket-fence */
#define MAX86_TAG_PF2_FIRST      19u  /* 19..21: PD2 exp 0..2 picket-fence */
#define MAX86_TAG_PROX1          25u
#define MAX86_TAG_PROX2          26u
#define MAX86_TAG_INVALID        30u  /* empty FIFO read */
#define MAX86_TAG_TIMESTAMP      31u  /* 19-bit counter, one per 8 samples */

#endif
