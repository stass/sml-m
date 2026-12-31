// player: the page's side of a conversation with the board's worker.  It numbers the
// runs, each with a number of its own, and asks what the parts show: at a frame of the
// screen, once the program has started, and never twice before the answer.

import type { FromBoard, RefusedMessage, RunMessage, ShownMessage, StartedMessage, Takes, ToBoard } from "./page_tables.ts";

// An image, with what the board is to know of its project file.
export type Program = Pick<RunMessage, "image" | "libraries" | "places">;

export type Page = {
  send(message: ToBoard): void;
  // Does work when the screen draws its next frame, which a hidden page never does.
  atFrame(work: () => void): void;
  started(message: StartedMessage): void;
  refused(message: RefusedMessage): void;
  shown(message: ShownMessage): void;
  // The board has not answered for MOST_SILENT_SECONDS, and its program is given up.
  silent(): void;
};

// Each run of a program comes back to the messages within a few milliseconds.
export const MOST_SILENT_SECONDS = 10;

export type Player = {
  // Ends what runs, and starts the program.
  run(program: Program, chance: number): void;
  stop(): void;
  // What a hand does at the part of the device, by its place in the bench.
  set(device: number, what: Takes, value: number): void;
  // Whether the page is hidden.  The board is paused while it is.
  hide(hidden: boolean): void;
  take(message: FromBoard): void;
  // To be called each second.
  second(): void;
  // The board is gone, with its program.
  renewed(): void;
  // The same, and the next is a board of another kind, whose files are not here yet.
  another(): void;
  hasAnswered(): boolean;
};

export function madePlayer(page: Page): Player {
  let number = 0;
  let state: "ended" | "starting" | "runs" = "ended";
  let hidden = false;
  let frameIsDue = false;
  // The first answer of all may be long in coming, with the board's files.  Those of a
  // board that takes the place of another of its kind are here.
  let hasAnswered = false;
  // The seconds since something was asked that has no answer yet.
  let silent: number | undefined;

  function ask(message: ToBoard): void {
    silent ??= 0;
    page.send(message);
  }

  function renewed(): void {
    state = "ended";
    silent = undefined;
  }

  // Only started and shown lead here, so there is no question on its way.
  function askAtFrame(): void {
    if (frameIsDue) return;
    frameIsDue = true;
    page.atFrame(() => {
      frameIsDue = false;
      if (state === "runs") ask({ message: "ask", run: number });
    });
  }

  return {
    run({ image, libraries, places }, chance) {
      state = "starting";
      silent = 0;
      ask({ message: "run", run: ++number, image, libraries, chance, places });
      // A new run is not paused.
      if (hidden) page.send({ message: "pause", run: number });
    },
    stop() {
      if (state === "ended") return;
      state = "ended";
      page.send({ message: "stop", run: number });
    },
    set(device, what, value) {
      if (state === "runs") page.send({ message: "set", run: number, device, what, value });
    },
    hide(nowHidden) {
      if (hidden === nowHidden) return;
      hidden = nowHidden;
      if (state !== "ended") page.send({ message: hidden ? "pause" : "resume", run: number });
    },
    renewed,
    another() {
      renewed();
      hasAnswered = false;
    },
    hasAnswered: () => hasAnswered,
    second() {
      if (!hasAnswered || silent === undefined || ++silent < MOST_SILENT_SECONDS) return;
      renewed();
      page.silent();
    },
    take(message) {
      hasAnswered = true;
      if (message.run === number) silent = undefined;
      if (message.run !== number || state === "ended") return;
      switch (message.message) {
        case "started":
          state = "runs";
          page.started(message);
          return askAtFrame();
        case "refused":
          state = "ended";
          return page.refused(message);
        case "shown":
          page.shown(message);
          return askAtFrame();
      }
    },
  };
}
