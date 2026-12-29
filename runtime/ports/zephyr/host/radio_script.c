/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* The radio driver on a host: radio_script.h. */

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "radio_script.h"
#include "smlm_zephyr.h"

/* The case that runs, for the message of a failed check. */
static const char *running;

void
check(bool condition, const char *text, int line)
{
	if (condition)
		return;
	fprintf(stderr, "FAIL %s: line %d: %s\n", running, line, text);
	_exit(1);
}

/* ---- the two threads ---- */

driver_t driver = {
	.mutex = PTHREAD_MUTEX_INITIALIZER,
	.changed = PTHREAD_COND_INITIALIZER,
};

/* Zephyr's own threads run, and interrupt either. */
static bool in_zephyr;

static bool
on_driver_thread(void)
{
	return (driver.started && !driver.ended &&
	    pthread_equal(pthread_self(), driver.thread));
}

/* The engine's thread runs until it hands the turn back. */
static void
let_engine_run(void)
{
	driver.runs = false;
	pthread_cond_broadcast(&driver.changed);
	while (!driver.runs)
		pthread_cond_wait(&driver.changed, &driver.mutex);
}

void
let_driver_run(void)
{
	if (!driver.started || driver.ended)
		return;
	driver.runs = true;
	pthread_cond_broadcast(&driver.changed);
	while (driver.runs)
		pthread_cond_wait(&driver.changed, &driver.mutex);
}

/* Ends what Zephyr's threads did, behind which the driver's may have work. */
static void
leave_zephyr(void)
{
	in_zephyr = false;
	if (!on_driver_thread() && driver.sleeps && driver.work->count > 0)
		let_driver_run();
}

/* ---- the kernel ---- */

int64_t ticks;
static uint32_t scheduler_held;
meanwhile_t meanwhile;
uint32_t rings;

static void *
run_thread(void *argument)
{
	const struct k_thread *thread = argument;

	pthread_mutex_lock(&driver.mutex);
	while (!driver.runs)
		pthread_cond_wait(&driver.changed, &driver.mutex);
	thread->entry(NULL, NULL, NULL);
	driver.ended = true;
	driver.runs = false;
	pthread_cond_broadcast(&driver.changed);
	pthread_mutex_unlock(&driver.mutex);
	return (NULL);
}

/* Above the engine's thread and below each of Zephyr's, and one at a time. */
k_tid_t
k_thread_create(struct k_thread *thread, k_thread_stack_t *stack, size_t bytes,
    k_thread_entry_t *entry, void *a, void *b, void *c, int priority,
    uint32_t options, k_timeout_t delay)
{
	CHECK(!on_driver_thread() && (!driver.started || driver.ended));
	CHECK(priority == K_LOWEST_APPLICATION_THREAD_PRIO - 1);
	CHECK(stack != NULL && bytes == CONFIG_SMLMICRO_BLUETOOTH_STACK_BYTES);
	CHECK(a == NULL && b == NULL && c == NULL && options == 0 &&
	    delay.ticks == -1);
	if (driver.started)
		CHECK(pthread_join(driver.thread, NULL) == 0);
	*thread = (struct k_thread){ .entry = entry, .priority = priority };
	return (thread);
}

int
k_thread_name_set(k_tid_t thread, const char *name)
{
	CHECK(thread->entry != NULL && name[0] != '\0');
	return (0);
}

void
k_thread_start(k_tid_t thread)
{
	driver.ended = driver.sleeps = false;
	CHECK(pthread_create(&driver.thread, NULL, run_thread, thread) == 0);
	driver.started = true;
	let_driver_run();
}

void
k_sched_lock(void)
{
	scheduler_held++;
}

void
k_sched_unlock(void)
{
	CHECK(scheduler_held > 0);
	scheduler_held--;
	if (scheduler_held == 0 && on_driver_thread() && !in_zephyr &&
	    meanwhile.n > 0 && --meanwhile.n == 0)
		meanwhile.act();
}

void
k_sem_give(struct k_sem *sem)
{
	if (sem->count < sem->limit)
		sem->count++;
	CHECK(scheduler_held == 0);
	if (!on_driver_thread() && !in_zephyr && driver.sleeps)
		let_driver_run();
}

int
k_sem_take(struct k_sem *sem, k_timeout_t timeout)
{
	check(!in_zephyr, "a callback that waits", __LINE__);
	CHECK(on_driver_thread() && scheduler_held == 0);
	driver.work = sem;
	driver.wakes_at = timeout.ticks == -1 ? -1 : -2 - timeout.ticks;
	driver.sleeps = true;
	while (sem->count == 0 &&
	    (driver.wakes_at == -1 || ticks < driver.wakes_at))
		let_engine_run();
	driver.sleeps = false;
	if (sem->count == 0)
		return (-EAGAIN);
	sem->count--;
	return (0);
}

