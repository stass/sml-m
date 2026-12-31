// SPDX-License-Identifier: BSD-2-Clause
//
// The compiler's worker as the site has it, in a thread of Node, with the page's side of
// the conversation as the site has it too:
//
//	const { builder, told, answer, end } = await madeCompiler(SITE);
//
// told is what the page heard, in its order, and answer() gives the next.  As in the page, a
// worker that is of no use gives way to another.

import { join } from "node:path";
import { pathToFileURL } from "node:url";
import { isMainThread, parentPort, Worker, workerData } from "node:worker_threads";

// What a browser's worker has and a thread of Node calls otherwise.
if (!isMainThread && workerData?.site !== undefined) {
  globalThis.self = globalThis;
  globalThis.postMessage = (message) => parentPort.postMessage(message);
  globalThis.reportError = (error) => queueMicrotask(() => { throw error; });
  process.on("unhandledRejection", (reason) => self.onunhandledrejection({ reason, preventDefault() {} }));
  parentPort.on("message", (data) => self.onmessage({ data }));
  await import(pathToFileURL(join(workerData.site, "compiler_worker.js")));
}

const STACK_MEGABYTES = 1;

export async function madeCompiler(site) {
  const { madeBuilder } = await import(pathToFileURL(join(site, "builder.js")));
  const told = [];
  const heard = [];
  const waiting = [];
  let worker;
  let workers = 0;
  const hear = (what, message = {}) => {
    told.push({ what, ...message });
    const next = waiting.shift();
    if (next === undefined) heard.push(told.at(-1));
    else next(told.at(-1));
  };
  const builder = madeBuilder({
    renew() {
      worker?.removeAllListeners();
      worker?.on("error", () => {});
      worker?.terminate();
      workers++;
      worker = new Worker(new URL(import.meta.url), { workerData: { site }, resourceLimits: { stackSizeMb: STACK_MEGABYTES } });
      worker.on("message", builder.take);
      worker.on("error", builder.fell);
    },
    send: (message) => worker.postMessage(message),
    built: (message) => hear("built", message),
    failed: (message) => hear("failed", message),
    gaveUp: (why) => hear("gave up", { why }),
    unable: () => hear("unable"),
  });
  return {
    builder, told,
    workers: () => workers,
    answer: () => (heard.length > 0 ? Promise.resolve(heard.shift()) : new Promise((done) => waiting.push(done))),
    end: () => worker?.terminate(),
  };
}
