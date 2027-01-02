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
// The first board, whose page the seeds are for, and with it that of the same shape.
const [pico, pico2] = edges;

rmSync(WORK, { recursive: true, force: true });
mkdirSync(WORK, { recursive: true });

// What is found against tables in which each of these texts stands for the other.
function foundWith(name, ...changes) {
  const place = join(WORK, name);
  mkdirSync(place);
  for (const table of pico.tables) {
    const text = readFileSync(join(ENTRIES, `${table}.txt`), "utf8");
    writeFileSync(join(place, `${table}.txt`), changes.reduce((text, [right, wrong]) => {
      assert.ok(text.includes(right), right);
      return text.replaceAll(right, wrong);
    }, text));
  }
  return findings(pico, place, join(place, "wanted"));
}

test("each page and its pictures are its board's", () => {
  assert.deepEqual(edges.flatMap((edge) => findings(edge, ENTRIES, join(WORK, "wanted"))), []);
});

test("a table in C that says something else is found", () => {
  const TABLES = [/^docs\/pico\.md has not the tables/];
  const AND_ABOVE = [...TABLES, /pico_pins\.svg is not its board's picture/];
  const seeds = {
    another_counter: [TABLES, ["Pwm.output\tGP16\t16 30", "Pwm.output\tGP16\t16 31"]],
    no_voltage: [TABLES, ["Analog.input\tGP28\t28\t0\n", ""]],
    another_line: [TABLES, ["Stream.reader\tGP5\t5 44\t2", "Stream.reader\tGP5\t5 42\t1"]],
    no_writer: [AND_ABOVE, ["Stream.writer\tGP16\t16 41\t1\n", ""]],
    data_for_clock: [AND_ABOVE, ["Spi.device\tSPI\t18 19 16", "Spi.device\tSPI\t19 18 16"]],
    another_first_pair: [[/pico_pins\.svg is not its board's picture/], ["I2c.device\tI2C\t4 5", "I2c.device\tI2C\t0 1"]],
  };
  for (const [name, [found, ...changes]] of Object.entries(seeds)) {
    const said = foundWith(name, ...changes);
    assert.equal(said.length, found.length, `${name}: ${said.join("; ")}`);
    found.forEach((form, i) => assert.match(said[i], form, name));
  }
});

test("a table that does not fit the page at all is refused", () => {
  const seeds = {
    a_pin_more: [/lacks contacts of the board: GP23/, ["Pin.output\tGP22\t22\t0\n", "Pin.output\tGP22\t22\t0\nPin.output\tGP23\t23\t0\n"]],
    a_pin_gone: [/has no output GP22/, ["Pin.output\tGP22\t22\t0\n", ""]],
    a_pair_of_another_name: [/no words for the pair BUS/, ["I2c.device\tGP2/GP3\t", "I2c.device\tBUS\t"]],
    a_second_bus: [/one SPI bus/, ["Spi.device\tSPI\t18 19 16\t0\n", "Spi.device\tSPI\t18 19 16\t0\nSpi.device\tSPI1\t10 11 12\t0\n"]],
    a_pin_of_both_ways: [/GP0, which both sends and receives/, ["Stream.reader\tGP1\t", "Stream.reader\tGP0\t0 42\t1\nStream.reader\tGP1\t"]],
    a_pin_with_no_wave: [/GP7 has no Pwm\.output/, ["Pwm.output\tGP7\t7 33\t0\n", ""]],
  };
  for (const [name, [said, ...changes]] of Object.entries(seeds)) assert.throws(() => foundWith(name, ...changes), said, name);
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

// What a page's own sentences say of the board beside its tables.
test("the sentences of the two pages are true of their boards", () => {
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
  const ends = (edge) => [...factsFrom(edge, ENTRIES).values()].filter(({ serial }) => serial).length;
  assert.ok(readFileSync(pico2.page, "utf8").includes(`| Pins for a serial line | ${ends(pico)} of them | Each \`GP\` pin |`));
  assert.equal(ends(pico2), pico2.contacts.filter(({ pin }) => pin).length, "pins of a serial line");
});

// Each line that the cards of a board have for a pin, in a program that takes the device.
const offered = (edge) => [...factsFrom(edge, ENTRIES)].flatMap(([name, own]) => waysOf(name, own));

test("the table of lines, for both boards, has lines that the pins of each have", () => {
  const [, rows] = /^\| You join .*\n\|[-|]+\|\n((?:\|.*\n)+)/m.exec(readFileSync(pico.page, "utf8"));
  const typed = rows.trimEnd().split("\n").map((row) => [...row.matchAll(/`([^`]+)`/g)].map(([, code]) => code));
  assert.equal(typed.length, 11);
  for (const edge of [pico, pico2]) {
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
  }
});

test("in the site's picture each contact leads to its card, and needs no script", () => {
  const figures = figuresOf(ENTRIES);
  for (const edge of edges) {
    const html = figures.get(edge.page.replace("docs/", "docs/pictures/").replace(".md", "_pins.svg"));
    const leads = [...html.matchAll(/<a href="#([^"]+)"/g)].map(([, to]) => to);
    const cards = [...html.matchAll(/<section id="([^"]+)"/g)].map(([, id]) => id);
    assert.equal(new Set(leads).size, edge.contacts.length);
    assert.deepEqual(leads, cards);
    assert.doesNotMatch(html, /<script| style=| on\w+=/);
  }
  const html = figures.get("docs/pictures/pico_pins.svg");
  for (const id of ["gp16", "3v3-en", "gnd-38"]) assert.ok(html.includes(`<section id="${id}">`), id);
  assert.match(html, /id="gp16">.*?Pin 21: right side, first from the bottom\. It takes 3\.3 V at the most/);
});
