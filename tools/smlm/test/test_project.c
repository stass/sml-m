/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The project of a directory (project.h), and what a board's report says of its
 * program in the words of its project file (board.h): the reports are the text
 * that a board writes, read by the one reader of them.
 */

#define	_XOPEN_SOURCE	700
#ifdef __APPLE__
#define	_DARWIN_C_SOURCE	/* mkdtemp */
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "board.h"
#include "heap_image.h"
#include "project.h"
#include "unit.h"

#define	OPENING	"\nsmlmicro 00000002 0.1 KB2040\npresent "			\
	"000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f\n"
#define	NOT_UNTIL	"The board runs no program until this is put right.\n"

static char	words[2048];

/* Keeps what was written to the stream, and closes it. */
static void
keep(FILE *f)
{
	memset(words, 0, sizeof(words));
	rewind(f);
	(void)fread(words, 1, sizeof(words) - 1, f);
	fclose(f);
}

static bool
says(const char *text)
{
	if (strcmp(words, text) == 0)
		return (true);
	fprintf(stderr, "said: %s", words);
	return (false);
}

/* ---- the files ------------------------------------------------------------- */

/* Whether the current directory has a project once the file is made. */
static bool
finds_with(project_t *project, const char *file)
{
	FILE *f;
	bool found;

	if (file != NULL) {
		f = fopen(file, "w");
		if (f != NULL)
			fclose(f);
	}
	f = tmpfile();
	if (f == NULL)
		return (false);
	*project = (project_t){ .text = NULL };
	found = project_find(project, f);
	keep(f);
	return (found);
}

static void
test_find(smlm_unit_t *unit)
{
	static const char *const made[] = { "blink.toml", "other.sml",
	    "blink.sml", ".old.toml", "a\x1b[2J.toml" };
	char directory[] = "/tmp/smlm-project.XXXXXX";
	project_t project;

	SMLM_CHECK(unit, mkdtemp(directory) != NULL && chdir(directory) == 0);
	SMLM_CHECK(unit, !finds_with(&project, NULL));
	SMLM_CHECK(unit, says("There is no project file, a file NAME.toml, in "
	    "this directory. Run smlm run where the project is.\n"));
	SMLM_CHECK(unit, !finds_with(&project, made[0]) &&
	    !finds_with(&project, made[1]));
	SMLM_CHECK(unit, says("blink.toml needs its program, blink.sml, beside "
	    "it, and there is none.\n"));
	SMLM_CHECK(unit, finds_with(&project, made[2]) &&
	    finds_with(&project, made[3]));
	SMLM_CHECK(unit, strcmp(project.name_untrusted, "blink") == 0 &&
	    strcmp(project.file_untrusted, "blink.toml") == 0 &&
	    strcmp(project.program_untrusted, "blink.sml") == 0);
	SMLM_CHECK(unit, !finds_with(&project, made[4]));
	SMLM_CHECK(unit, says("There are 2 project files in this directory: "
	    "a\\x1b[2J.toml blink.toml. Keep one project in a directory.\n"));
	for (size_t i = 0; i < sizeof(made) / sizeof(made[0]); i++)
		(void)unlink(made[i]);
	(void)chdir("/");
	(void)rmdir(directory);
}

/* ---- the places ------------------------------------------------------------ */

static bool
takes(project_t *project, const char *text)
{
	char *const copy = malloc(strlen(text) + 1);
	bool taken;

	*project = (project_t){ .text = NULL };
	if (copy == NULL)
		return (false);
	memcpy(copy, text, strlen(text) + 1);
	taken = project_take_places(project, copy, strlen(text));
	return (taken);
}

static bool
refuses(const char *text)
{
	project_t project;
	const bool taken = takes(&project, text);

	project_release(&project);
	return (!taken);
}

