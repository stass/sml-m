# spec/page

What a page that draws a board, the worker that runs the board and the worker that has the compiler say to one another: which part each of a program's devices gets, what a part shows and what it takes from a hand, the messages, and a program in a link. Run with `ruby -I tools/strata/lib spec/page/test_page.rb`.

The program is `page.dl`, read after `spec/isa/program_text.dl`, which states the longest line that a program says. Design 51 keeps the contract. This specification is the one source of the tables: `tools/gen/gen.rb c` renders those by which the board's C places the parts and takes a hand's values into `smlm_page.h`, and `gen.rb typescript` those of the page and its workers, what each part shows among them, with a type for each message, into `page_tables.ts`.

The cases are `cases/parts.dl`, programs and the parts of their devices; `cases/exchanges.dl`, conversations of a page and a worker; and `cases/links.dl`, fragments and their readings.

## Relations and the design they come from

| Relation | Content | Design 51 |
|---|---|---|
| `constant` | The most devices of the bench, LEDs of a strip, the size of a screen's glass, the most lines of a frame, bytes of a line, of the words of `smlm` and of each text; and, derived, `link_chars`, the longest fragment | "Invariants", "A shared program" |
| `start`, `level` | The numbers that the board's module answers | "Interfaces" |
| `part`, `kind` | Each part, and the part that a device gets by its kind alone; every kind of `basis/kinds` has a row, and `none` is a contact with nothing on it | "Parts" |
| `at_address`, `at_entry`, `library` | What more tells the part: the address of an I2C device, the board's entry of a strip, of a panel and of the pins of its own LEDs, the library of a pulse line or of a PWM output | "Parts" |
| `unit`, `shows`, `showing` | The one reading of each part: its unit and its rows, each from the left, the first at the top; `showing` is the same by the part's code, for the tables | "Parts" |
| `other` | What the other board of the radio does: silent, hears or speaks, by its code | "Parts" |
| `takes`, `rest` | What a hand sets: the range, the step and the value before a hand; and the level of a button that is up | "Parts" |
| `worker`, `side`, `message`, `answer` | The messages, who sends each, which open a new number, after which the worker is of no more use, and which of the page's each of a worker's answers | "What runs where", "One build, one run" |
| `record`, `field`, `of`, `many`, `most`, `form` | What a message holds, and the bound of each list and text | "Interfaces", "Errors" |
| `activity`, `speaker`, `source` | What the program is about to do; who says a line; the two texts | "Time", "Errors" |
| `board` | The boards that are drawn, each with its letter in a link | "The drawn board" |
| `text_constant`, `link_form`, `link_marker`, `refusal` | A link's alphabet, separator and forms; what a link begins with, the form's letter and the board's; why a fragment is refused, the first reason first. A fragment with no separator is no program, and nothing is said of it | "A shared program" |

Of a case: `program`, `names_library`, `held` and the derived `placed`; `exchange`, `event` and the derived `taken`; `link`, `half` and the derived `reading`.

## Invariants

Each is a constraint with a broken variant in `test_page.rb`. A test compares the two lists, so none is without.

| Constraint | What it holds |
|---|---|
| `refined_twice`, `part_never_placed` | A device's part follows from one more thing than its kind at most, so no order between rules is needed; every part is some device's |
| `part_guessed` | No part is drawn that may be another's: where a library that the project file names draws another part than the kind does, and it names a second one of the kind, or the program holds two devices of it, none of them has a part |
| `range_disordered`, `start_outside`, `step_misses` | A control's range, with its first value on one of its steps |
| `part_idle`, `nothing_acts` | Each part shows or takes something, and `none` neither |
| `worker_unasked`, `answer_misdirected`, `opening_unanswered`, `worker_opens` | A worker speaks only to answer the page, and each run and build has an answer |
| `answer_to_nothing`, `asked_out_of_turn` | One answer for a question, in order; and one question for a frame at a time, of a program that has started. With `frame_without_bound`, which wants a bound on all that the answer holds, no program floods the page |
| `number_not_new`, `of_another_run`, `stale_taken` | Nothing of a run or a build that is over reaches the page, but for what is about the worker itself. `stale_taken` is stated apart from the rule of the taking |
| `used_after_its_end` | A worker that has said `unable` or `too_deep` gets no message more. The page takes those two whatever their number, since they are about the worker |
| `field_gap`, `record_is_message`, `record_unused`, `field_of_nothing`, `said_of_no_field`, `bound_unknown`, `words_shorter_than_a_line` | The tables of the messages are whole |
| `alphabet_not_64`, `separator_in_text`, `marker_not_a_letter` | A fragment comes apart in one way |
| `opened_unsound` | Two texts reach the editor only from a whole link of a known form, well encoded, within the bounds and in UTF-8; stated apart from the refusals |

