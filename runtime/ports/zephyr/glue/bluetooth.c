/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The radio driver over Zephyr's Bluetooth host: the driver's thread with its calls
 * of the host, each of which can wait for the controller and which no other thread
 * makes; the one that would wait for a phone, in the system's work queue; the table of
 * what a phone finds; and the functions that Zephyr calls for a phone, in threads of
 * its own that none of them keeps waiting.
 */

#include <errno.h>
#include <string.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/hci.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/kernel.h>

#include "bluetooth_port.h"
#include "smlm_zephyr.h"

/* The fields of a packet, each of two bytes at least. */
#define	FIELDS_MOST	(BT_GAP_ADV_MAX_ADV_DATA_LEN / 2)

static K_SEM_DEFINE(work, 0, 1);

static void
bluetooth_thread(void *a, void *b, void *c)
{
	ARG_UNUSED(a);
	ARG_UNUSED(b);
	ARG_UNUSED(c);
	smlm_zephyr_bluetooth_main();
}

/* Just above the engine's. */
#define	DRIVER_PRIORITY	(K_LOWEST_APPLICATION_THREAD_PRIO - 1)

static K_THREAD_STACK_DEFINE(stack, CONFIG_SMLMICRO_BLUETOOTH_STACK_BYTES);
static struct k_thread thread;

void
smlm_zephyr_bluetooth_start(void)
{
#ifdef SMLM_ZEPHYR_SEED_ENGINE_ENABLES
	/* Seeded fault: the engine thread waits for Zephyr's host. */
	(void)bt_enable(NULL);
#endif
	(void)k_thread_create(&thread, stack, K_THREAD_STACK_SIZEOF(stack),
	    bluetooth_thread, NULL, NULL, NULL,
	    DRIVER_PRIORITY, 0, K_FOREVER);
	(void)k_thread_name_set(&thread, SMLM_ZEPHYR_BLUETOOTH_THREAD);
	k_thread_start(&thread);
}

/*
 * The engine's thread, those in which Zephyr's host calls back and the driver's are
 * all threads of one core, so holding the scheduler keeps each from the others.
 */
void
smlm_bluetooth_lock(void)
{
	k_sched_lock();
}

void
smlm_bluetooth_unlock(void)
{
	k_sched_unlock();
}

void
smlm_bluetooth_wake(void)
{
	k_sem_give(&work);
}

void
smlm_bluetooth_ring(void)
{
	smlm_zephyr_doorbell_ring();
}

uint64_t
smlm_zephyr_uptime_ms(void)
{
	return ((uint64_t)k_uptime_get());
}

void
smlm_zephyr_bluetooth_wait(uint64_t until_ms)
{
	(void)k_sem_take(&work, until_ms == UINT64_MAX ? K_FOREVER :
	    K_TIMEOUT_ABS_MS((int64_t)until_ms));
}

/* Zephyr keeps an address with its last byte first. */
bool
smlm_zephyr_bluetooth_enable(uint8_t address_end[2])
{
	bt_addr_le_t address;
	size_t count = 1;

#ifdef CONFIG_BT_ESP32
	if (!smlm_zephyr_bluetooth_identity())
		return (false);
#endif
	if (bt_enable(NULL) != 0)
		return (false);
	bt_id_get(&address, &count);
	if (count == 0)
		return (false);
	address_end[0] = address.a.val[1];
	address_end[1] = address.a.val[0];
	return (true);
}

/* The fields of a packet, which Zephyr puts together again. */
static size_t
fields_of(const uint8_t *packet, uint32_t bytes, struct bt_data *fields)
{
	size_t count = 0;

	for (uint32_t at = 0; at < bytes; at += 1u + packet[at]) {
		fields[count].type = packet[at + 1];
		fields[count].data_len = packet[at] - 1;
		fields[count].data = &packet[at + 2];
		count++;
	}
	return (count);
}

/*
 * Without the identity option an advertisement to which nobody can connect goes out
 * under an address drawn anew at each start.
 */