int64_t
k_uptime_get(void)
{
	return (ticks * 1000 / CONFIG_SYS_CLOCK_TICKS_PER_SEC);
}

void
pass(int64_t count)
{
	ticks += count;
	let_driver_run();
}

void
smlm_zephyr_doorbell_ring(void)
{
	CHECK(scheduler_held == 0);
	rings++;
}

/* ---- Zephyr's Bluetooth host ---- */

/* More calls than any case makes. */
enum { CALLS_MOST = 100 };

zephyr_t zephyr;

/* The address 'C5:91:07:4E:3F:2A' as Zephyr keeps it. */
static const bt_addr_le_t address = {
	.type = 1,
	.a = { .val = { 0x2A, 0x3F, 0x4E, 0x07, 0x91, 0xC5 } },
};

/* The one that the firmware has room for: whoever holds it keeps the storage. */
struct bt_conn {
	uint32_t	holds;
	uint32_t	phone;		/* its number */
	bool		connected;
	struct bt_conn_le_info chosen;
};
static struct bt_conn connection;
struct bt_conn_le_info chosen = { .interval_us = 30000, .timeout = 72 };

static void	end_link(void);

static void
call_that_waits(void)
{
	check(on_driver_thread() && !in_zephyr,
	    "Zephyr's host called by the engine's thread", __LINE__);
	check(scheduler_held == 0, "a wait with the scheduler held", __LINE__);
	check(++zephyr.calls <= CALLS_MOST, "calls without an end", __LINE__);
}

int
bt_enable(bt_ready_cb_t ready)
{
	call_that_waits();
	CHECK(ready == NULL && !zephyr.ready);
	if (zephyr.enable_error != 0)
		return (zephyr.enable_error);
	zephyr.ready = true;
	return (0);
}

bool
bt_is_ready(void)
{
	return (zephyr.ready);
}

/*
 * The controller has begun an event just before it is told to stop, unless it had
 * nothing to do any more: the event is called off, and its timer runs on.
 */
static void
reset_controller(void)
{
	if (!zephyr.at_rest)
		zephyr.timer_ends = ticks +
		    (int64_t)DT_PROP_OR(DT_NODELABEL(hfxo), startup_time_us, 0) *
		    CONFIG_SYS_CLOCK_TICKS_PER_SEC / 1000000 + 1;
	zephyr.at_rest = true;
}

int
bt_hci_cmd_send_sync(uint16_t opcode, struct net_buf *buf, struct net_buf **rsp)
{
	call_that_waits();
	CHECK(opcode == BT_HCI_OP_RESET && buf == NULL && rsp == NULL);
	CHECK(zephyr.ready);
	if (zephyr.refuses_reset > 0) {
		zephyr.refuses_reset--;
		return (-EIO);
	}
	reset_controller();
	return (0);
}

/*
 * The advertising ends, and a link, of which Zephyr's threads tell behind this call or,
 * where the test has them keep the storage, later.
 */
int
bt_disable(void)
{
	call_that_waits();
	if (!zephyr.ready)
		return (-EALREADY);
	if (zephyr.refuses_end > 0) {
		zephyr.refuses_end--;
		return (-EIO);
	}
	reset_controller();
	check(ticks >= zephyr.timer_ends, "a controller closed with its timer running",
	    __LINE__);
	zephyr.ready = false;
	in_zephyr = true;
	if (zephyr.advertises &&
	    (zephyr.param.options & BT_LE_ADV_OPT_CONN) != 0)
		bt_conn_unref(&connection);
	zephyr.advertises = false;
	if (connection.connected)
		end_link();
	in_zephyr = false;
	return (0);
}

void
bt_conn_foreach(enum bt_conn_type type,
    void (*func)(struct bt_conn *conn, void *data), void *data)
{
	CHECK(type == BT_CONN_TYPE_LE);
	if (connection.holds == 0)
		return;
	func(bt_conn_ref(&connection), data);
	bt_conn_unref(&connection);
}

void
bt_id_get(bt_addr_le_t *addresses, size_t *count)
{
	CHECK(zephyr.ready && *count >= 1);
	addresses[0] = address;
	*count = 1;
}

/* The host gives itself a name as it starts, so one set before is lost. */
int
bt_set_name(const char *name)
{
	CHECK(zephyr.ready && !zephyr.advertises);
	if (zephyr.refuses_name || strlen(name) >= sizeof(zephyr.name))
		return (-ENOMEM);
	memcpy(zephyr.name, name, strlen(name) + 1);
	return (0);
}

struct bt_conn *
bt_conn_ref(struct bt_conn *conn)
{
	check(conn == &connection && conn->holds > 0,
	    "a hold of a connection that is gone", __LINE__);
	conn->holds++;
	return (conn);
}