static void
test_places(smlm_unit_t *unit)
{
	project_t p;
	uint32_t value;

	SMLM_CHECK(unit, takes(&p, "need 2 Pin.output led D7\n"
	    "class 4 3 main\nsize 5 512 stack_bytes\nsize 0 1024 scratch_bytes\n"
	    "size 6 4294967295 heap_space_bytes\nsize 7 64 mailbox_bytes\n"
	    "class 0 1 other\n"));
	SMLM_CHECK(unit, p.need_count == 1);
	SMLM_CHECK(unit, p.needs[0].line == 2 &&
	    strcmp(p.needs[0].kind_untrusted, "Pin.output") == 0 &&
	    strcmp(p.needs[0].field_untrusted, "led") == 0 &&
	    strcmp(p.needs[0].asked_untrusted, "D7") == 0);
	SMLM_CHECK(unit, p.class_count == 2);
	SMLM_CHECK(unit, p.classes[0].slots == 3 &&
	    strcmp(p.classes[0].name_untrusted, "main") == 0 &&
	    p.classes[0].sizes[PROJECT_STACK].line == 5 &&
	    p.classes[0].sizes[PROJECT_HEAP].bytes == UINT32_MAX &&
	    p.classes[0].sizes[PROJECT_SCRATCH].line == 0 &&
	    p.classes[0].sizes[PROJECT_MAILBOX].bytes == 64);
	project_release(&p);
	SMLM_CHECK(unit, takes(&p, ""));
	project_release(&p);

	SMLM_CHECK(unit, takes(&p, "need 2 Bus.part a B0 rates=1 rate=57600 "
	    "low=-7 name= big=4294967296\nneed 3 Bus.part b B1\n"));
	SMLM_CHECK(unit, project_value(&p.needs[0], "rate", &value) &&
	    value == 57600);
	SMLM_CHECK(unit, project_value(&p.needs[0], "rates", &value) &&
	    value == 1);
	SMLM_CHECK(unit, !project_value(&p.needs[0], "rat", &value) &&
	    !project_value(&p.needs[0], "low", &value) &&
	    !project_value(&p.needs[0], "name", &value) &&
	    !project_value(&p.needs[0], "big", &value) &&
	    !project_value(&p.needs[1], "rate", &value));
	project_release(&p);

	SMLM_CHECK(unit, refuses("need 2 Pin.output led D7"));
	SMLM_CHECK(unit, refuses("need 2 Pin.output led\n"));
	SMLM_CHECK(unit, refuses("need 2 Pin.output led D7 more\n"));
	SMLM_CHECK(unit, refuses("need 2 Pin.output led D7 =1\n"));
	SMLM_CHECK(unit, refuses("need 2 Pin.output led D7 a=1 \n"));
	SMLM_CHECK(unit, refuses("need 2 Pin.output led D7 a=1  b=2\n"));
	SMLM_CHECK(unit, refuses("need  2 Pin.output led D7\n"));
	SMLM_CHECK(unit, refuses("need -2 Pin.output led D7\n"));
	SMLM_CHECK(unit, refuses("class 4294967296 1 main\n"));
	SMLM_CHECK(unit, refuses("size 0 1 stack_bytes\n"));
	SMLM_CHECK(unit, refuses("class 1 1 main\nsize 0 1 heap\n"));
	SMLM_CHECK(unit, refuses("\n"));
	SMLM_CHECK(unit, refuses("other 1\n"));
}

/* ---- the refusals ----------------------------------------------------------- */

/* A project file of three devices, the first two asking for one pin, and of two
   classes of processes. */
#define	PLACES									\
	"need 2 Pin.output led D7\n"						\
	"need 5 Pin.output lamp D7\n"						\
	"need 6 Bus.master bus I2C\x1b[2J\n"					\
	"class 0 1 main\nsize 0 96 stack_bytes\nsize 0 8192 heap_space_bytes\n"	\
	"size 0 1024 scratch_bytes\n"						\
	"class 8 4 worker\nsize 10 512 stack_bytes\n"				\
	"size 11 60000 heap_space_bytes\nsize 0 1024 scratch_bytes\n"

