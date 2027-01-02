// workers: a worker of the page, which speaks until it is ended and not after.
export function madeWorker(file, take, fell, name = "") {
    const worker = new Worker(new URL(file, import.meta.url), { type: "module", name });
    worker.onmessage = ({ data }) => take(data);
    worker.onerror = fell;
    return worker;
}
export function end(worker) {
    if (worker === undefined)
        return;
    worker.onmessage = null;
    worker.onerror = null;
    worker.terminate();
}
