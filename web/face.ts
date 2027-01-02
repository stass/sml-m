// face: where everything lies on the drawn micro:bit V2, in the units of the other pictures
// (wiring.ts), from the top left: the 25 LEDs in the middle, a button on either side of them,
// and the edge connector below.  LEDs and buttons are larger than on the board.

export const WIDTH = 336;
export const HEIGHT = 262;

export const BUTTONS: Readonly<Record<string, readonly [left: number, top: number]>> = { A: [47, 95], B: [289, 95] };
export const REACH = 44;

// What is shown where a program has it: the microphone and the speaker, which on the board is on
// its other side, and the other board of its air.
export const MICROPHONE = [289, 150] as const;
export const SPEAKER = [47, 150] as const;
export const OTHER = [308, 21] as const;

// The LEDs: where the first one is, how large each, and from one to the next.
export const SIDE = 5;
export const LEDS = { left: 97.5, top: 24.5, size: 21, pitch: 30 } as const;

// The contacts of the edge connector from the left, with the rings among them, which are
// wide: those of the supply and of ground stand there three times each.
export const EDGE = "P3 P0 P4 P5 P6 P7 P1 P8 P9 P10 P11 P12 P2 P13 P14 P15 P16 3V 3V 3V P19 P20 GND GND GND".split(" ");
export const RINGS: Readonly<Record<number, string>> = { 1: "0", 6: "1", 12: "2", 18: "3V", 23: "GND" };