#ifndef SMLM_ZEPHYR_SEED_DRAWN_ADDRESS
#define	OPTIONS	BT_LE_ADV_OPT_USE_IDENTITY
#else
#define	OPTIONS	0
#endif

/*
 * Zephyr itself tells whether the board advertises: a call for the data of one that
 * does not is refused with EAGAIN and with nothing changed, or with EINVAL where it has
 * sets of advertising, of which the board's is there only while it advertises.
 */
#ifdef CONFIG_BT_EXT_ADV
#define	IS_SILENT(error)	((error) == -EAGAIN || (error) == -EINVAL)
#else
#define	IS_SILENT(error)	((error) == -EAGAIN)
#endif

bool
smlm_zephyr_bluetooth_advertise(const smlm_zephyr_advertising_t *update)
{
	const struct bt_le_adv_param advertising = BT_LE_ADV_PARAM_INIT(
	    OPTIONS | (update->connectable ? BT_LE_ADV_OPT_CONN :
	    BT_LE_ADV_OPT_SCANNABLE), update->interval_least,
	    update->interval_most, NULL);
	struct bt_data packet[FIELDS_MOST], answer[FIELDS_MOST];
	size_t packet_fields = fields_of(update->advertisement,
	    update->advertisement_bytes, packet);
	size_t answer_fields = fields_of(update->scan_answer,
	    update->scan_answer_bytes, answer);
	int error;

#ifdef SMLM_ZEPHYR_SEED_HOLDS
	/* Seeded fault: every other thread is kept out while Zephyr waits. */
	k_sched_lock();
#endif
	error = bt_le_adv_update_data(packet, packet_fields, answer,
	    answer_fields);
	if (IS_SILENT(error))
		error = bt_le_adv_start(&advertising, packet, packet_fields,
		    answer, answer_fields);
	return (error == 0);
}

/* The name can be set only once the host has started, which gives it one. */
bool
smlm_zephyr_bluetooth_name(const uint8_t *name, uint32_t bytes)
{
	char text[CONFIG_BT_DEVICE_NAME_MAX + 1];

	if (bytes >= sizeof(text))
		return (false);
	memcpy(text, name, bytes);
	text[bytes] = '\0';
	return (bt_set_name(text) == 0);
}

/* ---- the table ---- */

/* An identifier as Zephyr has it, in the form that a phone is sent. */
union identifier {
	struct bt_uuid		form;
	struct bt_uuid_16	two_bytes;
	struct bt_uuid_128	all_bytes;
};

/* The rows of a characteristic, with that of a service it begins. */
#define	ROWS_MOST	5

/*
 * The rows of a characteristic with all that they point to.  Zephyr has each
 * characteristic as a service of its own, or as more rows behind those of one that has
 * begun: it numbers the rows of all in a row, and a service ends where the next begins.
 * Zephyr alone reads it from when it has taken it until it has given it back.
 */
struct characteristic {
	struct characteristic	*next;		/* of those that Zephyr has */
	struct bt_gatt_service	service;
	struct bt_gatt_attr	rows[ROWS_MOST];
	union identifier	service_identifier;	/* where it begins one */
	union identifier	identifier;
	struct bt_gatt_chrc	declaration;
	struct bt_gatt_ccc_managed_user_data subscription;
	const struct bt_gatt_attr *value;
	void			*itself;
	const uint8_t		*description;
	uint32_t		description_bytes;
};

/* The driver's header states the bytes, with none to spare. */
BUILD_ASSERT(sizeof(struct characteristic) == sizeof(smlm_zephyr_rows_t) &&
    __alignof__(struct characteristic) <= __alignof__(smlm_zephyr_rows_t),
    "the room for the rows of a characteristic");

/* What tells the rows in which a phone subscribes. */
static const struct bt_uuid_16 subscription_type =
    BT_UUID_INIT_16(BT_UUID_GATT_CCC_VAL);

/* Those that Zephyr has taken, the last one first. */
static struct characteristic *taken;

