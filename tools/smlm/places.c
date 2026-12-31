/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/* What smlmc says of a project file (places.h). */

#include "places.h"
#include "sink.h"

const char *const	project_size_names[PROJECT_SIZES] = {
	[PROJECT_STACK] = "stack_bytes",
	[PROJECT_HEAP] = "heap_space_bytes",
	[PROJECT_SCRATCH] = "scratch_bytes",
	[PROJECT_MAILBOX] = "mailbox_bytes",
};

/*
 * The next word of a line, which ends at a space or with the line, or NULL when
 * none is left.  It is cut out in place.
 */
static const char *
next_word(char **at)
{
	char *const word = *at;
	char *end = word;

	if (word == NULL || word[0] == '\0' || word[0] == ' ')
		return (NULL);
	while (*end != '\0' && *end != ' ')
		end++;
	*at = *end == ' ' ? end + 1 : NULL;
	*end = '\0';
	return (word);
}

static bool
read_number(const char *digits, uint32_t *out)
{
	uint64_t value = 0;

	if (digits[0] == '\0')
		return (false);
	for (const char *c = digits; *c != '\0'; c++) {
		if (*c < '0' || *c > '9')
			return (false);
		value = value * 10 + (uint64_t)(*c - '0');
		if (value > UINT32_MAX)
			return (false);
	}
	*out = (uint32_t)value;
	return (true);
}

static bool
next_number(char **at, uint32_t *out)
{
	const char *const word = next_word(at);

	return (word != NULL && read_number(word, out));
}

/* The words KEY=VALUE to the line's end. */
static bool
take_values(project_need_t *need, char *at)
{
	need->values_untrusted = at;
	while (at != NULL) {
		const char *const word = next_word(&at);

		if (word == NULL || word[0] == '=' ||
		    find_character(word, '=') == NULL)
			return (false);
		need->value_count++;
	}
	return (true);
}

static bool
take_need(project_t *project, char *at, size_t most)
{
	project_need_t *need;

	if (project->need_count == most)
		return (false);
	need = &project->needs[project->need_count++];
	*need = (project_need_t){ .value_count = 0 };
	return (next_number(&at, &need->line) &&
	    (need->kind_untrusted = next_word(&at)) != NULL &&
	    (need->field_untrusted = next_word(&at)) != NULL &&
	    (need->asked_untrusted = next_word(&at)) != NULL &&
	    take_values(need, at));
}

const char *
project_text(const project_need_t *need, const char *key)
{
	const size_t length = text_length(key);
	const char *word = need->values_untrusted;

	for (size_t i = 0; i < need->value_count; i++) {
		if (starts_with(word, key) && word[length] == '=')
			return (word + length + 1);
		word += text_length(word) + 1;
	}
	return (NULL);
}

bool
project_value(const project_need_t *need, const char *key, uint32_t *value)
{
	const char *const text = project_text(need, key);

	return (text != NULL && read_number(text, value));
}

static bool
take_class(project_t *project, char *at, size_t most)
{
	project_class_t *class;

	if (project->class_count == most)
		return (false);
	class = &project->classes[project->class_count++];
	*class = (project_class_t){ .slots = 0 };
	return (next_number(&at, &class->line) &&
	    next_number(&at, &class->slots) &&
	    (class->name_untrusted = next_word(&at)) != NULL && at == NULL);
}

static bool
take_size(project_t *project, char *at)
{
	project_size_t size;
	const char *key;

	if (project->class_count == 0 || !next_number(&at, &size.line) ||
	    !next_number(&at, &size.bytes) || (key = next_word(&at)) == NULL ||
	    at != NULL)
		return (false);
	for (size_t i = 0; i < PROJECT_SIZES; i++) {
		if (same_text(key, project_size_names[i])) {
			project->classes[project->class_count - 1].sizes[i] =
			    size;
			return (true);
		}
	}
	return (false);
}

static bool
take_line(project_t *project, char *line, size_t most)
{
	const char *const kind = next_word(&line);

	if (kind == NULL)
		return (false);
	if (same_text(kind, "need"))
		return (take_need(project, line, most));
	if (same_text(kind, "class"))
		return (take_class(project, line, most));
	return (same_text(kind, "size") && take_size(project, line));
}

bool
places_read(project_t *project, char *text, size_t length, size_t most)
{
	char *line = text;

	for (size_t i = 0; i < length; i++) {
		if (text[i] == '\0')
			return (false);
		if (text[i] != '\n')
			continue;
		text[i] = '\0';
		if (!take_line(project, line, most))
			return (false);
		line = &text[i + 1];
	}
	return (line == text + length);
}
