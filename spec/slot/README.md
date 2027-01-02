# spec/slot

The app slot of a board's flash and what the ready-made firmware says about it: the slot's place and capacity on each chip, the header in the slot's first erase unit, the states that unit puts the slot in, the place of the identity line in the firmware's flash, and the lines of the firmware's report with the order they stand in; and, for a board whose chip has no loader of its own, the lines that load it over its serial port, the states of its load mode and the mark that brings a start into it; and the lines that carry what a program says. Run with `ruby -I tools/strata/lib spec/slot/test_slot.rb`.

The program is `slot.dl`, and `loader.dl` over it for the serial port, whose cases are `cases/arrivals.dl`; the cases of the header's unit are `cases/units.dl` and those of a report's order `cases/reports.dl`. `text.dl` over both, with `program_text.dl` of `spec/isa`, has what a program says (design 39); its cases are `cases/text_reports.dl` and `cases/text_lines.dl`, and the texts of `said_texts.rb`, whose cuts its test and the firmware's writer are both held to (`tools/gen/text_vectors.rb`). `ram.dl` over these three, with `console_service.dl`, has the one board whose slot lies in RAM (design 40); its cases are `cases/ram_arrivals.dl`. **A header of that board's own is made from these two with the others** (`gen.rb banglejs2`, the same name `smlm_slot.h`), so what the other boards' firmware and `smlm` have is as it was. Design 28 keeps the contract: who writes the slot and in which order, what the firmware does with each state, and what `smlm` tells a person. `tools/gen/gen.rb` renders the tables into `smlm_slot.h`, for the firmware and for `smlm`: the constants, the header's offsets and its one writer (`smlm_slot_put_header`), and the lines with their fields, forms and order; and of `loader.dl` the loader's constants, its lines, the mark's layout and kinds, and the reasons of a reset. The readers over them are `runtime/src/slot_header.c`, `runtime/src/slot_report.c` and `runtime/src/loader_line.c`. The states, the refusals and the starts are not tables of the firmware: `tools/gen/loader_vectors.rb` renders them as test data, which the C must agree with.

## Relations and the design they come from