/* The phone that is connected, by a number that no link before it had, or 0. */
static struct {
	struct bt_conn	*connection;
	uint32_t	number;
	uint32_t	count;		/* of all links */
} link;

/* A phone's read of a value.  Zephyr's errors are Bluetooth's, negative. */
static ssize_t
read_value(struct bt_conn *connection, const struct bt_gatt_attr *row,
    void *bytes, uint16_t room, uint16_t offset)
{
	uint32_t count = 0;
	const struct characteristic *c = row->user_data;
	uint32_t error = smlm_zephyr_bluetooth_read(c->itself, offset, bytes, room,
	    &count);

	ARG_UNUSED(connection);
	return (error == 0 ? (ssize_t)count : BT_GATT_ERR((int)error));
}

static ssize_t
write_value(struct bt_conn *connection, const struct bt_gatt_attr *row,
    const void *bytes, uint16_t count, uint16_t offset, uint8_t flags)
{
	const uint8_t in_parts = BT_GATT_WRITE_FLAG_PREPARE |
	    BT_GATT_WRITE_FLAG_EXECUTE;
	const struct characteristic *c = row->user_data;
	uint32_t error;

	ARG_UNUSED(connection);
#ifdef SMLM_ZEPHYR_SEED_CALLBACK_WAITS
	/* Seeded fault: a phone's write waits for the engine's side. */
	(void)k_sem_take(&work, K_FOREVER);
#endif
#ifdef SMLM_ZEPHYR_SEED_FLAGS_UNREAD
	/* Seeded fault: every write is taken for one that asks, and whole. */
	flags = 0;
#endif
	error = smlm_zephyr_bluetooth_write(c->itself, offset, bytes, count,
	    (flags & BT_GATT_WRITE_FLAG_CMD) == 0,
	    (flags & in_parts) != 0);
	return (error == 0 ? (ssize_t)count : BT_GATT_ERR((int)error));
}

/* Zephyr's own function for a description takes a text that a zero byte ends. */
static ssize_t
read_description(struct bt_conn *connection, const struct bt_gatt_attr *row,
    void *bytes, uint16_t room, uint16_t offset)
{
	const struct characteristic *c = row->user_data;

	return (bt_gatt_attr_read(connection, row, bytes, room, offset,
	    c->description, (uint16_t)c->description_bytes));
}

/*
 * The one phone's wish to be told has changed, by its write or because it has left.
 * Zephyr does not say whose it is.
 */
static void
subscription_changed(const struct bt_gatt_attr *row, uint16_t wants)
{
	const struct characteristic *c = CONTAINER_OF(row->user_data,
	    struct characteristic, subscription);

	smlm_zephyr_bluetooth_listens(c->itself,
	    (wants & BT_GATT_CCC_NOTIFY) != 0 ? link.number : 0);
}

/* Zephyr keeps an identifier with its last byte first. */
static struct bt_uuid *
identify(union identifier *identifier, const uint8_t *bytes, bool is_short)
{
	if (is_short) {
		identifier->two_bytes = (struct bt_uuid_16){
			.uuid = { .type = BT_UUID_TYPE_16 },
			.val = (uint16_t)(bytes[2] << 8 | bytes[3]),
		};
		return (&identifier->form);
	}
	identifier->all_bytes.uuid.type = BT_UUID_TYPE_128;
	for (uint32_t i = 0; i < BT_UUID_SIZE_128; i++)
		identifier->all_bytes.val[i] = bytes[BT_UUID_SIZE_128 - 1 - i];
	return (&identifier->form);
}

/* Puts a row behind the others of the characteristic.  Zephyr numbers it. */
static const struct bt_gatt_attr *
add_row(struct characteristic *c, struct bt_gatt_attr row)
{
	struct bt_gatt_attr *added = &c->rows[c->service.attr_count++];

	*added = row;
	return (added);
}

