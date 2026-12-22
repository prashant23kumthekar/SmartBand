/* SmartBand svc_alarm - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef SVC_ALARM_H
#define SVC_ALARM_H
#include "band_types.h"
#include "band_err.h"
#include "evt_bus.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Alarms (25.11): smart window fires on light/awake epoch in window. */
#include "store_cfg.h"
int svc_alarm_init(void); int svc_alarm_enable(bool on); bool svc_alarm_enabled(void);
int svc_alarm_set(const alarm_t *a, uint8_t n);
int svc_alarm_snooze(uint8_t minutes, uint64_t t_us);
int svc_alarm_dismiss(void);
bool svc_alarm_firing(void);
/* weekday 0=Mon..6=Sun; returns BAND_OK if an alarm fired on this tick. */
int svc_alarm_tick(uint64_t t_us, uint8_t weekday, uint8_t hour, uint8_t min,
                   sleep_stage_t stage);

#ifdef __cplusplus
}
#endif
#endif
