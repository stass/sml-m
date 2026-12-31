// marks: the three marks down the side, which are the light's pin as it is now, before,
// and before that: the whole mark for high, its feet for low.

// The marks change at most five times a second.
const BETWEEN_MS = 200;

export type Marks = {
  // Shows this level as the newest, once the last change is old enough.  Where the
  // visitor asked for less motion, nothing moves.
  mark(high: boolean): void;
  // All three high, as with no program.
  reset(): void;
};

export function madeMarks(elements: readonly Element[]): Marks {
  const calm = matchMedia("(prefers-reduced-motion: reduce)");
  let drawn = elements.map(() => true);
  let wanted = true;
  let resting: number | undefined;

  function draw(levels: boolean[]): void {
    drawn = levels;
    elements.forEach((element, i) => element.classList.toggle("low", !drawn[i]));
  }

  function mark(high: boolean): void {
    wanted = high;
    if (calm.matches || resting !== undefined || wanted === drawn[0]) return;
    draw([wanted, ...drawn.slice(0, -1)]);
    resting = window.setTimeout(() => {
      resting = undefined;
      mark(wanted);
    }, BETWEEN_MS);
  }

  return {
    mark,
    reset() {
      clearTimeout(resting);
      resting = undefined;
      draw(elements.map(() => true));
    },
  };
}