/*
 * The words for a report of the lines after its opening, whatever smlm's release;
 * faults is what the image says, or NULL where that plays no part.
 */
static bool
refusal_of(const fault_image_t *faults, const char *places, const char *lines,
    const char *release)
{
	board_program_t program = { .size = 0 };
	project_t project = { .file_untrusted = "blink.toml" };
	smlm_slot_reader_t reader;
	bool whole = false;
	char text[1024];
	FILE *const f = tmpfile();

	if (f == NULL)
		return (false);
	if (places != NULL) {
		if (!takes(&project, places))
			return (false);
		memcpy(project.file_untrusted, "blink.toml",
		    sizeof("blink.toml"));
	}
	(void)snprintf(text, sizeof(text), OPENING "%send\n", lines);
	smlm_slot_reader_begin(&reader);
	for (const char *c = text; *c != '\0'; c++)
		whole = smlm_slot_reader_take(&reader, (uint8_t)*c) ==
		    SMLM_SLOT_READING_WHOLE;
	if (places != NULL)
		program.project = &project;
	if (faults != NULL)
		program.faults = *faults;
	board_say_refused(f, &program, &reader.report,
	    board_chip_of(USB_PRODUCT_LOADER), release);
	keep(f);
	project_release(&project);
	return (whole);
}

static bool
refusal(const char *places, const char *lines, const char *release)
{
	return (refusal_of(NULL, places, lines, release));
}

static void
test_refused_device(smlm_unit_t *unit)
{
	SMLM_CHECK(unit, refusal(PLACES, "refused request_finds_no_entry\n"
	    "need 00000000\nname D0\nname D1\nname LED\n", "0.1"));
	SMLM_CHECK(unit, says("blink.toml:2: led = \"D7\": this board has no "
	    "output pin D7. It has: D0 D1 LED\n" NOT_UNTIL));
	SMLM_CHECK(unit, refusal(PLACES, "refused request_finds_no_entry\n"
	    "need 00000002\n", "0.1"));
	SMLM_CHECK(unit, says("blink.toml:6: bus = \"I2C\\x1b[2J\": this board "
	    "has no device of the kind Bus.master called I2C\\x1b[2J. It has "
	    "none.\n" NOT_UNTIL));
	/* A bus on the pads the wrong way round. */
	SMLM_CHECK(unit, refusal("need 3 I2c.device sensor GP5/GP4\n",
	    "refused request_finds_no_entry\nneed 00000000\nname I2C\n"
	    "name GP4/GP5\nname GP6/GP7\n", "0.1"));
	SMLM_CHECK(unit, says("blink.toml:3: sensor = \"GP5/GP4\": this board "
	    "has no I2C bus GP5/GP4 (a pair is its data pad, then its clock "
	    "pad). It has: I2C GP4/GP5 GP6/GP7\n" NOT_UNTIL));
	SMLM_CHECK(unit, refusal("need 3 Spi.device knob SPI\n",
	    "refused request_finds_no_entry\nneed 00000000\n", "0.1"));
	SMLM_CHECK(unit, says("blink.toml:3: knob = \"SPI\": this board has no "
	    "SPI bus SPI. It has none.\n" NOT_UNTIL));
	SMLM_CHECK(unit, refusal("need 3 Pulse.line sonar PULSES\n",
	    "refused request_finds_no_entry\nneed 00000000\n", "0.1"));
	SMLM_CHECK(unit, says("blink.toml:3: sonar = \"PULSES\": this board has "
	    "no pulse recorder PULSES. It has none.\n" NOT_UNTIL));
	SMLM_CHECK(unit, refusal("need 3 Samples.output horn SPEAKER\n",
	    "refused request_finds_no_entry\nneed 00000000\n", "0.1"));
	SMLM_CHECK(unit, says("blink.toml:3: horn = \"SPEAKER\": this board has "
	    "no speaker SPEAKER. It has none.\n" NOT_UNTIL));
	SMLM_CHECK(unit, refusal("need 3 Store.number best STORE first=0 key=00\n",
	    "refused request_finds_no_entry\nneed 00000000\n", "0.1"));
	SMLM_CHECK(unit, says("blink.toml:3: best: this board keeps no numbers "
	    "without power. Take best out of the program and its line out of the "
	    "project file, or run the program on a board that keeps them.\n"
	    NOT_UNTIL));
	SMLM_CHECK(unit, refusal(PLACES, "refused requested_pin_in_use\n"
	    "need 00000001\nholder 00000000\n", "0.1"));
	SMLM_CHECK(unit, says("blink.toml:5: lamp = \"D7\": led has D7 already, "
	    "on line 2. Give each its own.\n" NOT_UNTIL));
	SMLM_CHECK(unit, refusal(PLACES, "refused requested_pin_in_use\n"
	    "need 00000002\nholder 00000001\n", "0.1"));
	SMLM_CHECK(unit, says("blink.toml:6: bus = \"I2C\\x1b[2J\": lamp has D7 "
	    "already, on line 5, and the two are one pin or share a part of "
	    "the chip. Give "
	    "each its own.\n" NOT_UNTIL));
	SMLM_CHECK(unit, refusal(PLACES, "refused firmware_unit_requested\n"
	    "need 00000000\nreserved\n", "0.1"));
	SMLM_CHECK(unit, says("blink.toml:2: led = \"D7\": the board's firmware "
	    "uses it itself. Take another.\n" NOT_UNTIL));
	SMLM_CHECK(unit, refusal(PLACES, "refused memory\nneed 00000001\n",
	    "0.1"));
	SMLM_CHECK(unit, says("blink.toml:5: lamp = \"D7\": the board has no "
	    "memory left for it.\n" NOT_UNTIL));
	SMLM_CHECK(unit, refusal(PLACES, "refused requested_end_refused\n"
	    "need 00000000\n", "0.1"));
	SMLM_CHECK(unit, says("blink.toml:2: led = \"D7\": the board does not "
	    "take the end of this line, which says what becomes of it once the "
	    "program is over. The board's page says which end to write.\n" NOT_UNTIL));
}