| Relation | Content | Design 28 |
|---|---|---|
| `constant` | The slot's format number, the header's magic, the byte that erased flash reads as, the bounds of a line and of the processes and names of a report; and, derived, each chip's addresses and capacity | "The slot", "What the firmware says" |
| `text_constant` | The constant start of the identity line of this format, for the firmware that keeps the line in flash | "What the firmware says" |
| `header_field`; `layout`, `field`, `header_offset` | The header's fields in order; their offsets and the header's size are derived | "The slot" |
| `chip`, `chip_figure`, `erase_way` | Where a chip's flash is mapped, the smallest flash of a supported board, the erase unit and how a unit is erased, the write block, and the place of the slot | "The slot" |
| `store_range` | The range behind the slot where a board keeps values without power: its offset and its count of erase units. A chip that has one gets its address and count for the C. The RP2040 alone has one, made for the flash of a Pico and a Pico W; how the flash of another of its boards wears is not read | Design 42, "Where the range lies, and what a command does to it" |
| `keeps_rows`, `rows_range`, `store_end`, `behind_store`, `free_end` | The range behind the store's where a board keeps rows: derived, and for the C its address, units and bytes | Design 23, "The flash, range by range" |
| `rows_act`, `rows_request`, `in_rows`, `may_ask` | What a command may ask the chip's own loader for in that range; the cases are `cases/rows_requests.dl` | "The commands" |
| `slot_bound` | The most bytes that any board's slot takes, derived from the chips. The compiler has it (`Slot.greatest_capacity`), for the sounds of a project file: it converts them before a board is known | Design 8, "Sound files" |
| `identity_place`, `kept_range` | On a chip with a loader of its own, the bytes the chip fixes at a firmware's start and the place of the identity line; the ranges of a chip's flash that belong to the firmware, to Zephyr's storage and to pico-sdk's Bluetooth | "What the firmware says"; design 30, "Flash" |
| `mapped_flash`; `esp32s3_board`, `flash_mode` | The page by which a firmware gives the slot's flash a place in the address space; the boards with an ESP32-S3 by the name in their identity line, each with its flash's size, which the chip's loader is told, and its mode. The slot's place is the chip's, the size and the mode a board's. The rows are the emulated board's and the T-Deck's: a board has a row when its firmware is made. The T-Deck's mode is one in which every part of four data lines reads | Design 33, "Memory", "The slot and the ROM's loader" |
| `loader_constant`, `serial_chip` | The bytes of a frame, the bounds of a line each way, the report's interval, the load mode's deadline; the chips loaded over their serial port, with the port's rate | "The loader over a serial port" |
| `loader_alphabet`, `shape`, `word_of`, `loader_line`, `loader_field`, `field_name`, `loader_line_field`, `names_board`, `opens_report`, `loader_longest` | The request, the four frames, the loader's three lines and the line that opens the report of a result: their fields, forms and longest length | "The frames", "One number for a command" |
| `header_write`, `load_wire` | The header with its fill, in whole write blocks; the characters and the time of the largest load | "The frames", "Costs" |
| `loader_state`, `admits`, `request_outcome`, `leads`, `after_failure`, `refused_in`, `refusal`; `arrival`, `dropped`, `judged` | The load mode's states with the lines each admits and where they lead, what is dropped, the rules that refuse a frame, and the judgment of a frame by them | "The frames" |
| `mark_field`, `mark_offset`, `mark_kind`, `reset_reason`, `mark_taken`, `start` | The mark's bytes and kinds, and how a start goes on for each reason of a reset and each mark | "The request and the mark", "When the firmware fails" |
| `slot_state`, `decided`, `unit_erased`, `holds_header` | The three states and the bytes of the header's unit that give each | "The slot" |
| `alphabet`, `form`, `app_state`, `process_state`, `yes_or_no`, `store_state`, `state_word` | The forms of a field | "What the firmware says" |
| `line_kind`, `field_of`, `line_field`, `longest` | The lines, their fields in order, and the longest line of each kind | "What the firmware says" |
| `of_radio`, `opens_radio` | The lines of a firmware with a radio, and the two of them that may come first | "What the firmware says"; design 31, "The firmware's part" |
| `opening`, `closing`, `state_line`, `follow`, `line_order`, `repeated`; `taken_whole` | The order of a report's lines, and what bounds a line that repeats; whether a case's report is whole | "What the firmware says", "At power on" |
| The kind `failed` | What stands behind the slot's state in a start that follows the firmware's own failure and loads no program, whatever the slot holds | Design 33, "The watchdogs" |
| `unread_line` | The line that stands in place of the slot's state where the board's flash is smaller than the firmware needs, and nothing of the slot is read | Design 33, "The slot and the ROM's loader" |

