#ifndef BTL_DFU_FLAG_H_
#define BTL_DFU_FLAG_H_

#include <stdbool.h>

#include <hal/nrf_power.h>

/* Retained across software reset. The application writes this before reboot
 * so the bootloader stays in DFU instead of jumping to the app.
 */
#define DFU_STAY_MAGIC 0xB1u

static inline void dfu_request_stay(void)
{
	nrf_power_gpregret_set(NRF_POWER, 0, DFU_STAY_MAGIC);
}

static inline bool dfu_stay_requested(void)
{
	return nrf_power_gpregret_get(NRF_POWER, 0) == DFU_STAY_MAGIC;
}

static inline void dfu_clear_stay(void)
{
	nrf_power_gpregret_set(NRF_POWER, 0, 0);
}

#endif