/* A serial line, whose halves are two lines of the file with a speed each. */
static void
test_refused_serial_line(smlm_unit_t *unit)
{
	static const char line[] = "need 2 Stream.reader heard GP5 baud=115200\n"
	    "need 3 Stream.writer said GP4 baud=9600\n"
	    "need 4 Pin.output led GP5\n";

	SMLM_CHECK(unit, refusal("need 2 Stream.reader gps GP4 baud=9600\n",
	    "refused request_finds_no_entry\nneed 00000000\nname GP1\nname GP5\n"
	    "name GP9\nname GP13\nname GP17\nname GP21\n", "0.1"));
	SMLM_CHECK(unit, says("blink.toml:2: gps = \"GP4\": this board has no "
	    "serial input GP4. It has: GP1 GP5 GP9 GP13 GP17 GP21\n" NOT_UNTIL));
	SMLM_CHECK(unit, refusal("need 2 Stream.writer log GP5 baud=9600\n",
	    "refused request_finds_no_entry\nneed 00000000\nname GP4\n", "0.1"));
	SMLM_CHECK(unit, says("blink.toml:2: log = \"GP5\": this board has no "
	    "serial output GP5. It has: GP4\n" NOT_UNTIL));
	SMLM_CHECK(unit, refusal(line, "refused requested_whole_has_other_values\n"
	    "need 00000001\nholder 00000000\n", "0.1"));
	SMLM_CHECK(unit, says("blink.toml:3: said = \"GP4\": GP4 and GP5 share one "
	    "serial speed. This line is at 9600 baud, and heard, on line 2, is at "
	    "115200. Write the same on both, as said = { at = \"GP4\", baud = "
	    "115200 }. Two parts at two speeds cannot share them: move one to "
	    "other pads.\n" NOT_UNTIL));
	SMLM_CHECK(unit, refusal("need 2 Stream.reader i\x1b[1m A\x1b[2J baud=300\n"
	    "need 3 Stream.writer o\x1b[3m B\x1b[4m baud=9600\n",
	    "refused requested_whole_has_other_values\n"
	    "need 00000001\nholder 00000000\n", "0.1"));
	SMLM_CHECK(unit, says("blink.toml:3: o\\x1b[3m = \"B\\x1b[4m\": B\\x1b[4m "
	    "and A\\x1b[2J share one serial speed. This line is at 9600 baud, and "
	    "i\\x1b[1m, on line 2, is at 300. Write the same on both, as "
	    "o\\x1b[3m = { at = \"B\\x1b[4m\", baud = 300 }. Two parts at two "
	    "speeds cannot share them: move one to other pads.\n" NOT_UNTIL));
	SMLM_CHECK(unit, refusal("need 2 Stream.reader gps P1 baud=74880\n",
	    "refused requested_value_refused\nneed 00000000\n", "0.1"));
	SMLM_CHECK(unit, says("blink.toml:2: gps = \"P1\": this board cannot make "
	    "74880 baud.\n" NOT_UNTIL));
	SMLM_CHECK(unit, refusal(line, "refused requested_pin_in_use\n"
	    "need 00000002\nholder 00000000\n", "0.1"));
	SMLM_CHECK(unit, says("blink.toml:4: led = \"GP5\": heard has GP5 already, "
	    "on line 2. Give each its own.\n" NOT_UNTIL));
	/* A select that the board cannot drive at once, and a check of another's. */
	SMLM_CHECK(unit, refusal("need 3 Spi.device knob SPI mode=0 rate=1000000 "
	    "select=P1.10\n", "refused unit_check_refused\nneed 00000000\n", "0.1"));
	SMLM_CHECK(unit, says("blink.toml:3: knob = \"SPI\": P1.10 cannot be its "
	    "select: the board drives that pin through a PWM unit, so its level does "
	    "not change at once. Take another pin.\n" NOT_UNTIL));
	/* A line whose end is another than the one that its pin has. */
	SMLM_CHECK(unit, refusal("need 3 Pin.output light BACKLIGHT\n",
	    "refused requested_end_refused\nneed 00000000\n", "0.1"));
	SMLM_CHECK(unit, says("blink.toml:3: light = \"BACKLIGHT\": the board does "
	    "not take the end of this line, which says what becomes of it once the "
	    "program is over. The board's page says which end to write.\n" NOT_UNTIL));
	/* A select on a pad that is an output of another end alone. */
	SMLM_CHECK(unit, refusal("need 3 Spi.device bus SPI mode=0 rate=1000000 "
	    "select=SCREEN_DC\n", "refused requested_pad_end_refused\nneed 00000000\n",
	    "0.1"));
	SMLM_CHECK(unit, says("blink.toml:3: bus = \"SPI\": SCREEN_DC cannot be its "
	    "select: the board does not hold that pin high between two exchanges. "
	    "Take another pin.\n" NOT_UNTIL));
	/* A pad that is a part's select, as an output. */
	SMLM_CHECK(unit, refusal("need 3 Pin.output cs SCREEN_CS\n",
	    "refused unit_check_refused\nneed 00000000\n", "0.1"));
	SMLM_CHECK(unit, says("blink.toml:3: cs = \"SCREEN_CS\": this pin selects a "
	    "part on the board's SPI bus, and the part's own line names it: { at = "
	    "\"SPI\", select = \"SCREEN_CS\" }.\n" NOT_UNTIL));
	SMLM_CHECK(unit, refusal("need 3 Pulse.line sonar PULSES line=P1.11 "
	    "trigger=P2.0\n", "refused unit_check_refused\nneed 00000000\n",
	    "0.1"));
	SMLM_CHECK(unit, says("blink.toml:3: sonar = \"PULSES\": P1.11 and P2.0 "
	    "cannot both time pulses: one of them is out of the recorder's reach, "
	    "or the board drives it through a PWM unit. Take another.\n" NOT_UNTIL));
	SMLM_CHECK(unit, refusal("need 2 Radio.link link R0 select=P1.10\n",
	    "refused unit_check_refused\nneed 00000000\n", "0.1"));
	SMLM_CHECK(unit, says("blink.toml:2: link = \"R0\": the board does not "
	    "admit what the line asks for (unit_check_refused).\n" NOT_UNTIL));
	/* A speed is a serial line's: another kind's baud is a value like any. */
	SMLM_CHECK(unit, refusal("need 2 Radio.link link R0 baud=9600\n",
	    "refused requested_value_refused\nneed 00000000\n", "0.1"));
	SMLM_CHECK(unit, says("blink.toml:2: link = \"R0\": the board does not "
	    "admit what the line asks for (requested_value_refused).\n"
	    NOT_UNTIL));
}

