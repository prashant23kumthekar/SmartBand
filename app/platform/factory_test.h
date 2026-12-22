/* SmartBand factory_test - plan ch.21.2/23/25/26/33/35/37 (Rev B v0.6). Host-compilable C99. */
#ifndef FACTORY_TEST_H
#define FACTORY_TEST_H
#include "band_types.h"
#include "band_err.h"
#ifdef __cplusplus
extern "C" {
#endif

/* End-of-line checklist runner (plan 23.6). Hardware steps register a
 * function per id; unregistered steps report FT_SKIP, never FT_PASS. */
typedef enum { FT_I2C_SCAN=0, FT_SENSOR_IDS, FT_PPG_DC, FT_IMU_SELFTEST,
               FT_HAPTIC, FT_LED, FT_FLASH, FT_BATTERY, FT_BLE_RF,
               FT_WRITE_CAL, FT_COUNT } ft_id_t;
typedef enum { FT_PASS=0, FT_FAIL, FT_SKIP } ft_status_t;
typedef struct { ft_id_t id; ft_status_t status; int32_t value; } ft_result_t;
typedef int (*ft_step_fn)(ft_id_t id, int32_t *value, void *ctx);
int factory_test_init(void);
int factory_test_register(ft_id_t id, ft_step_fn fn, void *ctx);
int factory_test_run(ft_id_t id, ft_result_t *r);
int factory_test_run_all(ft_result_t *results, size_t cap, size_t *n,
                         uint32_t *pass_mask, uint32_t *fail_mask);
const char *factory_test_name(ft_id_t id);
bool factory_test_all_passed(uint32_t pass_mask, uint32_t fail_mask);

#ifdef __cplusplus
}
#endif
#endif
