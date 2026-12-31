// board_worker: the worker in which a board runs, apart from the page.  Its name is the
// board's, whose module it loads beside its own file, and it asks for nothing else.

import { type Around, madeBoard } from "./board.ts";
import type { FromBoard, ToBoard } from "./page_tables.ts";

// What a worker has of its page.
declare const self: {
  readonly name: string;
  onmessage: ((event: MessageEvent<ToBoard>) => void) | null;
  postMessage(message: FromBoard): void;
};

// A timer of no length waits for some milliseconds once it follows on another, so work
// that is due at once comes as a message, behind those that are here.
const atOnce = new MessageChannel();
const due: (() => void)[] = [];
atOnce.port1.onmessage = () => due.shift()?.();

const around: Around = {
  now: () => performance.now() * 1000,
  after(milliseconds, work) {
    if (milliseconds > 0) {
      setTimeout(work, milliseconds);
      return;
    }
    due.push(work);
    atOnce.port2.postMessage(null);
  },
  answer: (message) => self.postMessage(message),
};

async function fetched(url: URL): Promise<ArrayBuffer> {
  const answer = await fetch(url);
  if (!answer.ok) throw new Error(`${url.pathname}: ${answer.status}`);
  return answer.arrayBuffer();
}

// The page's messages wait, in their order, for the module.
const board = fetched(new URL(`${self.name}.wasm`, import.meta.url)).then((bytes) => madeBoard(bytes, around));
self.onmessage = ({ data }) => void board.then((take) => take(data)).catch(reportError);
