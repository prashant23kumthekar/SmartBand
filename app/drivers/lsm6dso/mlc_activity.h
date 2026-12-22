/* mlc_activity.h - MLC activity-classifier program (plan ch.22.2).
 * Placeholder write list: replace with the versioned, checksummed
 * output of ST's MLC tooling before enabling IMUEVT_MLC_CLASS.
 * Checksum is lsm6dso_ucf_checksum() over version + entries. */
#ifndef MLC_ACTIVITY_H
#define MLC_ACTIVITY_H
#include "drv_lsm6dso.h"

static const imu_ucf_entry_t mlc_activity_entries[] = {
    { 0x04u, 0x01u }, /* placeholder: embedded page, MLC enable */
    { 0x05u, 0x00u },
};
static const imu_ucf_t mlc_activity_ucf = {
    .entries = mlc_activity_entries,
    .n = sizeof(mlc_activity_entries) / sizeof(mlc_activity_entries[0]),
    .version = 1u,
    .checksum = 0xf35eb5e6u,
};

#endif