/* What the last hold gives back is told in a thread of Zephyr's. */
static void
tell_recycled(void)
{
	const bool within = in_zephyr;

	in_zephyr = true;
	bt_conn_cb_phone_callbacks.recycled();
	in_zephyr = within;
}

/* The work queue, where the call for a connection's storage may wait before an item. */
static struct k_work *submitted;
static bool in_queue;

int
k_work_submit(struct k_work *work)
{
	submitted = work;
	return (1);
}

bool
k_work_flush(struct k_work *work, struct k_work_sync *sync)
{
	const bool waits = submitted == work;

	(void)sync;
	check(!in_zephyr, "a callback that waits", __LINE__);
	CHECK(on_driver_thread() && scheduler_held == 0);
	if (!waits)
		return (false);
	if (zephyr.recycled_waits) {
		zephyr.recycled_waits = false;
		tell_recycled();
	}
	submitted = NULL;
	in_queue = true;
	work->handler(work);
	in_queue = false;
	return (true);
}

void
bt_conn_unref(struct bt_conn *conn)
{
	CHECK(conn == &connection && conn->holds > 0);
	if (--conn->holds > 0)
		return;
	if (zephyr.recycles_late)
		zephyr.recycled_waits = true;
	else
		tell_recycled();
}

/* One step, before which the fake can hold the caller, and which it can refuse. */
static bool
take_step(uint32_t step)
{
	if (zephyr.holds > 0 && --zephyr.holds == 0) {
		zephyr.held = true;
		let_engine_run();
		zephyr.held = false;
	}
	return (zephyr.refuses != step);
}

static smlm_advertisement_packet_t
joined(const struct bt_data *fields, size_t count)
{
	smlm_advertisement_packet_t packet = { 0 };

	for (size_t i = 0; i < count; i++) {
		const struct bt_data *field = &fields[i];

		check(packet.count + 2 + field->data_len <= sizeof(packet.bytes),
		    "a field that does not fit", __LINE__);
		packet.bytes[packet.count++] = (uint8_t)(field->data_len + 1);
		packet.bytes[packet.count++] = field->type;
		if (field->data_len > 0)
			memcpy(&packet.bytes[packet.count], field->data,
			    field->data_len);
		packet.count += field->data_len;
	}
	return (packet);
}

static int
set_packets(const struct bt_data *ad, size_t ad_len, const struct bt_data *sd,
    size_t sd_len)
{
	if (!take_step(ADVERTISEMENT))
		return (-EIO);
	zephyr.air.advertisement = joined(ad, ad_len);
	if (!take_step(SCAN_ANSWER))
		return (-EIO);
	zephyr.air.scan_answer = joined(sd, sd_len);
	return (0);
}

/* One that can be connected to takes the connection's storage beforehand. */
int
bt_le_adv_start(const struct bt_le_adv_param *param, const struct bt_data *ad,
    size_t ad_len, const struct bt_data *sd, size_t sd_len)
{
	const bool connectable = (param->options & BT_LE_ADV_OPT_CONN) != 0;
	int error;

	call_that_waits();
	CHECK(zephyr.ready && !zephyr.advertises);
	zephyr.starts++;
	if (!take_step(PARAMETERS))
		return (-EIO);
	zephyr.param = *param;
	error = set_packets(ad, ad_len, sd, sd_len);
	if (error != 0)
		return (error);
	if (connectable) {
		if (connection.holds > 0)
			return (-ENOMEM);
		connection.holds = 1;
	}
	if (!take_step(ENABLE)) {
		if (connectable)
			bt_conn_unref(&connection);
		return (-EIO);
	}
	zephyr.advertises = true;
	zephyr.at_rest = false;
	return (0);
}

int
bt_le_adv_update_data(const struct bt_data *ad, size_t ad_len,
    const struct bt_data *sd, size_t sd_len)
{
	call_that_waits();
	if (!zephyr.advertises)
		return (-EAGAIN);
	zephyr.updates++;
	return (set_packets(ad, ad_len, sd, sd_len));
}

/* ---- its table ---- */

/* A row's functions are called for what its permissions and its form admit. */
int
bt_gatt_service_register(struct bt_gatt_service *svc)
{
	call_that_waits();
	check(!zephyr.ready, "a table behind the host's start", __LINE__);
	CHECK(svc->attr_count > 0);
	if (zephyr.refuses_service > 0 && --zephyr.refuses_service == 0)
		return (-ENOMEM);
	for (size_t i = 0; i < svc->attr_count; i++) {
		struct bt_gatt_attr *row = &svc->attrs[i];

		CHECK(row->handle == 0 && zephyr.row_count < ROWS_MOST);
		/* A service begins with its first rows, and more may follow alone. */
		if (short_identifier(row->uuid) == BT_UUID_GATT_PRIMARY_VAL) {
			CHECK(i == 0);
			zephyr.services++;
		}
		CHECK(zephyr.services > 0);
		row->handle = (uint16_t)(20 + zephyr.row_count);
		zephyr.rows[zephyr.row_count++] = row;
	}
	return (0);
}

