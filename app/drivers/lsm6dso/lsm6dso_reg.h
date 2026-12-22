/* LSM6DSO register subset (plan ch.22.2). In the full build this sits
 * beside ST's platform-independent lsm6dso_reg.c; only the registers the
 * band driver touches are listed here. I2C 0x6A (SA0 low). */
#ifndef LSM6DSO_REG_H
#define LSM6DSO_REG_H

#define LSM6DSO_I2C_ADDR          0x6Au
#define LSM6DSO_WHO_AM_I_VAL      0x6Cu

#define LSM6DSO_REG_FUNC_CFG_ACCESS 0x01u
#define LSM6DSO_REG_FIFO_CTRL1    0x07u
#define LSM6DSO_REG_FIFO_CTRL2    0x08u
#define LSM6DSO_REG_FIFO_CTRL3    0x09u /* batch data rates */
#define LSM6DSO_REG_FIFO_CTRL4    0x0Au /* FIFO mode + timestamp decimation */
#define LSM6DSO_REG_INT1_CTRL     0x0Du
#define LSM6DSO_REG_INT2_CTRL     0x0Eu
#define LSM6DSO_REG_WHO_AM_I      0x0Fu
#define LSM6DSO_REG_CTRL1_XL      0x10u
#define LSM6DSO_REG_CTRL2_G       0x11u
#define LSM6DSO_REG_CTRL3_C       0x12u /* BDU, IF_INC, SW_RESET */
#define LSM6DSO_REG_MD1_CFG       0x5Eu
#define LSM6DSO_REG_MD2_CFG       0x5Fu
#define LSM6DSO_REG_STEP_COUNTER_L 0x62u
#define LSM6DSO_REG_STEP_COUNTER_H 0x63u
#define LSM6DSO_REG_FIFO_STATUS1  0x3Au
#define LSM6DSO_REG_FIFO_STATUS2  0x3Bu
#define LSM6DSO_REG_TIMESTAMP0    0x40u
#define LSM6DSO_REG_FIFO_DATA_OUT_TAG 0x78u /* 7-byte tagged words */

#define LSM6DSO_CTRL3_BDU         (1u << 6)
#define LSM6DSO_CTRL3_IF_INC      (1u << 2)
#define LSM6DSO_CTRL3_SW_RESET    (1u << 0)
#define LSM6DSO_FUNC_CFG_EMBEDDED (1u << 7)

/* FIFO tag byte: TAG_SENSOR in bits 7..3, TAG_CNT in bits 1..0. */
#define LSM6DSO_FIFO_WORD_BYTES   7u
#define LSM6DSO_TAG_SHIFT         3u
#define LSM6DSO_TAG_MASK          0x1Fu

#endif
