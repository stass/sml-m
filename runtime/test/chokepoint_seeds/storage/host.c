/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* A host that may load an image: its bytes are the host's own. */

struct engine;
struct image;

int	smlm_load(struct engine *e, const struct image *image);
