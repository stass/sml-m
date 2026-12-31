/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * Everything that smlm can say to the loader in the ESP32-S3's ROM.  That loader
 * writes any address of flash, runs code that it is handed and writes any register,
 * the ones that burn the chip's fuses for good among them.  So each command is
 * built here from what is asked for by name, and none takes an address, a register
 * or a value: what erases or writes flash lies inside the app slot, or for an
 * installation alone inside the range of the firmware's file, and the
 * registers are those of the three operations below.  No command that runs code,
 * erases the whole flash or sets its voltage can be built.
 */

#ifndef SMLM_ROM_COMMAND_H
#define SMLM_ROM_COMMAND_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "firmware_file.h"
#include "md5.h"
#include "rom_answer.h"
#include "sha256.h"
#include "smlm_slot.h"

/* The bytes of the image that one command carries. */
#define	ROM_BLOCK_BYTES		1024

/* The longest command on the wire: head, data and marks, each byte written as two. */
#define	ROM_COMMAND_BYTES	(2 * (8 + 16 + ROM_BLOCK_BYTES) + 2)

/*
 * A command as it goes over the wire, its number, and how many bytes the answer to
 * it gives.
 */
typedef struct rom_command rom_command_t;

struct rom_command {
	uint8_t		number;
	size_t		gives;
	size_t		count;
	uint8_t		bytes[ROM_COMMAND_BYTES];
};

/* Asks whether a loader listens.  The answer comes several times. */
void	rom_command_greet(rom_command_t *out);

/* Asks which chip this is and what its fuses hold it to, for rom_chip_read(). */
void	rom_command_ask_chip(rom_command_t *out);

typedef struct rom_chip rom_chip_t;

struct rom_chip {
	uint32_t	number;
	bool		is_esp32s3;
	bool		restricted;	/* it neither reads flash nor writes a register */
	bool		sealed;		/* it asks for signed or encrypted firmware */
};

#define	ROM_CHIP_BYTES		20

rom_chip_t	rom_chip_read(const uint8_t bytes[static ROM_CHIP_BYTES]);

/* Has the loader use the flash that the chip starts from. */
void	rom_command_attach(rom_command_t *out);

/* Tells it how large the flash of that board is. */
void	rom_command_size(rom_command_t *out, smlm_slot_esp32s3_board_t board);

/*
 * A read of flash: the part-th ROM_ANSWER_BYTES of the identity line or of the
 * header's erase unit, from 0.
 */
#define	ROM_IDENTITY_PARTS	2
#define	ROM_HEADER_PARTS	64

void	rom_command_read_identity(rom_command_t *out, unsigned part);
void	rom_command_read_header(rom_command_t *out, unsigned part);

/*
 * What smlm has the loader do to the chip's registers: end the first of the two
 * watchdogs that a reset by the port's lines leaves running, have the second feed
 * itself, and clear the flag with which the next reset would lead to the loader
 * again.  This function writes no other register.
 */
typedef struct rom_operation rom_operation_t;

extern const rom_operation_t	rom_end_watchdog;
extern const rom_operation_t	rom_feed_watchdog;
extern const rom_operation_t	rom_clear_flag;

/* The operation's step-th write, from 0; false when it has no more. */
bool	rom_command_register(rom_command_t *out, const rom_operation_t *operation,
    unsigned step);

/* A program for the slot, with the digest of its image. */
typedef struct rom_program rom_program_t;

struct rom_program {
	const uint8_t	*image;
	size_t		 size;
	uint8_t		 digest[SMLM_SHA256_BYTES];
};

/*
 * The changes of a load, in their order; a stop is the first alone.  The loader
 * erases what a block is to be written to when it is told of it.
 */
typedef enum rom_change {
	ROM_ERASE_HEADER,
	ROM_ERASE_IMAGE,
	ROM_WRITE_IMAGE,	/* one block for each ROM_BLOCK_BYTES of the image */
	ROM_ERASE_FOR_HEADER,
	ROM_WRITE_HEADER,	/* one block */
} rom_change_t;

/*
 * The one source of the commands that erase or write in the slot.  block counts from 0
 * in the two that write and is 0 in the others.  False, with nothing in *out, for a
 * block past the last and for a program that is empty or longer than the slot; program
 * is NULL only with ROM_ERASE_HEADER.
 */
bool	rom_command_change(rom_command_t *out, rom_change_t change,
    const rom_program_t *program, uint32_t block);

/*
 * A file of the ready-made firmware: flash from its first byte on, to the end of the
 * header's unit of the slot.  blocks of its blocks behind the first erase unit reach
 * the last byte there that is not erased.
 */
typedef struct rom_firmware rom_firmware_t;

struct rom_firmware {
	const uint8_t	*bytes;
	uint32_t	 blocks;
};

rom_firmware_t	rom_firmware_of(const uint8_t bytes[static FIRMWARE_FILE_BYTES]);

/* A read of the part-th ROM_ANSWER_BYTES of the first erase unit of flash, from 0. */
#define	ROM_FIRST_UNIT_PARTS	(SMLM_SLOT_ESP32S3_ERASE_BYTES / ROM_ANSWER_BYTES)

void	rom_command_read_first_unit(rom_command_t *out, unsigned part);

/*
 * What an installation compares by a digest that the loader makes of flash: all behind
 * the first erase unit to the end of the file, and the whole of it.
 */
typedef enum rom_compared {
	ROM_COMPARED_REST,
	ROM_COMPARED_WHOLE,
} rom_compared_t;

/* Asks for that digest, which the answer gives as md5_text() has the file's. */
void	rom_command_digest(rom_command_t *out, rom_compared_t range);
void	rom_firmware_digest(const rom_firmware_t *firmware, rom_compared_t range,
    uint8_t text[static MD5_TEXT_BYTES]);

/*
 * The changes of an installation, in their order: without its first unit the
 * chip starts no firmware, so that unit goes first and comes last.
 */
typedef enum rom_install {
	ROM_ERASE_FIRST_UNIT,
	ROM_ERASE_REST,		/* all behind it, to the end of the file */
	ROM_WRITE_REST,
	ROM_ERASE_FOR_FIRST_UNIT,
	ROM_WRITE_FIRST_UNIT,
} rom_install_t;

/*
 * The one source of the commands that erase or write below the slot; a load has
 * none of them.  block counts from 0; false, with nothing in *out, past the step's
 * last, a step that erases having one.
 */
bool	rom_command_install(rom_command_t *out, rom_install_t step,
    const rom_firmware_t *firmware, uint32_t block);

/* What the header's erase unit holds once the program's header is written. */
void	rom_header_unit(const rom_program_t *program,
    uint8_t unit[static SMLM_SLOT_ESP32S3_ERASE_BYTES]);

#endif /* !SMLM_ROM_COMMAND_H */
