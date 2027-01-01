// step_images: what smlmc makes of each step of the guide's tutorials, for the site's build:
//
//   node web/build/step_images.ts SMLMC IMAGES
//
// IMAGES gets NAME.img and NAME.places of each, beside the step's two files.  Run where the
// repository begins.  A step that is not built is said with its place in the page.

import { spawnSync } from "node:child_process";
import { join } from "node:path";
import { pages } from "./guide.ts";
import { Refusal, refuse } from "./refusal.ts";
import { filesOf, stepsOf } from "./steps.ts";

const [smlmc, images] = process.argv.slice(2);
if (smlmc === undefined || images === undefined) throw new Error("usage: step_images.ts SMLMC IMAGES");

try {
  for (const page of pages) {
    for (const step of stepsOf(page)) {
      const { program, project } = filesOf(step, images);
      const [image, places] = ["img", "places"].map((kind) => join(images, `${step.name}.${kind}`)) as [string, string];
      const { status, stderr, error } = spawnSync(smlmc, ["build", "--debug", "--places", places, project, program, image], { encoding: "utf8" });
      if (status !== 0) refuse(`the step at ${page.file}:${step.line} is not built: ${error ?? stderr}`);
    }
  }
} catch (error) {
  if (!(error instanceof Refusal)) throw error;
  console.error(error.message);
  process.exitCode = 1;
}
