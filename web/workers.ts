// workers: a worker of the page, which speaks until it is ended and not after.

export function madeWorker<Message>(file: string, take: (message: Message) => void, fell: () => void, name = ""): Worker {
  const worker = new Worker(new URL(file, import.meta.url), { type: "module", name });
  worker.onmessage = ({ data }: MessageEvent<Message>) => take(data);
  worker.onerror = fell;
  return worker;
}

export function end(worker: Worker | undefined): void {
  if (worker === undefined) return;
  worker.onmessage = null;
  worker.onerror = null;
  worker.terminate();
}
