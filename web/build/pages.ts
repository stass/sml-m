// pages: the pages of the guide as HTML, each from its file of docs/, and the map of the
// site.  A link names a file, as on GitHub, and becomes the address of the file's page, or
// of the file at the repository where it has none.

import { existsSync, globSync, readFileSync, realpathSync, statSync } from "node:fs";
import { basename, posix, resolve } from "node:path";
import { entrance, sections, type Page } from "./guide.ts";
import { letters, wordmark } from "./letters.ts";
import { readMarkdown, type Heading, type Pictured, type Read, type Written } from "./markdown.ts";
import { escaped } from "./paint.ts";
import { projectIn, stepIn, type Choice } from "./player.ts";
import { refuse } from "./refusal.ts";
import { ADDRESS, type Release } from "./release.ts";
import type { Step } from "./steps.ts";

// What the site gets, by its path there: texts, and the files of pictures.
export type Guide = { readonly texts: ReadonlyMap<string, string>; readonly pictures: ReadonlyMap<string, string> };

// The steps of a page that has a board, the program of each as the player has it, and the board.
export type Tutorial = { readonly steps: readonly Step[]; readonly choices: readonly Choice[]; readonly stage: string };

// A text with each {{NAME}} in it replaced by the part of that name; each part has a place.
export function filled(file: string, text: string, parts: Readonly<Record<string, string>>): string {
  const left = new Set(Object.keys(parts));
  const page = text.replace(/\{\{([\w.]+)\}\}/g, (_, name: string) => {
    left.delete(name);
    return parts[name] ?? refuse(`${file} wants a part that there is not: ${name}`);
  });
  if (left.size > 0) refuse(`${file} has no place for ${[...left].join(", ")}`);
  return page;
}

// A file or a directory of the sources by this very name: a Mac's disk finds one by a name
// with other capitals too, and the repository does not.
const isThere = (named: string): boolean =>
  !named.startsWith("..") && existsSync(named) && realpathSync.native(named) === resolve(realpathSync.native("."), named);

// From one address of the site to another, both below the site's own.
const way = (from: string, to: string): string => {
  const path = posix.relative(`/${from}`, `/${to}`);
  return path === "" ? "./" : to === "" || to.endsWith("/") ? `${path}/` : path;
};

// The bar of sections, for the page at this address.
export function barFor(at: string): string {
  const current = (section: string): string => {
    if (at === section) return ' aria-current="page"';
    return at.startsWith(section) ? ' aria-current="true"' : "";
  };
  return sections.map((section) => `<a href="${way(at, section.at)}"${current(section.at)}>${section.name}</a>`).join("");
}

// The pages by their files, when the list is sound: each has what is its own alone, and no
// page of the directories that hold nothing else is forgotten.
function byTheirFiles(pages: readonly Page[]): ReadonlyMap<string, Page> {
  for (const key of ["file", "at", "title", "description"] as const) {
    const twice = pages.find((page, i) => pages.findIndex((other) => other[key] === page[key]) < i);
    if (twice !== undefined) refuse(`two pages have one ${key}: ${twice[key]}`);
  }
  for (const { file, at } of pages) {
    if (!isThere(file)) refuse(`the guide has no file ${file}`);
    if (!/^(?:[a-z0-9]+(?:-[a-z0-9]+)*\/)+$/.test(at)) refuse(`${file} has an address that is not words in lower case: ${at}`);
    if (at !== entrance.at && !sections.some((section) => at.startsWith(section.at))) refuse(`${file} is in no section: ${at}`);
  }
  const byFile = new Map(pages.map((page) => [page.file, page]));
  const forgotten = globSync("docs/{guide,language,tutorials}/*.md").filter((file: string) => !byFile.has(file));
  if (forgotten.length > 0) refuse(`the guide's list lacks ${forgotten.join(", ")}`);
  return byFile;
}

// The headings of the second rank, for a page that has enough of them to choose among.
function contentsOf(headings: readonly Heading[]): string {
  const places = headings.filter(({ level }) => level === 2);
  if (places.length < 3) return "";
  const list = places.map(({ anchor, html }) => `<li><a href="#${escaped(anchor)}">${withoutLinks(html)}</a></li>`);
  return `<div class="contents" role="navigation" aria-label="On this page"><details><summary>On this page</summary><ul>${list.join("\n")}</ul></details></div>`;
}

