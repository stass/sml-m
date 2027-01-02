// SPDX-License-Identifier: BSD-2-Clause
//
// A visitor of the page in a browser engine, who presses keys, holds a pointer and reads
// what the page has.  Playwright drives the engines, but for WebKit on a Mac, which is the
// system's own, in a view (webkit_view.js): Playwright's WebKit answers only where somebody
// is logged in at the Mac's screen.

import { spawn } from "node:child_process";
import { existsSync } from "node:fs";
import { createRequire } from "node:module";
import { join } from "node:path";
import { createInterface } from "node:readline";
import { setTimeout as sleep } from "node:timers/promises";

export const ENGINES = ["chromium", "firefox", "webkit"];
const isOfMac = (name) => name === "webkit" && process.platform === "darwin";

// Run in each page before its own scripts: keeps what goes wrong there.  A copy that
// the engine allows is noted in the page and not made: the clipboard is that of who runs
// the test.
const WATCH = `(${() => {
  globalThis.wrongs = [];
  addEventListener("error", (event) =>
    wrongs.push(event.message ?? `${event.target.outerHTML} did not load`), true);
  addEventListener("unhandledrejection", ({ reason }) => wrongs.push(`unhandled: ${reason}`));
  addEventListener("securitypolicyviolation", ({ blockedURI, effectiveDirective }) =>
    wrongs.push(`the policy refuses ${blockedURI} as ${effectiveDirective}`));
  document.execCommand = (command) => {
    const isAllowed = document.queryCommandEnabled(command);
    const { value, selectionStart, selectionEnd } = document.activeElement;
    if (isAllowed && command === "copy") globalThis.copied = value.slice(selectionStart, selectionEnd);
    return isAllowed;
  };
}})();`;

// A Mac at whose screen nobody is logged in has no display that asks for frames, and with no
// frame nobody is told of what comes into sight or of a window of another size, and no page
// goes smoothly to another place.
const FRAMES = `(${() => {
  const MS = 16;
  document.documentElement.style.scrollBehavior = "auto";
  globalThis.requestAnimationFrame = (work) => setTimeout(() => work(performance.now()), MS);
  const asked = globalThis.matchMedia.bind(globalThis);
  globalThis.matchMedia = (query) => {
    const list = asked(query);
    // The list itself is looked at anew only with a frame.
    Object.defineProperty(list, "matches", { get: () => asked(query).matches });
    let did = list.matches;
    setInterval(() => {
      if (list.matches === did) return;
      did = list.matches;
      list.dispatchEvent(new Event("change"));
    }, MS);
    return list;
  };
  globalThis.IntersectionObserver = class {
    constructor(tell) { this.tell = tell; }
    observe(element) {
      let wasSeen;
      setInterval(() => {
        const { top, bottom } = element.getBoundingClientRect();
        const isSeen = element.checkVisibility() && bottom > 0 && top < innerHeight;
        if (isSeen !== wasSeen) this.tell([{ isIntersecting: isSeen }]);
        wasSeen = isSeen;
      }, MS);
    }
  };
}})();`;

async function madeView({ width, height }, { port }) {
  const words = ["-l", "JavaScript", join(import.meta.dirname, "webkit_view.js"), width, height, port, WATCH + FRAMES];
  // What the system writes to its log on the way says nothing of the page.
  const view = spawn("/usr/bin/osascript", words.map(String), { stdio: ["pipe", "pipe", "ignore"] });
  const ended = new Promise((done) => view.once("exit", done));
  const answers = createInterface({ input: view.stdout })[Symbol.asyncIterator]();
  // One command at a time: each waits for the answer to the one before it.
  const command = (name) => async (...given) => {
    view.stdin.write(`${JSON.stringify([name, ...given])}\n`);
    const { value, done } = await answers.next();
    if (done) throw new Error(`the view ended at ${name}`);
    const [said, answer] = JSON.parse(value);
    if (said !== "ok") throw new Error(answer);
    return answer;
  };
  const names = ["version", "begin", "open", "ask", "press", "hold", "release", "down", "up", "resize"];
  return {
    ...Object.fromEntries(names.map((name) => [name, command(name)])),
    async close() {
      view.stdin.end();
      await ended;
    },
  };
}

