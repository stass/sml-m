// SPDX-License-Identifier: BSD-2-Clause
//
// A board's drawing (elements.mjs) as a file of its own, an SVG that GitHub shows in a page and
// any browser opens: what of it is to be seen, in the page's own inks.  SITE is the site's
// directory, in the environment.

import { readFileSync } from "node:fs";
import { join } from "node:path";
import { pathToFileURL } from "node:url";

const { SITE } = process.env;
const ofSite = (name) => import(pathToFileURL(join(SITE, `${name}.js`)));
const { constants } = await ofSite("page_tables");
const { BETWEEN, LENS, lightsOf, PITCH } = await ofSite("led_wall");
const { FRAME, PANEL_HEIGHT, WIDTH } = await ofSite("wall");

// The rules of a style in their order, each with what it is for.
const rulesOf = (name) => [...readFileSync(new URL(`../${name}`, import.meta.url), "utf8").replace(/\/\*[^]*?\*\//g, "").matchAll(/([^{}]+)(\{[^}]*\})/g)]
  .map(([, selectors, body]) => ({ selectors: selectors.split(",").map((selector) => selector.trim()), body }));
// What every drawing of the site has: the names of the inks, and the inks of a shape.  The
// style of the page begins with them.
const common = rulesOf("page.css");
const RULES = [...[":root", "svg", ".red", ".sun"].map((name) => common.find(({ selectors }) => selectors.join() === name)), ...rulesOf("board.css")];

const isSeen = (element) => !element.classList.contains("away") && !element.classList.contains("over") && element.getAttribute("opacity") !== "0";

function markupOf(element) {
  if (!isSeen(element)) return "";
  const attributes = [...element.attributes].filter(([name]) => !name.startsWith("data-") || name === "data-part")
    .map(([name, value]) => ` ${name}="${value}"`).join("");
  return `<${element.tag}${attributes}>${element.textContent}${element.children.map(markupOf).join("")}</${element.tag}>`;
}

// Only the rules for what the drawing has, so that the look of another part changes no file.
function styleOf(markup) {
  const has = (name) => new RegExp(`"(?:[^"]* )?${name}[" ]`).test(markup);
  return RULES.map(({ selectors, body }) => ({
    selectors: selectors.filter((selector) => [...selector.matchAll(/(?:\.|data-part=)([\w-]+)/g)].every(([, name]) => has(name))), body,
  })).filter(({ selectors }) => selectors.length > 0).map(({ selectors, body }) => `${selectors.join(", ")} ${body}`).join("\n");
}

// The drawing, with a picture of its width above it if it has one.  Rules can ask for the
// class of the drawing itself, which a group has here.
export function drawnAlone(svg, above = { height: 0, markup: "" }) {
  const name = svg.getAttribute("class");
  const shapes = svg.children.map(markupOf);
  const board = name === null ? shapes : [`<g class="${name}">`, ...shapes, "</g>"];
  const markup = [above.markup, ...board].filter((each) => each !== "").join("\n");
  const [left, top, width, height] = svg.getAttribute("viewBox").split(" ").map(Number);
  const [first, whole] = [top - above.height, height + above.height];
  return `<svg xmlns="http://www.w3.org/2000/svg" width="${width}" height="${whole}" viewBox="${left} ${first} ${width} ${whole}">\n` +
    `<style>\n${styleOf(markup)}\n</style>\n` +
    `<rect x="${left}" y="${first}" width="${width}" height="${whole}" fill="var(--sun)"/>\n${markup}\n</svg>\n`;
}

const { panelColumns: COLUMNS, panelRows: ROWS } = constants;
const colorsOf = (lights) => Array.from({ length: COLUMNS * ROWS }, (_, led) => `rgb(${lights.subarray(4 * led, 4 * led + 3).join(" ")})`);
const DARK = new Uint8Array(3 * COLUMNS * ROWS);
const [UNLIT] = colorsOf(lightsOf(DARK));
const middle = (place) => (place + 0.5) * PITCH;

// What the page paints on a panel's canvas for these colors, as shapes in the canvas's own
// dots.  A line of no length with round ends is a round lens.  So each row of lenses with no
// light is one line of such dashes, and over them lie the lit ones, a path for each color.
function lensesOf(colors) {
  const rows = Array.from({ length: ROWS }, (_, row) => `M${middle(0)} ${middle(row)}H${middle(COLUMNS - 1) + 1}`);
  const byColor = new Map();
  colorsOf(lightsOf(colors)).forEach((color, led) => {
    if (color === UNLIT) return;
    const lens = `M${middle(led % COLUMNS)} ${middle(Math.floor(led / COLUMNS))}h0`;
    byColor.set(color, (byColor.get(color) ?? "") + lens);
  });
  return [`<path stroke="${UNLIT}" stroke-dasharray="0 ${PITCH}" d="${rows.join("")}"/>`,
    ...[...byColor].map(([color, lenses]) => `<path stroke="${color}" d="${lenses}"/>`)].join("\n");
}

// The panel in its frame, above the drawing of its board: with these colors, or dark.
export function drawnPanel(colors = DARK) {
  const [width, height] = [COLUMNS * PITCH, ROWS * PITCH];
  const scale = (WIDTH - 2 * FRAME) / width;
  return {
    height: PANEL_HEIGHT,
    markup: `<rect y="${-PANEL_HEIGHT}" width="${WIDTH}" height="${PANEL_HEIGHT}" fill="var(--ink)"/>\n` +
      `<g transform="translate(${FRAME} ${FRAME - PANEL_HEIGHT}) scale(${scale})" stroke-width="${2 * LENS}" stroke-linecap="round">\n` +
      `<rect width="${width}" height="${height}" fill="${BETWEEN}"/>\n${lensesOf(colors)}\n</g>`,
  };
}
