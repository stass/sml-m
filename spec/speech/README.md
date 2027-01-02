# spec/speech

The bytes of recorded speech (design section 53, "What a recording asks of a codec" and "The denser codec, and how a program asks for it"): IMA ADPCM, 4 bits a sample, in the blocks of the WAV format's form 0x11, or GSM 06.10 in those of its form 0x31. Run with `ruby -I tools/strata/lib spec/speech/test_speech.rb`. The drivers' codecs (`runtime/ports/pins/speech.c` and `speech_gsm.c`) read the figures and the tables as the generated header `smlm_speech.h`.

The first form is a standard's, so its rules are not ours to change: the head, the order of the codes, the two tables, how far a code goes and how one is chosen are those of Microsoft's description [A10]. Ours are the rate, 8,000 samples a second, and the length of a block, 241 samples. Of the second form nothing is ours: the 76 values of a frame, their bits and their order are those of table 1.1 of ETSI EN 300 961 [A16], and a block is two frames.

## What is modeled

- **The figures** (`constant`): the rate, a block's samples and the bytes that follow from them, its head, and the groups of four bytes that every block consists of.
- **The tables** (`step_size`, `move`).
- **A block is played** (`adpcm_block`, `whole`, `code`, `head`, `reach`, `played`). Bytes of another length than a block's are none and have no sample. Every other byte has a meaning: a step beyond the table is its last one.
- **A block is made** (`given`, `apart`, `chosen`): the code for each sample, from where a player is before it.
- **A block of GSM 06.10 as bits** (`gsm_ratio_bits`, `gsm_quarter_bits`, `gsm_block`): how many each value has, and the two lengths that a block can have.
- **Which codec made a block** (`length_of_two_codecs`): its length says it, so no length is both codecs'.

## The vectors

`vectors.txt` has five blocks as programs of others make and play them, and says which. The rules are held to them, sample by sample and code by code, and `tools/gen/speech_vectors.rb` hands them to the codec's test and to the seeds of its fuzz target. They were made once, outside the tree; nothing of ours computed a number in them.

## What is abstracted away

- A recording as a row of blocks. An encoder begins at step 0 and begins each block at the step where the one before ended; the step is in the block's head, so no player depends on it. The codec's test holds it.
- The WAV file around the blocks.
- What the values of a GSM frame mean. The standard fixes each operation to the bit, one codec in C has them, and nothing of ours has to agree with it but the standard: the codec is held to what libgsm makes and plays (`runtime/test/speech_gsm_made.h`).

## Rules

| Constraint | What it holds | Design |
|---|---|---|
| `block_over_a_packet` | A block of either codec fits what a packet between two boards carries | 53, "On the air" |
| `block_not_of_whole_groups` | A full block is one that every player of the form takes | 53, "What a recording asks of a codec" |
| `frame_of_other_bits` | The values of a GSM frame have the 260 bits that the standard counts | 53, "The denser codec, and how a program asks for it" |
| `length_of_two_codecs` | A block's length says which codec made it | the same |
| `step_no_wider`, `move_left_out` | The steps grow, and every code moves the step; a table with a gap the generator refuses | 53, "What a recording asks of a codec" |
| `played_otherwise`, `played_longer_or_shorter` | The rules play a block as the programs of others do | the same |
| `made_otherwise`, `begun_otherwise` | The rules make a block as the programs of others do | the same |

## Findings

- The standard does not say what a player does with a step beyond the table, or with a last block whose length is no whole number of groups. The first is the last step here, since a packet may be a stranger's. The second is no block, and an encoder fills the last group with the last sample.
- The WAV format's own description of the form 0x31 [A10] does not say how long a block is or how its bits lie. The facts are what libgsm, ffmpeg and the players of macOS write and read.