/* Only once no phone's request can be on its way to a row. */
int
bt_gatt_service_unregister(struct bt_gatt_service *svc)
{
	uint32_t at = 0;

	call_that_waits();
	check(!zephyr.ready && connection.holds == 0,
	    "a table taken from under a phone", __LINE__);
	while (at < zephyr.row_count && zephyr.rows[at] != svc->attrs)
		at++;
	CHECK(at + svc->attr_count <= zephyr.row_count);
	if (short_identifier(svc->attrs[0].uuid) == BT_UUID_GATT_PRIMARY_VAL)
		zephyr.services--;
	zephyr.row_count -= (uint32_t)svc->attr_count;
	memmove(&zephyr.rows[at], &zephyr.rows[at + svc->attr_count],
	    (zephyr.row_count - at) * sizeof(zephyr.rows[0]));
	return (0);
}

ssize_t
bt_gatt_attr_read(struct bt_conn *conn, const struct bt_gatt_attr *attr, void *buf,
    uint16_t buf_len, uint16_t offset, const void *value, uint16_t value_len)
{
	uint16_t count;

	(void)conn;
	(void)attr;
	if (offset > value_len)
		return (BT_GATT_ERR(0x07));
	count = value_len - offset < buf_len ? value_len - offset : buf_len;
	if (count > 0)
		memcpy(buf, (const uint8_t *)value + offset, count);
	return (count);
}

/* An identifier as it goes out. */
static uint16_t
put_identifier(uint8_t *to, const struct bt_uuid *uuid)
{
	if (uuid->type == BT_UUID_TYPE_16) {
		const uint32_t number = short_identifier(uuid);

		to[0] = (uint8_t)number;
		to[1] = (uint8_t)(number >> 8);
		return (2);
	}
	CHECK(uuid->type == BT_UUID_TYPE_128);
	memcpy(to, ((const struct bt_uuid_128 *)uuid)->val, BT_UUID_SIZE_128);
	return (BT_UUID_SIZE_128);
}

ssize_t
bt_gatt_attr_read_service(struct bt_conn *conn, const struct bt_gatt_attr *attr,
    void *buf, uint16_t len, uint16_t offset)
{
	uint8_t bytes[BT_UUID_SIZE_128];

	return (bt_gatt_attr_read(conn, attr, buf, len, offset, bytes,
	    put_identifier(bytes, attr->user_data)));
}

ssize_t
bt_gatt_attr_read_chrc(struct bt_conn *conn, const struct bt_gatt_attr *attr,
    void *buf, uint16_t len, uint16_t offset)
{
	const struct bt_gatt_chrc *declared = attr->user_data;
	const uint32_t value = attr->handle + 1u;
	uint8_t bytes[3 + BT_UUID_SIZE_128] = { declared->properties,
	    (uint8_t)value, (uint8_t)(value >> 8) };

	CHECK(declared->value_handle == 0);
	return (bt_gatt_attr_read(conn, attr, buf, len, offset, bytes,
	    3 + put_identifier(&bytes[3], declared->uuid)));
}

ssize_t
bt_gatt_attr_read_ccc(struct bt_conn *conn, const struct bt_gatt_attr *attr,
    void *buf, uint16_t len, uint16_t offset)
{
	const struct bt_gatt_ccc_managed_user_data *kept = attr->user_data;
	const bool own = kept->cfg[0].peer.a.val[0] == conn->phone;
	const uint8_t bytes[2] = { own ? (uint8_t)kept->cfg[0].value : 0 };

	return (bt_gatt_attr_read(conn, attr, buf, len, offset, bytes, 2));
}

/*
 * A phone takes a slot by any number but 0, and gives it back by 0.  The driver
 * hears of a change of the bits that mean something, and of no other.
 */
ssize_t
bt_gatt_attr_write_ccc(struct bt_conn *conn, const struct bt_gatt_attr *attr,
    const void *buf, uint16_t len, uint16_t offset, uint8_t flags)
{
	struct bt_gatt_ccc_managed_user_data *kept = attr->user_data;
	struct bt_gatt_ccc_cfg *slot = &kept->cfg[0];
	const uint8_t *bytes = buf;
	const uint16_t means = bytes[0] & 3;

	CHECK(conn->connected && len == 2 && offset == 0 && flags == 0);
	if ((means & ~BT_GATT_CCC_NOTIFY) != 0)
		return (BT_GATT_ERR(0xFD));
	if (slot->peer.a.val[0] != conn->phone) {
		if (bytes[0] == 0)
			return (len);
		if (slot->peer.a.val[0] != 0)
			return (BT_GATT_ERR(0x11));
		slot->peer.a.val[0] = (uint8_t)conn->phone;
	}
	slot->value = bytes[0];
	if (kept->value != means) {
		kept->value = means;
		kept->cfg_changed(attr, means);
	}
	if (bytes[0] == 0)
		*slot = (struct bt_gatt_ccc_cfg){ 0 };
	return (len);
}