/* A part of an I2C bus, whose address or whose speed the board does not admit. */
static void
test_refused_bus_part(smlm_unit_t *unit)
{
	static const char refused[] = "refused requested_value_refused\n"
	    "need 00000000\n";

	SMLM_CHECK(unit, refusal("need 2 I2c.device imu I2C address=104 "
	    "speed=250000\n", refused, "0.1"));
	SMLM_CHECK(unit, says("blink.toml:2: imu = \"I2C\": no I2C bus runs at "
	    "250000. Leave speed out for 100000, which every bus and every part "
	    "takes, or write 400000 where both the part and this bus do.\n"
	    NOT_UNTIL));
	SMLM_CHECK(unit, refusal("need 2 I2c.device imu INTERNAL address=25 "
	    "speed=400000\n", refused, "0.1"));
	SMLM_CHECK(unit, says("blink.toml:2: imu = \"INTERNAL\": this board admits "
	    "no part with that address there, or runs this bus at 100000 alone. "
	    "Leave speed out, and it is 100000.\n" NOT_UNTIL));
	SMLM_CHECK(unit, refusal("need 2 I2c.device chip INTERNAL address=112 "
	    "speed=100000\n", refused, "0.1"));
	SMLM_CHECK(unit, says("blink.toml:2: chip = \"INTERNAL\": this board admits "
	    "no part with that address there.\n" NOT_UNTIL));
}

