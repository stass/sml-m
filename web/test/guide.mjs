// SPDX-License-Identifier: BSD-2-Clause
//
// The pages of the guide: what their Markdown becomes, what the build refuses, and what
// each page of the site has:
//
//	node --test guide.mjs
//
// Run where the repository begins.  In the environment are SITE, which web/build/site.ts
// wrote, and WORK, a directory of this test's own.

import assert from "node:assert/strict";
import { mkdirSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { test } from "node:test";
import { pages, sections } from "../build/guide.ts";
import { readMarkdown } from "../build/markdown.ts";
import { guideOf } from "../build/pages.ts";
import { ADDRESS, releaseOf } from "../build/release.ts";
import { stageOf } from "../build/player.ts";
import { stepsOf } from "../build/steps.ts";

const { SITE, WORK } = process.env;

const read = (text) => readMarkdown("a.md", text, { linked: (to) => to, pictured: (from) => from });
// What the lines below a page's heading become.
const html = (text) => read(`# A page\n\n${text}`).html.replace('<h1 id="a-page">A page</h1>\n', "");

test("each form of the Markdown becomes what it means", () => {
  const forms = [
    ["one\ntwo **three** `four`", "<p>one\ntwo <b>three</b> <code>four</code></p>"],
    ["[a `b`](c.md#d) and ![e](f.svg)", '<p><a href="c.md#d">a <code>b</code></a> and <img src="f.svg" alt="e"></p>'],
    ["- one\n- two\n  more", "<ul>\n<li>one</li>\n<li>two\nmore</li>\n</ul>"],
    ["2. one\n\n   two\n3. three", '<ol start="2">\n<li>one\n<p>two</p></li>\n<li>three</li>\n</ol>'],
    ["1. one\n\n   ```sh\n   a  b\n   ```", "<ol>\n<li>one\n<pre>a  b</pre></li>\n</ol>"],
    ["| a | b |\n|---|---|\n| `c \\| d` | \\| |",
      '<div class="table"><table><thead><tr><th>a</th><th>b</th></tr></thead>\n<tbody><tr><td><code>c | d</code></td><td>|</td></tr></tbody></table></div>'],
    ["```sml from\nval a = \"<\"\n\n(* b *)\n```", "<pre><b>val</b> a = &quot;&lt;&quot;\n\n<i>(* b *)</i></pre>"],
    ["```toml\n[devices]\nled = 1\n```", "<pre><b>[devices]</b>\nled = 1</pre>"],
    ["```python\nn < 1\n```", "<pre class=\"before\">n &lt; 1</pre>"],
    ["`` a `b` ``", "<p><code>a `b`</code></p>"],
    ["2 * 3, a_b and 5 < 6", "<p>2 * 3, a_b and 5 &lt; 6</p>"],
    ["in\n8192. A number begins no list within a text", "<p>in\n8192. A number begins no list within a text</p>"],
  ];
  for (const [text, wanted] of forms) assert.equal(html(text), wanted, text);
});

test("every sign of a text that means something in HTML is escaped, in a text and in an attribute", () => {
  const signs = '<b onclick="x">&amp;</b>';
  const escaped = "&lt;b onclick=&quot;x&quot;&gt;&amp;amp;&lt;/b&gt;";
  assert.equal(html(`\`${signs}\``), `<p><code>${escaped}</code></p>`);
  for (const language of ["", "sml", "text"]) assert.doesNotMatch(html(`\`\`\`${language}\n${signs}\n\`\`\``), /<b o|&amp;<|"/);
  assert.equal(html('![a" onerror="b](c"d.svg)'), '<p><img src="c&quot;d.svg" alt="a&quot; onerror=&quot;b"></p>');
  assert.equal(html('[a](b"onclick="c)'), '<p><a href="b&quot;onclick=&quot;c">a</a></p>');
});

test("a heading has the anchor that GitHub gives it", () => {
  const { headings } = read("# A page\n\n## `smlm`, command by command\n\n### 2. What's <= 3 \u00b5s?");
  assert.deepEqual(headings.map(({ anchor }) => anchor), ["a-page", "smlm-command-by-command", "2-whats--3-\u00b5s"]);
});

test("a form that the site does not read is refused, with its line", () => {
  const forms = [
    "a <b>c</b>", "> said", "a *leaning* word", "a _leaning_ word", "***", "a\n---", "+ one", "    code", "#### small", "a `b", "a **b",
    "&nbsp;", "https://other.example", "[a]: b", "[a](b c)", "[a][b]", "```sml\nval", "| a |", "| a |\n|---|\n| b | c |", "- a\nb", "1. a\n  b", "# Another", "## A page",
    "[![a](b.svg)](c.md)", "a | b\n--- | ---", "1) one", "a  \nb", "a\\\nb", "_`a`_", "_(aside)_", "- [ ] task", "| a |\n|---|\n| b |\nc", "## Closed ##", "``a`",
  ];
  for (const text of forms) assert.throws(() => html(text), /^Error: a\.md:\d: /, text);
  assert.throws(() => html("a\nb\n\n> c"), /a\.md:6: /);
});

// A small guide in a directory of its own, built there.
const LIST = [
  { file: "docs/README.md", at: "learn/", title: "Learn", description: "Begin." },
  { file: "docs/language/one.md", at: "language/", title: "One", description: "The first." },
  { file: "docs/guide/two.md", at: "tutorials/two/", title: "Two", description: "The second." },
];
const TEXTS = {
  "docs/README.md": "# Learn\n\n[One](language/one.md), [two](guide/two.md#a-part)",
  "docs/language/one.md": "# One\n\n[two](../guide/two.md), [an example](../../examples/a/a.sml), [all](../../examples), ![a dot](dot.svg)",
  "docs/language/dot.svg": "<svg/>",
  "docs/guide/two.md": "# Two\n\n## A part\n\n[above](#a-part), [elsewhere](https://other.example/a?b&c)",
  "examples/a/a.sml": "",
};
const TEMPLATE = "{{title}}|{{description}}|{{address}}|{{top}}|{{letters}}{{wordmark}}{{sections}}{{contents}}{{learn}}{{source}}{{beginning}}{{allowed}}{{head}}{{kind}}\n{{text}}";
const LANDING = '<a href="docs/README.md">';

function built({ list = LIST, texts = {}, landing = LANDING, parts } = {}) {
  const here = process.cwd();
  rmSync(WORK, { recursive: true, force: true });
  for (const [name, text] of Object.entries({ ...TEXTS, ...texts })) {
    mkdirSync(dirname(join(WORK, name)), { recursive: true });
    writeFileSync(join(WORK, name), text);
  }
  process.chdir(WORK);
  try {
    return guideOf(list, TEMPLATE, landing, releaseOf("0.1"), parts);
  } finally {
    process.chdir(here);
  }
}

test("a link to a file becomes the address of its page, or of the file at the repository", () => {
  const { texts, pictures } = built();
  const repository = "https://github.com/stass/sml-m";
  assert.match(texts.get("language/index.html"), new RegExp(
    `<a href="../tutorials/two/">two</a>, <a href="${repository}/blob/v0.1/examples/a/a.sml">an example</a>, ` +
    `<a href="${repository}/tree/v0.1/examples">all</a>, <img src="../pictures/dot.svg" alt="a dot">`));
  assert.match(texts.get("learn/index.html"), /<a href="\.\.\/language\/">One<\/a>, <a href="\.\.\/tutorials\/two\/#a-part">two/);
  assert.match(texts.get("tutorials/two/index.html"), /<a href="#a-part">above<\/a>, <a href="https:\/\/other\.example\/a\?b&amp;c">/);
  assert.equal(texts.get("index.html"), '<a href="learn/">');
  assert.deepEqual([...pictures], [["pictures/dot.svg", "docs/language/dot.svg"]]);
});

test("a picture that is a paragraph alone gives way to what the site has for it", () => {
  const drawn = new Map([["docs/language/dot.svg", "<svg>$&</svg>"]]);
  const alone = built({ parts: { drawn }, texts: { "docs/language/one.md": "# One\n\n![a dot](dot.svg)\n\n[two](../guide/two.md) ![a dot](dot.svg)" } });
  assert.match(alone.texts.get("language/index.html"), /<\/h1>\n<svg>\$&<\/svg>\n<p><a href="[^"]*">two<\/a> <img src="[^"]*dot\.svg" alt="a dot"><\/p>/);
  assert.throws(() => built({ parts: { drawn } }), /no page shows docs\/language\/dot\.svg, which the site has in its place/);
});

test("what would be wrong in the guide is refused", () => {
  const changed = (i, change) => LIST.map((page, j) => (i === j ? { ...page, ...change } : page));
  const faults = [
    [{ texts: { "docs/README.md": "# A\n\n[b](gone.md)" } }, /docs\/README\.md leads to what is not there: gone\.md/],
    [{ texts: { "docs/README.md": "# A\n\n[b](../../../../etc/hosts)" } }, /leads to what is not there/],
    [{ texts: { "docs/README.md": "# A\n\n[b](javascript:c)" } }, /leads to what is not there/],
    [{ texts: { "docs/README.md": "# A\n\n[One](language/one.md), [two](guide/two.md#a-whole)" } }, /a heading that docs\/guide\/two\.md has not: a-whole/],
    [{ texts: { "docs/guide/two.md": "# Two\n\n## A part\n\n[a](#part)" } }, /a heading that docs\/guide\/two\.md has not: part/],
    [{ texts: { "docs/language/one.md": "# One\n\n![a](https://other.example/a.png)" } }, /what is no picture of ours/],
    [{ texts: { "docs/language/three.md": "# Three" } }, /the guide's list lacks docs\/language\/three\.md/],
    [{ landing: LANDING + '<a href="docs/gone.md">' }, /index\.html leads to what is not there: docs\/gone\.md/],
    [{ landing: LANDING + '<a class="x" href="docs/gone.md">' }, /index\.html leads to what is not there: docs\/gone\.md/],
    [{ texts: { "docs/README.md": "# A\n\n[b](language/One.md)" } }, /leads to what is not there: language\/One\.md/],
    [{ landing: "" }, /no page leads to docs\/README\.md/],
    [{ list: changed(1, { file: "docs/gone.md" }) }, /has no file docs\/gone\.md/],
    [{ list: changed(1, { title: "Two" }) }, /two pages have one title: Two/],
    [{ list: changed(1, { description: "Begin." }) }, /two pages have one description/],
    [{ list: changed(1, { at: "tutorials/two/" }) }, /two pages have one at/],
    [{ list: changed(1, { at: "language/One.html" }) }, /not words in lower case/],
    [{ list: changed(1, { at: "elsewhere/one/" }) }, /is in no section/],
  ];
  for (const [fault, said] of faults) assert.throws(() => built(fault), said);
  const { texts } = built({ list: changed(1, { title: '</title><script src="a">', description: '"><script>' }) });
  assert.match(texts.get("language/index.html"), /^&lt;\/title&gt;&lt;script src=&quot;a&quot;&gt;\|&quot;&gt;&lt;script&gt;\|/);
});

// A page with two steps, each a program, and the second with the wires of the first.
const STEPS = "# A\n\n## One\n\n```toml a.toml\n[devices]\n```\n\n```sml a.sml\nfun main () = ()\n```\n\n## Two\n\n```sml\nmain\n```\n\n```sml a.sml\nval b = 1\n```\n";
function stepsIn(text) {
  const file = join(WORK, "steps.md");
  mkdirSync(WORK, { recursive: true });
  writeFileSync(file, text);
  return stepsOf({ file, at: "tutorials/a/", board: "pico" });
}

test("a step is a section with a whole program, and has the last project file before it", () => {
  assert.deepEqual(stepsIn(STEPS).map(({ name, heading, program, project, line, projectLine }) => [name, heading.anchor, program, project, line, projectLine]), [
    ["tutorials/a/1/a", "one", "fun main () = ()\n", "[devices]\n", 9, 5],
    ["tutorials/a/2/a", "two", "val b = 1\n", "[devices]\n", 19, 5],
  ]);
  assert.deepEqual(stepsOf({ file: "gone.md", at: "tutorials/a/" }), []);
  const faults = [
    [STEPS.replace("## One\n", ""), /steps\.md:8: a step's program stands below a heading/],
    [STEPS.replace("## Two\n", ""), /steps\.md:18: a step has one program/],
    [STEPS.replace("toml a.toml", "toml"), /steps\.md:9: no a\.toml stands before/],
    [STEPS.replace("toml a.toml", "toml b.toml"), /steps\.md:9: no a\.toml stands before/],
    [STEPS.replace("sml a.sml", "sml a.b.sml"), /steps\.md:9: a step's program has a name of .* not a\.b\.sml/],
    ["# A\n\n```sml\nmain\n```\n", /has a board and no step/],
  ];
  for (const [text, said] of faults) assert.throws(() => stepsIn(text), said);
});

// The page with the two steps and a picture for each, the first of which stands once more behind
// them, as the site has it.
function steppedPage(text) {
  const file = "docs/guide/two.md";
  const picture = (size, part) => `<svg viewBox="0 -9 ${size}"><g data-part="${part}"/></svg>`;
  const texts = {
    [file]: text, "docs/guide/pictures/two-1.svg": picture("336 208", "potentiometer"), "docs/guide/pictures/two-2.svg": picture("336 386", "dht11"),
  };
  built({ texts });
  const here = process.cwd();
  process.chdir(WORK);
  const steps = stepsOf({ file, at: "tutorials/two/", board: "pico" });
  process.chdir(here);
  const choices = steps.map(({ name, board, program, project }) => ({ name, board, libraries: [], program, project }));
  const stage = stageOf(choices, [{ board: "pico", picture: "" }]);
  return built({ texts, parts: { tutorials: new Map([[file, { steps, choices, stage }]]) } }).texts.get("tutorials/two/index.html");
}
const shown = (number) => `![step ${number}](pictures/two-${number}.svg)\n\n`;
const STEPPED = `${STEPS.replace("# A\n", "# A\n\n## A part\n").replace("```toml", `${shown(1)}$&`)}\n${shown(2)}## After\n\n${shown(1)}`;

test("a step is its program, its board's place with its picture, and what it says", () => {
  const page = steppedPage(STEPPED);
  const order = [...page.matchAll(/<h2 id="(?<heading>[^"]*)"|class="(?<part>program|project|act|place|out|try[^"]*)"|<img src="[^"]*(?<image>two-\d)\.svg"/g)]
    .map(({ groups: { heading, part, image } }) => heading ?? part ?? image);
  assert.deepEqual(order, [
    "a-part", "one", "project", "try one-slider", "program", "act", "place", "two-1", "out",
    "two", "try high two-sliders", "program", "project", "act", "place", "two-2", "out", "after", "two-1",
  ]);
  // The project file that the text has is not there again, and the other is folded.
  assert.equal(page.match(/<details class="project"/g).length, 1);
  assert.match(page, /role="group" aria-labelledby="two">[^]*id="run-2" type="button" aria-labelledby="run-2 two"/);
});

test("a heading of a tutorial that is called as another part of the page is refused", () => {
  const withHeading = (heading) => () => steppedPage(STEPPED.replace("## After", `## ${heading}`));
  assert.match(withHeading("Gone")(), /id="gone"/);
  for (const name of ["Stage", "Run-1", "Absent"]) assert.throws(withHeading(name), new RegExp(`two\\.md has a heading .*: ${name.toLowerCase()}$`), name);
});

const pageAt = (at) => readFileSync(join(SITE, at, "index.html"), "utf8");

const SCRIPTS = /<script(?: type="module")? src="(?:\.\.\/)+(?:held|tutorial)\.js"><\/script>/g;

test("each page of the site has its own title and address, the bar, and no script but a tutorial's two", () => {
  for (const { at, title, board } of pages) {
    const page = pageAt(at);
    assert.ok(page.includes(`<title>${title} | SML/M</title>`), at);
    assert.ok(page.includes(`<link rel="canonical" href="${ADDRESS}${at}">`), at);
    assert.equal(page.match(/<h1 /g).length, 1, at);
    const [, beginning] = /<a class="skip" href="#([^"]*)">/.exec(page);
    assert.ok(page.includes(`<h1 id="${beginning}">`), at);
    assert.equal(page.match(SCRIPTS)?.length ?? 0, board === undefined ? 0 : 2, at);
    assert.doesNotMatch(page.replace(SCRIPTS, ""), /<script| style=| on\w+=|<style|\{\{/, at);
    const allowed = board === undefined ? "" : "script-src 'self'; connect-src 'self'; worker-src 'self'; ";
    assert.ok(page.includes(`content="default-src 'none'; ${allowed}style-src 'self'; font-src 'self'; img-src 'self'; `), at);
    for (const { name } of sections) assert.ok(page.includes(`>${name}</a>`), at);
    assert.equal(page.match(/ aria-current="(?:page|true)"/g)?.length ?? 0, at === "learn/" ? 0 : 1, at);
  }
});

test("a tutorial says what is missing where scripts are off, and has each of its steps", () => {
  for (const page of pages.filter(({ board }) => board !== undefined)) {
    const html = pageAt(page.at);
    assert.match(html, /<noscript><p class="absent">[^<]*scripts on\.<\/p><\/noscript>/);
    const text = html.slice(html.indexOf("<article>"), html.indexOf("</article>"));
    assert.equal(text.match(/<div class="try[" ]/g).length, stepsOf(page).length);
  }
});

test("no page leads to a file at the repository that has a page here", () => {
  for (const at of ["", ...pages.map(({ at }) => at)]) {
    const led = [...pageAt(at).matchAll(/href="https:\/\/github\.com\/stass\/sml-m\/blob\/[^/]*\/([^"#]*)/g)].map(([, file]) => file);
    assert.deepEqual(led.filter((file) => pages.some((page) => page.file === file)), [], at);
  }
});

test("the map of the site lists every page, and the domain is that of the addresses", () => {
  const map = readFileSync(join(SITE, "sitemap.xml"), "utf8");
  const listed = [...map.matchAll(/<loc>([^<]*)<\/loc>/g)].map(([, address]) => address);
  assert.deepEqual(listed, [ADDRESS, ...pages.map(({ at }) => ADDRESS + at)]);
  assert.equal(readFileSync(join(SITE, "CNAME"), "utf8"), `${new URL(ADDRESS).host}\n`);
});
