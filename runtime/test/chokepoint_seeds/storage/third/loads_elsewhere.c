/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* A seeded fault: an image loaded from a buffer that its sender still writes. */

struct engine;
struct image;

int	smlm_load(struct engine *e, const struct image *image);

int
run_received(struct engine *e, const struct image *received)
{
	return (smlm_load(e, received));
}
