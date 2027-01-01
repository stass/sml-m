// SPDX-License-Identifier: BSD-2-Clause
//
// A board's drawing (elements.mjs) as a file of its own, an SVG that GitHub shows in a page and
// any browser opens: what of it is to be seen, in the page's own inks.

import { readFileSync } from "node:fs";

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

export function drawnAlone(svg) {
  const markup = svg.children.map(markupOf).filter((each) => each !== "").join("\n");
  const [left, top, width, height] = svg.getAttribute("viewBox").split(" ").map(Number);
  return `<svg xmlns="http://www.w3.org/2000/svg" width="${width}" height="${height}" viewBox="${left} ${top} ${width} ${height}">\n` +
    `<style>\n${styleOf(markup)}\n</style>\n` +
    `<rect x="${left}" y="${top}" width="${width}" height="${height}" fill="var(--sun)"/>\n${markup}\n</svg>\n`;
}
