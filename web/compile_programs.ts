// compile_programs: the page's compiler run by Node on many programs, for the
// comparison with smlmc (tools/check/page_compiler.rb, which starts it).
//
//   node compile_programs.ts MODULE LIST OUT STACK
//
// Each line of the file LIST is a name and the words of an smlmc command, separated
// by tabs.  OUT/NAME.json holds the answer: the status, the two texts and the files,
// their bytes in base 64; or what the module threw.  The times go to standard
// output, a line for each.  As in a page, the module runs in a worker, here of a
// stack of STACK megabytes, and another takes its place when a call was cut off.

import { readFileSync, writeFileSync } from "node:fs";
import { join, resolve } from "node:path";
import { pathToFileURL } from "node:url";
import { Worker, isMainThread, parentPort, workerData } from "node:worker_threads";
import { loaded } from "./compiler.ts";

type Work = { url: string; lines: string[]; out: string };

const read = (path: string): Uint8Array | null => {
  try {
    return readFileSync(path);
  } catch {
    return null;
  }
};

// Answers the commands of lines, to the first that is cut off, and tells how many.
async function answered({ url, lines, out }: Work): Promise<number> {
  const started = performance.now();
  const compile = await loaded(() => import(url), 30_000);
  console.log(`ready ${(performance.now() - started).toFixed(1)}`);
  for (const [index, line] of lines.entries()) {
    const [name, ...words] = line.split("\t");
    const from = performance.now();
    let answer: object;
    let ended = false;
    try {
      const { answer: { files, ...rest }, over } = compile(words, read);
      const written = files.map(({ role, path, contents }) => ({
        role, path, contents: Buffer.from(contents).toString("base64"),
      }));
      answer = { ...rest, files: written };
      ended = over;
    } catch (thrown) {
      answer = { thrown: String(thrown) };
      ended = true;
    }
    console.log(`${name} ${(performance.now() - from).toFixed(1)}`);
    writeFileSync(join(out, `${name}.json`), JSON.stringify(answer));
    if (ended) return index + 1;
  }
  return lines.length;
}

function inWorker(work: Work, stackSizeMb: number): Promise<number> {
  const worker = new Worker(new URL(import.meta.url), { workerData: work, resourceLimits: { stackSizeMb } });
  return new Promise((done, failed) => {
    let count: number | undefined;
    worker.once("message", (told: number) => (count = told));
    worker.once("error", failed);
    worker.once("exit", (code) =>
      count === undefined ? failed(new Error(`the worker ended with ${code}`)) : done(count));
  });
}

if (isMainThread) {
  const [module, list, out, stack] = process.argv.slice(2);
  const url = pathToFileURL(resolve(module)).href;
  let lines = readFileSync(list, "utf8").split("\n").filter((text) => text !== "");
  while (lines.length > 0) lines = lines.slice(await inWorker({ url, lines, out }, Number(stack)));
} else {
  parentPort!.postMessage(await answered(workerData));
}
