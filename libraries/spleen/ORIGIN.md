# Source origin

- **Project**: Spleen, bitmap fonts of fixed cells by Frederic Cambus,
  <https://github.com/fcambus/spleen>.
- **Revision**: release 2.3.0, the archive `spleen-2.3.0.tar.gz` of that release, SHA-256
  `7b5729aaa8378e9987eccdb98c644180a875dcc22ee7258d8be3791238b87a02`.
- **License**: BSD-2-Clause, in `LICENSE`. The notice goes with every image that holds one of
  the fonts, so a product owes it in its documents.
- **Mode**: kept. Every file is as the archive has it.

| File | SHA-256 |
|---|---|
| `LICENSE` | `f33fe8679d5b2abecc4f1313ce6c6bfa58262964de5f7bca146596a7318047af` |
| `spleen-5x8.bdf` | `2bb99bd2eb97f0a2f0f0c54c1e4d0eb3f59cdc6a7ceb8b8daff7ace5230ae451` |
| `spleen-8x16.bdf` | `3be74111b39d48647a9a944528bd0bfaf0b926817cf85ff3746658c3f7532147` |
| `spleen-16x32.bdf` | `38d879369ce3b03733884cb1a89627fbc4b640022d998409f5fc8507eba12c9f` |
| `spleen-32x64.bdf` | `1654497de4685fe93db7bbe4f1fa2ec319325776820e1501416a66ba8a983906` |

## Left out

- The sizes 6 by 12 and 12 by 24, which no library uses.
- The same fonts in other formats (`.dfont`, `.fon`, `.otb`, `.otf`, `.pcf`, `.psfu`, `.woff`,
  `.woff2`), and those of `blocks`, `cp437` and `dos`.
- What builds, lists and shows them: `Makefile`, `fonts.alias`, `fonts.alias-spleen`,
  `README.md`, `FAQ`, `ChangeLog`, `AUTHORS`, `specimen.png`.

## What is made of them

The build makes the library `spleen`, one SMLMicro source with the four fonts as values, from
these files (`tools/gen/fonts.rb`). It takes printing ASCII and a few signs of each file, so
most characters of a file are in no font. `spleen-5x8.bdf` has the degree, plus or minus, micro,
squared and cubed signs as empty cells: those five of the font `small` are SMLMicro's own, drawn
in the generator, which refuses any other character without dots.
