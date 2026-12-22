/* fsm_fall.h - FSM fall-detection program (plan ch.22.2).
 * Placeholder write list: replace with the versioned, checksummed
 * output of ST's FSM tooling before enabling IMUEVT_FSM_FALL.
 * Checksum is lsm6dso_ucf_checksum() over version + entries. */
#ifndef FSM_FALL_H
#define FSM_FALL_H
#include "drv_lsm6dso.h"

static const imu_ucf_entry_t fsm_fall_entries[] = {
    { 0x06u, 0x01u }, /* placeholder: embedded page, FSM enable */
    { 0x07u, 0x00u },
};
static const imu_ucf_t fsm_fall_ucf = {
    .entries = fsm_fall_entries,
    .n = sizeof(fsm_fall_entries) / sizeof(fsm_fall_entries[0]),
    .version = 1u,
    .checksum = 0xafa85592u,
};

#endif
