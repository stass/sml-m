/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * As much of a USB stack, of its class for a serial device and of the kernel as
 * the USB console calls, for its test on a host, which has the functions.  The
 * names are Zephyr's own, so that the console is compiled unchanged; nothing here
 * is Zephyr's code.
 */

#ifndef SMLM_FAKE_USB_H
#define	SMLM_FAKE_USB_H

#include <stdbool.h>
#include <stdint.h>

#include "fake_kernel.h"

#define	BUILD_ASSERT(condition, text)	static_assert(condition, text)
#define	IS_POWER_OF_TWO(n)		((n) != 0 && ((n) & ((n) - 1)) == 0)
#define	MIN(a, b)			((a) < (b) ? (a) : (b))

#define	CONFIG_BOARD			"board"
#define	CONFIG_SMLMICRO_USB_VENDOR	0x2FE3
#define	CONFIG_SMLMICRO_USB_PRODUCT	0x0004

/* ---- the kernel ---- */

struct k_spinlock {
	bool	held;
};

typedef struct {
	int	key;
} k_spinlock_key_t;

k_spinlock_key_t	k_spin_lock(struct k_spinlock *lock);
void	k_spin_unlock(struct k_spinlock *lock, k_spinlock_key_t key);

struct k_work {
	void	(*handler)(struct k_work *work);
};

#define	K_WORK_DEFINE(name, function)	\
	struct k_work name = { .handler = (function) }
int	k_work_submit(struct k_work *work);

struct k_work_delayable {
	struct k_work	work;
	int		ms;	/* until it is due, while it waits */
	bool		waits;
};

#define	K_WORK_DELAYABLE_DEFINE(name, function)	\
	struct k_work_delayable name = { .work = { .handler = (function) } }
#define	K_MSEC(ms)		(ms)
int	k_work_schedule(struct k_work_delayable *work, int ms);

extern const struct device	smlm_fake_console;
#define	DT_NODELABEL(label)	label
#define	DEVICE_DT_GET(node)	(&smlm_fake_console)
#define	DT_NUM_INST_STATUS_OKAY(compatible)	1
bool	device_is_ready(const struct device *device);

/* ---- the class, as a serial line ---- */

#define	UART_LINE_CTRL_BAUD_RATE	1
#define	UART_LINE_CTRL_DTR	4

typedef void	(*uart_irq_callback_user_data_t)(const struct device *device,
		    void *context);
int	uart_irq_callback_user_data_set(const struct device *device,
	    uart_irq_callback_user_data_t callback, void *context);
void	uart_irq_rx_enable(const struct device *device);
void	uart_irq_tx_enable(const struct device *device);
void	uart_irq_tx_disable(const struct device *device);
void	uart_irq_update(const struct device *device);
int	uart_irq_is_pending(const struct device *device);
int	uart_irq_rx_ready(const struct device *device);
int	uart_irq_tx_ready(const struct device *device);
int	uart_fifo_read(const struct device *device, uint8_t *bytes, int room);
int	uart_fifo_fill(const struct device *device, const uint8_t *bytes,
	    int count);
void	uart_poll_out(const struct device *device, unsigned char byte);
int	uart_line_ctrl_get(const struct device *device, uint32_t what,
	    uint32_t *value);

/* ---- the device ---- */

struct usbd_context {
	int	number;
};

struct usbd_part {
	const struct usbd_part	*named;
};

enum usbd_msg_type {
	USBD_MSG_VBUS_READY,
	USBD_MSG_VBUS_REMOVED,
	USBD_MSG_RESUME,
	USBD_MSG_SUSPEND,
	USBD_MSG_RESET,
	USBD_MSG_CDC_ACM_LINE_CODING,
	USBD_MSG_CDC_ACM_CONTROL_LINE_STATE,
};

struct usbd_msg {
	enum usbd_msg_type	type;
};

#define	USBD_SPEED_FS			0
#define	USB_BCC_MISCELLANEOUS		0xEF
#define	USBD_DEVICE_DEFINE(name, device, vendor, product)	\
	static struct usbd_context name = { (vendor) ^ (product) }
#define	USBD_DESC_LANG_DEFINE(name)		static struct usbd_part name
#define	USBD_DESC_MANUFACTURER_DEFINE(name, text)	\
	static struct usbd_part name
#define	USBD_DESC_PRODUCT_DEFINE(name, text)	static struct usbd_part name
#define	USBD_DESC_CONFIG_DEFINE(name, text)	static struct usbd_part name
#define	USBD_CONFIGURATION_DEFINE(name, attributes, power, description)	\
	static struct usbd_part name = { .named = (description) }

typedef void	(*usbd_msg_cb_t)(struct usbd_context *usb,
		    const struct usbd_msg *message);
int	usbd_add_descriptor(struct usbd_context *usb, struct usbd_part *part);
int	usbd_add_configuration(struct usbd_context *usb, int speed,
	    struct usbd_part *part);
int	usbd_register_class(struct usbd_context *usb, const char *name,
	    int speed, int configuration);
int	usbd_device_set_code_triple(struct usbd_context *usb, int speed,
	    int class, int subclass, int protocol);
int	usbd_msg_register_cb(struct usbd_context *usb, usbd_msg_cb_t callback);
int	usbd_init(struct usbd_context *usb);
int	usbd_enable(struct usbd_context *usb);
int	usbd_disable(struct usbd_context *usb);
bool	usbd_can_detect_vbus(struct usbd_context *usb);
bool	usbd_is_suspended(struct usbd_context *usb);

#endif /* !SMLM_FAKE_USB_H */