async function madePage(browser, viewport, { port }) {
  const context = await browser.newContext({ viewport, proxy: { server: `http://127.0.0.1:${port}` } });
  await context.addInitScript(WATCH);
  const page = await context.newPage();
  const { keyboard, mouse } = page;
  return {
    begin: (address) => page.goto(address, { waitUntil: "commit" }),
    open: (address) => page.goto(address),
    ask: (code) => page.evaluate(code),
    press: (key) => keyboard.press(key),
    hold: (key) => keyboard.down(key),
    release: (key) => keyboard.up(key),
    down: async (x, y) => {
      await mouse.move(x, y);
      await mouse.down();
    },
    up: () => mouse.up(),
    resize: (width, height) => page.setViewportSize({ width, height }),
    close: () => context.close(),
  };
}

const MOST_MS = 20_000;

// The visitor over one of the two above.
function visitorOf(hands) {
  const wrongs = [];
  let at;
  const ask = (work, ...given) => hands.ask(`(${work})(...${JSON.stringify(given)})`);
  const noted = async () => wrongs.push(...await ask(() => globalThis.wrongs?.splice(0) ?? []));

  // Where the pointer comes down on what the selector names, so far across it in shares of
  // its width, once the page has come to rest: there it has to be in sight.
  async function spot(selector, across) {
    const look = () => ask((selector, across) => {
      const element = document.querySelector(selector);
      element.scrollIntoView({ block: "center", inline: "center", behavior: "instant" });
      const { left, top, width, height } = element.getBoundingClientRect();
      const [x, y] = [left + width * across, top + height / 2];
      const over = document.elementFromPoint(x, y);
      return { x, y, isThere: element.contains(over), over: over?.outerHTML.slice(0, 80) };
    }, selector, across);
    let before;
    let now = await look();
    for (let i = 0; i < 40 && !(now.isThere && now.x === before?.x && now.y === before?.y); i++) {
      await sleep(40);
      before = now;
      now = await look();
    }
    if (!now.isThere) throw new Error(`${selector} is not in sight: ${now.over}`);
    return [now.x, now.y];
  }

  const visitor = {
    ask,
    async open(address) {
      await noted();
      await hands.open(address);
      if (address !== "about:blank" && !await ask(() => Array.isArray(globalThis.wrongs))) {
        throw new Error("nothing keeps what goes wrong in the page");
      }
    },
    // Opens the page and waits for none of it.
    begin: hands.begin,
    async until(what, work, ...given) {
      const end = performance.now() + MOST_MS;
      while (!(await ask(work, ...given))) {
        if (performance.now() > end) {
          throw new Error(`never comes: ${what}; the page says: ${await ask(() => [...document.querySelectorAll(".out")].map((out) => out.textContent).join(" | "))}`);
        }
        await sleep(40);
      }
    },
    text: (id) => ask((id) => document.getElementById(id).textContent, id),
    press: hands.press, hold: hands.hold, release: hands.release, resize: hands.resize,
    async type(text) {
      for (const sign of text) await hands.press({ "\n": "Enter", " ": "Space" }[sign] ?? sign);
    },
    async down(selector, across = 0.5) {
      at = await spot(selector, across);
      await hands.down(...at);
    },
    up: () => hands.up(...at),
    async click(selector, across) {
      await visitor.down(selector, across);
      await visitor.up();
    },
    // What went wrong in the pages so far.
    async wrongs() {
      await noted();
      return wrongs;
    },
    close: hands.close,
  };
  return visitor;
}

// The engine of this name, or why it is not run here.
export async function engineOf(name, playwright) {
  if (isOfMac(name)) {
    const view = await madeView({ width: 100, height: 100 }, { port: 1 });
    const version = await view.version();
    await view.close();
    return {
      version: `${version}, the system's own`,
      visitor: async (viewport, internet) => visitorOf(await madeView(viewport, internet)),
      close() {},
    };
  }
  if (!existsSync(join(playwright, "index.js"))) return { missing: "Playwright is not here: make fetch-web fetches it" };
  let browser;
  try {
    browser = await createRequire(import.meta.url)(playwright)[name].launch();
  } catch (error) {
    if (error.message.includes("is not supported on")) return { missing: `Playwright has no ${name} for this system` };
    if (!error.message.includes("Executable doesn't exist")) throw error;
    return { missing: `Playwright's ${name} is not here: make fetch-browsers fetches it` };
  }
  return {
    version: browser.version(),
    visitor: async (viewport, internet) => visitorOf(await madePage(browser, viewport, internet)),
    close: () => browser.close(),
  };
}
