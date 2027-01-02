/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * As much of an nRF52's pads, of its watchers of a pad's edge, of its slow clock's counter, of
 * its wires and of Zephyr's timers as the glue of pads that feel a finger and of the row that
 * measures light calls, for its test on a host (test_touch.c), which has them.  The names are
 * those of Nordic's functions and Zephyr's, so that the glue is compiled unchanged; nothing
 * here is their code.
 */

#ifndef SMLM_FAKE_TOUCH_H
#define	SMLM_FAKE_TOUCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct fake_rtc		NRF_RTC_Type;
typedef struct fake_gpiote	NRF_GPIOTE_Type;
typedef struct nrfx_gpiote { int unused; } nrfx_gpiote_t;
extern nrfx_gpiote_t		fake_watchers;

#define	DT_NODELABEL(label)			FAKE_##label
#define	FAKE_rtc2				((uintptr_t)0x40024000)
#define	FAKE_gpiote				((uintptr_t)0x40006000)
#define	DT_REG_ADDR(node)			(node)
#define	DT_PROP(node, property)			32768
#define	DT_NODE_HAS_STATUS(node, status)	1
#define	CONFIG_SYS_CLOCK_TICKS_PER_SEC		32768
#define	CONFIG_SYS_CLOCK_HW_CYCLES_PER_SEC	32768
#define	BUILD_ASSERT(condition, text)		static_assert(condition, text)
#define	ARG_UNUSED(argument)			((void)(argument))
#define	GPIOTE_NRFX_INST_BY_NODE(node)		fake_watchers

uint32_t	irq_lock(void);
void		irq_unlock(uint32_t before);
[[noreturn]] void	k_panic(void);
uint32_t	k_cycle_get_32(void);
void		k_busy_wait(uint32_t us);
#define	SYS_INIT(function, level, priority)				\
	int	fake_touch_init(void) { return (function()); }		\
	static_assert(true, "the semicolon behind it")
int		fake_touch_init(void);

struct k_timer {
	void	(*expired)(struct k_timer *);
};
#define	K_TIMER_DEFINE(name, expiry, stop)	struct k_timer name = { .expired = (expiry) }
#define	K_TICKS(count)	(count)
void		k_timer_start(struct k_timer *timer, uint32_t first, uint32_t period);
void		k_timer_stop(struct k_timer *timer);

enum { NRF_GPIO_PIN_DIR_OUTPUT, NRF_GPIO_PIN_INPUT_CONNECT, NRF_GPIO_PIN_NOPULL,
	NRF_GPIO_PIN_S0S1, NRF_GPIO_PIN_NOSENSE };
void		nrf_gpio_cfg_default(uint32_t pad);
void		nrf_gpio_pin_clear(uint32_t pad);
void		nrf_gpio_cfg(uint32_t pad, int direction, int input, int pull, int drive, int sense);
uint32_t	nrf_gpio_pin_read(uint32_t pad);

typedef enum { NRF_RTC_TASK_START, NRF_RTC_TASK_STOP } nrf_rtc_task_t;
uint32_t	nrf_rtc_counter_get(const NRF_RTC_Type *rtc);
void		nrf_rtc_task_trigger(NRF_RTC_Type *rtc, nrf_rtc_task_t task);
uint32_t	nrf_rtc_task_address_get(const NRF_RTC_Type *rtc, nrf_rtc_task_t task);
void		nrf_rtc_prescaler_set(NRF_RTC_Type *rtc, uint32_t value);

typedef uint32_t	nrf_gpiote_event_t;
typedef enum { NRF_GPIOTE_POLARITY_LOTOHI } nrf_gpiote_polarity_t;
nrf_gpiote_event_t	nrf_gpiote_in_event_get(uint8_t watcher);
bool		nrf_gpiote_event_check(const NRF_GPIOTE_Type *gpiote, nrf_gpiote_event_t event);
void		nrf_gpiote_event_clear(NRF_GPIOTE_Type *gpiote, nrf_gpiote_event_t event);
void		nrf_gpiote_event_configure(NRF_GPIOTE_Type *gpiote, uint32_t watcher,
		    uint32_t pad, nrf_gpiote_polarity_t polarity);
void		nrf_gpiote_event_enable(NRF_GPIOTE_Type *gpiote, uint32_t watcher);
void		nrf_gpiote_te_default(NRF_GPIOTE_Type *gpiote, uint32_t watcher);
uint32_t	nrf_gpiote_event_address_get(const NRF_GPIOTE_Type *gpiote,
		    nrf_gpiote_event_t event);
int		nrfx_gpiote_channel_alloc(nrfx_gpiote_t *instance, uint8_t *watcher);

typedef uint32_t	nrfx_gppi_handle_t;
int		nrfx_gppi_conn_alloc(uint32_t event, uint32_t task, nrfx_gppi_handle_t *handle);
void		nrfx_gppi_conn_enable(nrfx_gppi_handle_t handle);
void		nrfx_gppi_conn_disable(nrfx_gppi_handle_t handle);

#endif /* !SMLM_FAKE_TOUCH_H */