const withoutLinks = (html: string): string => html.replace(/<\/?a\b[^>]*>/g, "");

// What guide.css has to know of a step's board: whether it is higher than it is wide, and how
// many sliders its parts have.  The step's picture says both, since it is drawn as the board is.
function kindOf(file: string): string {
  const picture = readFileSync(file, "utf8");
  const box = /viewBox="\S+ \S+ (\S+) (\S+)"/.exec(picture) ?? refuse(`${file} does not say how large it is`);
  const [width, height] = [Number(box[1]), Number(box[2])];
  const sliders = picture.includes('data-part="potentiometer"') ? " one-slider" : /data-part="dht/.test(picture) ? " two-sliders"
    : picture.includes('data-part="microphone"') ? " one-clap" : "";
  return (height > width ? " high" : "") + sliders;
}

// What the page says above its text where no board comes: without scripts, and by held.js where
// its own script is not there.
const ABSENT = `<noscript><p class="absent">The programs of this page run in a browser that has scripts on.</p></noscript>\n<p class="absent" id="absent" hidden></p>\n`;

// A tutorial's code finds some elements by their names, and would find a heading first.
function refuseNamesOf(html: string, file: string, headings: readonly Heading[]): void {
  const names = [...html.replace(/<h[1-3] id="[^"]*"/g, "").matchAll(/ id="([^"]*)"/g)].map(([, name]) => name);
  const taken = headings.find(({ anchor }) => names.includes(anchor));
  if (taken !== undefined) refuse(`${file} has a heading whose anchor is the name of another part of the page: ${taken.anchor}`);
}

// What is allowed to a page with a board beyond what any page is.
const ALLOWED = "script-src 'self'; connect-src 'self'; worker-src 'self'; ";
const headFor = (top: string): string =>
  `<link rel="stylesheet" href="${top}board.css">\n<script src="${top}held.js"></script>\n<script type="module" src="${top}tutorial.js"></script>\n<link rel="modulepreload" href="${top}player.js">\n`;

const mapOf = (addresses: readonly string[]): string =>
  `<?xml version="1.0" encoding="UTF-8"?>\n<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">\n` +
  `${addresses.map((at) => `<url><loc>${escaped(ADDRESS + at)}</loc></url>`).join("\n")}\n</urlset>\n`;

// What the site puts into pages of the guide: the tutorials by their files, and by the file
// of a picture what stands in its place.
export type Parts = { readonly tutorials?: ReadonlyMap<string, Tutorial>; readonly drawn?: ReadonlyMap<string, string> };

// The guide from this list of pages, in this template, with these parts, and with it the
// landing page, whose links to files of docs/ are turned into addresses too.
export function guideOf(
  pages: readonly Page[], template: string, landing: string, { source, placeOf }: Release,
  { tutorials = new Map(), drawn = new Map() }: Parts = {},
): Guide {
  const byFile = byTheirFiles(pages);
  const pictures = new Map<string, string>();
  // The links to a page of the guide: from where, to which, and to which of its headings.
  const followed: { readonly from: string; readonly to: string; readonly anchor: string }[] = [];

  // The address of what a file of the sources names by this link, for the page at an address.
  function addressOf(file: string, at: string, link: string): string {
    if (/^https:\/\//.test(link)) return link;
    const [path, anchor = ""] = link.split("#") as [string, string?];
    const named = path === "" ? file : posix.join(posix.dirname(file), path).replace(/\/$/, "");
    if (path.startsWith("/") || !isThere(named)) refuse(`${file} leads to what is not there: ${link}`);
    const behind = anchor === "" ? "" : `#${anchor}`;
    const page = byFile.get(named);
    if (page === undefined) return placeOf(named, statSync(named).isDirectory()) + behind;
    followed.push({ from: file, to: named, anchor });
    return page.file === file && anchor !== "" ? behind : way(at, page.at) + behind;
  }

  function pictureOf(file: string, at: string, link: string): string {
    const named = posix.join(posix.dirname(file), link);
    if (!/\.svg$/.test(named) || !isThere(named)) refuse(`${file} shows what is no picture of ours: ${link}`);
    const place = `pictures/${basename(named)}`;
    if ((pictures.get(place) ?? named) !== named) refuse(`two pictures have one name: ${basename(named)}`);
    pictures.set(place, named);
    return way(at, place);
  }

  // What stands in a tutorial's text in the place of a block with a file: the step's program with
  // all that belongs to it, and its project file.  The block of that is the first step's that has
  // it, and a later one has the file again beside its program.
  function blockIn({ steps, choices }: Tutorial, { file, at }: Page, block: Written, markup: string): string {
    const projects = steps.findIndex(({ projectLine }) => projectLine === block.line);
    if (projects >= 0) return projectIn(choices[projects]!);
    const index = steps.findIndex(({ line }) => line === block.line);
    if (index < 0) return markup;
    const { heading, picture, projectLine } = steps[index]!;
    return stepIn(choices[index]!, {
      number: index + 1, heading: heading.anchor,
      hasProject: steps.findIndex((step) => step.projectLine === projectLine) === index,
      picture: picture === undefined ? "" : `<img src="${escaped(pictureOf(file, at, picture.from))}" alt="${escaped(picture.shown)}">`,
      kind: picture === undefined ? "" : kindOf(posix.join(posix.dirname(file), picture.from)),
    });
  }

  // A step's picture stands below its program, in the place of its board, wherever the text has it.
  const placeTaken = (tutorial: Tutorial | undefined, { line }: Pictured): boolean =>
    tutorial !== undefined && tutorial.steps.some(({ picture }) => picture?.line === line);

  const read = new Map<string, Read>(pages.map((page) => {
      const { file, at } = page;
      const tutorial = tutorials.get(file);
      return [file, readMarkdown(file, readFileSync(file, "utf8"), {
        linked: (link) => addressOf(file, at, link),
        pictured: (link) => pictureOf(file, at, link),
        drawn: (picture) => (placeTaken(tutorial, picture) ? "" : drawn.get(posix.join(posix.dirname(file), picture.from))),
        written: (block, markup) => (tutorial === undefined ? markup : blockIn(tutorial, page, block, markup)),
      })];
    }));

  const texts = new Map(pages.map(({ file, at, title, description }) => {
    const { html, headings } = read.get(file)!;
    const tutorial = tutorials.get(file);
    const top = way(at, "");
    const text = tutorial === undefined ? html : `${ABSENT}${html}\n${tutorial.stage}`;
    refuseNamesOf(text, file, headings);
    return [`${at}index.html`, filled("guide.html", template, {
      title: escaped(title), description: escaped(description), address: ADDRESS + at, top,
      letters, wordmark, sections: barFor(at), contents: contentsOf(headings), text,
      beginning: escaped(headings[0]!.anchor),
      learn: way(at, entrance.at), source,
      ...(tutorial === undefined ? { allowed: "", head: "", kind: "" }
        : { allowed: ALLOWED, head: headFor(top), kind: " tutorial" }),
    })];
  }));
  texts.set("sitemap.xml", mapOf(["", ...pages.map(({ at }) => at)]));
  // By this file GitHub's static pages know the domain that they are to answer for.
  texts.set("CNAME", `${new URL(ADDRESS).host}\n`);
  // The landing page lies above docs/, as the README does, and so its links begin there.
  texts.set("index.html", landing.replace(/ href="(docs\/[^"]*)"/g,
    (_, link: string) => ` href="${escaped(addressOf("index.html", "", link))}"`));

  for (const { from, to, anchor } of followed) {
    const isThere = anchor === "" || read.get(to)!.headings.some((heading) => heading.anchor === anchor);
    if (!isThere) refuse(`${from} leads to a heading that ${to} has not: ${anchor}`);
  }
  const unused = [...drawn.keys()].find((picture) => !pages.some(({ file }) => read.get(file)!.html.includes(drawn.get(picture)!)));
  if (unused !== undefined) refuse(`no page shows ${unused}, which the site has in its place`);
  const alone = pages.find(({ file }) => !followed.some(({ from, to }) => to === file && from !== file));
  if (alone !== undefined) refuse(`no page leads to ${alone.file}`);
  return { texts, pictures };
}
