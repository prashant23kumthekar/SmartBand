/* SmartBand sec_keys - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef SEC_KEYS_H
#define SEC_KEYS_H
#include "band_types.h"
#include "band_err.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Key-slot logic only - NO real crypto here. On target keys live in PSA
 * protected storage / APPROTECT-locked flash (plan 9/23.6); this module owns
 * slot state, provisioning and constant-time comparison. */
typedef enum { SEC_SLOT_OOB=0, SEC_SLOT_LOG, SEC_SLOT_FACTORY, SEC_SLOT_COUNT } sec_slot_t;
int sec_keys_init(void);
int sec_keys_provision(sec_slot_t slot, const uint8_t *key, size_t len);
int sec_keys_get(sec_slot_t slot, uint8_t *out, size_t len); /* exact slot len */
int sec_keys_get_oob(uint8_t out[16]);
int sec_keys_get_log_key(uint8_t out[32]);
int sec_keys_verify(sec_slot_t slot, const uint8_t *cand, size_t len);
int sec_keys_erase(sec_slot_t slot); /* zeroises */
bool sec_keys_is_provisioned(sec_slot_t slot);
size_t sec_slot_len(sec_slot_t slot);
bool sec_ct_equal(const void *a, const void *b, size_t len); /* constant-time */
void sec_zeroise(void *p, size_t len);

#ifdef __cplusplus
}
#endif
#endif