static const struct bt_uuid_16 subscription =
    BT_UUID_INIT_16(BT_UUID_GATT_CCC_VAL);
static struct bt_gatt_ccc_managed_user_data host_subscription;

const struct bt_gatt_attr host_row = {
	.uuid = &subscription.uuid,
	.read = bt_gatt_attr_read_ccc,
	.write = bt_gatt_attr_write_ccc,
	.user_data = &host_subscription,
	.handle = 4,
	.perm = BT_GATT_PERM_READ | BT_GATT_PERM_WRITE,
};

void
bt_gatt_foreach_attr_type(uint16_t start_handle, uint16_t end_handle,
    const struct bt_uuid *uuid, const void *attr_data, uint16_t num_matches,
    bt_gatt_attr_func_t *func, void *user_data)
{
	CHECK(start_handle == 1 && end_handle == 0xFFFF && attr_data == NULL);
	CHECK(num_matches == 0 &&
	    short_identifier(uuid) == BT_UUID_GATT_CCC_VAL);
	if (func(&host_row, host_row.handle, user_data) == BT_GATT_ITER_STOP)
		return;
	for (uint32_t i = 0; i < zephyr.row_count; i++) {
		const struct bt_gatt_attr *row = zephyr.rows[i];

		if (short_identifier(row->uuid) == BT_UUID_GATT_CCC_VAL &&
		    func(row, row->handle, user_data) == BT_GATT_ITER_STOP)
			return;
	}
}

int
bt_conn_get_info(const struct bt_conn *conn, struct bt_conn_info *info)
{
	CHECK(conn == &connection && conn->holds > 0);
	info->state = conn->connected ? BT_CONN_STATE_CONNECTED :
	    BT_CONN_STATE_DISCONNECTED;
	info->le = conn->chosen;
	return (0);
}

/*
 * The bytes are copied where there is a buffer, for which a caller other than the work
 * queue would wait.  Of a phone that leaves meanwhile the host has several errors, one
 * for each step.
 */
int
bt_gatt_notify(struct bt_conn *conn, const struct bt_gatt_attr *attr,
    const void *data, uint16_t len)
{
	const struct bt_gatt_ccc_managed_user_data *wish = attr[1].user_data;
	const struct bt_gatt_attr *row;
	uint32_t characteristic = 0;

	check(in_queue, "a sending that waits for a phone", __LINE__);
	CHECK(conn == &connection && conn->holds > 0);
	CHECK(short_identifier(attr[1].uuid) == BT_UUID_GATT_CCC_VAL);
	if (!conn->connected)
		return (zephyr.held ? -ENOMEM : -ENOTCONN);
	if (wish->value == 0)
		return (-EINVAL);
	if (len > bt_gatt_get_mtu(conn) - 3)
		return (-ENOMEM);
	if (zephyr.sending_waits) {
		zephyr.held = true;
		return (-ENOMEM);
	}
	if (zephyr.refuses_sending)
		return (-EIO);
	do
		row = row_of(characteristic++, BT_UUID_GATT_CHRC_VAL);
	while (row + 1 != attr);
	CHECK(zephyr.told_count < TOLD_MOST);
	zephyr.told[zephyr.told_count].phone = conn->phone;
	zephyr.told[zephyr.told_count].characteristic = characteristic - 1;
	zephyr.told[zephyr.told_count].count = len;
	memcpy(zephyr.told[zephyr.told_count++].bytes, data, len);
	return (0);
}

bool
bt_gatt_is_subscribed(struct bt_conn *conn, const struct bt_gatt_attr *attr,
    uint16_t wish)
{
	const struct bt_gatt_ccc_managed_user_data *kept = attr[1].user_data;

	CHECK(conn == &connection && conn->holds > 0);
	return ((kept->value & wish) != 0);
}

/*
 * The driver sleeps until it is let run, by when a phone has taken what was sent; or, with
 * the controller at rest, for the time alone, in which nothing else happens.
 */
void
k_sleep(k_timeout_t time)
{
	CHECK(on_driver_thread() && !in_zephyr && scheduler_held == 0);
	CHECK((zephyr.held || zephyr.at_rest) && time.ticks > 0);
	if (zephyr.at_rest) {
		ticks += time.ticks;
		return;
	}
	let_engine_run();
	if (zephyr.phone_is_mute)
		return;
	zephyr.sending_waits = false;
	zephyr.held = false;
}