bool
smlm_zephyr_bluetooth_add(smlm_zephyr_rows_t *room,
    const smlm_zephyr_characteristic_t *added)
{
	static const struct bt_uuid_16
	    service = BT_UUID_INIT_16(BT_UUID_GATT_PRIMARY_VAL),
	    declaration = BT_UUID_INIT_16(BT_UUID_GATT_CHRC_VAL),
	    description = BT_UUID_INIT_16(BT_UUID_GATT_CUD_VAL);
	struct characteristic *c = (struct characteristic *)room;

	memset(c, 0, sizeof(*c));
	c->service.attrs = c->rows;
	c->itself = added->itself;
	if (added->begins)
		(void)add_row(c, (struct bt_gatt_attr){
			.uuid = &service.uuid,
			.perm = BT_GATT_PERM_READ,
			.read = bt_gatt_attr_read_service,
			.user_data = identify(&c->service_identifier,
			    added->service, added->service_is_short),
		});
	c->declaration = (struct bt_gatt_chrc){
		.uuid = identify(&c->identifier, added->identifier,
		    added->identifier_is_short),
		.properties = (added->reads ? BT_GATT_CHRC_READ : 0) |
		    (added->writes ? BT_GATT_CHRC_WRITE : 0) |
		    (added->listens ? BT_GATT_CHRC_NOTIFY : 0),
	};
	(void)add_row(c, (struct bt_gatt_attr){
		.uuid = &declaration.uuid,
		.perm = BT_GATT_PERM_READ,
		.read = bt_gatt_attr_read_chrc,
		.user_data = &c->declaration,
	});
	c->value = add_row(c, (struct bt_gatt_attr){
		.uuid = c->declaration.uuid,
		.perm = (added->reads ? BT_GATT_PERM_READ : 0) |
		    (added->writes ? BT_GATT_PERM_WRITE : 0),
		.read = read_value,
		.write = write_value,
		.user_data = c,
	});
	if (added->listens) {
		c->subscription.cfg_changed = subscription_changed;
		(void)add_row(c, (struct bt_gatt_attr){
			.uuid = &subscription_type.uuid,
			.perm = BT_GATT_PERM_READ | BT_GATT_PERM_WRITE,
			.read = bt_gatt_attr_read_ccc,
			.write = bt_gatt_attr_write_ccc,
			.user_data = &c->subscription,
		});
	}
	c->description = added->description;
	c->description_bytes = added->description_bytes;
	(void)add_row(c, (struct bt_gatt_attr){
		.uuid = &description.uuid,
		.perm = BT_GATT_PERM_READ,
		.read = read_description,
		.user_data = c,
	});
	if (bt_gatt_service_register(&c->service) != 0)
		return (false);
	c->next = taken;
	taken = c;
	return (true);
}

#ifdef CONFIG_BT_LONG_WQ
/*
 * Behind the host's end one thread of Zephyr's still walks the rows, the queue in which
 * the digest of a table that has changed is made.  It waits for nothing within a walk,
 * and the driver's thread never runs beside it, so what is given back is walked no more.
 */
BUILD_ASSERT(CONFIG_BT_LONG_WQ_PRIO < DRIVER_PRIORITY,
    "the driver's thread is below every other one that reads the table");
#endif

/* What Zephyr has cannot be refused back. */
static void
take_table_back(void)
{
#ifdef SMLM_ZEPHYR_SEED_ROWS_LEFT
	/* Seeded fault: the last rows stay with Zephyr. */
	if (taken != NULL)
		taken = taken->next;
#endif
	while (taken != NULL) {
		struct characteristic *c = taken;

		taken = c->next;
		(void)bt_gatt_service_unregister(&c->service);
	}
}

/* ---- a phone's link ---- */

/* Bluetooth's unit of a link's timeout. */
enum { TIMEOUT_UNIT_US = 10000 };

/*
 * Whether a link is one that Bluetooth allows, which ends by itself soon after its
 * phone has gone.  The phone chooses the timeout, and how many turns the board may
 * sleep through, in which it misses nobody: the timeout is to be longer than twice
 * such a sleep.  Zephyr's controller takes any values at a connection, a timeout of 0
 * for none.
 */
