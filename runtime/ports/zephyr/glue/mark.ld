/* SPDX-License-Identifier: BSD-2-Clause */
ASSERT(smlm_zephyr_mark_at >= RAM_ADDR + 32K &&
    smlm_zephyr_mark_at < RAM_ADDR + RAM_SIZE - 33K,
    "SMLMicro: the mark lies where the board's loader has its RAM")
