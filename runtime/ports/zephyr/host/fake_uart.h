/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * As much of Zephyr's UART driver, by the interface that moves bytes by DMA, and of
 * the kernel as the console over a UART calls, for its test on a host, which has the
 * functions.  The names are Zephyr's own, so that the console is compiled unchanged;
 * nothing here is Zephyr's code.
 */

#ifndef SMLM_FAKE_UART_H
#define	SMLM_FAKE_UART_H

#include "fake_kernel.h"

#define	BUILD_ASSERT(condition, text)	static_assert(condition, text)
#define	IS_POWER_OF_TWO(n)		((n) != 0 && ((n) & ((n) - 1)) == 0)
#define	MIN(a, b)			((a) < (b) ? (a) : (b))

/* ---- the kernel ---- */

struct k_spinlock {
	bool	held;
};
typedef struct {
	int	key;
} k_spinlock_key_t;

#define	K_MSEC(ms)		((k_timeout_t){ (ms) })

unsigned int	irq_lock(void);
void	irq_unlock(unsigned int key);

k_spinlock_key_t	k_spin_lock(struct k_spinlock *lock);
void	k_spin_unlock(struct k_spinlock *lock, k_spinlock_key_t key);

/* ---- the devicetree ---- */

extern const struct device	smlm_fake_console;

#define	DT_NODELABEL(label)			label
#define	DEVICE_DT_GET(node)			(&smlm_fake_console)
#define	DT_NUM_INST_STATUS_OKAY(compatible)	1
#define	DT_PINCTRL_0(node, n)			node
#define	DT_CHILD(node, child)			child
#define	DT_PROP(node, property)			1000000

bool	device_is_ready(const struct device *device);

/* ---- the driver ---- */

#define	SYS_FOREVER_US	(-1)

enum uart_event_type {
	UART_TX_DONE,
	UART_TX_ABORTED,
	UART_RX_RDY,
	UART_RX_BUF_REQUEST,
	UART_RX_BUF_RELEASED,
	UART_RX_DISABLED,
	UART_RX_STOPPED,
};

struct uart_event {
	enum uart_event_type	type;
	union {
		struct {
			uint8_t	*buf;
			size_t	 offset;
			size_t	 len;
		} rx;
	} data;
};

typedef void	(*uart_callback_t)(const struct device *device,
		    struct uart_event *event, void *context);

int	uart_callback_set(const struct device *device, uart_callback_t callback,
	    void *context);
int	uart_rx_enable(const struct device *device, uint8_t *bytes, size_t room,
	    int32_t silence_us);
int	uart_rx_disable(const struct device *device);
int	uart_rx_buf_rsp(const struct device *device, uint8_t *bytes, size_t room);
int	uart_tx(const struct device *device, const uint8_t *bytes, size_t count,
	    int32_t timeout_us);

/* The interface that moves bytes from the handler. */
typedef void	(*uart_irq_callback_user_data_t)(const struct device *device,
		    void *context);

int	uart_irq_callback_user_data_set(const struct device *device,
	    uart_irq_callback_user_data_t callback, void *context);
void	uart_irq_tx_enable(const struct device *device);
void	uart_irq_tx_disable(const struct device *device);
int	uart_irq_tx_ready(const struct device *device);
int	uart_irq_update(const struct device *device);
int	uart_fifo_fill(const struct device *device, const uint8_t *bytes, int count);

#endif /* !SMLM_FAKE_UART_H */