static bool
is_allowed(const struct bt_conn *connection)
{
	struct bt_conn_info info;

	if (bt_conn_get_info(connection, &info) != 0)
		return (false);
#ifdef SMLM_ZEPHYR_SEED_EDGES_REFUSED
	/* Seeded fault: the least and the most are not allowed themselves. */
	if (info.le.timeout == BT_HCI_LE_SUPERVISION_TIMEOUT_MIN ||
	    info.le.timeout == BT_HCI_LE_SUPERVISION_TIMEOUT_MAX)
		return (false);
#endif
#ifdef SMLM_ZEPHYR_SEED_NO_TIMEOUT_TAKEN
	/* Seeded fault: a link needs no timeout. */
	if (info.le.timeout < BT_HCI_LE_SUPERVISION_TIMEOUT_MIN)
		return (true);
#endif
	if (info.le.timeout < BT_HCI_LE_SUPERVISION_TIMEOUT_MIN)
		return (false);
#ifndef SMLM_ZEPHYR_SEED_LONG_TIMEOUT_TAKEN
	/* Seeded fault: without this, any that is long enough will do. */
	if (info.le.timeout > BT_HCI_LE_SUPERVISION_TIMEOUT_MAX)
		return (false);
#endif
#ifndef SMLM_ZEPHYR_SEED_LONG_SLEEP_TAKEN
	/* Seeded fault: without this, the board may sleep past the timeout. */
	if (info.le.latency > BT_HCI_LE_PERIPHERAL_LATENCY_MAX ||
	    2 * (1u + info.le.latency) * info.le.interval_us >=
	    (uint32_t)info.le.timeout * TIMEOUT_UNIT_US)
		return (false);
#endif
	return (true);
}

static void
judge_link(const struct bt_conn *connection)
{
	if (!is_allowed(connection))
		smlm_zephyr_bluetooth_disallowed();
}

/*
 * The phone has changed what it chose.  Zephyr's own controller ends a link itself for
 * what Bluetooth does not allow here; this is for one that does not.
 */
static void
updated(struct bt_conn *connection, uint16_t interval, uint16_t latency,
    uint16_t timeout)
{
	ARG_UNUSED(interval);
	ARG_UNUSED(latency);
	ARG_UNUSED(timeout);
#ifndef SMLM_ZEPHYR_SEED_UPDATE_UNREAD
	judge_link(connection);
#else
	/* Seeded fault: only what it asked for as it came is read. */
	ARG_UNUSED(connection);
#endif
}

/*
 * Between its two calls the connection is Zephyr's to keep: who has the lock and
 * finds a link here can take a hold of it.  A phone that left before this call comes
 * with an error, and has the connection's storage for a while all the same.
 */
static void
connected(struct bt_conn *connection, uint8_t error)
{
#ifdef SMLM_ZEPHYR_SEED_GONE_UNSEEN
	/* Seeded fault: such a phone is passed over. */
	if (error != 0)
		return;
#endif
	if (error == 0) {
		smlm_bluetooth_lock();
		link.connection = connection;
		link.number = ++link.count;
		smlm_bluetooth_unlock();
	}
	smlm_zephyr_bluetooth_connected();
	if (error == 0)
		judge_link(connection);
}

/* Frees the slot that Zephyr has for a phone in a row in which it subscribes. */
static uint8_t
free_slot(const struct bt_gatt_attr *row, uint16_t handle, void *unused)
{
	struct bt_gatt_ccc_managed_user_data *subscription = row->user_data;

	ARG_UNUSED(handle);
	ARG_UNUSED(unused);
#ifndef SMLM_ZEPHYR_SEED_SLOT_KEPT
	/* Seeded fault: without this, a phone's slot can outlive its link. */
	memset(subscription->cfg, 0, sizeof(subscription->cfg));
#else
	ARG_UNUSED(subscription);
#endif
	return (BT_GATT_ITER_CONTINUE);
}

/*
 * Zephyr itself frees only the slots of a subscription that it has told of, and a
 * phone that wrote bits without a meaning would keep every later one from the others,
 * in the rows of Zephyr's own service too.
 */