uint16_t
bt_gatt_get_mtu(struct bt_conn *conn)
{
	CHECK(conn == &connection);
	return ((uint16_t)(zephyr.packet == 0 ? SHORTEST_PACKET : zephyr.packet));
}

/* ---- a phone ---- */

uint32_t
short_identifier(const struct bt_uuid *uuid)
{
	const struct bt_uuid_16 *whole = (const void *)uuid;

	return (uuid->type == BT_UUID_TYPE_16 ? whole->val : 0);
}

/* A value's row, for which the kind is 0, stands behind its declaration. */
const struct bt_gatt_attr *
row_of(uint32_t characteristic, uint32_t kind)
{
	uint32_t at = 0;

	for (uint32_t left = characteristic + 1; left > 0; at++) {
		CHECK(at < zephyr.row_count);
		if (short_identifier(zephyr.rows[at]->uuid) ==
		    BT_UUID_GATT_CHRC_VAL)
			left--;
	}
	if (kind == 0)
		return (zephyr.rows[at]);
	at--;
	while (short_identifier(zephyr.rows[at]->uuid) != kind) {
		at++;
		CHECK(at < zephyr.row_count);
	}
	return (zephyr.rows[at]);
}

uint32_t
phone_connected(void)
{
	return (connection.connected ? connection.phone : 0);
}

/* The hold that the advertising had of the storage is the connection's. */
void
phone_comes(void)
{
	CHECK(zephyr.advertises && !connection.connected);
	CHECK((zephyr.param.options & BT_LE_ADV_OPT_CONN) != 0);
	in_zephyr = true;
	zephyr.advertises = false;
	connection.connected = true;
	connection.phone++;
	connection.chosen = chosen;
	bt_conn_cb_phone_callbacks.connected(&connection, 0);
	leave_zephyr();
}

/* Zephyr tells of the interval in units of 1.25 ms. */
void
phone_updates(void)
{
	CHECK(connection.connected);
	in_zephyr = true;
	connection.chosen = chosen;
	bt_conn_cb_phone_callbacks.le_param_updated(&connection,
	    (uint16_t)(chosen.interval_us / 1250), chosen.latency, chosen.timeout);
	leave_zephyr();
}

void
phone_comes_and_is_gone(void)
{
	CHECK(zephyr.advertises && !connection.connected);
	in_zephyr = true;
	zephyr.advertises = false;
	connection.phone++;
	bt_conn_cb_phone_callbacks.connected(&connection, 0x3E);
	bt_conn_cb_phone_callbacks.disconnected(&connection, 0x3E);
	bt_conn_unref(&connection);
	leave_zephyr();
}

/*
 * Every subscription that the driver was told of ends first, with its slot, and the
 * storage is given back last.
 */
static void
end_link(void)
{
	connection.connected = false;
	for (uint32_t i = 0; i < zephyr.row_count; i++) {
		const struct bt_gatt_attr *row = zephyr.rows[i];
		struct bt_gatt_ccc_managed_user_data *kept = row->user_data;

		if (short_identifier(row->uuid) != BT_UUID_GATT_CCC_VAL ||
		    kept->value == 0)
			continue;
		kept->cfg[0] = (struct bt_gatt_ccc_cfg){ 0 };
		kept->value = 0;
		kept->cfg_changed(row, 0);
	}
	bt_conn_cb_phone_callbacks.disconnected(&connection, 0x13);
	if (!zephyr.keeps_storage)
		bt_conn_unref(&connection);
}

void
phone_leaves(void)
{
	CHECK(connection.connected);
	in_zephyr = true;
	end_link();
	leave_zephyr();
}

void
storage_given_back(void)
{
	in_zephyr = true;
	bt_conn_unref(&connection);
	leave_zephyr();
}

uint32_t
phone_reads(const struct bt_gatt_attr *row, uint32_t offset, uint8_t *bytes,
    uint32_t room, uint32_t *count)
{
	ssize_t answer;

	CHECK(connection.connected);
	if ((row->perm & BT_GATT_PERM_READ) == 0)
		return (0x02);
	in_zephyr = true;
	answer = row->read(&connection, row, bytes, (uint16_t)room,
	    (uint16_t)offset);
	leave_zephyr();
	if (answer < 0)
		return ((uint32_t)-answer);
	CHECK(answer <= (ssize_t)room);
	*count = (uint32_t)answer;
	return (0);
}

