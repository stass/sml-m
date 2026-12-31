# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

# The generated header of the slot's format, written here for the tests of the
# RP2040's suites of the ready-made firmware.
SLOT_HEADER = <<~TEXT
  #define	SMLM_SLOT_ERASED_BYTE			0xFF
  #define	SMLM_SLOT_FORMAT			0x02
  #define	SMLM_SLOT_MAGIC				0x744C6D73
  #define	SMLM_SLOT_RP2040_CAPACITY		0x40000
  #define	SMLM_SLOT_RP2040_ERASE_BYTES		0x1000
  #define	SMLM_SLOT_RP2040_HEADER_ADDRESS		0x10100000
  #define	SMLM_SLOT_RP2040_IMAGE_ADDRESS		0x10101000
  #define	SMLM_SLOT_HEADER_MAGIC_OFFSET	0
  #define	SMLM_SLOT_HEADER_FORMAT_OFFSET	4
  #define	SMLM_SLOT_HEADER_LENGTH_OFFSET	8
  #define	SMLM_SLOT_HEADER_DIGEST_OFFSET	12
TEXT