| Rule | What it refuses |
|---|---|
| `header_gap`, `header_past_unit` | A header field with no offset; a header larger than its erase unit |
| `slot_unaligned`, `capacity_unaligned`, `capacity_empty`, `slot_past_flash` | A slot that is not whole erase units inside the smallest flash |
| `store_unaligned`, `store_before_slot_end`, `store_past_flash`, `store_without_second_unit` | A store's range that is not whole erase units behind the slot's capacity, which would share a unit with a program or the firmware; one that ends past the smallest flash; one of a single unit, whose erase would take the newest values |
| `slot_off_page`, `mapped_chip_unknown` | A slot that does not begin at a page of the mapping, on a chip whose firmware maps it; a mapping of a chip without a row |
| `board_flash_short`, `board_words_long` | A board with less flash than the smallest that its chip's slot is held inside; a board's name that no identity line can carry |
| `unread_line_out_of_place`, `unread_with_state` | A report that cannot say that the slot was not read, and one that says so and then what the slot holds |
| `slot_over_kept`, `unit_not_blocks` | A slot over the firmware's range or the storage partition; an erase unit that is not whole write blocks |
| `identity_over_start`, `identity_past_unit`, `slot_over_identity` | An identity line over what the chip fixes at the start, past the firmware's first erase unit, or inside the slot |
| `state_differs`, `state_not_one`, `present_past_flash`, `magic_reads_erased` | A case decided otherwise than it states; a unit of no state or of two; a present header whose image ends past the flash; a magic that erased flash reads as |
| `number_not_fixed`, `state_word_long`, `state_without_words` | A number of no fixed width; a state its form has no room for; a form of states with none |
| `identity_start_long` | A format whose digits the identity line's constant start does not write |
| `tag_not_letters`, `field_gap`, `text_not_last`, `line_bound_short` | A tag that is not 1 to 16 lower-case letters; a gap in a line's fields; text that is not a line's last field; a line that fills the reader's room, so that a cut line could read as whole |
| `line_unreached`, `line_never_closes`, `opening_follows`, `line_after_close` | A line no report holds; one that leads to no end; a second opening line; a line after the closing one |
| `repeat_unbounded`, `repeat_without_bound` | A line that may repeat without a count; a count with no figure |
| `whole_differs` | A case's report taken as whole otherwise than it states |
| `state_unsaid`, `state_line_out_of_place`, `second_line_no_state` | A state that no line says; a state's line elsewhere than second; a second line that says no state |
| `serial_chip_unknown`, `shape_unknown`, `word_long` | A serial chip or a field's form that nothing states; a word its form has no room for |
| `line_unchecked`, `line_unnumbered`, `loader_field_gap`, `loader_text_not_last` | A line without its check or its number in their places; a gap in its fields; text that is not last |
| `loader_tag_not_letters`, `tag_taken` | A tag that is not 1 to 16 lower-case letters; one that a line of the report has, whose echo would then be a line to the board |
| `frame_bound_short`, `answer_bound_short`, `report_line_longer` | A line that fills the reader's room, on either side; a line of a report longer than the computer's reader of the port holds |
| `opens_as_another`, `opens_without_board` | A report of a result that opens in another place than the identity line's, or does not say the board |
| `header_not_blocks`, `data_not_blocks`, `data_not_groups` | A header's write that is not whole write blocks; a full frame that is not whole write blocks, or whose base64 needs padding |
| `deadline_short` | A deadline under twice the wire's time of the largest load |
| `line_undecided`, `line_decided_twice`, `admits_an_answer`, `request_not_admitted`, `unasked_takes_frame` | A line that a state neither admits nor refuses, or both; a loader that admits its own answers, refuses a request, or takes a frame without a number |
| `request_undecided`, `own_request_enters` | A mode that says nothing of a request; a late request that stops the program its own command started, or a transfer |
| `leads_nowhere`, `failure_keeps_transfer` | A line that is taken and leads to no state; a transfer that goes on after a failed erase or write |
| `data_without_begin`, `end_before_last_byte` | A state that writes before begin, or a header over a part of an image |
| `verdict_differs`, `verdict_not_one` | A case's frame judged otherwise than it states, or by two rules |
| `start_not_one`, `mark_after_other_reset`, `load_mode_unasked`, `watchdog_starts_normal` | A start that goes no way or two; a mark taken after a loss of power or a reset by hand; a load mode that nothing asked for; a failure that starts the program again |

Of `text.dl`, with the design's section 39:

| Relation | Content | Design 39 |
|---|---|---|
| the rows of `line_kind`, `alphabet`, `form` and `field_of`; `text_mark`, `of_program`, `text_room` | The text line and the bare count: check, number, slot, and a text with the mark that says whether it is whole | "The wire" |
| `printable`, `named_escape`, `spelling`, `console_byte` | The one spelling of every byte, and the bytes that the console carries | "The wire" |
| `request_byte`, `loader_bound` | The byte ahead of the request's tag, and the room of the reader that takes the request alone, the byte counted | "The wire", "What stops an echoed request" |
| `said_text`, `said_byte`, `looks_back`, `begins_near`, `cut_falls`, `record_shows`, `line_fits`, `line_shows`, `mark_of` | Where a record and a line cut a text | "Records, the queue and numbers", "What the ready-made firmware does" |
| the rows of `follow` and `repeated`, `report_texts` | The place of the lines in a report of an app with a queue, and the most records that a queue holds | "What the ready-made firmware does" |
| `report_share`, `longest_report`, `report_wire`, `loader_bound` | The most bytes of a report, and their time at the rate of each port; the longest of these is what `smlm` waits by | "Costs" |
| `heard`, `believed`, `expects`, `says`, `shows` | What a reader takes from the lines that it reads, and what it says is missing | "The wire", "What `smlm` shows" |

