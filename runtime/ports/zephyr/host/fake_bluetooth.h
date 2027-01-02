/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * As much of the interface of Zephyr's Bluetooth host as the radio driver calls,
 * for its test on a host.  The names and what they do are Zephyr's own, so that the
 * driver is compiled unchanged; nothing here is Zephyr's code.
 */

#ifndef SMLM_FAKE_BLUETOOTH_H
#define	SMLM_FAKE_BLUETOOTH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#include "fake_kernel.h"

#define	CONFIG_SMLMICRO_BLUETOOTH_STACK_BYTES	2048
#define	K_MSEC(t)		((k_timeout_t){				\
	((int64_t)(t) * CONFIG_SYS_CLOCK_TICKS_PER_SEC + 999) / 1000 })
void	k_sleep(k_timeout_t time);

#define	CONFIG_BT_LONG_WQ			1
#define	CONFIG_BT_LONG_WQ_PRIO			10
#define	BUILD_ASSERT(condition, text)	static_assert(condition, text)
#define	BT_GAP_ADV_MAX_ADV_DATA_LEN		31
#define	CONFIG_BT_DEVICE_NAME_MAX		29

/* An address, its last byte first. */
typedef struct {
	uint8_t	val[6];
} bt_addr_t;

typedef struct {
	uint8_t		type;
	bt_addr_t	a;
} bt_addr_le_t;

/* The host's own address, of a kind that a board draws for itself: its top bits say so. */
#define	BT_ADDR_SIZE		6
#define	BT_ADDR_LE_RANDOM	1
#define	BT_ID_DEFAULT		0
#define	BT_ADDR_SET_STATIC(address)	((address)->val[5] |= 0xC0)
int	bt_id_create(bt_addr_le_t *address, uint8_t *key);

/* A field of a packet. */
struct bt_data {
	uint8_t		 type;
	uint8_t		 data_len;
	const uint8_t	*data;
};

enum {
	BT_LE_ADV_OPT_CONN = 1 << 0 | 1 << 1,
	BT_LE_ADV_OPT_USE_IDENTITY = 1 << 2,
	BT_LE_ADV_OPT_SCANNABLE = 1 << 9,
};

struct bt_le_adv_param {
	uint32_t		 options;
	uint32_t		 interval_min;
	uint32_t		 interval_max;
	const bt_addr_le_t	*peer;
};

#define	BT_LE_ADV_PARAM_INIT(what, least, most, whom)			\
	{ .options = (what), .interval_min = (least),			\
	    .interval_max = (most), .peer = (whom) }

typedef void	(*bt_ready_cb_t)(int error);

/* The board's crystal, as its devicetree has it, takes so many microseconds to start. */
#define	DT_NODELABEL(label)			label
#define	DT_PROP_OR(node, property, otherwise)	1650

/* Each but bt_id_get and bt_is_ready waits for the controller. */
int	bt_enable(bt_ready_cb_t ready);
int	bt_disable(void);
bool	bt_is_ready(void);
#define	BT_HCI_OP_RESET	0x0C03
struct net_buf;
int	bt_hci_cmd_send_sync(uint16_t opcode, struct net_buf *buf,
	    struct net_buf **rsp);
void	bt_id_get(bt_addr_le_t *addresses, size_t *count);
int	bt_le_adv_start(const struct bt_le_adv_param *param,
	    const struct bt_data *ad, size_t ad_len, const struct bt_data *sd,
	    size_t sd_len);
int	bt_le_adv_update_data(const struct bt_data *ad, size_t ad_len,
	    const struct bt_data *sd, size_t sd_len);

/* The name's bytes, which a zero byte ends, are copied. */
int	bt_set_name(const char *name);

/* ---- identifiers, each by a pointer to its form ---- */

#define	BT_UUID_SIZE_128	16

enum { BT_UUID_TYPE_16, BT_UUID_TYPE_32, BT_UUID_TYPE_128 };

struct bt_uuid {
	uint8_t	type;
};

struct bt_uuid_16 {
	struct bt_uuid	uuid;
	uint16_t	val;
};

/* The last byte first. */
struct bt_uuid_128 {
	struct bt_uuid	uuid;
	uint8_t		val[BT_UUID_SIZE_128];
};

#define	BT_UUID_INIT_16(value)	\
	{ .uuid = { BT_UUID_TYPE_16 }, .val = (value) }

#define	BT_UUID_GATT_PRIMARY_VAL	0x2800
#define	BT_UUID_GATT_CHRC_VAL		0x2803
#define	BT_UUID_GATT_CUD_VAL		0x2901
#define	BT_UUID_GATT_CCC_VAL		0x2902

/* ---- a connection, whose storage is free once nobody holds it ---- */

struct bt_conn;

struct bt_conn	*bt_conn_ref(struct bt_conn *conn);
void		bt_conn_unref(struct bt_conn *conn);

enum bt_conn_state {
	BT_CONN_STATE_DISCONNECTED,
	BT_CONN_STATE_CONNECTED
};

/* The interval in microseconds, the timeout in hundredths of a second. */
struct bt_conn_le_info {
	uint32_t	interval_us;
	uint16_t	latency;
	uint16_t	timeout;
};

struct bt_conn_info {
	enum bt_conn_state	state;
	struct bt_conn_le_info	le;
};

#define	BT_HCI_LE_PERIPHERAL_LATENCY_MAX	499
#define	BT_HCI_LE_SUPERVISION_TIMEOUT_MIN	0x000A
#define	BT_HCI_LE_SUPERVISION_TIMEOUT_MAX	0x0C80

enum bt_conn_type { BT_CONN_TYPE_LE = 1 };