uint32_t
phone_writes(const struct bt_gatt_attr *row, const uint8_t *bytes, uint32_t count,
    uint32_t offset, uint8_t flags)
{
	const uint8_t parts = BT_GATT_WRITE_FLAG_PREPARE |
	    BT_GATT_WRITE_FLAG_EXECUTE;
	const bool asks = (flags & BT_GATT_WRITE_FLAG_CMD) == 0;
	ssize_t answer;

	CHECK(connection.connected);
	if ((row->perm & BT_GATT_PERM_WRITE) == 0 && (flags & parts) == 0)
		return (asks ? 0x03 : 0);
	in_zephyr = true;
	answer = row->write(&connection, row, bytes, (uint16_t)count,
	    (uint16_t)offset, flags);
	leave_zephyr();
	CHECK(answer < 0 || answer == (ssize_t)count);
	return (answer < 0 && asks ? (uint32_t)-answer : 0);
}

uint32_t
phone_asks(uint32_t characteristic, uint8_t number)
{
	const uint8_t bytes[2] = { number };

	return (phone_writes(row_of(characteristic, BT_UUID_GATT_CCC_VAL), bytes,
	    sizeof(bytes), 0, 0));
}

void
phone_subscribes(uint32_t characteristic, bool wants)
{
	CHECK(phone_asks(characteristic, wants ? BT_GATT_CCC_NOTIFY : 0) == 0);
}

/* ---- the program and its engine ---- */

static const smlm_device_t entry = SMLM_BLUETOOTH_ADVERTISEMENT_ENTRY(0);
static const smlm_device_t characteristic_entry =
    SMLM_BLUETOOTH_CHARACTERISTIC_ENTRY(0);

/*
 * The arenas, one for each engine that a case has.  A place is aligned as an arena's
 * is, and its storage is all zeros before it is configured.
 */
enum { ENGINES_MOST = 3 };
#define	PLACE_BYTES	(sizeof(smlm_bluetooth_characteristic_t) + 7 & ~(size_t)7)

static struct {
	alignas(8) uint8_t characteristics[SMLM_BLUETOOTH_CHARACTERISTIC_PLACES][
	    PLACE_BYTES];
	alignas(8) uint8_t advertisement[sizeof(smlm_bluetooth_advertisement_t)];
} arenas[ENGINES_MOST];
static uint32_t engine;		/* which has the one by its number */
static uint32_t places;

enum { WRITTEN_OVER = 0xEE };

void
give_arena_up(void)
{
	CHECK(engine + 1 < ENGINES_MOST);
	memset(&arenas[engine++], WRITTEN_OVER, sizeof(arenas[0]));
	places = 0;
	for (uint32_t i = 0; i < characteristic_entry.places; i++)
		CHECK(characteristic_entry.ready[i].signaled == 0);
}

bool
given_up_are_left(void)
{
	const uint8_t *bytes = (const uint8_t *)arenas;

	for (size_t i = 0; i < engine * sizeof(arenas[0]); i++)
		if (bytes[i] != WRITTEN_OVER)
			return (false);
	return (true);
}

void
bind_stated_advertisement(const int64_t parameters[], const uint8_t strings[])
{
	CHECK(entry.storage.fixed == sizeof(arenas[0].advertisement));
	entry.configure(entry.state, entry.ready, arenas[engine].advertisement,
	    parameters, strings, entry.ends[0]);
}

/* The strings lie in one row, which is gone after the call. */
void
bind_advertisement(const smlm_advertisement_lines_t *lines)
{
	const int64_t parameters[SMLM_KINDS_PARAMETERS_Bluetooth_advertisement] = {
		[SMLM_KINDS_PARAMETER_Bluetooth_advertisement_bytes] =
		    lines->data_bytes,
		[SMLM_KINDS_PARAMETER_Bluetooth_advertisement_key] =
		    lines->key_bytes,
		[SMLM_KINDS_PARAMETER_Bluetooth_advertisement_listed] =
		    lines->listed_bytes,
		[SMLM_KINDS_PARAMETER_Bluetooth_advertisement_name] =
		    lines->name_bytes,
	};
	uint8_t strings[SMLM_BLUETOOTH_IDENTIFIER_BYTES +
	    SMLM_BLUETOOTH_LIST_BYTES + SMLM_BLUETOOTH_NAME_BYTES];
	const struct {
		const uint8_t	*bytes;
		uint32_t	 count;
	} row[] = {
		{ lines->key, lines->key_bytes },
		{ lines->listed, lines->listed_bytes },
		{ lines->name, lines->name_bytes },
	};
	uint32_t at = 0;

	for (uint32_t i = 0; i < COUNT(row); i++) {
		if (row[i].count > 0)
			memcpy(&strings[at], row[i].bytes, row[i].count);
		at += row[i].count;
	}
	bind_stated_advertisement(parameters, strings);
	memset(strings, 0xEE, sizeof(strings));
}

