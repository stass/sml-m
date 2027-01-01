# spec/store

The values that a board keeps without power: the bytes of a snapshot, format 1, with its entries and its turn; the key of a value; the bounds of a program's values, of a save and of the range; and each range's erases with the pace derived from them. Run with `ruby -I tools/strata/lib spec/store/test_store.rb`.

The program is `store.dl`, loaded over `slot.dl` of `spec/slot`, which places each chip's range and states its units' and its flash's bytes, so neither is repeated here, and over `kept_page.dl`, which has what a slot shares with a page of the rows (`spec/rows`): its bytes, the fill, the check, the widths, and how offsets follow from the order of fields. Design 42 keeps the contract: when a save begins, what it writes, which snapshot counts, what a cut can leave. The order of the operations, the turns among them, is the model `spec/tla/Store.tla`. `tools/gen/gen.rb` renders the tables into `smlm_store.h`, with a function that stores and one that reads each of the two heads, and into the OCaml module `Store`.

A slot has 256 bytes: a head of 12, 244 for the entries, and a fill of erased bytes behind them. An entry is 10 bytes and its value, so a snapshot takes 17 numbers, or one value of 234 bytes.

| Head, at | Entry, at |
|---|---|
| 0: the check, 4 | 0: the key, 8 |
| 4: the format, 2 | 8: the kind, 1 |
| 6: the bytes of all entries, 2 | 9: the value's length, 1 |
| 8: the turn, 4 | 10: the value |

## Relations and the design they come from

| Relation | Content | Design 42 |
|---|---|---|
| `store_constant` | The format, the bytes of a slot, the fill, a number's bytes, the two times of a save; and, derived, the room of the entries, the longest value, a key's bytes, the greatest turn, the units of a range, the slots of a unit, the allowance and each pace | "The snapshot", "The range", "When a save begins" |
| `part`, `width`, `says`; `stands`, `kept_layout`, `kept_field` | What the head and an entry say, in their order; their offsets and sizes are derived | "The snapshot" |
| `value_kind` | The kinds and their numbers in an entry | "A kept value" |
| `counts` | The most that each count in a snapshot comes to | "The snapshot" |
| `found`, `length_at`, `begins`, `whole`, `judged` | What a reader meets in a slot, where its entries begin, and whether it is whole | "The range" |
| `store_text`, `key_of`, `keyed_text` | The separator, and keys by the names | "Whose values" |
| `kept_entry`, `example` | One snapshot in bytes | "The snapshot" |
| `program`, `line`, `takes` | Programs by their values' greatest lengths, and the bytes that these take | "The snapshot" |
| `wear_figure`, `life`, `unit_erases`, `range_writes`, `pace` | The life, the erases that a maker's sheet states for a unit, the writes of a range in its life, and the powered time that earns one | "When a save begins", "Costs" |

| Rule | What it refuses |
|---|---|
| `position_left_out` | A field without an offset |
| `check_not_first` | A check with bytes before it, which it would not cover |
| `count_past_its_field` | A count that its field cannot hold |
| `whole_differs` | A case judged otherwise than it states |
| `entry_past_the_slot` | A reader that goes on behind the slot's end |
| `length_unstated` | A case that leaves out a length which the reader comes to |
| `separator_in_name` | A name with the separator, by which two pairs of names could have one key |
| `number_of_another_width` | A number's line of another length than a number's |
| `values_past_the_slot`, `values_within_the_slot` | Values said to fit one snapshot that do not, and the other way round |
| `unit_not_pages`, `page_not_blocks` | A unit that is not whole slots; a slot that is not whole write blocks |
| `range_without_erases`, `erases_without_range` | A range whose wear is not stated; wear of no range |
| `pace_wears_out` | A pace under which ten years of power take more writes than the range has: one written by hand, or rounded down |
| `pace_past_the_least`, `pace_not_steps` | A pace longer than it has to be; one that is not whole seconds |
| `turn_runs_out` | A range that takes more saves in its life than there are turns |

A second count of units is no rule's: `range_units` has one value, so it is a duplicate.

## Choices this specification makes

- **The check covers the whole slot,** the fill too. A reader has one pass of one length, and uses no length before the check holds. It stands first, so what it covers is one run of bytes.
- **The format stands in every snapshot,** and a slot of another format is not whole. It changes with the derivation of a key as well, since the entries of another derivation are nobody's.
- **Neither erased flash nor zeros are a snapshot:** neither reads as this format.
- **A key is the first eight bytes of a SHA-1,** which `smlmc` has already for Bluetooth's identifiers, over the project's name, `/` and the value's name. No file's name and no field's name has a `/`. Of a hundred names on one board two share a key once in some 10^15 boards, and the key keeps nothing secret.
- **An entry that no line admits leaves a slot whole:** one of a kind that this release does not know, or a number of other than four bytes, which a checked snapshot can still have. It is carried along like any other program's and handed to no value.
- **The pace is a chip's** while every board of that chip with a range has one flash part (tracker `store_pace_by_chip`).
- **Turn 0 is no save's.** A writer that found no snapshot stands at 0, so its first save has 1 by the rule of every save. Foreign bytes that state 0 are a snapshot like any.
- **A range takes 25,600,000 saves in its life on a Pico,** one for each slot of each erase, which is 0.6 percent of the turns. Only a range that began with foreign bytes can come to the greatest turn.
- **A pace is whole seconds,** and is given in milliseconds like the two times. Ten years are of 365.25 days. On the Pico the exact quotient is 12.33 seconds.
- **A range has a row in `unit_erases` when `spec/slot` places it.** The figure is the count of fillings of a unit, each of one write to each slot: on a part that wears by more than one erase for a filling, as the nRF54L15 does, the row is what is left.

## What it leaves out

Which snapshot is the newest, what a save puts into the sequence, and what a start hands to a value are the model's. That no line admits a value of no bytes alone, and that a program has no key twice, are the build's and the load's to refuse. The host's file is the same snapshot (design 21); its steps are the host's.

## Findings

1. **The slots of a unit shared a turn.** Design 42 had each erased unit take a turn. Resolved before the layout: each save takes one, which the model bears out and 32 bits hold; design 42 says so.
2. **What a whole slot says of its format.** Design 42 named a format number and called a slot whole by its check and its lengths. Resolved: it also states this format; design 42 says so.
3. **Eighteen numbers.** Design 42 gave a slot "some eighteen". With the lengths and the kind in bytes of their own it takes 17; design 42 says so.
4. **Rounded up to what.** The plan rounded the pace up to the clock's step, and the boards' clocks have steps of their own; the design's figures, 13, 124 and 247 seconds, are whole seconds. Resolved: whole seconds; design 42 and the plan say so.
5. **The units of a range stand in two sections.** Design 42 gives `spec/slot` the range and this specification its bounds. Resolved: the count is stated in `spec/slot` with the range and read from there; that it is one for every chip is held here.
