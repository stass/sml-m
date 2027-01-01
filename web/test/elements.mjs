// SPDX-License-Identifier: BSD-2-Clause
//
// Stand-ins for a browser's elements, with as much of them as the page's code asks for:
// Stand for one that a hand or a slider is on, elementOf() for a piece of the page's
// markup, whose every tag is closed, and Plain for one that the page's code makes itself.

// An element of the page, 100 wide and high.
export class Stand extends EventTarget {
  hidden = false;
  max = "255";
  valueAsNumber = 0;
  textContent = "";
  style = {};
  attributes = new Map();
  getAttribute(name) { return this.attributes.get(name) ?? null; }
  setAttribute(name, value) { this.attributes.set(name, value); }
  setPointerCapture() {}
  focus() {}
  getBoundingClientRect() { return { left: 0, top: 0, width: 100, height: 100 }; }
  tell(type, pointerId, clientX = 0, clientY = 0) {
    this.dispatchEvent(Object.assign(new Event(type), { pointerId, clientX, clientY, button: 0 }));
  }
}

class Drawn {
  textContent = "";
  parent = undefined;
  constructor(tag, attributes, children = []) {
    this.tag = tag;
    this.attributes = attributes;
    this.replaceChildren(...children);
  }
  getAttribute(name) { return this.attributes.get(name) ?? null; }
  setAttribute(name, value) { this.attributes.set(name, value); }
  replaceChildren(...children) {
    this.children = children;
    for (const child of children) child.parent = this;
  }
  cloneNode() {
    return new Drawn(this.tag, new Map(this.attributes), this.children.map((child) => child.cloneNode()));
  }
  get classList() {
    const names = () => new Set((this.getAttribute("class") ?? "").split(" ").filter((name) => name !== ""));
    const set = (name, on) => {
      const all = names();
      if (on) all.add(name);
      else all.delete(name);
      this.setAttribute("class", [...all].join(" "));
    };
    return { contains: (name) => names().has(name), add: (name) => set(name, true), remove: (name) => set(name, false), toggle: set };
  }
  // One piece of a selector: a tag, classes and attributes with their values.
  fits(piece) {
    const [tag] = /^\w*/.exec(piece);
    return (tag === "" || tag === this.tag) &&
      [...piece.matchAll(/\.([\w-]+)/g)].every(([, name]) => this.classList.contains(name)) &&
      [...piece.matchAll(/\[([\w-]+)(?:="([^"]*)")?\]/g)].every(([, name, value]) =>
        this.attributes.has(name) && (value === undefined || this.getAttribute(name) === value));
  }
  // Pieces with a space between them: each somewhere inside the one before.
  querySelectorAll(selector) {
    const pieces = selector.split(" ");
    const all = [];
    const walk = (element, met) => {
      for (const child of element.children) {
        const fits = child.fits(pieces[met]);
        if (fits && met === pieces.length - 1) all.push(child);
        walk(child, fits && met < pieces.length - 1 ? met + 1 : met);
      }
    };
    walk(this, 0);
    return all;
  }
  querySelector(selector) { return this.querySelectorAll(selector)[0] ?? null; }
  closest(piece) { return this.fits(piece) ? this : this.parent?.closest(piece) ?? null; }
}

export function elementOf(markup) {
  const open = [new Drawn("", new Map())];
  for (const [, end, tag, attributes, closed, text] of markup.matchAll(/<(\/?)(\w+)([^>]*?)(\/?)>([^<]*)/g)) {
    if (end !== "") {
      open.pop();
      continue;
    }
    const element = new Drawn(tag, new Map([...attributes.matchAll(/([\w-]+)="([^"]*)"/g)].map(([, name, value]) => [name, value])));
    const parent = open.at(-1);
    parent.replaceChildren(...parent.children, element);
    if (closed !== "") continue;
    element.textContent = text;
    open.push(element);
  }
  return open[0].children[0];
}

// The most that one call may put into an element: some browsers take tens of thousands,
// and none takes them without end.
const MOST_AT_ONCE = 1000;

function few(children) {
  if (children.length > MOST_AT_ONCE) throw new RangeError(`${children.length} arguments in one call`);
  return children;
}

// An element with a text or with others in it, by whichever was put there last.
export class Plain extends EventTarget {
  children = [];
  attributes = new Map();
  hidden = false;
  constructor(text = "") {
    super();
    this.textContent = text;
  }
  get textContent() { return this.children.map((child) => (typeof child === "string" ? child : child.textContent)).join(""); }
  set textContent(text) { this.children = text === "" ? [] : [text]; }
  get firstElementChild() { return this.children.find((child) => typeof child !== "string"); }
  append(...children) { this.children.push(...few(children)); }
  replaceChildren(...children) { this.children = few(children); }
  setAttribute(name, value) { this.attributes.set(name, value); }
}
