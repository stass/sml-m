/*
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 */

/*
 * The qualification of the floating-point helpers that a build of the runtime
 * links: a firmware for a QEMU machine whose core executes the build's instruction
 * set, compiled with the build's flags and linked with the same run-time library.
 * It applies each helper of the build's list to every row the generated table
 * gives it and compares the result with the row's: bit for bit, or, where the
 * row's result is a NaN, as any NaN of the result's format, since the runtime's
 * step makes every NaN result the canonical one.
 *
 * It reports a line per mismatch, then a line per helper with its count of rows
 * and of mismatches.  It keeps no writable static data: the table is read-only and
 * every other datum lives on the stack.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "qualify_float_helpers.h"
#include "smlm_float_helper_vectors.h"

/*
 * The helpers, which the generated header names by the build's run-time ABI.  An
 * f32 passes and returns in one integer register as its pattern and a real in a
 * pair: Arm's helpers follow the base procedure-call standard even in a build
 * whose floats pass in FPU registers, and the other cores here have no FPU.  So
 * each is declared on the integer of its pattern's width and no float type enters
 * this file.
 */
uint32_t	smlm_helper_fadd(uint32_t, uint32_t);
uint32_t	smlm_helper_fsub(uint32_t, uint32_t);
uint32_t	smlm_helper_fmul(uint32_t, uint32_t);
uint32_t	smlm_helper_fdiv(uint32_t, uint32_t);
uint64_t	smlm_helper_dadd(uint64_t, uint64_t);
uint64_t	smlm_helper_dsub(uint64_t, uint64_t);
uint64_t	smlm_helper_dmul(uint64_t, uint64_t);
uint64_t	smlm_helper_ddiv(uint64_t, uint64_t);
int		smlm_helper_fcmpeq(uint32_t, uint32_t);
int		smlm_helper_fcmplt(uint32_t, uint32_t);
int		smlm_helper_fcmple(uint32_t, uint32_t);
int		smlm_helper_fcmpge(uint32_t, uint32_t);
int		smlm_helper_fcmpgt(uint32_t, uint32_t);
int		smlm_helper_dcmpeq(uint64_t, uint64_t);
int		smlm_helper_dcmplt(uint64_t, uint64_t);
int		smlm_helper_dcmple(uint64_t, uint64_t);
int		smlm_helper_dcmpge(uint64_t, uint64_t);
int		smlm_helper_dcmpgt(uint64_t, uint64_t);
uint64_t	smlm_helper_f2d(uint32_t);
uint32_t	smlm_helper_d2f(uint64_t);
uint32_t	smlm_helper_i2f(int32_t);
uint64_t	smlm_helper_i2d(int32_t);
int32_t		smlm_helper_f2iz(uint32_t);
int32_t		smlm_helper_d2iz(uint64_t);

/*
 * Whether a comparison's result says that its relation holds.  Arm's helpers
 * return 1 or 0, which is checked as it is; libgcc's return a number whose
 * relation to zero is that of the operands.  A NaN operand makes every relation
 * false.
 */
#if SMLM_HELPERS_ANSWER_BY_SIGN
#define	HOLDS(result, relation)	((result) relation 0)
#else
#define	HOLDS(result, relation)	(result)
#endif

/* A helper's result: its pattern, and whether that is a NaN. */
typedef struct {
	uint64_t	bits;
	bool		nan;
} result_t;

/*
 * The seeded fault SMLM_QUALIFY_SEED_FLUSH stands for a helper that flushes
 * subnormal results to zero, as the run-time ABI permits: it makes every
 * subnormal float result a zero of its sign, and the firmware built with it
 * must report mismatches and end with status 1.
 */
static result_t
f32_result(uint32_t bits)
{
#if defined(SMLM_QUALIFY_SEED_FLUSH)
	if ((bits & 0x7F800000u) == 0)
		bits &= 0x80000000u;
#endif
	return ((result_t){ bits, (bits & 0x7FFFFFFFu) > 0x7F800000u });
}

static result_t
f64_result(uint64_t bits)
{
#if defined(SMLM_QUALIFY_SEED_FLUSH)
	if ((bits & UINT64_C(0x7FF0000000000000)) == 0)
		bits &= UINT64_C(0x8000000000000000);
#endif
	return ((result_t){ bits, (bits & UINT64_C(0x7FFFFFFFFFFFFFFF)) >
	    UINT64_C(0x7FF0000000000000) });
}

/* An i32 or a comparison's 0 or 1, as the pattern of its 32 bits. */
static result_t
word_result(int32_t value)
{
	return ((result_t){ (uint32_t)value, false });
}

