/* Error codes: negative errno-style, 0 = ok (plan ch.20 conventions). */
#ifndef BAND_ERR_H
#define BAND_ERR_H
#define BAND_OK        0
#define BAND_EINVAL   (-22)
#define BAND_EIO      (-5)
#define BAND_ENODEV   (-19)
#define BAND_EAGAIN   (-11)
#define BAND_ENOMEM   (-12)
#define BAND_EBUSY    (-16)
#define BAND_ETIMEOUT (-110)
#define BAND_ENOTSUP  (-95)
#define BAND_EPERM    (-1)
#endif
