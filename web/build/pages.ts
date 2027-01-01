// pages: the pages of the guide as HTML, each from its file of docs/, and the map of the
// site.  A link names a file, as on GitHub, and becomes the address of the file's page, or
// of the file at the repository where it has none.

import { existsSync, globSync, readFileSync, realpathSync, statSync } from "node:fs";
import { basename, posix, resolve } from "node:path";
import { entrance, sections, type Page } from "./guide.ts";
import { letters, wordmark } from "./letters.ts";
import { readMarkdown, type Heading, type Read } from "./markdown.ts";
import { escaped } from "./paint.ts";
import { refuse } from "./refusal.ts";
import { ADDRESS, type Release } from "./release.ts";

// What the site gets, by its path there: texts, and the files of pictures.
export type Guide = { readonly texts: ReadonlyMap<string, string>; readonly pictures: ReadonlyMap<string, string> };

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
// page of the two directories that hold nothing else is forgotten.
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
  const forgotten = globSync("docs/{guide,language}/*.md").filter((file: string) => !byFile.has(file));
  if (forgotten.length > 0) refuse(`the guide's list lacks ${forgotten.join(", ")}`);
  return byFile;
}

// The headings of the second rank, for a page that has enough of them to choose among.
function contentsOf(headings: readonly Heading[]): string {
  const places = headings.filter(({ level }) => level === 2);
  if (places.length < 3) return "";
  const list = places.map(({ anchor, html }) => `<li><a href="#${escaped(anchor)}">${html.replace(/<\/?a\b[^>]*>/g, "")}</a></li>`);
  return `<div class="contents" role="navigation" aria-label="On this page"><details><summary>On this page</summary><ul>${list.join("\n")}</ul></details></div>`;
}

const mapOf = (addresses: readonly string[]): string =>
  `<?xml version="1.0" encoding="UTF-8"?>\n<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">\n` +
  `${addresses.map((at) => `<url><loc>${escaped(ADDRESS + at)}</loc></url>`).join("\n")}\n</urlset>\n`;

// The guide from this list of pages, in this template, and with it the landing page, whose
// links to files of docs/ are turned into addresses too.  Where a page shows a picture that
// is in drawn, by its file, the site has that in its place.
export function guideOf(pages: readonly Page[], template: string, landing: string, { source, placeOf }: Release,
  drawn: ReadonlyMap<string, string> = new Map()): Guide {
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

  const read = new Map<string, Read>(pages.map(({ file, at }) =>
    [file, readMarkdown(file, readFileSync(file, "utf8"), {
      linked: (link) => addressOf(file, at, link),
      pictured: (link) => pictureOf(file, at, link),
      drawn: (link) => drawn.get(posix.join(posix.dirname(file), link)),
    })]));

  const texts = new Map(pages.map(({ file, at, title, description }) => {
    const { html, headings } = read.get(file)!;
    return [`${at}index.html`, filled("guide.html", template, {
      title: escaped(title), description: escaped(description), address: ADDRESS + at, top: way(at, ""),
      letters, wordmark, sections: barFor(at), contents: contentsOf(headings), text: html,
      beginning: escaped(headings[0]!.anchor),
      learn: way(at, entrance.at), source,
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