/* Holds each connection whose storage is out while func has it. */
void		bt_conn_foreach(enum bt_conn_type type,
		    void (*func)(struct bt_conn *conn, void *data), void *data);
int		bt_conn_get_info(const struct bt_conn *conn,
		    struct bt_conn_info *info);

struct bt_conn_cb {
	void	(*connected)(struct bt_conn *conn, uint8_t err);
	void	(*disconnected)(struct bt_conn *conn, uint8_t reason);
	void	(*recycled)(void);
	void	(*le_param_updated)(struct bt_conn *conn, uint16_t interval,
		    uint16_t latency, uint16_t timeout);
};

/* The driver's, which the test calls. */
extern const struct bt_conn_cb	bt_conn_cb_phone_callbacks;
#define	BT_CONN_CB_DEFINE(name)	const struct bt_conn_cb bt_conn_cb_##name

/* ---- the table: a phone's requests reach the functions of its rows ---- */

#define	BT_GATT_ERR(error)	(-(error))

enum {
	BT_GATT_PERM_READ = 1 << 0,
	BT_GATT_PERM_WRITE = 1 << 1
};
enum {
	BT_GATT_CHRC_READ = 0x02,
	BT_GATT_CHRC_WRITE = 0x08,
	BT_GATT_CHRC_NOTIFY = 0x10
};
enum {
	BT_GATT_WRITE_FLAG_PREPARE = 1 << 0,
	BT_GATT_WRITE_FLAG_CMD = 1 << 1,
	BT_GATT_WRITE_FLAG_EXECUTE = 1 << 2
};
#define	BT_GATT_CCC_NOTIFY	0x0001

struct bt_gatt_attr {
	const struct bt_uuid	*uuid;
	ssize_t			(*read)(struct bt_conn *conn,
				    const struct bt_gatt_attr *attr, void *buf,
				    uint16_t len, uint16_t offset);
	ssize_t			(*write)(struct bt_conn *conn,
				    const struct bt_gatt_attr *attr,
				    const void *buf, uint16_t len,
				    uint16_t offset, uint8_t flags);
	void			*user_data;
	uint16_t		 handle;	/* 0 until it is registered */
	uint16_t		 perm;
};

struct bt_gatt_service {
	struct bt_gatt_attr	*attrs;
	size_t			 attr_count;
	void			*node;		/* the host's own */
};

struct bt_gatt_chrc {
	const struct bt_uuid	*uuid;
	uint16_t		 value_handle;	/* 0 for that of the next row */
	uint8_t			 properties;
};

/*
 * What phones wrote into the row: a slot for each that the host has room for, free
 * while its address is all zeros; and what the driver was told last.
 */
#define	BT_GATT_CCC_MAX	1

struct bt_gatt_ccc_cfg {
	uint8_t		id;
	bt_addr_le_t	peer;
	uint16_t	value;
};

struct bt_gatt_ccc_managed_user_data {
	struct bt_gatt_ccc_cfg cfg[BT_GATT_CCC_MAX];
	uint16_t	value;
	void		(*cfg_changed)(const struct bt_gatt_attr *attr,
			    uint16_t value);
	void		(*cfg_write)(void);	/* which the driver leaves out */
	void		(*cfg_match)(void);
};

int	bt_gatt_service_register(struct bt_gatt_service *svc);
int	bt_gatt_service_unregister(struct bt_gatt_service *svc);

/* Whether the phone wishes to be told of the value that has this row. */
bool	bt_gatt_is_subscribed(struct bt_conn *conn,
	    const struct bt_gatt_attr *attr, uint16_t wish);

/* Hands over each row of a type, the host's own among them. */
#define	BT_ATT_FIRST_ATTRIBUTE_HANDLE	0x0001
#define	BT_ATT_LAST_ATTRIBUTE_HANDLE	0xFFFF
enum { BT_GATT_ITER_STOP, BT_GATT_ITER_CONTINUE };

typedef uint8_t	bt_gatt_attr_func_t(const struct bt_gatt_attr *attr,
		    uint16_t handle, void *user_data);
void	bt_gatt_foreach_attr_type(uint16_t start_handle, uint16_t end_handle,
	    const struct bt_uuid *uuid, const void *attr_data,
	    uint16_t num_matches, bt_gatt_attr_func_t *func, void *user_data);

/* The longest packet that a link takes, with the three bytes ahead of a value. */
uint16_t	bt_gatt_get_mtu(struct bt_conn *conn);

int	bt_gatt_notify(struct bt_conn *conn, const struct bt_gatt_attr *attr,
	    const void *data, uint16_t len);
ssize_t	bt_gatt_attr_read(struct bt_conn *conn, const struct bt_gatt_attr *attr,
	    void *buf, uint16_t buf_len, uint16_t offset, const void *value,
	    uint16_t value_len);
ssize_t	bt_gatt_attr_read_service(struct bt_conn *conn,
	    const struct bt_gatt_attr *attr, void *buf, uint16_t len,
	    uint16_t offset);
ssize_t	bt_gatt_attr_read_chrc(struct bt_conn *conn,
	    const struct bt_gatt_attr *attr, void *buf, uint16_t len,
	    uint16_t offset);
ssize_t	bt_gatt_attr_read_ccc(struct bt_conn *conn,
	    const struct bt_gatt_attr *attr, void *buf, uint16_t len,
	    uint16_t offset);
ssize_t	bt_gatt_attr_write_ccc(struct bt_conn *conn,
	    const struct bt_gatt_attr *attr, const void *buf, uint16_t len,
	    uint16_t offset, uint8_t flags);

#endif /* SMLM_FAKE_BLUETOOTH_H */

