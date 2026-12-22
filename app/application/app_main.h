/* SmartBand app_main - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef APP_MAIN_H
#define APP_MAIN_H
#include "band_types.h"
#include "band_err.h"
#include "evt_bus.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Boot sequence (26.1). Host build uses static RAM buffers simulating
 * flash (256 KB log window of the 4 MB NOR, cfg/cal KV buffers). */
int app_main_init(void);   /* steps 1-9 */
int app_self_test(void);   /* step 10 */
int app_main_start(void);  /* steps 11-12: confirm image, advertise, FSM */

#ifdef __cplusplus
}
#endif
#endif
