/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The commands that smlm gives picotool, and the readers of what it answers.
 * picotool_command(), and for the chip's range for rows picotool_read_rows() and
 * picotool_erase_rows(), are the only makers of such a command: every one that
 * erases or writes names an explicit range inside the chip's app slot or a unit of the
 * rows' range, none names the memory that is written once, and
 * every one that touches a device names that device alone.
 */

#ifndef SMLM_PICOTOOL_H
#define SMLM_PICOTOOL_H

#include <stdbool.h>
#include <stddef.h>

#include "tool_run.h"
#include "usb_devices.h"

/* The oldest picotool whose behavior was read. */
#define	PICOTOOL_FLOOR	"2.3.1"

typedef enum picotool_act {
	PICOTOOL_VERSION,
	/* The running firmware is asked to restart into the loader. */
	PICOTOOL_ENTER_LOADER,
	/* The bytes of the identity line are saved to the file. */
	PICOTOOL_READ_IDENTITY,
	PICOTOOL_ERASE_HEADER,
	/* The file is written at the image's place, or at the header's. */
	PICOTOOL_WRITE_IMAGE,
	PICOTOOL_WRITE_HEADER,
	/* The loader is asked to start the firmware. */
	PICOTOOL_RESTART,
} picotool_act_t;

#define	PICOTOOL_ARGUMENTS	12
#define	PICOTOOL_TEXT		1200

/*
 * An argument list, which ends with NULL and points into text: so a command
 * is used where it was made and not copied.
 */
typedef struct picotool_command picotool_command_t;

struct picotool_command {
	char		*argv[PICOTOOL_ARGUMENTS + 1];
	size_t		 count;
	size_t		 used;
	unsigned	 seconds;	/* the most the command may take */
	char		 text[PICOTOOL_TEXT];
};

/*
 * Makes the command of act for device, with the file at path where act has
 * one, of size bytes where it is written.  False when the range that the
 * command would erase or write does not lie in the slot, or the path is too
 * long: there is then no command.
 */
bool	picotool_command(picotool_command_t *out, picotool_act_t act,
    const usb_device_t *device, const char *path, size_t size);

/*
 * The commands on the range in which an RP2040 keeps rows, whose units are counted from
 * 0: the read of count units from first on into the file at path, which then has as many
 * bytes, and the erase of one unit.  False, and no command, for a unit that is not in the
 * range, for a device that is no RP2040 in its loader, and for a path that is too long.
 */
bool	picotool_read_rows(picotool_command_t *c, const usb_device_t *device,
    uint32_t first, uint32_t count, const char *path);
bool	picotool_erase_rows(picotool_command_t *c, const usb_device_t *device,
    uint32_t unit);

/* Whether the answer to PICOTOOL_VERSION names PICOTOOL_FLOOR or later. */
bool	picotool_version_fits(const tool_output_t *answer);

/*
 * Stores in out, ended by a zero byte, the last line of the answer that holds
 * more than blanks, cut to the room: the reason of a command that failed.  It
 * is untrusted text, and holds no line's end.
 */
void	picotool_last_line(const tool_output_t *answer, char *out, size_t room);

#endif /* !SMLM_PICOTOOL_H */