/* The needs of the radio and the store, which name no device of the person's, are left out. */
static void
test_running(smlm_unit_t *unit)
{
	project_need_t needs[] = {
	    { 0, "Bluetooth.characteristic", "color", "BLUETOOTH", NULL, 0 },
	    { 2, "Pwm.output", "green", "LD2G", NULL, 0 },
	    { 3, "Pwm.output", "red", "LD2R", NULL, 0 },
	    { 0, "Bluetooth.advertisement", "advertisement", "BLUETOOTH",
	    NULL, 0 },
	    { 7, "Store.number", "best", "STORE", NULL, 0 } };
	const project_t lamp = { .needs = needs, .need_count = 5 };
	const project_t beacon = { .needs = needs, .need_count = 1 };
	FILE *f = tmpfile();

	SMLM_CHECK(unit, f != NULL);
	board_say_running(f, &(board_program_t){ .project = &lamp });
	keep(f);
	SMLM_CHECK(unit, says("Running. green is LD2G, red is LD2R. It starts by "
	    "itself whenever the board has power.\nCtrl-C ends this command and "
	    "leaves the program running.\n"));
	f = tmpfile();
	SMLM_CHECK(unit, f != NULL);
	board_say_running(f, &(board_program_t){ .project = &beacon });
	keep(f);
	SMLM_CHECK(unit, says("Running. It starts by itself whenever the board "
	    "has power.\nCtrl-C ends this command and leaves the program "
	    "running.\n"));
}

