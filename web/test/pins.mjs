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
const [pico] = edges;
const facts = factsFrom(pico, ENTRIES);
const page = readFileSync(pico.page, "utf8");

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

// Typed from the maker's two drawings, Pico-R3-A4-Pinout (RP-008309-DS-1) and
// PicoW-A4-Pinout, which agree: pins 1 to 40.
const PINOUT = "GP0 GP1 GND GP2 GP3 GP4 GP5 GND GP6 GP7 GP8 GP9 GND GP10 GP11 GP12 GP13 GND GP14 GP15 " +
  "GP16 GP17 GND GP18 GP19 GP20 GP21 GND GP22 RUN GP26 GP27 AGND GP28 ADC_VREF 3V3 3V3_EN GND VSYS VBUS";

test("the contacts are in the places of the maker's pinout", () => {
  assert.equal(pico.contacts.map(({ printed }) => printed).join(" "), PINOUT);
  pico.contacts.forEach(({ number, side, row }, i) => {
    assert.equal(number, i + 1);
    assert.deepEqual([side, row], i < 20 ? ["left", i] : ["right", 39 - i]);
  });
});

// What the page's own sentences say of the board beside its tables.
test("the sentences of the page are true of the board", () => {
  const entries = readFileSync(join(ENTRIES, "pico.txt"), "utf8").trimEnd().split("\n").map((line) => line.split("\t"));
  const behind = (kind) => new Set(entries.filter(([of]) => of === kind).map(([, , pins]) => pins.split(" ").at(-1)));
  assert.equal(behind("I2c.device").size, 1, "one pair of I2C in a program");
  const short = [...facts.values()].find(({ pair }) => pair?.short)?.pair;
  assert.ok(page.includes(`\`"${short.short}"\` is a shorter way to write \`"${short.name}"\``));
  assert.equal(behind("ColorLed.strip").size, 1, "one strip in a program");
  assert.equal(behind("Pwm.output").size, 8, "eight waves at once");
  assert.deepEqual(entries.filter(([kind]) => kind === "Spi.device").map(([, name, pins]) => [name, pins]), [["SPI", "18 19 16"]]);
  assert.deepEqual(new Set(entries.filter(([kind]) => kind.startsWith("Stream.")).map(([, , , line]) => line)), new Set(["1", "2"]));
});

// Each line that a card has for a pin, in a program that takes the device.
const offered = [...facts].flatMap(([name, own]) => waysOf(name, own));

test("the page's table of lines has lines that its pins have", () => {
  const [, rows] = /^\| You join .*\n\|[-|]+\|\n((?:\|.*\n)+)/m.exec(page);
  const lines = new Map(offered.map(({ line, type }) => [line, type]));
  const typed = rows.trimEnd().split("\n").map((row) => [...row.matchAll(/`([^`]+)`/g)].map(([, code]) => code));
  assert.equal(typed.length, 11);
  for (const [line, type] of typed) assert.equal(lines.get(line), type, line);
});

test("the board takes each line that the page has for a pin", () => {
  const image = ({ line, type }, i) => {
    const place = join(WORK, `line${i}`);
    writeFileSync(`${place}.toml`, `[devices]\n${line}\n`);
    writeFileSync(`${place}.sml`, `fun main {${/^\w+/.exec(line)[0]} : ${type}} = ()\n`);
    const { status, stderr } = spawnSync(SMLMC, ["build", `${place}.toml`, `${place}.sml`, `${place}.img`], { encoding: "utf8" });
    assert.equal(status, 0, `${line}: ${stderr}`);
    return `${place}.img`;
  };
  const ways = [...new Map(offered.map((way) => [way.line, way])).values()];
  const takes = (images) => spawnSync(join(TAKES, "board_takes_pico"), images, { encoding: "utf8" });
  const { status, stderr } = takes(ways.map(image));
  assert.equal(status, 0, stderr);
  assert.match(takes([image({ line: 'light = "GP23"', type: "Pin.output" }, "_seed")]).stderr, /no such entry/);
});

test("in the site's picture each contact leads to its card, and needs no script", () => {
  const html = figuresOf(ENTRIES).get("docs/pictures/pico_pins.svg");
  const leads = [...html.matchAll(/<a href="#([^"]+)"/g)].map(([, to]) => to);
  const cards = [...html.matchAll(/<section id="([^"]+)"/g)].map(([, id]) => id);
  assert.equal(new Set(leads).size, 40);
  assert.deepEqual(leads, cards);
  assert.ok(leads.includes("gp16") && leads.includes("3v3-en") && leads.includes("gnd-38"));
  assert.doesNotMatch(html, /<script| style=| on\w+=/);
  assert.match(html, /id="gp16">.*?Pin 21: right side, first from the bottom\. It takes 3\.3 V at the most/);
});
