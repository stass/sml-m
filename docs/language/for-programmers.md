# SML/M for programmers

You can program already, in Python, JavaScript or for an Arduino. Then little of SML/M is new to you, and that little is
the reason to use it. This page names it and says where each thing is explained. You need to know nothing of
microcontrollers: a board is a small computer that runs one program, yours, from the moment it gets power.

## What is different

| You are used to | In SML/M |
|---|---|
| `import board`, and a pin by its number in the program | The program asks for a light or a sensor, and [the project file](project-file.md) says on which pin it is. Another board, another line there, and the program stays |
| A variable that changes in a loop | A value stays as it is, and [a loop](the-language.md#again-and-again) is a function that calls itself with the next one |
| Types that are checked while the program runs, or that you write everywhere | The compiler finds [the types](the-language.md#kinds-of-values) from what you wrote, and refuses what does not fit before the board sees it |
| `None`, or an exception somewhere | What may be missing or go wrong says so in its type, and [you say what happens then](the-language.md#a-value-that-may-be-missing) |
| Callbacks, `asyncio`, or `millis()` in one long loop | [Two things at once](../guide/5-two-things-at-once.md) are two processes. Each is a plain loop that may wait, they share nothing, and they send each other messages |
| One mistake stops everything | It stops one process, and the others go on. The project file can have it [started again](processes.md#when-a-process-ends) |

## Where to go on

- [The language, piece by piece](the-language.md) has every piece with a short program. Its table [Coming from another
  language](the-language.md#coming-from-another-language) has what you would write, what the compiler answers, and what
  to write here.
- [The first blink](../guide/1-first-blink.md) puts a program on a Raspberry Pi Pico. [The boards](../boards.md) has the
  page for another one.
- You know Standard ML or OCaml: [Coming from Standard ML](standard-ml.md) says what is left out and what is new.
- [Regions and locality](locality.md) is for later, when a program has to spare its memory.

To look things up: [Numbers](numbers.md), [Text](text.md), [Many values, or none](many-values.md), [Bytes](bytes.md),
[Processes and time](processes.md), and [every other page](README.md).