static void
test_refused_memory(smlm_unit_t *unit)
{
	SMLM_CHECK(unit, refusal(PLACES, "refused memory\n", "0.1"));
	SMLM_CHECK(unit, says("blink.toml:11: heap_space_bytes = 60000: the "
	    "program needs more memory than this board has, and this is its "
	    "largest size, for each of 4 processes.\n" NOT_UNTIL));
	SMLM_CHECK(unit, refusal("class 0 1 main\nsize 0 9000 stack_bytes\n",
	    "refused memory\n", "0.1"));
	SMLM_CHECK(unit, says("blink.toml: stack_bytes = 9000: the program needs "
	    "more memory than this board has, and this is its largest size. The "
	    "file leaves it out in the process main.\n" NOT_UNTIL));
	SMLM_CHECK(unit, refusal(NULL, "refused memory\n", "0.1"));
	SMLM_CHECK(unit, says("The program needs more memory than this board "
	    "has.\n" NOT_UNTIL));
}

/* A device whose storage takes the most is named, at its own line. */
static void
test_refused_device_memory(smlm_unit_t *unit)
{
	static const heap_class_t two[] = { { 1, 0 }, { 4, 0 } };
	static const char leaves[] = "need 2 Pin.output led D7\n"
	    "class 0 1 main\nsize 0 90000 heap_space_bytes\n";
	heap_image_t image;
	const fault_image_t *faults;

	/* As much as the largest size, with each process of its class, and less. */
	SMLM_CHECK(unit, refusal(PLACES, "refused memory\nneed 00000001\n"
	    "takes 0003a980\n", "0.1"));
	SMLM_CHECK(unit, says("blink.toml:5: lamp = \"D7\": the program needs "
	    "more memory than this board has, and of what this file "
	    "states, this device takes the most, 240000 bytes.\n" NOT_UNTIL));
	SMLM_CHECK(unit, refusal(PLACES, "refused memory\nneed 00000001\n"
	    "takes 0003a978\n", "0.1"));
	SMLM_CHECK(unit, says("blink.toml:11: heap_space_bytes = 60000: the "
	    "program needs more memory than this board has, and this is its "
	    "largest size, for each of 4 processes.\n" NOT_UNTIL));

	/* Beside the least heap of each of five processes, 40960 in all. */
	faults = heap_image_lay(&image, 16868, 8192, two, 2);
	SMLM_CHECK(unit, refusal_of(faults, leaves, "refused memory\n"
	    "need 00000000\ntakes 0000a000\n", "0.1"));
	SMLM_CHECK(unit, says("blink.toml:2: led = \"D7\": the program needs "
	    "more memory than this board has, and of what this file "
	    "states, this device takes the most, 40960 bytes.\n" NOT_UNTIL));
	SMLM_CHECK(unit, refusal_of(faults, leaves, "refused memory\n"
	    "need 00000000\ntakes 00009ff8\n", "0.1"));
	SMLM_CHECK(unit, says("This program does not fit on this board, even with "
	    "only 8 KB for the data of each of its processes (at most 5). With "
	    "fewer processes, or a smaller number of slots, it may fit.\n"
	    NOT_UNTIL));

	/* The bytes are of a refusal for memory alone. */
	SMLM_CHECK(unit, refusal(PLACES, "refused requested_end_refused\n"
	    "need 00000000\ntakes 0003a980\n", "0.1"));
	SMLM_CHECK(unit, says("blink.toml:2: led = \"D7\": the board does not "
	    "take the end of this line, which says what becomes of it once the "
	    "program is over. The board's page says which end to write.\n" NOT_UNTIL));

	/* No project file, so no line of the device: what is known of the program. */
	SMLM_CHECK(unit, refusal(NULL, "refused memory\nneed 00000000\n"
	    "takes 0000a000\n", "0.1"));
	SMLM_CHECK(unit, says("The program needs more memory than this board "
	    "has.\n" NOT_UNTIL));
}

