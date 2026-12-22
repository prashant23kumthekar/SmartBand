/* SmartBand ui_feedback - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef UI_FEEDBACK_H
#define UI_FEEDBACK_H
#include "band_types.h"
#include "band_err.h"
#include "evt_bus.h"
#ifdef __cplusplus
extern "C" {
#endif

/* UI feedback (26.4): priority queue, DND (alarm/fall pass), pattern map.
 * Extended request kinds beyond band_types ui_req_type_t use led_pattern
 * codes below for low-batt/sedentary/goal/spo2/pairing/charging/find. */
#define UI_LED_LOW_BATT 1
#define UI_LED_SEDENTARY 2
#define UI_LED_GOAL 3
#define UI_LED_SPO2_DONE 4
#define UI_LED_PAIRING 5
#define UI_LED_CHARGING 6
#define UI_LED_FULL 7
#define UI_LED_FIND_BAND 8
typedef struct { ui_req_t req; uint8_t priority; } ui_item_t;
int ui_feedback_init(void);
int ui_request(ui_req_t r);
int ui_set_dnd(bool on);
bool ui_dnd(void);
uint8_t ui_priority_of(const ui_req_t *r); /* 1 highest */
int ui_next(ui_item_t *out);               /* pop highest priority */
size_t ui_queued(void);

#ifdef __cplusplus
}
#endif
#endif
