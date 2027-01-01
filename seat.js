// seat: the place of the board's worker.  One board is drawn at a time and has a worker of
// its own, which is made once the page has something for it, and ended with its board.
export function madeSeat(first, around) {
    let board = first;
    let worker;
    let hasAnyAnswered = false;
    function clear() {
        if (worker !== undefined)
            around.ended(worker);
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
