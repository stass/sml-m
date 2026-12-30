// compiler: smlmc as a page has it, a WebAssembly module that the build makes of the
// compiler's OCaml (compiler/page).

// A file that smlmc would write, by its role in the command.
export type Written = { role: string; path: string; contents: Uint8Array };
export type Answer = { status: number; stdout: string; stderr: string; files: Written[] };
// The bytes of a file, or null where there is none.  It does not throw.
export type Read = (path: string) => Uint8Array | null;

type Module = {
  smlmc?: (words: string[], read: Read) => Answer;
  smlmcTooDeep?: Answer;
};

// What an engine throws where its stack ends: V8 and JavaScriptCore name the call
// stack, SpiderMonkey the recursion.
const isOverflow = (thrown: unknown): boolean =>
  thrown instanceof Error && /call stack|too much recursion/.test(thrown.message);

export type Build = { answer: Answer; over: boolean };

// How long a module that has come may take to start; a browser that cannot run it
// says nothing where this waits.
const mostToStart = 30_000;

// The module at url, ready to answer a command of smlmc.  It puts its two names among
// the globals, so a worker loads it once.  A call that ended the stack, or threw, was
// cut off at any point and the module may hold anything after it: whoever called ends
// the worker, on over as on an error, and starts another.
export async function loaded(url: string): Promise<(words: string[], read: Read) => Build> {
  await import(url);
  const module = globalThis as unknown as Module;
  const started = performance.now();
  while (module.smlmc === undefined || module.smlmcTooDeep === undefined) {
    if (performance.now() - started > mostToStart) throw new Error("the compiler does not start here");
    await new Promise((done) => setTimeout(done, 1));
  }
  const { smlmc, smlmcTooDeep } = module;
  let over = false;
  return (words, read) => {
    if (over) throw new Error("the compiler is used after a call was cut off");
    try {
      return { answer: smlmc(words, read), over };
    } catch (thrown) {
      over = true;
      if (!isOverflow(thrown)) throw thrown;
      return { answer: smlmcTooDeep, over };
    }
  };
}
