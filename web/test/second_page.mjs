// SPDX-License-Identifier: BSD-2-Clause
//
// A page that the site has not, which holds the player with one program of its own:
//
//	const { address, program } = await secondPage(SITE, internet);
//
// Its text is made as the site's build makes that of its pages, its image by the site's
// own compiler, and internet serves it below the site.  address is the page's there, and
// program the name of its program.

import { readFileSync } from "node:fs";
import { join } from "node:path";
import { boards } from "../build/boards.ts";
import { playerOf } from "../build/player.ts";
import { madeCompiler } from "./compiler.mjs";

const ADDRESS = "pages/second/";
const PROGRAM = `${ADDRESS}steady`;
const program = `fun main {led : Pin.output} =
  (Pin.set (led, true); Process.sleep (Time.fromSeconds 60); main {led = led})
`;

const project = `[devices]
led = "GP16"
`;

const SCRIPT = `import { madePlayer } from "../../player.js";
const player = madePlayer({ compiler: "at_first_change", changed() {} });
player.choose(player.name());
makeHeldPresses();
`;

async function built(site, texts) {
  const { builder, answer, end } = await madeCompiler(site);
  builder.build({ name: "steady", ...texts });
  const { what, image, places, said } = await answer();
  await end();
  if (what !== "built") throw new Error(`the second page's program is not built: ${said}`);
  return { image: Buffer.from(image), places: Buffer.from(places) };
}

export async function secondPage(site, internet) {
  const { image, places } = await built(site, { program, project });
  const [policy] = /<meta http-equiv="Content-Security-Policy"[^>]*>/.exec(readFileSync(join(site, "index.html"), "utf8"));
  const pico = boards.find(({ name }) => name === "pico");
  const { sheets, run, back, stage } = playerOf(
    [{ name: PROGRAM, board: "pico", libraries: [], program, project }],
    [{ board: "pico", picture: pico.picture(["GP16"], () => []) }],
  );
  internet.add(`${ADDRESS}index.html`, Buffer.from(`<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
${policy}
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>A second page</title>
<link rel="icon" type="image/svg+xml" href="../../mark.svg">
<link rel="stylesheet" href="../../page.css">
<script src="../../held.js"></script>
<script type="module" src="page.js"></script>
</head>
<body><main><section class="row top">
<div class="tools" id="tools">${sheets}<div class="act">${run}<div class="ways">${back}</div></div></div>
<div class="stage">${stage}</div>
</section></main></body>
</html>
`));
  internet.add(`${ADDRESS}page.js`, Buffer.from(SCRIPT));
  internet.add(`${PROGRAM}.img`, image);
  internet.add(`${PROGRAM}.places`, places);
  return { address: ADDRESS, program: PROGRAM };
}