| Rule | What it refuses |
|---|---|
| `text_unchecked`, `text_unnumbered` | A line of what a program says without its check or its number at their places |
| `text_line_not_the_room`, `plain_record_cut` | A text line that is not the longest the port's reader holds; a line that would cut a record of plain text |
| `spelling_off_the_line`, `spelling_begins_another` | A spelling with a byte that is no printable ASCII; one that a reader could take for the beginning of another |
| `request_byte_on_the_console`, `request_byte_near_the_console` | A byte of the request that the board sends, or that one changed bit makes of one that it sends |
| `shown_differs` | A text cut elsewhere than its case states: within a character, short of the bound, or too far back in bytes that are no characters |
| `rest_believed` | A reader that takes what stands before the first newline for a line |
| `text_line_over_its_record`, `report_share_unstated` | A line longer than the bound of a report counts it; a line of a report that the bound leaves out |
| `words_differ`, `words_unexpected`, `text_unaccounted` | A loss or a start that a reader does not say, or says wrongly; texts that are neither shown nor said to be lost |

Of `ram.dl` and `console_service.dl`, with the design's sections 28, "A slot in RAM", and 40:

| Relation | Content | Design |
|---|---|---|
| `ram_slot`, its rows of `chip` and `kept_range`, `ram_mark` | The board, the place of its slot and of its mark, and what of the RAM a start writes, the maker's loader included | 40, "Loading a program" |
| `hold_ms`, the row of `brought_by` | The hold that opens a load start, and the word for it in the opening line, whose number the firmware drew | 40, "Loading a program" |
| the row of `dropped`, `link_end` | That no request is obeyed, and where the end of a link leads | 28, "A slot in RAM" |
| `ram_start`, `program_source`, `ram_program` | How a start goes on by its mark, and whose program it runs by the slot's state | 28, "A slot in RAM"; 40, "Loading a program" |
| `ram_board` and the console's three rows of `text_constant` | The name by which `smlm` looks for the board, and the identifiers as text for the program that carries its lines | 40, "Loading a program" |
| `console_identifier`; `console_serves` | The console's identifiers; which characteristic each start serves | 31, "The firmware's part"; 40, "Loading a program" |

| Rule | What it refuses |
|---|---|
| `unit_below_frame` | A unit in which the loader would not write, so that a load start would fail at once |
| `mark_missing`, `mark_over_kept`, `mark_over_slot` | A mark without a place, or at one that the firmware, the maker's loader or the slot writes |
| `link_end_undecided`, `link_keeps_transfer` | A state that says nothing of a link's end; a transfer that a second link goes on with |
| `ram_start_undecided`, `load_start_unopened`, `load_start_runs`, `slot_read_without_load` | A mark that says nothing of the start; a load start that no button opened; one with a program beside it; a slot that is read in a start that no load ended |
| `console_reads_outside_load`, `console_side_unnamed` | The characteristic that takes bytes outside a load start; one without an identifier |
| `console_identifier_not_drawn` | An identifier of another length, or of the kind that is derived from names |

