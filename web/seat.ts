// seat: the place of the board's worker.  One board is drawn at a time and has a worker of
// its own, which is made once the page has something for it, and ended with its board.

import type { Board } from "./page_tables.ts";
import type { Player } from "./player.ts";

export type Seat<Worker> = {
  // The board that is drawn.
  board(): Board;
  // Its worker, a new one where it has none.
  worker(): Worker;
  // Ends the worker.  A board that cannot come is so not asked for without end.
  clear(): void;
  // Takes another board in place of the one that is drawn.
  change(name: Board): void;
  // The worker failed, and is no more: before any board ever answered, before this one
  // did, or at a program.
  fell(): "none_runs" | "not_come" | "failed";
};

export function madeSeat<Worker>(
  first: Board,
  around: { made(board: Board): Worker; ended(worker: Worker): void; player(): Pick<Player, "hasAnswered" | "renewed" | "another"> },
): Seat<Worker> {
  let board = first;
  let worker: Worker | undefined;
  let hasAnyAnswered = false;

  function clear(): void {
    if (worker !== undefined) around.ended(worker);
    worker = undefined;
  }

  return {
    board: () => board,
    worker: () => (worker ??= around.made(board)),
    clear,
    change(name) {
      hasAnyAnswered ||= around.player().hasAnswered();
      clear();
      around.player().another();
      board = name;
    },
    fell() {
      const hasAnswered = around.player().hasAnswered();
      clear();
      around.player().renewed();
      return hasAnswered ? "failed" : hasAnyAnswered ? "not_come" : "none_runs";
    },
  };
}