static void
disconnected(struct bt_conn *connection, uint8_t reason)
{
	ARG_UNUSED(connection);
	ARG_UNUSED(reason);
	smlm_bluetooth_lock();
	link.number = 0;
	smlm_bluetooth_unlock();
	bt_gatt_foreach_attr_type(BT_ATT_FIRST_ATTRIBUTE_HANDLE,
	    BT_ATT_LAST_ATTRIBUTE_HANDLE, &subscription_type.uuid, NULL, 0,
	    free_slot, NULL);
#ifdef SMLM_ZEPHYR_SEED_FREE_TOO_EARLY
	/* Seeded fault: the storage is taken for free once the phone has left. */
	smlm_zephyr_bluetooth_free();
#endif
}

BT_CONN_CB_DEFINE(phone_callbacks) = {
	.connected = connected,
	.disconnected = disconnected,
	.recycled = smlm_zephyr_bluetooth_free,
	.le_param_updated = updated,
};

/* Zephyr's error for a phone that leaves depends on how far a call has come. */
static bool
is_connected(const struct bt_conn *connection)
{
	struct bt_conn_info info;

	return (bt_conn_get_info(connection, &info) == 0 &&
	    info.state == BT_CONN_STATE_CONNECTED);
}

/* A value goes out behind three bytes of the packet that says whose it is. */
enum { VALUE_HEADER = 3 };

/* The value that the driver's thread has the system's work queue hand to the host. */
static struct {
	struct bt_conn			*connection;
	const struct bt_gatt_attr	*value;
	const uint8_t			*bytes;
	uint16_t			 count;
	int				 error;
} telling;

/*
 * The host has one error for no buffer and for a value that is longer than the link's
 * packets, which a phone can have made shorter: that one no buffer helps.
 */
static void
notify(struct k_work *item)
{
	ARG_UNUSED(item);
	if (telling.count + VALUE_HEADER > bt_gatt_get_mtu(telling.connection))
		telling.error = -EMSGSIZE;
	else
		telling.error = bt_gatt_notify(telling.connection, telling.value,
		    telling.bytes, telling.count);
}

static K_WORK_DEFINE(tell_work, notify);

/*
 * In any other thread the host would wait for a buffer for as long as the phone keeps
 * them all, and nothing but the host's own end gets a buffer back from a phone that
 * takes nothing.  In this queue it answers at once.
 */
smlm_zephyr_told_t
smlm_zephyr_bluetooth_tell(uint32_t number, const smlm_zephyr_rows_t *rows,
    const uint8_t *bytes, uint32_t count)
{
	const struct characteristic *c = (const struct characteristic *)rows;
	struct bt_conn *connection = NULL;
	struct k_work_sync sync;
	smlm_zephyr_told_t told = SMLM_ZEPHYR_TOLD;
	int error;

	smlm_bluetooth_lock();
#ifdef SMLM_ZEPHYR_SEED_ANY_LINK
	/* Seeded fault: it goes to a link that has ended. */
	number = link.number;
#endif
	if (link.number == number)
		connection = bt_conn_ref(link.connection);
	smlm_bluetooth_unlock();
	if (connection == NULL)
		return (SMLM_ZEPHYR_TOLD);
	telling.connection = connection;
	telling.value = c->value;
	telling.bytes = bytes;
	telling.count = (uint16_t)count;
#ifndef SMLM_ZEPHYR_SEED_TELLS_BY_ITSELF
	(void)k_work_submit(&tell_work);
	(void)k_work_flush(&tell_work, &sync);
#else
	/* Seeded fault: the driver's thread calls the host, and waits in it. */
	ARG_UNUSED(sync);
	notify(&tell_work);
#endif
	error = telling.error;
	memset(&telling, 0, sizeof(telling));
	if (error != 0 && is_connected(connection) &&
	    bt_gatt_is_subscribed(connection, c->value, BT_GATT_CCC_NOTIFY))
		told = error == -ENOMEM ? SMLM_ZEPHYR_TOLD_LATER :
		    SMLM_ZEPHYR_TOLD_REFUSED;
	bt_conn_unref(connection);
	return (told);
}