The tests break each rule by an edit of the specification, listing everything the edit breaks, and plant three faults in the decision (a length that nothing bounds, a unit called erased for its header's bytes alone, an erased unit that is foreign as well) and two in the order (a damaged image that runs, a second name refused). The cases use every pair of lines that the order allows, those of a radio's line behind every line that may end a report made from the other cases, and the names of the rules and faults that other specifications state are held to the field that carries them.

## What is abstracted

A unit's bytes are what the decision looks at: the header's fields, and whether the bytes after the header are all erased. The digest's comparison with the image is the loader's. Time, the pieces a stream arrives in, and when the firmware writes a report are the implementation's; the host tests of the readers cover the bytes. That process lines ascend by slot and that `more` stands only after the most of them is the reader's to check, over values that a case's kinds do not carry.

## Choices this specification makes

- **One number for the whole format.** `format` stands in the header and in the identity line, and changes with what a writer must know before it writes: the slot's place, its capacity or the header. The identity line keeps its shape in every format.
- **The whole unit counts.** Erased flash follows a present header, and a unit with any other byte is foreign, so each state has one form.
- **An image of no bytes is present.** The loader refuses it by its own rules, so the decision has no lower bound of its own.
- **A line's tag says the state or the outcome,** rather than a field of it, so the order of a report is one relation over tags, and a line that contradicts another has no place: a process that never ended has no line about its end, and a holder needs a need.
- **An escalation is a state of the app** (`escalated`), beside the plain stop, so it cannot stand with any other state.
- **A fault's callers are at most `report_callers`,** the innermost first, one for each run of equal ones.
- **A radio's lines stand last,** before the closing one, since they hold whatever the slot has. The first says that the radio has not started (`silent`) or that it has (`started`), so a report without one is of a firmware that has no radio. `silent` does not say why: nothing asked for the radio, or it could not start, or it is still starting, behind which the next report says `started`; and `smlm`, which holds the image, knows whether the program has anything of the radio. What only a started radio does has no place after `silent`. `connected` holds until the connection has ended for the firmware too, whose advertising then starts again. `advertises` and `connected` exclude each other, as the firmware does not advertise while a phone is connected; a firmware that did both would add a pair.
- **The default name's end is four digits,** the number whose upper-case digits the name shows (`spec/bluetooth`), and stands with `started`, since the name is only on the air then.
- **`more` counts at least one process,** and stands only after `report_processes` of them.
- **A process is `live` whether it runs or waits.** Which of the two changes at every turn, and each change would be cause for a report.
- **The capacity is 256 KiB at 1 MiB** on the RP2040: four times the largest image expected, inside the Pico's 2 MiB, with 1 MiB below it for the firmware. The RP2350's is the same, in 4 MiB, and one for both kinds of its cores.

- **The RP2040's store has sixteen units at 0x141000,** directly behind the slot, to 0x151000. The slot ends there and the smallest flash, the 2 MiB of a Pico, at 0x200000, so 191 units are free; the rows' range takes 173 of the 175 behind the store's. More units are a longer life and a shorter pace: with all of them the pace of design 42 is about a second and not 13. What they cost is time: a start reads the whole range, 64 KiB with sixteen units and 764 with all, and clearing it erases every unit, at the sheet's times 0.7 s and at the longest 6.4 s with sixteen, 8.6 s and 76 s with all. Behind the slot and not at the end of the flash, since pico-sdk has its Bluetooth storage in the flash's last two units (design reference H18).
- **Nothing else that serves a Pico writes the store's range by itself.** `smlm run` and `smlm stop` hold every range that they give `picotool` to the slot, and `picotool` erases the whole units of that range alone; a UF2 file changes the units that its blocks lie in, which are the firmware's and the slot's first; the ROM writes what it is told to and keeps nothing in flash. `picotool erase` without a range, and another system's firmware, can take it.
- **A store's range, the rows', the store's line and the rows' line leave `format` as it is** while neither a firmware nor `smlm` holds them. From the first that does, a change of a place, a count or the line is a change of what a writer must know.
- **The rows' range is derived,** from the store's end to the first range of something else or the flash's end, so that no unit between them is without an owner. On a Pico these are 173 units from 0x151000 to 0x1FE000, where pico-sdk's Bluetooth keeps its keys on a Pico W. A Pico's firmware leaves them alone too: one firmware serves both.
- **A request to the chip's own loader** is a read of whole units or the erase of one unit, each inside the rows' range. In which order a clear asks for the erases, and when it stops, is the model's (`spec/tla/Rows.tla`).
- **The store's line states the pace,** the one number of a board's own part that a person is told: the computer then has no table of which board has which flash. Its state is one word and no count, so it is cause for a report three times at the most.
- **The rows' line has four fields** and not a line for each fact: what it says is of one moment. That the board is full is a field of its own, since the room that is left is no cause for a report.
- **The capacity is 256 KiB at 0xC2000** on the nRF54L15, the start of the second image partition of Zephyr's map, which ends at 0x174000, where the storage partition begins. The storage partition and the range below the slot are `kept_range`.
- **A chip added leaves `format` as it is.** What a writer of this format knows of the other chips still holds.
- **The check is a line's first field,** since a line that names the board ends in text.
- **A line's tag has one meaning on the port,** so `end` is spelled `publish` and the report's last line keeps `end`.
- **The nRF52840's slot** is the same length at 0x76000, the start of the second image partition of Zephyr's map of the Dongle. The ranges it shares nothing with are the firmware's, Zephyr's storage and the delivered loader's; a block is a word of four bytes.
- **The nRF52833's slot** lies at 0x58000, behind 352 KiB for the firmware, and its capacity is what is left below the storage partition of Zephyr's map of the micro:bit V2, 132 KiB. The flash has 512 KiB, so it is the one chip whose capacity is not 256.
- **A frame brings 384 bytes:** 24 write blocks of the nRF54L15 and 128 groups of base64, so only the last frame has padding. The largest load is then 396,140 characters with its answers, 4.0 s at the nRF54L15's 1,000,000 baud; what longer frames would save as measured is in design 28, "The rate".
- **A data frame may be shorter than the most,** if it is whole write blocks or ends the image: the loader keeps no part of a block between frames.
- **The refusal `memory` has no case,** since a frame's fields do not decide it.
- **The console's rate is a column of `serial_chip`:** the nRF54L15's board is qualified at 1,000,000 baud (design 28, "The rate"), and the deadline is held against that rate. The board's test firmware, through which nothing is loaded, has a rate of its own. The nRF52840's board has a USB console, which carries no rate: its row states the number that `smlm` sets, the usual one, and the deadline is held against it although USB is faster. The nRF52833's board has a serial line at the usual rate, which is not measured. A second board with the nRF54L15 and another rate would give the relation a board's column.
- **The count is said in every report of an app with a text queue,** also where it is 0, so a report without it is one of an app without a queue, and no reader asks the image.
- **A line shows a mark ahead of its text,** `=` or `+`, so an empty text and one that begins or ends with spaces read as they are, and a plain terminal shows which lines were cut.
- **The request's byte is 0x95.** Printable ASCII and the newline leave the control bytes and the upper half. Each control byte is one bit away from a printable one; a byte whose two upper bits are 10 and whose third is 0 is two bits away from all of them.
- **A byte of a text has one spelling,** so a reader refuses `\x41` and every escape that it does not know: such a line was not made by the firmware's encoder.
- **The longest report is a bound.** It counts lines that exclude each other, and four bytes of line for each byte of a full queue's ring, which `text_line_over_its_record` shows to be enough for texts of every length: 14,278 bytes, 1.24 s at 115,200 baud. `smlm` waits longer than that for a report; a reader that begins to listen within one can need the rest of it, the interval and the next (tracker `listen_time_with_texts`).
- **A reader expects 0 first,** so whoever listens late is told how many texts were said before.
- **A slot in RAM has a row in `chip` under its board's name,** since its chip has another slot in flash on another board. Its columns of the flash say the RAM; its unit is 512 bytes for the header alone, since the loader takes none below a data frame, and a write has no block, so a frame may end anywhere.
- **The capacity in RAM is 65,024 bytes,** 64 KiB with the header's unit, for images of up to 60 KB, and the firmware keeps the 176 KiB below. The largest load is 170 data frames, whose characters with their answers have to pass at 1.7 KB a second to take half of the deadline; what Bluetooth carries is not measured.
- **`button` is a third word of the opening line,** and not `request`, since a computer has to know that the number is not its own. The word is in that board's firmware and in an `smlm` that serves it; no other board says it.
- **`dropped` alone says what becomes of a request in RAM's load start.** The rows of `admits` and `leads` for a request are of the boards that have one.

## Findings

1. **A whole report had no end.** Design 28 let a line follow on a later pass and had `smlm` wait for "a whole report", with nothing to tell one from a part. Resolved: a report closes with a line of its own, and says what held at its first line, so it always ends and never mixes two states; design 28 says so.
2. **The processes had no bound.** Design 28 bounded the report in count and had a line for each process slot, whose number the image chooses. Resolved: `report_processes` lines, then the count of the rest; design 28 says so.
3. **A cut line ran into the next report.** A report for a console opened anew, behind part of a line, would lend that part to its identity line. Resolved: a newline goes before the identity line on the console; design 28 says so.
4. **A process's state changes at every turn.** Design 28 reported section 14's state, which tells running from waiting, and wrote a report at each change of what it says. Resolved: `live` covers both, and since an app that spawns changes its slots as often as it likes, changes are said at most once in an interval; design 28 says so. The interval is the firmware's.
5. **Bytes after a header.** Design 28 called a unit present for its header alone, and foreign for "anything else". Resolved: erased flash follows the header; design 28 says so.
6. **A command could not go on after a reset amid its load.** Design 28 had `smlm` start over with begin, which only a loader of the same number answers: after the load mode's deadline, the watchdog's reset or an end that was carried out, each begin fell on deaf ears; and with one answer late, each later one answered an earlier try. The model `spec/tla/Loader.tla` shows both. Resolved: `smlm` starts over with the request, which every start answers, and a normal start drops a request of the command it has ended (`request_outcome`); design 28 says so.
7. **A result could go unheard.** After an end that was carried out, `smlm` could be waiting for another line while the board reports the result. The same model shows it. Resolved: the report with the command's number ends the command whatever `smlm` waits for; design 28 says so.
8. **The dropped, the damaged and the failed.** Design 28 did not say what becomes of a frame with another number or of one in a load mode without a number, answered a damaged frame in one place and dropped it in another, and named no state after a write that fails. Resolved: the first three are dropped without an answer, and a failed operation ends the transfer; design 28 says so.
9. **The identity line had no place for a number.** Design 28 kept the line's shape and also had it carry a number. Resolved: `opening` and `result` are lines of their own that end in its fields; design 28 says so.
10. **A refusal named the offset expected,** which `smlm` starts over without reading, and which does not exist before begin. Resolved: it names its rule alone; design 28 says so.
11. **Several reasons for one reset.** Design 28 sent a start after the watchdog's reset to the load mode and said nothing of one that the chip records beside another reason. Resolved: a loss of power and the reset pin come first, then the watchdog, then software alone; design 28 says so.
12. **A begin erased the whole image.** Design 28 had begin erase the image's units on a memory that needs it, up to 64 of them before its answer, which outlasts a watchdog on a memory that is slow to erase. Resolved: a data frame erases a unit just before its first bytes; design 28 says so.
13. **An answer that found no room was lost.** Design 28 repeated the opening line at an interval and said nothing of an answer due while that line goes out; dropped, as the model may do with any answer, it would cost the transfer about once in seventy frames at the slowest rate. Resolved: the last answer waits for the line before it; design 28 says so.
14. **A record's bound was to follow from its line.** Design 39 derived it from the console's line, which has room for 117 bytes of plain text, so a change of a field on the wire would have changed what a program can say on a computer. Resolved: the bound is a figure of its own, 100, and this specification refuses a line without room for it; design 39 says so.
15. **An app that has said nothing.** Design 39 had every report state the count, and the probe left out a count of 0, which a reader could not tell from an app without a queue. Resolved: the count is always said; design 39 says so.
16. **The writer's cut.** Design 39 said that a text cut by its escapes is marked, and not where it is cut. Resolved: between two characters, as the record's; design 39 says so.