/* The helper of v applied to v's operands. */
static result_t
apply(const smlm_helper_vector_t *v)
{
	uint32_t a, b;

	a = (uint32_t)v->a;
	b = (uint32_t)v->b;
	switch (v->helper) {
	case SMLM_HELPER_FADD:
		return (f32_result(smlm_helper_fadd(a, b)));
	case SMLM_HELPER_FSUB:
		return (f32_result(smlm_helper_fsub(a, b)));
	case SMLM_HELPER_FMUL:
		return (f32_result(smlm_helper_fmul(a, b)));
	case SMLM_HELPER_FDIV:
		return (f32_result(smlm_helper_fdiv(a, b)));
	case SMLM_HELPER_DADD:
		return (f64_result(smlm_helper_dadd(v->a, v->b)));
	case SMLM_HELPER_DSUB:
		return (f64_result(smlm_helper_dsub(v->a, v->b)));
	case SMLM_HELPER_DMUL:
		return (f64_result(smlm_helper_dmul(v->a, v->b)));
	case SMLM_HELPER_DDIV:
		return (f64_result(smlm_helper_ddiv(v->a, v->b)));
	case SMLM_HELPER_FCMPEQ:
		return (word_result(HOLDS(smlm_helper_fcmpeq(a, b), ==)));
	case SMLM_HELPER_FCMPLT:
		return (word_result(HOLDS(smlm_helper_fcmplt(a, b), <)));
	case SMLM_HELPER_FCMPLE:
		return (word_result(HOLDS(smlm_helper_fcmple(a, b), <=)));
	case SMLM_HELPER_FCMPGE:
		return (word_result(HOLDS(smlm_helper_fcmpge(a, b), >=)));
	case SMLM_HELPER_FCMPGT:
		return (word_result(HOLDS(smlm_helper_fcmpgt(a, b), >)));
	case SMLM_HELPER_DCMPEQ:
		return (word_result(HOLDS(smlm_helper_dcmpeq(v->a, v->b), ==)));
	case SMLM_HELPER_DCMPLT:
		return (word_result(HOLDS(smlm_helper_dcmplt(v->a, v->b), <)));
	case SMLM_HELPER_DCMPLE:
		return (word_result(HOLDS(smlm_helper_dcmple(v->a, v->b), <=)));
	case SMLM_HELPER_DCMPGE:
		return (word_result(HOLDS(smlm_helper_dcmpge(v->a, v->b), >=)));
	case SMLM_HELPER_DCMPGT:
		return (word_result(HOLDS(smlm_helper_dcmpgt(v->a, v->b), >)));
	case SMLM_HELPER_F2D:
		return (f64_result(smlm_helper_f2d(b)));
	case SMLM_HELPER_D2F:
		return (f32_result(smlm_helper_d2f(v->b)));
	case SMLM_HELPER_I2F:
		return (f32_result(smlm_helper_i2f((int32_t)b)));
	case SMLM_HELPER_I2D:
		return (f64_result(smlm_helper_i2d((int32_t)b)));
	case SMLM_HELPER_F2IZ:
		return (word_result(smlm_helper_f2iz(b)));
	case SMLM_HELPER_D2IZ:
		return (word_result(smlm_helper_d2iz(v->b)));
	}
	__builtin_trap();
}

/* A line being built: at most LINE - 2 characters, then a newline and a NUL. */
enum { LINE = 128 };
typedef struct {
	char	text[LINE];
	size_t	length;
} line_t;

static void
put_text(line_t *l, const char *s)
{
	while (*s != '\0' && l->length < LINE - 2)
		l->text[l->length++] = *s++;
}

/* n in hex, digits of it, most significant first. */
static void
put_hex(line_t *l, uint64_t n, unsigned digits)
{
	while (digits-- > 0 && l->length < LINE - 2)
		l->text[l->length++] = "0123456789abcdef"[(n >> (4 * digits)) & 0xF];
}

static void
put_decimal(line_t *l, size_t n)
{
	char digits[20];
	size_t count;

	count = 0;
	do {
		digits[count++] = (char)('0' + n % 10);
		n /= 10;
	} while (n != 0);
	while (count > 0 && l->length < LINE - 2)
		l->text[l->length++] = digits[--count];
}

static void
write_line(line_t *l)
{
	l->text[l->length++] = '\n';
	l->text[l->length] = '\0';
	smlm_qualify_write(l->text);
	l->length = 0;
}

#define	COUNT(array)	(sizeof(array) / sizeof((array)[0]))

/* Whether the helper's result r answers the row v. */
static bool
matches(const smlm_helper_vector_t *v, result_t r)
{
	return (v->nan ? r.nan : r.bits == v->result);
}

bool
smlm_qualify_helpers(void)
{
	size_t rows[COUNT(smlm_helper_names)] = { 0 };
	size_t failed[COUNT(smlm_helper_names)] = { 0 };
	bool all;
	line_t l;

	l.length = 0;
	for (size_t i = 0; i < COUNT(smlm_helper_vectors); i++) {
		const smlm_helper_vector_t *v = &smlm_helper_vectors[i];
		result_t r = apply(v);

		rows[v->helper]++;
		if (matches(v, r))
			continue;
		failed[v->helper]++;
		put_text(&l, "mismatch ");
		put_text(&l, smlm_helper_names[v->helper]);
		put_text(&l, " a ");
		put_hex(&l, v->a, 16);
		put_text(&l, " b ");
		put_hex(&l, v->b, 16);
		put_text(&l, v->nan ? " expected a NaN, got " : " expected ");
		if (!v->nan) {
			put_hex(&l, v->result, 16);
			put_text(&l, ", got ");
		}
		put_hex(&l, r.bits, 16);
		write_line(&l);
	}
	all = true;
	for (size_t h = 0; h < COUNT(smlm_helper_names); h++) {
		if (rows[h] == 0)	/* not on the build's list */
			continue;
		put_text(&l, smlm_helper_names[h]);
		put_text(&l, " ");
		put_decimal(&l, rows[h]);
		put_text(&l, " vectors, ");
		put_decimal(&l, failed[h]);
		put_text(&l, " mismatched");
		write_line(&l);
		all = all && failed[h] == 0;
	}
	return (all);
}
