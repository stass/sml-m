# spec/snapshot

The bytes of a snapshot of an engine, format 1: the kinds of record, the fields of each with their widths and offsets, the figures of the checksum that ends each, and the order in which the records stand. Run with `ruby -I tools/strata/lib spec/snapshot/test_snapshot.rb`.

The program is `snapshot.dl`. Section 17, "Snapshot and crash record", keeps the contract: when a snapshot is taken, what is never in it, what a reader does with one that is cut or damaged. `tools/gen/gen.rb` renders the tables into `smlm_snapshot.h`, with a function that stores each record, which `smlm_snapshot` calls, and one that reads each back, which `smlm-inspect` calls.

## Relations and the design they come from

All from section 17, "Snapshot and crash record".

| Relation | Content |
|---|---|
| `constant` | The format's number, the counts of callers, the mark that begins each record, the figures of the checksum, and the number that stands for no operation |
| `checksum` | The start, the factor and the turn of the checksum. The factor is derived from its half, so it is odd and a change of one number always shows |
| `mark`, `record_kind` | The first number of a record: the mark, with the kind's code in its low byte |
| `activity` | What the process of a slot does ("What it does" of a process) |
| `width`, `says` | What each record says, in its order, with the width of each |
| `stands`, `said_width`, `said_bytes`, `layout`, `field` | Derived: the offsets and the sizes. The kind stands first and the checksum last in every record, because no row states either |

| Rule | What it refuses |
|---|---|
| `position_left_out` | A record whose positions are not 1, 2, 3 and so on, so that a field would have no offset |
| `record_says_nothing` | A kind without a field of its own |

## What it leaves out

The states of an app and the ends of a process are the constants of the runtime's interface (`smlmicro.h`), which the writer and the reader both compile, and the numbers of operations and faults are those of `spec/isa`; none is repeated here. Which records of a snapshot are missing follows from the counts in the engine's and the apps' records, and the reader derives it.

## Findings

None open.
