// compiler_worker: the worker in which the page's compiler answers, apart from the page.
// Its file is loaded beside page_compiler.js, and it asks for nothing but that and the
// module behind it.

import { answered } from "./compile.ts";
import { loaded } from "./compiler.ts";
import type { FromCompiler, ToCompiler } from "./page_tables.ts";

// What a worker has of its page.
declare const self: {
  onmessage: ((event: MessageEvent<ToCompiler>) => void) | null;
  onunhandledrejection: ((event: PromiseRejectionEvent) => void) | null;
  postMessage(message: FromCompiler): void;
};

// The module starts by itself behind its script, and what it throws comes here alone.
const failed = new Promise<never>((_, reject) => {
  self.onunhandledrejection = (event) => {
    event.preventDefault();
    reject(event.reason);
  };
});

// Whether the browser had the files whole and cannot run them.  Any other failure is one
// of their coming.
const isUnable = (reason: unknown): boolean =>
  typeof WebAssembly === "undefined" || reason instanceof WebAssembly.CompileError ||
  reason instanceof WebAssembly.LinkError || reason instanceof SyntaxError;

const compiler = Promise.race([loaded(() => import("./page_compiler.js")), failed]);

async function answer(message: ToCompiler): Promise<FromCompiler> {
  if (message.message === "build") return answered(await compiler, message);
  try {
    await compiler;
    return { message: "ready", build: message.build };
  } catch (reason) {
    if (!isUnable(reason)) throw reason;
    return { message: "unable", build: message.build };
  }
}

// What fails otherwise is the worker's end, and the page hears of it as an error.
self.onmessage = ({ data }) => void answer(data).then((message) => self.postMessage(message), reportError);