void
advertise(const uint8_t *bytes, uint32_t count)
{
	const smlm_scope_t *scope = &entry.scopes[
	    SMLM_KINDS_OPERATION_Bluetooth_advertisement_advertise];
	void *state = arenas[engine].advertisement;
	smlm_lent_t lent;

	CHECK(scope->open(state, 0, 0, 0, &lent) == 0);
	CHECK(lent.length >= count);
	CHECK(scope->open(state, 0, 0, 0, &lent) ==
	    SMLM_KINDS_ERROR_Bluetooth_advertisement_advertise_Busy);
	if (count > 0)
		memcpy(lent.room, bytes, count);
	scope->close(state, count);
}

void
advertiser_ends(void)
{
	entry.reset(arenas[engine].advertisement, entry.ends[0]);
}

bool
on_air(const smlm_advertisement_packets_t *packets)
{
	const smlm_advertisement_packet_t *a = &zephyr.air.advertisement;
	const smlm_advertisement_packet_t *b = &zephyr.air.scan_answer;

	return (zephyr.advertises && a->count == packets->advertisement.count &&
	    b->count == packets->scan_answer.count &&
	    memcmp(a->bytes, packets->advertisement.bytes, a->count) == 0 &&
	    memcmp(b->bytes, packets->scan_answer.bytes, b->count) == 0);
}

static void *
state_of(uint32_t place)
{
	CHECK(place < characteristic_entry.places);
	return (arenas[engine].characteristics[place]);
}

void
bind_characteristic(const int64_t parameters[], const uint8_t strings[])
{
	CHECK(characteristic_entry.storage.fixed <= PLACE_BYTES);
	characteristic_entry.configure(characteristic_entry.state,
	    &characteristic_entry.ready[places], state_of(places), parameters,
	    strings, characteristic_entry.ends[0]);
	places++;
}

void
program_writes(uint32_t place, const uint8_t *bytes, uint32_t count)
{
	const smlm_scope_t *scope = &characteristic_entry.scopes[
	    SMLM_KINDS_OPERATION_Bluetooth_characteristic_write];
	smlm_lent_t lent;

	CHECK(scope->open(state_of(place), 0, 0, 0, &lent) == 0);
	CHECK(lent.length >= count);
	CHECK(scope->open(state_of(place), 0, 0, 0, &lent) ==
	    SMLM_KINDS_ERROR_Bluetooth_characteristic_write_Busy);
	if (count > 0)
		memcpy(lent.room, bytes, count);
	scope->close(state_of(place), count);
}

uint32_t
program_reads(uint32_t place, uint8_t *bytes)
{
	const smlm_scope_t *scope = &characteristic_entry.scopes[
	    SMLM_KINDS_OPERATION_Bluetooth_characteristic_read];
	smlm_lent_t lent;

	CHECK(scope->open(state_of(place), 0, 0, 0, &lent) == 0);
	CHECK(lent.length <= SMLM_BLUETOOTH_VALUE_BYTES);
	if (lent.length > 0)
		memcpy(bytes, lent.bytes, lent.length);
	CHECK(scope->open(state_of(place), 0, 0, 0, &(smlm_lent_t){ 0 }) ==
	    SMLM_KINDS_ERROR_Bluetooth_characteristic_read_Empty);
	scope->close(state_of(place), lent.length);
	return (lent.length);
}

uint32_t
program_counts(uint32_t place)
{
	return ((uint32_t)characteristic_entry.calls[
	    SMLM_KINDS_OPERATION_Bluetooth_characteristic_count](state_of(place),
	    0, 0, 0));
}

void
program_ends(uint32_t place)
{
	characteristic_entry.reset(state_of(place), 1);
}

/* ---- the cases ---- */

/* Of a case whose threads wait for each other for good. */
enum { DEADLINE_SECONDS = 20 };

static bool
passes(void (*run)(uint32_t variant), uint32_t variant)
{
	pid_t child = fork();
	int status;

	if (child == 0) {
		(void)alarm(DEADLINE_SECONDS);
		pthread_mutex_lock(&driver.mutex);
		run(variant);
		_exit(0);
	}
	return (child > 0 && waitpid(child, &status, 0) == child &&
	    WIFEXITED(status) && WEXITSTATUS(status) == 0);
}

int
run_cases(const case_t *cases, uint32_t count, int argc, char *argv[])
{
	bool passed = true, ran = false;

	for (uint32_t i = 0; i < count; i++) {
		running = cases[i].name;
		if (argc > 1 && strcmp(argv[1], running) != 0)
			continue;
		ran = true;
		for (uint32_t variant = 0; variant < cases[i].variants;
		    variant++) {
			if (passes(cases[i].run, variant))
				continue;
			fprintf(stderr, "%s, variant %u\n", running, variant);
			passed = false;
		}
	}
	return (passed && ran ? 0 : 1);
}
