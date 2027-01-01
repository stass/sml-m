// builder: the page's side of a conversation with the compiler's worker.  It numbers
// what it asks, has one build at the worker at a time, and ends a worker that is of no
// use any more: one that a program cut off, or that does not answer in time.

import type { BuildMessage, BuiltMessage, FailedMessage, FromCompiler, ToCompiler } from "./page_tables.ts";

// A program and its project file, under the name that both have.
export type Files = Pick<BuildMessage, "name" | "project" | "program">;

export type Page = {
  // Ends the worker that there is, if one is, and makes another.
  renew(): void;
  send(message: ToCompiler): void;
  built(message: BuiltMessage): void;
  failed(message: FailedMessage): void;
  // There is no image of the texts, and why.
  gaveUp(why: "deep" | "long" | "defect" | "lost"): void;
  // This browser cannot run the compiler; said again each time that it is wanted.
  unable(): void;
};

export type Builder = {
  // Makes the worker, so that the first build finds it ready.
  load(): void;
  isReady(): boolean;
  build(files: Files): void;
  // Nothing is said of the build that was asked for.
  callOff(): void;
  take(message: FromCompiler): void;
  // The worker ended by an error of its own.
  fell(): void;
  // To be called each second.
  second(): void;
};

// The seconds that a build may take.  On a desk computer the greatest example takes less
// than one, and what is counted in a build ends it before that anyway.
export const MOST_SECONDS = 20;

export function madeBuilder(page: Page): Builder {
  let number = 0;
  let worker: "none" | "loading" | "ready" | "unable" = "none";
  // What has no answer yet, whether the worker has it already, and for how long.
  let asked: Files | undefined;
  let isAway = false;
  let seconds = 0;

  function load(): void {
    if (worker === "unable") return page.unable();
    if (worker !== "none") return;
    worker = "loading";
    isAway = false;
    page.renew();
    page.send({ message: "load", build: ++number });
  }

  function send(): void {
    if (worker !== "ready" || asked === undefined) return;
    isAway = true;
    seconds = 0;
    page.send({ message: "build", build: ++number, ...asked });
  }

  // Another worker in the place of this one, for what is asked.
  function again(): void {
    worker = "none";
    load();
  }

  function giveUp(why: "deep" | "long" | "defect" | "lost"): void {
    const wasAsked = asked !== undefined;
    asked = undefined;
    if (wasAsked) page.gaveUp(why);
  }

  return {
    load,
    isReady: () => worker === "ready",
    build(files) {
      if (worker === "unable") return page.unable();
      asked = files;
      // The answer to an older one is of no use, and may take long.
      if (isAway) again();
      else load();
      send();
    },
    callOff() {
      asked = undefined;
    },
    take(message) {
      switch (message.message) {
        case "ready":
          if (message.build !== number) return;
          worker = "ready";
          return send();
        case "unable":
          worker = "unable";
          asked = undefined;
          return page.unable();
        case "too_deep":
          if (message.build === number) giveUp("deep");
          return again();
        case "built":
        case "failed":
          if (message.build !== number) return;
          isAway = false;
          if (asked === undefined) return;
          asked = undefined;
          return message.message === "built" ? page.built(message) : page.failed(message);
      }
    },
    fell() {
      const wasReady = worker === "ready";
      worker = "none";
      giveUp(wasReady ? "defect" : "lost");
      if (wasReady) load();
    },
    second() {
      if (!isAway || ++seconds < MOST_SECONDS) return;
      giveUp("long");
      again();
    },
  };
}
