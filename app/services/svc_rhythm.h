/* SmartBand svc_rhythm - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef SVC_RHYTHM_H
#define SVC_RHYTHM_H
#include "band_types.h"
#include "band_err.h"
#include "evt_bus.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Irregular-rhythm screening (37.2, regulated claim - see plan 41):
 * successive IBI jumps >20% in a still window -> chan_rhythm event. */
int svc_rhythm_init(void); int svc_rhythm_enable(bool on);
bool svc_rhythm_enabled(void);
int svc_rhythm_spot_check(uint8_t seconds);
int svc_rhythm_on_beat(const beat_t *b, uint8_t sqi, bool still);
int svc_rhythm_evaluate(uint64_t t_us, rhythm_evt_t *out);
int svc_rhythm_get_last(rhythm_evt_t *e);

#ifdef __cplusplus
}
#endif
#endif