The other constraints compare a case with what it expects, or hold the form of a case: `part_differs`, `part_unexpected`, `event_gap`, `two_workers`, `taking_differs`, `half_missing`, `half_extra`, `reading_differs`.

The rule of the taking is also checked on every conversation of up to six messages, of the board's worker and of the compiler's, that a page which keeps the rules and a worker which answers in order can have. The test works out by itself which answers such a page takes, and that it knows of its last run or build how it went once nothing is on its way.

## What is abstracted away

- The models of the parts: how a screen's bytes become dots, and a slider's value pulses.
- Time. How long a page waits for an answer before it ends a worker is the page's alone, and so is the time of a frame. An answer that never comes is no finding. A worker that fails in a way of its own, and not by the depth of a program, says so by the browser's error event and by no message; the page ends it as after `too_deep`.
- What the bytes of a fragment are. A case states of each text what decoding it and expanding it would give. A text comes back as it went in, so a reader keeps a byte order mark, which a browser's decoder of UTF-8 drops unless it is told not to.
- Which call of the board's module gives what a message holds.

## Findings

- **A device has no library.** The design had the build tell the library from the type of the field. The type of a library for a device is a transparent second name (`type sensor = Pulse.line`), and neither the build nor an image keeps it. The simplest reading is taken: the libraries are those that the project file names, and a pulse line has a part where one of its kind's stands there alone and the program holds no second pulse line. The design says so now. So a program with a thermometer and a distance sensor has a part for neither, and a line that a program drives itself is drawn as a thermometer if its project file names that library and does not use it. The compiler's module gives the list of names, as it read them (tracker `page_library_of_a_device`).
- **A buzzer.** By its kind it is a PWM output, and so a light. The design left open whether it is a part of its own. It is now, by the library `tone`, with the pitch as what it shows. For that the rule of the libraries had to say what a kind that has a part of its own gives where the project file names no such library: that part (`doubtful`).
- **A button with no pull.** The design had its level from the pull that the project file states, which may be `none`. Taken: the resistor is the button's own, to ground, so it is low until it is pressed.
- **A white LED.** A strip of LEDs with a white part gets colors of four bytes. The picture is told three, in each of which the model has the white.
- **How long a strip may be.** The board bounds it, in `runtime/ports/rp2/board.h`. `strip_leds` states the same number, as the most that a reading of a strip holds. The table of the drawn board is made of that header's rows, and the page's port does not compile where the two numbers differ.
- **More devices than the bench has room for** are counted in `left_out` and have no part. The drawn Pico has none: a GPIO is one device's, and its one I2C bus, on two of them, has four at the most, which its table says and its port checks against `bench_devices`.
- **Where a diagnostic is.** The design has the page mark the line and the columns by numbers. The messages have a place for them, `marks`, which may be empty: a diagnostic may be about no place, or about one in a library, which the visitor does not see. The modules give the numbers beside the text. A column is one of bytes, as `smlmc` counts them, and 0 stands for the end of a line, which the compiler knows without the text.
- **What a program's files are called.** The words of a diagnostic name them, and the message `build` had the two texts alone. It has `name` now, which the page chooses and no visitor.
- **Two facts that are about a worker.** The design has every answer of an older number dropped. That a program ended the compiler's stack, or that the browser cannot run the compiler, has to be heard even so, or the page waits for a worker that is of no use. The design says so now.
- **What a run ended for** (`SMLM_RUN_`) is not among the numbers here: the wake time alone tells the worker's loop what to do next, and gives the `activity` that the page shows.
- **What the words need of a project file.** The message `run` had the image and the libraries, and then a fault says the number of its process and a refused load no line. It has `places` now, what the board's module takes of the project file, and `built` gives it.
- **The words of a refused load** may be longer in the module's room than `words_bytes`. The worker cuts them there, and marks a line that is cut.
- **An image too large for the board** gets no room, which is no answer of a start. The worker says `no_memory`.
