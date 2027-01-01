# spec/rows

The log of rows that a board keeps without power: the bytes of a unit's head and of a page of rows, which the board writes and the board and `smlm` read; the names that a project, a table and its columns may have; what a head asks of its rows; and when a page is due. Design 52 keeps the contract. Run with `ruby -I tools/strata/lib spec/rows/test_rows.rb`.

The program is `rows.dl`, loaded over `spec/slot/slot.dl`, which places each chip's range, and `spec/store/kept_page.dl`, which has what a page of rows shares with a slot of the store: its 256 bytes, the fill, the check and where it stands, the widths, a number's bytes, and how offsets follow from the order of fields. The cases are `cases/heads.dl` and `cases/rows.dl`, pages in bytes with what each reads as, `cases/units.dl`, a page of rows beside its unit's first page, and `cases/open_pages.dl`, open pages that are due or not.

`smlm_rows.h` and the OCaml module `Rows` have the constants, the two layout numbers, the characters of a name, the rows of a full page (`full_page`) and the offsets; the C also has what stores and reads the fields of a head, of a page of rows and of a row.

## The two pages

| A head, 8 bytes and the names | A page of rows, 20 bytes and the rows |
|---|---|
| 0: the check, 4 | 0: the check, 4 |
| 4: the layout, 1 | 4: the layout, 1 |
| 5: the columns, 1 | 5: the columns, 1 |
| 6: the start's number, 2 | 6: the rows that follow, 2 |
| 8: each name, its length in 1 byte and its characters: the project's, the table's, each column's | 8: the rows that the start added before them, 4 |
| | 12: the time of the first row, 8 |
| | 20: each row, its distance from the first in 4 bytes, then a number of 4 for each column |

| Columns | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|
| Rows of a full page | 16 | 16 | 14 | 11 | 9 | 8 | 7 | 6 |
| Rows that a Pico keeps | 41,520 | 41,520 | 36,330 | 28,545 | 23,355 | 20,760 | 18,165 | 15,570 |

Both lines are derived, and the second is of a range without a start's small pages.

## Relations and the design they come from

| Relation | Content | Design 52 |
|---|---|---|
| `rows_constant`, `rows_text` | The bounds: the columns, the rows of a page, the wait of the oldest; derived, the greatest length of a name; what the kept page gives; the names of the file's own two columns | "Pages and units", "When a page is written" |
| `part`, `says`, `counts`; `kept_layout`, `kept_field` | What a head, a page of rows and a row say, in their order, and the most of each count; offsets and sizes are derived | "Pages and units" |
| `page_layout` | The number by which a page says which of the two it is | "Pages and units" |
| `columns`, `page_rows`, `full_page`, `range_rows` | The rows of a full page and of a chip's range, by the columns | "Room and wear on a Pico" |
| `name_character` | The characters of a name, by their sort | "Security" |
| `found_page`, `found_number`, `found_name`, `found_rows` | What a reader meets in a page | "Pages and units" |
| `is_whole`, `character_of`, `may_stand`, `is_name`, `taken_name`, `good_name`, `time_most`, `is_head`, `is_rows`, `reads_as`, `judged` | What it takes the page for: a head, a page of rows, another whole page, or a broken one | "Pages and units" |
| `unit_of`, `read_under` | Whether rows are read under the first page of their unit | "Pages and units" |
| `open_page`, `is_due` | Whether the open page is due | "When a page is written" |
| `page_bytes`, `row_in`, `number_in` | A page in bytes, and the rows of one that a writer makes | "Pages and units" |

| Rule | What it refuses |
|---|---|
| `head_past_page` | Names and columns at their bounds that do not fit a head's page |
| `columns_without_row` | So many columns that a page has no room for one row |
| `reading_differs`, `page_unjudged` | A page that reads otherwise than its case states; one of which the case states nothing |
| `unit_differs` | Rows read under a head that is none or has other columns, or not read under their own |
| `due_differs` | An open page that is due where its case says that it is not, or the other way round |
| `fields_unstated`, `name_length_differs`, `bytes_unstated` | A case that leaves out what a reader meets, or states a name's length wrongly |
| `position_left_out`, `check_not_first`, `count_past_its_field`, `unit_not_pages`, `page_not_blocks` | The kept page's, as in `spec/store` |

## Choices this specification makes

- **The layout's number says head or rows,** so a page out of its place is not read as the other. A later release gives a changed page a number that none had, and passes over the old one.
- **A page that passes its check is whole, whatever it says.** It keeps its unit from an erase. A head or a page of rows is one of this release's layouts with each count and name within its bounds. Everything else that is whole is passed over.
- **Every name within its bound fits,** eight columns of the greatest length too, so nobody has to shorten one name for another's sake. The greatest length, 23, is derived from the count of columns.
- **A reader refuses what the build refuses:** a name outside the grammar, a column twice, one named `start` or `seconds`. So one judgment serves the build, the load and `smlm fetch`, and no file has two columns of one name.
- **Any number of a start is read.** It says nothing but whether two units are of one start, which the order of the units decides (`spec/tla/Rows.tla`).
- **The time of a page is 64 bits of milliseconds,** since a start of one row an hour fills a Pico in 108 days and 32 bits end at 49. A row's distance from its page's first needs 20 bits for the wait.
- **What the fields of a whole page claim is not believed.** A page whose first row's time is above 2^63 - 1 is passed over, so the time of every row behind it fits 64 bits. Distances may fall and the first may not be 0, which only foreign bytes have. The rows before a page and its own need 64 bits for their sum.
- **A name is judged by its stated length.** A byte of zero in it is no character of a name, though C's `strchr` finds one in every text; no case here can hold that byte, or one above 0x7F.
- **The rows before a page count the dropped ones,** so a reader sees them as a jump.
- **Neither erased flash nor zeros are whole.**

## What it leaves out

Which unit a start erases, which number it takes, which units are of one start, and a clear's order are `spec/tla/Rows.tla`'s. The file's text is design 52's ("What a person types").

## Findings

1. **What a whole page is.** Design 52 called a page whole if its check holds and its lengths lie within it, and had a whole page of an unknown layout keep its unit from an erase. Of an unknown layout no length can be judged. Resolved: the check alone makes a page whole, and a head or a page of rows is a whole one with its layout's number and bounds. The model has it so. Design 52 says so.
2. **When a page is full.** Design 52 had a page due with sixteen rows, and more columns leave fewer: three leave 14. Resolved: it is due with as many as it has room for; design 52 says so.