#ifdef CONFIG_SMLMICRO_MESSAGES
/*
 * That listening has to end, apart from what else the thread is woken for.  What is told
 * before the pause begins makes it none, and what nobody paused for, the next one short.
 */
static K_SEM_DEFINE(hurry, 0, 1);

void
smlm_zephyr_bluetooth_pause(void)
{
	(void)k_sem_take(&hurry, K_MSEC(SMLM_ZEPHYR_BUFFER_PAUSE_MS));
}

void
smlm_zephyr_bluetooth_wake_now(void)
{
	smlm_bluetooth_wake();
	k_sem_give(&hurry);
}
#else
void
smlm_zephyr_bluetooth_pause(void)
{
	(void)k_sleep(K_MSEC(SMLM_ZEPHYR_BUFFER_PAUSE_MS));
}
#endif

#ifdef SMLM_ZEPHYR_SLOT_IN_RAM
uint32_t
smlm_zephyr_bluetooth_room(uint32_t number)
{
	uint32_t packet = 0;

	smlm_bluetooth_lock();
	if (number != 0 && link.number == number)
		packet = bt_gatt_get_mtu(link.connection);
	smlm_bluetooth_unlock();
	return (packet > VALUE_HEADER ? packet - VALUE_HEADER : 0);
}
#endif

static void
count_connection(struct bt_conn *connection, void *count)
{
	ARG_UNUSED(connection);
	(*(uint32_t *)count)++;
}

static void
do_nothing(struct k_work *last)
{
	ARG_UNUSED(last);
}

static K_WORK_DEFINE(last_work, do_nothing);

/*
 * With each event of the radio the controller sets a timer, which measures the start of
 * the board's crystal.  A reset calls the event off and leaves the timer running, and a
 * controller that is closed under it loses the timer.  Its checks for development then stop
 * the board; without them it can wait for that timer for good once it is opened again, and
 * send nothing.
 */
#define	TIMER_ENDS_MS	5
BUILD_ASSERT(DT_PROP_OR(DT_NODELABEL(hfxo), startup_time_us, 0) <
    TIMER_ENDS_MS * 1000, "the crystal starts more slowly");

/*
 * Leaves the controller nothing to do, and waits until its last timer has ended.  What
 * the host still sends on a phone's link, the controller refuses.
 */
static bool
bring_to_rest(void)
{
	if (bt_hci_cmd_send_sync(BT_HCI_OP_RESET, NULL, NULL) != 0)
		return (false);
	(void)k_sleep(K_MSEC(TIMER_ENDS_MS));
	return (true);
}

/*
 * The host's end returns before it has told of a phone's, which the system's work queue
 * does behind it.  The storage of the connection comes back last.  Its recycled is then
 * in that queue, called or not, so an item put behind it is done after the call.  A
 * host that was never started, or did not start, has nothing to end.
 */
bool
smlm_zephyr_bluetooth_disable(void)
{
	struct k_work_sync sync;
	uint32_t connections;
	int error;

#ifndef SMLM_ZEPHYR_SEED_CLOSES_AT_ONCE
	/* Seeded fault: without this, the last event's timer can still run. */
	if (bt_is_ready() && !bring_to_rest())
		return (false);
#else
	(void)bring_to_rest;
#endif
	error = bt_disable();
	if (error != 0 && error != -EALREADY)
		return (false);
	for (;;) {
		connections = 0;
		bt_conn_foreach(BT_CONN_TYPE_LE, count_connection, &connections);
		if (connections == 0)
			break;
		(void)k_sem_take(&work, K_FOREVER);
	}
#ifndef SMLM_ZEPHYR_SEED_RECYCLED_LATE
	/* Seeded fault: without this, the last callback can come behind the end. */
	(void)k_work_submit(&last_work);
#endif
	(void)k_work_flush(&last_work, &sync);
	take_table_back();
	return (true);
}