/* The load had taken the least heap already: what else there is to change. */
static void
test_refused_shared_memory(smlm_unit_t *unit)
{
	static const heap_class_t one[] = { { 1, 0 } };
	static const heap_class_t two[] = { { 1, 0 }, { 4, 0 } };
	static const heap_class_t some[] = { { 1, 0 }, { 4, 60000 } };
	static const char leaves[] = "class 0 1 main\nsize 0 9000 stack_bytes\n"
	    "size 0 88480 heap_space_bytes\n";
	heap_image_t image;
	const fault_image_t *faults = heap_image_lay(&image, 88480, 8192, one, 1);

	SMLM_CHECK(unit, refusal_of(faults, leaves, "refused memory\n", "0.1"));
	SMLM_CHECK(unit, says("This program does not fit on this board, even with "
	    "only 8 KB for its data. Try a board with more memory.\n" NOT_UNTIL));
	SMLM_CHECK(unit, refusal_of(faults, NULL, "refused memory\n", "0.1"));
	SMLM_CHECK(unit, says("This program does not fit on this board, even with "
	    "only 8 KB for its data. Try a board with more memory.\n" NOT_UNTIL));

	faults = heap_image_lay(&image, 16868, 8192, two, 2);
	SMLM_CHECK(unit, refusal_of(faults, leaves, "refused memory\n", "0.1"));
	SMLM_CHECK(unit, says("This program does not fit on this board, even with "
	    "only 8 KB for the data of each of its processes (at most 5). With "
	    "fewer processes, or a smaller number of slots, it may fit.\n" NOT_UNTIL));

	faults = heap_image_lay(&image, 8192, 8192, some, 2);
	SMLM_CHECK(unit, refusal_of(faults, PLACES, "refused memory\n", "0.1"));
	SMLM_CHECK(unit, says("This program does not fit on this board, even with "
	    "only 8 KB for the data of each process that states no "
	    "heap_space_bytes. A smaller heap_space_bytes on line 11 of "
	    "blink.toml may help.\n" NOT_UNTIL));

	/* A small size that the file states is not what keeps it from fitting. */
	faults = heap_image_lay(&image, 16868, 8192, two, 2);
	SMLM_CHECK(unit, refusal_of(faults, "class 0 1 main\n"
	    "size 6 64 scratch_bytes\n", "refused memory\n", "0.1"));
	SMLM_CHECK(unit, says("This program does not fit on this board, even with "
	    "only 8 KB for the data of each of its processes (at most 5). With "
	    "fewer processes, or a smaller number of slots, it may fit.\n"
	    NOT_UNTIL));
}

/* Two releases that do not agree, and one that does not agree with itself. */
static void
test_refused_image(smlm_unit_t *unit)
{
	SMLM_CHECK(unit, refusal(PLACES, "refused image\n", "0.2"));
	SMLM_CHECK(unit, says("The board runs SML/M 0.1 and this smlm builds "
	    "for 0.2. Drag the file for your board, such as "
	    "smlmicro-0.2-kb2040.uf2, onto the board, or use smlm 0.1.\n"
	    NOT_UNTIL));
	SMLM_CHECK(unit, refusal(PLACES, "refused unsupported\n", "0.1"));
	SMLM_CHECK(unit, says("The board does not run what this smlm put on it, "
	    "though both are of SML/M 0.1. Please report it: unsupported.\n"
	    NOT_UNTIL));
}

static const smlm_unit_case_t	cases[] = {
	SMLM_UNIT_CASE(test_find),
	SMLM_UNIT_CASE(test_places),
	SMLM_UNIT_CASE(test_refused_device),
	SMLM_UNIT_CASE(test_refused_serial_line),
	SMLM_UNIT_CASE(test_refused_bus_part),
	SMLM_UNIT_CASE(test_running),
	SMLM_UNIT_CASE(test_refused_memory),
	SMLM_UNIT_CASE(test_refused_device_memory),
	SMLM_UNIT_CASE(test_refused_shared_memory),
	SMLM_UNIT_CASE(test_refused_image),
};

int
main(int argc, char **argv)
{
	return (smlm_unit_main(cases, sizeof(cases) / sizeof(cases[0]), argc,
	    argv));
}
