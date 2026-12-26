/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * The interpreter's loop and its table, which run from RAM.  A core that loads
 * its literals from below its code has them there.
 */
*(.smlm_loop.literal)
*(.smlm_loop)
*(.smlm_loop_table)
