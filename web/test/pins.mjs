// SPDX-License-Identifier: BSD-2-Clause
//
// The pins of the boards, as their pages have them: that each page and its pictures say what
// the board's table in C says, that the places are those of the maker's pinout, and that the
// board takes each line which the page has for a pin.
//
//	node --test pins.mjs
//
// Run where the repository begins.  In the environment are ENTRIES, the directory of the
// boards' tables as text, SMLMC, TAKES, the directory of the board_takes_BOARD, and WORK, a
// directory of this test's own.

import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { mkdirSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { test } from "node:test";
import { edges, factsFrom, figuresOf, findings, waysOf } from "../build/pinout.ts";

const { ENTRIES, SMLMC, TAKES, WORK } = process.env;
const [pico, pico2, microbit, tdeck] = edges;

rmSync(WORK, { recursive: true, force: true });
mkdirSync(WORK, { recursive: true });

// What is found against tables in which each of these texts stands for the other.
function foundWith(edge, name, ...changes) {
  const place = join(WORK, name);
  mkdirSync(place);
  for (const table of edge.tables) {
    const text = readFileSync(join(ENTRIES, `${table}.txt`), "utf8");
    writeFileSync(join(place, `${table}.txt`), changes.reduce((text, [right, wrong]) => {
      assert.ok(text.includes(right), right);
      return text.replaceAll(right, wrong);
    }, text));
  }
  return findings(edge, place, join(place, "wanted"));
}

test("each page and its pictures are its board's", () => {
  assert.deepEqual(edges.flatMap((edge) => findings(edge, ENTRIES, join(WORK, "wanted"))), []);
});

test("a table in C that says something else is found", () => {
  const TABLES = [/^docs\/pico\.md has not the tables/];
  const AND_ABOVE = [...TABLES, /pico_pins\.svg is not its board's picture/];
  const seeds = {
    another_counter: [TABLES, ["Pwm.output\tGP16\t16 30", "Pwm.output\tGP16\t16 31"]],
    no_voltage: [TABLES, ["Analog.input\tGP28\t28\t0\t\n", ""]],
    another_line: [TABLES, ["Stream.reader\tGP5\t5 44\t2", "Stream.reader\tGP5\t5 42\t1"]],
    no_writer: [AND_ABOVE, ["Stream.writer\tGP16\t16 41\t1\t\n", ""]],
    data_for_clock: [AND_ABOVE, ["Spi.device\tSPI\t18 19 16", "Spi.device\tSPI\t19 18 16"]],
    another_first_pair: [[/pico_pins\.svg is not its board's picture/], ["I2c.device\tI2C\t4 5", "I2c.device\tI2C\t0 1"]],
  };
  const ON_THE_MICROBIT = [/^docs\/microbit\.md has not the tables/, /microbit_pins\.svg is not its board's picture/];
  const ofMicrobit = {
    columns_exchanged: [ON_THE_MICROBIT, ["COL1\t28", "COL1\t11"], ["COL2\t11", "COL2\t28"]],
    wires_exchanged: [ON_THE_MICROBIT, ["I2c.device\tI2C\t32 26", "I2c.device\tI2C\t26 32"]],
    speaker_beside_p1: [[ON_THE_MICROBIT[0]], ["Pwm.output\tSPEAKER\t0 44", "Pwm.output\tSPEAKER\t0 43"]],
  };
  for (const [edge, name, [found, ...changes]] of [...Object.entries(seeds).map((seed) => [pico, ...seed]), ...Object.entries(ofMicrobit).map((seed) => [microbit, ...seed])]) {
    const said = foundWith(edge, name, ...changes);
    assert.equal(said.length, found.length, `${name}: ${said.join("; ")}`);
    found.forEach((form, i) => assert.match(said[i], form, name));
  }
});

test("a table that does not fit the page at all is refused", () => {
  const OUTPUT = (name) => `Pin.output\t${name}\t${name.slice(2)}\t0\t\n`;
  const SPI = "Spi.device\tSPI\t18 19 16\t0\t\n";
  const seeds = [
    [pico, "a_pin_more", /lacks contacts of the board: GP23/, [OUTPUT("GP22"), OUTPUT("GP22") + OUTPUT("GP23")]],
    [pico, "a_pin_gone", /GP22 has no Pin\.output/, [OUTPUT("GP22"), ""]],
    [pico, "a_pair_of_another_name", /no words for the pair BUS/, ["I2c.device\tGP2/GP3\t", "I2c.device\tBUS\t"]],
    [pico, "a_second_bus", /one SPI bus/, [SPI, `${SPI}Spi.device\tSPI1\t10 11 12\t0\t\n`]],
    [pico, "a_pin_with_no_wave", /GP7 has no Pwm\.output/, ["Pwm.output\tGP7\t7 33\t0\t\n", ""]],
    [microbit, "a_row_gone", /lacks: ROW5/, ["Pin.output\tROW5\t19\t0\t\n", ""]],
    [microbit, "a_bus_of_no_contact", /no card for the bus SPI/, ["Spi.device\tSPI\t17 13 1", "Spi.device\tSPI\t17 13 99"]],
    [tdeck, "an_input_gone", /lacks: TRACKBALL_PRESS/, ["Pin.input\tTRACKBALL_PRESS\t0\t0\tup\n", ""]],
    [tdeck, "a_kind_untold", /no card for CAMERA, a Picture\.source/, ["Samples.output\tSPEAKER", "Picture.source\tCAMERA\t9\t0\t\nSamples.output\tSPEAKER"]],
    [microbit, "no_pulls", /a line of another form/, ["Pin.input\tP0\t2\t0\tdown none up\n", "Pin.input\tP0\t2\t0\n"]],
  ];
  for (const [edge, name, said, ...changes] of seeds) assert.throws(() => foundWith(edge, name, ...changes), said, name);
});

// Typed from the maker's drawings, Pico-R3-A4-Pinout (RP-008309-DS-1), PicoW-A4-Pinout and
// Pico-2-Pinout (RP-008301-DS-1), which agree: pins 1 to 40.
const PINOUT = "GP0 GP1 GND GP2 GP3 GP4 GP5 GND GP6 GP7 GP8 GP9 GND GP10 GP11 GP12 GP13 GND GP14 GP15 " +
  "GP16 GP17 GND GP18 GP19 GP20 GP21 GND GP22 RUN GP26 GP27 AGND GP28 ADC_VREF 3V3 3V3_EN GND VSYS VBUS";

test("the contacts are in the places of the maker's pinout", () => {
  for (const { contacts } of [pico, pico2]) {
    assert.equal(contacts.map(({ printed }) => printed).join(" "), PINOUT);
    contacts.forEach(({ number, side, row }, i) => {
      assert.equal(number, i + 1);
      assert.deepEqual([side, row], i < 20 ? ["left", i] : ["right", 39 - i]);
    });
  }
});

// Typed from the maker's table of the edge (tech.microbit.org/hardware/edge-connector, V2),
// with the LEDs facing you: how many of the 40 places each contact has, and its pad.
const EDGE = "P3:1:31 P0:4:2 P4:1:28 P5:1:14 P6:1:37 P7:1:11 P1:4:3 P8:1:10 P9:1:9 P10:1:30 P11:1:23 P12:1:12 P2:4:4 P13:1:17 P14:1:1 P15:1:13 P16:1:34 3V:6: P19:1:26 P20:1:32 GND:6:";

test("the micro:bit's contacts are those of the maker's table, in its order", () => {
  const pads = new Map(readFileSync(join(ENTRIES, "microbit.txt"), "utf8").split("\n").map((line) => line.split("\t")).filter(([kind]) => kind === "Pin.input").map(([, name, pad]) => [name, pad]));
  assert.equal(microbit.contacts.filter(({ wide }) => wide).map(({ printed, wide }) => `${printed}:${wide}:${pads.get(printed) ?? ""}`).join(" "), EDGE);
  const columns = Object.fromEntries([...factsFrom(microbit, ENTRIES)].filter(([, { also }]) => also?.startsWith("COL")).map(([name, { also }]) => [name, also]));
  assert.deepEqual(columns, { P3: "COL3", P4: "COL1", P6: "COL4", P7: "COL2", P10: "COL5" });
});

test("the sentences of the micro:bit's page are true of it", () => {
  const facts = factsFrom(microbit, ENTRIES);
  const page = readFileSync(microbit.page, "utf8");
  assert.ok(page.includes("Every contact with a `P` but `P5`, `P11` and `P12` can switch a light, read a button, hear a sensor that answers in pulses"));
  assert.equal(facts.has("P12"), false, "no line for the contact that is to be left free");
  for (const [name, { isOutput, pulls, hasPulses, serial, wave, isAnalog, isStrip }] of facts) {
    const isButton = ["A", "B", "P5", "P11"].includes(name);
    assert.deepEqual([isOutput, pulls.includes("up"), pulls.includes("none"), hasPulses, serial.map(({ is }) => is)],
      isButton ? [false, true, false, false, []] : [true, true, true, true, ["sends", "receives"]], name);
    assert.deepEqual(wave, { P0: [], P1: [], P2: ["SPEAKER"] }[name], `${name}: the waves of the three rings`);
    assert.equal(isAnalog, ["P0", "P1", "P2", "P3", "P4", "P10"].includes(name), `${name}: whether it measures a voltage`);
    assert.equal(isStrip, false, `${name}: no strip`);
  }
  assert.ok(facts.get("P0").serial.every(({ line }) => line === 1), "one serial line");
});

// Typed from the maker's picture "Board Function" (lilygo.cc/products/t-deck), whose back is
// mirrored here: what is above what at each edge of the front.
test("the T-Deck's parts are where the maker's picture has them", () => {
  const [left, right] = ["left", "right"].map((edge) => tdeck.contacts.filter(({ place }) => place.startsWith(`The ${edge} edge`)).map((part) => [part.printed, tdeck.spot(part)]));
  assert.deepEqual(left.map(([name]) => name), ["Grove", "RST"]);
  assert.deepEqual(right.map(([name]) => name), ["card", "switch"]);
  const middleOf = (name) => tdeck.spot(tdeck.contacts.find(({ printed }) => printed === name));
  for (const list of [left.map(([, room]) => room), right.map(([, room]) => room), ["screen", "trackball", "keyboard", "USB"].map(middleOf)])
    assert.deepEqual(list.map(([, top]) => top), list.map(([, top]) => top).toSorted((one, other) => one - other));
  assert.ok(left[0][1][0] < middleOf("screen")[0] && middleOf("screen")[0] < right[0][1][0]);
});

// What a page's own sentences say of the board beside its tables.
test("the sentences of the Picos' two pages are true of their boards", () => {
  for (const edge of [pico, pico2]) {
    const entries = readFileSync(join(ENTRIES, `${edge.tables[0]}.txt`), "utf8").trimEnd().split("\n").map((line) => line.split("\t"));
    const behind = (kind) => new Set(entries.filter(([of]) => of === kind).map(([, , pins]) => pins.split(" ").at(-1)));
    assert.equal(behind("I2c.device").size, 1, "one pair of I2C in a program");
    assert.equal(behind("ColorLed.strip").size, 1, "one strip in a program");
    assert.equal(behind("Pwm.output").size, 8, "eight waves at once");
    assert.deepEqual(entries.filter(([kind]) => kind === "Spi.device").map(([, name, pins]) => [name, pins]), [["SPI", "18 19 16"]]);
    assert.deepEqual(new Set(entries.filter(([kind]) => kind.startsWith("Stream.")).map(([, , , line]) => line)), new Set(["1", "2"]));
  }
  const page = readFileSync(pico.page, "utf8");
  const short = [...factsFrom(pico, ENTRIES).values()].find(({ pair }) => pair?.short)?.pair;
  assert.ok(page.includes(`\`"${short.short}"\` is a shorter way to write \`"${short.name}"\``));
  const ends = (edge) => [...factsFrom(edge, ENTRIES).values()].filter(({ serial }) => serial.length > 0).length;
  assert.ok(readFileSync(pico2.page, "utf8").includes(`| Pins for a serial line | ${ends(pico)} of them | Each \`GP\` pin |`));
  assert.equal(ends(pico2), pico2.contacts.filter(({ pin }) => pin).length, "pins of a serial line");
});

// Each line that the cards of a board have for a pin, in a program that takes the device.
function offered(edge) {
  const facts = factsFrom(edge, ENTRIES);
  return edge.contacts.flatMap((contact) => waysOf(edge, contact, facts));
}

// What a page says that its board refuses.
const REFUSED = {
  microbit: [
    { line: 'light = "P5"', type: "Pin.output" },
    { line: 'motion = { at = "P5", pull = "none" }', type: "Pin.input" },
    { line: 'sensor = { at = "PULSES", line = "P11" }', type: "Pulse.line" },
    { line: 'servo = "P8"', type: "Pwm.output" },
    { line: 'knob = "P8"', type: "Analog.input" },
  ],
  tdeck: [
    { line: 'command = { at = "SCREEN_DC", end = "low" }', type: "Pin.output" },
    { line: 'light = { at = "BACKLIGHT", end = "hold" }', type: "Pin.output" },
    { line: 'press = { at = "TRACKBALL_PRESS", pull = "none" }', type: "Pin.input" },
    { line: 'keys = { at = "INTERNAL", address = 0x3C }', type: "I2c.device" },
    { line: 'screen = "SCREEN_CS"', type: "Pin.output" },
  ],
};

// A page's table of lines, each with its type.
function typedOn(edge) {
  const [, rows] = /^\| You join .*\n\|[-|]+\|\n((?:\|.*\n)+)/m.exec(readFileSync(edge.page, "utf8"));
  return rows.trimEnd().split("\n").map((row) => [...row.matchAll(/`([^`]+)`/g)].map(([, code]) => code));
}

test("a page's table of lines has lines that the pins have, and the Pico's is for the Pico 2 too", () => {
  for (const [edge, typed, count] of [[pico, typedOn(pico), 11], [pico2, typedOn(pico), 11], [microbit, typedOn(microbit), 16]]) {
    assert.equal(typed.length, count);
    const lines = new Map(offered(edge).map(({ line, type }) => [line, type]));
    for (const [line, type] of typed) assert.equal(lines.get(line), type, `${edge.name}: ${line}`);
  }
});

test("each board takes each line that its page has for a pin", () => {
  const image = ({ line, type }, name) => {
    const place = join(WORK, name);
    writeFileSync(`${place}.toml`, `[devices]\n${line}\n`);
    writeFileSync(`${place}.sml`, `fun main {${/^\w+/.exec(line)[0]} : ${type}} = ()\n`);
    const { status, stderr } = spawnSync(SMLMC, ["build", `${place}.toml`, `${place}.sml`, `${place}.img`], { encoding: "utf8" });
    assert.equal(status, 0, `${line}: ${stderr}`);
    return `${place}.img`;
  };
  for (const edge of edges) {
    const board = edge.tables[0];
    const ways = [...new Map(offered(edge).map((way) => [way.line, way])).values()];
    const takes = (images) => spawnSync(join(TAKES, `board_takes_${board}`), images, { encoding: "utf8" });
    const { status, stderr } = takes(ways.map((way, i) => image(way, `${board}_line${i}`)));
    assert.equal(status, 0, stderr);
    assert.match(takes([image({ line: 'light = "NO_PIN"', type: "Pin.output" }, `${board}_line_seed`)]).stderr, /no such entry/);
    (REFUSED[board] ?? []).forEach((way, i) =>
      assert.notEqual(takes([image(way, `${board}_refused${i}`)]).status, 0, `${board} takes what its page says it refuses: ${way.line}`));
  }
});

test("in the site's picture each contact leads to its card, and needs no script", () => {
  const figures = figuresOf(ENTRIES);
  for (const edge of edges) {
    const html = figures.get(edge.page.replace("docs/", "docs/pictures/").replace(".md", "_pins.svg"));
    const leads = [...html.matchAll(/<a href="#([^"]+)" aria-label/g)].map(([, to]) => to);
    const cards = [...html.matchAll(/<section id="([^"]+)"/g)].map(([, id]) => id);
    assert.equal(new Set(leads).size, edge.contacts.length);
    assert.deepEqual(leads, cards);
    assert.doesNotMatch(html, /<script| style=| on\w+=/);
  }
  const html = figures.get("docs/pictures/pico_pins.svg");
  for (const id of ["gp16", "3v3-en", "gnd-38"]) assert.ok(html.includes(`<section id="${id}">`), id);
  assert.match(figures.get("docs/pictures/microbit_pins.svg"), /id="p4">.*?It is the first column of the LEDs too, COL1: .*?id="leds">.*?href="#a-heart-on-the-leds"/s);
  assert.match(figures.get("docs/pictures/t-deck_pins.svg"), /id="keyboard">.*?address = 0x55.*?id="speaker">/s);
  assert.match(html, /id="gp16">.*?Pin 21: right side, first from the bottom\. It takes 3\.3 V at the most/);
});
