// player: the page's side of a conversation with the board's worker.  It numbers the
// runs, each with a number of its own, and asks what the parts show: at a frame of the
// screen, once the program has started, and never twice before the answer.

import type { FromBoard, RefusedMessage, ShownMessage, StartedMessage, ToBoard } from "./page_tables.ts";

export type Page = {
  send(message: ToBoard): void;
  // Does work when the screen draws its next frame, which a hidden page never does.
  atFrame(work: () => void): void;
  started(message: StartedMessage): void;
  refused(message: RefusedMessage): void;
  shown(message: ShownMessage): void;
};

export type Player = {
  // Ends what runs, and starts the image.
  run(image: Uint8Array, chance: number): void;
  stop(): void;
  // Whether the page is hidden.  The board is paused while it is.
  hide(hidden: boolean): void;
  take(message: FromBoard): void;
};

export function madePlayer(page: Page): Player {
  let number = 0;
  let state: "ended" | "starting" | "runs" = "ended";
  let hidden = false;
  let frameIsDue = false;

  // Only started and shown lead here, so there is no question on its way.
  function askAtFrame(): void {
    if (frameIsDue) return;
    frameIsDue = true;
    page.atFrame(() => {
      frameIsDue = false;
      if (state === "runs") page.send({ message: "ask", run: number });
    });
  }

  return {
    run(image, chance) {
      state = "starting";
      page.send({ message: "run", run: ++number, image, libraries: [], chance });
      // A new run is not paused.
      if (hidden) page.send({ message: "pause", run: number });
    },
    stop() {
      if (state === "ended") return;
      state = "ended";
      page.send({ message: "stop", run: number });
    },
    hide(nowHidden) {
      if (hidden === nowHidden) return;
      hidden = nowHidden;
      if (state !== "ended") page.send({ message: hidden ? "pause" : "resume", run: number });
    },
    take(message) {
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
