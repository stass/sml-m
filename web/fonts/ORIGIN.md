# Source origin

The three fonts of the page's look, each cut to the letters that a page in English has.

- **Project**: Google Fonts, <https://github.com/google/fonts>, which keeps the font of each
  project below as it was given.
- **Revision**: commit `d50d12f162efc7bde4ce60f64b03949c56c9f317`.
- **License**: SIL Open Font License 1.1, one file for each font, as the commit has it. None of
  the three reserves its name. The license goes with every copy, so the site carries the files.
- **Mode**: kept, but for the cutting below.

| Font | Copyright | File at the commit | Its SHA-256 |
|---|---|---|---|
| Archivo | 2020 The Archivo Project Authors | `ofl/archivo/Archivo[wdth,wght].ttf` | `0e094a7d3c7c4c25cf1310c4b30014f1dae9332220b1c2c88f4fa996f0b05053` |
| Big Shoulders | 2019 The Big Shoulders Project Authors | `ofl/bigshoulders/BigShoulders[opsz,wght].ttf` | `4b4b24aa6f799aa73cdcd5b6fa840cbcbbb38b81fa9fa82c25126a4530c1ba44` |
| M PLUS 1 Code | 2021 The M+ FONTS Project Authors | `ofl/mplus1code/MPLUS1Code[wght].ttf` | `ff68678c5bd7e9d9d6ab6d57e4355aabe30f6b8f8bff9bd59baf6a7807dcfd36` |

| File here | SHA-256 |
|---|---|
| `archivo.woff2` | `eae91ac5d0931c9ca1c7752da4179531319e59c0c5313e1859f224cfd2cfd929` |
| `archivo-OFL.txt` | `108b4e57c9c796d3d38d0428ca7ee39de47ad93187302718d9b2d8864b9b716b` |
| `big-shoulders.woff2` | `b5b0bf1436d12efb1b1d49b8b9195bb80323cffd4367cbbbae7d8860d61e8d27` |
| `big-shoulders-OFL.txt` | `fbc746aabf0eb1847dfd92e2efc4596d79fa897d60b8e64062a22f585508fb3f` |
| `mplus-1-code.woff2` | `e31a91b4f2868b12918ad47bdc46bfd729ea95deb7bc057b222c19a20bc9cd9c` |
| `mplus-1-code-OFL.txt` | `04971e3fcee60b247395150d93b3616f6a0b092572332c96187b472976553abc` |

## What was changed

By fontTools' `varLib.instancer` and then `pyftsubset`, whose version was not noted:

- The axes were narrowed: Archivo to weights 400 to 700 and widths 62 to 125, Big Shoulders to
  weight 900 at optical size 72, M PLUS 1 Code to weights 400 to 700.
- Of the characters, U+0020 to U+007E and U+00A0, U+00B0, U+00B5, U+00D7, U+2013, U+2014, U+2018,
  U+2019, U+201C, U+201D and U+2026 are left, with the features `kern`, `liga` and `mark`
  (`--name-IDs='*' --flavor=woff2`).
